#pragma once
#include "../TaskBase.hpp"

namespace BotAe {

// A Scrab taken over from a ledge and used on a Fleech: the gate between them opened by the lever at hand, the
// Scrab walked to the Fleech and made to stamp on it, walked home again and let go, the gate shut
class ScrabKillTask final : public Task
{
public:
    ScrabKillTask(u32 fleech, u32 scrab, u32 lever)
        : mFleech(fleech)
        , mScrab(scrab)
        , mLever(lever)
    {
    }
    std::string Name() const override
    {
        return "Scrab #" + std::to_string(mScrab) + " kills Fleech #" + std::to_string(mFleech);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mFleech;
    u32 mScrab;
    u32 mLever;
    // 0 open the gate, 1 chant, 2 to the Fleech, 3 stamp, 4 home, 5 let go, 6 shut the gate
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mStamps = 0;
    std::unique_ptr<Task> mUse;
};

} // namespace BotAe
