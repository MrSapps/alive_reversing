#pragma once

#include "../Action.hpp"

// A brew from a machine: before it he holds up until the brew is in him. His next fart is one he can steer then (Fly). A machine gives as many as it has left, to who has
// none in him (Abe::GetEvilFart).
// May know: the machines and what is left in each (WorldView::Air). About 30 lines (Drink.cpp).
namespace BotCore {

class Drink final : public Action
{
public:
    explicit Drink(u32 brewer) : mBrewer(brewer) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eGiver, mBrewer}), HasBrew(false)}; }
    Facts ExpectedResult() const override { return {HasBrew()}; }
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Drink at machine#" + std::to_string(mBrewer); }
    static void Find(const WorldView& view, PossibleActions& offers); // every machine with a brew left, while he has none

private:
    u32 mBrewer;
};

} // namespace BotCore
