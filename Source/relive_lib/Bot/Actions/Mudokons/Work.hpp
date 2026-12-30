#pragma once

#include "../Action.hpp"

// Set the switch of wheels that have to turn at once: he walks his crew along them to his own wheel, each of those that follow stops before a wheel
// of its own (the game: Mudokon::StopAtWheel), he says "work" and turns his. Which wheel is his and by which gait they come is the game's answer.
// May know: the wheels and the crew (WorldView), the words and keys (Line).
namespace BotCore {

class Work final : public Action
{
public:
    // exit: the way out of the path that takes him by itself once the switch is set (a level loader), -1: none
    // screen: where they have to be together (-1: called where they are)
    Work(const Works& works, const std::vector<u32>& crew, const Lever& own, s32 exit, s32 screen = -1) : mWorks(works), mCrew(crew), mOwn(own), mExit(exit), mScreen(screen) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override;
    Facts Leaves(const WorldView& view) const override;
    Lines InputToPerform(const WorldView& view) const override;
    std::size_t GaitsPerWay() const override;
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (the stand the game takes)
    bool Destination(Place& place) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    // His way with those that follow him: he waits under the end of each floor until they are down
    static Line WayWithACrew(const WorldView& view, const std::vector<s32>& edges, Bot::Gait gait, const std::vector<u32>& crew);
    static void Find(const WorldView& view, PossibleActions& offers); // each set of wheels, each crew that can man all but one, or more, each wheel as his

private:
    Works mWorks;
    std::vector<u32> mCrew;
    Lever mOwn;
    s32 mExit;
    s32 mScreen;
};

} // namespace BotCore
