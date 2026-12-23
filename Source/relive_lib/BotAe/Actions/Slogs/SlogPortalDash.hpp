#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AO, saving them: into a bird portal of his on the floor of a Slog that keeps to it (awake, not after him: it reacts to speech
// only), from a ledge over that floor. Measured (research/sy4_hand/m28): chanted from the far end of the ledge, the portal opens
// and the Slog, angered, runs under him and parks within 13 px of where he stood, and does not move on after: then a hop off the
// lip to the floor, run held through the landing, a turn, and a running jump into the portal from 62 px before it (jumped from 5460 it also got in, but the Slog decides to chase on a tick of about 8 frames, when he is on its floor within about 65 px: in the air by then it does not): in it 30
// frames after the hop, the Slog had not started. The Stock Yards' path 4, Slog#13003 and portal 13000.
class SlogPortalDashTask final : public Task
{
public:
    SlogPortalDashTask(std::string name, u32 slog, s32 portalEdge, s32 hopEdge, s32 chant, s32 drawDown = -1, s32 drawUp = -1)
        : mName(std::move(name))
        , mSlog(slog)
        , mPortalEdge(portalEdge)
        , mHopEdge(hopEdge)
        , mChant(chant)
        , mDrawDown(drawDown)
        , mDrawUp(drawUp)
    {
    }
    ~SlogPortalDashTask() override;
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Take-off: this many px before the portal's x
    static constexpr s32 kTakeoffBefore = 62;
    // Frames from the chant's end until the Slog has calmed down
    static constexpr s32 kCalmAfterChant = 75;

private:
    std::string mName;
    u32 mSlog = 0;
    s32 mPortalEdge = -1;
    s32 mHopEdge = -1;
    // The cell the portal is chanted open from (-1: the far end of the perch's ledge)
    s32 mChant = -1;
    // The running jump down onto the Slog's floor and the one up onto the perch the hop is from, when the Slog is drawn there first (-1: none)
    s32 mDrawDown = -1;
    s32 mDrawUp = -1;
    bool mReChanted = false;
    std::unique_ptr<GoToTask> mGo;
    // -1 the two running jumps of the draw, -2 on up and the Slog to park under him there
    // 0 to the chant cell, 1 chanting, 2 waiting for the Slog to park, 3 to the lip, 4 hopped (run held), 5 at the running jump
    s32 mPhase = 0;
    s32 mChants = 0;
    s32 mParkWaits = 0;
    s32 mSteady = 0;
    s32 mLastSlogX = -100000;
    s32 mFrames = 0;
    s32 mPortalX = 0;
    s32 mFar = -1;
};

} // namespace BotAe
