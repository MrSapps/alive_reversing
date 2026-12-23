#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// The Scrabs of a floor got to run off its end: up the hoist there so that they see him, down again to hang from
// the ledge while they come at a run (one that hangs is not seen, and they keep running at where he was), and up
// as they go over. What comes down is loose on the floor below.
class ScrabLureTask final : public Task
{
public:
    // paramites: the web Paramites that come down onto the ledge (Domain::ParamiteWebHoist), not Scrabs: hung from it
    // until they have run off past him, then up
    explicit ScrabLureTask(s32 top, bool paramites = false)
        : mTop(top)
        , mParamites(paramites)
    {
    }
    ~ScrabLureTask() override;
    std::string Name() const override
    {
        return "Lure the Scrabs off the ledge";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mTop;
    bool mParamites = false;
    // Paramites: the running jump along the floor below that catches the hoist (-2: not looked for, -1: none), taken
    // in place of the stop under it (they may be after him), and whether he is off on it
    s32 mJump = -2;
    bool mJumped = false;
    // Paramites: on the way to the top by a chased GoTo (from another floor than the jump's)
    bool mUpGo = false;
    // 0 to the foot of the hoist, 1 up to hang, 2 hanging until they are far off, 3 on top until one runs at him,
    // 4 hanging until it has gone over, 5 up again
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
    s32 mTries = 0;
    std::unique_ptr<GoToTask> mGo;
};

} // namespace BotAe
