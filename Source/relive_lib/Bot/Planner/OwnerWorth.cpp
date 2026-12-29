#include "../Run/Owner.hpp"
#include "Explain.hpp"
#include <algorithm>

// What a held Slig is worth doing before it is let go: the Sligs that stopped tries (a never's stoppers) and are alive. Each is a goal of its own, Dead(id),
// planned with the Slig held throughout (what lets it go is not offered) and played like any goal: the game says whether it works.
namespace BotCore {

static const s32 kAsleepLast = 100000; // search: a sleeping Slig comes after every awake one (a rank, not a cost)

// The Slig Abe holds now (0: none)
static u32 HeldId(const WorldView& view)
{
    for (const Sligger& slig : view.Sligs())
    {
        if (slig.mHeld)
        {
            return slig.mId;
        }
    }
    return 0;
}

void Owner::AddWorth(const Fact& fact)
{
    if (std::find(mWorth.begin(), mWorth.end(), fact) == mWorth.end())
    {
        mWorth.push_back(fact);
    }
}

void Owner::NoteWorth(const WorldView& view)
{
    // (a lock opens to a Slig's voice only: the one he holds may be the last)
    for (const Lever& lever : view.Levers())
    {
        if (lever.mKind == Lever::Kind::eLock)
        {
            AddWorth(SwitchIs(lever.mSwitch, lever.mValueAfterPull));
        }
    }
    // Every other living Slig of the path is worth a shot while one is held (the game says whether it can be done): the user's rule, no stopper needed.
    // On the way out alone only those that stood in it
    for (const Sligger& slig : view.Sligs())
    {
        // (one whose screen is not loaded yet counts too: its floor is known from the path's data)
        if (mSaves && slig.mAlive && !slig.mHeld && slig.mFloorCell >= 0)
        {
            AddWorth(Dead(slig.mId));
        }
    }
    // (and a kennel on his screen that is set going: its Slogs come at him)
    for (const Kennel& kennel : view.Kennels())
    {
        if (view.IsTrue(SwitchIs(kennel.mSwitch, 1)) && view.ScreenOfCell(kennel.mCell) == view.ScreenOfCell(view.CellOf(Who::Abe())))
        {
            AddWorth(Dead(kennel.mId));
        }
    }
    for (const Never& never : mRunner->Nevers())
    {
        for (const Never::Stopper& stopper : never.mStoppers)
        {
            for (const Sligger& slig : view.Sligs())
            {
                const Fact dead = Dead(slig.mId);
                if (slig.mAlive && NumberOfGuid(stopper.mTlv) == slig.StopperKey() && std::find(mWorth.begin(), mWorth.end(), dead) == mWorth.end())
                {
                    mWorth.push_back(dead);
                    mPort.Log("[core] worth doing with a held Slig: " + FactText(dead));
                }
            }
            for (const Kennel& kennel : view.Kennels())
            {
                if (NumberOfGuid(stopper.mTlv) == NumberOfGuid(kennel.mGuid))
                {
                    AddWorth(Dead(kennel.mId));
                }
            }
            // (and the hunters that did: a Slog falls to a shot)
            for (const Hunter& hunter : view.Hunters())
            {
                if (!hunter.mEatsMeat && NumberOfGuid(stopper.mTlv) == NumberOfGuid(hunter.mGuid))
                {
                    AddWorth(Dead(hunter.mId));
                }
            }
        }
    }
}

// The Slig he holds gets to where it can shoot that one only by a lift: the lift stays where the Slig got off it, and his own way may want it
static bool OnlyByALift(const WorldView& view, u32 target)
{
    bool byALift = false;
    for (const Sligger& held : view.Sligs())
    {
        for (const Cell cell : held.mHeld ? view.CellsOf({PlaceKind::eShootFrom, target}) : std::vector<Cell>())
        {
            const std::vector<s32> way = view.SligsWay(held.mFloorCell, cell);
            const bool rides = std::any_of(way.begin(), way.end(), [&view](s32 edge) { return view.Map().Edges()[static_cast<std::size_t>(edge)].mKind == Bot::EdgeKind::eLift; });
            if (!rides && (!way.empty() || cell == held.mFloorCell))
            {
                return false;
            }
            byALift = byALift || rides;
        }
    }
    return byALift;
}

// Who stands alive on the screens that the map's way from his cell (or another) to a place passes (to the first cell of it that he has a way to): Dead(id) of each, but not
// one that would cost him a lift
Facts Owner::OnTheWayTo(const WorldView& view, Place place, Cell from)
{
    Facts found;
    const Cell here = from >= 0 ? from : view.CellOf(Who::Abe());
    for (const Cell cell : view.CellsOf(place))
    {
        const std::vector<s32> way = here >= 0 ? view.WayEdges(here, cell) : std::vector<s32>();
        const auto passed = [&](Cell at) {
            return at >= 0 && std::any_of(way.begin(), way.end(), [&](s32 edge) { return view.ScreenOfCell(view.Map().Edges()[static_cast<std::size_t>(edge)].mTo) == view.ScreenOfCell(at); });
        };
        for (const Sligger& slig : view.Sligs())
        {
            if (slig.mAlive && !slig.mHeld && passed(slig.mFloorCell) && !OnlyByALift(view, slig.mId))
            {
                found.push_back(Dead(slig.mId));
            }
        }
        for (const Hunter& hunter : view.Hunters())
        {
            if (!hunter.mEatsMeat && passed(hunter.mCell) && !OnlyByALift(view, hunter.mId))
            {
                found.push_back(Dead(hunter.mId));
            }
        }
        for (const Kennel& kennel : view.Kennels())
        {
            if (passed(kennel.mCell))
            {
                found.push_back(Dead(kennel.mId));
            }
        }
        if (!way.empty())
        {
            break;
        }
    }
    return found;
}

// With only the way out wanted nothing is worth a shot that stopped nothing yet, but who stands on the way to the goal in hand will: the plan for it from here
// says where he is to go, and they are shot before the Slig is let go (once it is, they are his to pass unarmed)
void Owner::NoteWorthOnTheWay(const WorldView& view)
{
    // (the Mudokons wanted too: every living Slig is on the list already. What hunts and the kennels on the way to each of those left and from it to its portal are not)
    for (const Fact& open : Wanted(view))
    {
        const auto mud = std::find_if(view.Mudokons().begin(), view.Mudokons().end(), [&open](const Mudokon& m) { return m.mId == IdOf(open); });
        Facts found = OnTheWayTo(view, {PlaceKind::eHello, mud->mId});
        for (const Portal& portal : view.Portals())
        {
            const Facts there = OnTheWayTo(view, {PlaceKind::eChant, portal.mId}, mud->mCell);
            found.insert(found.end(), there.begin(), there.end());
        }
        std::for_each(found.begin(), found.end(), [this](const Fact& dead) { AddWorth(dead); });
    }
    if (mSaves || (!mExitGoal && !mCurrent))
    {
        return;
    }
    PossibleActions all;
    mFind(view, all);
    const Bot::Goap::Plan plan = Plan().Make(view, {mExitGoal ? Left(mExit) : mCurrent->mFact}, all, {});
    for (const s32 step : plan.mSteps)
    {
        // (and the switches it turns: a Slig he holds may be able to pull that lever, on a floor he would be shot on)
        for (const Fact& change : all.All()[static_cast<std::size_t>(step)]->ExpectedResult())
        {
            if (KindOf(change) == FactKind::eSwitch)
            {
                AddWorth(change);
            }
        }
        Place place;
        for (const Fact& dead : all.All()[static_cast<std::size_t>(step)]->Destination(place) ? OnTheWayTo(view, place) : Facts())
        {
            if (std::find(mWorth.begin(), mWorth.end(), dead) == mWorth.end())
            {
                mWorth.push_back(dead);
                mPort.Log("[core] worth doing with a held Slig, it stands on the way: " + FactText(dead));
            }
        }
    }
}

// The Runner is at a boundary with a Slig held and the list not looked at: it waits one turn (no next action begins) for the owner to look
bool Owner::PauseForWorth(const WorldView& view) const
{
    return mCheckWorth && !mSubGoal && !OnTheWayOut() && HeldId(view) != 0;
}

// At each turn: a Slig newly held (or a goal of the list done with it still held) is the time to look at the list, where nothing is asked or played
void Owner::LookAtHeld(const WorldView& view)
{
    if (HeldId(view) != mHeld)
    {
        mHeld = HeldId(view);
        mCheckWorth = mHeld != 0;
        mTakenFor.reset();
    }
    if (mCheckWorth && !OnTheWayOut() && !mSubGoal && mRunner && mRunner->AtBoundary())
    {
        mCheckWorth = false;
        NoteWorthOnTheWay(view);
        TakeWorth(view);
    }
}

// A goal of mWorth with a plan that keeps the held Slig: the cheapest is taken (false when there is none)
bool Owner::TakeWorth(const WorldView& view)
{
    if (HeldId(view) == 0)
    {
        return false;
    }
    mPort.Log("[core] Slig#" + std::to_string(HeldId(view)) + " is held: " + std::to_string(mWorth.size()) + " goals on the list");
    const Runner::Finder keepsIt = [this](const WorldView& v, PossibleActions& offers) {
        mFind(v, offers);
        offers.DropEndsOfPossession();
    };
    PossibleActions probe;
    keepsIt(view, probe);
    // (what he took it over for comes first, where only the way out is wanted: shooting may take it where it can not come back from. But for a kennel of the list:
    // its Slogs come as he goes by. Not one that only that goal's own switch sets going)
    const std::optional<Goal> wanted = mCurrent ? mCurrent : mTakenFor;
    const bool forThis = !mSaves && wanted && !view.IsTrue(wanted->mFact) && Plan().Make(view, {wanted->mFact}, probe, {}).mFound;
    const auto comesFirst = [&](const Fact& goal) { return std::any_of(view.Kennels().begin(), view.Kennels().end(), [&](const Kennel& kennel) { return Dead(kennel.mId) == goal && !(SwitchIs(kennel.mSwitch, 1) == wanted->mFact); }); };
    const Facts world = WorldOf(view);
    const Fact* chosen = nullptr;
    s32 best = -1;
    for (const Fact& goal : mWorth)
    {
        const bool failed = std::any_of(mWorthFailed.begin(), mWorthFailed.end(), [&](const Failed& f) { return f.mFact == goal && f.mWorld == world; });
        if (failed || view.IsTrue(goal) || goal == Dead(HeldId(view)) || (forThis && !comesFirst(goal)))
        {
            continue;
        }
        const Bot::Goap::Plan plan = Plan().Make(view, {goal}, probe, {});
        const bool asleep = std::any_of(view.Sligs().begin(), view.Sligs().end(), [&](const Sligger& s) { return Dead(s.mId) == goal && !s.mAwake; });
        // (a hunter is shot after the Sligs: until then it may be set on one)
        const bool hound = std::any_of(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& h) { return Dead(h.mId) == goal && !h.mEatsMeat; });
        const s32 rank = plan.mCost + (asleep || hound ? kAsleepLast : 0);
        if (!plan.mFound)
        {
            mPort.Log("[core] worth: " + FactText(goal) + " with Slig#" + std::to_string(HeldId(view)) + ": no plan: " + plan.mMiss + ExplainNeeds(view, probe, {goal}, {}));
        }
        if (plan.mFound && (best < 0 || rank < best))
        {
            best = rank;
            chosen = &goal;
        }
    }
    if (!chosen)
    {
        return false;
    }
    mSubFact = *chosen;
    mPort.Log("[core] with the held Slig: " + FactText(mSubFact) + " first, cost " + std::to_string(best));
    Begin(view, mSubFact, keepsIt, true);
    mSubGoal = true;
    mLookedAside = true;
    mTakenFor = forThis ? wanted : std::nullopt;
    mCurrent.reset();
    return true;
}

} // namespace BotCore
