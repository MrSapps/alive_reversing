#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../SligLock.hpp"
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

// Lets go of the kept power to go unseen: it is used from where he stands, with no more waiting.
void ClearSligTask::ReleaseThePowerToGoUnseen(Bot& bot)
{
    bot.HoldInvis(false);
    mHeld = nullptr;
    mGo.reset();
    mPerch = 5;
}

// Works out the way to the thing and the last cell of it that is level with the Slig and off its beat, where the
// power is kept until; with no such cell it is used at once.
std::optional<TaskStep> ClearSligTask::WorkOutWhereToKeepThePowerToGoUnseenUntil(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity*& entity = clearing.mEntity;
    const SligAt*& slig = clearing.mSlig;

    if (mPerch == 0)
    {
        const s32 useNode = Domain::UseNode(nav, *entity, nullptr);
        std::vector<s32> way;
        mPerchNode = -1;
        mFootNode = bot.AbeNode();
        if ((world.mInvisCharge || world.mInvisComing) && !world.mInvisible && slig->mBeatMax > slig->mBeatMin && bot.AbeNode() >= 0 && useNode >= 0 &&
            std::abs(abe.mY - slig->mY) > 45 && nav.FindPath(bot.AbeNode(), useNode, bot.EdgeCostFn(), way))
        {
            s32 frames = 0;
            for (s32 edge : way)
            {
                const NavEdge& e = nav.Edges()[edge];
                const NavNode& to = nav.Nodes()[e.mTo];
                const bool level = to.mHalf == slig->mHalf && std::abs(to.mY - slig->mY) <= 45;
                // (it turns a cell and a half short of the ends of its zone: measured, at 1437 and 1637 in
                // a zone from 1400 to 1676)
                if (level && to.mX >= slig->mBeatMin + 30 && to.mX <= slig->mBeatMax - 30)
                {
                    break;
                }
                // (measured: a hoist is 60 frames, a hop with the turn to it 40, a cell walked 9)
                const s32 cells = std::max(1, std::abs(to.mX - nav.Nodes()[e.mFrom].mX) / NavGraph::GridStep(to.mHalf));
                frames += e.mKind == EdgeKind::eHoistUp ? 60 : e.mKind == EdgeKind::eHop ? 40 : e.mKind == EdgeKind::eWalk ? 9 * cells : 2 * Domain::RunFrames(nav, e);
                if (level)
                {
                    mPerchNode = e.mTo;
                    mPerchFrames = frames;
                }
                else if (mPerchNode < 0)
                {
                    mFootNode = e.mTo;
                    frames = 0;
                }
            }
        }
        if (mPerchNode < 0)
        {
            mPerch = 5;
        }
        else
        {
            bot.HoldInvis(true);
            mHeld = &bot;
            mPerch = 1;
            mPerchWaits = 0;
            mGo = GoToNode(mFootNode);
            bot.Log("the power to go unseen is kept until " + std::to_string(nav.Nodes()[mPerchNode].mX) + "," + std::to_string(nav.Nodes()[mPerchNode].mY) + ", the last cell before the Slig's beat (" + std::to_string(slig->mBeatMin) + " to " + std::to_string(slig->mBeatMax) + "): to " +
                    std::to_string(nav.Nodes()[mFootNode].mX) + "," + std::to_string(nav.Nodes()[mFootNode].mY) + " first");
        }
    }
    return std::nullopt;
}

// Walks to the cell short of the Slig's level, and later from there to the last cell before its beat.
std::optional<TaskStep> ClearSligTask::WalkToThePlaceWhereThePowerIsKept(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const std::string& lastFailed = clearing.mLastFailed;

    if (mPerch == 1 || mPerch == 3)
    {
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            bot.Log("not got there: " + step.mWhy);
            ReleaseThePowerToGoUnseen(bot);
        }
        else
        {
            mPerch++;
        }
    }
    return std::nullopt;
}

// From the cells of the place's screen and the Slig's beat: how many frames before the Slig can see him at the place
// (it walks 2.7 pixels a frame and is some 10 frames turning: measured).
std::optional<TaskStep> ClearSligTask::WorkOutHowLongTheSligLooksAwayFromThePlace(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& entity = clearing.mEntity;
    const s32& x = clearing.mX;
    const s32& y = clearing.mY;
    const SligAt*& slig = clearing.mSlig;

    // Until it can't see that cell for as long as the way there and the chant take
    const NavNode& perch = nav.Nodes()[mPerchNode];
    s32 perchX1 = perch.mX;
    s32 perchX2 = perch.mX;
    const s32 perchCam = nav.CameraOf(perch.mX, perch.mY - 5);
    while (perchX1 > perch.mX - 2000 && nav.CameraOf(perchX1 - 25, perch.mY - 5) == perchCam)
    {
        perchX1 -= 25;
    }
    while (perchX2 < perch.mX + 2000 && nav.CameraOf(perchX2 + 25, perch.mY - 5) == perchCam)
    {
        perchX2 += 25;
    }
    clearing.mWatcher = slig ? slig : Watcher(nav, world, x, y, entity->mHalf);
    const SligAt*& watcher = clearing.mWatcher;
    // (it sees him there when it is on that screen and faces him. It walks 2.7 pixels a frame and is some
    // 10 frames turning: measured.)
    clearing.mLeft = 0;
    s32& left = clearing.mLeft;
    if (watcher)
    {
        const s32 turnLo = watcher->mBeatMin + 37;
        const s32 turnHi = watcher->mBeatMax - 37;
        const bool perchLeft = perch.mX < watcher->mX;
        if (watcher->mFacingLeft == perchLeft)
        {
            // Coming this way: when it is on his screen
            left = perchLeft ? std::max(0, watcher->mX - (perchX2 + 25)) * 10 / 27 : std::max(0, (perchX1 - 25) - watcher->mX) * 10 / 27;
        }
        else if (perchLeft)
        {
            left = (std::max(0, turnHi - watcher->mX) + std::max(0, turnHi - (perchX2 + 25))) * 10 / 27 + 10;
        }
        else
        {
            left = (std::max(0, watcher->mX - turnLo) + std::max(0, (perchX1 - 25) - turnLo)) * 10 / 27 + 10;
        }
    }
    return std::nullopt;
}

// The chant and the rings take frames: when the Slig looks away for that long he goes to the place; after 900 frames
// of waiting the power is used from where he stands.
std::optional<TaskStep> ClearSligTask::GoToThePlaceWhenTheSligLooksAwayLongEnough(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const std::string& lastFailed = clearing.mLastFailed;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const NavNode& perch = nav.Nodes()[mPerchNode];
    const SligAt*& watcher = clearing.mWatcher;
    s32& left = clearing.mLeft;

    // (and the chant: he is unseen some 15 frames into it)
    const s32 need = mPerchFrames + 25;
    // (and the rings there by then)
    if (!watcher || left < need || !world.mInvisCharge)
    {
        if (++mPerchWaits > 900)
        {
            bot.Log("the Slig's back was never turned for long enough: unseen from here");
            ReleaseThePowerToGoUnseen(bot);
        }
        else
        {
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    else
    {
        bot.Log("the Slig can't see " + std::to_string(perch.mX) + "," + std::to_string(perch.mY) + " for " + std::to_string(left) + " frames, " + std::to_string(need) + " are needed: there now");
        mPerch = 3;
        mGo = GoToNode(mPerchNode);
        mGo->SetHurry(true);
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
    }
    return std::nullopt;
}

// Waits at that cell until the Slig cannot see the last cell for as long as the way there and the chant take.
std::optional<TaskStep> ClearSligTask::WaitUntilTheSligsBackIsTurnedLongEnough(Clearing& clearing)
{
    if (mPerch == 2)
    {
        if (const std::optional<TaskStep> outcome = WorkOutHowLongTheSligLooksAwayFromThePlace(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = GoToThePlaceWhenTheSligLooksAwayLongEnough(clearing))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

// Chants for the rings of the power to come to him, waits for him to be on his feet again, and goes on unseen.
std::optional<TaskStep> ClearSligTask::ChantForTheRingsAndUseThePower(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();

    if (mPerch == 4)
    {
        // (its rings still on their way to him)
        if (!world.mInvisible && world.mInvisComing && !world.mInvisCharge && ++mPerchWaits < 300)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (!world.mInvisible && world.mInvisCharge && ++mPerchWaits < 1100)
        {
            return TaskStep::Do(Prim::Wait(1, Btn::eChant));
        }
        // (on his feet again first: what comes next is a run from a stand)
        // (the chant's own motion shows a frame or two after the button)
        if (world.mInvisible && (++mPerchStand <= 3 || abe.mMove != Move::eIdle || !abe.Settled()) && mPerchStand < 60)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        bot.Log("unseen from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
        ReleaseThePowerToGoUnseen(bot);
        return mInner->Next(bot, "");
    }
    return std::nullopt;
}

// The power is used and he is unseen: the Slig watches nothing.
std::optional<TaskStep> ClearSligTask::IgnoreTheSligWhileTheKeptPowerIsUsed(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const SligAt*& slig = clearing.mSlig;

    if (mPerch == 5 && world.mInvisible)
    {
        slig = nullptr;
    }
    return std::nullopt;
}

// With the power to go unseen in hand: used as late as can be, by the last cell off the Slig's level, once its back
// is turned for long enough.
std::optional<TaskStep> ClearSligTask::KeepThePowerToGoUnseenForTheLastCellBeforeTheSligsBeat(Clearing& clearing)
{
    const Entity*& entity = clearing.mEntity;
    const SligAt*& slig = clearing.mSlig;

    // With the power to go unseen in hand, or its rings on their way: used as late as can be. It lasts some 440
    // frames, and what the Mudanchee trial has him do unseen takes all of them. So to the last cell of the way
    // that is off the Slig's level, there until its back is turned for long enough, then on to the last cell
    // before its beat and unseen from there.
    if (mPhase == Phase::eTheTaskItself && (slig || mPerch != 0) && mPerch != 5 && entity)
    {
        if (const std::optional<TaskStep> outcome = WorkOutWhereToKeepThePowerToGoUnseenUntil(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WalkToThePlaceWhereThePowerIsKept(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WaitUntilTheSligsBackIsTurnedLongEnough(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = ChantForTheRingsAndUseThePower(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = IgnoreTheSligWhileTheKeptPowerIsUsed(clearing))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
