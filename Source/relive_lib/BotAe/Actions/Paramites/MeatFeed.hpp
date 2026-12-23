#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Meat thrown for Paramites that team up on the way to a cell (Domain::PackLevel): from the last cell of the way
// before their level, onto their level on the side the way does not go, and then until they are off after it.
class MeatFeedTask final : public Task
{
public:
    explicit MeatFeedTask(s32 target)
        : mTarget(target)
    {
    }
    ~MeatFeedTask() override;
    std::string Name() const override
    {
        return "Meat for the Paramites on the way";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mTarget;
    // 0 to the place to throw from, 1 turn and take the meat in hand, 2 throw, 3 until they are off
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mSpot = -1;
    // Where the way comes onto their level, and the way it goes on from there (-1 left)
    s32 mOnto = -1;
    s32 mDir = 0;
    bool mLeft = false;
    // The side the meat goes (-1 left), and where they have to be past on that side to be off after it
    s32 mMeatSide = 0;
    s32 mPastX = 0;
    // As many pieces as there are Paramites on that level, while he has them: thrown so far, and to throw
    s32 mThrown = 0;
    s32 mWant = 1;
    ThrowSpot::Kind mKind = ThrowSpot::eUp;
    std::unique_ptr<GoToTask> mGo;
};

} // namespace BotAe
