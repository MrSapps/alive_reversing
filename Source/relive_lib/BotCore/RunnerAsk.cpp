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
    Place place;
    ask.mSafeAfter = action.Destination(place) && place.mKind == PlaceKind::eNearer ? Widen::Stay() : Widen::Tail(); // (a stop is a place to wait in)
    ask.mHorizon = kHorizonFrames;
    ask.mMaxTries = Widen::TriesOf(stage);
    if (!then && mLater > 0)
    {
        ask.mStarts = Widen::StartsOf(0);
        ask.mStarts.mFirst += mLater;
        ask.mStarts.mLast += mLater;
        ask.mMaxTries = Widen::TriesOf(0);
    }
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

static const s32 kWidthsOfTheNextAsk = 2;  // search: the next ask of a chain is asked at the first two widths, from the end of the line before it
static const s32 kWidthsOfAWayOn = 4;      // search: a way on from what is changed for good may have to wait for a saw or a Slig on its beat
static const std::size_t kWaysOnAsked = 40; // search: an action with more ways than this is not asked for one

// The next action of the plan; for the last one, when it turns a switch, the first towards what is wanted after it
// (the first of that with a plan). Null: nothing is known to come after it
const Action* Runner::NextAction(const View& there, const Action& action)
{
    if (mAt + 1 < mPlan.mSteps.size())
    {
        return mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt + 1])].get();
    }
    if (!TurnsASwitch(action) || !mAfterwards)
    {
        return nullptr;
    }
    for (const Wanted& wanted : mAfterwards(there))
    {
        mOffersAfterwards = Offers();
        wanted.mFind(there, mOffersAfterwards);
        const Bot::Goap::Plan plan = Plan().Make(there, {wanted.mFact}, mOffersAfterwards, mNevers);
        if (plan.mFound && !plan.mSteps.empty())
        {
            return mOffersAfterwards.All()[static_cast<std::size_t>(plan.mSteps[0])].get();
        }
    }
    return nullptr;
}

bool Runner::TurnsASwitch(const Action& action)
{
    const Facts changes = action.Changes();
    return std::any_of(changes.begin(), changes.end(), [](const Fact& fact) { return KindOf(fact) == FactKind::eSwitch; });
}

// The asks of every way of the next action, one instead of the other: one that passes is enough. Null: there is none, or too many
std::shared_ptr<Bot::Ask> Runner::WaysOn(const View& there, const Action& next, s32 widths)
{
    std::shared_ptr<Bot::Ask> ways;
    const std::size_t count = next.Do(there).size();
    for (std::size_t i = count > kWaysOnAsked ? 0 : count; i > 0; i--)
    {
        if (AskLineOf(there, next, i - 1).empty())
        {
            continue;
        }
        Bot::Ask way = MakeAsk(there, next, 0, i - 1, true);
        way.mStarts.mLast = Widen::StartsOf(widths - 1).mLast;
        way.mStarts.mCoarse = Widen::StartsOf(widths - 1).mCoarse;
        way.mMaxTries = Widen::TriesOf(0) + Widen::TriesOf(widths - 1) + (way.mStarts.mLast - way.mStarts.mFirst) / way.mStarts.mCoarse;
        way.mPlay = false;
        way.mOr = ways;
        ways = std::make_shared<Bot::Ask>(std::move(way));
    }
    return ways;
}

void Runner::Put(const View& view, const Action& action)
{
    Bot::Ask ask = MakeAsk(view, action, mStage, mVariant, false);
    // A line is not played before the next action is asked from where it ends: standing there may be the end of him (or of the Slig he holds), and what is changed
    // for good may leave him no way on
    // (the world at the line's goal is a second base of the Oracle; the next ask is made from it and nothing is played when it fails)
    mChainAction = nullptr;
    mChainCell = -1;
    mChainWho = action.WhoDoes();
    const Cell end = action.EndCell(view, mVariant);
    if (end >= 0)
    {
        View there = view;
        for (const Fact& change : action.Changes())
        {
            there.SetTrue(change);
        }
        there.PretendAt(action.WhoDoes(), end);
        const Action* next = NextAction(there, action);
        const bool one = next && next->Do(there).size() == 1;
        if (next && mSafeEnds.count({next->Text(), end}) == 0 && (one || TurnsASwitch(action)))
        {
            ask.mThen = WaysOn(there, *next, one ? kWidthsOfTheNextAsk : kWidthsOfAWayOn);
        }
        if (TurnsASwitch(action))
        {
            mAsk.Log("[core] a way on after " + action.Text() + ": " + (next ? next->Text() + ", ways " + std::to_string(next->Do(there).size()) : "nothing known to come") + (ask.mThen ? "" : ": not asked"));
        }
        if (ask.mThen)
        {
            mChainAction = next;
            mChainCell = end;
        }
    }
    mTicket = mAsk.Put(ask);
    mCount.mAsks++;
}

static const s32 kMomentsTried = 12; // search: how often a line is begun later when what comes after it is a matter of the moment
static const s32 kMomentStep = 24;   // search: turns between those beginnings

// No line gets past from a later moment on: it is asked from the first on again, and what comes after it then is asked from where he stands. False when it was no later one
bool Runner::NoLaterMoment()
{
    const bool later = mLater > 0;
    mMoments = later ? kMomentsTried : mMoments;
    mLater = 0;
    return later;
}

// The line passed but the next action fails from where it ends: nothing was played. A stopper that another action changes is that action's early never;
// else the cell at the end of the line is barred for the next action's place and the plan goes to another cell
void Runner::ChainFailed(const Bot::Answer& then, const View& view, s32 start)
{
    const Action& next = *mChainAction;
    mAsk.Log("[core] the line passed, but " + next.Text() + " fails from its end (cell " + std::to_string(mChainCell) + "): verdict " + std::to_string(static_cast<s32>(then.mVerdict)) + ", " + std::to_string(then.mTried.size()) + " tried; nothing was played");
    // (no harm came to him there: he goes, and every width is asked from there)
    const bool harmed = std::any_of(then.mStops.begin(), then.mStops.end(), [](const Bot::Answer::Stop& stop) { return stop.mKind == Bot::StopKind::eAbeDead || stop.mKind == Bot::StopKind::eAbeHurt || stop.mKind == Bot::StopKind::eDrivenDead; });
    // (it is a matter of the moment, and he need not be there yet: he sets out a little later, some times over)
    if (next.IsAMatterOfWhen() && next.WhoDoes() == mChainWho && mMoments < kMomentsTried)
    {
        mMoments++;
        mLater = start + kMomentStep;
        return;
    }
    mLater = 0;
    if (!harmed && next.WhoDoes() == mChainWho)
    {
        mSafeEnds.insert({next.Text(), mChainCell});
        return;
    }
    const Action& action = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])];
    if (TurnsASwitch(action))
    {
        mWhy = "STRANDED: after " + action.Text() + " there is no way on: " + next.Text() + " fails at every start, whichever way";
        mAsk.Log("[core] " + mWhy);
        mFault = true;
        return;
    }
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
    if (!(next.WhoDoes() == mChainWho && BarCell(next, view, mChainCell)))
    {
        SayNever(next, then, false);
    }
}

} // namespace BotCore
