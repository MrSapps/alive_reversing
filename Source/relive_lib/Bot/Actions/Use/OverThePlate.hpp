#pragma once

#include "../Action.hpp"

// A plate opens the gate that shuts his way, and whoever waits outside comes in by it: he runs over the plate and on to where he wants to be, as one line with no stop on it.
// To step on it and then to go, each by itself, comes first. Where he stands on the plate already he runs a cell off and back over it.
// May know: the plates (WorldView::Steps), the map's way as it is with the switch turned (WorldView). About 90 lines (OverThePlate.cpp).
namespace BotCore {

class OverThePlate final : public Action
{
public:
    OverThePlate(const Lever& step, Place place) : mStep(step), mPlace(place) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {}; }
    Facts ExpectedResult() const override;
    Facts ComesLater() const override { return mStep.mFollow; }
    Facts Leaves(const WorldView& view) const override;
    bool Destination(Place& place) const override
    {
        place = mPlace;
        return true;
    }
    Lines InputToPerform(const WorldView& view) const override;
    Cell EndCell(const WorldView& view, std::size_t variant) const override;
    bool IsOfHisScreen() const override { return true; } // (it begins where he stands)
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Run over plate#" + std::to_string(mStep.mId) + " to place " + std::to_string(static_cast<s32>(mPlace.mKind)) + "#" + std::to_string(mPlace.mId); }
    static void Find(const WorldView& view, PossibleActions& offers); // each lever's stand and way out that a plate of his screen opens the way to, while somebody hunts here

private:
    Lever mStep;
    Place mPlace;
};

} // namespace BotCore
