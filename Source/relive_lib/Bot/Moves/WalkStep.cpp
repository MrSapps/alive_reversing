#include <cmath>
#include "../Actions/TaskBase.hpp"
#include "../Actions/Sligs/ClearSlig.hpp"
#include "GoTo.hpp"
#include "../BeatWay.hpp"
#include "../ZWindow.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include "../ThrowArc.hpp"
#include "../FartFlight.hpp"
#include "../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../Actions/TaskHelpers.hpp"
#include "Go/Walk/Walking.hpp"

namespace Bot {

bool GoToTask::StopSlidesIntoWall(const NavGraph& nav, const NavNode& stopAt, bool left)
{
    const s32 cell = NavGraph::GridStep(stopAt.mHalf);
    return nav.WalledStanding(stopAt.mX, stopAt.mX + (left ? -4 : 4) * cell, stopAt.mY, stopAt.mHalf);
}

bool GoToTask::TurnsFrom(const SligAt& slig, s32 x)
{
    // (5 turns where it stands, and faces the other way when that is done)
    return slig.mMotion == 5 && (x < slig.mX) == slig.mFacingLeft;
}

s32 GoToTask::StopBefore(const NavGraph& nav, const World& world, const std::vector<s32>& path)
{
    const NavEdge& first = nav.Edges()[path[0]];
    for (std::size_t k = 0; k < path.size() && k < 12; k++)
    {
        const NavEdge& e = nav.Edges()[path[k]];
        if (e.mKind != EdgeKind::eWalk || e.mLeft != first.mLeft)
        {
            break;
        }
        if (Domain::TooFastToWalk(nav, world, nav.Nodes()[e.mTo]))
        {
            return k == 0 || Domain::TooFastToWalk(nav, world, nav.Nodes()[e.mFrom]) ? -1 : nav.Nodes()[e.mFrom].mX;
        }
    }
    return -1;
}

bool GoToTask::TurnedBack(s32 node)
{
    if (node < 0 || node == mTurnCell)
    {
        return false;
    }
    mTurnBacks = node == mTurnPrev ? mTurnBacks + 1 : 0;
    mTurnPrev = mTurnCell;
    mTurnCell = node;
    return mTurnBacks >= kTurnBacksMax;
}


TaskStep GoToTask::WalkStep(Bot& bot, const std::string& lastFailed, const Way& way)
{
    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        std::optional<TaskStep> (GoToTask::*mAsk)(Walking&);
    };
    static const Part kParts[] = {
        // HOW (AO): a running jump whose run-up starts on the first cell of a screen: no stop there, at a run and off at its
        // takeoff.
        {"RunStraightFromTheFirstCellOfAScreenIntoARunningJump", &GoToTask::RunStraightFromTheFirstCellOfAScreenIntoARunningJump},
        // HOW (AO): in a hurry, a walk along plain floor the way of a running jump that comes next, its takeoff three cells or
        // more ahead.
        {"RunOnTowardsARunningJumpInAHurry", &GoToTask::RunOnTowardsARunningJumpInAHurry},
        // HOW (AO): the walk's run into a running jump (RunIntoJump), not past a Slig seen on the floor, not into an open bird
        // portal.
        {"RunIntoARunningJumpFromTheWalk", &GoToTask::RunIntoARunningJumpFromTheWalk},
        // HOW (AO): back a cell for a run up to a running jump: the walk to its takeoff and the jump in one, at a run.
        {"WalkBackACellForARunUp", &GoToTask::WalkBackACellForARunUp},
        // HOW (AO), in a hurry: a walk to the foot of a hoist that is climbed next is a running jump.
        {"RunUpToAHoistAsARunningJumpInAHurry", &GoToTask::RunUpToAHoistAsARunningJumpInAHurry},
        // WHERE: as far as the walk goes the same way, and not on through an electric wall others can turn on.
        {"FindHowFarTheWalkGoesTheSameWay", &GoToTask::FindHowFarTheWalkGoesTheSameWay},
        // WHEN: stopped two cells short of an electric wall, looked at again, waited for up to 150 frames.
        {"StopShortOfAnElectricWallOthersTurnOn", &GoToTask::StopShortOfAnElectricWallOthersTurnOn},
        // WHERE: on through the whole of the wall and a cell on in one go, or the stop before it.
        {"GoThroughAnElectricWallInOneGo", &GoToTask::GoThroughAnElectricWallInOneGo},
        // HOW: running jumps with no stop between: straight into them from the run; the lifts waited for (mLiftWaits) are a WHEN
        // inside.
        {"RunStraightThroughRunningJumpsWithNoStop", &GoToTask::RunStraightThroughRunningJumpsWithNoStop},
        // WHERE: with followers no further than three cells; short of the drills the sweep found; or the roll through them.
        {"LimitTheWalkToWhatIsLedAndTheDrills", &GoToTask::LimitTheWalkToWhatIsLedAndTheDrills},
        // WHERE (AO): a step from one screen's floor to the next's that leaves fewer than four cells to where this ends is no
        // place for a run.
        {"StopShortOfAnEdgeThatLeavesNoRoomToStop", &GoToTask::StopShortOfAnEdgeThatLeavesNoRoomToStop},
        // WHERE (AO): the walk's end is moved back so that a stop is not made less than four cells after a screen crossing.
        {"LeaveRoomToStopAfterAScreenCrossing", &GoToTask::LeaveRoomToStopAfterAScreenCrossing},
        // HOW (AE): a Slig that stands guard between him and a hoist three cells on: up it by a running jump.
        {"RunUpAHoistPastAGuardSligInAE", &GoToTask::RunUpAHoistPastAGuardSligInAE},
        // HOW (AE): a Slig that stands guard on this floor between him and a well, its back to him: through it at a run and into
        // the well.
        {"RunPastAGuardSligIntoAWellInAE", &GoToTask::RunPastAGuardSligIntoAWellInAE},
        // HOW: the flags of the walk: sneak, run, hold, the cell he is on.
        {"StartTheGaitFlags", &GoToTask::StartTheGaitFlags},
        // HOW (AO): a Slog awake that an invisible switch ahead sets on him: at a run from here, over the switch and on.
        {"RunOverAnAngerSwitchAheadOfAnAwakeSlog", &GoToTask::RunOverAnAngerSwitchAheadOfAnAwakeSlog},
        // Mixed (cut again): for each Slig on the floor how he gets past it, sneaking, running, waiting; the delays are WHEN, the
        // cells WHERE, the gait HOW.
        {"WorkOutHowTheSligsOnTheFloorAreGotPast", &GoToTask::WorkOutHowTheSligsOnTheFloorAreGotPast},
        // WHEN: no further than the cell before a Slurg; waited for up to 80 frames (mSlurgWaits).
        {"StopTheCellBeforeASlurg", &GoToTask::StopTheCellBeforeASlurg},
        // WHEN: no further than the cell before a motion detector's sweep, and walked in it a step at a time, each timed between
        // its passes.
        {"WalkAStepAtATimeInAMotionDetectorsSweep", &GoToTask::WalkAStepAtATimeInAMotionDetectorsSweep},
        // WHERE (AO): the first cell of the next screen, or the edge of the screen of a Slig in the background that shoots into
        // the foreground, is no place to stop: one cell on.
        {"DoNotStopAtTheFirstCellOfTheNextScreen", &GoToTask::DoNotStopAtTheFirstCellOfTheNextScreen},
        // WHERE (AO): not the last cell before a screen crossing: a walk's stop slides him on over it.
        {"DoNotStopRightBeforeAScreenCrossing", &GoToTask::DoNotStopRightBeforeAScreenCrossing},
        // WHERE (AO): where the way goes on down off the end of the floor onto the other screen: walked on off it, as the fall it
        // is.
        {"WalkOnOffTheEndOfTheFloorOntoTheOtherScreen", &GoToTask::WalkOnOffTheEndOfTheFloorOntoTheOtherScreen},
        // WHERE (AO): the same one more cell on.
        {"DoNotStopRightBeforeAWalkOffTheScreen", &GoToTask::DoNotStopRightBeforeAWalkOffTheScreen},
        // HOW (AE, saving them all): unseen for a while only, and a low stretch where the walk ends: run to its mouth and on into
        // the roll.
        {"RunToTheMouthOfALowStretchWhileUnseen", &GoToTask::RunToTheMouthOfALowStretchWhileUnseen},
        // HOW: the gait the bot asks for this step; a run is left for a walk a few cells short of its end; a run over a screen's
        // edge is from a full run.
        {"TakeTheGaitOfTheStep", &GoToTask::TakeTheGaitOfTheStep},
        // HOW: a sleeping Fleech within earshot of where he is or is going: quietly.
        {"SneakPastASleepingFleech", &GoToTask::SneakPastASleepingFleech},
        // HOW: one asleep on the next screen, which is not there to be seen until he is on it: by where the level has it.
        {"SneakPastASleepingSligOnTheNextScreen", &GoToTask::SneakPastASleepingSligOnTheNextScreen},
        // HOW (AO): a Slig asleep, which a step heard within its TLV's wake distance wakes.
        {"SneakPastASleepingSligInAO", &GoToTask::SneakPastASleepingSligInAO},
        // HOW: a flying Slig about and no shadow to stand in: at a run.
        {"RunPastAFlyingSligWithNoShadowToStandIn", &GoToTask::RunPastAFlyingSligWithNoShadowToStandIn},
        // HOW: a Fleech awake on his screen crawls faster than he walks and slower than he runs; invisible, nothing hears or sees
        // him.
        {"RunFromAFleechAwakeOnHisScreen", &GoToTask::RunFromAFleechAwakeOnHisScreen},
        // WHEN (AO): a Scrab on a ledge over his floor that is ahead of him, or not far enough behind: waited for where he is, up
        // to 600 frames.
        {"WaitForAScrabOnALedgeOverHisFloor", &GoToTask::WaitForAScrabOnALedgeOverHisFloor},
        // HOW: a Scrab loose on his floor: there is only running; unseen with a floor Sligs watch on the way: run like a chase.
        {"RunFromAScrabLooseOnHisFloor", &GoToTask::RunFromAScrabLooseOnHisFloor},
        // HOW: each Scrab about, by where it is and whether it is after him.
        {"RunFromEachScrabOnHisFloor", &GoToTask::RunFromEachScrabOnHisFloor},
        // HOW: a Slog up on his floor, or about to be, is the same.
        {"RunFromASlogUpOnHisFloor", &GoToTask::RunFromASlogUpOnHisFloor},
        // HOW: Paramites that are after him, a team or one set on him, and ones on their way down a web.
        {"RunFromParamitesAfterHim", &GoToTask::RunFromParamitesAfterHim},
        // HOW (AO, saving them): a pack up and about on his floor within its sight: no stopping to walk.
        {"RunFromAPackOfParamitesInSight", &GoToTask::RunFromAPackOfParamitesInSight},
        // HOW: a pack is chased from; once chased in a path, in a hurry for the rest of it; through something that shuts by
        // itself; told to be.
        {"RunOnceChasedUntilThePathIsDone", &GoToTask::RunOnceChasedUntilThePathIsDone},
        // HOW (AE): a pack of Paramites on this floor in the way, a few cells on: over them at a running jump, and on beyond.
        {"RunningJumpOverAPackOfParamitesInAE", &GoToTask::RunningJumpOverAPackOfParamitesInAE},
        // HOW: chased: no walking the last cells to stop on the right one; into the roll, the drop or the climb at a run; cut
        // again.
        {"RunTheWayWhenChased", &GoToTask::RunTheWayWhenChased},
        // WHERE (AO): quiet: not to a cell in a screen's void past its edge but to the first cell out of it.
        {"SneakToTheFirstCellOutOfTheVoid", &GoToTask::SneakToTheFirstCellOutOfTheVoid},
        // WHERE: behind a Slig in the background no nearer than a cell and a half behind it; in front of it at a run.
        {"StayBehindASligInTheBackground", &GoToTask::StayBehindASligInTheBackground},
        // The flags of the walk, for the log.
        {"NoteTheWalkFlagsForTheLog", &GoToTask::NoteTheWalkFlagsForTheLog},
        // HOW: crossing under Sligs in the background: at a run to the cell.
        {"RunBetweenBackgroundSligs", &GoToTask::RunBetweenBackgroundSligs},
        // HOW: run, sneak, walk or roll by what the flags say; and if the way goes on under something low, from the run into the
        // roll.
        {"PickTheGaitOfTheStep", &GoToTask::PickTheGaitOfTheStep},
        // AO, a diagnostic: the way he goes past a Slig asleep in reach of the way's end.
        {"NoteHowHeGoesPastASligAsleepAtTheWaysEnd", &GoToTask::NoteHowHeGoesPastASligAsleepAtTheWaysEnd},
        // HOW: past a Slog asleep: a few cells at a time, and a look at what is ahead between.
        {"WalkPastASleepingSlogAFewCellsAtATime", &GoToTask::WalkPastASleepingSlogAFewCellsAtATime},
        // HOW: a sneak is made to the stop before a Slurg.
        {"SneakToTheStopBeforeASlurg", &GoToTask::SneakToTheStopBeforeASlurg},
        // HOW: on to the plate of a teleporter that is next, if it is the cell after.
        {"StopAtTheEdgeOfATeleportersPlateWhileInvisible", &GoToTask::StopAtTheEdgeOfATeleportersPlateWhileInvisible},
        // HOW: out from under a thing that falls: at a run.
        {"RunOutFromUnderAFallingThing", &GoToTask::RunOutFromUnderAFallingThing},
        // HOW (AO, saving them): with a pack of Paramites about, a walk to a cell a few before an open bird portal is not stopped
        // at.
        {"RunPastAPackToABirdPortal", &GoToTask::RunPastAPackToABirdPortal},
        // HOW: the move, and into the run from the turn five frames sooner.
        {"MakeTheMove", &GoToTask::MakeTheMove},
    };
    Walking walk{&bot, &lastFailed, &way};
    for (const Part& part : kParts)
    {
        if (const std::optional<TaskStep> done = (this->*part.mAsk)(walk))
        {
            return *done;
        }
    }
    return TaskStep::Failed("no part of the walk answered");
}

const Entity* GoToTask::StopFor(Bot& bot, const Entity& drill, s32 from)
{
    // One that runs while its switch is as it started, and stays put once it isn't
    if (drill.mInputs[0] != 1 || drill.mInputs[2] != 0)
    {
        return nullptr;
    }
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32 want = drill.mInputs[1] ? 1 : 0;
    const NavGraph::EdgeCost all = bot.EdgeCostFn();
    for (const Entity& e : world.mEntities)
    {
        if ((e.mKind != EntityKind::eLever && e.mKind != EntityKind::ePullRing) || e.mSwitch != drill.mSwitch || (e.mOp != 2 && e.mOp != (want ? 0 : 1)))
        {
            continue;
        }
        const s32 node = Domain::UseNode(nav, e, nullptr);
        std::vector<s32> path;
        if (node >= 0 && nav.FindPath(from, node, [&](const NavEdge& edge) -> s32
                                      { return SweepOver(nav, world, edge.mTo) ? -1 : all(edge); }, path))
        {
            return &e;
        }
    }
    return nullptr;
}

bool GoToTask::FollowMeClear(const World& world, s32 mudX, s32 floorY, s32 toX, bool half, s32 topY, s32 setOffMin, s32 setOffMax)
{
    // (it sets off setOffMin to setOffMax frames after the follow me, at 1.55 a frame half scale, and a crate's box hits it
    // within 10 of its x the last 3 frames before the crate lands, as the crate comes down on its height: #12015 crushed
    // at 1631 by the crates of 1613..1622, #11007 at 1995 by those of 1982..1991)
    const double speed = half ? 1.55 : 3.1;
    const s32 reach = half ? 10 : 20;
    const s32 dir = toX < mudX ? -1 : 1;
    for (const RockAt& r : world.mFallers)
    {
        if (r.mFallIn < 0 || r.mHalf != half || r.mBoxX2 <= r.mBoxX1 || r.mBoxX2 < std::min(mudX, toX) || r.mBoxX1 > std::max(mudX, toX) || r.mY >= floorY + 10 || floorY - r.mY >= 700)
        {
            continue;
        }
        const s32 top = r.mFallIn > 0 && r.mY < floorY - 10 ? r.mY : topY;
        const s32 first = FramesToSmash(r, top, floorY);
        RockAt up = r;
        up.mFallIn = r.mEvery;
        up.mY = top;
        const s32 cycle = FramesToSmash(up, top, floorY) + 1;
        for (s32 setOff = setOffMin; setOff <= setOffMax; setOff++)
        {
            for (s32 land = first; land < setOffMax + 300; land += cycle)
            {
                for (s32 t = land - 2; t <= land; t++)
                {
                    const double x = mudX + dir * speed * std::max(0, t - setOff);
                    if ((x - toX) * dir < 0 && x + reach >= r.mBoxX1 && x - reach <= r.mBoxX2)
                    {
                        return false;
                    }
                }
            }
        }
    }
    return true;
}

bool GoToTask::StandClear(const World& world, s32 x, s32 y, bool half, s32 frames)
{
    // (standing up and stood, full height: 60, as Bodies has him)
    const s32 tall = half ? 30 : 60;
    for (s32 t = 0; t <= frames; t++)
    {
        for (const SweepAt& sweep : world.mSweeps)
        {
            s32 x1 = 0;
            s32 y1 = 0;
            s32 x2 = 0;
            s32 y2 = 0;
            if (sweep.mHalf == half && sweep.At(t, x1, y1, x2, y2) && x + 3 + 4 >= x1 && x - 3 - 4 <= x2 && y >= y1 && y - tall <= y2)
            {
                return false;
            }
        }
    }
    return true;
}

s32 GoToTask::WalkFrames(const NavGraph& nav, s32 from, s32 to, bool run)
{
    // (some 2.8 pixels a frame walking at full scale, 6.2 running, and a few frames to turn, set off and stop)
    const s32 scale = nav.Nodes()[from].mHalf ? 2 : 1;
    const s32 dist = std::abs(nav.Nodes()[to].mX - nav.Nodes()[from].mX) * scale;
    return run ? dist * 10 / 62 + 20 : dist * 10 / 28 + 12;
}

bool GoToTask::CrouchedWaits(bool crouched, bool rolled)
{
    return crouched && rolled;
}

bool GoToTask::StandCellBy(const NavGraph& nav, s32 line, s32 mudX, s32 minHalfCells, s32 maxHalfCells, s32 half, s32 side, s32 mudCam)
{
    bool standFree = false;
    for (const NavNode& node : nav.Nodes())
    {
        const s32 dx = std::abs(node.mX - mudX);
        standFree = standFree || (node.mLine == line && dx >= minHalfCells * half && dx <= maxHalfCells * half && (node.mX - mudX) * side >= 0 && !node.mHazard && !node.mLow && (mudCam < 0 || nav.CameraOf(node.mX, node.mY - 5) == mudCam));
    }
    return standFree;
}

} // namespace Bot

