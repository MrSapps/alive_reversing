#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// An electric wall has come on across the floor a Slig walks (Domain, StepKind::eZapWait): where he is, until it
// has walked into it
class ZapWaitTask final : public Task
{
public:
    explicit ZapWaitTask(u32 slig)
        : mSlig(slig)
    {
    }
    std::string Name() const override
    {
        return "Wait for the wall to get Slig#" + std::to_string(mSlig);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSlig;
    s32 mWaits = 0;
    s32 mOrders = 0;
};

// AE, saving them, the Brewery's path 5 (Zulag 6): lever mLever, whose electric wall at x mWallX only flashes on, pulled over and
// over, each pull timed to Slig mSlig's walk through the wall, until the Slig is dead: "Pull the lever repeatedly until you hear
// the Slig above get zapped" (Domain's zap waits)
class ZapPulseTask final : public Task
{
public:
    ZapPulseTask(u32 lever, u32 slig, s32 wallX)
        : mLever(lever)
        , mSlig(slig)
        , mWallX(wallX)
    {
    }
    ~ZapPulseTask() override;
    std::string Name() const override
    {
        return "Pulse Lever#" + std::to_string(mLever) + " to zap Slig#" + std::to_string(mSlig);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Whether a pull started now has the wall on while the Slig at x, facing left or not and walking or not, is in it
    // (the frames from the press to the wall on: lead)
    static bool PullNow(s32 sligX, bool facingLeft, bool walking, s32 wallX, s32 lead);

private:
    u32 mLever;
    u32 mSlig;
    s32 mWallX;
    std::unique_ptr<GoToTask> mGo;
    // (the hand stone by the lever looked into first: its pictures put the wall's screen up, which makes the wall, and it
    // stays once he is back. Off its screen since he came, there is none: Path::Loader makes what is on the screen shown)
    bool mLooked = false;
    // (0 to it, 1 up pressed, then taps through its pictures, one every 40 frames or so, until he is back)
    s32 mLookStep = 0;
    s32 mLookTaps = 0;
    bool mLookTapNext = false;
    // 0 to the lever, 1 at it for the moment, 2 watching what a pull did
    s32 mPhase = 0;
    s32 mPulls = 0;
    s32 mFrames = 0;
    s32 mWatch = 0;
    s32 mTries = 0;
    // (the frames from the press to the wall on that the pulls are timed with, as measured once one is seen; the frame and
    // the Slig's x of the last press; the frame the wall was seen on after it)
    s32 mLead = 3;
    s32 mPressAt = -1;
    s32 mPressX = 0;
    s32 mOnAt = -1;
};

} // namespace BotAe
