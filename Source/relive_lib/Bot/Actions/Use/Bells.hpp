#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// Ring the bells (Domain::ChimeLocks): at the cell mAt on their screen, chant until he is in them, ring the notes of
// their code one by one, and wait for their switch
class BellsTask final : public Task
{
public:
    BellsTask(u32 lock, s32 at)
        : mLock(lock)
        , mAt(at)
    {
    }
    ~BellsTask() override;
    std::string Name() const override
    {
        return "Ring the bells of ChimeLock #" + std::to_string(mLock);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLock;
    s32 mAt;
    std::unique_ptr<GoToTask> mGo;
    bool mThere = false;
    s32 mChants = 0;
    // The notes still to ring, and whether they have been started on
    std::vector<u32> mRing;
    bool mRung = false;
    s32 mWaits = 0;
};

} // namespace Bot
