#pragma once

#include "../Action.hpp"

// The last of several wheels: with a Mudokon at each of the others he turns his own until the switch they set between them comes; with one at each of them he
// only waits. As long as they turn theirs each sets its switch again in every frame, so it is no matter when he begins; but one start in some twenty meets the
// frame in which the game counts them as too late, and then it never comes (MultiSwitchController::WaitingForAllOn): that is a matter of when.
// May know: the wheels (WorldView). About 50 lines (TurnWith.cpp).
namespace BotCore {

class TurnWith final : public Action
{
public:
    // own: the wheel he turns (id 0: none, each has its Mudokon)
    TurnWith(const Works& works, const Lever& own) : mWorks(works), mOwn(own) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    bool IsAMatterOfWhen() const override { return true; }
    std::string Text() const override;

private:
    Works mWorks;
    Lever mOwn;
};

} // namespace BotCore
