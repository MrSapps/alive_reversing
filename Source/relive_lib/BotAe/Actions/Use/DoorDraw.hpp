#pragma once
#include "../TaskBase.hpp"
#include "../Sligs/ClearSlig.hpp"

namespace BotAe {

// AE, saving Mudokons: Sligs drawn to a door and taken over from its far end (Domain::DoorDraw). From the door's near end
// (he is there): through it onto their floor, at a run to the last cell of it on the door's screen towards them, there till
// one has seen him, at a run back and through the door again; and the first of them that comes after him onto the door's
// screen taken over from there (ClearSligTask's ambush): it shoots the other and bursts. Again, up to three times, while
// one of them is about. Measured in the Mines' path 2 (Secret 4): through the door at 3312,2020, out to 3366,1920, the Slig
// of 3498 said "Freeze" 14 frames after he stood there and came after him; back in the doorway at 3312,2020 he chanted,
// it was his at 3244,1920, walked right it shot the other at 3439, and burst. Nothing shot him.
class DoorDrawTask final : public Task
{
public:
    DoorDrawTask(std::string name, s32 edge, std::vector<u32> sligs)
        : mName(std::move(name))
        , mEdge(edge)
        , mSligs(std::move(sligs))
    {
    }
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    std::string mName;
    s32 mEdge;
    std::vector<u32> mSligs;
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mSeenFor = 0;
    s32 mRounds = 0;
    std::unique_ptr<ClearSligTask> mTake;
};

} // namespace BotAe
