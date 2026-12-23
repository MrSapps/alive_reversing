#pragma once
#include "../TaskBase.hpp"
#include "../Use/Use.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// A gate worked by its lever until it is shut with every Scrab of its floor on one side of it. With a Scrab on
// each side it is opened while both are on his screen: two that see each other fight, and one dies.
// AO: the lever that takes the lift a Scrab stands on away and back (Domain's eScrabLift): pulled, the lift waited for to
// be gone, pulled again, waited for to be back; again while the Scrab is still on it
class ScrabLiftTask final : public Task
{
public:
    ScrabLiftTask(u32 lever, s32 cell, bool lure)
        : mLever(lever)
        , mCell(cell)
        , mLure(lure)
    {
    }
    ~ScrabLiftTask() override;
    std::string Name() const override
    {
        return "Send the Scrab away on the lift with Lever#" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    s32 mCell;
    // 0 pull, 1 wait for it to go, 2 pull back, 3 wait for it back
    s32 mPhase = 0;
    s32 mWaits = 0;
    s32 mRounds = 0;
    std::unique_ptr<UseTask> mUse;
    std::unique_ptr<GoToTask> mGo;
    // (none on it: out to be seen by it and back, a few times. 1 going out, 2 back.)
    s32 mLures = 0;
    s32 mLurePhase = 0;
    s32 mLureAt = -1;
    s32 mAgain = 0;
    // (one not on the lift yet, waited for and lured onto it: Domain's AoScrabLifts, the Scrabanian Temple's door 6)
    bool mLure = false;
};

} // namespace BotAe
