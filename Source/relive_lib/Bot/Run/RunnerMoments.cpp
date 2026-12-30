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
bool Runner::ByOneOnItsOwnRound(const WorldView& view, const Bot::Answer& answer)
{
    return std::any_of(view.Hunters().begin(), view.Hunters().end(), [&view, &answer](const Hunter& hunter) {
        const bool endedHim = std::any_of(answer.mStops.begin(), answer.mStops.end(), [&hunter](const Bot::Answer::Stop& stop) { return stop.mByTlv == hunter.mGuid; });
        return endedHim && !hunter.mAsleep && !view.IsTrue(Hunts(hunter.mId));
    });
}

bool Runner::Leaves(const Action& action)
{
    const Facts changes = action.ExpectedResult();
    return std::any_of(changes.begin(), changes.end(), [](const Fact& fact) { return KindOf(fact) == FactKind::eLeft; });
}

bool Runner::NextLeaves() const
{
    return mHavePlan && mAt < mPlan.mSteps.size() && Leaves(*mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])]);
}

bool Runner::TurnsASwitch(const Action& action)
{
    const Facts changes = action.ExpectedResult();
    return std::any_of(changes.begin(), changes.end(), [](const Fact& fact) { return KindOf(fact) == FactKind::eSwitch; });
}

// It takes a body that does not live through being let go (the action that ends that possession says so: Oddysee's Sligs): what is wanted of it is done while it is held. Not
// where the plan lets it go at once: it is taken to be dead
bool Runner::TakesForGood(const Action& action) const
{
    const std::vector<std::unique_ptr<Action>>& all = mOffers.All();
    for (std::size_t i = mAt; i + 1 < mPlan.mSteps.size(); i++)
    {
        if (all[static_cast<std::size_t>(mPlan.mSteps[i])].get() == &action && all[static_cast<std::size_t>(mPlan.mSteps[i + 1])]->EndsPossession())
        {
            return false;
        }
    }
    const Fact dead = Dead(action.TakesSlig());
    return action.TakesSlig() != 0 && std::any_of(mOffers.All().begin(), mOffers.All().end(), [&](const std::unique_ptr<Action>& other) {
        const Facts changes = other->ExpectedResult();
        return other->EndsPossession() && other->WhoDoes() == Who::Slig(action.TakesSlig()) && std::find(changes.begin(), changes.end(), dead) != changes.end();
    });
}

// What is looked for from the world after such a take is done with the body: to let it go and walk is no way on, the body is lost by that
void Runner::OnlyWhileHeld(std::vector<Wanted>& wanted) const
{
    if (!TakesForGood(mChainAction ? *mChainAction : *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])]))
    {
        return;
    }
    for (Wanted& goal : wanted)
    {
        goal.mFind = [find = goal.mFind](const WorldView& view, PossibleActions& offers) {
            find(view, offers);
            offers.DropEndsOfPossession();
        };
    }
}

// Not to be taken back once it is done: a way on is asked for before it
bool Runner::IsForGood(const Action& action) const
{
    return TurnsASwitch(action) || TakesForGood(action);
}

// The lever of a trap door that shuts by itself: the way on that was seen through it is gone while he thinks about another
bool Runner::OpensForAMoment(const Action& action, const WorldView& view)
{
    const Facts changes = action.ExpectedResult();
    const std::vector<Bot::NavFeature>& features = view.Map().Input().mFeatures;
    return std::any_of(features.begin(), features.end(), [&changes](const Bot::NavFeature& door) {
        return door.mKind == Bot::FeatureKind::eTrapDoor && door.mB > 0 && door.mSwitch > 1 && std::any_of(changes.begin(), changes.end(), [&door](const Fact& change) { return change.mKey == SwitchIs(door.mSwitch, 1).mKey; });
    });
}

// A body has no way on where he would take it, and holding it he throws nothing: what hunts and he can still throw at is dealt with before. Not only who ended it there: a
// living Slog somewhere else holds a kennel back that it is to empty (Oddysee's Rupture Farms, path 8). An early never: over with each of them that is gone, and let go when
// it leaves no plan. False: there is none, or it was let go once
bool Runner::ThrowsBeforeHeTakes(const Action& action, const WorldView& view, const Bot::Answer& then)
{
    std::vector<Never::Stopper> hunters;
    for (const Hunter& hunter : mNothingToChange.count(action.Text()) != 0 ? std::vector<Hunter>() : view.Hunters())
    {
        if (std::any_of(view.Targets().begin(), view.Targets().end(), [&hunter](const Target& target) { return target.mStopKey == NumberOfGuid(hunter.mGuid); }))
        {
            Never::Stopper stopper;
            stopper.mGuid = stopper.mTlv = hunter.mGuid; // (its place in the path's data: that it runs about is no change of it)
            stopper.mKey = KeyOf(stopper);
            hunters.push_back(stopper);
        }
    }
    if (hunters.empty())
    {
        return false;
    }
    mStoppers = hunters;
    mAsk.Log("[core] after " + action.Text() + " the body has no way on: " + std::to_string(hunters.size()) + " that hunt can be thrown at before");
    SayNever(action, then, true);
    return true;
}

// What comes after such a take is the end of the body, or nothing: he throws first, and with nothing left to throw at he takes it all the same (a look that fails costs asks and
// not the room). False: it was no such take
bool Runner::BodyHasNoWayOn(const Action& action, const WorldView& view, const Bot::Answer& then, bool harmed)
{
    const bool forGood = TakesForGood(action);
    mNoWayOnAsked = mNoWayOnAsked || (forGood && !(harmed && ThrowsBeforeHeTakes(action, view, then)));
    return forGood;
}

// The hunters and Sligs that ended him: that each of them is another (drawn off, taken over, shot) is what is wanted then
Facts Runner::WhoIsToBeDealtWith(const WorldView& now, const std::vector<Never::Stopper>& stoppers)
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
void Runner::WantWhoEndsHimDealtWith(const WorldView& now, std::vector<Wanted>& wanted) const
{
    for (const Fact& who : mEndsBeforeTheWait ? WhoIsToBeDealtWith(now, mStoppers) : Facts())
    {
        wanted.insert(wanted.begin() + static_cast<std::ptrdiff_t>(std::min(wanted.size(), kBeforeWhoEndsHim)), {who, mFind});
    }
}

static bool NeedsHimThere(const Action& action, Place there)
{
    const Facts needs = action.Preconditions();
    return std::find(needs.begin(), needs.end(), In(Who::Abe(), there)) != needs.end();
}

// Doves come back only when he has left their screen, and then this is the step that brings him there again: while somebody stands by the portal who scares them off it is no use to go
// there without them, all the way or to a stop on their screen, from where nothing keeps them any more. What has to change is that one
bool Runner::AnotherScaresTheDoves(const Action& action) const
{
    Place there;
    return mScaredThere && action.Destination(there) && mAt + 1 < mPlan.mSteps.size() && NeedsHimThere(*mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt + 1])], there);
}

// Every way of the action failed with the wishes kept and some try was stopped by one: the same step again from the narrowest width without
// them (the plan then has the action that makes it again, e.g. the birds restored after the lever). The wishes of the next action's needs go first;
// a Slig that noticed him (Calm) only when every width of every way is used up. False when there was no such wish.
bool Runner::GiveUpTheWishes(const Action& action, const WorldView& view, bool calm)
{
    const Facts wishes = WishesOf(view, action);
    const bool any = std::any_of(wishes.begin(), wishes.end(), [calm](const Fact& f) { return (KindOf(f) == FactKind::eCalm) == calm; });
    if (!any || !(calm ? mCalmWishes && mCalmBroke : mWishes && mNeedBroke))
    {
        return false;
    }
    if (!calm && AnotherScaresTheDoves(action))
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

// A Slig noticed him in the first turn of every try, whenever he was to set out: it sees him where he stands, and no way of going keeps it from that
bool Runner::SeenWhereHeStands(const Bot::Answer& answer)
{
    return !answer.mStops.empty() && std::all_of(answer.mStops.begin(), answer.mStops.end(), [](const Bot::Answer::Stop& stop) { return stop.mKind == Bot::StopKind::eKeepBroken && stop.mFrame <= 1; });
}

// Who ended him in the second of two actions is whom the first was to change: the first is of no use from here, else the plan is these two again, without end. What only
// bars the way still (a lift the first one has just called) says nothing against it
void Runner::StrikeOutTheFirst(const Action& next, const Bot::Answer& then)
{
    const Action& first = *mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt])];
    const Facts changes = first.ExpectedResult();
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
bool Runner::AnotherTurnsItFirst(const Action& action, const Bot::Answer& then, const WorldView& view)
{
    const Facts turns = action.ExpectedResult();
    const auto other = [&](const std::unique_ptr<Action>& offer) {
        const Facts changes = offer->ExpectedResult();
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

} // namespace BotCore
