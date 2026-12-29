#pragma once

#include "../Action.hpp"

// Set a switch by his own feet: on to its plate, or into its zone, by the map's way. No key: that he is there is what sets it, and the timers it starts turn
// theirs after it. Where he stands on it already he goes a cell off and back.
// May know: the plates and zones (WorldView::Steps), the ways of the map. About 80 lines (StepOn.cpp).
namespace BotCore {

class StepOn final : public Action
{
public:
    explicit StepOn(const Lever& step) : mStep(step) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {}; }
    Facts ExpectedResult() const override;
    Facts ComesLater() const override;
    Facts Leaves(const WorldView& view) const override;
    bool Destination(Place& place) const override;
    Lines InputToPerform(const WorldView& view) const override;
    std::size_t GaitsPerWay() const override;
    Cell EndCell(const WorldView& view, std::size_t variant) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Step on #" + std::to_string(mStep.mId); }
    static void Find(const WorldView& view, PossibleActions& offers); // each plate and zone that would set its switch to what it is not
    // What a step on it changes: its switch, what hangs on that, and what follows it
    static Facts ChangesOf(const Lever& step);
    static Cell BesideIt(const WorldView& view, const Lever& step, Cell on);

private:
    std::vector<Cell> Cells(const WorldView& view) const;
    Line To(const WorldView& view, Cell cell, Bot::Gait gait) const;
    Lever mStep;
};

} // namespace BotCore
