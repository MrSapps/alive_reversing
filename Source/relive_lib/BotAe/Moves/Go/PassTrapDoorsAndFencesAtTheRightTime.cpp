#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"


namespace BotAe {

// Trap doors and fences that a switch turns over and over: pass when it is safe.
std::optional<TaskStep> GoToTask::PassTrapDoorsAndFencesAtTheRightTime(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // (past where this step was to end, on that dash: it is done, and the next step goes on from here)
    if (mCycleDashTo >= 0 && (abe.mX - mCycleGoalX) * mCycleDashDir >= 0)
    {
        mCycleDashTo = -1;
        return TaskStep::Done();
    }
    // Across what a switch that keeps turning over shuts (trap doors an angry Mudokon's lever opens again and again:
    // Zulag 1's at 825 and 925): onto it only just after it has shut, and on over the rest of it at once. ("Roll
    // into the tunnel when the trapdoor is closed. Wait for the trapdoor ahead to close again and roll over it.")
    {
        s32 sw = -1;
        s32 value = 0;
        s32 since = 0;
        // (the trap door the next few edges go onto: its switch, shut at 0, and how far it reaches. Not an edge
        // condition: the map has the doors as floor.)
        s32 doorX1 = 0;
        s32 doorX2 = 0;
        for (std::size_t i = 0; i < path.size() && i < 4 && sw < 0; i++)
        {
            const NavNode& node = nav.Nodes()[nav.Edges()[path[i]].mTo];
            if (node.mTrapDoor >= 0 && nav.Input().mFeatures[node.mTrapDoor].mSwitch > 1)
            {
                const NavFeature& door = nav.Input().mFeatures[node.mTrapDoor];
                sw = door.mSwitch;
                doorX1 = door.mX1;
                doorX2 = door.mX2;
            }
        }
        // (the first such door along the floor from where he stands, whatever edge the way takes over it: one
        // learnt from a dash goes over two)
        {
            const s32 wayDir = nav.Nodes()[first.mTo].mX >= nav.Nodes()[cur].mX ? 1 : -1;
            const s32 cellW = NavGraph::GridStep(abe.mHalfScale);
            for (s32 k = 0; k <= 4; k++)
            {
                const s32 n = nav.NodeAt(nav.Nodes()[cur].mX + wayDir * k * cellW, nav.Nodes()[cur].mY, abe.mHalfScale, 8);
                // (one the way gets to: not one past where this way ends. Zulag 6's top floor, the way only to the
                // cell before its wall, and he was dashed over the doors beyond it to the Slig's side.)
                const s32 endX = nav.Nodes()[nav.Edges()[path.back()].mTo].mX;
                const bool reached = n >= 0 && nav.Nodes()[n].mTrapDoor >= 0 &&
                                     (wayDir > 0 ? endX >= nav.Input().mFeatures[nav.Nodes()[n].mTrapDoor].mX1 : endX <= nav.Input().mFeatures[nav.Nodes()[n].mTrapDoor].mX2);
                if (reached && nav.Input().mFeatures[nav.Nodes()[n].mTrapDoor].mSwitch > 1 && (sw < 0 || nav.Input().mFeatures[nav.Nodes()[n].mTrapDoor].mSwitch == sw))
                {
                    const NavFeature& door = nav.Input().mFeatures[nav.Nodes()[n].mTrapDoor];
                    sw = door.mSwitch;
                    doorX1 = door.mX1;
                    doorX2 = door.mX2;
                    break;
                }
            }
        }
        // (and the doors of that switch that touch it, as one: Zulag 6's top floor has two side by side at
        // 925..976 and 975..1026, and the dash over the first stopped on the second)
        for (bool grew = sw > 1; grew;)
        {
            grew = false;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                if (f.mKind == FeatureKind::eTrapDoor && f.mSwitch == sw && f.mHalf == abe.mHalfScale && std::abs(f.mY1 - nav.Nodes()[cur].mY) <= 30 && f.mX1 <= doorX2 + 5 && f.mX2 >= doorX1 - 5 &&
                    (f.mX1 < doorX1 || f.mX2 > doorX2))
                {
                    doorX1 = std::min(doorX1, f.mX1);
                    doorX2 = std::max(doorX2, f.mX2);
                    grew = true;
                }
            }
        }
        // (one that keeps turning over, or whose lever an angry Mudokon stands at: it pulls it as he comes near,
        // and again and again)
        bool angryLever = false;
        for (const Entity& lever : sw > 1 ? bot.GetWorld().mEntities : NoneOf<Entity>())
        {
            if (lever.mKind != EntityKind::eLever || lever.mSwitch != sw)
            {
                continue;
            }
            for (const Entity& mud : bot.GetWorld().mEntities)
            {
                angryLever = angryLever || (mud.mKind == EntityKind::eMudokon && !mud.mGone && Domain::AngryWorker(mud) && std::abs((mud.mLive ? mud.mLiveX : mud.CentreX()) - lever.CentreX()) < 60 && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - lever.mY2) < 40);
            }
        }
        bool cycles = sw > 1 && bot.SwitchCycles(sw, &since);
        // (AO: doors whose turns are worked out ahead (TrapCycle, NavFeature::mCycles) are crossed as the sweeps they are
        // timed as, not here just after they shut: Rupture Farms' path 20, back from the secret area, run over door B
        // "just after" a turn of the doors of switch 15 he fell through it as it opened again with the zone's)
        if (sw > 1 && GoToTask::TimedTrapSwitch(nav, sw))
        {
            sw = -1;
            cycles = false;
        }
        // (AE, saving them, Zulag 1: or one seen turning over before, before he left its camera. What turns it over
        // goes with the camera: back at the doors of switch 167 the worker at the lever of its timer pulls it again,
        // or now and then no more (it waited 3000 frames). Waited on for a turn over for some 300 frames.)
        if (!cycles && sw > 1 && bot.SwitchCycledBefore(sw) && (since < 300 || mCycledBeforeWaits < 300))
        {
            cycles = true;
            if (mCycledBeforeWaits++ == 0)
            {
                bot.Log("the trap doors of switch " + std::to_string(sw) + " turned over before: across them only just after they shut, if they still do");
            }
        }
        // Down through them, not over: the way falls through one of them when they open. Onto them by the way while
        // they are shut, and stood on until they open. (Zulag 6's top floor: "stand over the right edge of the
        // trapdoors, so you'll drop down to the Mudokon below", the walls of the same switch off while they are
        // shut; dashed over them, he was on the far side with the Slig.)
        if (sw > 1 && (cycles || angryLever))
        {
            bool drops = false;
            s32 standX = 0;
            for (std::size_t i = 0; i < path.size() && i < 8 && !drops; i++)
            {
                const NavEdge& e = nav.Edges()[path[i]];
                drops = e.mKind == EdgeKind::eFall && e.mFeature >= 0 && nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eTrapDoor && nav.Input().mFeatures[e.mFeature].mSwitch == sw;
                // (stood on over where the fall comes down: not every door of a row has floor under it. "Stand over
                // the right edge of the trapdoors", the left of Zulag 6's two is over a drop to the death)
                standX = drops ? nav.Nodes()[e.mTo].mX : 0;
            }
            if (drops && OnCyclingDoor(bot, nav, cur) && abe.mOnGround && mCycleWaits < 3000)
            {
                const s32 stand = nav.NodeAt(standX, nav.Nodes()[cur].mY, abe.mHalfScale, 8);
                if (stand >= 0 && stand != cur && OnCyclingDoor(bot, nav, stand) && bot.GetWorld().Switch(sw) == (nav.Input().mFeatures[nav.Nodes()[cur].mTrapDoor].mStartClosed ? 0 : 1) && abe.Settled())
                {
                    return TaskStep::Do(Prim::MoveTo(standX, Gait::eWalk));
                }
                if (mCycleWaits++ == 0)
                {
                    bot.Log("on the trap doors of switch " + std::to_string(sw) + ": down with them as they open");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (drops)
            {
                // (on to them by the way, as for any floor: what is to be timed on it is timed below)
                sw = -1;
            }
        }
        if (sw > 1 && (cycles || angryLever))
        {
            const bool shutNow = bot.GetWorld().Switch(sw) == value;
            // (on it already, or set off over it: on at once)
            // (or on any such door at all: there's no waiting on one for the next, which a timer turns over with it.
            // Zulag 1's three at 1625..1775, hopped one after another: "hop 4 times to safety")
            const bool onIt = (mCycleSwitch == sw && mCycleOn) || (abe.mX >= doorX1 - 12 && abe.mX <= doorX2 + 12) || OnCyclingDoor(bot, nav, cur);
            // (and from a door whose far side is a hop onto a Slig's floor, only with that floor clear for the hop:
            // waited for on the door, it opened under him. Zulag 1's second, onto the Slig's floor at 1012.)
            // (the hops off the door's cells that aren't onto another door of it: the one the way goes on by)
            bool landingWatched = false;
            bool hangsOff = false;
            for (std::size_t n = 0; !onIt && n < nav.Nodes().size(); n++)
            {
                const NavNode& on = nav.Nodes()[n];
                if (on.mTrapDoor < 0 || on.mY != nav.Nodes()[cur].mY || on.mX < std::min(doorX1, abe.mX) - 200 || on.mX > std::max(doorX2, abe.mX) + 200 || nav.Input().mFeatures[on.mTrapDoor].mSwitch != sw)
                {
                    continue;
                }
                for (s32 k = on.mFirstEdge; k < on.mFirstEdge + on.mEdgeCount; k++)
                {
                    const NavEdge& e = nav.Edges()[k];
                    const NavNode& land = nav.Nodes()[e.mTo];
                    if (e.mKind == EdgeKind::eHop && land.mTrapDoor < 0 && (land.mX - abe.mX) * ((doorX1 + doorX2) / 2 - abe.mX) > 0 && std::abs(land.mX - abe.mX) > std::abs((doorX1 + doorX2) / 2 - abe.mX))
                    {
                        landingWatched = landingWatched || SligSeesIn(bot, land.mX, land.mY, land.mHalf) < 90;
                    }
                    // (rolled off it to hang from the ledge beyond, out of sight: no need)
                    if (e.mKind == EdgeKind::eFall && e.mHung)
                    {
                        hangsOff = true;
                    }
                }
            }
            landingWatched = landingWatched && !hangsOff;
            // (AE, saving them, a roll from a low cell beside the doors: not till they are floor again, some 10 frames after
            // their switch goes over (the closing), and no later than a few frames after that: Necrum's secret 12)
            const bool lowRoll = bot.SavesMudokons() && bot.ZoneCyclesHere(sw) && (nav.Nodes()[cur].mLow || abe.mMove == Move::eCrouch);
            if (lowRoll && !onIt && shutNow && (since < 8 || since > 10) && mCycleWaits++ < 3000)
            {
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (!shutNow || (!onIt && ((since > 3 && !lowRoll) || landingWatched)))
            {
                if (mCycleWaits++ == 0)
                {
                    bot.Log("the trap doors of switch " + std::to_string(sw) + " open again and again: across them just after they shut");
                }
                mCycleOn = false;
                if (mCycleWaits < 3000)
                {
                    mSteps--;
                    return TaskStep::Do(Prim::Wait(1));
                }
            }
            mCycleSwitch = sw;
            mCycleOn = true;
            // In one go to the first cell past it along the way: at a run, and on from where the way rolls at a roll
            // (sneaking, a cell at a time, he was still on the first door when they opened again 36 frames on)
            const s32 dir = (doorX1 + doorX2) / 2 > abe.mX ? 1 : -1;
            const s32 cell = NavGraph::GridStep(abe.mHalfScale);
            s32 rollFrom = -1;
            s32 beyond = -1;
            const s32 curNode = cur;
            // (AE, saving them: from a low cell, where he can't stand to run, at a roll from where he is: the doors of
            // Necrum's secret 12 under the ledge of 320; set to run there, he never moved for 6000 frames)
            const bool lowStart = bot.SavesMudokons() && bot.ZoneCyclesHere(sw) && (nav.Nodes()[curNode].mLow || abe.mMove == Move::eCrouch);
            for (s32 x = nav.Nodes()[curNode].mX + dir * cell, steps = 0; steps < 10 && beyond < 0; x += dir * cell, steps++)
            {
                const s32 n = nav.NodeAt(x, nav.Nodes()[curNode].mY, abe.mHalfScale, 8);
                if (n < 0)
                {
                    // (a gap past the door, with a ledge to catch beyond it: rolled on off its end in the one go, to
                    // hang there. Stopped on Zulag 1's second door to roll off it, it opened under him.)
                    if (hangsOff)
                    {
                        beyond = x;
                        rollFrom = rollFrom >= 0 ? rollFrom : nav.Nodes()[curNode].mX;
                    }
                    break;
                }
                // (never over a mine: those the way hops, a hop at a time. "When the trapdoors close, hold the Triangle
                // button to hop 4 times to safety", Zulag 1's mines between the doors at 1625..1775. Run at, one went off.)
                // (AE, saving them: one turned off already is floor: secret 12's UXBs between its doors)
                const bool clearedHazard = lowStart && nav.Nodes()[n].mClear >= 0 && bot.GetWorld().Switch(nav.Input().mFeatures[nav.Nodes()[n].mClear].mSwitch) != 0;
                if (nav.Nodes()[n].mHazard && !clearedHazard)
                {
                    beyond = -1;
                    break;
                }
                // (into a low place at a roll: the tunnel between Zulag 1's doors)
                if (nav.Nodes()[n].mLow && rollFrom < 0)
                {
                    rollFrom = x - dir * cell;
                }
                if (dir > 0 ? x > doorX2 + 4 : x < doorX1 - 4)
                {
                    beyond = x;
                }
            }
            // (AE, saving them, at a roll from a low cell: on over the rest of the row in the one roll, a roll stopping a
            // cell past a door goes on onto the next. Necrum's secret 12, from 2362 to 2412: he rolled on onto the door of
            // 2437 and fell through it to the Greeter, six times.)
            for (s32 k = 0; lowStart && beyond >= 0 && k < 6; k++)
            {
                const s32 n1 = nav.NodeAt(beyond + dir * cell, nav.Nodes()[curNode].mY, abe.mHalfScale, 8);
                const s32 n2 = nav.NodeAt(beyond + 2 * dir * cell, nav.Nodes()[curNode].mY, abe.mHalfScale, 8);
                if (n1 < 0 || n2 < 0 || nav.Nodes()[n1].mTrapDoor < 0 || nav.Input().mFeatures[nav.Nodes()[n1].mTrapDoor].mSwitch != sw || nav.Nodes()[n2].mTrapDoor >= 0)
                {
                    break;
                }
                const NavNode& land = nav.Nodes()[n2];
                if (land.mHazard && !(land.mClear >= 0 && bot.GetWorld().Switch(nav.Input().mFeatures[land.mClear].mSwitch) != 0))
                {
                    break;
                }
                beyond += 2 * dir * cell;
            }
            // (and on past an electric wall of the same switch just beyond them, off while they are shut, to the first
            // cell it does not reach: the game's wall gets what is within 4 of where the map puts it, and he is some
            // 12 to a side. Zulag 6's top floor: the doors of switch 36 at 925..1026 and its walls at 900 and 1050,
            // stopped at 1037 past the doors he was got as they all came on again.)
            if (beyond >= 0)
            {
                const s32 reach = 4 + (abe.mHalfScale ? 6 : 12);
                for (s32 extra = 0; extra < 4; extra++)
                {
                    bool near = false;
                    for (const NavFeature& f : nav.Input().mFeatures)
                    {
                        near = near || (f.mKind == FeatureKind::eBarrier && f.mBeam && f.mSwitch == sw && f.mHalf == abe.mHalfScale && f.mY1 <= nav.Nodes()[curNode].mY && f.mY2 >= nav.Nodes()[curNode].mY - 40 &&
                                        std::abs(beyond - f.mX1) <= reach);
                    }
                    const s32 next = nav.NodeAt(beyond + dir * cell, nav.Nodes()[curNode].mY, abe.mHalfScale, 8);
                    if (!near || next < 0)
                    {
                        break;
                    }
                    beyond += dir * cell;
                }
            }
            // (a row of them with mines between, the way a hop at a time: the hop held down, one after another with no
            // stop, to the first cell past the last door. "When the trapdoors close, hold the Triangle button to hop 4
            // times to safety": a hop as a step of its own each, the doors were open again by the third.)
            if (beyond < 0 && first.mKind == EdgeKind::eHop && !(abe.mX >= doorX1 - 12 && abe.mX <= doorX2 + 12))
            {
                const s32 hopLen = 3 * cell;
                s32 hops = 0;
                s32 hx = nav.Nodes()[curNode].mX;
                for (s32 k = 1; k <= 6; k++)
                {
                    hx += dir * hopLen;
                    const s32 n = nav.NodeAt(hx, nav.Nodes()[curNode].mY, abe.mHalfScale, 10);
                    if (n < 0 || nav.Nodes()[n].mHazard)
                    {
                        break;
                    }
                    if (!OnCyclingDoor(bot, nav, n))
                    {
                        hops = k;
                        break;
                    }
                }
                if (hops > 1)
                {
                    if (abe.mFacingLeft != (dir < 0))
                    {
                        return TaskStep::Do(Prim::Face(dir < 0));
                    }
                    bot.Log("hopping " + std::to_string(hops) + " times over the trap doors, the hop held");
                    mLastEdge = path[0];
                    mCycleDashTo = hx;
                    mCycleDashDir = dir;
                    mCycleGoalX = nav.Nodes()[nav.Edges()[path.back()].mTo].mX;
                    return TaskStep::Do(Prim::Wait(hops * 20 - 6, Btn::eHop));
                }
            }
            if (beyond >= 0)
            {
                mLastEdge = path[0];
                mCycleDashTo = beyond;
                mCycleDashDir = dir;
                mCycleGoalX = nav.Nodes()[nav.Edges()[path.back()].mTo].mX;
                return TaskStep::Do(lowStart ? Prim::MoveTo(beyond, Gait::eRoll) : rollFrom >= 0 ? Prim::RunRoll(rollFrom, beyond) : Prim::MoveTo(beyond, Gait::eRun));
            }
        }
        else
        {
            mCycleOn = false;
        }
    }
    // An electric wall on the way that an angry Mudokon at its lever turns on and off, or that turns over by
    // itself: through it just after it has gone off, from the cell before it, and not walked into on the way to
    // that cell. (Zulag 6: "Walk through the electric fences when turned off. At least the pattern is
    // predictable", the two of switch 33 on floor 880, one on while the other is off.)
    {
        const World& world = bot.GetWorld();
        for (std::size_t k = 0; k < path.size() && k < 8; k++)
        {
            const NavEdge& e = nav.Edges()[path[k]];
            s32 sw = 0;
            s32 open = 0;
            const s32 wall = nav.BeamOf(e);
            if (wall < 0 || !nav.Condition(e, &sw, &open) || sw <= 1)
            {
                continue;
            }
            // (only an angry Mudokon's: a switch that turns over because he pulls it himself, luring Slogs into its
            // walls as in the Mines' path 3, is his to time)
            s32 since = 100000;
            bot.SwitchCycles(sw, &since);
            bool turns = false;
            for (const Entity& lever : world.mEntities)
            {
                if (lever.mKind != EntityKind::eLever || lever.mSwitch != sw)
                {
                    continue;
                }
                for (const Entity& mud : world.mEntities)
                {
                    turns = turns || (Domain::AngryWorker(mud) && std::abs((mud.mLive ? mud.mLiveX : mud.CentreX()) - lever.CentreX()) < 60 && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - lever.mY2) < 40);
                }
            }
            // (AE, saving them, Zulag 2: and one a zone turns on and off while he is in it, switch 8's of 1700,1140. Walked
            // into from 1737 to 1712 as it came on, he was got there twice in r18/r19)
            if (!turns && bot.IsAe() && bot.SavesMudokons() && nav.Input().mZulag2)
            {
                const NavFeature& f = nav.Input().mFeatures[wall];
                turns = Domain::ZoneCycled(nav, sw, (f.mX1 + f.mX2) / 2, f.mY1);
            }
            if (!turns)
            {
                continue;
            }
            // (just off, with time in hand to be past it at a walk before it is on again: by the beat it has been
            // seen to keep, or, with none seen yet, only at once)
            // (the wall is where the map puts it, its left edge, and gets what is within 4 of that; he is some 12
            // to a side, half that at half scale)
            const NavFeature& beam = nav.Input().mFeatures[wall];
            const s32 reach = 4 + (nav.Nodes()[e.mFrom].mHalf ? 6 : 12);
            const s32 farX = beam.mX1 + (nav.Nodes()[e.mTo].mX < nav.Nodes()[e.mFrom].mX ? -reach : reach);
            const s32 scale = nav.Nodes()[e.mFrom].mHalf ? 2 : 1;
            const s32 need = (std::abs(farX - abe.mX) * scale + 4) * 10 / 27 + 4;
            // (by how long it stayed off the time before: an angry Mudokon's on and off are not as long as each other)
            const s32 lasts = bot.SwitchLasted(sw);
            const bool justOff = world.Switch(sw) == open && (lasts > 0 ? lasts - since >= need : since <= 3);
            if (justOff)
            {
                // (and the next on the way may be another of the same switch, which this one being off has on)
                continue;
            }
            // (the wait is where the wall does not reach him when it comes on: the game's wall gets what is within
            // 4 of it, and his own width is some 12 to a side, so the cell next to it is no place to stand. Zulag
            // 6: waited for the wall of 1050,460 at 1037, he was got as it came on.)
            const auto clear = [&](s32 n)
            {
                return std::abs(nav.Nodes()[n].mX - beam.mX1) > reach;
            };
            std::size_t waitAt = k;
            while (waitAt > 0 && !clear(nav.Edges()[path[waitAt]].mFrom))
            {
                waitAt--;
            }
            if (waitAt > 0)
            {
                // (up to the cell before it, and there the wait)
                path.resize(waitAt);
                break;
            }
            if (mFenceWaits++ == 0)
            {
                bot.Log("an electric wall that an angry Mudokon's lever turns on and off (switch " + std::to_string(sw) + "): through it just after it goes off");
            }
            if (mFenceWaits < 3000)
            {
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
            break;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
