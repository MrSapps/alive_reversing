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

// The moving bombs the invisible switches on the way to lever 61 set going: set going on purpose with the flying Slig
// out of its way until it is past.
std::optional<TaskStep> FlierBombTask::KeepOutOfTheWayOfTheMovingBombsOfTheInvisibleSwitches(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const SligAt*& live = fly.mLive;

    // (then the moving bombs the invisible switches on the way to lever 61 set going, each set going on purpose with the
    // flying Slig out of its way until it is past. The one of 715,318 (sw75; switch 778..829,301..384) goes along 319, down to
    // 340 and through the tunnel of 834..950 to the column of 929 at 4.7 a frame: it caught the flying Slig, at 3, at 930,340,
    // i15_s2; set going from under its switch, the flying Slig under the tunnel's track. The one of 974,314 (sw76; switch
    // 874..1024,382..403 after the tunnel) comes down the column of 975 and goes off right along 441: it met the flying Slig
    // going down by it; set going from the tunnel's end, which it keeps 50 off.)
    struct TrapStep final
    {
        s32 mX;
        s32 mY;
        // 0: go there; 1: there until the switch is on; 2: there until the bomb is past
        s32 mKind;
    };
    struct Trap final
    {
        s32 mParkX;
        s32 mParkY;
        s32 mSwitch;
        s32 mPastX;
        s32 mPastY;
        TrapStep mSteps[4];
        s32 mCount;
    };
    static constexpr Trap kTraps[2] = {
        {715, 318, 75, 925, 420, {{812, 425, 0}, {812, 358, 1}, {812, 432, 2}, {0, 0, 0}}, 3},
        {974, 314, 76, 1060, 430, {{812, 341, 0}, {925, 341, 0}, {925, 374, 1}, {925, 341, 2}}, 4},
    };
    if (mPhase75 > 0)
    {
        const s32 trapIdx = (mPhase75 - 1) / 10;
        const s32 stepIdx = (mPhase75 - 1) % 10;
        const Trap& trap = kTraps[trapIdx];
        const TrapStep& step = trap.mSteps[stepIdx];
        bool live = false;
        s32 best = 16;
        for (const RockAt& m : world.mAeMovingBombs)
        {
            const s32 d = std::abs(m.mX - mBomb75X) + std::abs(m.mY - mBomb75Y);
            if (m.mMotion == 0 && !m.mHalf && d < best)
            {
                best = d;
                mBomb75NextX = m.mX;
                mBomb75NextY = m.mY;
                live = true;
            }
        }
        if (live)
        {
            mBomb75X = mBomb75NextX;
            mBomb75Y = mBomb75NextY;
        }
        mPhase75Frames++;
        bool next = false;
        if (step.mKind == 0)
        {
            next = std::abs(bx - step.mX) <= 8 && std::abs(by - step.mY) <= 8;
        }
        else if (step.mKind == 1)
        {
            if (world.Switch(trap.mSwitch) != 0 || mPhase75Frames > 120)
            {
                bot.Log("the invisible switch of " + std::to_string(trap.mSwitch) + (world.Switch(trap.mSwitch) != 0 ? " on" : " not on") + " from " + std::to_string(bx) + "," + std::to_string(by) + ": out of the way of its moving bomb, at " + std::to_string(mBomb75X) + "," + std::to_string(mBomb75Y));
                next = true;
            }
        }
        else if (!live || (mBomb75X >= trap.mPastX && mBomb75Y >= trap.mPastY) || mPhase75Frames > 400)
        {
            bot.Log("the moving bomb of " + std::to_string(trap.mSwitch) + (!live ? " gone" : " past, at " + std::to_string(mBomb75X) + "," + std::to_string(mBomb75Y)));
            next = true;
        }
        if (next)
        {
            mPhase75Frames = 0;
            if (stepIdx + 1 < trap.mCount)
            {
                mPhase75++;
            }
            else
            {
                // The next trap whose bomb is still parked, or on for the lever
                mPhase75 = 0;
                for (s32 t = trapIdx + 1; t < 2 && mPhase75 == 0; t++)
                {
                    for (const RockAt& m : world.mAeMovingBombs)
                    {
                        if (m.mMotion == 0 && !m.mHalf && std::abs(m.mX - kTraps[t].mParkX) <= 20 && std::abs(m.mY - kTraps[t].mParkY) <= 20 && world.Switch(kTraps[t].mSwitch) == 0)
                        {
                            mPhase75 = t * 10 + 1;
                            mBomb75X = m.mX;
                            mBomb75Y = m.mY;
                        }
                    }
                }
                bot.Log(mPhase75 != 0 ? "on to the moving bomb of " + std::to_string(kTraps[(mPhase75 - 1) / 10].mSwitch) : std::string("the moving bombs on the way are past: on for the lever"));
                if (mPhase75 == 0)
                {
                    mInterceptFrames = 400;
                    mState = FlierStage::eFindTheWay;
                    mLegFrames = 0;
                    mWay.clear();
                    mCorner = 0;
                }
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        s32 velX = flown.mVelX100;
        s32 velY = flown.mVelY100;
        FlierFlight::Step(velX, velY, mLastHeld);
        mLastHeld = FlierFlight::Steer(flown.mX100 + velX, flown.mY100 + velY, velX, velY, step.mX, step.mY);
        return TaskStep::Do(Prim::Wait(1, mLastHeld));
    }
    return std::nullopt;
}

} // namespace BotAe
