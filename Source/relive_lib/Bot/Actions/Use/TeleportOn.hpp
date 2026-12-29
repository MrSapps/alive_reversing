#pragma once

#include "../Action.hpp"

// By a teleporter that goes when several switches are on, the last of them that of a plate he steps on inside it: with the others on he comes on to the plate and is put in the
// one it leads to; on from there by the map's way on foot. One line, as TeleportTo.
// May know: the switches that are worked by others (WorldView::AllWorks), the plates, the map's teleport edges and its way on foot. About 70 lines (TeleportOn.cpp).
namespace BotCore {

class TeleportOn final : public Action
{
public:
    TeleportOn(const Lever& plate, const Works& works, Place place) : mPlate(plate), mWorks(works), mPlace(place) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override; // (the plate's own is no need: it turns it the other way each time, and either way the teleporter goes)
    Facts ExpectedResult() const override { return {In(Who::Abe(), mPlace)}; }
    bool Destination(Place& place) const override
    {
        place = mPlace;
        return true;
    }
    Facts Leaves(const WorldView& view) const override;
    Lines InputToPerform(const WorldView& view) const override;
    std::size_t GaitsPerWay() const override { return 2; }
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (the cell of the place the game lets him reach)
    s32 Cost(const Bot::NavGraph&) const override { return 2 * kRoughCost; } // (dearer than a Go: his feet first)
    std::string Text() const override { return "Teleport by plate#" + std::to_string(mPlate.mId) + " to place " + std::to_string(static_cast<s32>(mPlace.mKind)) + "#" + std::to_string(mPlace.mId); }
    // Each place his feet do not reach from where he stands and do reach from where such a teleporter puts him
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    Lever mPlate;
    Works mWorks;
    Place mPlace;
};

} // namespace BotCore
