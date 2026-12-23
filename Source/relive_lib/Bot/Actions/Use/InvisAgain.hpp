#pragma once

#include "../Action.hpp"

namespace Bot {

// A ghost trap that has given its power gives it again once its screen is left and come back to: off the screen of the cell, back to that
// cell, and there until he has the power. It reacts to where he is and what has been given, so it asks for itself and is not a list of steps.
class InvisAgain final : public Action
{
public:
    explicit InvisAgain(Cell trapCell);
    std::string Name() const override;
    u32 Subject() const;
    Facts Preconditions(const WorldView& world) const;
    Facts ExpectedResult(const WorldView& world) const;
    Step Next(ActionContext& context) override;

private:
    enum class Walking : u8
    {
        eOffTheScreen,
        eBackToTheTrap,
    };
    static constexpr s32 kMostWalksOffTheScreen = 3;
    static constexpr s32 kMostWalks = 6;
    static constexpr s32 kMostAsksToWait = 400;
    s32 TrapScreen(const WorldView& world) const;
    bool IsGoal(const WorldView& world, Cell cell) const;

    Cell mTrapCell;
    Walking mWalking = Walking::eOffTheScreen;
    bool mBeginsAWalk = false;
    bool mHasLeftTheScreen = false;
    s32 mWalks = 0;
    s32 mAsksToWait = 0;
    Walk mWalk;
};

} // namespace Bot
