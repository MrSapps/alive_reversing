#pragma once

#include "../Action.hpp"

// By a teleporter to a place his feet do not bring him to: he stands where its lever is pulled from, pulls it, and whoever stands in the teleporter
// then is put in the one it leads to (the map's teleport edge from that cell); on from there by the map's way on foot. One line: the look-ahead plays
// none of it unless the whole passes.
// May know: the levers and their stands (WorldView), the map's teleport edges and its way on foot. About 70 lines (TeleportTo.cpp).
namespace BotCore {

class TeleportTo final : public Action
{
public:
    TeleportTo(u32 lever, Place place) : mLever(lever), mPlace(place) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eLeverStand, mLever})}; }
    Facts ExpectedResult() const override { return {In(Who::Abe(), mPlace)}; }
    bool Destination(Place& place) const override
    {
        place = mPlace;
        return true;
    }
    Facts Leaves(const WorldView& view) const override;
    Lines InputToPerform(const WorldView& view) const override;
    std::size_t GaitsPerWay() const override { return 3; } // search: a run, a walk, a sneak
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (the cell of the place the game lets him reach)
    s32 Cost(const Bot::NavGraph&) const override { return 2 * kRoughCost; } // (dearer than a Go: his feet first)
    std::string Text() const override { return "Teleport by lever#" + std::to_string(mLever) + " to place " + std::to_string(static_cast<s32>(mPlace.mKind)) + "#" + std::to_string(mPlace.mId); }

    // Where the teleporter puts him when its lever is pulled from that cell (-1: the lever there is no teleporter's)
    static Cell Lands(const WorldView& view, const Lever& lever, Cell stand);
    // Each place his feet do not reach from where he stands and do reach from where a teleporter puts him
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    u32 mLever;
    Place mPlace;
};

} // namespace BotCore
