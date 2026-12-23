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

// AO: a Slig lock that shuts away the Slog to set on another: its code is said first, by the Slig.
std::optional<TaskStep> ClearSligTask::SayTheLockCodeFirstForTheSlogBehindIt(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();

    // (AO: a Slig lock that shuts away the Slog to set on another: its code said first, and the Slig kept for the Slog
    // (LockFirst). Zulag 3's path 9: "go to the voice print machine and once again say "hi" and repeat the VPIC to turn
    // off the energy field. Call the Slog")
    if (mLockFirst != 0 && !mLockFirstTried)
    {
        mLockFirstTried = true;
        const Entity* lock = world.Find(mLockFirst - 1);
        if (lock && world.Switch(lock->mSwitch) == 0 && mTaking != 0)
        {
            bot.Log("the Slig is his: to SligLock#" + std::to_string(lock->mId) + " for its code first, for the Slog behind it");
            auto lockTask = std::make_unique<SligLockTask>(lock->mId, mTaking, 0u, bot.AbeNode() >= 0 ? bot.AbeNode() : 0);
            // (the Slog behind it not shot as it comes onto the lock's screen: it shot the one asleep at 2602)
            lockTask->SpareSlogs();
            mLockTask = std::move(lockTask);
            mLockId = lock->mId;
        }
    }
    return std::nullopt;
}

// The code is being said: that task goes on, and when it has opened the lock (or failed) the Slig goes on.
std::optional<TaskStep> ClearSligTask::RunTheTaskThatSaysTheLockCode(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const std::string& lastFailed = clearing.mLastFailed;
    const World& world = bot.GetWorld();

    if (mLockFirst != 0 && mLockTask)
    {
        const Entity* lock = world.Find(mLockId);
        TaskStep step = TaskStep::Done();
        if (lock && world.Switch(lock->mSwitch) == 0)
        {
            step = mLockTask->Next(bot, lastFailed);
        }
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        bot.Log(lock && world.Switch(lock->mSwitch) != 0 ? "the Slig lock is open: on with the Slig" : "the Slig lock was not opened");
        mLockTask.reset();
    }
    return std::nullopt;
}

// A lever to pull, a Slig to shoot, a lift to ride back or a zone to walk into: that is done now (LeverStep).
std::optional<TaskStep> ClearSligTask::GoOnToTheLeverOrTheSligToShoot(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const SligAt*& me = clearing.mMe;

    if (mLever != 0 || mShootSlig != 0 || mLiftReturning || mZoneCell != 0)
    {
        return LeverStep(bot, *me);
    }
    return std::nullopt;
}

// The Slig that woke is taken to a shut Slig lock near it first, and the code said.
std::optional<TaskStep> ClearSligTask::GoToAShutSligLockNearTheSligThatWokeFirst(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const SligAt*& me = clearing.mMe;

    // (the Slig that woke: to a shut Slig lock near it first, and its code said)
    if (mAmbush && !mMine && !mLockTried)
    {
        mLockTried = true;
        const Entity* best = nullptr;
        for (const Entity& lock : world.mEntities)
        {
            if (lock.mKind == EntityKind::eSligLock && lock.mSwitch > 1 && world.Switch(lock.mSwitch) == 0 && world.mLockCodes.count(lock.mId) != 0 && lock.mHalf == me->mHalf && std::abs(lock.CentreX() - me->mX) < 900 && std::abs(lock.mY2 - me->mY) < 200)
            {
                best = &lock;
            }
        }
        const Entity* mine = nullptr;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf == me->mHalf && (!mine || std::abs(e.CentreX() - me->mX) < std::abs(mine->CentreX() - me->mX)))
            {
                mine = &e;
            }
        }
        if (best && mine)
        {
            bot.Log("the Slig that woke is his: to SligLock#" + std::to_string(best->mId) + " for its code first");
            mLockTask = std::make_unique<SligLockTask>(best->mId, mine->mId, 0u, bot.AbeNode() >= 0 ? bot.AbeNode() : 0);
            mLockId = best->mId;
        }
    }
    return std::nullopt;
}

// The lock is open: the Slig is kept for what it shoots after, not burst by the lock's task.
std::optional<TaskStep> ClearSligTask::LetGoOfTheLockOnceItIsOpen(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();

    // (open: the Slig is kept for what it shoots after, not burst by the lock's task)
    if (mLockTask && mLockId != 0 && world.Find(mLockId) && world.Switch(world.Find(mLockId)->mSwitch) != 0)
    {
        bot.Log("the Slig lock is open: on with the Slig");
        mLockTask.reset();
    }
    return std::nullopt;
}

// The lock's task goes on while it has a step; when it is done or has failed, the Slig goes on.
std::optional<TaskStep> ClearSligTask::RunTheTaskThatSaysTheLockCodeOfTheSligThatWoke(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const std::string& lastFailed = clearing.mLastFailed;

    if (mLockTask)
    {
        const TaskStep step = mLockTask->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        bot.Log(step.mKind == TaskStep::Kind::eDone ? "the Slig lock is open" : "the Slig lock was not opened");
        mLockTask.reset();
    }
    return std::nullopt;
}

} // namespace BotAe
