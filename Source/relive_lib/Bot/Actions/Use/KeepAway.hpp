#pragma once

#include "../Action.hpp"

// The door he leaves by opens by itself in a while (all that it waits for is done), and what hunts him has him wherever he stands until then: he goes from one floor to another, as long as
// it takes, and to the door (Mudanchee's trial: "the Fleeches won't wait, so jump across to the far ledge ... keep jumping back and forth to the two upper ledges ... and enter the door").
// Which floors in which order is asked.
// May know: the switches, the hunters and the floors near (WorldView). About 80 lines (KeepAway.cpp).
namespace BotCore {

class KeepAway final : public Action
{
public:
    KeepAway(const Works& works, u32 exit) : mWorks(works), mExit(exit) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override; // (all it waits for is on)
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    bool Destination(Place& place) const override;
    Cell EndCell(const WorldView& view, std::size_t variant) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Keep away until switch " + std::to_string(mWorks.mSwitch) + " is on, then to exit " + std::to_string(mExit); }
    static void Find(const WorldView& view, PossibleActions& offers); // each door of the path that waits for several, with a hunter awake on his screen

private:
    static std::vector<Cell> Floors(const WorldView& view); // the nearest cell of each floor of his screen, with somebody awake on it who hunts
    using Stop = std::pair<Cell, bool>; // a floor's cell; he rests there a moment
    Line Round(const WorldView& view, std::vector<Stop> stops) const;
    Works mWorks;
    u32 mExit;
};

} // namespace BotCore
