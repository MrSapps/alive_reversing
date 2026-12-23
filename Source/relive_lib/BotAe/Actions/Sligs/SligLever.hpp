#pragma once
#include "../TaskBase.hpp"
#include "FlierBomb.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// In a Glukkon: go to the cell mStand by a lever, call for help, have the Slig that comes come to it and say "Do
// it", which has a Slig that listens pull the lever a cell from it
class SligLeverTask final : public Task
{
public:
    SligLeverTask(u32 lever, s32 stand, s32 from = -1)
        : mLever(lever)
        , mStand(stand)
        , mFrom(from)
    {
    }
    std::string Name() const override
    {
        return "Have a Slig pull Lever#" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    bool SligIntoHole(Bot& bot, const Entity& lever, const GlukkonAt& me, TaskStep& step);

    u32 mLever;
    s32 mStand;
    // The cell he takes the Glukkon over from (-1: where he is)
    s32 mFrom;
    bool mWasKnown = false;
    bool mWas = false;
    s32 mLost = 0;
    // Frames with no Slog about since the lever, and how many of them say the lever's Slogs are all dead
    s32 mClear = 0;
    static constexpr s32 kSlogsGone = 200;
    // The frames an order to shoot takes to run out: 33 until the Slig shoots at the latest, and 15 of that
    static constexpr s32 kLastShots = 50;
    std::unique_ptr<GoToTask> mGo;
    bool mPerched = false;
    // The gate its lever opens on Sligs that are then shot as they come through (0: none)
    s32 mGateX = 0;
    bool mStandSet = false;
    GlukkonOrders mOrdersGiven;
    s32 mChanted = 0;
    s32 mFrames = 0;
    // Frames until the next thing is said, and what was said last (0 nothing, 1 help, 2 hey, 3 come here, 4 do it)
    s32 mQuiet = 0;
    // (AE, saving them: the x of the Slig last said to be shut off from the lever)
    s32 mShutSaid = -1;
    // the frame the Slig it waits on was last said (log only)
    s32 mWaitSaidFrame = -1;
    s32 mSaid = 0;
    s32 mOrders = 0;
    // (AE, saving them, the Brewery: the Slig a trap door of the lever drops onto the Glukkon's floor, called after it
    // over an open trap door with a death drop under it, SligLeverTask: where it stands for that (0: none), and how far)
    bool mHoleSet = false;
    s32 mHoleX = 0;
    s32 mHoleY = 0;
    s32 mHolePhase = 0;
    s32 mHoleFrames = 0;
    s32 mHoleSaidAt = -1000;
    // (and where it stands to call it down through the lever's trap door first, past it on its floor, and that door's y)
    s32 mDropX = 0;
    s32 mDropY = 0;
};

} // namespace BotAe
