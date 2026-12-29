#pragma once

#include "../Action.hpp"

// Through a trap door that shuts by itself: pull its lever and run, off the ledge the lever is on or along the floor, until he stands on the floor under the
// door. It is one line: a step between the two and the door is shut again.
// May know: the lever (WorldView), the trap doors of the map (Drops). About 60 lines (RunIn.cpp).
namespace BotCore {

class RunIn final : public Action
{
public:
    explicit RunIn(const Lever& lever) : mLever(lever) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eLeverStand, mLever.mId})}; }
    Facts ExpectedResult() const override; // (he is under it, and what was no way with the door shut is another from there)
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (where he comes down is the game's)
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    Lever mLever;
};

} // namespace BotCore
