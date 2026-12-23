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

bool Domain::GlukkonWay(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, const Entity& lock, std::vector<Goap::Fact>* needs, std::vector<s32>* nodes, std::vector<bool>* hops, std::vector<bool>* lifts, bool bringLifts)
{
    return GlukkonWayTo(nav, world, x, y, half, lock.mX1 + 3, lock.mX2 - 3, lock.mY2, needs, nodes, hops, lifts, bringLifts);
}

bool Domain::GlukkonWayTo(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, s32 x1, s32 x2, s32 toY, std::vector<Goap::Fact>* needs, std::vector<s32>* nodes, std::vector<bool>* hops, std::vector<bool>* lifts, bool bringLifts)
{
    const s32 start = nav.NodeAt(x, y, half, 12);
    if (start < 0)
    {
        return false;
    }
    const s32 step = NavGraph::GridStep(half);
    const std::size_t count = nav.Nodes().size();
    struct Came final
    {
        s32 mFrom = -1;
        s32 mCost = -1;
        bool mHop = false;
        // (a ride on a lift a Slig works for it)
        bool mLift = false;
        // The switch the step waits on and the value it wants (0: none)
        s32 mSwitch = 0;
        s32 mValue = 0;
        // The lift stop the lift has to be brought to first (-1: none)
        s32 mLiftNeed = -1;
    };
    std::vector<Came> came(count);
    came[start].mCost = 0;
    std::vector<bool> done(count, false);
    const auto gate = [&](s32 x1, s32 x2, s32 floorY, s32& sw, s32& value)
    {
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == half && f.mX1 < std::max(x1, x2) && f.mX2 > std::min(x1, x2) && f.mY1 <= floorY + 4 && f.mY2 >= floorY - 40)
            {
                sw = f.mSwitch;
                value = f.mStartClosed ? 1 : 0;
                return true;
            }
        }
        return false;
    };
    // The frames until a drill that is going is in a cell (looked at every 60, as far as kGlukkonDrillAhead), or -1
    std::vector<s32> drillAt(count, -2);
    const auto drillIn = [&](s32 node)
    {
        if (drillAt[node] != -2)
        {
            return drillAt[node];
        }
        drillAt[node] = -1;
        const NavNode& n = nav.Nodes()[node];
        // (measured: Director Phleg died of one that came down on him as its point got to 40 over the floor)
        const s32 tall = half ? 23 : 45;
        for (s32 t = 0; t <= kGlukkonDrillAhead && drillAt[node] < 0; t += 60)
        {
            for (const SweepAt& sweep : world.mSweeps)
            {
                s32 ax = 0;
                s32 ay = 0;
                s32 bx = 0;
                s32 by = 0;
                if (sweep.mHalf == half && sweep.mPhase != 0 && sweep.At(t, ax, ay, bx, by) && ax < n.mX + step / 2 && bx > n.mX - step / 2 && ay <= n.mY && by >= n.mY - tall)
                {
                    drillAt[node] = t;
                    break;
                }
            }
        }
        return drillAt[node];
    };
    s32 goal = -1;
    for (;;)
    {
        s32 cur = -1;
        for (std::size_t n = 0; n < count; n++)
        {
            if (!done[n] && came[n].mCost >= 0 && (cur < 0 || came[n].mCost < came[cur].mCost))
            {
                cur = static_cast<s32>(n);
            }
        }
        if (cur < 0)
        {
            break;
        }
        done[cur] = true;
        const NavNode& at = nav.Nodes()[cur];
        if (at.mX >= x1 && at.mX <= x2 && std::abs(at.mY - toY) <= 30)
        {
            goal = cur;
            break;
        }
        const auto relax = [&](s32 to, bool hop, s32 sw, s32 value, bool lift = false)
        {
            if (to < 0 || done[to])
            {
                return;
            }
            // (onto a lift's stop on foot only where the lift is: there is no floor there without it. From another
            // cell of that stop it is: he is on the lift.)
            // (or, with bringLifts, once Abe has brought it there: Key::LiftAt)
            s32 liftNeed = -1;
            if (!lift && nav.Nodes()[to].mLiftStop >= 0 && nav.Nodes()[to].mLiftStop != at.mLiftStop)
            {
                const NavFeature& stop = nav.Input().mFeatures[nav.Nodes()[to].mLiftStop];
                if (!world.LiftAtStop(stop.mX1, stop.mX2, nav.Nodes()[to].mY, stop.mA != 0))
                {
                    if (!bringLifts)
                    {
                        return;
                    }
                    liftNeed = nav.Nodes()[to].mLiftStop;
                }
            }
            // (a cell with a mine that is still there: once the mine is gone. Not with a gate to wait on too.)
            if (nav.Nodes()[to].mHazard)
            {
                const Entity* mine = nullptr;
                for (const Entity& e : world.mEntities)
                {
                    if (e.mKind == EntityKind::eMine && !e.mGone && e.mHalf == half && std::abs(e.CentreX() - nav.Nodes()[to].mX) <= step / 2 && std::abs(e.mY2 - nav.Nodes()[to].mY) <= 30)
                    {
                        mine = &e;
                    }
                }
                if (mine && (sw > 1 || hop))
                {
                    return;
                }
                if (mine)
                {
                    sw = mine->mSwitch;
                    value = 1;
                }
            }
            // (a switch that is not as it has to be: dear, so that a way that waits on nothing is the one found)
            const bool waits = sw > 1 && (world.Switch(sw) != 0) != (value != 0);
            // (a cell a drill is in, or soon will be: not gone into; one it comes to later: dear, the dearer the
            // sooner, so that of two cells of a lift it waits in the one the drill gets to last. Bonewerkz'
            // Executive Office, measured: on the lift's near cell Director Phleg was drilled 40 frames on, with
            // 240 more to be had in its far one.)
            const s32 drill = drillIn(to);
            if (drill >= 0 && drill <= 60)
            {
                return;
            }
            const s32 cost = came[cur].mCost + 1 + (hop ? 2 : 0) + (lift ? 30 : 0) + (waits ? 1000 : 0) + (liftNeed >= 0 ? 1000 : 0) + (drill > 0 ? (kGlukkonDrillAhead + 60 - drill) / 6 : 0);
            if (came[to].mCost < 0 || cost < came[to].mCost)
            {
                came[to].mFrom = cur;
                came[to].mCost = cost;
                came[to].mHop = hop;
                came[to].mLift = lift;
                came[to].mSwitch = waits ? sw : 0;
                came[to].mValue = value;
                came[to].mLiftNeed = liftNeed;
            }
        };
        for (s32 dir = -1; dir <= 1; dir += 2)
        {
            const s32 nx = at.mX + dir * step;
            s32 sw = 0;
            s32 value = 0;
            // (not through a wall: it is knocked back from one)
            if (nav.Walled(at.mX, nx, at.mY, half))
            {
                continue;
            }
            gate(at.mX, nx, at.mY, sw, value);
            const s32 next = nav.NodeAt(nx, at.mY, half, 12);
            if (next >= 0 && std::abs(nav.Nodes()[next].mX - nx) <= step / 2)
            {
                // (onto a trap door only while it is shut, and with a jump over it the other way: open, it walks
                // into the hole. Zulag 9's second executive office, the door of 192 opened by its voice lock.)
                const s32 door = nav.Nodes()[next].mTrapDoor;
                const bool onDoor = door >= 0 && door != at.mTrapDoor && nav.Input().mFeatures[door].mSwitch > 1 && sw == 0;
                if (onDoor)
                {
                    const NavFeature& trap = nav.Input().mFeatures[door];
                    relax(next, false, trap.mSwitch, trap.mStartClosed ? 0 : 1);
                    // (and walked onto open, down through it to the floor under: the way down a voice lock's door. Zulag
                    // 9's third executive office, the Glukkon by the door of 195 on its way to level 3.)
                    const NavNode& on = nav.Nodes()[next];
                    for (s32 down = 40; down <= 420; down += 10)
                    {
                        const s32 under = nav.NodeAt(on.mX, on.mY + down * (half ? 1 : 2) / 2, half, 5);
                        if (under >= 0 && std::abs(nav.Nodes()[under].mX - on.mX) <= step / 2)
                        {
                            relax(under, false, trap.mSwitch, trap.mStartClosed ? 1 : 0);
                            break;
                        }
                    }
                }
                else
                {
                    relax(next, false, sw, value);
                }
                if (!nav.Nodes()[next].mHazard && !onDoor)
                {
                    continue;
                }
            }
            // A jump over what is in the way (mines, a gap): it comes down kGlukkonJump cells on
            for (s32 k = kGlukkonJump; k <= kGlukkonJump && sw == 0; k++)
            {
                const s32 lx = at.mX + dir * k * step;
                const s32 land = nav.NodeAt(lx, at.mY, half, 12);
                if (land >= 0 && std::abs(nav.Nodes()[land].mX - lx) <= step / 2 && !nav.Nodes()[land].mHazard)
                {
                    s32 gsw = 0;
                    s32 gvalue = 0;
                    if (!gate(at.mX, lx, at.mY, gsw, gvalue) && !nav.Walled(at.mX, lx, at.mY, half))
                    {
                        relax(land, true, 0, 0);
                    }
                    break;
                }
            }
            // Off the end of the floor, down to the one under it
            if (next < 0)
            {
                for (s32 down = 30; down <= 200; down += 10)
                {
                    const s32 under = nav.NodeAt(nx, at.mY + down * (half ? 1 : 2) / 2, half, 5);
                    if (under >= 0 && std::abs(nav.Nodes()[under].mX - nx) <= step / 2)
                    {
                        relax(under, false, sw, value);
                        break;
                    }
                }
            }
        }
        // A lift it stands on, worked by a Slig it has told to (Slig.cpp: "Do it" to one that stands in the middle
        // of a lift at one of its floors): to the lift's other stops. From a cell of the platform that is not its
        // middle, which is the Slig's. (Bonewerkz' Executive Office: "make him 'Do it' again to work the lift".)
        if (at.mLiftStop >= 0)
        {
            const NavFeature& here = nav.Input().mFeatures[at.mLiftStop];
            if (std::abs(at.mX - (here.mX1 + here.mX2) / 2) >= step / 2)
            {
                for (std::size_t n = 0; n < count; n++)
                {
                    const NavNode& other = nav.Nodes()[n];
                    if (static_cast<s32>(n) != cur && other.mLiftStop >= 0 && other.mHalf == half && std::abs(other.mX - at.mX) <= 2 && std::abs(other.mY - at.mY) > 20 &&
                        std::abs(nav.Input().mFeatures[other.mLiftStop].mX1 - here.mX1) <= 12)
                    {
                        relax(static_cast<s32>(n), false, 0, 0, true);
                    }
                }
            }
        }
        // Down through a trap door it stands on, when that opens (it is open only a moment: whatever opens it
        // does so while the Glukkon stands there)
        if (at.mTrapDoor >= 0)
        {
            const NavFeature& trap = nav.Input().mFeatures[at.mTrapDoor];
            for (s32 down = 40; down <= 420 && trap.mSwitch > 1; down += 10)
            {
                const s32 under = nav.NodeAt(at.mX, at.mY + down * (half ? 1 : 2) / 2, half, 5);
                if (under >= 0 && std::abs(nav.Nodes()[under].mX - at.mX) <= step / 2)
                {
                    relax(under, false, trap.mSwitch, trap.mStartClosed ? 1 : 0);
                    break;
                }
            }
        }
        // A teleporter it stands in takes it to the other one when its switch changes
        for (const Entity& tele : world.mEntities)
        {
            // (one with no switch is where the other one comes out: it takes nothing back)
            if (tele.mKind != EntityKind::eTeleporter || tele.mSwitch <= 1 || tele.mHalf != half || at.mX < tele.mX1 || at.mX > tele.mX2 || std::abs(at.mY - tele.mY2) > 30)
            {
                continue;
            }
            for (const Entity& other : world.mEntities)
            {
                if (other.mKind == EntityKind::eTeleporter && other.mId != tele.mId && other.mInputs[1] == tele.mInputs[2])
                {
                    // (taken as a wait on its switch being on: it is off until the lock there is answered, and by
                    // then he is gone from it)
                    relax(nav.NodeAt(other.CentreX(), other.mY2, half, 30), false, tele.mSwitch, 1);
                }
            }
        }
    }
    if (goal < 0)
    {
        return false;
    }
    std::vector<s32> way;
    for (s32 n = goal; n >= 0; n = came[n].mFrom)
    {
        way.push_back(n);
    }
    std::reverse(way.begin(), way.end());
    for (s32 n : way)
    {
        if (needs && came[n].mSwitch > 1)
        {
            needs->push_back({Key::Switch(came[n].mSwitch), came[n].mValue});
        }
        if (needs && came[n].mLiftNeed >= 0)
        {
            needs->push_back({Key::LiftAt(came[n].mLiftNeed), 1});
        }
        if (nodes)
        {
            nodes->push_back(n);
        }
        if (hops)
        {
            hops->push_back(came[n].mHop);
        }
        if (lifts)
        {
            lifts->push_back(came[n].mLift);
        }
    }
    return true;
}

} // namespace BotAe
