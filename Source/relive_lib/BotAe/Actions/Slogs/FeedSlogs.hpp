#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include <cstdlib>

namespace BotAe {

// A bone thrown to Slogs from over their floor (Domain, StepKind::eFeedSlogs): to the cell, the throw, and until
// the bone is down among them, or a Slog has gone over the plate it was thrown past
class FeedSlogsTask final : public Task
{
public:
    FeedSlogsTask(u32 slog, s32 stand, u32 aim)
        : mSlog(slog)
        , mStand(stand)
        , mKind(static_cast<ThrowSpot::Kind>((aim & 255) / 2))
        , mLeft(aim % 2 == 1)
        , mPlate(static_cast<s32>(aim >> 8))
    {
    }
    // Whether Abe at atX,atY is where another bone is thrown for the Slogs loose on the stretch x1..x2 of the floor at floorY: on that floor (or `dropping`: on a
    // ledge over it about to go down onto it), and up to 100 past the stretch's ends (the lever of 15004 at 37, past the door of 100). Bones are eaten one after
    // the other, each buys one meal.
    static bool AnotherBoneHere(s32 atX, s32 atY, s32 x1, s32 x2, s32 floorY, bool dropping)
    {
        return atX >= x1 - 100 && atX <= x2 + 100 && (std::abs(atY - floorY) <= 10 || dropping);
    }
    // Slogs that are loose, on the stretch x1..x2 of the floor at floorY
    FeedSlogsTask(s32 x1, s32 x2, s32 floorY, s32 stand, u32 aim)
        : FeedSlogsTask(0, stand, aim)
    {
        mDyn = true;
        mPen = {x1, x2, floorY};
    }
    // (how long he is in a hurry once the bone is down)
    void SetRun(s32 frames)
    {
        mRun = frames;
    }
    // The frames of hurry (Bot::RunFor) a bone thrown to Slogs buys: their eating time for each bone that lies on their
    // floor, this one counted (one is eaten after the other); 200 with them out of their stretch after him.
    static s32 RunFrames(s32 eatTime, s32 lying, bool out);
    ~FeedSlogsTask() override;
    std::string Name() const override
    {
        return mDyn ? "Throw a bone to the Slogs that are loose" : "Throw a bone to Slog#" + std::to_string(mSlog);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    // (a step along the floor it is thrown from has failed: the way there is gone by as ever)
    bool mStepFailed = false;
    // (thrown short of where he was to throw from, at a Slog that was awake on the way)
    bool mAtSlog = false;
    s32 mNoThrows = 0;
    u32 mSlog;
    bool mDyn = false;
    std::array<s32, 3> mPen = {};
    s32 mRun = 55;
    s32 mStand;
    ThrowSpot::Kind mKind;
    bool mLeft;
    // The switch of a plate the bone is thrown past, for a Slog to step on (0: none)
    s32 mPlate;
    std::unique_ptr<GoToTask> mGo;
    bool mInHand = false;
    // The cell on the Slogs' floor he goes down to from where he throws (-1: none, or not asked yet), and the
    // way there as it is asked when it would go
    bool mAsked = false;
    s32 mDown = -1;
    std::unique_ptr<GoToTask> mLeap;
    s32 mLeapWaits = 0;
    // The bones he had before the throw (-1: not thrown yet), and the frames since
    s32 mHad = -1;
    s32 mFrames = 0;
};

} // namespace BotAe
