#include "../../Domain.hpp"
#include "../../Actions/TaskBase.hpp"
#include "../../BeatWay.hpp"
#include "../../FollowBelow.hpp"
#include "../../FartFlight.hpp"
#include "../../ZCrossing.hpp"
#include "../../ThrowArc.hpp"
#include "../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include <array>
#include "../../GameView.hpp"
#include "../../BombCycle.hpp"
#include "../../TrapCycle.hpp"
#include "../../../GameObjects/TrapDoor.hpp"
#include "../../../GameObjects/IBirdPortal.hpp"
#include "../../../BaseMap.hpp"
#include "../../../BinaryPath.hpp"
#include "../../../Collisions.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"
#include "../../../Engine.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../data_conversion/EnumSerialization.hpp"
#include "../../../../AliveLibAE/Abe.hpp"
#include "../../../../AliveLibAE/BrewMachine.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include "../../../../AliveLibAO/Abe.hpp"
#include "../../../../AliveLibAO/Bat.hpp"
#include "../../../../AliveLibAO/ZBall.hpp"
#include "../../../../AliveLibAO/FallingItem.hpp"
#include "../../../../AliveLibAO/MovingBomb.hpp"
#include "../../../../AliveLibAO/Rock.hpp"
#include "../../../../AliveLibAE/FallingItem.hpp"
#include "../../../../AliveLibAO/Slig.hpp"
#include "../../../../AliveLibAO/Slog.hpp"
#include "../../../../AliveLibAE/Mudokon.hpp"
#include "../../../../AliveLibAE/Greeter.hpp"
#include "../../../../AliveLibAE/UXB.hpp"
#include "../../../../AliveLibAO/UXB.hpp"
#include "../../../../AliveLibAE/Drill.hpp"
#include "../../../GameObjects/GasCountDown.hpp"
#include "../../../../AliveLibAE/MovingBomb.hpp"
#include "../../../../AliveLibAE/MotionDetector.hpp"
#include "../../../../AliveLibAE/Slig.hpp"
#include "../../../../AliveLibAE/Glukkon.hpp"
#include "../../../../AliveLibAE/EvilFart.hpp"
#include "../../../../AliveLibAE/FlyingSlig.hpp"
#include "../../../../AliveLibAE/Slog.hpp"
#include "../../../GameObjects/BaseThrowable.hpp"
#include "../../../GameObjects/ThrowableArray.hpp"
#include "../../../../AliveLibAE/Fleech.hpp"
#include "../../../../AliveLibAE/Paramite.hpp"
#include "../../../../AliveLibAE/SlapLock.hpp"
#include "../../../../AliveLibAE/SecurityDoor.hpp"
#include "../../../../AliveLibAE/GameSpeak.hpp"
#include "../../../../AliveLibAO/GameSpeak.hpp"
#include "../../../../AliveLibAE/DDCheat.hpp"
#include "../../../../AliveLibAO/Mudokon.hpp"
#include "../../../../AliveLibAO/DDCheat.hpp"
#include "../../../../AliveLibAO/MotionDetector.hpp"
#include "../../../../AliveLibAO/Scrab.hpp"
#include "../../../../AliveLibAO/Paramite.hpp"
#include "../../../../AliveLibAO/SlingMudokon.hpp"
#include "../../../../AliveLibAO/ChimeLock.hpp"
#include "../../../../AliveLibAO/Elum.hpp"
#include "../../../../AliveLibAO/BeeSwarm.hpp"
#include "../../../../AliveLibAO/MeatSaw.hpp"
#include "../../../../AliveLibAO/SecurityDoor.hpp"
#include "../../../../AliveLibAO/SecurityClaw.hpp"
#include "../../../SwitchStates.hpp"
#include "../../../GameObjects/PlatformBase.hpp"
#include "../../Planner/DomainHelpers.hpp"
#include "../GameViewHelpers.hpp"
extern s16 gNumCamSwappers; // Engine.cpp

namespace BotAe {

// How far to each side of its point a flying Slig is, for what it flies past (17, and a little)
static const s32 kFlierSide = 20;

// (FlierBombTask's run in to where it waits, kFlierRunIn there)
static const s32 kFlierRunIn = 25;

// How far over and under its point it is, for the floors it flies in beside
static const s32 kFlierOver = 24;

static const s32 kFlierUnder = 8;

bool Domain::FlierFar(const NavInput& in, const FlierAt& flier, s32 abeX, s32 abeY, const NavNode* next)
{
    // Not one whose track is nowhere near him or the next thing he has to do: it sees what is on its screen, and
    // a screen is 375 by 260. (Bonewerkz' path 2: the one over the mines' floor at 2657..3660,1190, with him
    // at 1900,360. His place was taken for the near end of its track, and he hid from it for eighteen
    // thousand frames.)
    s32 x1 = 0;
    s32 y1 = 0;
    s32 x2 = 0;
    s32 y2 = 0;
    if (!FlierTrack(in, flier.mX, flier.mY - 15, x1, y1, x2, y2, nullptr, nullptr, 3))
    {
        return false;
    }
    const s32 camW = std::max(1, in.mCamW);
    const auto far = [&](s32 x, s32 y)
    {
        return x < std::min(x1, x2) - camW || x > std::max(x1, x2) + camW || y < std::min(y1, y2) - 260 || y > std::max(y1, y2) + 260;
    };
    return far(abeX, abeY) && (!next || far(next->mX, next->mY));
}

bool Domain::FlierTrack(const NavInput& in, s32 fx, s32 fy, s32& x1, s32& y1, s32& x2, s32& y2, std::vector<std::pair<s32, s32>>* ends, std::vector<NavLine>* lines, s32 join)
{
    static const s32 kTrackLine = 8;
    // The line nearest to it, then every line that shares an end with one already taken
    std::vector<bool> taken(in.mLines.size(), false);
    s64 best = -1;
    s32 first = -1;
    for (std::size_t i = 0; i < in.mLines.size(); i++)
    {
        const NavLine& line = in.mLines[i];
        if (line.mType != kTrackLine)
        {
            continue;
        }
        const s64 mx = (line.mX1 + line.mX2) / 2 - fx;
        const s64 my = (line.mY1 + line.mY2) / 2 - fy;
        const s64 dist = mx * mx + my * my;
        if (best < 0 || dist < best)
        {
            best = dist;
            first = static_cast<s32>(i);
        }
    }
    if (first < 0)
    {
        return false;
    }
    taken[first] = true;
    for (bool more = true; more;)
    {
        more = false;
        for (std::size_t i = 0; i < in.mLines.size(); i++)
        {
            const NavLine& a = in.mLines[i];
            if (taken[i] || a.mType != kTrackLine)
            {
                continue;
            }
            for (std::size_t k = 0; k < in.mLines.size() && !taken[i]; k++)
            {
                const NavLine& b = in.mLines[k];
                // (the Barracks' path 14 has ends of one track three apart, 808,1442 and 811,1439: asked for with
                // 3 where its levers and its flying Sligs' ways are worked out. Everywhere at 3, its path 7 had
                // other Sligs for its flying Slig, from a deadly place.)
                const auto same = [join](s32 px, s32 py, s32 qx, s32 qy)
                {
                    return std::abs(px - qx) <= join && std::abs(py - qy) <= join;
                };
                if (taken[k] && (same(a.mX1, a.mY1, b.mX1, b.mY1) || same(a.mX1, a.mY1, b.mX2, b.mY2) || same(a.mX2, a.mY2, b.mX1, b.mY1) || same(a.mX2, a.mY2, b.mX2, b.mY2)))
                {
                    taken[i] = true;
                    more = true;
                }
            }
        }
    }
    bool any = false;
    std::vector<std::pair<s32, s32>> points;
    for (std::size_t i = 0; i < in.mLines.size(); i++)
    {
        if (!taken[i])
        {
            continue;
        }
        const NavLine& line = in.mLines[i];
        x1 = any ? std::min({x1, line.mX1, line.mX2}) : std::min(line.mX1, line.mX2);
        x2 = any ? std::max({x2, line.mX1, line.mX2}) : std::max(line.mX1, line.mX2);
        y1 = any ? std::min({y1, line.mY1, line.mY2}) : std::min(line.mY1, line.mY2);
        y2 = any ? std::max({y2, line.mY1, line.mY2}) : std::max(line.mY1, line.mY2);
        any = true;
        if (lines)
        {
            lines->push_back(line);
        }
        points.push_back({line.mX1, line.mY1});
        points.push_back({line.mX2, line.mY2});
    }
    if (ends)
    {
        // (an end is a point only one of its lines has)
        ends->clear();
        for (const std::pair<s32, s32>& p : points)
        {
            s32 count = 0;
            for (const std::pair<s32, s32>& q : points)
            {
                count += std::abs(p.first - q.first) <= 2 && std::abs(p.second - q.second) <= 2 ? 1 : 0;
            }
            if (count == 1)
            {
                ends->push_back(p);
            }
        }
    }
    return true;
}

std::vector<NavLine> Domain::FlierGates(const NavInput& in, bool half, const World* world, std::vector<s32>* which)
{
    if (!(in.mIsAe && in.mSaves && in.mZulag2))
    {
        return FartFlight::Gates(in, half, world, which);
    }
    std::vector<s32> all;
    const std::vector<NavLine> lines = FartFlight::Gates(in, half, world, &all);
    std::vector<NavLine> kept;
    if (which)
    {
        which->clear();
    }
    for (std::size_t i = 0; i < lines.size(); i++)
    {
        const NavFeature& f = in.mFeatures[static_cast<std::size_t>(all[i])];
        if (!(f.mKind == FeatureKind::eBarrier && f.mBeam && ZoneCycled(in, f.mSwitch, (f.mX1 + f.mX2) / 2, f.mY1)))
        {
            kept.push_back(lines[i]);
            if (which)
            {
                which->push_back(all[i]);
            }
        }
    }
    return kept;
}

s32 Domain::SecretFlierSpot(const NavGraph& nav, const Entity& flier)
{
    // (where a portal or a well lets him out onto its screen from another, the lowest: Secret 20's pocket at 462,480 the bird portal of the secret
    // lets him out in. Not the lowest of its screen: 387,480 left of it is another stretch, cut off.)
    const s32 cam = nav.CameraOf(flier.CentreX(), flier.mY2 - 5);
    s32 spot = -1;
    for (const NavEdge& e : nav.Edges())
    {
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& n = nav.Nodes()[e.mTo];
        if ((e.mKind != EdgeKind::ePortal && e.mKind != EdgeKind::eWell) || n.mHalf != flier.mHalf || n.mRide || nav.CameraOf(n.mX, n.mY - 5) != cam ||
            nav.CameraOf(from.mX, from.mY - 5) == cam)
        {
            continue;
        }
        if (spot < 0 || n.mY > nav.Nodes()[spot].mY)
        {
            spot = e.mTo;
        }
    }
    return spot;
}

bool Domain::BoneThrow(const NavGraph& nav, s32 node, s32 x1, s32 x2, s32 floorY, u32& aim, s32& frames, s32* downX, const std::function<bool(s32 downX)>& wanted, bool otherScreen, const World* world)
{
    static const ThrowSpot::Kind kKinds[] = {ThrowSpot::eDown, ThrowSpot::eForward, ThrowSpot::eUp, ThrowSpot::eLob};
    const NavNode& from = nav.Nodes()[node];
    // (down on the screen he throws from: a Slog goes for a bone on the screen shown, and a stretch may be
    // screens long. FeeCo's path 4: 26 to 1449.)
    const s32 cam = nav.CameraOf(from.mX, floorY - 5);
    bool found = false;
    for (s32 side = 0; side < 2; side++)
    {
        // (not with an electric wall within his arm's reach the way he throws: the arm goes out some 45 past
        // him, and the wall kills what is within 4 of its beam. FeeCo's path 9, from the cell by the wall.)
        bool wall = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            wall = wall || (f.mKind == FeatureKind::eBarrier && f.mBeam && f.mHalf == from.mHalf && std::abs(f.mY2 - from.mY) <= 60 && (side == 1 ? f.mX1 < from.mX && f.mX1 > from.mX - 62 : f.mX1 > from.mX && f.mX1 < from.mX + 62));
        }
        if (wall)
        {
            continue;
        }
        for (const ThrowSpot::Kind kind : kKinds)
        {
            // (a bone flies as a rock does)
            const ThrowArc::Flight flight = ThrowArc::Throw(nav, from.mX, from.mY, from.mHalf, side == 1, kind);
            s32 at = -1;
            for (std::size_t k = 1; k < flight.mPoints.size() && at < 0; k++)
            {
                if (flight.mPoints[k].mY >= floorY - 4 && flight.mPoints[k - 1].mY < floorY - 4)
                {
                    at = static_cast<s32>(k);
                }
            }
            if (at < 0 || (found && at >= frames))
            {
                continue;
            }
            // (not one that comes down on another floor first: a bone rolls where a rock skips. Off the wall by
            // the door of FeeCo's path 9 it lay on the ledge and rolled along it for 50 frames. Off a wall in
            // the air is no matter.)
            bool touched = false;
            for (s32 k = 2; k < at && !touched; k++)
            {
                touched = flight.mPoints[k - 1].mY > flight.mPoints[k - 2].mY && flight.mPoints[k].mY < flight.mPoints[k - 1].mY;
            }
            if (touched)
            {
                continue;
            }
            const ThrowArc::Point& end = flight.mPoints[at];
            const bool goesLeft = flight.mPoints[at - 1].mX > end.mX;
            // (and it rolls on the way it flew, a few cells: off the screen it is no bone to them. Terminal 4's cage:
            // down at 315 and at rest at 407, a screen's edge at 375, and the Slogs had him at the lever.)
            // (from over the floor it has a few cells of roll in it; thrown along the floor he stands on it rolls
            // half a screen. Into a wall is no matter: it comes back off it.)
            // (one thrown down skips on a long way past where it first comes down: Zulag 5, from 1037,360 down
            // at 876, then 768, and it lay at 738)
            const s32 roll = std::abs(from.mY - floorY) <= 10 ? 220 : kind == ThrowSpot::eDown ? 140 : 100;
            const s32 rest = end.mX + (goesLeft ? -roll : roll);
            const s32 camW = std::max(1, nav.Input().mCamW);
            // (past the stretch's end that way: a wall there stops it, a screen's edge does not)
            bool off = goesLeft ? rest < x1 && x1 % camW == 0 : rest > x2 && x2 % camW == camW - 1;
            // (nor a slam door at that end that is open: it rolls on out through it. Zulag 5's Slog pen, the gate at
            // 762: thrown down from 1037 it came down at 768 and lay at 738, and the Slog was shut out by lever 140.)
            if (world && !off && (goesLeft ? rest < x1 : rest > x2))
            {
                const s32 edge = goesLeft ? x1 : x2;
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    if (f.mKind == FeatureKind::eBarrier && f.mSwitch > 1 && f.mHalf == from.mHalf && std::abs((f.mX1 + f.mX2) / 2 - edge) <= 30 && f.mY1 <= floorY + 4 && f.mY2 >= floorY - 40 &&
                        FloorOpen(nav.Input(), *world, std::min(rest, edge) , std::max(rest, edge), floorY + 4, from.mHalf))
                    {
                        off = true;
                    }
                }
            }
            // (nor one that comes down or rolls to the far side of an open gate across the stretch, away from most of
            // it: the Slogs go out through it after the bone. Zulag 7's third pen, the gate at 1300 of 1225..1449:
            // thrown from over 1412 it came down at 1255 and lay at 1173, and the Slog had him at the ring.)
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                if (!world || off)
                {
                    break;
                }
                const s32 gx = (f.mX1 + f.mX2) / 2;
                if (f.mKind != FeatureKind::eBarrier || f.mBeam || !f.mSolid || f.mSwitch <= 1 || f.mHalf != from.mHalf || gx < x1 - 30 || gx > x2 + 30 || f.mY1 > floorY + 4 || f.mY2 < floorY - 40)
                {
                    continue;
                }
                const s32 inner = x2 - gx > gx - x1 ? 1 : -1;
                const s32 lo = std::min({end.mX, rest, gx}) - 1;
                const s32 hi = std::max({end.mX, rest, gx}) + 1;
                if (((end.mX - gx) * inner < 25 || (rest - gx) * inner < 0) && FloorOpen(nav.Input(), *world, lo, hi, floorY + 4, from.mHalf))
                {
                    off = true;
                }
            }
            if (end.mX < x1 + 15 || end.mX > x2 - 15 || (!otherScreen && nav.CameraOf(end.mX, floorY - 5) != cam) || off || (wanted && !wanted(end.mX)))
            {
                continue;
            }
            found = true;
            aim = static_cast<u32>(kind * 2 + side);
            frames = at;
            if (downX)
            {
                *downX = end.mX;
            }
        }
    }
    return found;
}

s32 Domain::FlierSpot(const NavGraph& nav, const World& world, const Entity& spawner, const std::vector<u8>& reach, bool ownOnly)
{
    // (AE, saving them, Zulag 2: #2005's from the top of the lift at 1512,720, where base had it, when he gets there: with the
    // mines of 1240 gone the cage's floor is reached too, and from 2487,459 there, under the round of the flying Slig by
    // Lever#13000, he died 6 and 12 times and #13000, the cage and #2002 were given up, z2/runs/f46_s1)
    if (nav.Input().mIsAe && nav.Input().mSaves && nav.Input().mZulag2 && spawner.mId == 2005)
    {
        // (whether he can get there as things are or not: the way from 1887,1140 is through the electric walls of switch 8
        // at 1687 and 1712, which go on and off by turns, and as things were it was off, so the cage's floor was had instead;
        // the planner crosses those walls as it did in base, z2/runs/d51_s1)
        const s32 top = nav.NodeAt(1512, 720, spawner.mHalf, 10);
        if (top >= 0)
        {
            return top;
        }
    }
    const s32 cam = nav.CameraOf(spawner.CentreX(), (spawner.mY1 + spawner.mY2) / 2);
    // Where he isn't seen, if there is such a cell; else the cell furthest from the track it flies along (the
    // Barracks' path 1: the ledge at 2187,860, which is where the walkthrough takes it over from)
    s32 x1 = 0;
    s32 y1 = 0;
    s32 x2 = 0;
    s32 y2 = 0;
    std::vector<NavLine> track;
    FlierTrack(nav.Input(), spawner.CentreX(), (spawner.mY1 + spawner.mY2) / 2, x1, y1, x2, y2, nullptr, &track);
    // A flying Slig that is there already flies a track of its own, and is taken over from any screen that
    // goes through: the one where he is furthest from it. (The Barracks' path 7: the one at 1424,598 comes down
    // to 838 over the floor at 980, and the walkthrough has him "go right all the way and possess" it there;
    // from the ledge at 620 by its lock, 40 under its track, it had him every time.)
    std::set<s32> cams{cam};
    // (and the one its spawner makes, or one that has come by its wings on that track, where that track goes)
    for (const NavLine& line : track)
    {
        cams.insert(nav.CameraOf(line.mX1, line.mY1));
        cams.insert(nav.CameraOf(line.mX2, line.mY2));
    }

    for (const Entity& flier : world.mEntities)
    {
        // (one by the spawner: the Barracks' path 14 has four tracks, and one two screens off is no way to
        // this spawner's)
        if (ownOnly || flier.mKind != EntityKind::eFlier || flier.mGone || flier.mHalf != spawner.mHalf ||
            std::abs(flier.CentreX() - spawner.CentreX()) + std::abs((flier.mY1 + flier.mY2) / 2 - (spawner.mY1 + spawner.mY2) / 2) > 1000)
        {
            continue;
        }
        std::vector<NavLine> own;
        FlierTrack(nav.Input(), flier.CentreX(), (flier.mY1 + flier.mY2) / 2, x1, y1, x2, y2, nullptr, &own);
        for (const NavLine& line : own)
        {
            cams.insert(nav.CameraOf(line.mX1, line.mY1));
            cams.insert(nav.CameraOf(line.mX2, line.mY2));
            track.push_back(line);
        }
    }
    // (and one that is about, wherever it has come from: a naked Slig that came by wings at a locker. Where it
    // is counts as its track. The Barracks' path 7: the one that hangs at 1417,828 over the floor at 980.)
    for (const FlierAt& f : world.mFliers)
    {
        if (!ownOnly && f.mHalf == spawner.mHalf && std::abs(f.mX - spawner.CentreX()) + std::abs(f.mY - (spawner.mY1 + spawner.mY2) / 2) <= 1000)
        {
            cams.insert(nav.CameraOf(f.mX, f.mY - 20));
            track.push_back(NavLine{f.mX, f.mY, f.mX, f.mY, 8});
        }
    }
    // (or is still to come by them: the screen of the locker for wings is one a flying Slig comes to be on. He
    // waits there for it, as the walkthrough has it: "he'll be back and you'll get him then".)
    for (const RockAt& locker : world.mWingLockers)
    {
        if (ownOnly)
        {
            break;
        }
        cams.insert(nav.CameraOf(locker.mX, locker.mY - 20));
        track.push_back(NavLine{locker.mX, locker.mY - 40, locker.mX, locker.mY - 40, 8});
    }
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSecurityOrb && !e.mGone)
        {
            cams.erase(nav.CameraOf(e.mX1, e.mY1));
        }
    }
    if (cams.empty())
    {
        return -1;
    }
    s32 best = -1;
    s64 bestFar = -1;
    s32 nearBest = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& node = nav.Nodes()[n];
        if (!reach[n] || node.mHazard || node.mLow || node.mHalf != spawner.mHalf || node.mTrapDoor >= 0 || node.mLiftStop >= 0 || cams.count(nav.CameraOf(node.mX, node.mY - 5)) == 0)
        {
            continue;
        }
        if (node.mHidden)
        {
            // (AE, saving them, Zulag 2: not on the spawner's own screen, where its flying Slig comes out on him and the
            // grenades get him as he chants (a chanting Abe is not hidden by shadows), but the hidden cell furthest from it
            // sideways, the higher of two. "Run left from the flying Sligs ... climb to the upper right ledge on this
            // screen and go right, then possess a flying Slig from safety here": 1887,1140, not 3062,1240 by the lever.)
            if (nav.Input().mIsAe && nav.Input().mSaves && nav.Input().mZulag2 && nav.CameraOf(node.mX, node.mY - 5) == cam)
            {
                s32 far = -1;
                for (std::size_t m = 0; m < nav.Nodes().size(); m++)
                {
                    const NavNode& o = nav.Nodes()[m];
                    if (!reach[m] || !o.mHidden || o.mHazard || o.mLow || o.mHalf != spawner.mHalf || o.mTrapDoor >= 0 || o.mLiftStop >= 0 || cams.count(nav.CameraOf(o.mX, o.mY - 5)) == 0 ||
                        nav.CameraOf(o.mX, o.mY - 5) == cam)
                    {
                        continue;
                    }
                    const NavNode* f = far >= 0 ? &nav.Nodes()[static_cast<std::size_t>(far)] : nullptr;
                    const s32 dx = std::abs(o.mX - spawner.CentreX());
                    if (!f || dx > std::abs(f->mX - spawner.CentreX()) || (dx == std::abs(f->mX - spawner.CentreX()) && o.mY < f->mY))
                    {
                        far = static_cast<s32>(m);
                    }
                }
                if (far >= 0)
                {
                    return far;
                }
            }
            return static_cast<s32>(n);
        }
        // (out of the sight of all of the tracks, their ends and their middles: the Barracks' path 14,
        // the cage at 487,1380 by the track at 537, which is where the walkthrough takes it over from)
        // (of every track there is by it, not only the spawner's: the Barracks' path 7 has a flying Slig on a
        // track of its own that sees the place the spawner's does not)
        bool covered = !track.empty();
        for (std::size_t k = 0; k < track.size() && covered; k++)
        {
            const NavLine& line = track[k];
            const s32 half = node.mHalf ? 15 : 30;
            covered = SightBlocked(nav.Input(), node.mHalf, line.mX1, line.mY1, node.mX, node.mY - half) && SightBlocked(nav.Input(), node.mHalf, line.mX2, line.mY2, node.mX, node.mY - half) &&
                      SightBlocked(nav.Input(), node.mHalf, (line.mX1 + line.mX2) / 2, (line.mY1 + line.mY2) / 2, node.mX, node.mY - half);
        }
        // (and no Slig that walks on its level and screen: out of the flying Slig's sight there he is in
        // theirs. The Barracks' path 7, at 1287,620.)
        for (const Entity& e : world.mEntities)
        {
            covered = covered && !(e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf == node.mHalf && std::abs(e.mY2 - node.mY) <= 45 && nav.CameraOf(e.CentreX(), e.mY2 - 5) == nav.CameraOf(node.mX, node.mY - 5));
        }
        for (const SligAt& slig : world.mSligs)
        {
            covered = covered && !(!slig.mPossessed && slig.mHalf == node.mHalf && std::abs(slig.mY - node.mY) <= 45 && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(node.mX, node.mY - 5));
        }
        if (covered)
        {
            return static_cast<s32>(n);
        }
        // (else out of the sight of what of them is on his screen: a flying Slig a screen off is no matter.
        // Terminal 5: "roll left under the crates and stand up. Chant when the flying Slig appears", the pocket at
        // 887,460 that a track three screens long sees into from far off, under the crates.)
        bool nearCovered = !track.empty();
        const s32 own = nav.CameraOf(node.mX, node.mY - 5);
        for (std::size_t k = 0; k < track.size() && nearCovered; k++)
        {
            const NavLine& line = track[k];
            const s32 half = node.mHalf ? 15 : 30;
            const std::pair<s32, s32> points[] = {{line.mX1, line.mY1}, {line.mX2, line.mY2}, {(line.mX1 + line.mX2) / 2, (line.mY1 + line.mY2) / 2}};
            for (const std::pair<s32, s32>& point : points)
            {
                nearCovered = nearCovered && (nav.CameraOf(point.first, point.second) != own || SightBlocked(nav.Input(), node.mHalf, point.first, point.second, node.mX, node.mY - half));
            }
        }
        for (const Entity& e : world.mEntities)
        {
            nearCovered = nearCovered && !(e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf == node.mHalf && std::abs(e.mY2 - node.mY) <= 45 && nav.CameraOf(e.CentreX(), e.mY2 - 5) == own);
        }
        for (const SligAt& slig : world.mSligs)
        {
            nearCovered = nearCovered && !(!slig.mPossessed && slig.mHalf == node.mHalf && std::abs(slig.mY - node.mY) <= 45 && nav.CameraOf(slig.mX, slig.mY - 5) == own);
        }
        if (nearCovered && nearBest < 0)
        {
            nearBest = static_cast<s32>(n);
        }
        s64 far = 1000000;
        for (const NavLine& line : track)
        {
            const s64 lx = line.mX2 - line.mX1;
            const s64 ly = line.mY2 - line.mY1;
            const s64 sq = lx * lx + ly * ly;
            s64 t1000 = sq == 0 ? 0 : ((node.mX - line.mX1) * lx + (node.mY - 40 - line.mY1) * ly) * 1000 / sq;
            t1000 = std::max<s64>(0, std::min<s64>(1000, t1000));
            const s64 dx = line.mX1 + lx * t1000 / 1000 - node.mX;
            const s64 dy = line.mY1 + ly * t1000 / 1000 - (node.mY - 40);
            far = std::min(far, dx * dx + dy * dy);
        }
        if (far > bestFar)
        {
            bestFar = far;
            best = static_cast<s32>(n);
        }
    }
    return nearBest >= 0 ? nearBest : best;
}

bool Domain::OnFlierTargetsFloor(const NavGraph& nav, const FlierTarget& target, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    return !target.mMine && std::abs(n.mY - target.mFloorY) <= kFlierTargetY && std::abs(n.mX - target.mX) <= kFlierTargetX;
}

std::map<s32, s32> Domain::FlierOpens(const NavInput& in, const World& world, bool half, const std::vector<Goap::Action>& actions)
{
    // (each switch to the one value that opens all of its shut ones; one that some of them want one way and others the other
    // way is left out, and so is one no action sets that way)
    std::map<s32, s32> opens;
    std::set<s32> torn;
    for (const NavFeature& f : in.mFeatures)
    {
        if (f.mHalf != half || (f.mKind != FeatureKind::eBarrier && f.mKind != FeatureKind::eTrapDoor) || f.mSwitch <= 1 || f.mSwitch >= 256 || (world.Switch(f.mSwitch) != 0) == f.mStartClosed)
        {
            continue;
        }
        const s32 value = f.mStartClosed ? 1 : 0;
        const auto it = opens.find(f.mSwitch);
        if (it != opens.end() && it->second != value)
        {
            torn.insert(f.mSwitch);
        }
        opens[f.mSwitch] = value;
    }
    for (auto it = opens.begin(); it != opens.end();)
    {
        bool given = false;
        for (const Goap::Action& a : actions)
        {
            given = given || std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(it->first), it->second}) != a.mEffects.end();
        }
        it = torn.count(it->first) != 0 || !given ? opens.erase(it) : std::next(it);
    }
    return opens;
}

FlierFlight::Shot Domain::FlierLeverPull(const NavInput& in, const World& world, const Entity& lever, bool fromRight)
{
    FlierFlight::Shot pull = FlierFlight::LeverPull(lever.CentreX(), lever.mY2 - 4, fromRight);
    // (and Zulag 2's Lever#2002 at 1638,860, walled in close: from its left held at 1570 by the wall of 1600, short of the pull
    // at 1592, it never got it pulled, z2/runs/r26_s1; from 1682 on its right it was, r27_s1)
    // (AE, saving them, the Barracks' path 14, Secret 20: the same for an electric wall that is on. The lever of 70 at 563 has
    // one at 662 on its right: from 609 its run in from 634 had it fried there, s20/runs/fly.)
    const bool fences = in.mIsAe && in.mSaves && world.mBarracks && in.mPath == 14;
    if ((!in.mIsAe || !in.mSaves || !world.mBrewery || (in.mPath != 3 && !in.mZulag2)) && !fences)
    {
        return pull;
    }
    // (AE, saving them, the Brewery's path 3: a lever with a wall on the side it is pulled from nearer than the pull, the
    // flying Slig's run in to it (FlierBombTask's 25) and its side leave room for: from nearer in, with a shorter run in, and
    // the game takes it to the pull by itself. Zulag 8's pen levers, 62 and 63 from the walls of their pens, and the lever of
    // 27 at 2963, 88 from the wall at 2875: from 46 its run in was into the wall, and from 15 off it did not find the lever
    // at 11 off where it stopped.)
    const s32 room = FlierFlight::kLeverAlong + kFlierRunIn + kFlierSide;
    bool walled = false;
    s32 nearest = room;
    for (const NavLine& line : in.mLines)
    {
        if (line.mX1 != line.mX2 || (line.mType != 1 && line.mType != 2) || pull.mY < std::min(line.mY1, line.mY2) || pull.mY > std::max(line.mY1, line.mY2))
        {
            continue;
        }
        const s32 off = fromRight ? line.mX1 - lever.CentreX() : lever.CentreX() - line.mX1;
        walled = walled || (off > 0 && off < room);
        nearest = off > 0 ? std::min(nearest, off) : nearest;
    }
    for (const NavLine& line : fences ? FartFlight::Gates(in, lever.mHalf, &world) : std::vector<NavLine>{})
    {
        if (line.mType != 1 || pull.mY < std::min(line.mY1, line.mY2) || pull.mY > std::max(line.mY1, line.mY2) + 20)
        {
            continue;
        }
        const s32 off = fromRight ? line.mX1 - lever.CentreX() : lever.CentreX() - line.mX1;
        // (not one at its side: there it is no pull, from either way. The lever of 70 has the one of 538 at 25 on its left.)
        walled = walled || (off > 2 * kFlierSide && off < room + kFlierSide);
    }
    if (walled)
    {
        pull.mX = lever.CentreX() + (fromRight ? kNearPullRight : -kNearPullLeft);
        // (Zulag 2: a wall nearer than that, the lever in a pocket: from the wall's far side, as near as the flying Slig's
        // width lets it be. FlyingSlig::TryPullLever finds a lever whose box is from 25 to 50 ahead of it, through the wall.)
        if (in.mZulag2 && nearest < kNearPullLeft + 10)
        {
            pull.mX = lever.CentreX() + (fromRight ? nearest + 30 : -(nearest + 30));
        }
        pull.mWaitX = pull.mX;
    }
    return pull;
}

bool Domain::FlierOpensWay(const NavInput& in, const World& world, bool half, s32 fromX, s32 fromY, const Entity& lever, std::map<s32, s32>& set)
{
    // (from either side)
    std::vector<std::pair<s32, s32>> to;
    for (s32 side = 0; side < 2; side++)
    {
        const FlierFlight::Shot pull = FlierLeverPull(in, world, lever, side == 1);
        to.push_back({pull.mX, pull.mY});
    }
    return FlierOpensWayTo(in, world, half, fromX, fromY, to, set);
}

bool Domain::FlierOpensWayTo(const NavInput& in, const World& world, bool half, s32 fromX, s32 fromY, const std::vector<std::pair<s32, s32>>& to, std::map<s32, s32>& set)
{
    // Whether it flies to one of the places with the switches of set as they are there
    const auto flies = [&](const std::map<s32, s32>& with)
    {
        World w = world;
        for (const auto& [sw, value] : with)
        {
            w.mSwitches[sw] = static_cast<s8>(value);
        }
        const std::vector<NavLine> shut = FartFlight::Gates(in, half, &w);
        for (const std::pair<s32, s32>& at : to)
        {
            std::vector<std::pair<s32, s32>> corners;
            if (FlierWay(in, half, fromX, fromY, at.first, at.second, &shut, corners, &w))
            {
                return true;
            }
        }
        return false;
    };
    if (set.empty() || !flies(set))
    {
        set.clear();
        return false;
    }
    // (then only those of them it can't do without, each left out in turn)
    for (auto it = set.begin(); it != set.end();)
    {
        std::map<s32, s32> fewer = set;
        fewer.erase(it->first);
        if (flies(fewer))
        {
            it = set.erase(it);
        }
        else
        {
            ++it;
        }
    }
    return true;
}

bool Domain::FlierWay(const NavInput& built, bool half, s32 fromX, s32 fromY, s32 toX, s32 toY, const std::vector<NavLine>* shut, std::vector<std::pair<s32, s32>>& corners, const World* world)
{
    corners.clear();
    // (without the floors NavGraph::Build makes of a lift's stops: a shaft is a way down through the air, Zulag 11's
    // at 1179..1247 and 2129..2197. The platform itself is somewhere in it, and flown into it pushes it back.)
    NavInput in = built;
    in.mLines.erase(std::remove_if(in.mLines.begin(), in.mLines.end(), [&built, world](const NavLine& line)
                                   {
                                       for (const NavFeature& f : built.mFeatures)
                                       {
                                           if (f.mKind == FeatureKind::eLiftStop && line.mY1 == line.mY2 && line.mY1 == f.mY1 && line.mX1 == f.mX1 + 4 && line.mX2 == f.mX2 - 4)
                                           {
                                               return !world || !world->LiftAtStop(f.mX1, f.mX2, f.mY1, f.mA != 0);
                                           }
                                       }
                                       return false;
                                   }),
                   in.mLines.end());
    // It is 17 to each side of its point: every floor and ceiling as much longer at each end, every wall there
    // again as far to each side, so that the way keeps its sides clear of their ends (measured in the Barracks'
    // path 1: flown up past the end of a ledge with its point two pixels clear of it, it hung under the ledge)
    std::vector<NavLine> more;
    if (shut)
    {
        more = *shut;
    }
    for (const NavLine& line : in.mLines)
    {
        const bool flat = std::abs(line.mX2 - line.mX1) >= std::abs(line.mY2 - line.mY1);
        const s32 floorTypes[] = {half ? 4 : 0, half ? 7 : 3, half ? 18 : 17, half ? 36 : 32};
        const s32 wallTypes[] = {half ? 5 : 1, half ? 6 : 2, half ? 18 : 17};
        if (flat && std::find(std::begin(floorTypes), std::end(floorTypes), line.mType) != std::end(floorTypes))
        {
            NavLine wide = line;
            (wide.mX1 < wide.mX2 ? wide.mX1 : wide.mX2) -= kFlierSide;
            (wide.mX1 < wide.mX2 ? wide.mX2 : wide.mX1) += kFlierSide;
            wide.mType = 0;
            more.push_back(wide);
            // (and it is 23 over its point and 8 under: not in sideways past the end of a floor at the floor's
            // own height. Between the ends of two floors 26 apart, one 20 higher than the other, the way went
            // on the grid and the flying Slig did not.)
            // (a little nearer the floor's end than the floor is made longer by: where a grenade is thrown
            // from under the end of a floor it is right at that)
            const s32 lo = std::min(wide.mX1, wide.mX2);
            const s32 hi = std::max(wide.mX1, wide.mX2);
            more.push_back(NavLine{lo + 3, (lo == wide.mX1 ? wide.mY1 : wide.mY2) - kFlierUnder, lo + 3, (lo == wide.mX1 ? wide.mY1 : wide.mY2) + kFlierOver, 1});
            more.push_back(NavLine{hi - 3, (hi == wide.mX1 ? wide.mY1 : wide.mY2) - kFlierUnder, hi - 3, (hi == wide.mX1 ? wide.mY1 : wide.mY2) + kFlierOver, 1});
        }
        else if (!flat && std::find(std::begin(wallTypes), std::end(wallTypes), line.mType) != std::end(wallTypes))
        {
            for (const s32 side : {-kFlierSide, kFlierSide})
            {
                NavLine beside = line;
                beside.mX1 += side;
                beside.mX2 += side;
                beside.mType = 1;
                more.push_back(beside);
            }
        }
    }
    // Where it starts may be nearer a wall than it flies by one (where its spawner puts it, by the wall of its
    // shaft: the Barracks' path 7, at 1436 with the wall at 1453): from there it comes away from the wall first
    for (const NavLine& line : in.mLines)
    {
        const bool flat = std::abs(line.mX2 - line.mX1) >= std::abs(line.mY2 - line.mY1);
        const s32 wallTypes[] = {half ? 5 : 1, half ? 6 : 2, half ? 18 : 17};
        if (!flat && std::find(std::begin(wallTypes), std::end(wallTypes), line.mType) != std::end(wallTypes) && fromY >= std::min(line.mY1, line.mY2) && fromY <= std::max(line.mY1, line.mY2) &&
            std::abs(fromX - line.mX1) <= kFlierSide)
        {
            fromX = line.mX1 + (fromX < line.mX1 ? -(kFlierSide + 1) : kFlierSide + 1);
        }
    }
    std::vector<FartFlight::Point> way;
    // (AE, saving them, the Brewery's path 3: as far again, past the pens and back along the top to the motion detector's
    // tunnel and down to the last pen, some 4,300 from the spawner. Zulag 8: "Go through the tunnel at the end ... descend to
    // drop the last Mudokon down".)
    const s32 reach = in.mIsAe && in.mSaves && world && world->mBrewery && in.mPath == 3 ? 5500 : 4000;
    if (!FartFlight::Route(in, half, FartFlight::Point{fromX, fromY}, FartFlight::Point{toX, toY}, reach, way, nullptr, &more))
    {
        // The way is looked for on a grid 25 wide, and a gap it fits through with little to spare may lie
        // between two of the grid's columns: looked for again with everything a little to one side. (The
        // Barracks' path 7: down the shaft between the end of the floor at 1400 and the wall at 1450, which
        // leaves its point ten pixels, 1420 to 1430: the walkthrough's "fly your Slig all the way to the bottom".)
        bool found = false;
        for (const s32 shift : {12, 6, 18})
        {
            NavInput moved = in;
            for (NavLine& line : moved.mLines)
            {
                line.mX1 += shift;
                line.mX2 += shift;
            }
            std::vector<NavLine> movedMore = more;
            for (NavLine& line : movedMore)
            {
                line.mX1 += shift;
                line.mX2 += shift;
            }
            if (FartFlight::Route(moved, half, FartFlight::Point{fromX + shift, fromY}, FartFlight::Point{toX + shift, toY}, reach, way, nullptr, &movedMore))
            {
                for (FartFlight::Point& p : way)
                {
                    p.mX -= shift;
                }
                found = true;
                break;
            }
        }
        if (!found)
        {
            return false;
        }
    }
    std::set<std::pair<s32, s32>> screens;
    for (const NavLine& line : in.mLines)
    {
        // (its ends, each a pixel in along it: a floor that ends on the side of a screen is not in the next one)
        const s32 dx = line.mX2 > line.mX1 ? 1 : line.mX2 < line.mX1 ? -1 : 0;
        const s32 dy = line.mY2 > line.mY1 ? 1 : line.mY2 < line.mY1 ? -1 : 0;
        screens.insert({(line.mX1 + dx) / in.mCamW, (line.mY1 + dy) / in.mCamH});
        screens.insert({(line.mX2 - dx) / in.mCamW, (line.mY2 - dy) / in.mCamH});
    }
    for (const FartFlight::Point& p : way)
    {
        if (screens.count({p.mX / in.mCamW, p.mY / in.mCamH}) == 0)
        {
            return false;
        }
        corners.push_back({p.mX, p.mY});
    }
    return true;
}

// Domain.hpp
s32 Domain::GrenadeLanding(s32 own, s32 ownCamera, const std::vector<std::pair<s32, s32>>& exits, const std::set<s32>& cameras)
{
    // (with none known, or his own way out on one of them: his own; else the first other there)
    if (cameras.empty() || cameras.count(ownCamera) != 0)
    {
        return own;
    }
    for (const auto& in : exits)
    {
        if (cameras.count(in.second) != 0)
        {
            return in.first;
        }
    }
    return -1;
}

bool Domain::GrenadeGetsMud(const NavInput& in, const World& world, const GrenadeTarget& target, const GrenadeShot& shot, bool half)
{
    // (AirExplosion::DealBlastDamage, its last and widest box, about where the grenade lies on the floor)
    const s32 scale = half ? 1 : 2;
    const s32 ey = target.mFloorY - 5;
    s32 x1 = shot.mLandX - 30 * scale;
    s32 x2 = shot.mLandX + 30 * scale;
    s32 y1 = ey - 30 * scale;
    s32 y2 = ey + 15 * scale;
    if (!in.mIsAe)
    {
        x1 -= ((x1 % 1024) + 1024) % 1024 < 256 ? 656 : 0;
        x2 += ((x2 % 1024) + 1024) % 1024 > 624 ? 656 : 0;
        y1 -= ((y1 % 480) + 480) % 480 < 120 ? 240 : 0;
        y2 += ((y2 % 480) + 480) % 480 > 360 ? 240 : 0;
    }
    for (const Entity& mud : world.mEntities)
    {
        if (mud.mKind != EntityKind::eMudokon || mud.mGone || mud.mHalf != half)
        {
            continue;
        }
        const s32 mx = mud.mLive ? mud.mLiveX : mud.CentreX();
        const s32 my = mud.mLive ? mud.mLiveY : mud.mY2;
        // (his box: a Mudokon is some 32 across and 50 tall at full scale)
        if (mx + 8 * scale >= x1 && mx - 8 * scale <= x2 && my >= y1 && my - 25 * scale <= y2)
        {
            return true;
        }
    }
    return false;
}

std::vector<Domain::GrenadeTarget> Domain::GrenadeTargets(const NavInput& in, const World& world, const NavGraph* nav)
{
    std::vector<GrenadeTarget> targets;
    // (AO too: Zulag 2's path 3, the Slig asleep by the lever of 3450 under the claw of 3359: "Toss a grenade to the right to
    // kill the Slig")
    const auto screen = [&in](s32 x, s32 y)
    {
        return std::make_pair(x / in.mCamW, y / in.mCamH);
    };
    // (as NavGraph has it: all of him in the zone)
    const auto hidden = [&in](s32 x, s32 y, bool half)
    {
        for (const NavFeature& f : in.mFeatures)
        {
            if (f.mKind == FeatureKind::eInvisibleZone && x - (half ? 13 : 25) >= f.mX1 && x + (half ? 13 : 25) <= f.mX2 && y >= f.mY1 + NavGraph::ZoneTall(in, true) && y <= f.mY2 + 4)
            {
                return true;
            }
        }
        return false;
    };
    for (const Entity& slig : world.mEntities)
    {
        // A locker for guns with Sligs about on its floor that came by theirs at it: they are thrown at as one
        // of the map is, the locker standing for them (its switch is on again when none is left). They are not
        // taken over: chanted at they run off along their floor. (The walkthrough of the Barracks' Slig bunks:
        // "the Sligs move from screen to screen so you can't possess them. You'll just have to go and keep
        // getting grenades and toss them down to the Sligs until all are dead".)
        bool lockerSligs = false;
        if (slig.mKind == EntityKind::ePantsLocker)
        {
            for (const SligAt& s : world.mSligs)
            {
                lockerSligs = lockerSligs || (s.mSeen && !s.mAsleep && !s.mPossessed && s.mHalf == slig.mHalf && std::abs(s.mY - slig.mY2) <= 20 && std::abs(s.mX - slig.CentreX()) <= 600);
            }
        }
        // (AO: or a spawner's whose Slig is out, SpawnerOut: it is made as he comes onto its screen, and thrown at as one of the map)
        // (AO, saving them: or one that walks no chase which a trigger zone lets out, not out yet: thrown at as if it were, with the
        // zone's switch on first, ZoneLetsOut)
        const std::size_t self = static_cast<std::size_t>(&slig - world.mEntities.data());
        const bool letOut = ZoneLetsOut(in, world, self);
        const bool spawnerOut = SpawnerOut(in, world, self);
        const bool spawned = spawnerOut || letOut;
        if (!lockerSligs && (slig.mKind != EntityKind::eSlig || slig.mGone || (slig.mSwitch > 1 && !spawned) || world.mFleechKilled.count(slig.mId) != 0))
        {
            continue;
        }
        bool machine = false;
        // (AO, saving them: a spawner's chasing Slig let out already walks its beat, across screens, for good: it is not put back
        // where the map has it as he comes in, so it is no off-screen throw. It is not taken over (chanted at, it runs off its
        // screen) and is thrown at from its screen off its floor as it comes by, as one with an orb on its screen. Rupture Farms'
        // path 15: spawner #2002's, let out by the zone of switch 2 at the landing of 2563,214, walks the first two screens' floor
        // (1304..2527,315); the way back up out of Secret A is onto that floor, and was shut for good. "Wait for him to leave the
        // screen then toss a grenade to the left to kill him".)
        bool orb = lockerSligs || (spawned && in.mSaves && slig.mInputs[0] == 1);
        // (AO's boom machine is a sack to the rest of the bot, mInputs[1] 0: known by its TLV)
        for (std::size_t k = 0; !in.mIsAe && k < world.mEntities.size() && k < world.mTlvs.size(); k++)
        {
            const Entity& e = world.mEntities[k];
            machine = machine || (e.mKind == EntityKind::eRockSack && !e.mGone && e.mHalf == slig.mHalf && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvType == ReliveTypes::eBoomMachine);
        }
        for (const Entity& e : world.mEntities)
        {
            machine = machine || (e.mKind == EntityKind::eRockSack && e.mInputs[1] == 2 && !e.mGone && e.mHalf == slig.mHalf);
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && screen(e.mX1, e.mY1) == screen(slig.CentreX(), slig.mY1));
        }
        if (!machine)
        {
            continue;
        }
        // The floor it stands on: the first under the top of where the map puts it (a spawner's: the one its Slig drops onto)
        const s32 floorType = slig.mHalf ? 4 : 0;
        const s32 dropY = spawned ? SpawnerFloorY(in, slig) : -1;
        // (AO, saving them: such a one stays on its floor once out, he on another screen or not: seen there while he is not on its
        // screen, or not out yet. It is thrown at from the screen over its own where it walks, as it walks, and he stays up there:
        // on its floor it shoots him as he lands. Measured on the Rupture Farms return's path 15: the four of switch 60, let out by
        // the Slig taken over that walked into their zone, stood and walked 5560..5610 and 5660..5710 on the floor of 1175 for 500
        // frames with him on the ledge of 690 a screen up. "stand about in the middle of the ledge and start throwing grenades down
        // the hole until the remaining Sligs are dead")
        bool stays = letOut;
        if (!stays && spawnerOut && !in.mIsAe && in.mSaves && slig.mInputs[0] != 1 && slig.mState != 1 && dropY >= 0 && ZoneSetsSpawner(in, slig) &&
            screen(world.mAbeX, world.mAbeY - 5) != screen(slig.CentreX(), dropY - 5))
        {
            for (const SligAt& s : world.mSligs)
            {
                stays = stays || (s.mSeen && !s.mPossessed && s.mHalf == slig.mHalf && std::abs(s.mY - dropY) <= 40 && std::abs(s.mX - slig.CentreX()) <= 300);
            }
        }
        const NavLine* floor = nullptr;
        for (const NavLine& line : in.mLines)
        {
            if (line.mType == floorType && line.mY1 == line.mY2 && std::min(line.mX1, line.mX2) <= slig.CentreX() && std::max(line.mX1, line.mX2) >= slig.CentreX() && line.mY1 >= slig.mY1 + 5 &&
                (spawned ? line.mY1 == dropY : line.mY1 - slig.mY1 <= 60) && (!floor || line.mY1 < floor->mY1))
            {
                floor = &line;
            }
        }
        if (!floor)
        {
            continue;
        }
        // (or an orb over a screen its floor goes on into: chanted at, it runs off to there. The Barracks' path
        // 7, the one on the ledge 987..1387 with the orb at 1175: "the Sligs move from screen to screen so you
        // can't possess them".)
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && e.mHalf == slig.mHalf && e.mY1 / in.mCamH == (floor->mY1 - 5) / in.mCamH &&
                          e.mX1 / in.mCamW >= std::min(floor->mX1, floor->mX2) / in.mCamW && e.mX1 / in.mCamW <= std::max(floor->mX1, floor->mX2) / in.mCamW);
        }
        // AO: or one awake on a screen with no orb that he can't take over (it shoots as he chants) and that sees him
        // anywhere on its screen: thrown at from the screen before, over the gap between the screens, and in after it
        // before it goes off. An AO Slig is not there while its screen is not the one he is on (Slig::ShouldStillBeAlive)
        // and is put back where the map has it as he comes in, so it is there for the blast only if he is too, and has
        // not yet turned to him. The Rupture Farms return's path 4, the Slig on the door of 4636 to path 8 ("Ready your
        // grenade and after 4 beeps throw it straight up to surprise and kill the Slig on duty here"): thrown from 3687,774
        // it went over to 4655 and went off 44 frames after he was in, the Slig still with its back to him (it turns
        // 57..71 frames after he comes in, and shoots some 50 after that). Thrown from in its screen it went off 5..10
        // frames before the shot.
        const bool offScreen = !orb && !stays && !in.mIsAe && slig.mKind == EntityKind::eSlig && slig.mState != 1;
        // (AO: or one asleep, from the screen over its own only, as the grenade is dropped in on it from there (below): for where
        // it has to be dead, as by where he lands, which wakes it (LandsBySlig). Rupture Farms' path 20: "First we need to eliminate
        // the guard below so toss a grenade down to the right to kill the Slig", from the lift's top.)
        // (asleep as seen, if it is: one the map starts asleep may be up and walking its beat by now, and is no sleeper to drop a
        // grenade in on from the screen over it)
        bool seenAwake = false;
        for (const SligAt& s : world.mSligs)
        {
            seenAwake = seenAwake || (s.mSeen && s.mId == slig.mId && !s.mAsleep);
        }
        // (AO, saving them: or one asleep by a lift stop that wakes it (LiftStopWakes), thrown at from its own screen: asleep it
        // sees nothing, and the blast is had before it is up. RuptureFarms' path 15, Slig#7004 asleep at 9781,313 by the lift's top
        // stop: with Slig#4009, the only one to take over, spent on Slig#13005, the ride back up after #5004 was had by nothing, and
        // #4002 was lost. Not any one asleep: one left asleep is sneaked by, and grenades for those changed the order of the
        // rescues in RuptureFarms' path 16, #7006 and #10011, and lost four.) (Such a one is thrown at as any other, not only from
        // the screen over it.)
        const bool sleeper = !orb && !in.mIsAe && in.mSaves && slig.mKind == EntityKind::eSlig && slig.mState == 1 && !seenAwake && LiftStopWakes(in, slig);
        const bool asleepAo = !orb && !in.mIsAe && slig.mKind == EntityKind::eSlig && slig.mState == 1 && !seenAwake && !sleeper;
        if (!orb && !offScreen && !asleepAo && !sleeper && !stays)
        {
            continue;
        }
        // (the orbs that are there turn a grenade back)
        std::vector<ThrowArc::Box> off;
        // (and AO's claws: the game has a grenade come back off whatever a blast can hurt, Grenade::OnCollision_BounceOff, and a
        // claw can be blown up. It swings, so a throw that meets all it covers as it swings is no throw: the Rupture Farms return's
        // path 5, from 2338,692 under the claw at 2349,640, "a grenade for Slig#3005 ... to go off at 2495" came back down off the
        // claw at his feet and killed him, 39 times; from 1314,693 a lob for Slig#2006 came back off the edge of the claw at
        // 1430,649 and went off by him, 6 times; from 2388,692 a throw down to the left by the bounce reckoned off the edge of the
        // one at 2349,640 went on by it and away.)
        std::vector<ThrowArc::Box> claws;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSecurityOrb && !e.mGone && e.mHalf == slig.mHalf)
            {
                (in.mIsAe ? off : claws).push_back(ThrowArc::BoxOf(e.mX1, e.mY1, e.mHalf, in.mIsAe ? world.mOrbBox : world.mClawBox));
            }
        }
        GrenadeTarget target;
        target.mSlig = slig.mId;
        target.mFloorY = floor->mY1;
        const s32 camX = (slig.CentreX() / in.mCamW) * in.mCamW;
        target.mLineX1 = std::min(floor->mX1, floor->mX2);
        target.mLineX2 = std::max(floor->mX1, floor->mX2);
        target.mX1 = std::max(std::min(floor->mX1, floor->mX2), camX);
        target.mX2 = std::min(std::max(floor->mX1, floor->mX2), camX + in.mCamW);
        // (the ones from a locker go where they will along their floor)
        if (lockerSligs)
        {
            target.mX1 = target.mLineX1;
            target.mX2 = target.mLineX2;
        }
        // A shadow on it: gone by unseen, as such floors always were
        bool shadow = false;
        const s32 cell = NavGraph::GridStep(slig.mHalf);
        for (s32 x = target.mX1 + cell / 2; x < target.mX2 && !shadow; x += cell)
        {
            shadow = hidden(x, target.mFloorY, slig.mHalf);
        }
        // (but not for one thrown at from off its screen: it sees him in its shadow as well, and he goes in after the throw)
        // (AO: nor for one awake that walks its floor's beat, with an orb on its screen: the shadow is a cell or two of it, and
        // it shoots what else is on that floor. RuptureFarms' path 16, Slig #9009 by #9008 on the floor of 3220..3572,795 with
        // the shadow of 3457..3536 and the claw at 3377: no throw at it was built, he burst the claw from 3487 on its floor and
        // it shot him and #9008, over and over. "When the Slig approaches the left wall toss a grenade at him".)
        const bool walksBeat = !in.mIsAe && orb && !lockerSligs && slig.mState != 1;
        // (AE: one awake that walks a beat with a shadow on its floor and the boom machine on that floor inside the beat, which he
        // comes to for a grenade, passing it twice a time: thrown at from the shadow of its own floor, crouched there until it
        // has gone off. The Barracks' path 1, Slig#13005 walking 87..187 on the floor of 1240 with the machine's button at 87: "from
        // 112 sneak to 62, face right, throw up, crouch" killed it 6 of 6 played by hand, Abe never seen.)
        bool fromShadow = false;
        s32 beatLo = 0;
        s32 beatHi = 0;
        if (in.mIsAe && shadow && orb && !lockerSligs && slig.mState != 1 && !offScreen && !stays && !spawned)
        {
            // (its beat as the map gives it, or as it was seen to walk it)
            beatLo = slig.mBeatMin;
            beatHi = slig.mBeatMax;
            for (const SligAt& s : world.mSligs)
            {
                if (s.mId == slig.mId && s.mSeen && !s.mPossessed && beatHi <= beatLo && s.mLearnedMax > s.mLearnedMin)
                {
                    beatLo = s.mLearnedMin;
                    beatHi = s.mLearnedMax;
                }
            }
            for (const Entity& e : beatHi > beatLo ? world.mEntities : NoneOf<Entity>())
            {
                fromShadow = fromShadow || (e.mKind == EntityKind::eRockSack && e.mInputs[1] == 2 && !e.mGone && e.mHalf == slig.mHalf && std::abs(e.mY2 - floor->mY1) <= 40 &&
                                            e.CentreX() >= beatLo - 25 && e.CentreX() <= beatHi + 25);
            }
        }
        if (shadow && !offScreen && !walksBeat && !fromShadow && !asleepAo && !stays)
        {
            continue;
        }
        target.mShadowed = shadow && !offScreen;
        target.mAsleepAo = asleepAo;
        target.mLetOut = letOut ? slig.mSwitch : 0;
        target.mStays = stays;
        target.mFromShadow = fromShadow;
        target.mBeatMin = beatLo;
        target.mBeatMax = beatHi;
        // (where one that stays walks: between its bounds, GameView's beat for a spawner; none known, where it drops)
        const s32 staysMin = slig.mBeatMax > slig.mBeatMin ? slig.mBeatMin : slig.CentreX();
        const s32 staysMax = slig.mBeatMax > slig.mBeatMin ? slig.mBeatMax : slig.CentreX();
        for (const NavLine& line : in.mLines)
        {
            // AO: or a floor of the screen over its own, the grenade thrown off that floor's end down onto the Slig's (the
            // gap between the two screens skipped: ThrowArc's AoVoidSkipY), and in after it down the way off that end, as
            // from the screen before (mOffScreen): an AO Slig is there only while he is on its screen, put back where the map
            // has it as he comes in. Rupture Farms' path 15, Secret C: the Slig of 6511,1174 under the floor of 791 ("If you
            // get killed then Abe can lob a grenade down to finish the job").
            const bool above = !in.mIsAe && slig.mKind == EntityKind::eSlig && line.mY1 < target.mFloorY && line.mY1 / in.mCamH + 1 == (target.mFloorY - 5) / in.mCamH;
            // (AO, saving them: or, one the portal's chant wakes (WokenByPortal), from a floor level with its own across a gap on its
            // screen: asleep it sees nothing, and he comes to the throw at a sneak. Rupture Farms' path 15, Secret A: Slig#16007 asleep
            // at 1589,1174 over the portal of 1591,1280, "Drop down and sneak 1 step to the right, crouch, arm the grenade, and throw it
            // to the right after the 4th beep". Chanted at from there instead, it woke and shot him, measured.)
            const bool levelAcross = asleepAo && std::abs(line.mY1 - target.mFloorY) <= 10 && WokenByPortal(in, world, slig);
            // (AO: or, at one awake that walks its floor, from a ledge over that floor on its own screen, from a shadow on the ledge,
            // where it does not see him: dropped on it as it walks by under. The Rupture Farms return's path 16, Slig#9010 walking
            // 3351..3549,797 under the ledge of 695 with the shadows of 3537..3587: "sneak into them and wait. Wait for the Slig
            // below you to walk to the left then toss a grenade down". Its only other way, taken over, wanted Slig#9018 on that
            // ledge dead first, and nothing had it.)
            const bool ledgeOver = offScreen && line.mY1 < target.mFloorY - 40 && target.mFloorY - line.mY1 <= 200 && (line.mY1 - 5) / in.mCamH == (target.mFloorY - 5) / in.mCamH;
            // (from the shadow: its own floor only)
            if (fromShadow ? &line != floor : (line.mType != floorType || line.mY1 != line.mY2 || &line == floor || (std::abs(line.mY1 - target.mFloorY) > 200 && !above) || (asleepAo && !above && !levelAcross) ||
                (stays && !above)))
            {
                continue;
            }
            // (off its screen: the floors of the screens either side, over the gap)
            // (one asleep: thrown out over it from off the end of a floor beside it, as from the lift's top there)
            const s32 reach = above ? (asleepAo ? 300 : 0) : offScreen ? 300 + in.mCamW - 368 : 300;
            const s32 lo = std::max(std::min(line.mX1, line.mX2), target.mX1 - reach);
            const s32 hi = std::min(std::max(line.mX1, line.mX2), target.mX2 + reach);
            for (s32 x = (lo / cell) * cell + cell / 2; x + cell / 2 <= hi; x += cell)
            {
                if (x - cell / 2 < lo)
                {
                    continue;
                }
                // (off its screen: from the next screen's last two cells on the side of the Slig's, thrown that way, so
                // that he is in on its screen well before the grenade goes off: 76 frames of flight from the throw)
                const s32 inCam = x % in.mCamW;
                const s32 sligCam = slig.CentreX() / in.mCamW;
                const bool fromLeft = x / in.mCamW == sligCam - 1 && inCam >= 615 - cell && inCam <= 615 + cell / 2;
                // (and a cell he can stop in: the first cell of a screen, 240 into it, is past its edge, walked to along it he goes
                // on over the gap (Bot's "past the screen's edge", 256..624). The Rupture Farms return's path 15: at Slig#4008 from
                // 6384,214, walked to from 6434 he came out at 5735 on the Slig's own screen, to and fro until it shot him.)
                const bool fromRight = x / in.mCamW == sligCam + 1 && inCam <= 240 + cell && inCam >= 256;
                const bool fromLedge = ledgeOver && x / in.mCamW == sligCam && hidden(x, line.mY1, slig.mHalf);
                // (and one he can stand up in: the cells under the platform of 200..300 are crouch height, no throw from there)
                const s32 shadeNode = fromShadow && nav ? nav->NodeAt(x, line.mY1, slig.mHalf, 12) : -1;
                if (fromShadow && (!hidden(x, line.mY1, slig.mHalf) || (shadeNode >= 0 && nav->Nodes()[shadeNode].mLow)))
                {
                    continue;
                }
                if (offScreen && !above && !fromLedge && ((!fromLeft && !fromRight) || line.mY1 / in.mCamH != target.mFloorY / in.mCamH))
                {
                    continue;
                }
                if (levelAcross && !above && x / in.mCamW != slig.CentreX() / in.mCamW)
                {
                    continue;
                }
                // (AO: not from the cell a lift is worked from, where he holds its lever and throws nothing (Abe::Motion_135_LiftGrabIdle):
                // Rupture Farms' path 20, the throw at Slig#3003 from 490,212 on the lift's top, pressed for 2000 frames)
                const s32 at = nav && !in.mIsAe ? nav->NodeAt(x, line.mY1, slig.mHalf, 12) : -1;
                bool liftLever = false;
                // (only for one asleep thrown at from over it: from the lift's top of Rupture Farms' return path 3, the throw at
                // Slig#5004 under its orb was planned and made from the floor beside it, and so as before)
                for (s32 k = 0; asleepAo && at >= 0 && k < nav->Nodes()[at].mEdgeCount; k++)
                {
                    liftLever = liftLever || nav->Edges()[nav->Nodes()[at].mFirstEdge + k].mKind == EdgeKind::eLift;
                }
                if (liftLever)
                {
                    continue;
                }
                // (and thrown down: flat, under an orb the others come back off)
                // (AO: and crouched, rolled along his floor and off its end down onto the Slig's under it (not from the top of a
                // hoist, where down is the climb down: GrenadeSligTask). Rupture Farms' path 15, Secret D: Slig#13005 under the boom machine's
                // ledge of 8722..8795,694, "toss a grenade to the left to blow up the Slig": a standing throw left from that
                // ledge comes back off the wall of 8670 and goes off on the ledge, by him; crouched at 8757 it rolled off the
                // ledge's end and went off at 8751 on the floor of 794, and the Slig was dead. Measured.)
                const bool crouchOk = !in.mIsAe;
                for (s32 way = 0; way < (crouchOk ? 10 : 8); way++)
                {
                    GrenadeShot shot;
                    shot.mX = x;
                    shot.mY = line.mY1;
                    shot.mFaceLeft = way % 2 == 1;
                    shot.mKind = way / 2 == 0 ? ThrowSpot::eLob : way / 2 == 1 ? ThrowSpot::eUp : way / 2 == 2 ? ThrowSpot::eForward : way / 2 == 3 ? ThrowSpot::eDown : ThrowSpot::eCrouched;
                    if (offScreen && !above && !fromLedge && shot.mFaceLeft != fromRight)
                    {
                        continue;
                    }
                    // Where it goes off, and from a little to either side of the cell's middle much the same:
                    // he does not stand to the pixel
                    bool good = true;
                    s32 ends[3] = {};
                    for (s32 k = 0; k < 3 && good; k++)
                    {
                        ThrowArc::Flight own;
                        if (!nav)
                        {
                            own = ThrowArc::Grenade(in, x + (k - 1) * 2, line.mY1, slig.mHalf, shot.mFaceLeft, shot.mKind, ThrowArc::kFuse, &off, true);
                        }
                        const ThrowArc::Flight& flight = nav ? ThrowArc::Grenade(*nav, x + (k - 1) * 2, line.mY1, slig.mHalf, shot.mFaceLeft, shot.mKind, ThrowArc::kFuse, &off, true) : own;
                        const ThrowArc::Point& end = flight.mPoints.back();
                        // (at one asleep from the screen over it, going off on its way down a little over the floor will do: the blast
                        // gets it as well, and he holds it to go off as it lands, GrenadeSligTask. Off the lift's top in Rupture Farms'
                        // path 20 a lob is still 15 over the floor of 715 by the end of the fuse.)
                        const s32 overFloor = asleepAo && above ? 30 : 3;
                        good = !flight.mUnder && end.mY - target.mFloorY <= 3 && target.mFloorY - end.mY <= overFloor && end.mX >= target.mX1 && end.mX <= target.mX2;
                        // (and asleep it lies where it is, not anywhere on its beat: by it. Without, a throw that goes off on its
                        // beat far from it is waited on for 600 frames at each cell for it to walk there, as for Slig#5004 asleep
                        // at 3462 in Rupture Farms' return path 3, thrown at from 3437..3537,215 to go off at 3560..3588)
                        good = good && (!asleepAo || std::abs(end.mX - (slig.mLive ? slig.mLiveX : slig.CentreX())) <= kGrenadeSure - 15);
                        for (const ThrowArc::Box& claw : claws)
                        {
                            good = good && !ThrowArc::Meets(flight, claw, slig.mHalf);
                        }
                        ends[k] = end.mX;
                    }
                    good = good && std::abs(ends[0] - ends[1]) <= 15 && std::abs(ends[2] - ends[1]) <= 15;
                    shot.mLandX = ends[1];
                    // (from a screen above, a floor or more over it: its blast is far under him)
                    // (AO, crouched: nor off the end of a ledge over the Slig's floor by more than the blast reaches up)
                    // (nor from a ledge over its floor by more than that: the blast is under him)
                    const bool overBlast = (shot.mKind == ThrowSpot::eCrouched || fromLedge) && (target.mFloorY - line.mY1) * (slig.mHalf ? 2 : 1) > ThrowArc::kGrenadeKillUp;
                    // (from a ledge over its floor: where it walks, on its beat)
                    const bool onBeat = slig.mBeatMax > slig.mBeatMin ? shot.mLandX >= slig.mBeatMin - 15 && shot.mLandX <= slig.mBeatMax + 15 : std::abs(shot.mLandX - slig.CentreX()) <= kGrenadeSure - 15;
                    // (one that stays: anywhere it walks, GrenadeSligTask throws as it is there)
                    const bool nearIt = stays ? shot.mLandX >= staysMin - (kGrenadeSure - 15) && shot.mLandX <= staysMax + (kGrenadeSure - 15) : std::abs(shot.mLandX - slig.CentreX()) <= kGrenadeSure - 15;
                    if (!good || (fromShadow ? !CoversBeat(shot.mLandX, beatLo, beatHi, x, slig.mHalf, 15) : (!above && !overBlast && std::abs(shot.mLandX - x) * (slig.mHalf ? 2 : 1) < ThrowArc::kGrenadeKillX)) ||
                        ((offScreen || above) && !fromLedge && !nearIt) || (fromLedge && !onBeat))
                    {
                        continue;
                    }
                    shot.mHidden = hidden(x, line.mY1, slig.mHalf) || offScreen || above;
                    // (one asleep is there while he is up there over it, its beat on his screen too (Slig::ShouldStillBeAlive): it is
                    // got where it lies, and he stays where he is. Measured on Rupture Farms' path 20: Slig#3003 asleep on its floor
                    // of 715 the whole time he stood on the lift's top.)
                    // (nor one that stays on its floor with him a screen up)
                    shot.mOffScreen = ((offScreen && !fromLedge) || (above && !asleepAo)) && !stays;
                    shot.mFromLedge = fromLedge;
                    // (and only from where there is a way in after it, as GrenadeSligTask has it (WayOntoScreen): none, it is wasted. The
                    // Rupture Farms return's path 15: thrown for the spawner's Slig of 5710,1175 from 5412,690, no way down from there.)
                    if (nav && shot.mOffScreen)
                    {
                        const s32 from = nav->NodeAt(x, line.mY1, slig.mHalf, 12);
                        if (from < 0 || WayOntoScreen(*nav, from, nav->CameraOf(slig.CentreX(), target.mFloorY - 5), slig.mHalf, shot.mLandX) < 0)
                        {
                            continue;
                        }
                    }
                    target.mShots.push_back(shot);
                }
            }
        }
        std::stable_sort(target.mShots.begin(), target.mShots.end(), [](const GrenadeShot& a, const GrenadeShot& b)
                         { return a.mHidden && !b.mHidden; });
        if (!target.mShots.empty())
        {
            targets.push_back(target);
        }
    }
    return targets;
}

bool Domain::BlastGetsOrb(s32 atX, s32 atY, s32 orbX, s32 orbY, bool half, bool aoClaw)
{
    const s32 scale = half ? 2 : 1;
    const s32 dx = std::abs(atX - orbX) * scale;
    const s32 dy = (atY - orbY) * scale;
    // (AO's claw: the air explosion's last box is 60 either side, 60 up and 30 down (AirExplosion.cpp), and any of it
    // that touches the claw does for it; some of that kept back for the claw's swing)
    if (aoClaw)
    {
        return dx <= 60 && dy >= -20 && dy <= 60;
    }
    return dx <= 40 && dy >= -50 && dy <= 50;
}

std::vector<Domain::OrbTarget> Domain::OrbTargets(const NavInput& in, const World& world, const NavGraph* nav)
{
    std::vector<OrbTarget> targets;
    // (AO too: a claw goes at any blow, AO's SecurityClaw::VTakeDamage. Zulag 3's Door #3, path 7: "throw another grenade
    // after 4 beeps to destroy the anti-chant droid on this screen", the claw of 2602)
    // (as NavGraph has it: all of him in the zone)
    const auto hidden = [&in](s32 x, s32 y, bool half)
    {
        for (const NavFeature& f : in.mFeatures)
        {
            if (f.mKind == FeatureKind::eInvisibleZone && x - (half ? 13 : 25) >= f.mX1 && x + (half ? 13 : 25) <= f.mX2 && y >= f.mY1 + NavGraph::ZoneTall(in, true) && y <= f.mY2 + 4)
            {
                return true;
            }
        }
        return false;
    };
    // (AO: and the moving bombs where they wait at their stoppers, a grenade timed to go off by one there: Zulag 3's Door #2,
    // path 5, "throw a grenade to blow up a mine ... Wait for the left mine to stop briefly then hit it with a grenade".
    // As an orb of their own there, its id the bomb's.)
    std::vector<Entity> candidates = world.mEntities;
    std::vector<std::pair<s32, s32>> bombAt(candidates.size(), {0, 0});
    for (const NavFeature& stop : in.mIsAe ? NoneOf<NavFeature>() : in.mFeatures)
    {
        if (stop.mKind != FeatureKind::eBombStopper)
        {
            continue;
        }
        const NavFeature* bomb = nullptr;
        for (const NavFeature& m : in.mFeatures)
        {
            // (the nearest of them, gone or not: one gone, its stopper is no other's. Zulag 3's Door #2, path 5: with the
            // left mine got, its stopper went to the right one, and four grenades went off where that one never comes.)
            if (m.mKind == FeatureKind::eFlyingMine && m.mHalf == stop.mHalf && std::abs(m.mX1 - stop.mX1) < 300 && std::abs(m.mY1 - stop.mY1) < 200 &&
                world.Find(m.mId) &&
                (!bomb || std::abs(m.mX1 - stop.mX1) < std::abs(bomb->mX1 - stop.mX1)))
            {
                bomb = &m;
            }
        }
        if (!bomb || world.Find(bomb->mId)->mGone)
        {
            continue;
        }
        Entity fake;
        fake.mKind = EntityKind::eSecurityOrb;
        fake.mId = bomb->mId;
        fake.mHalf = stop.mHalf;
        // (it stops with its foot some 10 under the stopper's bottom, its box 24 up from there: Door #2's at 533,649..673
        // held the mine at 537,683)
        const s32 bx = (stop.mX1 + stop.mX2) / 2;
        const s32 by = stop.mY2 + 10;
        fake.mX1 = bx;
        fake.mY1 = by - 24;
        fake.mX2 = bx;
        fake.mY2 = by;
        candidates.push_back(fake);
        bombAt.push_back({bx, by});
    }
    // (the flying mines' tracks, for the bombs' throws)
    const std::vector<BombCycle::Track> mineTracks = candidates.size() > world.mEntities.size() ? BombCycle::Tracks(in) : std::vector<BombCycle::Track>{};
    for (std::size_t ci = 0; ci < candidates.size(); ci++)
    {
        const Entity& orb = candidates[ci];
        const bool isBomb = ci >= world.mEntities.size();
        if (orb.mKind != EntityKind::eSecurityOrb || orb.mGone)
        {
            continue;
        }
        bool machine = false;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            const Entity& e = world.mEntities[k];
            // (AO's boom machine is a sack to the rest of the bot, mInputs[1] 0: known by its TLV)
            const bool aoMachine = !in.mIsAe && k < world.mTlvs.size() && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvType == ReliveTypes::eBoomMachine;
            machine = machine || (e.mKind == EntityKind::eRockSack && (in.mIsAe ? e.mInputs[1] == 2 : aoMachine) && !e.mGone && e.mHalf == orb.mHalf);
        }
        if (!machine)
        {
            continue;
        }
        // (it comes back off the orb itself, and off the others there are; AO's claw is no wall to it)
        std::vector<ThrowArc::Box> off;
        for (const Entity& e : world.mEntities)
        {
            // (AO's claws too: SecurityClaw sets CanExplode as the orb does, so the grenade comes back off the claw's box as
            // off an orb's; the box of all it covers as it swings. The Rupture Farms return's path 16, SecurityOrb#10010 at
            // 3537,1137: from 3462,1173 "to go off at 3570,1154" the grenade came back off the claw's corner at 3548,1105 and
            // fell down the gap to the floor below, to go off by the Mudokon there and him: 4 of 4 throws.)
            if (e.mKind == EntityKind::eSecurityOrb && !e.mGone && e.mHalf == orb.mHalf)
            {
                off.push_back(ThrowArc::BoxOf(e.mX1, e.mY1, e.mHalf, in.mIsAe ? world.mOrbBox : world.mClawBox));
            }
        }
        OrbTarget target;
        target.mOrb = orb.mId;
        target.mBomb = isBomb;
        target.mBombX = bombAt[ci].first;
        target.mBombY = bombAt[ci].second;
        const s32 floorType = orb.mHalf ? 4 : 0;
        const s32 cell = NavGraph::GridStep(orb.mHalf);
        const s32 scale = orb.mHalf ? 2 : 1;
        // (for a moving bomb, not from where a mine's track goes by him: he waits there till it comes to its stopper, and
        // a mine going round comes into him first. Zulag 3's Door #2, path 5: from 362,793 under the left mine's way down,
        // to throw at the right one, he died 6 times.)
        const auto onTrack = [&mineTracks, &orb](s32 x, s32 y)
        {
            // (as he throws, holding it the while: his box reaches some 32 to a side. Zulag 3's Door #2, path 5, at 440,693 on
            // the middle platform, 22 clear of the left mine's track, and dead as it came up by him with the grenade held)
            return BombCycle::TrackReaches(mineTracks, orb.mHalf, x, y);
        };
        for (const NavLine& line : in.mLines)
        {
            if (line.mType != floorType || line.mY1 != line.mY2 || std::abs(line.mY1 - orb.mY1) > 200)
            {
                continue;
            }
            const s32 lo = std::max(std::min(line.mX1, line.mX2), orb.mX1 - 300);
            const s32 hi = std::min(std::max(line.mX1, line.mX2), orb.mX1 + 300);
            for (s32 x = (lo / cell) * cell + cell / 2; x + cell / 2 <= hi; x += cell)
            {
                // (from the orb's own screen: off it the orb is not there to be blown up. The Barracks' path 7:
                // four grenades from 887 and 987 went off by the orb at 1175 on the next screen, and it stayed.)
                if (x - cell / 2 < lo || x / in.mCamW != orb.mX1 / in.mCamW || (line.mY1 - 5) / in.mCamH != orb.mY1 / in.mCamH || (isBomb && onTrack(x, line.mY1)))
                {
                    continue;
                }
                // The throw from this cell that goes off nearest the orb, and does so a little sooner or later
                // and from a little to either side too
                OrbShot bestShot;
                s32 bestOff = -1;
                for (s32 way = 0; way < 6; way++)
                {
                    const bool left = way % 2 == 1;
                    const ThrowSpot::Kind kind = way / 2 == 0 ? ThrowSpot::eLob : way / 2 == 1 ? ThrowSpot::eUp : ThrowSpot::eForward;
                    // (held longer it flies for fewer frames of the same flight)
                    ThrowArc::Flight own[3];
                    const ThrowArc::Flight* flights[3];
                    for (s32 k = 0; k < 3; k++)
                    {
                        if (nav)
                        {
                            flights[k] = &ThrowArc::Grenade(*nav, x + (k - 1) * 2, line.mY1, orb.mHalf, left, kind, ThrowArc::kFuse, &off);
                        }
                        else
                        {
                            own[k] = ThrowArc::Grenade(in, x + (k - 1) * 2, line.mY1, orb.mHalf, left, kind, ThrowArc::kFuse, &off);
                            flights[k] = &own[k];
                        }
                    }
                    if (flights[0]->mUnder || flights[1]->mUnder || flights[2]->mUnder)
                    {
                        continue;
                    }
                    for (s32 hold = 4; hold <= ThrowArc::kFuse - 8; hold += 2)
                    {
                        bool good = true;
                        for (s32 k = 0; k < 9 && good; k++)
                        {
                            const ThrowArc::Point& end = flights[k % 3]->mPoints[ThrowArc::kFuse - hold + (k / 3 - 1) * 2];
                            good = BlastGetsOrb(end.mX, end.mY, orb.mX1, orb.mY1, orb.mHalf, !in.mIsAe);
                        }
                        const ThrowArc::Point at = flights[1]->mPoints[ThrowArc::kFuse - hold];
                        // (not from where it goes off by him: his box is in the blast 85 from it, and under it)
                        if (!good || (std::abs(at.mX - x) * scale < ThrowArc::kGrenadeKillX && std::abs(at.mY - line.mY1) * scale < ThrowArc::kGrenadeKillDown + 30))
                        {
                            continue;
                        }
                        const s32 off = std::abs(at.mX - orb.mX1) + std::abs(at.mY - (orb.mY1 + 12 / scale));
                        if (bestOff < 0 || off < bestOff)
                        {
                            bestOff = off;
                            bestShot.mX = x;
                            bestShot.mY = line.mY1;
                            bestShot.mFaceLeft = left;
                            bestShot.mKind = kind;
                            bestShot.mHold = hold;
                            bestShot.mAtX = at.mX;
                            bestShot.mAtY = at.mY;
                        }
                    }
                }
                if (bestOff >= 0)
                {
                    bestShot.mHidden = hidden(x, line.mY1, orb.mHalf);
                    target.mShots.push_back(bestShot);
                }
            }
        }
        std::stable_sort(target.mShots.begin(), target.mShots.end(), [](const OrbShot& a, const OrbShot& b)
                         { return a.mHidden && !b.mHidden; });
        // (AO: a throw from a cell at a screen's edge is the last choice; the moving bombs are AO's alone, timed by their lap)
        target.mAvoidsAScreensEdge = !in.mIsAe;
        if (!target.mShots.empty())
        {
            targets.push_back(target);
        }
    }
    return targets;
}

bool Domain::FlierRoomAbove(const NavInput& in, bool half, s32 x, s32 y)
{
    for (const s32 side : {-kFlierSide, 0, kFlierSide})
    {
        if (!FartFlight::Open(in, half, FartFlight::Point{x + side, y - 36}, FartFlight::Point{x + side, y - 36 - kRiseOverBlast - 4}))
        {
            return false;
        }
    }
    return true;
}

std::vector<Domain::FlierTarget> Domain::FlierTargets(const NavInput& marked, const World& world, const Entity& spawner, s32 mineReach)
{
    // (without the floors kept off for its targets, GameView's MarkFlierTargets: those are no walls in the air, and
    // with them in the planning saw every grenade and way blocked. Zulag 11's Sligs at 1650 and 1750.)
    NavInput in = marked;
    // (nor the floors NavGraph::Build makes of a lift's stops: the platform is at one of them, and the shaft is the
    // way down through the air. Zulag 11's flying Slig, down the lift shafts at 1179..1247 and 2129..2197.)
    in.mLines.erase(std::remove_if(in.mLines.begin(), in.mLines.end(), [&marked, &world](const NavLine& line)
                                   {
                                       for (const NavFeature& f : marked.mFeatures)
                                       {
                                           if (f.mKind == FeatureKind::eLiftStop && line.mY1 == line.mY2 && line.mY1 == f.mY1 && line.mX1 == f.mX1 + 4 && line.mX2 == f.mX2 - 4)
                                           {
                                               return !world.LiftAtStop(f.mX1, f.mX2, f.mY1, f.mA != 0);
                                           }
                                       }
                                       return false;
                                   }),
                   in.mLines.end());
    in.mFeatures.erase(std::remove_if(in.mFeatures.begin(), in.mFeatures.end(), [](const NavFeature& f)
                                      { return f.mKind == FeatureKind::eDanger && f.mA == 1 && f.mSwitch == World::HazardSwitch(f.mId); }),
                       in.mFeatures.end());
    std::vector<FlierTarget> targets;
    const FartFlight::Point from{spawner.CentreX(), (spawner.mY1 + spawner.mY2) / 2};
    // What is shut as things are (gates, electric walls, trap doors), and which feature each is
    std::vector<s32> which;
    // (AE, saving them, the Brewery: not the electric walls a zone turns on and off, FlierGates; the flying Slig waits
    // for them to go off, FlierBombTask)
    const std::vector<NavLine> shut = in.mIsAe && in.mSaves && in.mZulag2 ? FlierGates(in, spawner.mHalf, &world, &which) : FartFlight::Gates(in, spawner.mHalf, &world, &which);
    const auto screen = [&in](s32 x, s32 y)
    {
        return std::make_pair(x / in.mCamW, y / in.mCamH);
    };
    for (const Entity& slig : world.mEntities)
    {
        // (or a mine: its grenades go off by one as well as by a Slig. Terminal 5: "Use his grenades to blow up all
        // of the mines on the next screens to the right".)
        const bool mine = slig.mKind == EntityKind::eMine;
        if ((slig.mKind != EntityKind::eSlig && !mine) || slig.mGone || (!mine && slig.mSwitch > 1) || slig.mHalf != spawner.mHalf || world.mFleechKilled.count(slig.mId) != 0)
        {
            continue;
        }
        bool orb = mine;
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && screen(e.mX1, e.mY1) == screen(slig.CentreX(), slig.mY1));
        }
        // The floor it stands on: the first under the top of where the map puts it
        s32 floorY = -1;
        s32 floorX1 = 0;
        s32 floorX2 = 0;
        for (const NavLine& line : in.mLines)
        {
            if (line.mType == (slig.mHalf ? 4 : 0) && std::min(line.mX1, line.mX2) <= slig.CentreX() && std::max(line.mX1, line.mX2) >= slig.CentreX() && line.mX1 != line.mX2)
            {
                const s32 y = line.mY1 + (line.mY2 - line.mY1) * (slig.CentreX() - line.mX1) / (line.mX2 - line.mX1);
                if (y >= slig.mY1 + 5 && (floorY < 0 || y < floorY))
                {
                    floorY = y;
                    floorX1 = std::min(line.mX1, line.mX2);
                    floorX2 = std::max(line.mX1, line.mX2);
                }
            }
        }
        // (and within a flight of the spawner: a way through the air is not looked for to the other end of the path)
        // (twice as far for Sligs: Zulag 11's flying Slig is let out at the top left and its Sligs are four screens
        // down)
        if (!orb || floorY < 0 || floorY - slig.mY1 > 60 || std::abs(slig.CentreX() - from.mX) + std::abs(floorY - from.mY) > (mine ? (mineReach > 0 ? mineReach : kFlierReach) : 2 * kFlierReach))
        {
            continue;
        }
        FlierTarget target;
        target.mSlig = slig.mId;
        target.mX = slig.CentreX();
        target.mFloorY = floorY;
        target.mMine = mine;
        bool needsKnown = false;
        // (where there are crates on its screen, for the Sligs of the background: also from in front of one of them
        // for where it walks to along its floor, to be thrown when it is there. Zulag 11: none in front of a crate
        // for Slig#8002 where it stands at 1989, and waited for in the open at 1875 it was seen.)
        std::vector<FlierFlight::Shot> tries = FlierFlight::Shots(target.mX, floorY, floorX1, floorX2);
        {
            bool crates = false;
            for (const NavFeature& f : in.mFeatures)
            {
                crates = crates || (f.mKind == FeatureKind::eZCover && screen((f.mX1 + f.mX2) / 2, (f.mY1 + f.mY2) / 2) == screen(slig.CentreX(), slig.mY1));
            }
            const auto inCrate = [&in, &screen](s32 x, s32 y)
            {
                for (const NavFeature& f : in.mFeatures)
                {
                    if (f.mKind == FeatureKind::eZCover && f.mX1 <= x - 38 && x + 38 <= f.mX2 && f.mY1 <= y - 45 && y + 20 <= f.mY2 && screen(x - 40, y) == screen(x, y) && screen(x + 40, y) == screen(x, y))
                    {
                        return true;
                    }
                }
                return false;
            };
            for (s32 x = target.mX - 160; crates && x <= target.mX + 160; x += 20)
            {
                if (x == target.mX || x < floorX1 || x > floorX2 || screen(x, floorY - 5) != screen(slig.CentreX(), slig.mY1))
                {
                    continue;
                }
                for (const FlierFlight::Shot& other : FlierFlight::Shots(x, floorY, floorX1, floorX2))
                {
                    if (inCrate(other.mX, other.mY) && inCrate(other.mWaitX, other.mWaitY))
                    {
                        tries.push_back(other);
                    }
                }
            }
        }
        // (AE, saving them, the Brewery's Zulag 2: not from just in at the side of the screen it comes from, 20 in instead. The
        // game's screen is still the one before there, and the grenade finds no mine: Mine#4002 at 1987 from 1879, 4 into
        // the screen of 1875, from the spawner at 1825; three grenades and it was given up, and the pair #2004/#2006 with
        // it, z2/runs/r28_s1.)
        if (in.mIsAe && in.mSaves && in.mZulag2)
        {
            for (FlierFlight::Shot& shot : tries)
            {
                if (AtScreenEdge(shot.mX, from.mX, in.mCamW))
                {
                    const s32 dx = from.mX < shot.mX ? 20 - shot.mX % in.mCamW : in.mCamW - 20 - shot.mX % in.mCamW;
                    shot.mX += dx;
                    shot.mWaitX += dx;
                    shot.mLandX += dx;
                }
            }
        }
        for (const FlierFlight::Shot& shot : tries)
        {
            // Nothing of the path in the grenade's way until it comes down, nor in the flying Slig's way there.
            // What is shut and a switch opens (a trap door the grenade would be thrown up under, an electric
            // wall on the way or right by the place: one that is on also gets a flying Slig that only comes
            // near it) is to be open first.
            bool can = world.mNoBomb.count(slig.mId) == 0;
            // (a mine sets off the ones by it: not from over another of its row, nor waited by one. Terminal 5:
            // the grenade for the mine at 1637 was thrown from 1745, and the row's last one at 1712 burst the
            // flying Slig 56 off it nine frames later.)
            for (const Entity& other : world.mEntities)
            {
                if (mine && other.mKind == EntityKind::eMine && !other.mGone && other.mId != slig.mId && other.mHalf == slig.mHalf && std::abs(other.mY2 - floorY) <= 120)
                {
                    can = can && std::abs(other.CentreX() - shot.mX) >= kMineBlast && std::abs(other.CentreX() - shot.mWaitX) >= kMineBlast;
                }
            }
            std::vector<u8> gateNeeded(shut.size(), 0);
            s32 px = shot.mX;
            s32 py = shot.mY - FlierFlight::kGrenadeUp;
            for (s32 frame = 1; can && frame < shot.mFrames; frame++)
            {
                s32 gx = 0;
                s32 gy = 0;
                FlierFlight::GrenadeAt(shot.mX, shot.mY, shot.mFaceLeft, frame, gx, gy);
                can = FartFlight::Open(in, slig.mHalf, FartFlight::Point{px, py}, FartFlight::Point{gx, gy});
                for (std::size_t g = 0; can && g < shut.size(); g++)
                {
                    const std::vector<NavLine> one{shut[g]};
                    gateNeeded[g] = gateNeeded[g] || !FartFlight::Open(in, slig.mHalf, FartFlight::Point{px, py}, FartFlight::Point{gx, gy}, &one);
                }
                px = gx;
                py = gy;
            }
            // (and on the Slig's screen: the game has only the screen the flying Slig is on, and a grenade from
            // the next one finds no Slig. Its box is drawn from 23 over its point.)
            can = can && screen(shot.mX, shot.mY - 25) == screen(slig.CentreX(), slig.mY1) && screen(shot.mWaitX, shot.mWaitY - 25) == screen(slig.CentreX(), slig.mY1);
            // (and from where it waits to where it throws nothing in its way, with its sides: under a floor that
            // goes on over the place it would wait at, it does not get up to throw)
            for (const s32 side : {-kFlierSide, 0, kFlierSide})
            {
                can = can && FartFlight::Open(in, slig.mHalf, FartFlight::Point{shot.mWaitX + side, shot.mWaitY}, FartFlight::Point{shot.mX + side, shot.mY - kFlierSide});
            }
            std::vector<std::pair<s32, s32>> corners;
            if (can && !FlierWay(in, slig.mHalf, from.mX, from.mY, shot.mWaitX, shot.mWaitY, &shut, corners, &world))
            {
                can = FlierWay(in, slig.mHalf, from.mX, from.mY, shot.mWaitX, shot.mWaitY, nullptr, corners, &world);
                std::vector<FartFlight::Point> way;
                for (const std::pair<s32, s32>& corner : corners)
                {
                    way.push_back({corner.first, corner.second});
                }
                for (std::size_t g = 0; can && g < shut.size(); g++)
                {
                    gateNeeded[g] = gateNeeded[g] || FartFlight::Through(from, way, shut[g]);
                }
            }
            std::vector<std::pair<s32, s32>> needs;
            for (std::size_t g = 0; can && g < shut.size(); g++)
            {
                const NavFeature& f = in.mFeatures[which[g]];
                const bool near = f.mKind == FeatureKind::eBarrier && std::abs(shut[g].mX1 - shot.mX) <= 45 && std::min(shot.mY, shot.mWaitY) <= shut[g].mY2 + 40 && std::max(shot.mY, shot.mWaitY) >= shut[g].mY1 - 20;
                if (near || gateNeeded[g])
                {
                    can = f.mSwitch > 1;
                    needs.push_back({f.mSwitch, f.mStartClosed ? 1 : 0});
                }
            }
            if (!can)
            {
                continue;
            }
            if (needs.empty())
            {
                target.mShots.push_back(shot);
            }
            else if (!needsKnown)
            {
                needsKnown = true;
                target.mNeeds = needs;
            }
        }
        if (!target.mShots.empty())
        {
            target.mNeeds.clear();
        }
        // With a Slig of the background awake on the screen, first the places to wait and throw from that are in
        // front of a crate: it shoots the flying Slig anywhere else on its screen once it faces it, and a Slig
        // that walks turns before a throw is done. Zulag 11: the throw from 1554,1440 for Slig#7000, in the
        // open, and the one at 1584,1420 turned and shot it. (Its box as measured there: up to 31 to each side,
        // 36 over its point and 13 under: it is drawn some 20 under where it is going. With some 15 to spare for how
        // it sways about where it is steered to: Zulag 11, at 1890 for Slig#8002, 15 in, it swayed out to 1872. And
        // not by the edge of a screen: the game's camera goes over to the next a little after it, and the Sligs of
        // the one it left still see it.)
        // (or crates there in front of which the Sligs of the background do not see: they are there for them, and
        // those of the next screen are not seen yet)
        bool zWatched = false;
        for (const SligAt& other : world.mSligs)
        {
            zWatched = zWatched || (!other.mPossessed && !other.mAsleep && other.mZShoot && screen(other.mX, other.mY - 5) == screen(slig.CentreX(), slig.mY1));
        }
        for (const NavFeature& f : in.mFeatures)
        {
            zWatched = zWatched || (f.mKind == FeatureKind::eZCover && screen((f.mX1 + f.mX2) / 2, (f.mY1 + f.mY2) / 2) == screen(slig.CentreX(), slig.mY1));
        }
        if (zWatched)
        {
            const auto covered = [&in, &screen](s32 x, s32 y)
            {
                for (const NavFeature& f : in.mFeatures)
                {
                    if (f.mKind == FeatureKind::eZCover && f.mX1 <= x - 38 && x + 38 <= f.mX2 && f.mY1 <= y - 45 && y + 20 <= f.mY2 && screen(x - 40, y) == screen(x, y) && screen(x + 40, y) == screen(x, y))
                    {
                        return true;
                    }
                }
                return false;
            };
            // (and of those in cover, the nearest where it comes from first: one further on is past more of the
            // Sligs of the background, and one of them on its beat between may never let it by. Zulag 11: the
            // throw from 1770 for Slig#7000 is past the one walking 1631..1688, the cover at 1587..1686 is over
            // Slig#7000 itself.)
            // (first of all, those that come down where it is: Zulag 11, from 1636 to come down at 1520 for Slig#7000,
            // which walks 1662..1812, seven times)
            const s32 at = target.mX;
            std::stable_sort(target.mShots.begin(), target.mShots.end(), [&covered, &from, at](const FlierFlight::Shot& a, const FlierFlight::Shot& b)
                             {
                                 const bool ca = covered(a.mX, a.mY) && covered(a.mWaitX, a.mWaitY);
                                 const bool cb = covered(b.mX, b.mY) && covered(b.mWaitX, b.mWaitY);
                                 if (ca != cb)
                                 {
                                     return ca;
                                 }
                                 // (and of those as near, the higher: a throw turns the Sligs of the floor on the
                                 // screen to it, and they shoot some 55 over their floor, while it is drawn some 20
                                 // under its point. Zulag 11: shot at 1440 over the floor at 1499.)
                                 if (!ca)
                                 {
                                     return false;
                                 }
                                 const s32 la = std::abs(a.mLandX - at) / 40;
                                 const s32 lb = std::abs(b.mLandX - at) / 40;
                                 if (la != lb)
                                 {
                                     return la < lb;
                                 }
                                 const s32 na = std::abs(a.mWaitX - from.mX) / 60;
                                 const s32 nb = std::abs(b.mWaitX - from.mX) / 60;
                                 return na != nb ? na < nb : a.mY < b.mY;
                             });
        }
        if (!target.mShots.empty() || needsKnown)
        {
            targets.push_back(target);
        }
    }
    return targets;
}

// Which flying Sligs are to be got rid of before their stretch is gone into (FeatureKind::eDanger with mA 1)
void MarkFliers(const NavInput& in, World& world)
{
    for (Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eFlier)
        {
            continue;
        }
        e.mInputs[0] = 0;
        for (const NavFeature& f : in.mFeatures)
        {
            if (f.mKind == FeatureKind::eDanger && f.mId == e.mId && f.mA == 1)
            {
                e.mInputs[0] = 1;
            }
        }
    }
}

// The floors of the Sligs a flying Slig is to get rid of (Domain::FlierTargets): nothing is crossed onto one near
// its Slig until that is dead
void MarkFlierTargets(NavInput& in, const World& world)
{
    for (const Entity& spawner : world.mEntities)
    {
        if (spawner.mKind != EntityKind::eFlierSpawner)
        {
            continue;
        }
        bool orb = false;
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && e.mX1 / in.mCamW == spawner.CentreX() / in.mCamW && e.mY1 / in.mCamH == spawner.mY1 / in.mCamH);
        }
        if (orb)
        {
            continue;
        }
        for (const Domain::FlierTarget& target : Domain::FlierTargets(in, world, spawner))
        {            // (a mine is no floor to be kept off: it is in the graph as a mine)
            if (target.mMine)
            {
                continue;
            }

            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = target.mX - Domain::kFlierTargetX;
            f.mX2 = target.mX + Domain::kFlierTargetX;
            f.mY1 = target.mFloorY - Domain::kFlierTargetY;
            f.mY2 = target.mFloorY + Domain::kFlierTargetY;
            f.mHalf = spawner.mHalf;
            f.mA = 1;
            f.mId = target.mSlig;
            f.mSwitch = World::HazardSwitch(target.mSlig);
            in.mFeatures.push_back(f);
        }
    }
}

// The floors by Sligs asleep that a mine beside them keeps from being got past quietly (Domain::SleeperMines): nothing
// is crossed onto one until its Slig is dead
void MarkSleeperMines(NavInput& in, const World& world)
{
    for (const Domain::SleeperMine& sleeper : Domain::SleeperMines(world))
    {
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = sleeper.mX1;
        f.mX2 = sleeper.mX2;
        f.mY1 = sleeper.mFloorY - Domain::kGrenadeFloorY;
        f.mY2 = sleeper.mFloorY + Domain::kGrenadeFloorY;
        f.mHalf = sleeper.mHalf;
        f.mA = 1;
        f.mId = sleeper.mSlig;
        f.mSwitch = World::HazardSwitch(sleeper.mSlig);
        in.mFeatures.push_back(f);
    }
}

void MarkGrenadeTargets(NavInput& in, const World& world)
{
    for (const Domain::GrenadeTarget& target : Domain::GrenadeTargets(in, world))
    {
        const Entity* slig = world.Find(target.mSlig);
        // (AO: one asleep is gone by quietly, as ever: its floor isn't shut till it is dead)
        if (!in.mIsAe && slig && slig->mState == 1)
        {
            continue;
        }
        // (nor, AO, one awake over a floor with a shadow: gone by in the shadow as before, Domain::GrenadeTarget::mShadowed. Shut,
        // the Rupture Farms return's path 14 had no way past the Slig of 3008, which no throw of his reaches.)
        // (AE: one thrown at from the shadow of its own floor, Domain::GrenadeTarget::mFromShadow: its beat is entered as ever, for the
        // grenade, and not left alive: the throw is made from inside it. mA 5: shut on the way out of it only, NavGraph.)
        if (target.mFromShadow)
        {
            NavFeature f;
            f.mKind = FeatureKind::eDanger;
            f.mX1 = target.mBeatMin - 40;
            f.mX2 = target.mBeatMax + 25;
            f.mY1 = target.mFloorY - Domain::kGrenadeFloorY;
            f.mY2 = target.mFloorY + Domain::kGrenadeFloorY;
            f.mHalf = slig && slig->mHalf;
            f.mA = 5;
            f.mId = target.mSlig;
            f.mSwitch = World::HazardSwitch(target.mSlig);
            in.mFeatures.push_back(f);
            continue;
        }
        if (target.mShadowed)
        {
            continue;
        }
        // (AO: nor one thrown at from off its screen, Domain::GrenadeShot::mOffScreen: he goes onto its floor for the boom
        // machine there, and the way out it stands on waits on it dead. The Rupture Farms return's path 4, the Slig on the
        // door of 4636 with the machine of 4400 by the way in.)
        // (nor one thrown at only from off its screen or from a shadow on a ledge over its floor, mFromLedge: its floor is gone by as
        // it was with no throw at all. Shut, the Rupture Farms return's path 16 had no way back up from the boom machine of
        // 3638,1174 onto the floor of Slig#9010 and the ledge over it, and so no grenade for it.)
        bool offScreen = !target.mShots.empty();
        for (const Domain::GrenadeShot& shot : target.mShots)
        {
            offScreen = offScreen && (shot.mOffScreen || shot.mFromLedge);
        }
        if (offScreen)
        {
            continue;
        }
        NavFeature f;
        f.mKind = FeatureKind::eDanger;
        f.mX1 = target.mX1;
        f.mX2 = target.mX2;
        f.mY1 = target.mFloorY - Domain::kGrenadeFloorY;
        f.mY2 = target.mFloorY + Domain::kGrenadeFloorY;
        f.mHalf = slig && slig->mHalf;
        f.mA = 1;
        f.mId = target.mSlig;
        f.mSwitch = World::HazardSwitch(target.mSlig);
        in.mFeatures.push_back(f);
    }
}

} // namespace BotAe
