#include "../Domain.hpp"
#include "../Actions/TaskBase.hpp"
#include "../BeatWay.hpp"
#include "../FollowBelow.hpp"
#include "../FartFlight.hpp"
#include "../ZCrossing.hpp"
#include "../ThrowArc.hpp"
#include "../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../Planner/DomainHelpers.hpp"

namespace Bot {

bool Domain::WalkedPast(const NavGraph& nav, const World& world, const Entity& slig, s32 x, s32 y)
{
    return slig.mInputs[kSligShootsPossessed] == 0 && AlarmCams(nav, world).count(nav.CameraOf(x, y - 5)) != 0;
}

bool Domain::LiftStopWakes(const NavInput& in, const Entity& slig)
{
    const s32 reach = slig.mInputs[2] * NavGraph::GridStep(slig.mHalf);
    for (const NavFeature& stop : in.mFeatures)
    {
        const s32 mid = (stop.mX1 + stop.mX2) / 2;
        if (stop.mKind == FeatureKind::eLiftStop && stop.mHalf == slig.mHalf && reach > 0 && std::abs(slig.mY2 - stop.mY1) <= 40 && std::abs(slig.CentreX() - mid) <= reach &&
            slig.CentreX() / in.mCamW == mid / in.mCamW && (slig.mY2 - 5) / in.mCamH == (stop.mY1 - 5) / in.mCamH)
        {
            return true;
        }
    }
    return false;
}

// (Domain.hpp) AO, a grenade thrown at a Slig from off its screen (Domain::GrenadeShot::mOffScreen): the walk in onto that screen from
// where he stands, or from a cell or two along his floor towards it (the throw is from the next screen's last two cells:
// from the one before last there is no edge across from where he is). -1: none.
// (or, thrown from the screen over the Slig's, the way off the end of his floor down onto it, so long as he does not come
// down in the blast where it goes off: landX, on the Slig's floor)
s32 Domain::WayOntoScreen(const NavGraph& nav, s32 cur, s32 sligCam, bool half, s32 landX)
{
    if (cur < 0)
    {
        return -1;
    }
    const NavNode& at = nav.Nodes()[cur];
    const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
    s32 best = -1;
    for (std::size_t i = 0; i < nav.Edges().size(); i++)
    {
        const NavEdge& e = nav.Edges()[i];
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        const bool down = e.mKind == EdgeKind::eFall && to.mY > from.mY && (landX < 0 || std::abs(to.mX - landX) * (half ? 2 : 1) > ThrowArc::kGrenadeKillX);
        // (a walk in: he stops two cells past the edge's cell, the sneak to the one after it carried on a step by the screen's change;
        // not where the blast gets him there with his back to it, GrenadeSligTask::TurnsFromBlast. The Rupture Farms return's path 7:
        // thrown at Slig#6008 from 2663,1275 to go off at 3452, in from 3312 he stood at 3362 facing it, 88 off, and the blast killed
        // him with the Slig, six times.)
        const s32 cell = NavGraph::GridStep(half);
        const s32 stand = to.mX + (landX >= to.mX ? 2 : -2) * cell;
        const bool walk = e.mKind == EdgeKind::eWalk && (landX < 0 || std::abs(stand - landX) * (half ? 2 : 1) > ThrowArc::kGrenadeKillX);
        if ((!walk && !down) || nav.CameraOf(to.mX, to.mY - 5) != sligCam || nav.CameraOf(from.mX, from.mY - 5) != cam || from.mHalf != at.mHalf ||
            std::abs(from.mY - at.mY) > 5 || std::abs(from.mX - at.mX) > 2 * NavGraph::GridStep(half))
        {
            continue;
        }
        // (a walk in before a way down)
        const bool walkBest = best >= 0 && nav.Edges()[static_cast<std::size_t>(best)].mKind == EdgeKind::eWalk;
        if (best < 0 || (walkBest == (e.mKind == EdgeKind::eWalk) && std::abs(from.mX - at.mX) < std::abs(nav.Nodes()[nav.Edges()[static_cast<std::size_t>(best)].mFrom].mX - at.mX)) ||
            (!walkBest && e.mKind == EdgeKind::eWalk))
        {
            best = static_cast<s32>(i);
        }
    }
    return best;
}

// NavInput::mLiftsStay: onto the stop of a lift that isn't there now, and that no mover brings there: not until the lift has
// been brought there (Key::LiftAt, "Bring the lift"). Joined in a region with the floor, it was planned on and the way
// refused (EdgeCostFn): Scrabania's path 6, ridden east by the bottom stop at 1757 of the lift that stood at 797.
bool OntoLiftAway(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    if (e.mKind == EdgeKind::eLift || to.mLiftStop < 0 || (from.mLiftStop >= 0 && NavGraph::SameShaft(nav.Input().mFeatures[from.mLiftStop], nav.Input().mFeatures[to.mLiftStop])))
    {
        return false;
    }
    const NavFeature& stop = nav.Input().mFeatures[to.mLiftStop];
    // (AE, saving them: the same for a lift a mover takes to a middle stop, as no one calls an AE lift either. FeeCo's path
    // 4: the lift of 176, at 680 and taken to 920 by the lever of 175, was planned to be got onto at its bottom stop at
    // 1140 from the portal's floor, over the Slogs' floor, and the rescues of #12000 and #13000 tried from there)
    bool aeMover = false;
    for (const std::array<s32, 2>& m : std::vector<std::array<s32, 2>>{})
    {
        aeMover = aeMover || nav.Input().mFeatures[static_cast<std::size_t>(m[1])].mB == stop.mB;
    }
    // (AE, saving them, the Brewery's path 9 (Zulag 11): the lift of 1175..1251 stays where it was ridden to, and the way back
    // up by the door of 1962,1500 comes out at 662,460 above it. Taken with the lift down at 1140, he was shut in up there
    // for good: "the lift is on its way to 1187,460", "the exit didn't lead out of the path", every run from brewery_9.)
    if (!nav.Input().mLiftsStay && !aeMover)
    {
        return false;
    }
    // (its stops have the switch of a mover that never sends it: up there it is only where it was ridden to)
    return (stop.mSwitch <= 1) && !world.LiftAtStop(stop.mX1, stop.mX2, to.mY, stop.mA != 0);
}

// (Domain.hpp) The zone that sets a spawner's switch: an invisible switch's that sets it on (mA 0), at the spawner's size or any
bool ZoneSetsSpawner(const NavInput& in, const Entity& spawner)
{
    for (const NavFeature& z : in.mFeatures)
    {
        if (z.mKind == FeatureKind::eSwitchZone && z.mA == 0 && z.mSwitch == spawner.mSwitch && (z.mAnyScale || z.mHalf == spawner.mHalf))
        {
            return true;
        }
    }
    return false;
}

bool Domain::NearWay(const NavGraph& nav, const std::vector<s32>& way)
{
    if (static_cast<s32>(way.size()) > kNearWayEdges)
    {
        return false;
    }
    for (s32 idx : way)
    {
        if (nav.Edges()[static_cast<std::size_t>(idx)].mKind == EdgeKind::ePortal)
        {
            return false;
        }
    }
    return true;
}

} // namespace Bot
