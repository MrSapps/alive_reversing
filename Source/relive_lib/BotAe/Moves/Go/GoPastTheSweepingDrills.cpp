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

// A drill sweeps cells ahead: go up to the last cell it does not reach, then on when all the way through fits in
// before it is back.
std::optional<TaskStep> GoToTask::GoPastTheSweepingDrills(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    std::size_t& sweepStop = going.mSweepStop;
    bool& sweepWalk = going.mSweepWalk;
    std::size_t& sweepRoll = going.mSweepRoll;
    const bool& wasDucked = going.mWasDucked;
    bool& rollingOn = going.mRollingOn;

    if (!rollingOn)
    {
        const World& world = bot.GetWorld();
        // (AO: as far on as a run goes, which crosses screens: from 2463 on the Rupture Farms return's path 18 a run to the
        // door of 8682 went on under the meat saw of 6471, 160 cells on)
        const std::size_t look = nav.Input().mIsAe ? 40 : 400;
        std::size_t in = 0;
        while (in < path.size() && in < look && !SweepOver(nav, world, nav.Edges()[path[in]].mTo))
        {
            in++;
        }
        const Entity* drill = SweepOver(nav, world, cur);
        const bool inside = drill != nullptr;
        const bool ahead = in < path.size() && in < look;
        // Clear for him, and leading, for the ones that follow him too: on foot along the same way, as far behind
        // as they are (a walk of 9 frames a cell). The final Zulag: "Bring the Mudokon with you back to the left.
        // Run under the drills"; timed for him alone, the one behind him was drilled at 1703,1500.
        s32 followLag = -1;
        for (const Entity& e : mLeading ? world.mEntities : NoneOf<Entity>())
        {
            if (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && e.mHalf == abe.mHalfScale && std::abs(e.mLiveY - abe.mY) <= 30)
            {
                followLag = std::max(followLag, std::abs(e.mLiveX - abe.mX) * 9 / NavGraph::GridStep(abe.mHalfScale) + 6);
            }
        }
        const auto clear = [&](std::size_t edges, bool rolled)
        {
            return SweepsClear(nav, world, path, edges, bot.SweepLate(), rolled, false, mDwell) && (followLag < 0 || SweepsClear(nav, world, path, edges, bot.SweepLate() + followLag, false));
        };
        // (AO, saving them, leading: the drill's moment is timed from him standing, not from the middle of the hello below)
        if (followLag >= 0 && !nav.Input().mIsAe && bot.SavesMudokons() && mSweepHelloAt >= 0 && static_cast<s32>(abe.mFrame) - mSweepHelloAt < 40 && !abe.Settled())
        {
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        // (AE, saving them: on under a row of drills begun a cell or more at a time, from each stop crouched; dropped once past)
        if (mLaneHop && (inside || ahead) && followLag < 0)
        {
            TaskStep hop = TaskStep::Done();
            if (LaneHop(bot, path, hop))
            {
                return hop;
            }
            bot.Log("(under the row of drills a cell or more at a time: no way on from here in sight)");
        }
        mLaneHop = mLaneHop && (inside || ahead) && followLag < 0;
        // (cells a drill reaches that stands still as its switch is: a cell at a time, so that it is looked at again
        // when it has been set going. The Executive Office of Bonewerkz: the drills of the last platform are set
        // going by his coming up onto it, a few frames on; the walk to the well under one of them was begun as
        // one move before they ran, and went on into it.)
        if (nav.Input().mIsAe && !inside && !ahead)
        {
            for (std::size_t i = 0; i < path.size() && i < 12; i++)
            {
                const NavNode& n = nav.Nodes()[nav.Edges()[path[i]].mTo];
                if (DormantDrillOver(world, n.mX, n.mY, n.mHalf))
                {
                    sweepStop = std::min(sweepStop, std::max<std::size_t>(1, i));
                    break;
                }
            }
        }
        // (AE, saving them: a leg under a sweep that begins after a run is a run into a roll: stood where he is, not walked to the
        // cell before it and crouched there, which is some 60 frames more. Mudanchee's Secret 13, from 787 under the four drills of
        // 875..975 to 1012: "run into a roll under the four drills". It is timed as a roll from now, a roll being as quick as a run.)
        // The edges from `from` on, all flat walks the same way, with at least two cells before the first swept one: the count of edges
        // to roll through (to the first cell past the last swept one), else 0
        const auto runRollStretch = [&](std::size_t from) -> std::size_t
        {
            if (from >= path.size() || in < from + 2 || !bot.IsAe() || !bot.SavesMudokons() || !(bot.TimedRunOn() || bot.RecentlyChased()) || followLag >= 0 || abe.mHalfScale)
            {
                return 0;
            }
            std::size_t last = in;
            while (last + 1 < path.size() && last + 1 < 40 && SweepOver(nav, world, nav.Edges()[path[last + 1]].mTo))
            {
                last++;
            }
            std::size_t end = std::min(last + 2, path.size());
            // (the roll ends on the cell where the next edge begins, a hoist there: not a cell short of it and walked on, 25 frames. The hand
            // run of Mudanchee's Secret 13: rolled from 862, up at 1012 straight out of it.)
            while (end < path.size() && nav.Edges()[path[end]].mKind == EdgeKind::eWalk && nav.Edges()[path[end]].mLeft == nav.Edges()[path[from]].mLeft &&
                   (end + 1 == path.size() || nav.Edges()[path[end + 1]].mKind == EdgeKind::eHoistUp) && end < last + 3)
            {
                end++;
            }
            for (std::size_t k = from; k < end; k++)
            {
                const NavEdge& e = nav.Edges()[path[k]];
                if (e.mKind != EdgeKind::eWalk || e.mLeft != nav.Edges()[path[from]].mLeft || nav.Nodes()[e.mTo].mY != nav.Nodes()[nav.Edges()[path[from]].mFrom].mY)
                {
                    return 0;
                }
            }
            return end - from >= in - from + 1 ? end - from : 0;
        };
        if (ahead && !inside && abe.mOnGround && mSweepWait < 600 && !(abe.Settled() && abe.mMove == Move::eIdle) && abe.mMove != Move::eRun && abe.mMove != Move::eWalk && abe.mMove != Move::eRoll && runRollStretch(0) > 0)
        {
            // (still landing or turning: till he is at rest, where the run begins)
            mSweepWait++;
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (ahead && !inside && abe.mOnGround && abe.Settled() && abe.mMove == Move::eIdle && mSweepWait < 600)
        {
            const std::size_t count = runRollStretch(0);
            if (count > 0)
            {
                // (the run held from standing turns him as it starts, some 5 frames: the hand run's m=2 to m=61 to the run)
                // (and the frame the press takes to reach the game: from the press at 166029 he is at 793 on the next frame, 812 on the third)
                const s32 endXRun = nav.Nodes()[nav.Edges()[path[count - 1]].mTo].mX;
                const s32 rollWayRun = nav.Edges()[path[0]].mLeft ? -1 : 1;
                const s32 cellRun = NavGraph::GridStep(nav.Nodes()[cur].mHalf);
                const s32 late = bot.SweepLate() + (abe.mFacingLeft != nav.Edges()[path[0]].mLeft ? 5 : 0) + 1;
                // (the edges run on his feet before the roll is pressed, 1.5 cells before the cell it is to have begun by)
                const s32 rollNear = GoToTask::RollBy(endXRun, rollWayRun, cellRun) - rollWayRun * (3 * cellRun / 2);
                std::size_t upright = 0;
                while (upright < count && (nav.Nodes()[nav.Edges()[path[upright]].mTo].mX - rollNear) * rollWayRun < 0)
                {
                    upright++;
                }
                if (SweepsClear(nav, world, path, count, late - 1, true, false, 0, upright, 3) && SweepsClear(nav, world, path, count, late, true, false, 0, upright, 3) &&
                    SweepsClear(nav, world, path, count, late + 1, true, false, 0, upright, 3))
                {
                    bot.Log("a run into a roll under the sweeps from " + std::to_string(nav.Nodes()[cur].mX) + " to " + std::to_string(nav.Nodes()[nav.Edges()[path[count - 1]].mTo].mX));
                    bot.SweepBegun();
                    mSweepWait = 0;
                    mSweepSaid = false;
                    // (a roll goes five cells, 125 px: the run goes on until that many are left to the end of it, from 887 to 1012 in the hand
                    // run, not from 837 and a roll of seven. The roll is pressed 1.5 cells before the cell it is to have begun by (Pilot).)
                    const s32 endX = nav.Nodes()[nav.Edges()[path[count - 1]].mTo].mX;
                    const s32 rollWay = nav.Edges()[path[0]].mLeft ? -1 : 1;
                    const s32 cell = NavGraph::GridStep(nav.Nodes()[cur].mHalf);
                    Prim roll = Prim::RunRoll(GoToTask::RollBy(endX, rollWay, cell), endX);
                    roll.mFaceLeft = nav.Edges()[path[0]].mLeft;
                    mLastEdge = path[count - 1];
                    return TaskStep::Do(roll);
                }
                // (not yet: waited for where he stands, the moment looked for again each frame)
                mSweepWait++;
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        // (and the way there that ends in a drop is stopped at its landing, where that run begins: the hand run turned and ran from there)
        if (ahead && !inside)
        {
            for (std::size_t k = 0; k < in && k < path.size(); k++)
            {
                if (nav.Edges()[path[k]].mKind == EdgeKind::eFall && runRollStretch(k + 1) > 0)
                {
                    sweepStop = std::min(sweepStop, k + 1);
                    break;
                }
            }
        }
        if (ahead && in > 0 && !inside)
        {
            sweepStop = std::min(sweepStop, in);
        }
        else if (inside || ahead)
        {
            std::size_t out = 0;
            while (out < path.size() && SweepOver(nav, world, nav.Edges()[path[out]].mTo))
            {
                out++;
            }
            // (leading, drills a cell or two apart are one stretch: stopped between them, the one behind him stops a
            // cell back, in the reach of the drill he has just come by. The final Zulag's three at 1650..1774,1500:
            // he waited at 1737, the Mudokon at 1762 under the drill of 1750.)
            for (std::size_t k = out, gap = 0; followLag >= 0 && k < path.size() && k < 40 && gap <= 2; k++)
            {
                if (SweepOver(nav, world, nav.Edges()[path[k]].mTo))
                {
                    out = k + 1;
                    gap = 0;
                }
                else
                {
                    gap++;
                }
            }
            drill = drill ? drill : SweepOver(nav, world, nav.Edges()[path[0]].mTo);
            const std::size_t count = std::min(out + 1, path.size());
            // (and the walk stops short of the next drill along the way, which is timed on its own from there.
            // Zulag 7's first screen, two drills side by side: timed under the first at 550, he walked on into the
            // second at 625 at the bottom of its stroke.)
            {
                std::size_t next = out + 1;
                while (next < path.size() && next < 40 && !SweepOver(nav, world, nav.Edges()[path[next]].mTo))
                {
                    next++;
                }
                if (next < path.size() && next < 40)
                {
                    sweepStop = std::min(sweepStop, next);
                }
            }
            sweepWalk = true;
            // Its lever, if that can be got to without going past it: no timing needed then
            const Entity* lever = !inside && mStops < 2 && bot.MayStopSweep() ? StopFor(bot, *drill, cur) : nullptr;
            if (lever)
            {
                mStops++;
                bot.StoppingSweep();
                bot.Log("stopping Drill#" + std::to_string(drill->mId) + " with " + std::string(EntityKindName(lever->mKind)) + "#" + std::to_string(lever->mId) + " first");
                mStop = std::make_unique<UseTask>(lever->mId, drill->mInputs[1] ? 1 : 0);
                return Next(bot, "");
            }
            // Leading through them on foot: run, with the ones following running after him, when that is clear for
            // all (a walk is too slow for them and him both: the final Zulag, "Run under the drills").
            // (and alone as well: a walk is twice as long under each one. Brewery's path 10, walked from 2437 under the
            // drill of 2350..2373 that strokes down to the floor: down on him at 2375, 28 times.)
            // (AE, saving them, in FeeCo: leading, from under a drill too. The lobby's Secret 26: the way to the portal stops
            // him at 1787 under the slow drill there, which stands up out of the way, before the fast one of 1762; from
            // there it was never tried and he waited till the Mudokon wandered off, 600 frames.)
            const bool feecoLead = followLag >= 0 && bot.IsAe() && bot.SavesMudokons() && world.mFeeco;
            // (and under a fast one, one at a time: the lobby's Secret 26, the drill of 1762 (18 a frame, a stroke every 22
            // frames). Measured from 1812,460 leading three: they set off after his run 6 to 12 frames apart, and from every
            // start one of the three was drilled; told to wait and left with him till they don't listen (540 frames, Mudokon
            // Brain_4), the hello is heard by the nearest only and the one that follows runs after him alone.)
            const SweepAt* fast = world.SweepOf(drill->mId);
            if ((feecoLead || mDrillSplit > 0) && bot.IsAe() && bot.SavesMudokons() && world.mFeeco && mDrillSplit < 5 && fast && fast->mSpeed >= 16 * 256 && abe.Settled() && abe.mMove == Move::eIdle)
            {
                TaskStep split = TaskStep::Done();
                if (DrillSplitStep(bot, "under a fast drill", split))
                {
                    return split;
                }
            }
            if ((!inside || feecoLead) && world.SweepOf(drill->mId))
            {
                std::size_t foot = 0;
                while (foot < count && foot < path.size() && nav.Edges()[path[foot]].mKind == EdgeKind::eWalk && nav.Edges()[path[foot]].mLeft == nav.Edges()[path[0]].mLeft)
                {
                    foot++;
                }
                const s32 runLag = (followLag - 6) * 4 / 9;
                // (AE, saving them, leading: under two cells of drills as well. FeeCo's lobby, Secret 26: the fast drill
                // of 1762 (18 a frame, no pause) between him and the portal of 1562: "lead them RUNNING past the drill ...
                // run just after the drill hits the ground". Waited for a walk to fit, the Mudokons were drilled.)
                // (AO, saving them, leading: so is a meat saw one cell wide, "Run through the grinder when it's at the top". The
                // Rupture Farms return's path 18: the saw of 6667..6693 rests some 3 to 25 frames between strokes; a walk with
                // #7012 a cell behind him never fitted, and he waited 1000 frames at 6709 till "the drill leaves no time".)
                const bool aoLead = followLag >= 0 && !nav.Input().mIsAe && bot.SavesMudokons();
                const std::size_t runMin = feecoLead || aoLead ? 2 : 3;
                // (timed from standing: up from a crouch first, which takes 9 frames the timing has no room for)
                if (followLag >= 0 && foot >= count && count >= runMin && abe.mMove == Move::eCrouch)
                {
                    mSteps--;
                    return TaskStep::Do(Prim::Press(Btn::eUp));
                }
                // (they keep his pace a few frames behind: measured there, they set off 6 frames after him and run as
                // long as he does. His run is aimed three cells past the drills: near where it is aimed it slows to a
                // walk, and so do they, under the drills.)
                // (FeeCo, leading one under the fast one: on its way up, half way. Measured, run left from 1787,460 with the one following
                // at 1837 (where it stops behind him): he lived set off from the frame it is down through its way up to its first
                // frame back down, and died set off with it on its way down; the one following lived only set off with it from
                // half way up (offset 105) to its first frame down. v110 went as it left the floor: he lived, it was drilled. From
                // 1812 leading three, he and the first one after him lived set off from 2 frames before it is down to 6 after.
                // SweepsClear's margins never found a moment in 600 frames, and he rolled under it alone.)
                const bool atFloor = feecoLead && fast && fast->mSpeed >= 16 * 256 && fast->mPhase == 2 && fast->mOffset >= 110 * 256 && fast->mOffset <= 175 * 256;
                if (foot >= count && count >= runMin && abe.mMove == Move::eIdle &&
                    (atFloor || (!(feecoLead && fast && fast->mSpeed >= 16 * 256) && SweepsClear(nav, world, path, count, bot.SweepLate(), false, true) &&
                                 (followLag < 0 || SweepsClear(nav, world, path, count, bot.SweepLate() + runLag + 6, false, true)))))
                {
                    std::size_t end = std::min(path.size() - 1, count);
                    for (std::size_t more = 0; more < 3 && end + 1 < path.size() && nav.Edges()[path[end + 1]].mKind == EdgeKind::eWalk && nav.Edges()[path[end + 1]].mLeft == nav.Edges()[path[0]].mLeft; more++)
                    {
                        end++;
                    }
                    bot.Log(std::string(followLag >= 0 ? "leading under the drills" : "under the drills") + ": across at a run to " + std::to_string(nav.Nodes()[nav.Edges()[path[end]].mTo].mX));
                    bot.SweepBegun();
                    mSweepWait = 0;
                    mSweepSaid = false;
                    Prim go = Prim::MoveTo(nav.Nodes()[nav.Edges()[path[end]].mTo].mX, Gait::eRun);
                    go.mKeen = true;
                    return TaskStep::Do(go);
                }
            }
            if (!world.SweepOf(drill->mId))
            {
                // Not about until its screen is: a cell at a time till it shows. Not by a way he can't stop on
                // (a hoist, a drop, a jump, a teleporter): that is taken into its stroke wherever that is when it
                // shows. Kept off once, for any other way there is. (Zulag 10: up from 2437,1400 to the floor of
                // 2276..2476, where the drill along the floor showed as he came up, at the cell beside him.)
                const EdgeKind kind = nav.Edges()[path[0]].mKind;
                // (AE, saving them: but up a hoist onto the screen of a slow drill along its floor, at 2 a frame or less:
                // the game makes it anew as its screen comes up, at the start of its stroke (Drill::VScreenChanged kills it
                // with the screen), and he is up long before it is round. Bonewerkz' path 4, the hoist of 662,1140 to the
                // floor of drill #3012 (500..650, 1 a frame): measured, it reached 662 176 frames after he hung there. Kept
                // off, the way to Secret 25 was given up, set out on four times for each Mudokon.)
                const bool freshSlow = nav.Input().mIsAe && bot.SavesMudokons() && kind == EdgeKind::eHoistUp && drill->mInputs[3] <= 2 &&
                                       drill->mX2 - drill->mX1 > drill->mY2 - drill->mY1 && nav.CameraOf(drill->mX1, drill->mY2 - 5) != nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5);
                if (!inside && !freshSlow && kind != EdgeKind::eWalk && kind != EdgeKind::eRoll && bot.BanBlindDrill(path[0]))
                {
                    return TaskStep::Failed("a drill not about yet reaches where the way lands");
                }
                sweepStop = 1;
            }
            else if (!clear(count, false))
            {
                // Where its stroke is too short to walk under at any time, a roll may fit: it is quicker and
                // lower. Tried once walking has had its chance.
                // (so is a stretch that starts with a roll: on rolling through what could be walked)
                std::size_t lead = 0;
                while (lead < count && lead < path.size())
                {
                    const NavEdge& e = nav.Edges()[path[lead]];
                    if ((e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRoll) || e.mLeft != nav.Edges()[path[0]].mLeft || nav.Nodes()[e.mTo].mHazard)
                    {
                        break;
                    }
                    lead++;
                }
                // (or the cells of it on foot that come first, rolled behind the drill, with the rest of the way
                // on as it goes: the final Zulag, "Follow the middle drill to the right and run as soon as you hit
                // the ground", the floor of 350..575,380 swept by the drill of 449..625 and off its end to 460.
                // Walked, he is never down before it comes back.)
                // (walked, not once clear in the next 160 frames whenever begun: no use waiting for that, the roll at
                // once. The final Zulag's middle drill at 449..647,340: three of its strokes waited out for a walk that
                // never came, before the roll that follows it went.)
                // (not leading: the ones following can't roll, and they go at a run with him, above)
                if (mSweepWait == 0)
                {
                    mWalkHopeless = followLag < 0;
                    for (s32 t = 2; t <= 160 && mWalkHopeless; t += 2)
                    {
                        mWalkHopeless = !SweepsClear(nav, world, path, count, bot.SweepLate() + t, false);
                    }
                }
                const bool walked = lead >= 1 && (lead + 1 >= std::min(count, path.size()) || mSweepWait >= 140 || mWalkHopeless);
                const bool mustRoll = nav.Edges()[path[0]].mKind == EdgeKind::eRoll && lead > 1;
                // (not leading: down for a roll and up again for the run at a run with them, each time round, he
                // looked for that moment once every 23 frames, and the final Zulag's drills of 1650..1774,1500 have
                // one some 20 frames long every 240)
                if (walked && !inside && followLag < 0 && (wasDucked || mustRoll || mSweepWait >= 70 || mWalkHopeless))
                {
                    mSweepDuck = true;
                    // (turned the way of the roll first, standing: turned crouched it takes 12 frames the timing has
                    // no room for, and he came to the drill's floor at the final Zulag's door that much late)
                    const bool rollLeft = nav.Edges()[path[0]].mLeft;
                    if (abe.mFacingLeft != rollLeft)
                    {
                        mSweepWait += 2;
                        mSteps--;
                        if (abe.mMove == Move::eCrouch)
                        {
                            return TaskStep::Do(Prim::Press(Btn::eUp));
                        }
                        return abe.Settled() ? TaskStep::Do(Prim::Face(rollLeft)) : TaskStep::Do(Prim::Wait(1));
                    }
                    if (abe.mMove != Move::eCrouch)
                    {
                        mSweepWait += 2;
                        mSteps--;
                        return abe.Settled() ? TaskStep::Do(Prim::Press(Btn::eDown)) : TaskStep::Do(Prim::Wait(1));
                    }
                    // (a row of five or more that no moment was found under in 300 frames: by the frame, RollClear)
                    // (AE, saving them: and a shorter row of drills side by side that stroke one after another, the wave
                    // going his way as fast as he rolls, after a shorter wait: the Mudanchee hub's Secret 13, the four of
                    // 875..975,1240 on 4-frame timers, "roll under the series of bone drills as they rise ahead of you".
                    // SweepsClear's margins found no moment in 1,000 frames there, and the Fleeches came.)
                    const bool rowWave = bot.IsAe() && bot.SavesMudokons() && count >= 4 && count <= 6 && mSweepWait >= 70;
                    const bool byFrame = ((count > 6 && mSweepWait >= 300) || rowWave) && lead + 1 >= count && RollClear(nav, world, path, lead);
                    // (AE, saving them: a row too long to roll under in one, and no moment for that: a cell or more at a time,
                    // crouched between, each roll timed by the frame from where he is (LaneHop). Bonewerkz' Secret 24 after the
                    // rescue: four fast drills (36-frame stroke, in step) between three slow ones (some 119) fill 800..974,980,
                    // and a roll from 787 to 1012 never fits. Guide: "roll your way past them when the opportunity arises. It
                    // will help to stop in each of the slow-moving drill's lanes." Worked out on his trace, rolls of two cells,
                    // stopped in those lanes, get through from every frame begun, timed two frames early or late.)
                    if (bot.IsAe() && bot.SavesMudokons() && !byFrame && count > 6 && lead + 1 >= count && abe.mMove == Move::eCrouch && mSweepWait >= 300 &&
                        !clear(count, true))
                    {
                        TaskStep hop = TaskStep::Done();
                        mLaneWait = 0;
                        if (LaneHop(bot, path, hop))
                        {
                            mLaneHop = true;
                            mSweepWait = 0;
                            mSweepSaid = false;
                            return hop;
                        }
                    }
                    // (AO, saving them: or the roll alone, where what comes after it (a hop over a gap) comes by another drill that
                    // is never out of the way at the same time: rolled under the one and stopped, the rest is timed from there on its
                    // own. Rupture Farms' path 15, Secret Area A: the fast saw of 1347..1373 between 1339 and 1389, then the fall over
                    // the gap to 1439 by the slow saw of 1447..1473; both at once were never clear in 900 frames. "pull the lever then
                    // roll back across the grinder and jump the gap".)
                    // (the roll on along the floor out from under the drill, where the way itself goes on from under it: from 1364
                    // under the saw, the hop to 1439 over the gap)
                    if (!byFrame && !nav.Input().mIsAe && bot.SavesMudokons() && followLag < 0 && lead >= 1 && lead < count && mSweepWait >= 70 && !clear(count, true))
                    {
                        const std::vector<s32> out = RollOutPast(nav, world, path, lead);
                        if (RollAloneClear(0, out.size(), false, !out.empty() && SweepsClear(nav, world, out, out.size(), bot.SweepLate(), true)))
                        {
                            bot.Log("rolling under the drill alone to " + std::to_string(nav.Nodes()[nav.Edges()[out.back()].mTo].mX) + ", the rest timed from there");
                            bot.SweepBegun();
                            mSweepWait = 0;
                            mSweepSaid = false;
                            mRollTo = -1;
                            return TaskStep::Do(Prim::MoveTo(nav.Nodes()[nav.Edges()[out.back()].mTo].mX, Gait::eRoll));
                        }
                    }
                    if (byFrame || clear(count, true))
                    {
                        bot.Log(byFrame ? "rolling through under the row of drills, timed by the frame" : "rolling through under the drill");
                        bot.SweepBegun();
                        mSweepWait = 0;
                        mSweepSaid = false;
                        sweepRoll = lead;
                        // (and on through the cells on foot after what comes between, as the timing had it)
                        mRollTo = -1;
                        mRollOn = 0;
                        for (std::size_t k = lead; k < std::min(count, path.size()); k++)
                        {
                            const EdgeKind kind = nav.Edges()[path[k]].mKind;
                            if (k > lead && (kind == EdgeKind::eWalk || kind == EdgeKind::eRoll))
                            {
                                mRollTo = nav.Edges()[path[k]].mTo;
                            }
                        }
                    }
                }
            }
            if (sweepRoll > 0 || !world.SweepOf(drill->mId))
            {
            }
            else if (!clear(count, false))
            {
                // (where he is may be no better: then on regardless)
                const SweepAt* here = inside ? world.SweepOf(drill->mId) : nullptr;
                const NavNode& n = nav.Nodes()[cur];
                const bool stay = !here || !here->Hits(0, 120, n.mX - 3, n.mY - (n.mHalf ? 30 : 60), n.mX + 3, n.mY);
                // (a row of them takes longer to line up: the brewery's third Zulag has seven side by side, two of
                // them never at rest, and the moment to roll under all of them comes about once in 160 frames by
                // their strokes, but not for sure in 900)
                // (AE, in a run that saves Mudokons: a slow one, once round. Necrum's path 2, Secret 11: the drill of
                // 2087..2110 takes some 1300 frames to come down to the floor and go back up, "Once the way is clear and
                // the drill raised far enough up")
                const SweepAt* slow = nav.Input().mIsAe && bot.SavesMudokons() ? world.SweepOf(drill->mId) : nullptr;
                const s32 most = count > 4 ? 4000 : slow && slow->mSpeed < 128 ? 1600 : 900;
                // (AO, saving them: and not under another one while he waits for this. RuptureFarms' path 15, Secret A: at 1464
                // after the lever of 1489, under the meat saw of 1447..1473, he waited there for the one of 1347..1373 ahead and
                // the one he stood under came down on him, six times. To the nearest cell of his floor none comes down on
                // while he waits (RescueTask::SweepFreeWait), and the way timed again from there.)
                if (stay && mSweepWait < most && !nav.Input().mIsAe && bot.SavesMudokons() && abe.Settled() && abe.mMove == Move::eIdle)
                {
                    const s32 safe = RescueTask::SweepFreeWait(nav, world.mSweeps, cur, nav.Nodes()[nav.Edges()[path.back()].mTo].mX, 120);
                    if (safe >= 0 && safe != cur && std::abs(nav.Nodes()[safe].mX - n.mX) <= 4 * NavGraph::GridStep(n.mHalf))
                    {
                        bot.Log("a drill sweeps the way ahead, and another comes down where he stands: waiting at " + std::to_string(nav.Nodes()[safe].mX) + " instead");
                        mSteps--;
                        return TaskStep::Do(Prim::MoveTo(nav.Nodes()[safe].mX));
                    }
                }
                if (stay && mSweepWait < most)
                {
                    // (AO, saving them, leading: one that follows him and stands by him goes back to its work after 150 frames
                    // stood (Brain_10, sub-state 3, field_1B4_idle_time). A hello heard there is answered, and the answer starts
                    // that count again, with no step taken. The Rupture Farms return's path 18: waited at 6709 for the drill of
                    // 6667..6693, #7012 at 6734 stood 178 frames, stopped following, and was talked to anew from under the drill.)
                    const s32 now = static_cast<s32>(abe.mFrame);
                    if (mSweepHelloAt < 0 || now - mSweepHelloAt > 400)
                    {
                        mSweepHelloAt = now;
                    }
                    if (followLag >= 0 && !nav.Input().mIsAe && bot.SavesMudokons() && now - mSweepHelloAt >= 100 && abe.Settled() && abe.mMove == Move::eIdle)
                    {
                        mSweepHelloAt = now;
                        mSweepWait += 6;
                        mSteps--;
                        return TaskStep::Do(Prim::Press(bot.SpeakHello(), 6));
                    }
                    // (AO, saving them: the roll branch's turn and crouch have added to mSweepWait by now, so say it once here too)
                    const bool say = mSweepWait == 0 || (!mSweepSaid && !nav.Input().mIsAe && nav.Input().mSaves);
                    mSweepSaid = true;
                    if (say)
                    {
                        bot.Log("a drill sweeps the way ahead: waiting for it to be out of the way");
                    }
                    if (const SweepAt* at = say ? world.SweepOf(drill->mId) : nullptr)
                    {
                        bot.Log("drill " + std::to_string(at->mX1) + ".." + std::to_string(at->mX2) + " y " + std::to_string(at->mY1) + ".." + std::to_string(at->mY2) + " phase " + std::to_string(at->mPhase) + " off " + std::to_string(at->mOffset / 256) + " speed " + std::to_string(at->mSpeed) + " pause " + std::to_string(at->mPause) + " edges " + std::to_string(count) + " of " + std::to_string(path.size()) + " to " +
                                std::to_string(nav.Nodes()[nav.Edges()[path.back()].mTo].mX) + " dwell " + std::to_string(mDwell) + " lag " + std::to_string(followLag) + " late " + std::to_string(bot.SweepLate()));
                    }
                    mSweepWait += 2;
                    mSteps--;
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (stay)
                {
                    bot.BanEdge(path[0]);
                    return TaskStep::Failed("the drill leaves no time to get through");
                }
                // (where he is is no better, and he goes on: as far as the way is clear and no further, to wait
                // there for the rest. The Executive Office of Bonewerkz: on the last platform with a drill coming
                // along it behind him and one that comes down over the well at its end; gone on regardless he
                // walked into that one.)
                for (std::size_t k = count; k-- > 1;)
                {
                    if (SweepsClear(nav, world, path, k, bot.SweepLate()))
                    {
                        sweepStop = std::min(sweepStop, k);
                        break;
                    }
                }
            }
            else
            {
                bot.SweepBegun();
            }
            mSweepWait = 0;
            mSweepSaid = false;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
