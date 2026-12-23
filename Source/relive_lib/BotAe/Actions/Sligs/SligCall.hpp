#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// A lever that makes a Slig level with him (StepKind::eSligCall, Domain::SligCallLedge): pulled, then at a run to
// the foot of the hoist up to the Slig's floor and up to hang there until the Slig has walked off it, up, the
// Slig taken over, a lever pulled with it if one is given, and burst.
class SligCallTask final : public Task
{
public:
    // kill: the Greeters and Slogs it is to shoot (the Brewery, saving them: Domain's GasHazards). The Greeters
    // before the lever, the Slogs after it (they are behind the gate it opens), "Look out!" said before it.
    // pullFirst: the Greeters are behind the gate the lever opens: pulled first, then shot.
    SligCallTask(u32 lever, u32 slig, u32 pull, std::vector<u32> kill = {}, bool pullFirst = false)
        : mLever(lever)
        , mSlig(slig)
        , mPullLever(pull)
        , mKill(std::move(kill))
        , mPullFirst(pullFirst)
    {
    }
    ~SligCallTask() override;
    std::string Name() const override
    {
        return "Call Slig#" + std::to_string(mSlig) + " with Lever#" + std::to_string(mLever);
    }
    // Hanging under the floor it came down on, it is still on that floor after a while (the Brewery's path 18): let go
    // and hang again, at most three times
    static bool SligStaysOver(s32 sligY, s32 floorY, bool half, s32 waited, s32 rehangs);
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    u32 mSlig;
    u32 mPullLever;
    // 0 to the lever, 1 the lever, 2 to the hoist and up to hang, 3 hanging until the Slig is off its floor, 4 up, 5 the chant,
    // 6 as the Slig, 7 the burst
    s32 mPhase = 0;
    s32 mNode = -1;
    s32 mTries = 0;
    s32 mWaits = 0;
    s32 mFrames = 0;
    s32 mPulls = 0;
    s32 mPullWait = 0;
    s32 mShootFrames = 0;
    s32 mRehangs = 0;
    bool mDropping = false;
    bool mTapped = false;
    std::unique_ptr<GoToTask> mGo;
    std::vector<u32> mKill;
    bool mPullFirst = false;
    bool mSlogsLeft = false;
    // (phase 9: the Slogs shot after the lever; the "Look out!"s said, and the frames to wait after one)
    s32 mSlogFrames = 0;
    s32 mLookOuts = 0;
    s32 mLookOutWait = 0;
    bool mWarned = false;
    // (AO: the frame of the last "look out", its key held through the speak motion: ClearSligTask::LookOutHeld)
    s32 mLookOutAt = -100000;

public:
    // (how far up a Slig's gun is, Slig_Shoot: its bullet shells start 24 up, z18/runs/pd2)
    static constexpr s32 kSligGunUp = 24;
    // No Mudokon standing in the way of a shot along the floor at targetX: Zulag 4's Slogs
    static bool SligShotClearOfMudokons(const World& world, const SligAt& me, s32 targetX, s32 toEdge);
};

} // namespace BotAe
