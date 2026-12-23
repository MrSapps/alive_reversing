#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Slogs gathering behind a gate on Abe's floor that will open (the Mudanchee trial: a spawner behind three timed
// doors), and a Slig on another floor of his screen with a teleporter that brings it to his: Abe stands behind
// where it comes out, takes it over, runs it to the teleporter and stands it in front of him, facing the gate. It
// shoots what comes out, in bursts (held, the recoil walks it back into Abe, who is then in front of the gun),
// and is burst when no more come.
class SlogGuardTask final : public Task
{
public:
    struct Setup final
    {
        s32 mSligX = 0;
        s32 mSligY = 0;
        // Where on the Slig's floor its teleporter takes it, and where on Abe's floor it comes out
        s32 mPlateX = 0;
        s32 mArriveX = 0;
        // 1: the Slogs come from the right
        s32 mSide = 1;
        // The cell Abe chants from
        s32 mStand = -1;
    };
    static bool Find(const Bot& bot, Setup& setup);
    explicit SlogGuardTask(const Setup& setup)
        : mSetup(setup)
    {
    }
    std::string Name() const override
    {
        return "Hold the Slogs off with a Slig";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    Setup mSetup;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the place, 1 chanting, 2 the Slig to its teleporter, 3 to its post, 4 on guard, 5 bursting it
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mQuiet = 0;
    s32 mShot = 0;
    // Slogs seen to come out of the spawner, and how many stood at it the last time he looked
    s32 mCameOut = 0;
    s32 mAtSpawner = -1;
    // Frames waited for Abe to be himself again after the Slig burst
    s32 mBack = 0;
};

} // namespace BotAe
