#include "Runner.hpp"
#include "Widen.hpp"
#include "SligBody.hpp"
#include <algorithm>
#include <functional>

// The Runner's question to the game: the ask of one variant of an action at one width, and the ask of the next step of the plan from the end of a line
// before it is played (the chained ask).
namespace BotCore {

static const s32 kHorizonFrames = 1500; // search: a try longer than this is a no way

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

// What the ask keeps true in every turn of a try: the action's own, and (not for the next ask of a chain) what the next action of the plan needs
void Runner::AddKeeps(Bot::Ask& ask, const View& view, const Action& action, bool then)
{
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
    AddKeeps(ask, view, action, then);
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
        NoteTried(next);
        SayNever(next, then, true);
        return;
    }
    if (!BarCell(next, view, mChainCell))
    {
        SayNever(next, then, false);
    }
}

} // namespace BotCore
