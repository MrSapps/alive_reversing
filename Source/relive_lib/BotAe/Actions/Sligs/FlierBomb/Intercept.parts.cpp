#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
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

#include "Flying.hpp"

namespace BotAe {

// The moving bomb of lever 70 that is going fastest, and how fast.
std::optional<TaskStep> FlierBombTask::FindTheFastestMovingBomb(Flying& fly)
{
    const World& world = *fly.mWorld;
    const FlownAt& flown = *fly.mFlown;

    // The fastest moving bomb on the move, from where each was a frame ago
    fly.mFast = nullptr;
    const RockAt*& fast = fly.mFast;
    fly.mFastVX = 0;
    s32& fastVX = fly.mFastVX;
    fly.mFastVY = 0;
    s32& fastVY = fly.mFastVY;
    for (const RockAt& m : world.mAeMovingBombs)
    {
        if (m.mMotion != 0 || m.mHalf != flown.mHalf)
        {
            continue;
        }
        for (const RockAt& p : mInterceptPrev)
        {
            const s32 vx = m.mX - p.mX;
            const s32 vy = m.mY - p.mY;
            if (std::abs(vx) + std::abs(vy) <= 12 && std::abs(vx) + std::abs(vy) > std::abs(fastVX) + std::abs(fastVY))
            {
                fast = &m;
                fastVX = vx;
                fastVY = vy;
            }
        }
    }
    return std::nullopt;
}

// The moving bombs as they were; the frames since the lever was pulled.
std::optional<TaskStep> FlierBombTask::NoteTheMovingBombsAndCountTheFrames(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;

    mInterceptPrev = world.mAeMovingBombs;
    mInterceptFrames++;
    if (mInterceptFrames == 1)
    {
        bot.Log("lever 70 pulled: ahead of its moving bomb through the gap of 625..675 to 742,357, to meet it with a grenade");
    }
    return std::nullopt;
}

// After the throw: where it is until the bomb is gone, or past.
std::optional<TaskStep> FlierBombTask::HoldAfterTheThrowUntilTheMovingBombIsGoneOrPast(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const RockAt*& fast = fly.mFast;

    if (mInterceptThrown)
    {
        // (after the throw: where it is until the bomb is gone, or past)
        if (!fast && mInterceptFrames > mInterceptThrownAt + 10)
        {
            bool parked75 = false;
            for (const RockAt& m : world.mAeMovingBombs)
            {
                if (m.mMotion == 0 && !m.mHalf && std::abs(m.mX - 715) <= 20 && std::abs(m.mY - 318) <= 20 && world.Switch(75) == 0)
                {
                    parked75 = true;
                    mBomb75X = m.mX;
                    mBomb75Y = m.mY;
                }
            }
            bot.Log(std::string("the moving bomb is gone: ") + (parked75 ? "the one of 75 set going from under its switch first" : "on for the lever"));
            mInterceptFrames = parked75 ? mInterceptFrames : 400;
            mPhase75 = parked75 ? 1 : 0;
            mPhase75Frames = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        else if (mInterceptFrames > mInterceptThrownAt + 120)
        {
            bot.Log("the moving bomb is still about after the grenade: on for the lever");
            mInterceptFrames = 400;
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// The moving bomb on the floor going right, or up the column: a grenade at it head on.
std::optional<TaskStep> FlierBombTask::ThrowAtTheMovingBombWhereItComesAlongTheFloor(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const RockAt*& fast = fly.mFast;
    s32& fastVX = fly.mFastVX;
    s32& fastVY = fly.mFastVY;

    fly.mHy = 400;
    // (facing right, on the next screen: it is met as it comes along the floor of 455 under it and goes up the
    // column of 834. Met head on along 377 the flying Slig was still on its way there when it went by, i15_s2.)
    // Where it will be t frames on, at 6 a frame: along 455 to 834, then up
    const bool onFloor = fast && fastVX > 0 && std::abs(fastVY) <= 1 && std::abs(fast->mY - 455) <= 6 && fast->mX >= 690 && fast->mX <= 834;
    const bool upColumn = fast && fastVY < 0 && std::abs(fastVX) <= 1 && std::abs(fast->mX - 834) <= 4 && fast->mY > 357;
    if ((onFloor || upColumn) && flown.mCanThrow && !flown.mFacingLeft)
    {
        for (s32 t = 6; t <= 22; t++)
        {
            s32 mx = fast->mX;
            s32 my = fast->mY;
            s32 left = 6 * t;
            if (onFloor)
            {
                const s32 along = std::min(left, 834 - mx);
                mx += along;
                left -= along;
            }
            my -= left;
            if (my < 360)
            {
                break;
            }
            s32 gx = 0;
            s32 gy = 0;
            FlierFlight::GrenadeAt(bx, by + FlierFlight::kBody, false, t, gx, gy);
            s32 ex = 0;
            s32 ey = 0;
            // (on the floor run only: its blast there, 38 up from it, is short of the flying Slig's box over it. Met up the
            // column of 834 at 397, it took the flying Slig at 772 with it, i15_s2. Or the grenade down on the floor by it:
            // its own blast takes it there.)
            const bool meets = std::abs(gx - mx) <= 8 && std::abs(gy - my) <= 10;
            const bool landsBy = gy >= 470 && std::abs(gx - mx) <= 22;
            // (from the floor's height the grenade comes down past 834, i15_s2: so up the column too, from 72 or
            // more off; at 62 off, from 772, the blast took the flying Slig)
            // (from the first screen only, 90 or more off: off the screen shown its grenade still goes off, and the blast
            // missed it nowhere nearer. Not on the floor run: from 737 a grenade at random speed came down 21 past it.)
            if (mx == 834 && meets && gx - bx >= 90 && bx >= 736 &&
                ClearTo(fly, bx, by + FlierFlight::kBody, false, t - 1, ex, ey))
            {
                mInterceptThrown = true;
                mInterceptThrownAt = mInterceptFrames;
                bot.Log("a grenade at the moving bomb at " + std::to_string(fast->mX) + "," + std::to_string(fast->mY) + " from " + std::to_string(bx) + "," + std::to_string(by) + ", to meet it at " + std::to_string(mx) + "," + std::to_string(my) + " in " + std::to_string(t));
                return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
            }
        }
    }
    return std::nullopt;
}

// Through the gap ahead of it at its top speed, to 742,357.
std::optional<TaskStep> FlierBombTask::FlyThroughTheGapAheadOfTheMovingBomb(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const RockAt*& fast = fly.mFast;
    const s32& hy = fly.mHy;

    // (to 728..748 from its left, never pressing left there: pressed left it turns, and turned back it was off the place
    // each time with no throw, i15_s2. Then crept right a tap every other frame, under a pixel a frame stopping dead each
    // time, facing right for the throw, from 86 or more off the column of 834: at 74 and 75 off the bomb's blast,
    // AirExplosion's 60 to either side on its sixth frame, took it.)
    static constexpr s32 kWay[3][2] = {{612, 372}, {700, 372}, {735, 400}};
    while (mInterceptLeg < 2 && std::abs(bx - kWay[mInterceptLeg][0]) <= 12 && std::abs(by - kWay[mInterceptLeg][1]) <= 12)
    {
        mInterceptLeg++;
    }
    const bool slow = std::abs(flown.mVelX100) <= 100 && std::abs(flown.mVelY100) <= 100;
    if (mInterceptLeg == 2 && bx >= 727 && slow)
    {
        if (flown.mVelX100 != 0 || flown.mVelY100 != 0)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        u32 held = by < hy - 3 ? static_cast<u32>(Btn::eDown) : by > hy + 3 ? static_cast<u32>(Btn::eUp) : 0u;
        // (to 739..744: at 732,399 the bomb took it as it turned down at 699,377, 33 across and 32 down, i15_s2; 35 clear of
        // that column, 35 over its floor run of 455, and 90 off the column of 834)
        if (flown.mFacingLeft || (bx < 739 && (mInterceptFrames & 1) == 0))
        {
            held |= static_cast<u32>(Btn::eRight);
        }
        return TaskStep::Do(Prim::Wait(1, held));
    }
    const s32 tx = kWay[mInterceptLeg][0];
    const s32 ty = kWay[mInterceptLeg][1];
    if (mInterceptFrames % 5 == 1)
    {
        bot.Log("to 732,400 from " + std::to_string(bx) + "," + std::to_string(by) + " by " + std::to_string(tx) + "," + std::to_string(ty) + (fast ? ", the bomb at " + std::to_string(fast->mX) + "," + std::to_string(fast->mY) : ""));
    }
    // (its top speed: no cap of kFlierPace here, the bomb is at 6 a frame; braking for each leg: carried on up past the
    // gap's height to 330, it was met on the bomb's way along 313, i15_s2)
    s32 velX = flown.mVelX100;
    s32 velY = flown.mVelY100;
    FlierFlight::Step(velX, velY, mLastHeld);
    mLastHeld = FlierFlight::Steer(flown.mX100 + velX, flown.mY100 + velY, velX, velY, tx, ty);
    if (mInterceptLeg == 2)
    {
        mLastHeld &= ~static_cast<u32>(Btn::eLeft);
    }
    return TaskStep::Do(Prim::Wait(1, mLastHeld));
    return std::nullopt;
}

} // namespace BotAe
