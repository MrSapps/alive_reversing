#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AO: rocks thrown from the cell mNode at the flying mines of a way they leave no time for (Domain's FlyingMineRocks),
// each as a mine comes to where the rock will be: the rock's flight (ThrowArc) against where each mine will be
// (BombCycle), the rock out of the hand some 6 frames after the second press. A rock sets one off
// (MovingBomb::VOnThrowableHit) and its air blast takes those by it; it is thrown only where that is well away from
// him (World::kBombClear), and only while none comes at him meanwhile.
// AO: the alarm of a motion detector set off on purpose (Domain's AlarmSligs): at the top of the hoist down mNode over its
// floor, let down to hang as the beam passes over him (moving in it trips it; hanging, like standing, does not), hung there
// until the Slig the alarm makes is gone, then up again
class AlarmHangTask final : public Task
{
public:
    AlarmHangTask(s32 node, u32 spawner, s32 alarm)
        : mNode(node)
        , mSpawner(spawner)
        , mAlarm(alarm)
    {
    }
    ~AlarmHangTask() override;
    std::string Name() const override
    {
        return "Set off the alarm hung from cell " + std::to_string(mNode);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    // The beam over where he is, or about to be in the frames it takes to be let down
    static bool BeamComing(const World& world, s32 x, bool half);
    s32 mNode = -1;
    u32 mSpawner = 0;
    s32 mAlarm = 0;
    std::unique_ptr<GoToTask> mGo;
    s32 mGoes = 0;
    bool mTripped = false;
    s32 mFrames = 0;
    s32 mQuiet = 0;
};

} // namespace BotAe
