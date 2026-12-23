#include "Flying.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../FartFlight.hpp"
#include "../../TaskBase.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotAe {

TaskStep FlierBombTask::SteerTo(Flying& fly, s32 x, s32 y, u32 never)
{
    const World& world = *fly.mWorld;
    const FlownAt& flown = *fly.mFlown;
    const u32 pending = fly.mPending;
    const bool overMines = fly.mOverMines;
    if (overMines)
    {
        const s32 fx = flown.mX100 / 100;
        for (const Entity& mine : world.mEntities)
        {
            if (mine.mKind == EntityKind::eMine && !mine.mGone && mine.mHalf == flown.mHalf && std::max(fx, x) + 35 >= mine.mX1 && std::min(fx, x) - 35 <= mine.mX2)
            {
                y = std::min(y, mine.mY1 - 35);
            }
        }
    }
    s32 velX = flown.mVelX100;
    s32 velY = flown.mVelY100;
    FlierFlight::Step(velX, velY, pending);
    mLastHeld = FlierFlight::Steer(flown.mX100 + velX, flown.mY100 + velY, velX, velY, x, y) & ~never;
    // (never faster than three pixels a frame: at its top speed it is past a corner before it has turned,
    // and off what it flies into it bounces as fast as it came. Measured in the Barracks' path 1, where
    // it went to and fro for good in a pocket between two floors.)
    if (velX > kFlierPace)
    {
        mLastHeld &= ~static_cast<u32>(Btn::eRight);
    }
    if (velX < -kFlierPace)
    {
        mLastHeld &= ~static_cast<u32>(Btn::eLeft);
    }
    if (velY > kFlierPace)
    {
        mLastHeld &= ~static_cast<u32>(Btn::eDown);
    }
    if (velY < -kFlierPace)
    {
        mLastHeld &= ~static_cast<u32>(Btn::eUp);
    }
    return TaskStep::Do(Prim::Wait(1, mLastHeld));
}

// A Slig shoots what is on its level and in front of it
bool FlierBombTask::SeenAt(Flying& fly, s32 y)
{
    const World& world = *fly.mWorld;
    const FlownAt& flown = *fly.mFlown;
    const s32 bx = fly.mBx;
    for (const SligAt& s : world.mSligs)
    {
        if (s.mSeen && !s.mAsleep && !s.mPossessed && s.mHalf == flown.mHalf && y <= s.mY + FlierFlight::kLevelUnder && y >= s.mY - FlierFlight::kLevelOver && s.mFacingLeft == (bx < s.mX))
        {
            return true;
        }
    }
    return false;
}

bool FlierBombTask::BackAt(Flying& fly, s32 y)
{
    const World& world = *fly.mWorld;
    const FlownAt& flown = *fly.mFlown;
    const s32 bx = fly.mBx;
    for (const SligAt& s : world.mSligs)
    {
        if (s.mSeen && !s.mAsleep && !s.mPossessed && s.mHalf == flown.mHalf && y <= s.mY + FlierFlight::kLevelUnder && y >= s.mY - FlierFlight::kLevelOver && s.mFacingLeft != (bx < s.mX))
        {
            return true;
        }
    }
    return false;
}

} // namespace BotAe
