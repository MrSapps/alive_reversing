#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Jump into a rock sack and pick up the rocks that fall out
// AO: a rock sack that hangs past the end of a floor, over a drop (Domain's RockSackThing): to the cell the hop (or running
// jump) mEdge sets off from, and that jump through it. The rock that comes out falls to the floor below, to be picked up.
class SackHopTask final : public Task
{
public:
    // throwAway: no hop, a rock in hand thrown down off the end the hop sets off from instead, so that the sack gives again
    explicit SackHopTask(s32 edge, bool throwAway = false)
        : mEdge(edge)
        , mThrowAway(throwAway)
    {
    }
    ~SackHopTask() override;
    std::string Name() const override
    {
        return "Hop into the rock sack by edge " + std::to_string(mEdge);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mEdge = -1;
    bool mThrowAway = false;
    s32 mRocksBefore = -1;
    std::unique_ptr<GoToTask> mGo;
    s32 mGoes = 0;
    bool mHopped = false;
    s32 mFrames = 0;
    s32 mBombWaits = 0;
    // AO, with flying mines about: a cell back along the floor no mine comes to (-2: not looked for), the walks from it to
    // where the hop sets off and the hop, and whether he has set off from it
    s32 mSafe = -2;
    std::vector<s32> mWay;
    bool mCommitted = false;
};

} // namespace BotAe
