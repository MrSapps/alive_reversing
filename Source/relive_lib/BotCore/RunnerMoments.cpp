#include "Runner.hpp"
#include "WayOn.hpp"
#include "Widen.hpp"
#include <algorithm>

// A line whose end is a matter of the moment is begun later, some times over, and one that was seen to pass from a stop is looked for frame by frame.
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

// Who ended him in the second of two actions is whom the first was to change: the first is of no use from here, else the plan is these two again, without end. What only
// bars the way still (a lift the first one has just called) says nothing against it
void Runner::StrikeOutTheFirst(const Action& next, const Bot::Answer& then)
{
    const Action& first = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])];
    const Facts changes = first.Changes();
    const bool inVain = std::any_of(then.mStops.begin(), then.mStops.end(), [&changes](const Bot::Answer::Stop& stop) {
        const bool ended = stop.mKind == Bot::StopKind::eAbeDead || stop.mKind == Bot::StopKind::eAbeHurt;
        return ended && stop.mBy != ReliveTypes::eNone && std::find(changes.begin(), changes.end(), Changed(NumberOfGuid(stop.mByTlv))) != changes.end();
    });
    if (inVain && &first != &next)
    {
        mNoLine.insert({first.Text(), mAtCell});
        mAsk.Log("[core] " + first.Text() + " is of no use for " + next.Text() + " from here: it ends him all the same");
    }
}

void Runner::AskAgainWhereItIsDone(const Action& action)
{
    mSafeEnds.insert({action.Text(), mChainCell});
    mAsk.Log("[core] " + action.Text() + ": to be asked again from where it is done");
}

// The look saw the end of him where this switch is turned, and he would walk there all the same to ask it again in hand. When the offers hold another action of
// his that turns the same switch and has no never yet (a lock that is slapped and left at once), that one is asked first: this one gets its early never, once.
// When that leaves no plan it is let go (LiftEarlyNevers) and he walks there as before
bool Runner::AnotherTurnsItFirst(const Action& action, const Bot::Answer& then, const View& view)
{
    const Facts turns = action.Changes();
    const auto other = [&](const std::unique_ptr<Action>& offer) {
        const Facts changes = offer->Changes();
        const bool same = std::any_of(turns.begin(), turns.end(), [&changes](const Fact& fact) { return KindOf(fact) == FactKind::eSwitch && std::find(changes.begin(), changes.end(), fact) != changes.end(); });
        const bool said = std::any_of(mNevers.begin(), mNevers.end(), [&offer](const Never& never) { return never.mAction == offer->Text(); });
        return offer.get() != &action && offer->WhoDoes() == action.WhoDoes() && same && !said;
    };
    if (mNothingToChange.count(action.Text()) != 0 || std::none_of(mOffers.All().begin(), mOffers.All().end(), other))
    {
        return false;
    }
    NoteStoppers(then, view);
    NoteTried(action);
    mAsk.Log("[core] " + action.Text() + ": the look saw his end there: first the other action that turns it");
    SayNever(action, then, true);
    return true;
}

// The action turns the switch of the trap door he stands on: where he comes down is no place he was asked to stay in, the way on from there is asked instead
bool Runner::TakesHisFloorAway(const View& view, const Action& action)
{
    const Cell here = view.CellOf(action.WhoDoes());
    const s32 door = here < 0 || static_cast<std::size_t>(here) >= view.Map().Nodes().size() ? -1 : view.Map().Nodes()[static_cast<std::size_t>(here)].mTrapDoor;
    const Facts changes = action.Changes();
    return door >= 0 && std::any_of(changes.begin(), changes.end(), [&](const Fact& change) {
               return KindOf(change) == FactKind::eSwitch && static_cast<s32>(IdOf(change)) == view.Map().Input().mFeatures[static_cast<std::size_t>(door)].mSwitch;
           });
}

// Then the line is over before the floor is gone, or as he comes down: he is in no cell yet, nothing could be asked from there, and nobody looked what became of him. He is
// watched until he stands on another floor; who has him on the way down is the end of the try. Not where the line has taken him off the door by itself
void Runner::WatchHimDown(Bot::Ask& ask, const View& view, const Action& action, std::size_t variant)
{
    const Cell here = view.CellOf(action.WhoDoes());
    if (ask.mLine.empty() || action.WhoDoes().mKind != Who::Kind::eAbe || !TakesHisFloorAway(view, action) || action.EndCell(view, variant) != here)
    {
        return;
    }
    // (as PullLever::DropsHim: the switch as it will be has to open the door)
    const Bot::NavFeature& door = view.Map().Input().mFeatures[static_cast<std::size_t>(view.Map().Nodes()[static_cast<std::size_t>(here)].mTrapDoor)];
    const Facts changes = action.Changes();
    if (door.mCycles || std::find(changes.begin(), changes.end(), SwitchIs(static_cast<u32>(door.mSwitch), door.mStartClosed ? 1 : 0)) == changes.end())
    {
        return;
    }
    ask.mComesDown = [stands = mAsk.Live(HeStands()), onIt = mAsk.Live(OnFloorOf(here))]() { return stands() && !onIt(); };
}

} // namespace BotCore
