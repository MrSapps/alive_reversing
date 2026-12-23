#include "Table.hpp"
#include <cstdlib>

namespace BotAe {

static constexpr s32 kMostWalks = 3;
static constexpr s32 kAsksForHimToTurnBack = 150;
static constexpr s32 kMostBombWaits = 1200; // for a bomb to come within the pulse's reach
static constexpr s32 kPulseSpeed10 = 63;    // tenths of a unit a frame (measured: a bomb 101 off went up 16 frames after the chant)
static constexpr s32 kBombReach = 260;

// The moving bombs near him that come at him, seen once a frame: when the pulse of a chant would meet them far enough off, and when
// one would go up too near him. Only the ring's chant looks at them.
class MovingBombWatch final
{
public:
    explicit MovingBombWatch(bool looksAtThem)
        : mLooksAtThem(looksAtThem)
    {
    }

    enum class Time : u8
    {
        eNone,
        eNow,
        eWait
    };

    Time WhenToChant(const WorldView& world)
    {
        const AbeState& abe = world.Abe();
        if (!mLooksAtThem || mFrame == abe.mFrame)
        {
            return mTime;
        }
        mFrame = abe.mFrame;
        mTime = Time::eNone;
        bool tooNear = false;
        for (const RockAt& bomb : world.MovingBombs())
        {
            const s32 distance = std::abs(bomb.mX - abe.mX);
            if (bomb.mHalf != abe.mHalfScale || std::abs(bomb.mY - abe.mY) >= 100 || distance > kBombReach || !HasMoved(bomb, abe.mX, distance))
            {
                continue;
            }
            const s32 meet = mClosing * 10 > -kPulseSpeed10 ? distance * kPulseSpeed10 / (kPulseSpeed10 + mClosing * 10) : kBombReach;
            tooNear = tooNear || meet < World::kBombClear;
            mTime = Time::eNow;
        }
        mTime = mTime == Time::eNow && tooNear ? Time::eWait : mTime;
        mSeen = world.MovingBombs();
        return mTime;
    }

    // Moving bombs on his screen (sameScale: only those at his scale)
    s32 OnHisScreen(const WorldView& world, bool sameScale) const
    {
        const AbeState& abe = world.Abe();
        s32 count = 0;
        for (const RockAt& bomb : mLooksAtThem ? world.MovingBombs() : std::vector<RockAt>())
        {
            const bool onScreen = world.Map().CameraOf(bomb.mX, bomb.mY) == world.Map().CameraOf(abe.mX, abe.mY - 5);
            count += onScreen && (!sameScale || bomb.mHalf == abe.mHalfScale) ? 1 : 0;
        }
        return count;
    }

private:
    // Where it was the frame before says how fast it comes at him (mClosing); one that stands still is the plan's, not this one's
    bool HasMoved(const RockAt& bomb, s32 abeX, s32 distance)
    {
        bool moved = false;
        mClosing = 0;
        for (const RockAt& was : mSeen)
        {
            if (std::abs(was.mX - bomb.mX) < 30 && std::abs(was.mY - bomb.mY) < 20)
            {
                mClosing = std::abs(was.mX - abeX) - distance;
                moved = was.mX != bomb.mX || was.mY != bomb.mY;
            }
        }
        return moved;
    }

    bool mLooksAtThem;
    std::vector<RockAt> mSeen;
    u32 mFrame = 0;
    Time mTime = Time::eNone;
    s32 mClosing = 0;
};

// Chant from a cell with a power he has (the Shrykull's, or the ring's), and wait until he is himself again. With the ring, moving bombs
// on his screen are chanted at as they come.
class Chant final : public Action
{
public:
    Chant(Cell chantFrom, Power power)
        : mChantFrom(chantFrom)
        , mPower(power)
        , mBombs(power == Power::eRing)
    {
    }

    std::string Name() const override
    {
        return std::string(mPower == Power::eRing ? "Chant with the ring" : "Chant as the Shrykull") + " from cell " + std::to_string(mChantFrom);
    }
    // The zap reflex cuts in on a chant that is still on its way to its cell, not on one he has got to, nor on one with the ring
    bool IsUsingUpAPower(Cell abeCell) const override
    {
        return mPower == Power::eRing || abeCell == mChantFrom;
    }
    bool WantsTheMoveInProgressStopped(const WorldView& world) override
    {
        return !mChanted && mBombs.WhenToChant(world) != MovingBombWatch::Time::eNone;
    }

    Step Next(ActionContext& context) override
    {
        const WorldView& world = context.World();
        if (mChanted)
        {
            return WaitToBeHimself(world);
        }
        if (!world.HasPower(mPower))
        {
            return Step::Failed(FailWhy::eOther, mPower == Power::eRing ? "he hasn't the ring's power" : "he hasn't the Shrykull's power");
        }
        const MovingBombWatch::Time time = mBombs.WhenToChant(world);
        if (time == MovingBombWatch::Time::eNow || (time == MovingBombWatch::Time::eWait && mBombWaits >= kMostBombWaits))
        {
            mWalk.Forget();
            return ChantNow(context, world);
        }
        if (time == MovingBombWatch::Time::eWait)
        {
            mWalk.Forget();
            mBombWaits++;
            return Step::Play(AbeInput::Wait(1));
        }
        // (a walk that is under way is finished, where he stands in the cell or not yet)
        if (mWalk.UnderWay() || world.AbeCell() != mChantFrom)
        {
            if (!mWalk.UnderWay() && ++mWalks > kMostWalks)
            {
                return Step::Failed(FailWhy::eOther, "can't get to where he chants from");
            }
            const Step walked = context.WalkTo(mWalk, {AbeIsAt(mChantFrom)}, 0, true);
            return walked.IsDone() ? Next(context) : walked;
        }
        // A bomb on his screen out of the pulse's reach is waited for a while to come, then chanted at all the same
        if (mBombWaits < kMostBombWaits && mBombs.OnHisScreen(world, true) > 0)
        {
            mBombWaits++;
            return Step::Play(AbeInput::Wait(1));
        }
        return ChantNow(context, world);
    }

private:
    Step ChantNow(ActionContext& context, const WorldView& world)
    {
        if (world.Abe().mMove == Move::eCrouch)
        {
            return Step::Play(AbeInput::Press(Btn::eUp));
        }
        if (!world.Abe().Settled())
        {
            return Step::Play(AbeInput::Wait(1));
        }
        mBombsBefore = mBombs.OnHisScreen(world, false);
        context.Log(mPower == Power::eRing ? "chanting with the ring's power" : "chanting as the Shrykull");
        mChanted = true;
        return Step::Play(AbeInput::Wait(20, Btn::eChant));
    }

    // The power is gone with the chant; moving bombs that are all still there mean the pulse did not reach them
    Step WaitToBeHimself(const WorldView& world)
    {
        if (world.Abe().Settled() && !world.HasPower(mPower))
        {
            const bool bombsStayed = mBombsBefore > 0 && mBombs.OnHisScreen(world, false) >= mBombsBefore;
            return bombsStayed ? Step::Failed(FailWhy::eOther, "the ring's pulse didn't reach the moving bombs") : Step::Done();
        }
        if (++mWaits > kAsksForHimToTurnBack)
        {
            return Step::Failed(FailWhy::eOther, mPower == Power::eRing ? "the ring's power wasn't used" : "he didn't turn back from the Shrykull");
        }
        return Step::Play(AbeInput::Wait(4));
    }

    Cell mChantFrom;
    Power mPower;
    Walk mWalk;
    MovingBombWatch mBombs;
    bool mChanted = false;
    s32 mWalks = 0;
    s32 mWaits = 0;
    s32 mBombsBefore = 0;
    s32 mBombWaits = 0;
};

std::unique_ptr<Action> MakeChant(Cell cell, Power power)
{
    return std::make_unique<Chant>(cell, power);
}

} // namespace BotAe
