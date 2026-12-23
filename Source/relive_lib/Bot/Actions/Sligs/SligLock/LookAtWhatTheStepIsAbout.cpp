#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../SligLock.hpp"
#include "../../Use/Use.hpp"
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

#include "Going.hpp"

namespace Bot {

// Looks up the lock, the Slig to take over and the lever that calls it, and the code the lock wants (or the lever the
// Slig is to pull).
std::optional<TaskStep> SligLockTask::NoteTheLockTheSligAndTheLever(Going& going)
{
    Bot& bot = going.mBot;

    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    going.mLock = world.Find(mLock);
    const Entity*& lock = going.mLock;
    going.mSlig = world.Find(mSlig);
    going.mLever = world.Find(mLever);
    going.mCode = world.mLockCodes.find(mLock);
    // (or a lever it pulls: Domain::SligLocks)
    going.mPulls = lock && lock->mKind == EntityKind::eLever;
    return std::nullopt;
}

// The lock, the Slig or the lever is not in the game any more, or the lock has no code: the step failed.
std::optional<TaskStep> SligLockTask::GiveUpWhenSomethingIsGone(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const Entity*& lock = going.mLock;
    const Entity*& slig = going.mSlig;
    const Entity*& lever = going.mLever;
    const std::map<u32, std::vector<s32>>::const_iterator& code = going.mCode;
    const bool& pulls = going.mPulls;

    if (!lock || !slig || (!lever && mStand < 0) || (code == world.mLockCodes.end() && !pulls))
    {
        return TaskStep::Failed("no such entity");
    }
    return std::nullopt;
}

// A lever the Slig is to pull: the cell it is pulled from, and the way it faces there.
std::optional<TaskStep> SligLockTask::FindWhereTheLeverIsPulledFrom(Going& going)
{
    Bot& bot = going.mBot;
    const NavGraph& nav = bot.Nav();
    const Entity*& lock = going.mLock;
    const bool& pulls = going.mPulls;

    going.mPullLeft = false;
    bool& pullLeft = going.mPullLeft;
    going.mPullAt = pulls ? Domain::UseNode(nav, *lock, &pullLeft) : -1;
    return std::nullopt;
}

// Looks for the Slig in the game: found, he has taken it over.
std::optional<TaskStep> SligLockTask::FindTheSligHeTookOver(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();

    going.mMe = nullptr;
    const SligAt*& me = going.mMe;
    for (const SligAt& s : world.mSligs)
    {
        if (s.mPossessed)
        {
            me = &s;
        }
    }
    return std::nullopt;
}

// Whether the lock is open already.
std::optional<TaskStep> SligLockTask::NoteIfTheLockIsOpen(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const Entity*& lock = going.mLock;

    going.mOpen = world.Switch(lock->mSwitch) != 0;
    return std::nullopt;
}

} // namespace Bot
