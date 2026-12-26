#pragma once

#include "../Action.hpp"

// He has the power to be unseen, and it does not last from here to where he wants to be: he goes a part of the way, chants there and goes on unseen. One line:
// at which turn of the way he chants is the look-ahead's to find, and none of it is played unless the whole passes.
// May know: the map's way (View). About 60 lines (GoUnseen.cpp).
namespace BotCore {

static const s32 kOnTheWay = 4; // search: dearer than to be unseen from here and go: that is tried first

class GoUnseen final : public Action
{
public:
    explicit GoUnseen(Place place) : mPlace(place) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {CanVanish()}; }
    Facts Changes() const override { return {In(Who::Abe(), mPlace)}; }
    bool Destination(Place& place) const override
    {
        place = mPlace;
        return true;
    }
    Facts Leaves(const View& view) const override;
    Lines Do(const View& view) const override;
    std::size_t GaitsPerWay() const override { return 2; }
    Cell EndCell(const View&, std::size_t) const override { return -1; } // (the cell of the place the game lets him reach)
    s32 Cost(const Bot::NavGraph&) const override { return kOnTheWay * kRoughCost; }
    std::string Text() const override { return "Be unseen on the way to place " + std::to_string(static_cast<s32>(mPlace.mKind)) + "#" + std::to_string(mPlace.mId); }
    static void Find(const View& view, Offers& offers); // each lever's stand and way out he has a way to, while he has the power

private:
    Place mPlace;
};

} // namespace BotCore
