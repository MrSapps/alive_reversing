#include "Runner.hpp"
#include "Widen.hpp"
#include "Explain.hpp"
#include "SligBody.hpp"
#include "../ObjectTypes.hpp"
#include <algorithm>
#include <chrono>
#include <functional>

namespace BotCore {

// The starts a try may use: the span is the tail W (he stands unhurt, and no Mudokon dies, that long after the line)
static const s32 kHorizonFrames = 1500; // search: a try longer than this is a no way
static const s32 kMaxReplans = 40; // search: replans before eStuck

Runner::Runner(AskPort& ask, Offers& offers, Finder find) : mAsk(ask), mOffers(offers), mFind(std::move(find))
{
}

void Runner::Begin(const View& view, const Facts& goal)
{
    mKilledAtBegin = view.KilledCount();
    mGoal = goal;
    mHavePlan = false;
    mNevers.clear();
    mTicket = 0;
    mVerify = false;
    mCount = {};
    mWhy.clear();
    mFirstNever.clear();
    mReplans = 0;
    mNotDone.clear();
    mZones.Clear();
    mBarred.clear();
    mCalmBroke = false;
    mNeedBroke = false;
}

// What the game says of one fact, each turn of a try: a place is Abe's live cell in its cells; the rest the port reads
std::function<bool()> Runner::LiveOf(const View& view, const Fact& fact)
{
    Who who;
    Place place;
    if (AsIn(fact, who, place))
    {
        const std::vector<Cell> cells = view.CellsOf(place);
        const std::function<s32()> cell = who.mKind == Who::Kind::eSlig ? mAsk.HeldCell() : mAsk.AbeCell();
        return [cells, cell]() { return std::find(cells.begin(), cells.end(), cell()) != cells.end(); };
    }
    if (KindOf(fact) == FactKind::eRescued)
    {
        // gone from its TLV is both what a rescue and a death leave: it is rescued when the game's count of rescued Mudokons has gone up since the ask
        const std::function<bool()> gone = mAsk.Live(fact);
        const s32 before = view.RescuedCount();
        AskPort& port = mAsk;
        return [gone, before, &port]() { return gone() && port.RescuedCount() > before; };
    }
    return mAsk.Live(fact);
}

// A Slig he holds is the body the line drives: the Ask reads it (Abe's own state is still what the judge watches: Abe unhurt always)
static void SetDrivenBody(Bot::Ask& ask, const View& view, const Action& action)
{
    if (action.WhoDoes().mKind == Who::Kind::eSlig)
    {
        const Guid object = view.SligObject(action.WhoDoes().mId);
        ask.mDriven = object;
        ask.mReadBody = SligBody::Reader(object);
        ask.mEndsPossession = action.EndsPossession();
    }
}

// The ask for one variant of an action at one width. For the next ask of a chain (then) nothing of the step under way is touched or logged.
Bot::Ask Runner::MakeAsk(const View& view, const Action& action, s32 stage, std::size_t variant, bool then)
{
    Bot::Ask ask;
    ask.mLine = AskLineOf(view, action, variant);
    ask.mStarts = Widen::StartsOf(stage);
    ask.mSafeAfter = Widen::Tail();
    ask.mHorizon = kHorizonFrames;
    ask.mMaxTries = Widen::TriesOf(stage);
    SetDrivenBody(ask, view, action);
    ask.mGoNow = true;
    ask.mWatchMudokons = true;
    if (!then)
    {
        mLastLine = ask.mLine;
        ask.mTrace = true;
        ask.mTraceNote = [this]() { return mAsk.Probe(); };
        LogAsk(view, action);
        ask.mPlay = true;
    }
    std::vector<std::function<bool()>> done;
    // (a way inside the path may not lead over an exit's cells: only the action that leaves it may)
    ask.mMayLeavePath = false;
    for (const Fact& fact : action.Changes())
    {
        ask.mMayLeavePath = ask.mMayLeavePath || KindOf(fact) == FactKind::eLeft;
        if (IsObservable(fact))
        {
            done.push_back(LiveOf(view, fact));
        }
    }
    ask.mDone.mKind = Bot::Goal::Kind::eFact;
    ask.mDone.mFact = [done](bool lineOver) {
        for (const auto& f : done)
        {
            if (!f())
            {
                return false;
            }
        }
        return lineOver;
    };
    if (!then)
    {
        mKeepNames.clear();
        mKeepFacts.clear();
    }
    for (const Fact& keep : then ? action.Keeps(view) : KeepsOf(view, action))
    {
        // (a kept fact holds until the line has done what it was for: the Mudokon the portal took is no longer with him, and the portal is gone)
        std::function<bool()> live = LiveOf(view, keep);
        std::vector<std::function<bool()>> ends;
        for (const Fact& end : action.Ends(view))
        {
            ends.push_back(LiveOf(view, end));
        }
        ask.mKeeps.push_back({[live, ends]() {
                                  return live() || std::any_of(ends.begin(), ends.end(), [](const std::function<bool()>& end) { return end(); });
                              },
                              FactText(keep)});
        if (!then)
        {
            mKeepNames.push_back(FactText(keep));
            mKeepFacts.push_back(keep);
        }
    }
    return ask;
}

// Whether the action needs him in a place (its line is asked from a cell of it): the ones a cell can be barred for
static bool NeedsAPlaceHeStandsIn(const Action& action)
{
    for (const Fact& need : action.Needs())
    {
        Who who;
        Place place;
        if (AsIn(need, who, place) && who.mKind == Who::Kind::eAbe)
        {
            return true;
        }
    }
    return false;
}

static const s32 kWidthsOfTheNextAsk = 2; // search: the next ask of a chain is asked at the first two widths, from the end of the line before it

void Runner::Put(const View& view, const Action& action)
{
    Bot::Ask ask = MakeAsk(view, action, mStage, mVariant, false);
    // A line that ends in one cell (a Go) is not played before the next action of the plan is asked from that cell: standing there may be the end of him
    // (the world at the line's goal is a second base of the Oracle; the next ask is made from it and nothing is played when it fails)
    mChainAction = nullptr;
    mChainCell = -1;
    const Cell end = action.EndCell(view, mVariant);
    if (end >= 0 && mAt + 1 < mPlan.mSteps.size())
    {
        const Action& next = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt + 1])];
        View there = view;
        there.PretendAt(end);
        if (next.WhoDoes().mKind == Who::Kind::eAbe && NeedsAPlaceHeStandsIn(next) && next.Do(there).size() == 1 && !AskLineOf(there, next, 0).empty())
        {
            Bot::Ask then = MakeAsk(there, next, 0, 0, true);
            then.mStarts.mLast = Widen::StartsOf(kWidthsOfTheNextAsk - 1).mLast;
            then.mStarts.mCoarse = Widen::StartsOf(kWidthsOfTheNextAsk - 1).mCoarse;
            then.mMaxTries = Widen::TriesOf(0) + Widen::TriesOf(kWidthsOfTheNextAsk - 1);
            then.mPlay = false;
            ask.mThen = std::make_shared<Bot::Ask>(std::move(then));
            mChainAction = &next;
            mChainCell = end;
        }
    }
    mTicket = mAsk.Put(ask);
    mCount.mAsks++;
}

// The line passed but the next action fails from where it ends: nothing was played. A stopper that another action changes is that action's early never;
// else the cell at the end of the line is barred for the next action's place and the plan goes to another cell
void Runner::ChainFailed(const Bot::Answer& then, const View& view)
{
    const Action& next = *mChainAction;
    mAsk.Log("[core] the line passed, but " + next.Text() + " fails from its end (cell " + std::to_string(mChainCell) + "): verdict " + std::to_string(static_cast<s32>(then.mVerdict)) + ", " + std::to_string(then.mTried.size()) + " tried; nothing was played");
    NoteStoppers(then, view);
    const Facts changes = next.Changes();
    bool changesItself = false;
    for (const Never::Stopper& stopper : mStoppers)
    {
        changesItself = changesItself || std::any_of(changes.begin(), changes.end(), [&stopper](const Fact& c) { return c.mKey == Changed(NumberOfGuid(stopper.mTlv)).mKey; });
    }
    if (!changesItself && !NewChangeableStoppers(next).empty())
    {
        for (const u32 stopper : NewChangeableStoppers(next))
        {
            mLeverTried.insert({next.Text(), stopper});
        }
        SayNever(next, then, true);
        return;
    }
    if (!BarCell(next, view, mChainCell))
    {
        SayNever(next, then, false);
    }
}

void Runner::Absorb(const Bot::Answer& answer, const View& view)
{
    mCount.mTries += static_cast<s32>(answer.mTried.size());
    mCount.mAskMicros += answer.mWallUs;
    mStepTries += static_cast<s32>(answer.mTried.size());
    mStepFrames += answer.mFrames;
    mCount.mPredictionDiffs = mAsk.PredictionDiffs();
    LogAnswer(answer);
    LearnFromStops(answer, view);
    if (answer.mVerdict != Bot::Verdict::ePass)
    {
        NoteStoppers(answer, view);
    }
    switch (answer.mVerdict)
    {
        case Bot::Verdict::ePass:
            if (answer.mThenAnswer && answer.mThenAnswer->mVerdict != Bot::Verdict::ePass && mChainAction)
            {
                ChainFailed(*answer.mThenAnswer, view);
                break;
            }
            if (answer.mThenAnswer)
            {
                mAsk.Log("[core] the next action passes from the end of this line (" + std::to_string(answer.mThenAnswer->mTried.size()) + " tried): the line is played");
            }
            mVerify = true;
            break;
        case Bot::Verdict::eCantAsk:
            mCount.mCantAsk++;
            break;
        default:
            GiveUpLine(view, answer);
            CheckBudget(view);
            break;
    }
}

static const s32 kStepTriesBudget = 20000;      // search: a step of the plan that costs more is a flood, said as a sentence
static const u64 kStepFramesBudget = 150000; // search: frames the game plays for the tries of one step of the plan (counted, never timed: the load of the machine decides nothing)

// A step of the plan that has cost more tries or more time than the budget: the run is stuck, with the sentence saying where the tries went
void Runner::CheckBudget(const View& view)
{
    if (mFault || mHavePlan == false || mAt >= mPlan.mSteps.size() || (mStepTries <= kStepTriesBudget && mStepFrames <= kStepFramesBudget))
    {
        return;
    }
    const Action& action = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])];
    const std::size_t variants = action.Do(view).size();
    mWhy = "BUDGET: " + action.Text() + ", ways x gaits = " + std::to_string(variants) + " x widths " + std::to_string(Widen::Stages()) + ", so far " + std::to_string(mStepTries) + " tries, " +
           std::to_string(mStepFrames) + " frames played, at width " + std::to_string(mStage) + ", variant " + std::to_string(mVariant) + ", wishes " + (mWishes ? "kept" : "given up");
    mAsk.Log("[core] " + mWhy);
    mFault = true;
}

Turn Runner::Step(const View& view)
{
    GiveWhatIsLearned(view);
    if (!ViewIsWhole(view) || mFault)
    {
        return Turn::eStuck;
    }
    if (view.AreTrue(mGoal))
    {
        return Turn::eDone;
    }
    if (mTicket != 0)
    {
        const Bot::Answer* answer = mAsk.Get(mTicket);
        if (!answer)
        {
            return Turn::eAsking;
        }
        mTicket = 0;
        const bool cantAsk = answer->mVerdict == Bot::Verdict::eCantAsk;
        Absorb(*answer, view);
        GiveWhatIsLearned(view); // (a cell barred by this answer is out of its place for the plan made in this same turn)
        // (a line that passed is verified a turn later, when the game has played it; a can't-ask waits a frame; else the next question is put at once,
        // from the same world: thinking does not let a frame pass)
        if (mFault || mVerify || cantAsk)
        {
            return mFault ? Turn::eStuck : Turn::eAsking;
        }
    }
    Turn verified = Turn::eAsking;
    if (mVerify && !VerifyPassedLine(view, verified))
    {
        return verified;
    }
    if (!mHavePlan || mAt >= mPlan.mSteps.size())
    {
        if (++mReplans > kMaxReplans)
        {
            mWhy = "replanned too often; the last plans: " + PlansText();
            return Turn::eStuck;
        }
        Replan(view);
        if (!mHavePlan)
        {
            return Turn::eStuck;
        }
    }
    const Action& action = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])];
    if (view.AreTrue(Observable(action.Changes())))
    {
        mAt++;
        return Turn::eAsking;
    }
    // What an earlier step of the plan did to the game that the plan did not reckon (a Go that scared the birds off a portal): its needs are read now, and
    // when one is missing the search is made again from here
    AskOrPlanAgain(view, action);
    return Turn::eAsking;
}

void Runner::AskOrPlanAgain(const View& view, const Action& action)
{
    if (!view.AreTrue(Observable(action.Needs())))
    {
        mAsk.Log("[core] " + action.Text() + " needs something the steps before it did not leave: planned again from here");
        mHavePlan = false;
        return;
    }
    AskFor(view, action);
}

// Ask the game for the action's line, if it can be asked and there is one
void Runner::AskFor(const View& view, const Action& action)
{
    if (!mAsk.CanAsk())
    {
        mCount.mCantAsk++;
    }
    else if (action.Do(view).empty() || AskLineOf(view, action, 0).empty())
    {
        mAtCell = view.CellOf(Who::Abe());
        NoLine(action, view);
    }
    else
    {
        Put(view, action);
    }
}

// An action with no line from where he stands (no cell of its place has a way): a never nobody named, so nothing is waited for
void Runner::NoLine(const Action& action, const View& view)
{
    mNoLine[action.Text()] = mAtCell;
    mAsk.Log("[core] no line for " + action.Text() + " from cell " + std::to_string(mAtCell) + " " + action.WhyNoLine(view));
    mCount.mNoLines++;
    mHavePlan = false;
}

Facts Runner::Observable(const Facts& facts)
{
    Facts out;
    for (const Fact& fact : facts)
    {
        if (IsObservable(fact))
        {
            out.push_back(fact);
        }
    }
    return out;
}

} // namespace BotCore
