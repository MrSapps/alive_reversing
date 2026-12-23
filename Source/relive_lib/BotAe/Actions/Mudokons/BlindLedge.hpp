#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AE, saving them, FeeCo's path 5 (the Main Lobby, last time): the blind Mudokons mMuds on the ledge at 620 called down off it,
// one at a time,
// over the lift of 1975..2051 (brought down to 720 first) to the floor of 1912..1962,720: hello and follow me from the cell
// mCall on that lift, facing it, then to the cell mStage, and wait (Domain's FeecoBlindLedge). One left standing on the lift
// is called on to the floor the same way from the cell left of it.
class BlindLedgeTask final : public Task
{
public:
    BlindLedgeTask(std::vector<u32> muds, s32 stage, s32 call)
        : mMuds(std::move(muds))
        , mStage(stage)
        , mCall(call)
    {
    }
    ~BlindLedgeTask() override;
    std::string Name() const override
    {
        return "Call " + std::to_string(mMuds.size()) + " blind Mudokons down off the ledge";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Where a blind one at x,y is: 0 on the ledge at 620, 1 on the lift of 1975..2051 down at 720, 2 on the floor of
    // 1887..1962,720 (where it is wanted), -1 elsewhere
    static s32 Where(s32 x, s32 y);

private:
    std::vector<u32> mMuds;
    // The one being called now (0: none yet)
    u32 mMud = 0;
    s32 mStage;
    s32 mCall;
    // 0 to the cell to call from, 1 calling (hello, follow me), 2 to mStage, 3 waiting for it to come, 4 wait said
    s32 mPhase = 0;
    std::unique_ptr<GoToTask> mGo;
    s32 mTalk = 0;
    s32 mTalkAt = 0;
    s32 mWaited = 0;
    s32 mStill = 0;
    s32 mLastX = 0;
    s32 mTries = 0;
    s32 mFrames = 0;
    // (frames the Mudokon led has been seen in the air off the ledge)
    s32 mInAir = 0;
    // (all of them on the ledge at once, with All o' ya: one called down after another stopped on the lift at 2037,720 and
    // would not come on, lo/g3s1. All of them came, lo/ex5)
    bool mAll = false;
};

} // namespace BotAe
