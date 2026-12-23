#include "Runner.hpp"
#include "Widen.hpp"
#include "Explain.hpp"
#include "SligBody.hpp"
#include "../Bot/Ask/Oracle.hpp"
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

void Runner::Put(const View& view, const Action& action)
{
    Bot::Ask ask;
    ask.mLine = AskLineOf(view, action, mVariant);
    mLastLine = ask.mLine;
    ask.mStarts = Widen::StartsOf(mStage);
    ask.mSafeAfter = Widen::Tail();
    ask.mHorizon = kHorizonFrames;
    ask.mMaxTries = Widen::TriesOf(mStage);
    ask.mTrace = true;
    SetDrivenBody(ask, view, action);
    ask.mTraceNote = [this]() { return mAsk.Probe(); };
    LogAsk(view, action);
    ask.mPlay = true;
    ask.mGoNow = true;
    ask.mWatchMudokons = true;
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
    mKeepNames.clear();
    mKeepFacts.clear();
    for (const Fact& keep : KeepsOf(view, action))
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
        mKeepNames.push_back(FactText(keep));
        mKeepFacts.push_back(keep);
    }
    mTicket = mAsk.Put(ask);
    mCount.mAsks++;
}

void Runner::Absorb(const Bot::Answer& answer, const View& view)
{
    mCount.mTries += static_cast<s32>(answer.mTried.size());
    mCount.mAskMicros += answer.mWallUs;
    mStepTries += static_cast<s32>(answer.mTried.size());
    mStepMicros += static_cast<u64>(answer.mWallUs);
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
static const u64 kMicrosPerSecond = 1000000; // packing
static const u64 kStepMicrosBudget = 20 * kMicrosPerSecond; // search: 20 s of asking

// A step of the plan that has cost more tries or more time than the budget: the run is stuck, with the sentence saying where the tries went
void Runner::CheckBudget(const View& view)
{
    if (mFault || mHavePlan == false || mAt >= mPlan.mSteps.size() || (mStepTries <= kStepTriesBudget && mStepMicros <= kStepMicrosBudget))
    {
        return;
    }
    const Action& action = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])];
    const std::size_t variants = action.Do(view).size();
    mWhy = "BUDGET: " + action.Text() + ", ways x gaits = " + std::to_string(variants) + " x widths " + std::to_string(Widen::Stages()) + ", so far " + std::to_string(mStepTries) + " tries, " +
           std::to_string(mStepMicros / kMicrosPerSecond) + " s of asking, at width " + std::to_string(mStage) + ", variant " + std::to_string(mVariant) + ", wishes " + (mWishes ? "kept" : "given up");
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
