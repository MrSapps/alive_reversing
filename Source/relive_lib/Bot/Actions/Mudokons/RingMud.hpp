#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

class RingMudTask final : public Task
{
public:
    RingMudTask(u32 mud, s32 at)
        : mMud(mud)
        , mAt(at)
    {
    }
    ~RingMudTask() override;
    std::string Name() const override
    {
        return "Give the code to RingMud #" + std::to_string(mMud);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // With a mine going round: the code is begun only once the time the mine leaves him has been enough for all of it
    // (need) kSteadyCalls times running, counted in clearRun. Its stops' waits make that jump about: Scrabania's path 9 on
    // seed 2, 63 frames, then 199 for one frame as it was seen to stop, then 66: the code begun on the 199, the mine had him
    // after it, six times over, aosa/br2.
    static bool BeginsCode(s32& clearRun, s32 clear, s32 need);
    static constexpr s32 kSteadyCalls = 3;

private:
    u32 mMud;
    s32 mAt;
    std::unique_ptr<GoToTask> mGo;
    std::vector<u32> mSay;
    s32 mClearRun = 0;
    bool mSaid = false;
    // The first word of the code said: the rest go on at once
    bool mSaying = false;
    s32 mWaits = 0;
    s32 mHellos = 0;
    s32 mHelloAt = -1000;
    s32 mAfter = 0;
    // Where he keeps out of the way of a mine that comes by (-1: none)
    s32 mRefuge = -1;
    // (and rolled to, under the mine)
    bool mRefugeRolled = false;
};

} // namespace Bot
