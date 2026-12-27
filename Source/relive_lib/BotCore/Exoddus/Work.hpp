#pragma once

#include "../Action.hpp"

// Set the switch of wheels that have to turn at once: he walks his crew along them to his own wheel, each of those that follow stops before a wheel
// of its own (the game: Mudokon::StopAtWheel), he says "work" and turns his. Which wheel is his and by which gait they come is the game's answer.
// May know: the wheels and the crew (View), the words and keys (Line).
namespace BotCore {

class Work final : public Action
{
public:
    // exit: the way out of the path that takes him by itself once the switch is set (a level loader), -1: none
    Work(const Works& works, const std::vector<u32>& crew, const Lever& own, s32 exit) : mWorks(works), mCrew(crew), mOwn(own), mExit(exit) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override;
    Facts Changes() const override;
    Facts Leaves(const View& view) const override;
    Lines Do(const View& view) const override;
    std::size_t GaitsPerWay() const override;
    Cell EndCell(const View&, std::size_t) const override { return -1; } // (the stand the game takes)
    bool Destination(Place& place) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    // His way with those that follow him: he waits under the end of each floor until they are down
    static Line WayWithACrew(const View& view, const std::vector<s32>& edges, Bot::Gait gait, const std::vector<u32>& crew);
    static void Find(const View& view, Offers& offers); // each set of wheels, each crew that can man all but one, or more, each wheel as his

private:
    Works mWorks;
    std::vector<u32> mCrew;
    Lever mOwn;
    s32 mExit;
};

} // namespace BotCore
