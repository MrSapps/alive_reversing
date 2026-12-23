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
#include "DomainHelpers.hpp"

namespace BotAe {

u32 NarrowBeatLanding(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    // (not into a shadow: he is not seen there wherever it is. Zulag 9's first level, "hop off the edge of your
    // platform to land in the shadows while the Slig's back is turned", down by the Slig of 500..576.)
    // (AO the same, with its map's beats: Scrabania's path 1, out of the well onto the floor of the bell, by the Slig
    // of 3412..3462)
    // (and out of a well, whichever way it throws him: Scrabania's path 1, up out of the well at 3600,785 onto the
    // floor of the bell, into that Slig's beat)
    // (nor where he ends hung from the end of its floor: not level with it there, he is not seen (Slig::VOnSameYLevel); Domain::LandsBySlig the same)
    if ((to.mY <= from.mY + 30 && e.mKind != EdgeKind::eWell) || to.mHidden || to.mHiddenStill || e.mHung)
    {
        return 0;
    }
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mHalf != to.mHalf || slig.mBeatMax <= slig.mBeatMin || world.mFleechKilled.count(slig.mId) != 0)
        {
            continue;
        }
        const s32 cell = NavGraph::GridStep(slig.mHalf);
        const s32 at = Domain::SligNode(nav, slig);
        // (its bounds: it turns two cells short of each, Slig::Brain_21_Walking, so within six cells it walks two
        // at most. Into the bounds themselves: one beside them is got to as its back is turned, Zulag 9's first level,
        // the hop from 587,340 to 487 by the Slig of 500..576.)
        if (at >= 0 && nav.Nodes()[at].mLine == to.mLine && slig.mBeatMax - slig.mBeatMin <= 6 * cell && to.mX >= slig.mBeatMin && to.mX <= slig.mBeatMax)
        {
            // (nor with a shadow by the beat on that floor: he goes from it to it as the Slig turns, GoToTask. Zulag
            // 9's sixth level, "drop and immediately sneak one step forward to the shadow. When the Slig passes you,
            // sneak right to the shadow beside the SoulStorm Brew Machine".)
            bool shade = false;
            for (const NavNode& n : nav.Nodes())
            {
                shade = shade || (n.mLine == to.mLine && (n.mHidden || n.mHiddenStill) && n.mX >= slig.mBeatMin - 2 * cell && n.mX <= slig.mBeatMax + 2 * cell);
            }
            if (!shade)
            {
                return slig.mId;
            }
        }
    }
    return 0;
}

// AO, saving them: the Sligs awake on floor `line` whose beats on their own screen go over a cell of x1..x2 of it (not `skip`) that is
// out of the shadows, other than a pair of them on that floor and screen. A run along such a beat, or a stand there to throw from, is in its sight with no time to wait for its back.
std::vector<u32> BeatSligsOver(const NavGraph& nav, const World& world, const Domain& d, s32 line, bool half, s32 x1, s32 x2, s32 skip)
{
    std::vector<u32> out;
    const std::vector<NavNode>& nodes = nav.Nodes();
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mHalf != half || slig.mBeatMax <= slig.mBeatMin ||
            world.mFleechKilled.count(slig.mId) != 0 || d.mStart.Has({Key::Mud(slig.mId), 2}))
        {
            continue;
        }
        const s32 at = Domain::SligNode(nav, slig);
        if (at < 0 || nodes[at].mLine != line)
        {
            continue;
        }
        const s32 cam = nav.CameraOf(nodes[at].mX, nodes[at].mY - 5);
        // (not one of a pair awake on one floor of one screen: that stretch is walked dearly with them alive, as the Cross builder's
        // pair rule has it, their take-overs being from past it. RuptureFarms' return path 9: the pair of 315..565,796 by the way out,
        // the running jump from 290 up to 515,698; with them dead first the plan opened the lock with one of them, not with the other
        // that sets the Slog on Slig#3002, and the two Mudokons were lost on every seed.)
        bool pair = false;
        for (const Entity& o : world.mEntities)
        {
            const s32 oAt = &o != &slig && o.mKind == EntityKind::eSlig && !o.mGone && o.mSwitch <= 1 && o.mState != 1 && o.mHalf == half ? Domain::SligNode(nav, o) : -1;
            pair = pair || (oAt >= 0 && nodes[oAt].mLine == line && nav.CameraOf(nodes[oAt].mX, nodes[oAt].mY - 5) == cam);
        }
        for (std::size_t n = 0; n < nodes.size() && !pair; n++)
        {
            const NavNode& c = nodes[n];
            if (static_cast<s32>(n) != skip && c.mLine == line && c.mHalf == half && c.mX >= std::max(x1, slig.mBeatMin) && c.mX <= std::min(x2, slig.mBeatMax) &&
                !c.mHidden && !c.mHiddenStill && nav.CameraOf(c.mX, c.mY - 5) == cam)
            {
                out.push_back(slig.mId);
                break;
            }
        }
    }
    return out;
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
    for (const std::array<s32, 2>& m : nav.Input().mIsAe && nav.Input().mSaves ? nav.Input().mMoverStops : std::vector<std::array<s32, 2>>{})
    {
        aeMover = aeMover || nav.Input().mFeatures[static_cast<std::size_t>(m[1])].mB == stop.mB;
    }
    // (AE, saving them, the Brewery's path 9 (Zulag 11): the lift of 1175..1251 stays where it was ridden to, and the way back
    // up by the door of 1962,1500 comes out at 662,460 above it. Taken with the lift down at 1140, he was shut in up there
    // for good: "the lift is on its way to 1187,460", "the exit didn't lead out of the path", every run from brewery_9.)
    const bool zulag11 = nav.Input().mIsAe && nav.Input().mSaves && world.mBrewery && nav.Input().mPath == 9;
    if (!nav.Input().mLiftsStay && !aeMover && !zulag11)
    {
        return false;
    }
    // (its stops have the switch of a mover that never sends it: up there it is only where it was ridden to)
    return (stop.mSwitch <= 1 || zulag11) && !world.LiftAtStop(stop.mX1, stop.mX2, to.mY, stop.mA != 0);
}

// AO: a Slig spawner that a motion detector's alarm sets going (SligSpawner.cpp makes its Slig once): its Slig set going
// first, from where the beam sees him but the Slig can't get at him, hung from the ledge over the detector's floor, and the
// detector's floor gone onto only once it is gone. A hanging Abe trips no beam (MotionDetector.cpp: LedgeHang, like standing
// still), but being let down into one does. The Stock Yards' way back, path 2: "lower and hang to trip the motion sensor and
// sound the alarm. When the Slig arrives pull up when he falls into the pit". Gone into the pit first, he was there when
// its Slig came down off the ledge onto the UXB by him.
bool InBeamArea(const NavNode& n, const BeamArea& area)
{
    return n.mHalf == area.mHalf && n.mX >= area.mX1 && n.mX <= area.mX2 && n.mY >= area.mY1 - 10 && n.mY <= area.mY2 + 10;
}

std::vector<std::pair<const Entity*, const BeamArea*>> AlarmSpawners(const NavGraph& nav, const World& world)
{
    std::vector<std::pair<const Entity*, const BeamArea*>> out;
    // (over world.mEntities itself: the pointers kept are into it. Over `ae ? std::vector<Entity>{} : world.mEntities`, a
    // copy, they dangled once the loop was done, and the gate read a freed Entity's id: Slig#4014 one run, 0 (switch 1000,
    // never on) the next, from the same binary. The Stock Yards return's path 2: the alarm then went unplanned, and he
    // died under the Slig it lets loose until STUCK.)
    if (nav.Input().mIsAe)
    {
        return out;
    }
    for (const Entity& spawner : world.mEntities)
    {
        if (spawner.mKind != EntityKind::eSlig || spawner.mSwitch <= 1 || spawner.mGone || world.Switch(World::HazardSwitch(spawner.mId)) != 0)
        {
            continue;
        }
        for (const BeamArea& area : world.mBeamAreas)
        {
            if (area.mAlarm == spawner.mSwitch && area.mHalf == spawner.mHalf && (area.mDisable <= 1 || world.Switch(area.mDisable) == 0))
            {
                out.push_back({&spawner, &area});
            }
        }
    }
    return out;
}

// AE, saving them, the Brewery: whether the floor a Mudokon is on is one he has no way onto from anywhere: the cells it
// can get to and back from by any edge, whatever shuts them (its ledge, with the trap doors on it), with no edge into
// those from any other cell. Regions part at the trap doors, so a region of its own is not enough: Zulag 9's second
// executive office, the ledge of 1549..1699,1400 by the trap door of 191, the door's cells a region that walks onto it.
bool NoWayOnto(const NavGraph& nav, s32 node)
{
    const std::size_t count = nav.Nodes().size();
    std::vector<std::vector<s32>> into(count);
    for (const NavEdge& e : nav.Edges())
    {
        into[static_cast<std::size_t>(e.mTo)].push_back(e.mFrom);
    }
    std::vector<char> ahead(count, 0);
    std::vector<char> back(count, 0);
    std::vector<s32> todo{node};
    ahead[static_cast<std::size_t>(node)] = 1;
    while (!todo.empty())
    {
        const NavNode& n = nav.Nodes()[static_cast<std::size_t>(todo.back())];
        todo.pop_back();
        for (s32 i = n.mFirstEdge; i < n.mFirstEdge + n.mEdgeCount; i++)
        {
            const s32 to = nav.Edges()[static_cast<std::size_t>(i)].mTo;
            if (!ahead[static_cast<std::size_t>(to)])
            {
                ahead[static_cast<std::size_t>(to)] = 1;
                todo.push_back(to);
            }
        }
    }
    todo.push_back(node);
    back[static_cast<std::size_t>(node)] = 1;
    while (!todo.empty())
    {
        const s32 at = todo.back();
        todo.pop_back();
        for (const s32 from : into[static_cast<std::size_t>(at)])
        {
            if (!back[static_cast<std::size_t>(from)])
            {
                back[static_cast<std::size_t>(from)] = 1;
                todo.push_back(from);
            }
        }
    }
    // (what gets to it but is not got to from it: a way onto its floor from outside)
    for (std::size_t n = 0; n < count; n++)
    {
        if (back[n] && !ahead[n])
        {
            return false;
        }
    }
    return true;
}

// AE, saving them, in FeeCo's lobby (World::mFeecoLobby): another Slig awake on the screen of this one, of its scale (where
// each is now), or null. Only there: anywhere in FeeCo it took the farts at path 1's exit Sligs (Brew#3000) out of the plan,
// and the run walked into them, stuck at 1962,1480 (full run smg17). The lobby's Secret 26, the Sligs of 1587..1712,360
// and 1562..1712,460: a fart at one turns them both (measured, none lived),
// one taken over is shot by the other, and the top one let down its trap door lives on the floor of the other.
const Entity* FeecoScreenMate(const NavGraph& nav, const World& world, bool saves, const Entity& slig)
{
    if (!nav.Input().mIsAe || !saves || !world.mFeecoLobby || slig.mKind != EntityKind::eSlig || slig.mGone)
    {
        return nullptr;
    }
    const s32 cam = nav.CameraOf(slig.mLive ? slig.mLiveX : slig.CentreX(), (slig.mLive ? slig.mLiveY : slig.mY2) - 5);
    for (const Entity& other : world.mEntities)
    {
        if (other.mId != slig.mId && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mState != 1 && other.mHalf == slig.mHalf &&
            nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam)
        {
            return &other;
        }
    }
    return nullptr;
}

// A lever an awake Slig stands guard over for good: its beat all on the lever's screen, by the lever's floor, with a
// security orb there (no chanting it over: the orb zaps him as he chants). Pulled, he is shot: not while it is about.
// (Zulag 9's first screen: lever 174 by the Slig of 512..576 under the orb at 565,374. Tried for want of anything
// else, he was shot there each time.)
// A Glukkon on the screen cam, or about to be: one that is about, or one that a switch on calls in there (or the
// switch "calling" is about to be set). A chant there takes it before any Slig, Abe::FindObjectToPossess.
bool GlukkonOn(const NavGraph& nav, const World& world, s32 cam, s32 calling)
{
    for (const GlukkonAt& g : world.mGlukkons)
    {
        if (!g.mPossessed && nav.CameraOf(g.mX, g.mY - 5) == cam)
        {
            return true;
        }
    }
    for (const GlukkonSpawn& spawn : world.mGlukkonSpawn)
    {
        if (spawn.mSwitch > 1 && (world.Switch(spawn.mSwitch) != 0 || spawn.mSwitch == calling) && nav.CameraOf(spawn.mX, spawn.mY - 5) == cam)
        {
            return true;
        }
    }
    return false;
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

} // namespace BotAe
