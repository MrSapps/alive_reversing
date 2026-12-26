#include "Runner.hpp"
#include "WayOn.hpp"
#include "Widen.hpp"
#include "Explain.hpp"
#include "SligBody.hpp"
#include "../ObjectTypes.hpp"
#include <algorithm>
#include <chrono>
#include <functional>

namespace BotCore {

// The starts a try may use: the span is the tail W (he stands unhurt, and no Mudokon dies, that long after the line)
static const s32 kMaxReplans = 40; // search: replans from one spot before eStuck
static const s32 kMaxSteps = 60;   // search: steps played for one goal: more is to and fro

Runner::Runner(AskPort& ask, Offers& offers, Finder find) : mAsk(ask), mOffers(offers), mFind(std::move(find))
{
}

Runner::~Runner() = default;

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
    mReplans = 0;
    mStandsFor = 0;
    mSkipped.clear();
    mNotDone.clear();
    mBarred.clear();
    mApart.clear();
    mCalmBroke = false;
    mNeedBroke = false;
}

void Runner::BeginToStandIn(const View& view, Cell cell)
{
    mNearer = {{cell}};
    Begin(view, {In(Who::Abe(), {PlaceKind::eNearer, 0})});
}

// What the game says of one fact, each turn of a try: a place is Abe's live cell in its cells; the rest the port reads
std::function<bool()> Runner::LiveOf(const View& view, const Fact& fact)
{
    Who who;
    Place place;
    // (a cell that was no use, barred, is no cell of its screen either)
    if (AsIn(fact, who, place) && place.mKind == PlaceKind::eSligScreen)
    {
        return [on = mAsk.Live(fact), cell = mAsk.AbeCell(), barred = view.BarredIn(place)]() { return on() && std::find(barred.begin(), barred.end(), cell()) == barred.end(); };
    }
    // (a Slig walks from screen to screen: whether he is on the one it is on is read from the game as it is then)
    if (AsIn(fact, who, place) && place.mKind != PlaceKind::eSligScreen)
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

// The first link of the chain after this answer that did not pass (null: every one did, or there was none)
const Bot::Answer* Runner::FailedLink(const Bot::Answer& answer)
{
    const Bot::Answer* link = answer.mThenAnswer.get();
    while (link && link->mVerdict == Bot::Verdict::ePass)
    {
        link = link->mThenAnswer.get();
    }
    return link;
}

void Runner::Absorb(const Bot::Answer& answer, const View& view)
{
    mCount.mTries += static_cast<s32>(answer.mTried.size());
    mCount.mAskMicros += answer.mWallUs;
    mStepTries += static_cast<s32>(answer.mTried.size());
    mStepFrames += mBreath ? 0 : answer.mFrames; // (that has its own end)
    mCount.mFrames += answer.mFrames;
    mCount.mPredictionDiffs = mAsk.PredictionDiffs();
    LogAnswer(answer);
    NoteBrokenWishes(answer);
    if (answer.mVerdict != Bot::Verdict::ePass && NoLaterMoment())
    {
        return;
    }
    if (answer.mVerdict != Bot::Verdict::ePass && !mStood && !mBreath) // (not the ducked ask of a stop, nor one in one breath with the next: when it fails too the first answer stands)
    {
        NoteStoppers(answer, view);
        NoteAlike(answer);
        NoteNearest(answer);
    }
    switch (answer.mVerdict)
    {
        case Bot::Verdict::ePass:
            if (const Bot::Answer* failed = FailedLink(answer); failed && (mChainAction || mWayOn || mFromStop.mAction))
            {
                ChainFailed(*failed, view, answer.mStart);
                break;
            }
            if (answer.mThenAnswer)
            {
                mAsk.Log("[core] the next action passes from the end of this line (" + std::to_string(answer.mThenAnswer->mTried.size()) + " tried): the line is played");
            }
            mProven = !answer.mThenAnswer ? "" : mFromStop.mAction ? mFromStop.mAction->Text() : mChainAction ? mChainAction->Text() : "";
            mProvenAt = answer.mThenAnswer ? answer.mThenAnswer->mStart : 0;
            mVerify = true;
            break;
        case Bot::Verdict::eCantAsk:
            mCount.mCantAsk++;
            break;
        default:
            if (!mEndsBeforeTheWait && DiedInTheLastWait(*mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])], answer, mLastLine))
            {
                mEndsBeforeTheWait = true;
                mAsk.Log("[core] " + InHand() + ": the wait at the end of its line is the end of him: asked without it, and the way on from that moment is played on with it");
                break;
            }
            if (mBreath)
            {
                NotInOneBreath(view, answer.mStart, false); // (not even alone)
            }
            else if (!TriesInOneBreath(*mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])], answer))
            {
                GiveUpLine(view, answer);
            }
            CheckBudget(answer, view);
            break;
    }
}

static const s32 kStepTriesBudget = 20000;      // search: a step of the plan that costs more is a flood, said as a sentence
static const u64 kStepFramesBudget = 150000; // search: frames the game plays for the tries of one step of the plan (counted, never timed: the load of the machine decides nothing)

// A step of the plan that has cost more tries or more frames than the budget: it is let go, with the sentence saying where the tries went
void Runner::CheckBudget(const Bot::Answer& answer, const View& view)
{
    if (mFault || mHavePlan == false || mAt >= mPlan.mSteps.size() || (mStepTries <= kStepTriesBudget && mStepFrames <= kStepFramesBudget))
    {
        return;
    }
    const Action& action = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])];
    const std::size_t variants = action.Do(view).size();
    const std::string spent = "BUDGET: " + action.Text() + ", ways x gaits = " + std::to_string(variants) + " x widths " + std::to_string(Widen::Stages()) + ", so far " + std::to_string(mStepTries) + " tries, " +
           std::to_string(mStepFrames) + " frames played, at width " + std::to_string(mStage) + ", variant " + std::to_string(mVariant) + ", wishes " + (mWishes ? "kept" : "given up");
    mAsk.Log("[core] " + spent);
    mCount.mBudgets++;
    // (it is this action that is given up, not the goal: the plan goes on without it)
    mOverBudget = true;
    SayNever(action, answer, false);
}

// The answer to the question that is out, if there is one: false while there is none, or when it leaves nothing more to do this turn (the turn is in `turn`)
bool Runner::TakeAnswer(const View& view, Turn& turn)
{
    turn = Turn::eAsking;
    if (mTicket != 0)
    {
        const Bot::Answer* answer = mAsk.Get(mTicket);
        if (!answer)
        {
            return false;
        }
        mTicket = 0;
        const bool cantAsk = answer->mVerdict == Bot::Verdict::eCantAsk;
        Absorb(*answer, view);
        GiveWhatIsLearned(view); // (a cell barred by this answer is out of its place for the plan made in this same turn)
        // (a line that passed is verified a turn later, when the game has played it; a can't-ask waits a frame; else the next question is put at once,
        // from the same world: thinking does not let a frame pass)
        turn = mFault ? Turn::eStuck : Turn::eAsking;
        return !mFault && !mVerify && !cantAsk && mStandsFor == 0;
    }
    mStandsFor = std::max(0, mStandsFor - 1);
    return mStandsFor == 0;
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
    Turn verified = Turn::eAsking;
    if (!TakeAnswer(view, verified))
    {
        return verified;
    }
    if (mVerify && !VerifyPassedLine(view, verified))
    {
        return verified;
    }
    if (mPause && mPause(view))
    {
        return Turn::eAsking;
    }
    if (!mHavePlan || mAt >= mPlan.mSteps.size())
    {
        if (++mReplans > kMaxReplans || mCount.mSteps > kMaxSteps)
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
    const Facts changes = Observable(action.Changes()); // (none: it changes a creature, which nothing here can show)
    if (!changes.empty() && view.AreTrue(changes))
    {
        SkipStep(action);
        return Turn::eAsking;
    }
    AskOrPlanAgain(view, action);
    return Turn::eAsking;
}

// Done before its turn: the plan was made for another world, so it is made again from this one. (A new plan that begins with the same action wants something of
// it that can not be seen: then its next step)
void Runner::SkipStep(const Action& action)
{
    if (mSkipped == action.Text())
    {
        mAt++;
        BeginStep();
        return;
    }
    mSkipped = action.Text();
    mHavePlan = false;
}

// What an earlier step of the plan did to the game that the plan did not reckon (a Go that scared the birds off a portal): its needs are read now, and when one is
// missing the search is made again from here
void Runner::AskOrPlanAgain(const View& view, const Action& action)
{
    GiveWhatIsLearned(view); // (what the step before taught of its ways may be over with it)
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
