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
#include "../../../MapWrapper.hpp"


namespace BotAe {

// The Slig that hears what Abe does where he is: awake, on his screen and on his level
// AO: whether to hold back from the next step, a hop or a walk between floors of one height, for the swinging balls
// (World::mZBalls) and the bats (World::BatAhead) about it; into step what to do meanwhile. A ball hits what is in its box
// as it swings through his plane (twice a swing); a bat sets upon what its track goes through (Bat.cpp), and all of them
// then come for him. The step is begun only when, from what each ball's swing and each bat's last round say, nothing will
// be in his box from now until he is down where it takes him and could be crouched again. Waiting, he crouches where a bat
// could reach him standing: crouched he is 34 high, and a bat's track comes no lower than that over a floor (measured in
// paramonia_temple path 3, camera 2: his box crouched y 742..776, the bats no lower than 740). Measured there too: up from
// a crouch takes 8 frames, a hop's wind-up 10 before he moves, 9 in the air, a walk of a cell 10; a ball's box is x -7..17
// of its x, y -80..-20 of its y. The walkthrough: "Note the circling pattern and wait to jump the gaps when the bats are
// flying up", "jump the gap when the boulder is at the apex of its swing. Crouch while waiting for the bats to move away".
static bool AoSwingHold(Bot& bot, const NavGraph& nav, const NavEdge& first, s32 cur, std::string& why, bool& clearUp, TaskStep& step)
{
    const World& w = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const NavNode& from = nav.Nodes()[cur];
    const NavNode& to = nav.Nodes()[first.mTo];
    const s32 scale = from.mHalf ? 2 : 1;
    // (or down: a hop or a drop to a floor below, where the bats are timed as he goes down. paramonia_temple path 3, the hop
    // from the ledge of 2538,688 down to 2438,779 under the bat of camera 3, set upon in the air as he went down.)
    const bool drop = (first.mKind == EdgeKind::eHop || first.mKind == EdgeKind::eFall) && (to.mY - from.mY) * scale > 12 && (to.mY - from.mY) * scale <= 150;
    if (((first.mKind != EdgeKind::eHop && first.mKind != EdgeKind::eWalk) || std::abs(to.mY - from.mY) * scale > 12) && !drop)
    {
        return false;
    }
    if (!abe.mOnGround || (w.mZBalls.empty() && w.mBats.empty()))
    {
        return false;
    }
    const s32 floorY = from.mY;
    const s32 halfW = 22 / scale;
    const s32 crouchW = 19 / scale;
    const s32 tall = 62 / scale;
    const s32 jumpTall = 68 / scale;
    const s32 low = 36 / scale;
    const s32 lo = std::min(from.mX, to.mX) - halfW;
    const s32 hi = std::max(from.mX, to.mX) + halfW;
    std::vector<const World::ZBallAt*> balls;
    for (const World::ZBallAt& b : w.mZBalls)
    {
        if (b.mHalf == from.mHalf && b.mX + 17 / scale >= lo && b.mX - 7 / scale <= hi && floorY >= b.mY - 80 / scale && floorY - jumpTall <= b.mY - 20 / scale)
        {
            balls.push_back(&b);
        }
    }
    // (bats only where a track's box comes down to where he goes)
    bool batWay = false;
    for (const std::array<s32, 4>& box : nav.BatBoxes())
    {
        batWay = batWay || (box[0] <= hi + 4 && box[2] >= lo - 4 && box[1] <= std::max(floorY, to.mY) + 4 && box[3] >= floorY - jumpTall - 4);
    }
    std::vector<std::size_t> bats;
    bool unknown = false;
    for (std::size_t i = 0; batWay && i < w.mBats.size(); i++)
    {
        if (std::abs(w.mBats[i][0] - from.mX) < 500 && std::abs(w.mBats[i][1] - floorY) < 300)
        {
            bats.push_back(i);
            unknown = unknown || i >= w.mBatLaps.size() || (w.mBatLaps[i].mPeriod <= 0 && w.mBatLaps[i].mTrack < 0);
        }
    }
    if (balls.empty() && bats.empty())
    {
        return false;
    }
    // (AO: a walk on along his floor with every bat behind him: on at once, away from them. Held there for their rounds they
    // came on along their tracks to him, and one in his box sets them all on him (Bat.cpp). The Scrabanian Temple's path 5,
    // pulled up onto the ledge of 2613,1178 with the bats of camera 2 at 2509..2587 behind him: "jumping to the ledge and
    // exiting the screen before those bats cause a problem". Not with one ahead: paramonia_temple path 3, held at 1289,777
    // before the walk to 1314 with the bats of 1407 and 1486.)
    bool allBehind = balls.empty() && first.mKind == EdgeKind::eWalk && !nav.Input().mIsAe;
    for (std::size_t i : bats)
    {
        const s32 dir = first.mLeft ? -1 : 1;
        allBehind = allBehind && (w.mBats[i][0] - from.mX) * dir < 0 && std::abs(w.mBats[i][0] - to.mX) > std::abs(w.mBats[i][0] - from.mX);
    }
    if (allBehind)
    {
        why = "every bat is behind him: on at once, away from them";
        if (abe.mMove == Move::eCrouch)
        {
            step = TaskStep::Do(Prim::Press(Btn::eUp));
            return true;
        }
        return false;
    }
    // The step begun after a delay held as he is now: what comes before it (up from a crouch, a turn), then him moving (a
    // hop's wind-up first)
    const bool crouched = abe.mMove == Move::eCrouch;
    const bool facing = abe.mFacingLeft == first.mLeft;
    const bool hop = first.mKind == EdgeKind::eHop && !drop;
    const s32 dir = first.mLeft ? -1 : 1;
    // (and a step begun from the middle of getting up or down: the rest of that first)
    const s32 rising = crouched ? 9 : abe.Settled() ? 0 : 8;
    struct Plan final
    {
        s32 hold = 0;
        s32 up = 0;
        s32 lead = 0;
        s32 moveFrom = 0;
        s32 moveTo = 0;
        s32 horizon = 0;
    };
    const auto plan = [&](s32 delay)
    {
        Plan pl;
        pl.hold = delay;
        pl.up = delay + rising;
        pl.lead = pl.up + (facing ? 0 : 10) + 2;
        pl.moveFrom = pl.lead + (hop ? 10 : 0);
        pl.moveTo = pl.moveFrom + (hop ? 9 : 10);
        pl.horizon = pl.moveTo + (hop ? 8 : 14);
        if (drop)
        {
            // (measured, that hop down: pressed, 10 frames' wind-up, 12 in the air, then 15 stood landing)
            pl.moveFrom = pl.lead + (first.mKind == EdgeKind::eHop ? 10 : 2);
            pl.moveTo = pl.moveFrom + 12;
            pl.horizon = pl.moveTo + 18;
        }
        return pl;
    };
    // (a hop frame by frame from its wind-up, as measured from 1314 to 1389 in that camera: how far on he is of the 75, and how
    // far his box reaches behind him and ahead of him. Wound up, it reaches 45 ahead for a frame (the ball of 1352 got him
    // there, still at 1314); in the air up to 44 behind; landed, 26 behind for a few frames.)
    static const s32 kHopOn[19] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 17, 30, 44, 57, 71, 75, 75, 75, 75};
    static const s32 kHopBack[19] = {14, 15, 18, 22, 23, 22, 19, 14, 8, 9, 25, 36, 43, 44, 40, 26, 23, 24, 23};
    static const s32 kHopAhead[19] = {15, 16, 17, 17, 18, 19, 21, 24, 28, 45, 37, 26, 20, 15, 6, 7, 9, 12, 15};
    const auto xAt = [&](const Plan& pl, s32 t)
    {
        if (hop)
        {
            const s32 k = t - pl.lead;
            return k < 0 ? from.mX : k >= 19 ? to.mX : from.mX + (to.mX - from.mX) * kHopOn[k] / 75;
        }
        return t <= pl.moveFrom ? from.mX : t >= pl.moveTo ? to.mX : from.mX + (to.mX - from.mX) * (t - pl.moveFrom) / (pl.moveTo - pl.moveFrom);
    };
    // (how far his box reaches behind him and ahead of him at t, the way he goes, and how high. Measured over a hop from
    // 1314 in that camera: winding up it reaches 45 ahead (the ball of 1352 got him there, still at 1314); in the air 44
    // behind and 26 ahead; landed, 26 behind; stood, 22 either way; crouched, 19 either way and 34 high. Getting up, he
    // is taken as stood from its third frame.)
    const auto boxAt = [&](const Plan& pl, s32 t, s32* x1, s32* x2, s32* high)
    {
        const bool down = (crouched && t < pl.hold) || (rising > 0 && t < pl.hold + 3 && crouched);
        s32 back = down ? crouchW : halfW;
        s32 ahead = back;
        *high = down ? low : tall;
        if (hop && t >= pl.lead && t - pl.lead < 19)
        {
            const s32 k = t - pl.lead;
            back = (kHopBack[k] + 1) / scale;
            ahead = (kHopAhead[k] + 1) / scale;
            *high = k >= 10 && k <= 14 ? jumpTall : tall;
        }
        if (drop && t >= pl.moveFrom && t <= pl.moveTo)
        {
            back = 30 / scale;
            ahead = 30 / scale;
            *high = jumpTall;
        }
        const s32 x = xAt(pl, t);
        *x1 = dir > 0 ? x - back : x - ahead;
        *x2 = dir > 0 ? x + ahead : x + back;
    };
    // Whether something is in his box at some frame of the plan (still: held as he is throughout)
    const auto hit = [&](const Plan& pl, s32 frames, bool still, std::string* what)
    {
        const auto box = [&](s32 t, s32* x1, s32* x2, s32* high)
        {
            if (still)
            {
                *x1 = from.mX - (crouched ? crouchW : halfW);
                *x2 = from.mX + (crouched ? crouchW : halfW);
                *high = crouched ? low : tall;
                return;
            }
            boxAt(pl, t, x1, x2, high);
        };
        std::vector<s32> hits;
        for (const World::ZBallAt* b : balls)
        {
            b->HitsWithin(frames, hits);
            for (s32 t : hits)
            {
                for (s32 dt = -2; dt <= 2; dt++)
                {
                    s32 x1 = 0;
                    s32 x2 = 0;
                    s32 high = 0;
                    box(std::max(0, t + dt), &x1, &x2, &high);
                    if (x2 >= b->mX - 7 / scale && x1 <= b->mX + 17 / scale)
                    {
                        if (what)
                        {
                            *what = "the ball at " + std::to_string(b->mX) + " swings through in " + std::to_string(t);
                        }
                        return true;
                    }
                }
            }
        }
        for (std::size_t i : bats)
        {
            for (s32 t = 0; t <= frames; t++)
            {
                s32 bx = 0;
                s32 by = 0;
                if (!w.BatAhead(i, t, &bx, &by))
                {
                    if (what)
                    {
                        *what = "the round of the bat at " + std::to_string(w.mBats[i][0]) + "," + std::to_string(w.mBats[i][1]) + " is not known yet";
                    }
                    return true;
                }
                s32 x1 = 0;
                s32 x2 = 0;
                s32 high = 0;
                box(t, &x1, &x2, &high);
                const s32 footY = still || !drop || t <= pl.moveFrom ? floorY : t >= pl.moveTo ? to.mY : floorY + (to.mY - floorY) * (t - pl.moveFrom) / (pl.moveTo - pl.moveFrom);
                if (bx >= x1 - 10 && bx <= x2 + 10 && by >= footY - high - 8 && by <= footY + 3)
                {
                    if (what)
                    {
                        *what = "a bat comes by in " + std::to_string(t) + " (" + std::to_string(bx) + "," + std::to_string(by) + ")";
                    }
                    return true;
                }
            }
        }
        return false;
    };
    if (!unknown && !hit(plan(0), plan(0).horizon, false, &why))
    {
        if (crouched)
        {
            why = "clear: up";
            clearUp = true;
            step = TaskStep::Do(Prim::Press(Btn::eUp));
            return true;
        }
        return false;
    }
    // (a bat's round not known yet: held where no bat's track comes, going back to such a cell of his floor if he isn't in
    // one, stood. Where it does, crouched or not, he was set upon while he waited for it to be known: paramonia_temple path
    // 3, at 2538,688 by the bat of camera 3, back on its screen from the ring.)
    if (unknown && abe.Settled())
    {
        // (by the bats' track lines themselves: a bat box (NavGraph::BatBoxes) is only the lines by where the bat starts,
        // and that of camera 3 there stops short of 2538)
        const auto trackFree = [&](const NavNode& n)
        {
            for (const NavLine& line : nav.Input().mLines)
            {
                // (Collisions.hpp eTrackLine_8, the lines bats fly along)
                if (line.mType == 8 && std::min(line.mX1, line.mX2) <= n.mX + halfW + 10 && std::max(line.mX1, line.mX2) >= n.mX - halfW - 10 &&
                    std::min(line.mY1, line.mY2) <= n.mY + 5 && std::max(line.mY1, line.mY2) >= n.mY - tall - 10)
                {
                    return false;
                }
            }
            return true;
        };
        if (!trackFree(from))
        {
            s32 best = -1;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                // (not one by a screen's edge: he can't stop there, and the walk to it ends a cell short, where he stood till
                // the bat had him. paramonia_temple path 1, at 3337,1203 for 3312 by the bat of camera 7, 12 deaths.)
                if (c.mLine == from.mLine && !c.mHazard && !c.mRide && !nav.AtScreenEdge(static_cast<s32>(n)) && trackFree(c) && std::abs(c.mX - from.mX) <= 8 * NavGraph::GridStep(from.mHalf) &&
                    (best < 0 || std::abs(c.mX - from.mX) < std::abs(nav.Nodes()[best].mX - from.mX)))
                {
                    best = static_cast<s32>(n);
                }
            }
            if (best >= 0)
            {
                why = "a bat's round is not known yet: back out of its way to " + std::to_string(nav.Nodes()[best].mX);
                step = abe.mMove == Move::eCrouch ? TaskStep::Do(Prim::Press(Btn::eUp)) : TaskStep::Do(Prim::MoveTo(nav.Nodes()[best].mX, Gait::eWalk));
                return true;
            }
            // (no such cell on his floor: no waiting there in the bat's way, crouched or not (it flies down past the floor's
            // height): on at once. paramonia_temple path 1, "by the time you read it you will have already died so just take
            // my word for it and drop down as soon as possible".)
            if (balls.empty())
            {
                why = "a bat's round is not known yet and nowhere on this floor is out of its way: on at once";
                return false;
            }
        }
        else
        {
            step = abe.mMove == Move::eCrouch ? TaskStep::Do(Prim::Press(Btn::eUp)) : TaskStep::Do(Prim::Wait(4));
            return true;
        }
    }
    // Held back: the soonest the step would be clear, begun after a hold as he is now (a wait of that many frames, in
    // one: the tasks this runs under count their turns)
    s32 soonest = -1;
    for (s32 d = 1; !unknown && d <= 90 && soonest < 0; d++)
    {
        if (!hit(plan(d), plan(d).horizon, false, nullptr))
        {
            soonest = d;
        }
    }
    if (!crouched && abe.Settled())
    {
        // (stood, while nothing comes by him till then; else down, where that is safe for as long as getting down takes)
        const Plan still = plan(soonest > 0 ? soonest : 40);
        const bool danger = unknown || hit(still, still.hold + 2, true, nullptr);
        if (!facing && !unknown && !hit(plan(0), 14, true, nullptr))
        {
            step = TaskStep::Do(Prim::Face(first.mLeft));
            return true;
        }
        // (not at the end of a ledge, where down is the way down the hoist there: paramonia_temple path 3, at 2538,688 over
        // the mine of 2527, "down" hung him from the ledge and then let him go onto the mine)
        bool hoist = false;
        for (s32 k = from.mFirstEdge; k < from.mFirstEdge + from.mEdgeCount; k++)
        {
            hoist = hoist || nav.Edges()[k].mKind == EdgeKind::eHoistDown;
        }
        if (danger && !hoist)
        {
            step = TaskStep::Do(Prim::Press(Btn::eDown));
            return true;
        }
        // (there, a cell back from the edge the way he came, where he can get down; at 2538,688 he stood waiting and the
        // bat had him)
        if (danger && hoist)
        {
            const s32 backCell = nav.NodeAt(from.mX - dir * NavGraph::GridStep(from.mHalf), from.mY, from.mHalf, 10);
            if (backCell >= 0 && nav.Nodes()[backCell].mLine == from.mLine)
            {
                step = TaskStep::Do(Prim::MoveTo(nav.Nodes()[backCell].mX, Gait::eWalk));
                return true;
            }
        }
    }
    if (soonest > 0)
    {
        why += ": clear in " + std::to_string(soonest);
    }
    step = TaskStep::Do(Prim::Wait(soonest > 1 ? soonest - 1 : 1));
    return true;
}

// Under flying mines: the step is timed by what the mines do.
std::optional<TaskStep> GoToTask::TimeTheStepForFlyingMines(Going& going)
{
    Bot& bot = going.mBot;
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    std::size_t& sweepStop = going.mSweepStop;
    std::size_t& sweepRoll = going.mSweepRoll;

    // (the run on from the top of the hoist, as BombStep timed it: not timed again at a walk)
    going.mHoistRun = mHoistRun && sweepRoll > 0;
    const bool& hoistRun = going.mHoistRun;
    mHoistRun = mHoistRun && mRollTo >= 0;
    if (bot.GetBombCycle().Any() && !hoistRun)
    {
        TaskStep step;
        if (BombStep(bot, cur, path, sweepStop, sweepRoll, step))
        {
            return step;
        }
    }
    return std::nullopt;
}

// Takes the first edge of the way as the one to walk now (fills the first edge).
std::optional<TaskStep> GoToTask::TakeTheFirstEdgeOfTheWay(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;

    going.mFirst = &nav.Edges()[path[0]];
    mLastFrom = cur;
    bot.SetCurrentEdge(path[0]);
    return std::nullopt;
}

// AE: not onto the screen of a sleeping Slig with a wired follower: wired, it runs, and the noise wakes the Slig.
std::optional<TaskStep> GoToTask::KeepAWiredFollowerAwayFromASleepingSlig(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // (AE, saving them: nor with a wired follower onto the screen of a sleeping Slig: wired it runs, and a run makes a noise that wakes it within
    // 6 cells. The Mines' path 1, the Slig of 4312, #21004 still wired at 4462. Failed here, before the edge of the screen: not found out by dying.)
    if (bot.IsAe() && WiredFollowerPastASleeper(bot.GetWorld(), bot.SavesMudokons(), nav.CameraOf(nav.Nodes()[cur].mX, nav.Nodes()[cur].mY - 5),
                                                nav.CameraOf(nav.Nodes()[first.mTo].mX, nav.Nodes()[first.mTo].mY - 5), nav))
    {
        return TaskStep::Failed("a wired Mudokon follows him onto the screen of a sleeping Slig");
    }
    // (AO: not onto the screen of Slig spawners while the alarm of a claw that lets them out is on: they are made as he comes,
    // after him at once. Held on the cell before that screen till it has ended, the walk there at a sneak. Domain::AlarmLetsOut)
    {
        TaskStep held;
        if (AlarmHold(bot, nav, cur, path, held))
        {
            return held;
        }
    }
    return std::nullopt;
}

// Writes down in the log where a Scrab that is after him is (gives no step).
std::optional<TaskStep> GoToTask::SayWhereTheScrabAfterHimIs(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    const NavEdge& first = *going.mFirst;

    // (where a Scrab that is after him is, for the log)
    if (!mChaseLogged)
    {
        const NavNode& from = nav.Nodes()[cur];
        std::string where;
        for (const ScrabAt& scrab : bot.GetWorld().mScrabs)
        {
            if (!scrab.mPossessed && scrab.mHalf == from.mHalf && std::abs(scrab.mY - from.mY) <= (first.mKind == EdgeKind::eWell ? 400 : 30) && std::abs(scrab.mX - from.mX) < 700)
            {
                where += " " + std::to_string(scrab.mX) + "," + std::to_string(scrab.mY) + " (doing " + std::to_string(scrab.mMotion) + (scrab.mFacesLeft ? ", faces left)" : ", faces right)");
            }
        }
        if (!where.empty())
        {
            mChaseLogged = true;
            bot.Log("a Scrab loose on this floor, at" + where + ", next a " + EdgeKindName(first.mKind));
        }
    }
    return std::nullopt;
}

// The roll or run that was worked out before.
std::optional<TaskStep> GoToTask::RollOrRunAsWorkedOut(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    std::vector<s32>& path = going.mPath;
    std::size_t& sweepRoll = going.mSweepRoll;

    if (sweepRoll > 0)
    {
        const bool run = mRunOn;
        mRunOn = false;
        return TaskStep::Do(Prim::MoveTo(nav.Nodes()[nav.Edges()[path[sweepRoll - 1]].mTo].mX, run ? Gait::eRun : Gait::eRoll));
    }
    return std::nullopt;
}

// AO: over a foot switch whose rock falls on the way on: go to the cell past the switch and stop there.
std::optional<TaskStep> GoToTask::StopPastTheFootSwitchWhoseRockFalls(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // AO: over a foot switch whose rock comes down on the way on (World::mAoPlates, the dropper of its switch ahead of it
    // the way he goes, within 220): to the cell past the switch and no further, so that the wait for a thing that falls
    // times the rest once it is set going. Walked on in one, the rock of 2503 had him at 2513 after the switch of 2589 that
    // he had led a Paramite over (paramonia_temple path 5, Domain's PlateLures).
    // (and there until the rock is down: the switch is under him by then, and it falls some 30 frames after. Measured, a stop
    // asked for at the cell past it slid him on into the rock's way at 2538, and a walk on at once was under it at 2513.)
    if (mPlateStopX != 0)
    {
        if (abe.mFrame - mPlateStopFrame < 100 && std::abs(abe.mX - mPlateStopX) <= 2 * NavGraph::GridStep(abe.mHalfScale))
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        if (abe.mFrame - mPlateStopFrame >= 100)
        {
            mPlateStopX = 0;
        }
    }
    if (!bot.IsAe() && abe.mOnGround && abe.Settled())
    {
        const s32 dir = first.mLeft ? -1 : 1;
        const s32 cell = NavGraph::GridStep(abe.mHalfScale);
        std::size_t k = 0;
        while (k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eWalk && nav.Edges()[path[k]].mLeft == first.mLeft)
        {
            k++;
        }
        const s32 endX = k > 0 ? nav.Nodes()[nav.Edges()[path[k - 1]].mTo].mX : abe.mX;
        for (const Entity& plate : bot.GetWorld().mAoPlates)
        {
            const s32 px = plate.CentreX();
            if (plate.mInputs[0] != 1 || plate.mSwitch <= 1 || plate.mHalf != abe.mHalfScale || std::abs(plate.mY2 - abe.mY) > 30 || (px - abe.mX) * dir <= 0 ||
                (endX - px) * dir <= cell)
            {
                continue;
            }
            bool rock = false;
            for (const Entity& drop : bot.GetWorld().mEntities)
            {
                const s32 ahead = (drop.CentreX() - px) * dir;
                rock = rock || (drop.mKind == EntityKind::eDropper && !drop.mGone && drop.mSwitch == plate.mSwitch && drop.mHalf == plate.mHalf && ahead >= 0 && ahead <= 220 &&
                                (drop.CentreX() - endX) * dir <= 30);
            }
            // (onto the switch itself: a walk's stop slides him on a cell)
            const s32 stop = rock ? nav.NodeAt(px, abe.mY, abe.mHalfScale, 12) : -1;
            if (stop >= 0 && stop != cur && (nav.Nodes()[stop].mX - abe.mX) * dir > 0)
            {
                bot.Log("over the foot switch at " + std::to_string(px) + " that drops a rock on the way on: onto it, and a wait there for the rock");
                mPlateStopX = nav.Nodes()[stop].mX;
                mPlateStopFrame = abe.mFrame;
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[stop].mX, Gait::eWalk));
            }
        }
    }
    return std::nullopt;
}

// AO: swinging balls and bats about the next step: hold back, crouched if need be, until it is clear.
std::optional<TaskStep> GoToTask::WaitForSwingingBallsAndBats(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    const NavEdge& first = *going.mFirst;

    // AO: swinging balls and bats about the next step: held back, crouched if need be, until it is clear (AoSwingHold).
    // paramonia_temple paths 3 and 7.
    if (!bot.IsAe() && mSwingWaits < 3000)
    {
        std::string why;
        bool clearUp = false;
        TaskStep hold;
        const bool held = AoSwingHold(bot, nav, first, cur, why, clearUp, hold);
        mSwingDuck = held && !clearUp;
        if (held)
        {
            if (mSwingWaits++ % 300 == 0)
            {
                bot.Log("holding back at " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + " before the " + EdgeKindName(first.mKind) + " to " +
                        std::to_string(nav.Nodes()[first.mTo].mX) + ": " + why);
            }
            mSteps--;
            return hold;
        }
    }
    return std::nullopt;
}

// AO: no roll out towards a Slig in the background that faces him or is turning.
std::optional<TaskStep> GoToTask::DoNotRollTowardsABackgroundSligThatFacesHim(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    const NavEdge& first = *going.mFirst;

    // (AO: he doesn't roll out towards a Slig in the background that faces him or is turning, or to nearer than a
    // cell and a half behind one: see the walk below)
    if (first.mKind == EdgeKind::eRoll && !bot.IsAe())
    {
        const NavNode& here = nav.Nodes()[cur];
        const s32 way = first.mLeft ? -1 : 1;
        for (const SligAt& slig : bot.GetWorld().Threats())
        {
            // (one that shoots into the foreground is ZCrossing's alone)
            if (slig.mZShoot || slig.mPossessed || slig.mAsleep || slig.mHalf == here.mHalf || nav.CameraOf(slig.mX, slig.mY - 5) != nav.CameraOf(here.mX, here.mY - 5) || (slig.mX - here.mX) * way <= 0)
            {
                continue;
            }
            const bool facesHim = slig.mMotion == 5 || slig.mFacingLeft == (here.mX < slig.mX);
            if (facesHim || (nav.Nodes()[first.mTo].mX - (slig.mX - way * 40)) * way > 0)
            {
                return TaskStep::Do(Prim::Wait(3));
            }
        }
    }
    return std::nullopt;
}

// AE: in the open on a floor Sligs walk: go to the next shadow on the way and no further.
std::optional<TaskStep> GoToTask::WalkInTheOpenOnlyToTheNextShadow(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // Out of a shadow on a floor Sligs walk under a security orb to a hoist beside it and up: only while every Slig of
    // that floor on the screen walks away from him, the nearest forty off or more. (FeeCo's Executive Offices, the
    // screen of the gate: from the shadow of 1853..1963 to the hoist at 1962 and up onto the small platform. Gone
    // up as they stood at 1912, 75 off, he was shot off the hoist.)
    // Along such a floor from out in the open: to the next shadow on the way and no further, to be timed out of
    // it again as above. (Zulag 9's sixth level: drunk at the Brew machine at 687, then on left past the shadow at
    // 662 into the Slig's sight.)
    if (nav.Input().mIsAe && !bot.GetWorld().mInvisible && !nav.Nodes()[cur].mHidden && !nav.Nodes()[cur].mHiddenStill && first.mKind == EdgeKind::eWalk && mShadowWaits < 2000)
    {
        const NavNode& here = nav.Nodes()[cur];
        const s32 cam = nav.CameraOf(here.mX, here.mY - 5);
        bool orb = false;
        for (const Entity& o : bot.GetWorld().mEntities)
        {
            orb = orb || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == cam);
        }
        bool slig = false;
        for (const SligAt& s : bot.GetWorld().mSligs)
        {
            slig = slig || (!s.mAsleep && !s.mPossessed && s.mHalf == here.mHalf && std::abs(s.mY - here.mY) <= 10 && nav.CameraOf(s.mX, s.mY - 5) == cam);
        }
        // (AE, saving Mudokons: under no orb as well, the Sligs shoot all the same. FeeCo's path 1, Secret 18: the
        // shadows of 2587..2637 and 2737 are on the screen with no orb.)
        orb = orb || bot.SavesMudokons();
        // (AE, saving them, the Brewery's path 15, Secret 27: to the first cell of the shadow where all of him is in it, where
        // he is timed out of it again (FloorLegSeen): stopped at its last, at 887 and 1262, its edge, he was shot at 1262, s27/r4)
        const bool secret27 = bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && abe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && nav.Input().mPath == 15;
        for (std::size_t k = 0; orb && slig && k + 1 < path.size(); k++)
        {
            const NavEdge& in = nav.Edges()[path[k]];
            const NavNode& stop = nav.Nodes()[in.mTo];
            const NavNode& after = nav.Nodes()[nav.Edges()[path[k + 1]].mTo];
            if (in.mKind != EdgeKind::eWalk || stop.mLine != here.mLine)
            {
                break;
            }
            if (secret27 ? stop.mHidden : (stop.mHidden || stop.mHiddenStill) && !after.mHidden && !after.mHiddenStill)
            {
                return TaskStep::Do(Prim::MoveTo(stop.mX, Gait::eSneak));
            }
        }
    }
    return std::nullopt;
}

// AE: off a floor onto one with Sligs that turn on timers: only when each has its back to him.
std::optional<TaskStep> GoToTask::LeaveTheFloorWhenTheTimerSligsLookAway(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // (AE, saving them all: off a floor by a hop or a fall onto one with Sligs about that turn where they stand by their
    // timers: only when each of them has its back to him for the frames it would see him on the way to the next shadow or
    // well, by TimedSligsClear. Stood below to wait. Not up a hoist: that is waited for hung from its ledge, where the window
    // is shorter than from the floor. Zulag 4's hop from 2102,309 and the fall to 2141,380 under the Sligs of 2206.)
    // (and when that never comes, in 4000 frames: the step fails, and is tried again from further back, not gone blind)
    if (bot.IsAe() && bot.SavesMudokons() && (first.mKind == EdgeKind::eHop || first.mKind == EdgeKind::eFall) && !mHurry && abe.Settled() && abe.mOnGround)
    {
        std::string why;
        if (!TimedSligsClear(bot.GetWorld(), nav, cur, path, why))
        {
            if (mTimedWaits >= 4000)
            {
                return TaskStep::Failed("the Sligs' backs never came together (" + why + ")");
            }
            if (mTimedWaits++ == 0)
            {
                bot.Log("at " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + ": on when the Sligs that turn where they stand have their backs turned long enough (" + why + ")");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    return std::nullopt;
}

// He would walk back to the cell he just left and then back again: he stands and looks at the way again.
std::optional<TaskStep> GoToTask::StandInsteadOfWalkingBackAndForth(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    const s32& cur = going.mCur;
    const NavEdge& first = *going.mFirst;

    // A walk back to the cell he has just walked from, and then back again: the way from each of two cells starts by
    // going to the other (the first step of a way is costed with more in it than the rest). He stands where he is
    // instead, and the way is looked at again each frame until it goes on from here. FeeCo's Executive Offices: on
    // the ledge at 1962..1987,1420 over the Sligs, to and fro between the hop from 1962 and the hop from 1987 for
    // 18,000 frames.
    if (first.mKind == EdgeKind::eWalk && mWalkedFrom == first.mTo && mWalkedTo == cur && static_cast<s32>(abe.mFrame) - mWalkedAt < 120)
    {
        if (++mToAndFro >= 2 && mToAndFroWaits < 6000)
        {
            mToAndFroWaits++;
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    if (first.mKind == EdgeKind::eWalk && !(mWalkedFrom == cur && mWalkedTo == first.mTo))
    {
        mWalkedFrom = cur;
        mWalkedTo = first.mTo;
        mWalkedAt = static_cast<s32>(abe.mFrame);
    }
    return std::nullopt;
}

} // namespace BotAe
