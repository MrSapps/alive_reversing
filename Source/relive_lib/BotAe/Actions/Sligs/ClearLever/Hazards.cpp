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

// AO: under a meat saw only when it will not come down while the Slig is there: stopped short of it until then.
std::optional<TaskStep> ClearSligTask::WaitForAMeatSawToBeUp(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    std::vector<s32>& way = stepping.mWay;
    std::size_t& first = stepping.mFirst;
    const NavEdge& e = nav.Edges()[way[first]];
    const bool& left = stepping.mLeft;

    // (AO: under a meat saw (a sweep, GameView) only when it won't come down while it is there: stopped short of it until
    // then. It grinds what has its middle within its box, MeatSaw::GrindUpObjects; a Slig walks some 2.8 a frame. The
    // Rupture Farms return's path 18, the saws of 6471 and 6673 on the way to the lever of 8755: the Slig ground up.)
    for (const SweepAt& saw : e.mKind == EdgeKind::eWalk && !nav.Input().mIsAe ? world.mSweeps : NoneOf<SweepAt>())
    {
        s32 x1 = 0;
        s32 y1 = 0;
        s32 x2 = 0;
        s32 y2 = 0;
        saw.At(0, x1, y1, x2, y2);
        // (and from far enough off for a walking Slig to stop short of it: it stops only at frame 11 of its walk,
        // Slig::Motion_2_Walking, up to 18 frames on, and then its WalkToStand, some 60 on at 2.8 a frame; and walking, it is
        // under the saw only once its middle is, MeatSaw::GrindUpObjects. The Rupture Farms return's path 18 from the Stock
        // Yards (z1/syrt.trace f=12039..12054): let go of at 6625, 38 short of the saw of 6667, it walked on for 14 frames
        // to 6664, taken there for under it (its box give or take 4) it was walked on, and ground up.)
        const s32 edge = me.mMotion == 2 ? 0 : 4;
        if (!saw.mVertical || saw.mHalf != me.mHalf || std::abs(y2 - me.mY) > 120 || (me.mX >= x1 - edge && me.mX <= x2 + edge))
        {
            continue;
        }
        const s32 near = left ? me.mX - (x2 + 4) : (x1 - 4) - me.mX;
        const s32 far = left ? me.mX - (x1 - 4) : (x2 + 4) - me.mX;
        if (near < -4 || near > 100)
        {
            continue;
        }
        const s32 kWalk = 28;
        // (with a few frames to spare either side, 2 before and 6 after (its StandToWalk is slower), and no more: the saw of
        // 6673 is out of the way 25 frames in its 40 (down at 8 a frame 65 deep, 22 frames up, path.json), and the Slig
        // takes some 20 by the margins of its box; with 6 before and 10 after it never once had a time to go, and waited
        // at 6609 till the lever's 3000 frames were up)
        const s32 t1 = std::max(0, near) * 10 / kWalk;
        const s32 t2 = far * 10 / kWalk + 6;
        if (saw.Hits(std::max(0, t1 - 2), t2, x1, me.mY - 55, x2, me.mY))
        {
            if (mLeverShotAt != -saw.mX1)
            {
                mLeverShotAt = -saw.mX1;
                bot.Log("the Slig waits for the saw at " + std::to_string(saw.mX1) + " to be up");
            }
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    return std::nullopt;
}

// AO: a Slog kennel on its floor ahead, not spent: up to it a step at a time, held facing it while it lets them out,
// shot as they come.
std::optional<TaskStep> ClearSligTask::HoldFacingAKennelAheadWhileItLetsSlogsOut(Stepping& stepping)
{
    const SligAt& me = stepping.mMe;
    Bot& bot = stepping.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    std::vector<s32>& way = stepping.mWay;
    std::size_t& first = stepping.mFirst;
    const NavEdge& e = nav.Edges()[way[first]];
    const bool& left = stepping.mLeft;

    // (AO: a Slog kennel on its floor ahead, not yet spent: up to it a step at a time, stopped and facing it as soon as its
    // switch is on, and held there while it lets them out, shot as they come (the Slogs shot first, above). Walked on in, a
    // walking Slig can't shoot until it has stopped, and the first was on it in 12 frames. The Rupture Farms return's path
    // 18, the kennel of 7768 its invisible switch of 7508..7740 sets going: "slaughter all the Slogs as they charge out of
    // their kennel. Pull the lever".)
    for (std::size_t i = 0; e.mKind == EdgeKind::eWalk && !nav.Input().mIsAe && i < world.mSlogSpawners.size(); i++)
    {
        const std::array<s32, 4>& sp = world.mSlogSpawners[i];
        const bool spent = i < world.mSlogSpawnersSpent.size() && world.mSlogSpawnersSpent[i];
        const s32 dx = sp[0] - me.mX;
        if (spent || std::abs(sp[1] - me.mY) > 30 || std::abs(dx) > 300 || (dx < 0) != left)
        {
            continue;
        }
        // (not one that lets out nothing for a long while with none of its Slogs about: AO's SlogSpawner lets one out only
        // while there are fewer Slogs in the game than it lets out at a time, the ones asleep on other screens counted. The
        // Rupture Farms return's path 8, the kennel of 2390 whose switch 83 lets out one, one at a time: with the Slogs asleep
        // at 1405 and 2428 it never did, and the Slig held facing it for 20,000 frames.)
        bool about = false;
        for (const SlogAt& slog : world.mSlogs)
        {
            about = about || (!slog.mAsleep && std::abs(slog.mY - sp[1]) <= 40 && std::abs(slog.mX - sp[0]) <= 600);
        }
        mKennelIdle = about ? 0 : mKennelIdle + 1;
        if (world.Switch(sp[2], true) != 0 && mKennelIdle > 150)
        {
            if (mLeverShotAt != -100000 - sp[0])
            {
                mLeverShotAt = -100000 - sp[0];
                bot.Log("the Slog kennel at " + std::to_string(sp[0]) + " has let none out for a while: on past it");
            }
            continue;
        }
        if (world.Switch(sp[2], true) != 0)
        {
            mLeverFrames -= 2;
            if (mLeverShotAt != -1 - sp[0])
            {
                mLeverShotAt = -1 - sp[0];
                bot.Log("the Slig holds facing the Slog kennel at " + std::to_string(sp[0]) + " while it lets them out");
            }
            return TaskStep::Do(me.mFacingLeft == left ? Prim::Wait(4) : me.mMotion != 0 ? Prim::Wait(1) : Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
        }
        mLeverStepWait = !mLeverStepWait;
        return TaskStep::Do(mLeverStepWait ? Prim::Wait(1, left ? Btn::eLeft : Btn::eRight) : Prim::Wait(10));
    }
    return std::nullopt;
}

// A step only: a tap while it stands.
std::optional<TaskStep> ClearSligTask::TakeASingleStep(Stepping& stepping)
{
    const SligAt& me = stepping.mMe;
    Bot& bot = stepping.mBot;
    const NavGraph& nav = bot.Nav();
    std::vector<s32>& way = stepping.mWay;
    std::size_t& first = stepping.mFirst;
    const NavEdge& e = nav.Edges()[way[first]];
    const bool& left = stepping.mLeft;
    const bool& stepped = stepping.mStepped;

    if (e.mKind == EdgeKind::eWalk && stepped)
    {
        // (a tap only while it stands: pressed in the middle of a step it is a walk)
        return TaskStep::Do(me.mMotion == 0 ? Prim::Wait(1, left ? Btn::eLeft : Btn::eRight) : Prim::Wait(1));
    }
    return std::nullopt;
}

// A step at a time onto a lift's platform and to the last cell it is going to.
std::optional<TaskStep> ClearSligTask::TakeAStepOntoALiftOrToTheLastCell(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const NavGraph& nav = bot.Nav();
    std::vector<s32>& way = stepping.mWay;
    std::size_t& first = stepping.mFirst;
    const NavEdge& e = nav.Edges()[way[first]];
    const NavNode& to = nav.Nodes()[e.mTo];
    const bool& left = stepping.mLeft;
    const bool& last = stepping.mLast;

    if (e.mKind == EdgeKind::eWalk && (to.mLiftStop >= 0 || last))
    {
        mLeverStepWait = !mLeverStepWait;
        return TaskStep::Do(mLeverStepWait ? Prim::Wait(1, left ? Btn::eLeft : Btn::eRight) : Prim::Wait(10));
    }
    return std::nullopt;
}

// AO, saving them: a ledge's end that is to be run off, a mine where it would come down at a walk: it runs along the
// floor up to it and off it.
std::optional<TaskStep> ClearSligTask::RunOffALedgesEndWhereAMineWouldCatchAWalk(Stepping& stepping)
{
    Bot& bot = stepping.mBot;
    const SligAt& me = stepping.mMe;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    std::vector<s32>& way = stepping.mWay;
    std::size_t& first = stepping.mFirst;
    const bool& left = stepping.mLeft;

    // (AO, saving them: a ledge's end it is to be run off, a mine where it would come down at a walk (Domain::SligOffLedgeEnd):
    // run there along the floor up to it and off it)
    stepping.mRunOff = false;
    bool& runOff = stepping.mRunOff;
    if (!bot.IsAe() && nav.Input().mSaves)
    {
        std::size_t k = first;
        while (k < way.size() && nav.Edges()[way[k]].mKind == EdgeKind::eWalk && nav.Edges()[way[k]].mLeft == left)
        {
            k++;
        }
        runOff = k < way.size() && nav.Edges()[way[k]].mKind == EdgeKind::eHoistDown && (NavGraph::FloorEndsBy(nav, nav.Edges()[way[k]].mFrom) < 0) == left &&
                 Domain::SligOffLedgeEnd(nav, world, nav.Edges()[way[k]]) == 1;
    }
    if (runOff && mLeverShotAt != -300000 - me.mX / 25)
    {
        mLeverShotAt = -300000 - me.mX / 25;
        bot.Log("the Slig runs off the ledge's end: a mine where it would come down at a walk");
    }
    return std::nullopt;
}

} // namespace BotAe
