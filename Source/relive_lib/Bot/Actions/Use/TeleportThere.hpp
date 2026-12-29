#pragma once

#include "../Action.hpp"

// By a teleporter to where it puts him, and no further: when every way on from there in the one line (TeleportTo) is the end of him. What ended him is another matter from there: he
// may throw it something, wait for it to go, or take another way. Played only when the game says he lives there, as any line that ends in a stand.
// May know: the levers, who hunts and the Sligs (WorldView), where a teleporter leads (TeleportTo::Lands). About 60 lines (TeleportThere.cpp).
namespace BotCore {

class TeleportThere final : public Action
{
public:
    // others: who is on the side it leads to and not on his (the numbers their nevers name them by)
    TeleportThere(const Lever& lever, const Facts& others) : mLever(lever), mOthers(others) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eLeverStand, mLever.mId})}; }
    Facts ExpectedResult() const override { return mOthers; }
    Lines InputToPerform(const WorldView& view) const override;
    Cell EndCell(const WorldView& view, std::size_t variant) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Teleport by lever#" + std::to_string(mLever.mId) + " and stop there"; }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    // The stands in the teleporter that he can go to from where he is, and where each puts him
    std::vector<std::pair<Lever::Stand, Cell>> StandsInIt(const WorldView& view) const;
    Lever mLever;
    Facts mOthers;
};

} // namespace BotCore
