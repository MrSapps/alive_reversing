#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Stood in an invisible zone until the flying Slig that is about has gone by and is behind him, going away
class HideTask final : public Task
{
public:
    std::string Name() const override
    {
        return "Keep out of the flying Slig's sight";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mFrames = 0;
    s32 mClear = 0;
    // A flying Slig that never leaves the screen: out at a run instead, into a well on the floor of the next thing
    // to do (in one he can't be hurt, from the jump in until he is down again where it throws him out), and from
    // there to the thing. 0: not yet; 1: to the well; 2: into it; 3: in it; 4: the thing. And before the run: 5:
    // to the last cell out of sight; 6: there, until the flying Slig is where a call stops it over its upper run;
    // 7: called, until it hangs still. After 1, 8: at the well until its grenade is in the air.
    s32 mDash = 0;
    s32 mDashWell = -1;
    u32 mDashEntity = 0;
    s32 mDashFrames = 0;
    s32 mDashPresses = 0;
    // Before the run (5 to 7, see HideTask::Next): the last cell of the way that is still out of sight, where the
    // well throws him out, how often he has called, how long the flying Slig has hung still, and how long he has
    // stood at the well for its grenade
    s32 mCallSpot = -1;
    s32 mDashOut = -1;
    s32 mCalls = 0;
    s32 mCallFrames = 0;
    s32 mHung = 0;
    s32 mAtWell = 0;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<Task> mUse;
};

} // namespace BotAe
