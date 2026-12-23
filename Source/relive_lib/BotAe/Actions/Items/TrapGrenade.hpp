#pragma once
#include "../TaskBase.hpp"

namespace BotAe {

// AO: a Slig on the floor under a trap door, a grenade thrown onto the door from by its lever, and the door opened with
// the lever so that it drops onto the Slig's floor as the Slig walks in under it. Zulag 2's path 3: "crouch down and wait
// for the Slig to pass beneath the trap door. Throw the grenade onto the trap door then pull the lever to drop the grenade
// on his head."
class TrapGrenadeTask final : public Task
{
public:
    TrapGrenadeTask(u32 slig, u32 lever, s32 kind, s32 trapX1, s32 trapX2)
        : mSlig(slig)
        , mLever(lever)
        , mKind(kind)
        , mTrapX1(trapX1)
        , mTrapX2(trapX2)
    {
    }
    std::string Name() const override
    {
        return "drop a grenade on Slig#" + std::to_string(mSlig) + " through the trap door";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSlig;
    u32 mLever;
    s32 mKind;
    s32 mTrapX1;
    s32 mTrapX2;
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
};

} // namespace BotAe
