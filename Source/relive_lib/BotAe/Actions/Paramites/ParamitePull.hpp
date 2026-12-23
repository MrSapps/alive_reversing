#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// A ring only a Paramite gets to (it hangs over a floor Abe has no way onto, or one he would not come back from):
// a Paramite of that floor is taken over from a place on its screen that is not on its level, walked under the
// ring, made to jump at it (up: it hangs on and the ring's switch is set as it lets go), and let go. It lives.
// (the walkthrough's way through the Mudomo vaults: "possess the Paramite below you and have him pull the ring,
// then release him")
class ParamitePullTask final : public Task
{
public:
    ParamitePullTask(u32 ring, u32 paramite, s32 spot)
        : mRing(ring)
        , mParamite(paramite)
        , mSpot(spot)
    {
    }
    std::string Name() const override
    {
        return "Paramite #" + std::to_string(mParamite) + " pulls ring #" + std::to_string(mRing);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mRing;
    u32 mParamite;
    s32 mSpot;
    // 0 to the spot, 1 chant, 2 under the ring, 3 pull, 4 let go, 5 himself again
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mPulls = 0;
    s32 mWas = -1;
    // (AE, saving them: the frames waited for rocks to come down, ParamiteRockCover)
    s32 mRockWait = 0;
    s32 mRockCover = -1000000;
    std::unique_ptr<GoToTask> mGo;
};

} // namespace BotAe
