#include "Owner.hpp"
#include "Explain.hpp"
#include <algorithm>

// What a held Slig is worth doing before it is let go: the Sligs that stopped tries (a never's stoppers) and are alive. Each is a goal of its own, Dead(id),
// planned with the Slig held throughout (what lets it go is not offered) and played like any goal: the game says whether it works.
namespace BotCore {

static const s32 kAsleepLast = 100000; // search: a sleeping Slig comes after every awake one (a rank, not a cost)

// The Slig Abe holds now (0: none)
static u32 HeldId(const View& view)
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

void Owner::NoteWorth(const View& view)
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

// On the way out alone: the living Sligs of the screens his way goes over. He would learn of each only as it kills him there, and the Slig he holds may be gone by then
void Owner::NoteThoseOnHisWay(const View& view)
{
    const std::vector<Cell> outs = view.CellsOf({PlaceKind::eExit, static_cast<u32>(mExit)});
    const auto out = std::find_if(outs.begin(), outs.end(), [&view](Cell cell) { return view.WalkFrames(view.CellOf(Who::Abe()), cell) >= 0; });
    for (const s32 at : out == outs.end() ? std::vector<s32>() : view.WayEdges(view.CellOf(Who::Abe()), *out))
    {
        const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(view.Map().Edges()[static_cast<std::size_t>(at)].mTo)];
        for (const Sligger& slig : view.Sligs())
        {
            if (slig.mAlive && !slig.mHeld && slig.mCamera == view.Map().CameraOf(node.mX, node.mY))
            {
                AddWorth(Dead(slig.mId));
            }
        }
    }
}

// The Runner is at a boundary with a Slig held and the list not looked at: it waits one turn (no next action begins) for the owner to look
bool Owner::PauseForWorth(const View& view) const
{
    return mCheckWorth && !mSubGoal && !OnTheWayOut() && HeldId(view) != 0;
}

// At each turn: a Slig newly held (or a goal of the list done with it still held) is the time to look at the list, where nothing is asked or played
void Owner::LookAtHeld(const View& view)
{
    if (HeldId(view) != mHeld)
    {
        mHeld = HeldId(view);
        mCheckWorth = mHeld != 0;
        if (mCheckWorth && mExitGoal && !mSaves)
        {
            NoteThoseOnHisWay(view);
        }
    }
    if (mCheckWorth && !OnTheWayOut() && !mSubGoal && mRunner && mRunner->AtBoundary())
    {
        mCheckWorth = false;
        TakeWorth(view);
    }
}

// A goal of mWorth with a plan that keeps the held Slig: the cheapest is taken (false when there is none)
bool Owner::TakeWorth(const View& view)
{
    if (HeldId(view) == 0)
    {
        return false;
    }
    mPort.Log("[core] Slig#" + std::to_string(HeldId(view)) + " is held: " + std::to_string(mWorth.size()) + " goals on the list");
    const Runner::Finder keepsIt = [this](const View& v, Offers& offers) {
        mFind(v, offers);
        offers.DropEndsOfPossession();
    };
    Offers probe;
    keepsIt(view, probe);
    const Facts world = WorldOf(view);
    const Fact* chosen = nullptr;
    s32 best = -1;
    for (const Fact& goal : mWorth)
    {
        const bool failed = std::any_of(mWorthFailed.begin(), mWorthFailed.end(), [&](const Failed& f) { return f.mFact == goal && f.mWorld == world; });
        if (failed || view.IsTrue(goal) || goal == Dead(HeldId(view)))
        {
            continue;
        }
        const Bot::Goap::Plan plan = Plan().Make(view, {goal}, probe, {});
        const bool asleep = std::any_of(view.Sligs().begin(), view.Sligs().end(), [&](const Sligger& s) { return Dead(s.mId) == goal && !s.mAwake; });
        const s32 rank = plan.mCost + (asleep ? kAsleepLast : 0);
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
    mCurrent.reset();
    return true;
}

} // namespace BotCore
