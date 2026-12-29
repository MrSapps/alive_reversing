#pragma once

#include "../Action.hpp"

// The Slig he holds goes by a teleporter to a place it does not walk to: it stands in the teleporter by the lever, pulls it, and is put in the one it leads to (the game teleports the body he
// steers); on from there it walks. One line, as TeleportTo.
// May know: the levers and their stands and the Slig's ways (WorldView), where a teleporter leads (TeleportTo::Lands). About 90 lines (SligTeleport.cpp).
namespace BotCore {

class SligTeleport final : public Action
{
public:
    SligTeleport(u32 sligId, u32 lever, Place place) : mSlig(sligId), mLever(lever), mPlace(place) {}
    Who WhoDoes() const override { return Who::Slig(mSlig); }
    Facts Preconditions() const override { return {Holds(mSlig)}; }
    Facts ExpectedResult() const override { return {In(Who::Slig(mSlig), mPlace)}; }
    bool Destination(Place& place) const override
    {
        place = mPlace;
        return true;
    }
    Facts Leaves(const WorldView& view) const override;
    Lines InputToPerform(const WorldView& view) const override;
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (the cell of the place the game lets it reach)
    s32 Cost(const Bot::NavGraph&) const override { return 2 * kRoughCost; } // (dearer than its walk)
    std::string Text() const override { return "Slig teleports by lever#" + std::to_string(mLever) + " to place " + std::to_string(static_cast<s32>(mPlace.mKind)) + "#" + std::to_string(mPlace.mId); }
    // Each place a Slig he may hold does something in, that it does not walk to and does from where a teleporter puts it
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    u32 mSlig;
    u32 mLever;
    Place mPlace;
};

} // namespace BotCore
