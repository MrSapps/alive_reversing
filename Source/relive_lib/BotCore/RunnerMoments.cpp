#include "Runner.hpp"
#include "WayOn.hpp"
#include "Widen.hpp"
#include <algorithm>

// A line whose end is a matter of the moment is begun later, some times over, and one that was seen to pass from a stop is looked for frame by frame.
// And what is asked otherwise when no way does all that is wished of it: the wishes given up, who ends him dealt with first.
namespace BotCore {

static const s32 kMomentsTried = 12; // search: how often a line is begun later
static const s32 kMomentStep = 24; // search: turns between the beginnings of a line when what comes after it is a matter of the moment

// The start of the next of those, after this one (0: that was the last)
s32 Runner::NextMoment(s32 start)
{
    if (mMoments >= kMomentsTried)
    {
        return 0;
    }
    mMoments++;
    return start + kMomentStep;
}

// No line gets past from a later moment: the next one is asked (what stops it comes and goes); after the last it is asked from the first on again, and what comes
// after it then is asked from where he stands. False when it was no later one
bool Runner::NoLaterMoment()
{
    // (it was seen to pass from here at one start, and he is a frame or two later here than the look-ahead was: every start around that one first)
    if (mSeenAt >= 0 && !mFrameByFrame)
    {
        mFrameByFrame = true;
        return true;
    }
    mFrameByFrame = false;
    mSeenAt = -1;
    const bool later = mLater > 0;
    mMoments += later ? 1 : 0;
    mLater = later && mMoments < kMomentsTried ? mLater + kMomentStep : 0;
    return later;
}

static const s32 kFramesAround = 8; // search: to each side of the start it was seen to pass at

Bot::Starts Runner::LaterStarts() const
{
    if (mFrameByFrame)
    {
        return {std::max(0, mSeenAt - kFramesAround), mSeenAt + kFramesAround, 1, 1};
    }
    Bot::Starts starts = Widen::StartsOf(0);
    starts.mFirst += mLater;
    starts.mLast += mLater;
    return starts;
}

// What is asked where a line has ended: the ways on from there, always (a switch is turned for good), or when a Slig is after him there (played on with it, or only
// when a hunter is with him: WayOnFromHere)
std::function<std::shared_ptr<Bot::Ask>(const Bot::Answer*)> Runner::WayOnFromTheEnd(bool always, bool playedOn, bool whenHunted)
{
    return [this, always, playedOn, whenHunted](const Bot::Answer* answer) {
        mWayOn = answer ? std::move(mWayOn) : always || SomebodyIsAfterHim() ? WayOnFromHere(playedOn, whenHunted) : nullptr;
        return mWayOn ? mWayOn->Next(answer) : nullptr;
    };
}

// What hunts on his floor ended him, and it is awake and not after him as the line begins: it goes its own round, and where it stands is a matter of the moment. Two looks
// may catch it in one pause
bool Runner::ByOneOnItsOwnRound(const View& view, const Bot::Answer& answer)
{
    return std::any_of(view.Hunters().begin(), view.Hunters().end(), [&view, &answer](const Hunter& hunter) {
        const bool endedHim = std::any_of(answer.mStops.begin(), answer.mStops.end(), [&hunter](const Bot::Answer::Stop& stop) { return stop.mByTlv == hunter.mGuid; });
        return endedHim && !hunter.mAsleep && !view.IsTrue(Hunts(hunter.mId));
    });
}

bool Runner::Leaves(const Action& action)
{
    const Facts changes = action.Changes();
    return std::any_of(changes.begin(), changes.end(), [](const Fact& fact) { return KindOf(fact) == FactKind::eLeft; });
}

bool Runner::NextLeaves() const
{
    return mHavePlan && mAt < mPlan.mSteps.size() && Leaves(*mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])]);
}

bool Runner::TurnsASwitch(const Action& action)
{
    const Facts changes = action.Changes();
    return std::any_of(changes.begin(), changes.end(), [](const Fact& fact) { return KindOf(fact) == FactKind::eSwitch; });
}

// The hunters and Sligs that ended him: that each of them is another (drawn off, taken over, shot) is what is wanted then
Facts Runner::WhoIsToBeDealtWith(const View& now, const std::vector<Never::Stopper>& stoppers)
{
    Facts who;
    for (const Never::Stopper& stopper : stoppers)
    {
        const bool hunts = std::any_of(now.Hunters().begin(), now.Hunters().end(), [&stopper](const Hunter& hunter) { return hunter.mGuid == stopper.mTlv; });
        const bool slig = std::any_of(now.Sligs().begin(), now.Sligs().end(), [&stopper](const Sligger& s) { return s.mGuid == stopper.mTlv && s.mAlive; });
        if (stopper.mHurts > 0 && (hunts || slig))
        {
            who.push_back(Changed(NumberOfGuid(stopper.mTlv)));
        }
    }
    return who;
}

static const std::size_t kBeforeWhoEndsHim = 2; // search: so many of what is wanted next are looked at before that

// What he waits for at the end of the line comes with somebody who is his end (a lift with a Slig on it): he is to be drawn off, or he gets out of its way
void Runner::WantWhoEndsHimDealtWith(const View& now, std::vector<Wanted>& wanted) const
{
    for (const Fact& who : mEndsBeforeTheWait ? WhoIsToBeDealtWith(now, mStoppers) : Facts())
    {
        wanted.insert(wanted.begin() + static_cast<std::ptrdiff_t>(std::min(wanted.size(), kBeforeWhoEndsHim)), {who, mFind});
    }
}

static bool NeedsHimThere(const Action& action, Place there)
{
    const Facts needs = action.Needs();
    return std::find(needs.begin(), needs.end(), In(Who::Abe(), there)) != needs.end();
}

// Every way of the action failed with the wishes kept and some try was stopped by one: the same step again from the narrowest width without
// them (the plan then has the action that makes it again, e.g. the birds restored after the lever). The wishes of the next action's needs go first;
// a Slig that noticed him (Calm) only when every width of every way is used up. False when there was no such wish.
bool Runner::GiveUpTheWishes(const Action& action, const View& view, bool calm)
{
    const Facts wishes = WishesOf(view, action);
    const bool any = std::any_of(wishes.begin(), wishes.end(), [calm](const Fact& f) { return (KindOf(f) == FactKind::eCalm) == calm; });
    if (!any || !(calm ? mCalmWishes && mCalmBroke : mWishes && mNeedBroke))
    {
        return false;
    }
    // (doves come back only when he has left their screen, and then this is the step that brings him there again: while somebody stands by the portal who scares them off it is no use
    // to go there without them. What has to change is that one)
    Place there;
    const bool goesThere = action.Destination(there) && mAt + 1 < mPlan.mSteps.size() && NeedsHimThere(*mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt + 1])], there);
    if (!calm && mScaredThere && goesThere)
    {
        return false;
    }
    (calm ? mCalmWishes : mWishes) = false;
    NoteApart(action, calm ? Facts() : wishes);
    mBadVariants.clear();
    mVariant = 0;
    mStage = 0;
    // (another way was taken while some gaits of the first broke the wish: without it they may do, so the first way is asked again before that one)
    std::for_each(mDearEdges.begin(), mDearEdges.end(), [](DearEdge& dear) { dear.mInForce = false; });
    view.SetDearEdges(DearEdges());
    mAsk.Log("[core] " + action.Text() + ": no way keeps what " + (calm ? "a Slig that does not know of him" : "the next action needs") + " : asked again without it (the plan makes it again after)");
    return true;
}

} // namespace BotCore
