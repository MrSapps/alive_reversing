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
#include "../../Planner/DomainHelpers.hpp"

namespace BotAe {

bool Domain::ShutBetween(const NavGraph& nav, const World& world, s32 x1, s32 x2, s32 floorY, bool half)
{
    for (const NavFeature& door : nav.Input().mFeatures)
    {
        const s32 dx = (door.mX1 + door.mX2) / 2;
        if (door.mKind == FeatureKind::eBarrier && door.mSolid && !door.mBeam && door.mHalf == half && door.mSwitch > 1 && std::abs(door.mY2 - floorY) <= 30 &&
            (world.Switch(door.mSwitch) != 0) != door.mStartClosed && dx > std::min(x1, x2) && dx < std::max(x1, x2))
        {
            return true;
        }
    }
    return false;
}

// A Slog can come to him (or a bone thrown to where he is) if no slam door is shut between them on its floor: a fact of the game, for every profile.
// Bonewerkz' path 2, Annex 6: the Slogs are behind slam door #14000 until the foot switch; the awake one of 2876 cannot come at him.
bool Domain::SlogCanGetTo(const NavGraph& nav, const World& world, const SlogAt& slog, s32 x, bool half)
{
    return !ShutBetween(nav, world, slog.mX, x, slog.mY, half);
}

bool Domain::SlogPen::Shut(const World& world, s32 i) const
{
    // (SlamDoor: shut while the switch is the opposite of how it starts)
    return (world.Switch(mDoorSwitch[i]) != 0) != mStartClosed[i];
}

bool Domain::FindSlogPen(const NavGraph& nav, const World& world, const Entity& mud, const Entity& portal, SlogPen& pen)
{
    pen = SlogPen{};
    const s32 mx = mud.CentreX();
    const s32 px = portal.CentreX();
    if (!nav.Input().mIsAe || mud.mHalf || portal.mHalf || px <= mx || std::abs(portal.mY2 - mud.mY2) > 30)
    {
        return false;
    }
    const s32 at = nav.NodeAt(mx, mud.mY2, false, 12);
    if (at < 0)
    {
        return false;
    }
    pen.mFloorY = nav.Nodes()[at].mY;
    // The doors across its floor between it and the portal
    std::vector<const NavFeature*> doors;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        const s32 fx = (f.mX1 + f.mX2) / 2;
        if (f.mKind == FeatureKind::eBarrier && f.mSolid && !f.mBeam && !f.mHalf && f.mSwitch > 1 && fx > mx && fx < px && std::abs(f.mY1 - pen.mFloorY) <= 30)
        {
            doors.push_back(&f);
        }
    }
    if (doors.size() != 4)
    {
        return false;
    }
    std::sort(doors.begin(), doors.end(), [](const NavFeature* a, const NavFeature* b)
              { return a->mX1 < b->mX1; });
    for (s32 i = 0; i < 4; i++)
    {
        pen.mDoorX[i] = (doors[i]->mX1 + doors[i]->mX2) / 2;
        pen.mDoorSwitch[i] = doors[i]->mSwitch;
        pen.mStartClosed[i] = doors[i]->mStartClosed;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eLever && !e.mHalf && e.mSwitch == pen.mDoorSwitch[i] && e.mY2 < pen.mFloorY - 40 && std::abs(e.CentreX() - pen.mDoorX[i]) < 400)
            {
                if (pen.mLever[i] != 0)
                {
                    return false;
                }
                pen.mLever[i] = e.mId;
            }
        }
        if (pen.mLever[i] == 0)
        {
            return false;
        }
    }
    // The foot switches of the floor, in the order the walk to the portal steps on them: the last door's in front of the
    // first door, the third's between the first two, the second's between the last two, the first's past the last
    const s32 from[4] = {mx, pen.mDoorX[0], pen.mDoorX[2], pen.mDoorX[3]};
    const s32 to[4] = {pen.mDoorX[0], pen.mDoorX[1], pen.mDoorX[3], px + 30};
    const s32 sw[4] = {pen.mDoorSwitch[3], pen.mDoorSwitch[2], pen.mDoorSwitch[1], pen.mDoorSwitch[0]};
    for (s32 i = 0; i < 4; i++)
    {
        bool found = false;
        for (const Entity& e : world.mEntities)
        {
            found = found || (e.mKind == EntityKind::eFootSwitch && e.mInputs[0] == 1 && !e.mHalf && e.mSwitch == sw[i] && std::abs(e.mY2 - pen.mFloorY) <= 30 && e.CentreX() > from[i] && e.CentreX() < to[i]);
        }
        if (!found)
        {
            return false;
        }
    }
    bool slog = false;
    for (const Entity& e : world.mEntities)
    {
        slog = slog || (e.mKind == EntityKind::eSlog && !e.mGone && !e.mHalf && std::abs(e.mY2 - pen.mFloorY) <= 30 && e.CentreX() > mx - 400 && e.CentreX() < px + 100);
    }
    // (one put there asleep is no entity: GameView keeps where it sleeps, and it is about as a Slog once woken)
    for (const RockAt& at : world.mSlogsAsleepAt)
    {
        slog = slog || (!at.mHalf && std::abs(at.mY - pen.mFloorY) <= 30 && at.mX > mx - 400 && at.mX < px + 100);
    }
    for (const SlogAt& at : world.mSlogs)
    {
        slog = slog || (std::abs(at.mY - pen.mFloorY) <= 30 && at.mX > mx - 400 && at.mX < px + 100);
    }
    if (!slog)
    {
        return false;
    }
    // The cells he works it from, on the floor of the levers
    const s32 cam = nav.CameraOf(mx, pen.mFloorY - 5);
    pen.mScreenEdge = (cam % 256 + 1) * nav.Input().mCamW;
    const Entity* last = world.Find(pen.mLever[3]);
    pen.mFarCell = last ? UseNode(nav, *last, nullptr) : -1;
    // (on to the far end of that floor: by the last lever he stands in the sight of the Slig of the background there,
    // which shot him as he chanted to burst it; at the end of the floor, as by hand, it didn't)
    if (pen.mFarCell >= 0)
    {
        const NavNode& use = nav.Nodes()[pen.mFarCell];
        for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
        {
            if (nav.Nodes()[n].mLine == use.mLine && nav.Nodes()[n].mX > nav.Nodes()[pen.mFarCell].mX)
            {
                pen.mFarCell = n;
            }
        }
    }
    for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        if (!c.mHalf && !c.mHazard && !c.mRide && c.mY < pen.mFloorY - 40 && pen.mFloorY - c.mY < 200 && c.mX > pen.mDoorX[1] && c.mX < pen.mDoorX[2] && nav.CameraOf(c.mX, c.mY - 5) == cam &&
            (pen.mCallCell < 0 || c.mX > nav.Nodes()[pen.mCallCell].mX))
        {
            pen.mCallCell = n;
        }
    }
    return pen.mFarCell >= 0 && pen.mCallCell >= 0 && nav.Nodes()[pen.mFarCell].mX > pen.mDoorX[3];
}

bool Domain::FleechPen(const NavGraph& nav, const World& world, const Entity& lever, s32* gate, s32* open, s32* shut, std::vector<u32>* group)
{
    std::vector<u32> woken;
    for (const Entity& f : world.mEntities)
    {
        if (f.mKind == EntityKind::eFleech && !f.mGone && world.mFleechKilled.count(f.mId) == 0 && lever.mSwitch > 1 && f.mSwitch == lever.mSwitch && f.mHalf == lever.mHalf)
        {
            woken.push_back(f.mId);
        }
    }
    if (woken.empty())
    {
        return false;
    }
    for (std::size_t fi = 0; fi < nav.Input().mFeatures.size(); fi++)
    {
        const NavFeature& g = nav.Input().mFeatures[fi];
        if (g.mKind != FeatureKind::eBarrier || !g.mSolid || g.mSwitch <= 1 || g.mSwitch == lever.mSwitch || !g.mStartClosed || g.mHalf != lever.mHalf)
        {
            continue;
        }
        const s32 gx = (g.mX1 + g.mX2) / 2;
        const Entity* on = nullptr;
        const Entity* off = nullptr;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eFootSwitch && e.mSwitch == g.mSwitch && e.mHalf == g.mHalf && std::abs(e.mY2 - g.mY2) <= 30)
            {
                on = e.mOp == 0 ? &e : on;
                off = e.mOp == 1 ? &e : off;
            }
        }
        const bool leverLeft = lever.CentreX() < gx;
        if (!on || !off || (on->CentreX() < gx) == leverLeft || (off->CentreX() < gx) != leverLeft)
        {
            continue;
        }
        const s32 a = nav.NodeAt(on->CentreX(), on->mY2, g.mHalf, 30);
        const s32 b = nav.NodeAt(off->CentreX(), off->mY2, g.mHalf, 30);
        if (a < 0 || b < 0)
        {
            continue;
        }
        *gate = static_cast<s32>(fi);
        *open = a;
        *shut = b;
        *group = woken;
        return true;
    }
    return false;
}

s32 Domain::AoKennelZoneWalk(const NavGraph& nav, const World& world, s32 from, const NavFeature& zone, std::vector<s32>* clears, std::vector<std::size_t>* kennels, bool* certain)
{
    if (nav.Input().mIsAe || from < 0 || zone.mKind != FeatureKind::eSwitchZone || zone.mA != 0 || zone.mSwitch <= 1)
    {
        return -1;
    }
    // (the kennels it sets going, of more than one Slog each, on its floor: the cell between them in it)
    // (and those of other zones over the same stretch: two kennels either side, a zone each, Domain's KennelsAround)
    s32 sum = 0;
    s32 count = 0;
    bool own = false;
    for (const std::array<s32, 4>& sp : world.mSlogSpawners)
    {
        bool over = false;
        for (const NavFeature& z : sp[3] > 1 && std::abs(sp[1] - zone.mY2) <= 40 ? nav.Input().mFeatures : NoneOf<NavFeature>())
        {
            over = over || (z.mKind == FeatureKind::eSwitchZone && z.mA == 0 && z.mSwitch == sp[2] && z.mHalf == zone.mHalf && z.mX1 <= zone.mX2 && z.mX2 >= zone.mX1 && std::abs(z.mY2 - zone.mY2) <= 40);
        }
        if (over)
        {
            own = own || sp[2] == zone.mSwitch;
            sum += sp[0];
            count++;
        }
    }
    if (!own)
    {
        return -1;
    }
    if (count == 0)
    {
        return -1;
    }
    const s32 midX = std::clamp(sum / count, zone.mX1, zone.mX2);
    s32 into = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        if (c.mHalf == zone.mHalf && c.mX >= zone.mX1 && c.mX <= zone.mX2 && std::abs(c.mY - zone.mY2) <= 40 && !c.mRide &&
            (into < 0 || std::abs(c.mX - midX) < std::abs(nav.Nodes()[static_cast<std::size_t>(into)].mX - midX)))
        {
            into = static_cast<s32>(n);
        }
    }
    if (into < 0)
    {
        return -1;
    }
    // (with more than one kennel, the cell where the Slogs of all of them need more frames to leap at it than it takes to shoot them, standing and shooting without
    // turning: in front of a kennel's mouth, AoKennelSpare. Not the middle then: there every Slog is at it within 16..24 frames, and the Slig must turn for the
    // other kennel's. The Scrabanian Temple's path 1: between the kennels of 279 and 622 it stood at 465 and lost to the 20 Slogs half of the time; at 615,
    // 7 px in front of the right kennel's spawn point, facing the left one, the Slog behind runs past and needs 23 frames, the other 45, and it needs 12.)
    const auto kennelsIn = [&nav, &world](s32 cell)
    {
        std::vector<std::size_t> in;
        const NavNode& c = nav.Nodes()[static_cast<std::size_t>(cell)];
        for (std::size_t i = 0; i < world.mSlogSpawners.size(); i++)
        {
            const std::array<s32, 4>& sp = world.mSlogSpawners[i];
            bool inside = false;
            for (const NavFeature& z : sp[3] > 1 ? nav.Input().mFeatures : NoneOf<NavFeature>())
            {
                inside = inside || (z.mKind == FeatureKind::eSwitchZone && z.mA == 0 && z.mSwitch == sp[2] && z.mHalf == c.mHalf && c.mX >= z.mX1 && c.mX <= z.mX2 && std::abs(c.mY - z.mY2) <= 40 &&
                                    std::abs(sp[1] - z.mY2) <= 40);
            }
            if (inside)
            {
                in.push_back(i);
            }
        }
        return in;
    };
    s32 stand = into;
    {
        const std::vector<std::size_t> set = kennelsIn(into);
        bool known = set.size() >= 2;
        for (const std::size_t k : set)
        {
            known = known && k < world.mSlogSpawnAt.size();
        }
        if (known)
        {
            const auto spareAt = [&world, &set](s32 x)
            {
                return std::max(Domain::AoKennelSpare(world, set, x, true), Domain::AoKennelSpare(world, set, x, false));
            };
            s32 best = spareAt(nav.Nodes()[static_cast<std::size_t>(into)].mX);
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mHalf != zone.mHalf || c.mX < zone.mX1 || c.mX > zone.mX2 || std::abs(c.mY - zone.mY2) > 40 || c.mRide || kennelsIn(static_cast<s32>(n)) != set)
                {
                    continue;
                }
                const s32 spare = spareAt(c.mX);
                if (spare > best)
                {
                    best = spare;
                    stand = static_cast<s32>(n);
                }
            }
            if (certain)
            {
                *certain = best > 0;
            }
            if (best <= 0)
            {
                stand = into;
            }
        }
    }
    into = stand;
    // (by its floors, lifts and drops as SligWays, a hazard on the way let through where it can be cleared: what clears it is
    // wanted first)
    const NavGraph::EdgeCost base = SligWays(nav, world, false);
    const NavGraph::EdgeCost cost = [&nav, &world, &base](const NavEdge& e) -> s32
    {
        const s32 c = base(e);
        if (c >= 0)
        {
            return c;
        }
        const NavNode& onto = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
        if (!onto.mHazard || onto.mClear < 0 || onto.mRide || nav.Nodes()[static_cast<std::size_t>(e.mFrom)].mRide || !(e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall))
        {
            return -1;
        }
        (void) world;
        return e.mCost + 200;
    };
    std::vector<s32> way;
    if (!nav.FindPath(from, into, cost, way))
    {
        return -1;
    }
    for (const s32 ei : way)
    {
        const NavNode& onto = nav.Nodes()[static_cast<std::size_t>(nav.Edges()[static_cast<std::size_t>(ei)].mTo)];
        if (onto.mHazard && onto.mClear >= 0 && clears)
        {
            const s32 sw = nav.Input().mFeatures[static_cast<std::size_t>(onto.mClear)].mSwitch;
            if (world.Switch(sw) == 0 && std::find(clears->begin(), clears->end(), sw) == clears->end())
            {
                clears->push_back(sw);
            }
        }
    }
    // (every kennel whose zone takes in the cell it stands in: the zones of both kennels can be one place)
    for (std::size_t i = 0; kennels && i < world.mSlogSpawners.size(); i++)
    {
        const std::array<s32, 4>& sp = world.mSlogSpawners[i];
        bool in = false;
        for (const NavFeature& z : sp[3] > 1 ? nav.Input().mFeatures : NoneOf<NavFeature>())
        {
            const NavNode& c = nav.Nodes()[static_cast<std::size_t>(into)];
            in = in || (z.mKind == FeatureKind::eSwitchZone && z.mA == 0 && z.mSwitch == sp[2] && z.mHalf == c.mHalf && c.mX >= z.mX1 && c.mX <= z.mX2 && std::abs(c.mY - z.mY2) <= 40 && std::abs(sp[1] - z.mY2) <= 40);
        }
        if (in)
        {
            kennels->push_back(i);
        }
    }
    return into;
}

// AO: the tables of Slog.cpp (Motion_2_Run 928, Motion_8_StopRunning 1158), the brain of Brain_2_ChasingAbe: see Domain.hpp
s32 Domain::AoSlogLeapFrames(s32 dx, bool half)
{
    static const double kRun[8] = {8.625900268554688, 3.38677978515625, 3.5192413330078125, 5.1022491455078125, 6.7406005859375, 7.8218231201171875, 8.39404296875, 6.532867431640625};
    static const double kStop[13] = {17.197998046875,     11.907989501953125, 8.52899169921875,   7.33599853515625,    4.168212890625,
                                     5.3128204345703125,  3.81121826171875,  1.503692626953125,  0.5045166015625,      -0.2426605224609375,
                                     -0.5961456298828125, -1.2430877685546875, -4.89166259765625};
    const double scale = half ? 0.5 : 1.0;
    const double near = 75.0 * scale;
    const double host = static_cast<double>(dx);
    double x = 0.0;
    double d = 1.0;
    bool running = true;
    s32 frame = 0;
    // (what the brain asks for at the next chance: 0 nothing, 1 stop running, 2 leap)
    s32 next = 0;
    for (s32 t = 1; t < 400; t++)
    {
        const bool facing = (host > x && d > 0.0) || (host < x && d < 0.0);
        if (running && !facing)
        {
            next = 1;
        }
        if (facing && std::abs(host - x) <= near)
        {
            next = 2;
        }
        if (running)
        {
            x += d * kRun[frame] * scale;
            if (frame == 4 || frame == 7)
            {
                if (next == 2)
                {
                    return t;
                }
                if (next == 1)
                {
                    running = false;
                    frame = -1;
                }
                next = 0;
            }
            frame = (frame + 1) % 8;
        }
        else
        {
            next = 0;
            x += d * kStop[frame] * scale;
            if (frame == 12)
            {
                d = -d;
                running = true;
                frame = -1;
            }
            frame++;
        }
    }
    return -1;
}

s32 Domain::AoKennelSpare(const World& world, const std::vector<std::size_t>& kennels, s32 hostX, bool faceLeft)
{
    constexpr s32 kShot = 12;
    s32 spare = 100000;
    for (const std::size_t k : kennels)
    {
        if (k >= world.mSlogSpawnAt.size())
        {
            return -1000;
        }
        const std::array<s32, 3>& at = world.mSlogSpawnAt[k];
        // (host ahead of the way the Slog comes out facing)
        const s32 dx = (hostX - at[0]) * (at[1] != 0 ? -1 : 1);
        const bool ahead = (at[0] - hostX) * (faceLeft ? -1 : 1) > 0;
        if (!ahead && !(dx >= 0 && dx <= (at[2] != 0 ? 10 : 20)))
        {
            return -1000;
        }
        const s32 leap = AoSlogLeapFrames(dx, at[2] != 0);
        spare = std::min(spare, leap < 0 ? 1000 : leap - kShot);
    }
    return spare;
}

bool Domain::AoKennelFixedFacing(const World& world, const std::vector<s32>& kennels, s32 hostX, bool* faceLeft)
{
    std::vector<std::size_t> set;
    for (const s32 k : kennels)
    {
        set.push_back(static_cast<std::size_t>(k));
    }
    if (set.size() < 2)
    {
        return false;
    }
    const s32 left = AoKennelSpare(world, set, hostX, true);
    const s32 right = AoKennelSpare(world, set, hostX, false);
    if (std::max(left, right) <= 0)
    {
        return false;
    }
    if (faceLeft)
    {
        *faceLeft = left > right;
    }
    return true;
}

// AO: a lever that sets a Slog kennel of more than one Slog going on its own floor, near it: the Rupture Farms return's
// path 11, the lever of 114 at 2363,337 and the kennel of 99 at 2660, the lever of 113 at 1466,340 and the kennel of 13 at
// 1243. "Possessing that Slig. Pull the lever to turn off the electricity and start an almost endless stampede of Slogs
// coming at you from the right. Turn and let 'em have it." Pulled by Abe, they came after him without end.
bool SetsKennel(const World& world, const Entity& lever)
{
    for (const std::array<s32, 4>& spawner : lever.mKind == EntityKind::eLever && lever.mSwitch > 1 ? world.mSlogSpawners : std::vector<std::array<s32, 4>>{})
    {
        if (spawner[2] == lever.mSwitch && spawner[3] > 1 && std::abs(spawner[1] - lever.mY2) <= 40 && std::abs(spawner[0] - lever.CentreX()) <= 640)
        {
            return true;
        }
    }
    return false;
}

// AO, saving them: onto a floor from another where a Slog is after him, parked under the ledge he is on (it stays there while he
// is out of its reach: measured, 1,200 frames). The drop is no way of the region: a way of its own (Crossings, which has it
// need no Slog loose, or the dash past it, SlogPortalDashes). The Stock Yards' path 4, Secret F, up on the ledge of 2413 with
// Slog#9002 under it: "Cross portal 415,1276->5510,220" went by the hop down onto it, dead six times.
bool OntoChasingAoSlogFloor(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    if (nav.Input().mIsAe || from.mLine == to.mLine)
    {
        return false;
    }
    for (const SlogAt& slog : world.mSlogs)
    {
        // (only a Slog parked under the very ledge he stands on, within 100 of the edge's start: the drop onto it is a way of its own, priced
        // (Domain::kChasedSlogDropCost), with the dash past it as the other way. One further off is a drop as any other: the region has it free,
        // as it did, and the Rupture Farms return's path 8 walks to its sack so)
        if (slog.mChasing && !slog.mAsleep && !world.SlogFed(slog) && slog.mHalf == to.mHalf && std::abs(slog.mY - to.mY) <= 30 && std::abs(slog.mX - from.mX) * (to.mHalf ? 2 : 1) <= 100)
        {
            const s32 at = nav.NodeAt(slog.mX, to.mY, to.mHalf, 30);
            if (at >= 0 && nav.Nodes()[at].mLine == to.mLine)
            {
                // (and only where the dash is the other way: a bird portal on the Slog's floor. Without one the drop is the way, free, as the
                // Rupture Farms return's path 8 takes it to its sack under a Slog parked by its ledge)
                for (const NavFeature& portal : nav.Input().mFeatures)
                {
                    if (portal.mKind == FeatureKind::ePortal && portal.mHalf == to.mHalf && std::abs(portal.mY2 - to.mY) <= 30)
                    {
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

bool OntoIdleAoSlogFloor(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    if (nav.Input().mIsAe || from.mLine == to.mLine)
    {
        return false;
    }
    std::vector<s32> xs;
    for (const SlogAt& slog : world.mSlogs)
    {
        if (!slog.mChasing && !slog.mAsleep && !world.SlogFed(slog) && std::abs(slog.mY - to.mY) <= 30)
        {
            xs.push_back(slog.mX);
        }
    }
    for (const Entity& en : world.mEntities)
    {
        // (not one seen already: the same Slog, where the map put it, some 12 off where it stands. The Stock Yards' way back,
        // path 3: seen at 504, put at 516, which came 49 off the drop to 565 and kept him up on the ledge)
        bool seen = false;
        for (const SlogAt& slog : world.mSlogs)
        {
            seen = seen || (std::abs(slog.mX - en.CentreX()) <= 60 && std::abs(slog.mY - en.mY2) <= 30);
        }
        if (en.mKind == EntityKind::eSlog && !en.mGone && !en.mLive && !seen && en.mHalf == to.mHalf && std::abs(en.mY2 - to.mY) <= 30)
        {
            xs.push_back(en.CentreX());
        }
    }
    for (const s32 x : xs)
    {
        const s32 at = nav.NodeAt(x, to.mY, to.mHalf, 30);
        if (at < 0 || nav.Nodes()[at].mLine != to.mLine)
        {
            continue;
        }
        bool exitFirst = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            const s32 fx = (f.mX1 + f.mX2) / 2;
            exitFirst = exitFirst || ((f.mKind == FeatureKind::ePortal || f.mKind == FeatureKind::ePathExit || (f.mKind == FeatureKind::eDoor && f.mDestPath >= 0)) && f.mHalf == to.mHalf &&
                                      std::abs(f.mY2 - to.mY) <= 40 && (fx - to.mX) * (x - fx) >= 0 && fx != x);
        }
        // (or a way along off the floor onto the next, a few cells on from where he comes down and away from it, with it two
        // cells off or more: it takes a while to see him, turn and set off (some 75 frames from coming down 61 off it) and
        // runs no faster than he does, so he is off its floor and on his way first. The Stock Yards' way back, path 3: the
        // Slog at 504 on the floor he comes in on, down off the ledge's end at 565 and the screen's edge at 615, then the
        // tunnel rolled through and the ledge of 3587 gone up onto, it some 230 behind: "There is a Slog on the next
        // screen but we will ignore him".)
        const s32 step = NavGraph::GridStep(to.mHalf);
        const s32 away = to.mX > x ? 1 : -1;
        // (back onto the floor he comes from is a way off after all where the Slog is one lured onto a mine (SlogMines): that
        // run back is the lure. The Stock Yards' path 4: the walk from 5360 over the screen's edge to 4711, where the word
        // to the Slog at 4389 is given; split off as a crossing of its own, it was walked to and fro until he died at 4749.)
        bool lureSlog = false;
        if (!exitFirst)
        {
            for (const Domain::SlogMine& lure : Domain::SlogMines(world, false))
            {
                const Entity* slog = LureSlog(world, lure.mSlog);
                lureSlog = lureSlog || (slog && std::abs((slog->mLive ? slog->mLiveX : slog->CentreX()) - x) <= 30);
            }
        }
        for (s32 n = 0; !exitFirst && 2 * std::abs(to.mX - x) >= 3 * step && n < static_cast<s32>(nav.Nodes().size()); n++)
        {
            const NavNode& on = nav.Nodes()[n];
            if (on.mLine != to.mLine || (on.mX - to.mX) * away < 0 || std::abs(on.mX - to.mX) > kSlogRunOffCells * step)
            {
                continue;
            }
            for (s32 k = on.mFirstEdge; k < on.mFirstEdge + on.mEdgeCount; k++)
            {
                const NavEdge& off = nav.Edges()[k];
                const NavNode& next = nav.Nodes()[off.mTo];
                // (not back onto the floor he comes from: that is no way on. Scrabania's path 9, the walk from 1639 over the screen's
                // edge onto the floor of the two Slogs at 2438 and 2544, with the walk back over the edge as its way off: they were
                // walked up to and were after him for the rest of the path, and caught him by the bird portal.)
                exitFirst = exitFirst || ((off.mKind == EdgeKind::eWalk || off.mKind == EdgeKind::eRoll) && next.mLine != to.mLine && (lureSlog || next.mLine != from.mLine) && (next.mX - on.mX) * away > 0);
            }
        }
        if (!exitFirst)
        {
            return true;
        }
    }
    return false;
}

std::vector<std::pair<s32, std::vector<u32>>> Domain::SlogsFollowOnto(const NavGraph& nav, const World& world)
{
    std::vector<std::pair<s32, std::vector<u32>>> out;
    const s32 camW = nav.Input().mCamW;
    if (camW <= 0)
    {
        return out;
    }
    for (const World::SlogFloor& floor : world.mSlogFloors)
    {
        // (a floor with a slam door across it is PenGates' and the gates': not this)
        bool gate = false;
        for (const NavFeature& door : nav.Input().mFeatures)
        {
            gate = gate || (door.mKind == FeatureKind::eBarrier && door.mSolid && !door.mBeam && door.mHalf == floor.mHalf && door.mSwitch > 1 && std::abs(door.mY2 - floor.mFloorY) <= 30);
        }
        if (gate)
        {
            continue;
        }
        std::vector<u32> slogs;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSlog && !e.mGone && e.mHalf == floor.mHalf && e.mInputs[4] == floor.mFloorY && e.mInputs[3] > e.mInputs[2] &&
                std::abs(e.mInputs[2] / camW - floor.mX1 / camW) == 1)
            {
                slogs.push_back(e.mId);
            }
        }
        if (!slogs.empty())
        {
            out.push_back({floor.mSwitch, slogs});
        }
    }
    return out;
}

// (asNow false: as the plan may leave it, the mines on the way taken for gone (a plan blows them up first): whether there
// is such a cell at all, for the planning)
s32 Domain::SlogMineRefuge(const NavGraph& nav, const World& world, const Entity& mine, s32 edge, bool asNow)
{
    if (edge < 0)
    {
        return -1;
    }
    const s32 scale = mine.mHalf ? 2 : 1;
    const NavNode& land = nav.Nodes()[nav.Edges()[edge].mTo];
    const s32 side = land.mX < mine.CentreX() ? -1 : 1;
    // (a mine's cell once that mine is gone is a cell like any other: the pit's at 365 was blown up before)
    const auto live = [&](s32 x)
    {
        bool any = false;
        for (const Entity& m : world.mEntities)
        {
            any = any || (m.mKind == EntityKind::eMine && !m.mGone && m.mHalf == mine.mHalf && std::abs(m.CentreX() - x) * scale <= 12 && std::abs(m.mY2 - land.mY) * scale <= 15);
        }
        return any;
    };
    // (the nearest cell out of the blast he can walk to from where he lands, with no live mine on the way; a cell further
    // than that if he can: nearer, the Slog leaps at him over the mine and misses it. Hand checked: crouched at 365, 149
    // off, it ran onto Mine#4013 at 514; at 390 and 415, stood, it leapt over it at him.)
    s32 best = -1;
    s32 farther = -1;
    const s32 cell = NavGraph::GridStep(mine.mHalf);
    for (s32 x = land.mX, k = 0; k < 24; x += side * cell, k++)
    {
        const s32 n = nav.NodeAt(x, land.mY, land.mHalf, 12);
        if (n < 0 || nav.Nodes()[n].mLine != land.mLine || nav.Nodes()[n].mRide)
        {
            break;
        }
        if (live(nav.Nodes()[n].mX))
        {
            if (asNow)
            {
                break;
            }
            continue;
        }
        const s32 off = (nav.Nodes()[n].mX - mine.CentreX()) * side * scale;
        if (off > ThrowArc::kBlastX && best < 0)
        {
            best = n;
        }
        if (off > ThrowArc::kBlastX + NavGraph::GridStep(false) && farther < 0)
        {
            farther = n;
        }
    }
    return farther >= 0 ? farther : best;
}

// (the floor walked from the Slog the other way from the mine, a cell at a time and over the gap to the next screen, to the
// first hoist up onto the end of a ledge with three cells of it behind; the cell it is set on him from on its screen, out of
// its reach, with an even number of cells to the hoist, at least four, the gap counted as none: a run from a stand let go of
// four cells short slides to a stop on such a cell, Prim::mSlide. Measured from 2638 the slide stopped at 3587, under the
// ledge; from 2663 it stopped at 3562 or 3612, never there, and the walk of the last cell let the Slog have him.)
Domain::SlogLedge Domain::SlogMineLedge(const NavGraph& nav, const World& world, const SlogMine& lure)
{
    SlogLedge out;
    const Entity* slog = LureSlog(world, lure.mSlog);
    if (nav.Input().mIsAe || !lure.mRunPast || !slog)
    {
        return out;
    }
    const s32 scale = lure.mHalf ? 2 : 1;
    const s32 cell = NavGraph::GridStep(lure.mHalf);
    const s32 sx = slog->mLive ? slog->mLiveX : slog->CentreX();
    const s32 cam = nav.CameraOf(sx, lure.mFloorY - 5);
    // (the next cell of n's floor the way dir: a step, or over a screen's gap (gap set); -1 at its end)
    const auto next = [&nav, scale, cell](s32 n, s32 dir, bool& gap)
    {
        const NavNode& at = nav.Nodes()[n];
        for (s32 k = 0; k < at.mEdgeCount; k++)
        {
            const NavEdge& e = nav.Edges()[at.mFirstEdge + k];
            const NavNode& to = nav.Nodes()[e.mTo];
            if (e.mKind == EdgeKind::eWalk && to.mHalf == at.mHalf && !to.mRide && std::abs(to.mY - at.mY) * scale <= 10 && (to.mX - at.mX) * dir > 0)
            {
                gap = std::abs(to.mX - at.mX) > 2 * cell;
                return e.mTo;
            }
        }
        return -1;
    };
    const s32 away = -lure.mDir;
    s32 n = nav.NodeAt(sx, lure.mFloorY, lure.mHalf, 12);
    std::vector<std::pair<s32, s32>> walked; // (cell, cells from the Slog's)
    for (s32 cells = 0, k = 0; n >= 0 && k < 64 && !nav.Nodes()[n].mHazard; k++)
    {
        walked.push_back({n, cells});
        const NavNode& at = nav.Nodes()[n];
        for (s32 i = 0; i < at.mEdgeCount && out.mFoot < 0; i++)
        {
            const NavEdge& e = nav.Edges()[at.mFirstEdge + i];
            const NavNode& top = nav.Nodes()[e.mTo];
            bool gap = false;
            if (e.mKind != EdgeKind::eHoistUp || top.mHalf != at.mHalf || (at.mY - top.mY) * scale < 90 || next(e.mTo, lure.mDir, gap) >= 0)
            {
                continue;
            }
            // (its end over the floor, towards the Slog, and three cells of it the other way, no gap between)
            s32 back = e.mTo;
            for (s32 j = 0; j < 3 && back >= 0; j++)
            {
                back = next(back, away, gap);
                back = gap ? -1 : back;
            }
            if (back < 0)
            {
                continue;
            }
            out.mFoot = n;
            out.mTop = e.mTo;
            out.mRunUp = back;
        }
        if (out.mFoot >= 0)
        {
            break;
        }
        bool gap = false;
        n = next(n, away, gap);
        cells += gap ? 0 : 1;
    }
    if (out.mFoot < 0)
    {
        return SlogLedge{};
    }
    const s32 footCells = walked.back().second;
    for (const auto& w : walked)
    {
        const NavNode& at = nav.Nodes()[w.first];
        const s32 toFoot = footCells - w.second;
        // (out of the 100 that angers it, with a little to spare: from 2638, 210 off, it only barked as he turned to go. Not
        // 200: where it stands idle moves, and at 2440 that cell was 198 off and none would do)
        if (nav.CameraOf(at.mX, at.mY - 5) == cam && (at.mX - sx) * away * scale >= 175 && toFoot >= 4 && toFoot % 2 == 0)
        {
            out.mBait = w.first;
            break;
        }
    }
    return out.mBait >= 0 ? out : SlogLedge{};
}

// Where a Slog is called from to be lured onto a mine (SlogMines): the end of its floor nearer the mine, on its screen,
// past where it is kept off from (-1: nowhere, or no jump over the mine)
s32 SlogMineBait(const NavGraph& nav, const World& world, const Domain::SlogMine& lure)
{
    const Entity* slog = LureSlog(world, lure.mSlog);
    const Entity* mine = world.Find(lure.mMine);
    if (!slog || !mine || (Domain::MineJump(nav, *mine, lure.mDir) < 0 && (nav.Input().mIsAe || Domain::MineJump(nav, *mine, lure.mDir, true) < 0)))
    {
        return -1;
    }
    // (AO, run past: by a ledge the other way, where there is one, SlogMineLedge)
    const Domain::SlogLedge ledge = Domain::SlogMineLedge(nav, world, lure);
    if (ledge.mBait >= 0)
    {
        return ledge.mBait;
    }
    const s32 scale = lure.mHalf ? 2 : 1;
    const s32 sx = slog->mLive ? slog->mLiveX : slog->CentreX();
    s32 bait = -1;
    const s32 cam = nav.CameraOf(sx, lure.mFloorY - 5);
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& at = nav.Nodes()[n];
        if (at.mHalf != lure.mHalf || std::abs(at.mY - lure.mFloorY) * scale > 10 || nav.CameraOf(at.mX, at.mY - 5) != cam)
        {
            continue;
        }
        // (run past: from its other side, out of the 100 that angers it, the nearest such cell)
        if (lure.mRunPast)
        {
            if ((sx - at.mX) * lure.mDir * scale >= 125 && (bait < 0 || (sx - at.mX) * lure.mDir < (sx - nav.Nodes()[bait].mX) * lure.mDir))
            {
                bait = static_cast<s32>(n);
            }
            continue;
        }
        if ((at.mX - sx) * lure.mDir * scale <= Domain::kSlogMineKeepOff + 25)
        {
            continue;
        }
        if (bait < 0 || (at.mX - sx) * lure.mDir > (nav.Nodes()[bait].mX - sx) * lure.mDir)
        {
            bait = static_cast<s32>(n);
        }
    }
    // (AO: none on its floor: from a floor over it on its screen, out of its leap, with a way down past the mine and a
    // cell out of its blast on the far side (MineJumpEdge, SlogMineRefuge). The Stock Yards' way back, path 2: the Slog
    // asleep at 1407 and Mine#4013 at 514 a screen off: "Move to the right and chant to wake the Slog then head back left and
    // make your way back down to the floor ... the Slog comes running in to dispose of the mine below you". Hand checked:
    // the chant from 1314,218 woke it, he hopped down from 515,218 into the pit and crouched at 365, and it ran onto 514.)
    // (the cell of those nearest the way down, not one by its screen's edge: back down before the Slog gets there. Called
    // from 1414 he came down past the mine as it went up, 25 frames short of a stand crouched out of the blast.)
    const s32 down = Domain::MineJumpEdge(nav, *mine, lure.mDir, true);
    if (bait < 0 && !nav.Input().mIsAe && Domain::SlogMineRefuge(nav, world, *mine, down, false) >= 0)
    {
        const s32 downX = nav.Nodes()[nav.Edges()[down].mFrom].mX;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& at = nav.Nodes()[n];
            if (at.mHalf != lure.mHalf || at.mHazard || at.mRide || (lure.mFloorY - at.mY) * scale < 90 || nav.CameraOf(at.mX, at.mY - 5) != cam || nav.AtScreenEdge(static_cast<s32>(n)))
            {
                continue;
            }
            if (bait < 0 || std::abs(at.mX - downX) < std::abs(nav.Nodes()[bait].mX - downX))
            {
                bait = static_cast<s32>(n);
            }
        }
    }
    return bait;
}

// AO: the cell a bird portal on a Slog's floor is chanted open from, for the dash into it from a perch over that floor (hop edge from `lip`
// to `land`): a cell of the portal's screen, off the floor, 90 or more over the landing, reached, and by preference in the perch's own region
// the farthest from the landing (where the Slog parks under him, behind the dash); else the one nearest the portal. -1 if none.
s32 Domain::DashChantCell(const NavGraph& nav, const std::vector<s32>& regions, const std::vector<bool>& reached, const std::function<bool(s32)>& onFloor, s32 lip, s32 land, s32 portalX, s32 portalCam, s32 scale)
{
    const NavNode& l = nav.Nodes()[static_cast<std::size_t>(land)];
    s32 chant = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        if (onFloor(static_cast<s32>(n)) || c.mHazard || c.mRide || c.mLow || regions[n] < 0 || !reached[n] || nav.CameraOf(c.mX, c.mY - 5) != portalCam || (l.mY - c.mY) * scale < 90)
        {
            continue;
        }
        const bool mine = regions[n] == regions[static_cast<std::size_t>(lip)];
        const bool bestMine = chant >= 0 && regions[static_cast<std::size_t>(chant)] == regions[static_cast<std::size_t>(lip)];
        if (chant < 0 || (mine && !bestMine) ||
            (mine == bestMine && (mine ? std::abs(c.mX - l.mX) > std::abs(nav.Nodes()[static_cast<std::size_t>(chant)].mX - l.mX) : std::abs(c.mX - portalX) < std::abs(nav.Nodes()[static_cast<std::size_t>(chant)].mX - portalX))))
        {
            chant = static_cast<s32>(n);
        }
    }
    return chant;
}

// AO: whether a dash from a landing at landX to a portal at portalX is made with the Slog parked at parkX behind him (the landing between it and
// the portal), or the portal between him and it: he jumps in before he is by it.
bool Domain::DashSlogBehind(s32 landX, s32 portalX, s32 parkX)
{
    return (landX - parkX) * (portalX - landX) > 0 || (portalX - landX) * (portalX - parkX) < 0;
}

// AO: whether a Slog parked at slogX gets to under the hang cell (hangX) of the second running jump of a draw (DrawSlog) a lead of kDrawLead
// frames after he has hung from it: he lands from the first at landX, runs on to the take-off at upX (kDrawAbeFrames, and the run past 50),
// and the Slog, starting kDrawSlogStart after the landing, runs to under the hang.
bool Domain::DrawSlogInTime(s32 landX, s32 upX, s32 hangX, s32 slogX)
{
    const double abeFrames = kDrawAbeFrames + std::max(0, std::abs(upX - landX) - 50) / kAoAbeRun;
    const double slogFrames = kDrawSlogStart + std::abs(hangX - slogX) / kAoSlogRun;
    return slogFrames - abeFrames >= kDrawLead;
}

// AO: whether an awake Slog is one the dash past it is for: one that is after him, or one calmed down that stays where it parked within 400 of him
bool Domain::AwakeSlogHolds(bool chasing, bool abeKnown, s32 abeX, s32 slogX)
{
    return chasing || (abeKnown && std::abs(abeX - slogX) <= 400);
}

// AO: ZoneSlogs' Slog with no grenade to roll at it: run from. From the last cell short of its zone, through the zone at a run
// with no stop, along the floor to the take-off of a running jump up onto a ledge the Slog's floor doesn't walk to, whose zone
// (SpawnedSligTakeOvers' zone take-over) lets out a Slig onto the floor the Slog comes along; that Slig taken over from the
// ledge shoots the Slog first (ClearSligTask's ambush: "Slogs on the Slig's level: shot first"), then the take-over's own
// targets. The Rupture Farms return's path 15: "Take the elevator up and run left to avoid the fangs of the Slog who starts
// chasing you. Run and jump to the first ledge and possess the Slig who arrives on the scene. Have him shoot the slog". One
// action, so that no state with the Slog loose is planned from. Only where the lead holds: measured there by hand (rfr15w/m1),
// run from 8582 through the zone of 8448..8547, the Slog asleep at 8769 ran 11 frames after he was in the zone, at 6.27 a
// frame (AO's sSlogRunVelXTable) to his 6.25, over the two screen edges after him; he took off at 6609 and hung from 6509,214
// 17 frames later, the Slog under him 56 frames after that.
// AO: the cells a floor's walks lead to from node (what a Slog on that floor walks)
std::vector<bool> Domain::AoWalkedFrom(const NavGraph& nav, s32 node)
{
    std::vector<bool> seen(nav.Nodes().size(), false);
    if (node < 0)
    {
        return seen;
    }
    std::vector<s32> open{node};
    seen[static_cast<std::size_t>(node)] = true;
    while (!open.empty())
    {
        const s32 at = open.back();
        open.pop_back();
        const NavNode& from = nav.Nodes()[static_cast<std::size_t>(at)];
        for (s32 k = 0; k < from.mEdgeCount; k++)
        {
            const NavEdge& e = nav.Edges()[static_cast<std::size_t>(from.mFirstEdge + k)];
            if (e.mKind == EdgeKind::eWalk && !seen[static_cast<std::size_t>(e.mTo)])
            {
                seen[static_cast<std::size_t>(e.mTo)] = true;
                open.push_back(e.mTo);
            }
        }
    }
    return seen;
}

// AO: the zone switch of the Slog the map has asleep that a zone wakes, whose floor (what it walks, AoWalkedFrom) a cell is on; 0: none
s32 Domain::AoZoneSlogFloor(const NavGraph& nav, const World& world, s32 node)
{
    if (nav.Input().mIsAe || node < 0)
    {
        return 0;
    }
    for (const Entity& slog : world.mAoSlogsAsleep)
    {
        if (slog.mGone || slog.mInputs[5] <= 1)
        {
            continue;
        }
        const s32 at = nav.NodeAt(slog.CentreX(), slog.mY2, slog.mHalf, 30);
        if (at >= 0 && AoWalkedFrom(nav, at)[static_cast<std::size_t>(node)])
        {
            return slog.mInputs[5];
        }
    }
    return 0;
}

bool Domain::PlanRunsFromSlog(const Domain& domain, const std::vector<Goap::Action>& actions, const Goap::Plan& plan)
{
    for (const s32 a : plan.mSteps)
    {
        const s32 tag = a >= 0 && a < static_cast<s32>(actions.size()) ? actions[static_cast<std::size_t>(a)].mTag : -1;
        if (tag >= 0 && tag < static_cast<s32>(domain.mSteps.size()) && domain.mSteps[static_cast<std::size_t>(tag)].mRunIn > 0)
        {
            return true;
        }
    }
    return false;
}

std::vector<Goap::Fact> Domain::LeadWayKennels(const NavGraph& nav, const World& world, const Entity& mud, const Entity& portal)
{
    std::vector<Goap::Fact> needs;
    const s32 from = nav.NodeAt(mud.mLive ? mud.mLiveX : mud.CentreX(), mud.mLive ? mud.mLiveY : mud.mY2, mud.mHalf, 30);
    const s32 to = UseNode(nav, portal, nullptr);
    if (from < 0 || to < 0 || from == to)
    {
        return needs;
    }
    std::vector<s32> way;
    const auto walks = [&nav](const NavEdge& e) -> s32
    {
        const bool on = e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eLift;
        return on && !nav.Nodes()[e.mFrom].mRide && !nav.Nodes()[e.mTo].mRide ? e.mCost : -1;
    };
    if (!nav.FindPath(from, to, walks, way))
    {
        return needs;
    }
    for (const s32 k : way)
    {
        s32 sw = 0;
        s32 value = 0;
        if (nav.Condition(nav.Edges()[static_cast<std::size_t>(k)], &sw, &value) && sw >= World::KennelSwitch(0) && sw < World::KennelSwitch(world.mSlogSpawners.size()))
        {
            const Goap::Fact need{Key::Switch(sw), value};
            if (std::find(needs.begin(), needs.end(), need) == needs.end())
            {
                needs.push_back(need);
            }
        }
    }
    return needs;
}

bool Domain::KennelsAround(const World& world, const Entity& lever, s32* midX, bool* firstLeft)
{
    // (where a Slog comes out: the left of its kennel's box. The Rupture Farms return's path 11, the lever of 113 between the
    // kennels of 1231..1255 (its own switch) and 1671..1695 (115, a timer 30 frames on): they come out one at a time, the
    // game's count of Slogs being for them all. The guide: "Pull the lever in this room from the right side and shoot the Slog
    // coming in from the left with a SINGLE shot. Turn and shoot the Slog now coming from behind you." Measured by hand
    // (rf/exp/br_s3.txt): the Slig taken over stood at 1489, pulled facing left; a tap of fire, the hit 6 frames on, it can
    // turn 5 after the hit, the turn takes 12, and turned at once for the other kennel each time, all 24 were shot, none nearer
    // than 81 (they leap from about 60). Pulled from 1439 facing right, the first from the left got it as it turned.)
    s32 left = -1;
    s32 right = -1;
    s32 own = 0;
    const s32 cx = lever.CentreX();
    for (const std::array<s32, 4>& sp : world.mSlogSpawners)
    {
        const s32 out = sp[0] - 12;
        if (sp[3] <= 1 || std::abs(sp[1] - lever.mY2) > 40 || std::abs(sp[0] - cx) > 640)
        {
            continue;
        }
        if (sp[0] < cx && (left < 0 || out > left))
        {
            left = out;
        }
        if (sp[0] > cx && (right < 0 || out < right))
        {
            right = out;
        }
        if (sp[2] == lever.mSwitch && (own == 0 || std::abs(sp[0] - cx) < std::abs(own - cx)))
        {
            own = sp[0];
        }
    }
    if (left < 0 || right < 0)
    {
        return false;
    }
    *midX = (left + right) / 2;
    if (firstLeft)
    {
        *firstLeft = own != 0 ? own < cx : cx - left < right - cx;
    }
    return true;
}

bool Domain::IsPenLever(const NavInput& in, const World& world, const Entity& lever)
{
    return in.mIsAe && in.mSaves && world.mBrewery && in.mPath == 3 && lever.mKind == EntityKind::eLever && lever.mY2 >= 600 && lever.mY2 <= 640 && lever.CentreX() >= kPensLeft &&
           lever.CentreX() <= kPensRight;
}

std::vector<Domain::FlierTarget> Domain::SlogTargets(const NavInput& in, const World& world, s32 x, s32 y)
{
    std::vector<FlierTarget> targets;
    u32 id = 0;
    for (const SlogAt& slog : world.mSlogs)
    {
        id++;
        if (std::abs(slog.mY - y) > 25 || std::abs(slog.mX - x) > 200)
        {
            continue;
        }
        // (never with a Mudokon in the blast: a grenade's goes 113 either side)
        bool mudNear = false;
        for (const Entity& e : world.mEntities)
        {
            const s32 ex = e.mLive ? e.mLiveX : e.CentreX();
            const s32 ey = e.mLive ? e.mLiveY : e.mY2;
            mudNear = mudNear || (e.mKind == EntityKind::eMudokon && !e.mGone && std::abs(ex - slog.mX) <= 140 && std::abs(ey - slog.mY) <= 60);
        }
        if (mudNear)
        {
            continue;
        }
        // (the floor under it)
        s32 floorY = -1;
        s32 floorX1 = 0;
        s32 floorX2 = 0;
        for (const NavLine& line : in.mLines)
        {
            if (line.mType == 0 && line.mX1 != line.mX2 && std::min(line.mX1, line.mX2) <= slog.mX && std::max(line.mX1, line.mX2) >= slog.mX)
            {
                const s32 fy = line.mY1 + (line.mY2 - line.mY1) * (slog.mX - line.mX1) / (line.mX2 - line.mX1);
                if (fy >= slog.mY - 10 && (floorY < 0 || fy < floorY))
                {
                    floorY = fy;
                    floorX1 = std::min(line.mX1, line.mX2);
                    floorX2 = std::max(line.mX1, line.mX2);
                }
            }
        }
        if (floorY < 0)
        {
            continue;
        }
        FlierTarget target;
        target.mSlig = kSlogTarget + id;
        target.mX = slog.mX;
        target.mFloorY = floorY;
        target.mMine = true;
        target.mShots = FlierFlight::Shots(slog.mX, floorY, floorX1, floorX2);
        targets.push_back(target);
    }
    return targets;
}

std::vector<std::pair<s32, s32>> Domain::PenSlogs(const World& world)
{
    // (the Slogs about on the bottom floor, 720, by where they are: those within 80 of the one before are one stretch, at
    // their middle)
    std::vector<s32> xs;
    s32 y = 0;
    for (const SlogAt& slog : world.mSlogs)
    {
        if (slog.mY >= 700 && slog.mY <= 740)
        {
            xs.push_back(slog.mX);
            y = slog.mY;
        }
    }
    std::sort(xs.begin(), xs.end());
    std::vector<std::pair<s32, s32>> out;
    std::size_t first = 0;
    for (std::size_t i = 0; i < xs.size(); i++)
    {
        if (i + 1 == xs.size() || xs[i + 1] - xs[i] > 80)
        {
            out.push_back({(xs[first] + xs[i]) / 2, y});
            first = i + 1;
        }
    }
    return out;
}

// The Slog of a lure (SlogMines): one of the map, or AO's asleep at the start (World::mAoSlogsAsleep)
const Entity* LureSlog(const World& world, u32 id)
{
    const Entity* slog = world.Find(id);
    for (std::size_t i = 0; !slog && i < world.mAoSlogsAsleep.size(); i++)
    {
        slog = world.mAoSlogsAsleep[i].mId == id ? &world.mAoSlogsAsleep[i] : nullptr;
    }
    return slog;
}

std::vector<Domain::SlogMine> Domain::SlogMines(const World& world, bool isAe)
{
    std::vector<SlogMine> out;
    // (AO: and one asleep at the start, kept out of World::mEntities: woken by him, it runs onto a mine as well. The Stock
    // Yards' way back, path 2: the Slog asleep at 1407 and Mine#4013 at 514, "chant to wake the Slog ... the Slog comes
    // running in to dispose of the mine below you".)
    std::vector<const Entity*> slogs;
    for (const Entity& e : world.mEntities)
    {
        slogs.push_back(&e);
    }
    // (by the World's own list: not a copy of it, whose entries are gone after the loop)
    for (std::size_t i = 0; !isAe && i < world.mAoSlogsAsleep.size(); i++)
    {
        slogs.push_back(&world.mAoSlogsAsleep[i]);
    }
    for (const Entity* slogAt : slogs)
    {
        const Entity& slog = *slogAt;
        // (one awake, of no stretch it keeps to with others: pens are SlogPens')
        if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mInputs[3] > slog.mInputs[2] || world.mFleechKilled.count(slog.mId) != 0)
        {
            continue;
        }
        const s32 scale = slog.mHalf ? 2 : 1;
        const s32 sx = slog.mLive ? slog.mLiveX : slog.CentreX();
        const s32 sy = slog.mLive ? slog.mLiveY : slog.mY2;
        const Entity* best = nullptr;
        for (const Entity& mine : world.mEntities)
        {
            // (AO: or just behind it, run past: SlogMine::mRunPast)
            const s32 off = std::abs(mine.CentreX() - sx) * scale;
            if (mine.mKind != EntityKind::eMine || mine.mGone || mine.mHalf != slog.mHalf || std::abs(mine.mY2 - sy) * scale > 15 || off > kSlogMineReach ||
                (off <= kSlogMineKeepOff && (isAe || slog.mState == 1 || off < 30)))
            {
                continue;
            }
            if (!best || std::abs(mine.CentreX() - sx) < std::abs(best->CentreX() - sx))
            {
                best = &mine;
            }
        }
        if (!best)
        {
            continue;
        }
        SlogMine at;
        at.mSlog = slog.mId;
        at.mMine = best->mId;
        at.mDir = best->CentreX() > sx ? 1 : -1;
        at.mFloorY = sy;
        at.mHalf = slog.mHalf;
        at.mRunPast = std::abs(best->CentreX() - sx) * scale <= kSlogMineKeepOff;
        // (its floor away from the mine, as far as it would come at him there, and a little of it towards the mine)
        const s32 keepOff = kSlogMineKeepOff / scale;
        const s32 away = 4 * kSlogMineKeepOff / scale;
        at.mX1 = at.mDir > 0 ? sx - away : sx - keepOff;
        at.mX2 = at.mDir > 0 ? sx + keepOff : sx + away;
        // (run past: it and the mine, and a cell either side)
        if (at.mRunPast)
        {
            const s32 cell = NavGraph::GridStep(slog.mHalf);
            at.mX1 = std::min(sx, best->CentreX()) - cell;
            at.mX2 = std::max(sx, best->CentreX()) + cell;
        }
        out.push_back(at);
    }
    return out;
}

} // namespace BotAe
