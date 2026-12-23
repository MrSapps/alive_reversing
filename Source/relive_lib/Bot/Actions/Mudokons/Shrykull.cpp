#include <cmath>
#include "../TaskBase.hpp"
#include "Shrykull.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace Bot {

ShrykullTask::~ShrykullTask() = default;

TaskStep ShrykullTask::Next(Bot& bot, const std::string& lastFailed)
{
    const AbeState& abe = bot.Abe();
    const World& world = bot.GetWorld();
    if (mChanted)
    {
        // (until he is himself again: the power is gone with the chant)
        if (abe.Settled() && !Has(world))
        {
            // (with the ring: the moving bombs on his screen gone, or it didn't reach them, and that is no way to do it)
            s32 left = 0;
            for (const RockAt& bomb : mRing ? world.mMovingBombs : NoneOf<RockAt>())
            {
                left += bot.Nav().CameraOf(bomb.mX, bomb.mY) == bot.Nav().CameraOf(abe.mX, abe.mY - 5) ? 1 : 0;
            }
            if (mRing && mBombsBefore > 0 && left >= mBombsBefore)
            {
                return TaskStep::Failed("the ring's pulse didn't reach the moving bombs");
            }
            return TaskStep::Done();
        }
        if (++mWaits > 150)
        {
            return TaskStep::Failed(mRing ? "the ring's power wasn't used" : "he didn't turn back from the Shrykull");
        }
        return TaskStep::Do(Prim::Wait(4));
    }
    if (!Has(world))
    {
        return TaskStep::Failed(mRing ? "he hasn't the ring's power" : "he hasn't the Shrykull's power");
    }
    // (with the ring: moving bombs on his floor near him, ones his coming has set going, are chanted at there and then,
    // wherever on the way he is, once the pulse would meet each of them far enough off. They are quicker than he is:
    // Scrabania's path 2, the one by the lever of 58, is on him some 25 frames after he steps onto its floor; the two
    // the sentry's lever of 41 sets going come round over the lift's platform, "when both mines are together on the
    // right furthest from you chant to blow them up")
    const BombTime time = Bombs(bot);
    if (time == BombTime::eNow || (time == BombTime::eWait && mBombWaits >= 1200))
    {
        mGo.reset();
        return Chant(bot);
    }
    if (time == BombTime::eWait)
    {
        mGo.reset();
        mBombWaits++;
        return TaskStep::Do(Prim::Wait(1));
    }
    TaskStep step;
    if (!RunGo(mGo, bot, lastFailed, step))
    {
        return step;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        return step;
    }
    if (bot.AbeNode() != mNode)
    {
        if (++mTries > 3)
        {
            return TaskStep::Failed("can't get to where he chants from");
        }
        mGo = GoToNode(mNode);
        return Next(bot, "");
    }
    // (with the ring, a moving bomb on his screen out of its reach is waited for a while to come, then chanted at all
    // the same)
    for (const RockAt& bomb : mRing && mBombWaits < 1200 ? world.mMovingBombs : NoneOf<RockAt>())
    {
        if (bomb.mHalf == abe.mHalfScale && bot.Nav().CameraOf(bomb.mX, bomb.mY) == bot.Nav().CameraOf(abe.mX, abe.mY - 5))
        {
            mBombWaits++;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    return Chant(bot);
}

ShrykullTask::BombTime ShrykullTask::Bombs(Bot& bot)
{
    const AbeState& abe = bot.Abe();
    const World& world = bot.GetWorld();
    if (!mRing || mBombsFrame == abe.mFrame)
    {
        return mBombTime;
    }
    mBombsFrame = abe.mFrame;
    // The pulse goes out some 6.3 a frame from the chant's press (measured: the one by the lever of 58 went up 101 off,
    // 16 frames after); one that goes up nearer than 100 gets him with it (AirExplosion's 60 either way of it, and his
    // own width, World::kBombClear)
    const s32 kPulse10 = 63;
    const s32 kClear = World::kBombClear;
    const s32 kNear = 260;
    mBombTime = BombTime::eNone;
    bool tooNear = false;
    for (const RockAt& bomb : world.mMovingBombs)
    {
        const s32 d = std::abs(bomb.mX - abe.mX);
        if (bomb.mHalf != abe.mHalfScale || std::abs(bomb.mY - abe.mY) >= 100 || d > kNear)
        {
            continue;
        }
        // (how fast it comes at him: from where it was the frame before. One that stands still is the plan's, which
        // chants three cells or more off it, Domain's ring blasts)
        s32 closing = 0;
        bool moved = false;
        for (const RockAt& was : mBombsSeen)
        {
            if (std::abs(was.mX - bomb.mX) < 30 && std::abs(was.mY - bomb.mY) < 20)
            {
                closing = std::abs(was.mX - abe.mX) - d;
                moved = was.mX != bomb.mX || was.mY != bomb.mY;
            }
        }
        if (!moved)
        {
            continue;
        }
        const s32 meet = closing * 10 > -kPulse10 ? d * kPulse10 / (kPulse10 + closing * 10) : kNear;
        // (one near him is let go by over his head, not chanted at: it goes up by him. Scrabania's path 2, the two going
        // round over the lift's platform, chanted at 57 off.)
        tooNear = tooNear || meet < kClear;
        mBombTime = BombTime::eNow;
    }
    if (mBombTime == BombTime::eNow && tooNear)
    {
        mBombTime = BombTime::eWait;
    }
    mBombsSeen = world.mMovingBombs;
    return mBombTime;
}

bool ShrykullTask::CutsIn(Bot& bot)
{
    return !mChanted && Bombs(bot) != BombTime::eNone;
}

TaskStep ShrykullTask::Chant(Bot& bot)
{
    const AbeState& abe = bot.Abe();
    const World& world = bot.GetWorld();
    if (abe.mMove == Move::eCrouch)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    mBombsBefore = 0;
    for (const RockAt& bomb : mRing ? world.mMovingBombs : NoneOf<RockAt>())
    {
        mBombsBefore += bot.Nav().CameraOf(bomb.mX, bomb.mY) == bot.Nav().CameraOf(abe.mX, abe.mY - 5) ? 1 : 0;
    }
    bot.Log(mRing ? "chanting with the ring's power" : "chanting as the Shrykull");
    mChanted = true;
    return TaskStep::Do(Prim::Wait(20, Btn::eChant));
}

} // namespace Bot
