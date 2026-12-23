#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AO, saving them: before a Slig is lured under a thing that drops (LureSligTask with a lever): a Mudokon at its work under that
// thing is called off it, and it and any others that follow him are brought to the lever's cell and told to wait there, out of the
// thing's reach and not taken along into the Slig's sight. RuptureFarms' path 18: #6014 works at 7708 under the barrel of 7731 and
// died with the Slig; #6013 and #7018 were shot as he came to be seen with one in tow (a31).
class ClearTheDropTask final : public Task
{
public:
    ClearTheDropTask(u32 lever, s32 park)
        : mLever(lever)
        , mPark(park)
    {
    }
    std::string Name() const override
    {
        return "clear the drop of Mudokons";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // A Mudokon that follows him and has stopped clear of the drop: it can be told to wait
    static bool ParkedClear(s32 mudX, s32 mudY, bool moving, s32 dropX, s32 floorY);

private:
    u32 mLever;
    s32 mPark;
    u32 mMud = 0;
    s32 mPhase = 0;
    s32 mWaits = 0;
    std::unique_ptr<Task> mRecruit;
    std::unique_ptr<GoToTask> mGo;
};

} // namespace BotAe
