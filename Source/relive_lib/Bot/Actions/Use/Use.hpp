#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Moves/RunJumpUpAndRunOff.hpp"

namespace Bot {

// Pull a lever or a ring, or turn a wheel, until its switch is what was wanted
class UseTask final : public Task
{
public:
    // AO: whether a sweep comes down on him stood at this cell within the frames of a pull (Abe's box, by its middle or
    // with the margin GoTo uses)
    static bool SweptUseCell(const NavGraph& nav, const std::vector<SweepAt>& sweeps, s32 node, s32 frames);
    // AO: the side of a lever to pull it from (-1 left, 1 right): the one asked for, or the other where a sweep comes down on
    // the cell of the one asked for and not on the other's
    static s32 SweepFreeSide(const NavGraph& nav, const std::vector<SweepAt>& sweeps, const Entity& lever, s32 side);
    UseTask(u32 entityId, s32 wantValue)
        : mEntity(entityId)
        , mWant(wantValue)
    {
    }
    std::string Name() const override
    {
        return "Use #" + std::to_string(mEntity);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The switch he has just set is the input of a clock (TimerTrigger) whose output has not followed yet: how
    // many frames it takes at most, 0 when nothing is owed. Such a clock runs only while its screen is shown: the
    // boilers of Bonewerkz, "turn the wheel ... then wait until the door opens".
    // a switch logic with a clock hangs on the switch: what the lever sets is timed
    static bool SetsAClock(const World& world, s32 sw);
    static s32 ClockOwed(const World& world, s32 sw, s32 want);
    // A lever: the side to stand on, if there is room there (-1 left of it, 1 right)
    void SetSide(s32 side)
    {
        mSide = side;
        mSideAsked = true;
    }
    // AE: which side of a lever to pull it from, by the frames from where he is. Each side's way ends in some cells walked (3 frames
    // to set off and 9 a cell), arriving facing a way, and a turn (10) if the pull needs the other: a lever is pulled from the
    // side he arrives on. The side asked for (-1 or 1) wins a tie.
    struct SideWay final
    {
        s32 mCells = 0;
        // (the walk goes the other way from the one he faces as it begins: a turn first, as after a drop run off the end the wrong way)
        bool mTurnFirst = false;
        bool mArrivesFacingLeft = false;
        bool mPullFacingLeft = false;
    };
    static s32 SideByFrames(const SideWay& left, const SideWay& right, s32 asked);
    // The walk a way ends in: the cells walked after its last edge that is not a walk, and the way he faces then (the last edge's, or
    // as he is when the way is no edge long)
    static SideWay EndOfWay(const NavGraph& nav, const std::vector<s32>& path, bool facingLeftNow, bool pullFacingLeft);
    // The side to use it from, whatever side he comes from
    void FixSide(s32 side)
    {
        mSide = side;
        mSideChosen = true;
    }
    // Not waiting for the lift it sends for to be there (AO: it brings a Slig, chanted at as it comes)
    void NoLiftWait()
    {
        mNoLiftWait = true;
    }
    // What to hold as he lands, where using it drops him (a lock that opens the trap door he stands on)
    void SetAfter(u32 bits)
    {
        mAfter = bits;
    }
    // A ring: pulled facing this way (-1 left, 1 right), with that way and run held as he comes down, so that he lands into
    // a run (TimedDoorTask: through a trap door it opens that shuts by itself)
    void SetLandRun(s32 way)
    {
        mLandRun = way;
    }
    // A lever he falls through a door it opens after: these buttons held as he lands (the walk out of the landing, no stand)
    void SetLandBits(u32 bits)
    {
        mLandBits = bits;
    }
    // A lever pulled only once this says now, stood at it and facing it (a thing it drops timed to land on a Slig)
    // (and when it is to be used that many frames from now, for a way to it timed to that: SetWhenAhead)
    void SetWhenAhead(std::function<bool(const Bot& bot, s32 ahead)> when)
    {
        mWhenAhead = when;
    }
    void SetWhen(std::function<bool(const Bot& bot)> when)
    {
        mWhen = std::move(when);
    }
    // Whether the thing lever drops lands on Slig sligId if the lever is pulled now (Domain's eSmashSlig)
    // (ahead: as it will be if pulled that many frames from now)
    static bool DropLandsOn(const Bot& bot, u32 lever, u32 sligId, s32 ahead = 0);

private:
    bool mMissLogged = false;
    s32 mScrabWaits = 0;
    u32 mEntity;
    s32 mWant;
    s32 mSide = -1;
    bool mSideAsked = false;
    // AE: a word to the secret's Mudokons being said before the pull
    std::unique_ptr<Task> mWord;
    bool mSideRuled = false;
    bool mSideByFrames = false;
    bool mSideChosen = false;
    // (AO: a lever that lets a chasing Slig out beside it: off at a run that way at once after the pull, -1 left, 1 right)
    s32 mRunOff = 0;
    bool mPulled = false;
    // (AO: a lever that sets a flying mine going round its floor, pulled from under a hoist: the hoists to climb at once
    // after the pull, and whether the pull is done)
    s32 mClimbs = 0;
    bool mClimbing = false;
    s32 mClimbFrames = 0;
    std::unique_ptr<RunOffTask> mRunning;
    u32 mAfter = 0;
    s32 mLandRun = 0;
    u32 mLandBits = 0;
    std::unique_ptr<GoToTask> mGo;
    bool mArrived = false;
    s32 mTries = 0;
    bool mLooking = false;
    s32 mLookTaps = 0;
    s32 mDucks = 0;
    // AO, saving them: the times he stepped out from under a sweep before the pull, to come back timed (UseTask::SweptUseCell)
    s32 mSawSteps = 0;
    s32 mClockWaits = 0;
    bool mNoLiftWait = false;
    s32 mLiftWaits = 0;
    std::function<bool(const Bot& bot)> mWhen;
    std::function<bool(const Bot& bot, s32 ahead)> mWhenAhead;
    // (gone to the lever from a cover by it, timed, at a sneak: pulled at once there, and back into that cover after)
    bool mTimedIn = false;
    s32 mCoverNode = -1;
    s32 mCoverBack = 0;
    bool mBackToCover = false;
    s32 mWhenWaits = 0;
    // (frames waited for the Sligs in the background to look away for the pull, and times back into cover from it)
    s32 mZPullWaits = 0;
    // (frames crouched for a flying mine to go by before the pull, the Barracks)
    s32 mMineWaits = 0;
    s32 mZHides = 0;
};

} // namespace Bot
