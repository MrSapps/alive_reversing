#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

namespace BotAe {

// A lift ride under way: the way is held until it is at the stop it is for.
std::optional<TaskStep> ClearSligTask::KeepTheWayHeldWhileALiftRides(Stepping& stepping)
{
    const SligAt& me = stepping.mMe;

    // (a lift ride under way: the way held till it is at the stop it is for, Slig::Motion_48_LiftDown)
    if (mLiftHold != 0)
    {
        if (std::abs(me.mY - mLiftTargetY) <= 2 || ++mLiftHoldFrames > 600)
        {
            mLiftHold = 0;
        }
        else
        {
            return TaskStep::Do(Prim::Wait(2, mLiftHold > 0 ? Btn::eDown : Btn::eUp));
        }
    }
    return std::nullopt;
}

// The cell the Slig stands at, and the cell by the lever (or the one it is to shoot) that it walks to, and the way it
// faces there.
std::optional<TaskStep> ClearSligTask::WorkOutWhichCellToWalkTo(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const NavGraph& nav = bot.Nav();
    const Entity*& lever = stepping.mLever;

    stepping.mFaceLeft = false;
    bool& faceLeft = stepping.mFaceLeft;
    stepping.mAt = nav.NodeAt(me.mX, me.mY, me.mHalf, 30);
    stepping.mUse = lever ? Domain::UseNode(nav, *lever, &faceLeft) : -1;
    return std::nullopt;
}

// AO: from the side of the lever it can get to, not through an electric wall that is on.
std::optional<TaskStep> ClearSligTask::WalkToTheSideOfTheLeverItCanGetTo(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& lever = stepping.mLever;
    bool& faceLeft = stepping.mFaceLeft;
    const s32& at = stepping.mAt;
    s32& use = stepping.mUse;

    // (AO: from the side of it it can get to, not through an electric wall that is on: Domain's take-over with a lever)
    if (lever && !bot.IsAe() && at >= 0)
    {
        bool sideLeft = false;
        const s32 side = Domain::SligUseNode(nav, world, *lever, at, 0, true, &sideLeft);
        if (side >= 0)
        {
            use = side;
            faceLeft = sideLeft;
        }
    }
    return std::nullopt;
}

// AO: a lever that lets Slogs out, of a kennel on one side of it only on its floor: pulled from the end of the lever
// from which the Slig faces them.
std::optional<TaskStep> ClearSligTask::WalkToTheEndOfTheLeverAwayFromItsKennel(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& lever = stepping.mLever;
    bool& faceLeft = stepping.mFaceLeft;
    const s32& at = stepping.mAt;
    s32& use = stepping.mUse;

    // (AO, rule 19: a lever that lets Slogs out, of a kennel on one side of it only on its floor: pulled from the end of it from which the Slig faces
    // them, not from whichever end it stands at. The Scrabanian Temple's path 3, taken over at 414 (the left end) it turned right and pulled with its back
    // to the kennel at 335, the first Slog out at pull + 13 and on it at pull + 30; from 440, facing left, all twelve were shot at 339..368.)
    stepping.mKennelSide = 0;
    s32& kennelSide = stepping.mKennelSide;
    if (lever && !bot.IsAe() && at >= 0 && !mAllOfFloor)
    {
        kennelSide = ClearSligTask::KennelSide(world, *lever);
        if (kennelSide != 0)
        {
            // the cell of its floor within the lever's box that is furthest on the side away from the kennel
            const s32 best = ClearSligTask::KennelStand(nav, *lever, at, me.mHalf, kennelSide, [&](s32 cell)
                                                       {
                                                           std::vector<s32> toCell;
                                                           return cell == at || nav.FindPath(at, cell, Domain::SligWaysPastWalls(nav, world, true, 0), toCell);
                                                       });
            if (best >= 0)
            {
                use = best;
                faceLeft = kennelSide < 0;
            }
            else
            {
                kennelSide = 0;
            }
        }
    }
    return std::nullopt;
}

// The cell to walk to: the stop of the lift it rides back, the cell of the kennels' zone it walks into, or a cell
// level with the Slig it is to shoot.
std::optional<TaskStep> ClearSligTask::WalkToWhereTheErrandIsDone(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& lever = stepping.mLever;
    const Entity*& target = stepping.mTarget;
    const SligAt*& targetAt = stepping.mTargetAt;
    bool& faceLeft = stepping.mFaceLeft;
    const s32& at = stepping.mAt;
    s32& use = stepping.mUse;

    // (to shoot: to a cell level with it on its screen, which the shot above is fired from once it is there)
    if (mLiftReturning && at >= 0)
    {
        use = mLiftBack;
        faceLeft = me.mFacingLeft;
    }
    // (AO: into the kennels' zone, WalkInto: there, on as an ambush, which holds facing the kennels and shoots what they let out)
    else if (mZoneCell != 0 && at >= 0)
    {
        use = mZoneCell - 1;
        const NavNode& in = nav.Nodes()[static_cast<std::size_t>(use)];
        if (at == use || (std::abs(me.mX - in.mX) <= NavGraph::GridStep(me.mHalf) / 2 && std::abs(me.mY - in.mY) <= 12) || mLeverFrames > 3000)
        {
            bot.Log(std::string("the Slig ") + (mLeverFrames > 3000 ? "can't get into" : "is in") + " the zone at " + std::to_string(in.mX) + "," + std::to_string(in.mY) + ": on as an ambush");
            mZoneCell = 0;
            return TaskStep::Do(Prim::Wait(2));
        }
        faceLeft = me.mFacingLeft;
    }
    else if (!lever && target && at >= 0)
    {
        const s32 tx = targetAt ? targetAt->mX : target->mLive ? target->mLiveX : target->CentreX();
        const s32 ty = targetAt ? targetAt->mY : target->mLive ? target->mLiveY : target->mY2;
        const s32 tcam = nav.CameraOf(tx, ty - 5);
        std::vector<s32> toIt;
        if (nav.FindPath(at, [&nav, tx, ty, tcam](s32 x)
                         { const NavNode& c = nav.Nodes()[x];
                           return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam; },
                         Domain::SligWays(nav, world, true), toIt))
        {
            use = toIt.empty() ? at : nav.Edges()[toIt.back()].mTo;
            faceLeft = tx < nav.Nodes()[use].mX;
            mNoWayOn = 0;
        }
        // (AO, saving them: no way on to the one it was to shoot, as the lifts stand now: not stood there for it till the time is
        // up. The Rupture Farms return's path 7: Slig#3003, Lever#3011 pulled, stood at 2338,314 with Slig#8003 four floors down,
        // "2000 frames with nothing new", a22.)
        else if (!bot.IsAe() && bot.SavesMudokons() && !targetAt && NoWayOnIsTheEnd(mNoWayOn += 2))
        {
            bot.Log("the Slig has no way on to Slig#" + std::to_string(target->mId) + " from " + std::to_string(me.mX) + "," + std::to_string(me.mY));
            mLeverFrames = 3001;
            mNoWayOn = 0;
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    return std::nullopt;
}

// Before the lever, to the floor of another Slig it can get to near it, to shoot it there: one asleep by the way
// wakes as it goes by, and shoots.
std::optional<TaskStep> ClearSligTask::WalkToTheFloorOfAnotherSligToShootItOnTheWay(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& lever = stepping.mLever;
    bool& faceLeft = stepping.mFaceLeft;
    const s32& at = stepping.mAt;
    s32& use = stepping.mUse;

    // (and before the lever, to the floor of another Slig it can get to near it, to shoot it there: one asleep by the way
    // wakes as it goes by, and shoots. Scrabania's path 7: "go to the right and kill the sleeping Slig. Take the elevator
    // down".)
    // (not with a Slig to shoot instead of a lever: that one is what it goes to. The Rupture Farms return's path 4, on its
    // way to the Slig of 2651 across the claw's gap, the one walked to and fro by the lift of 1439,675 for 3000 frames for
    // those on the floor under it.)
    for (const SligAt& s : at >= 0 && use >= 0 && (lever || bot.IsAe()) ? world.mSligs : NoneOf<SligAt>())
    {
        if (s.mPossessed || s.mHalf != me.mHalf || std::abs(s.mY - me.mY) <= 45 || std::abs(s.mX - me.mX) > 640)
        {
            continue;
        }
        const s32 near = nav.NodeAt(s.mX, s.mY, s.mHalf, 30);
        if (near < 0)
        {
            continue;
        }
        const s32 line = nav.Nodes()[near].mLine;
        const s32 sx = s.mX;
        std::vector<s32> toIt;
        if (nav.FindPath(at, [&nav, line, sx](s32 n)
                         { return nav.Nodes()[n].mLine == line && std::abs(nav.Nodes()[n].mX - sx) <= 150; },
                         Domain::SligWays(nav, world, true), toIt) &&
            !toIt.empty())
        {
            use = nav.Edges()[toIt.back()].mTo;
            faceLeft = sx < nav.Nodes()[use].mX;
            break;
        }
    }
    return std::nullopt;
}

// No cell to walk to, or none the Slig stands at: it waits.
std::optional<TaskStep> ClearSligTask::WaitWhenThereIsNoCellToWalkTo(Stepping& stepping)
{
    const s32& at = stepping.mAt;
    s32& use = stepping.mUse;

    if (use < 0 || at < 0)
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

} // namespace BotAe
