#pragma once

#include "../Action.hpp"
#include "../../World/WorldViewBeast.hpp"

// Bees for the beast he rides, which eats honey and hears nobody: he pulls the lever that lets them out of their nest, they come after him, and he runs to where it
// eats. Whom they take then, and when it stands free, is the game's answer.
// May know: the lever (WorldView), where the beast is. About 50 lines (Sting.cpp).
namespace BotCore {

class Sting final : public Action
{
public:
    Sting(const Lever& lever, const std::vector<Beast::Honey>& honeys) : mLever(lever), mHoneys(honeys) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eLeverStand, mLever.mId}), BeastEats()}; }
    Facts ExpectedResult() const override;
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (where he is by then is the game's)
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Bring the bees of lever#" + std::to_string(mLever.mId) + " to the beast"; }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    Lever mLever;
    std::vector<Beast::Honey> mHoneys;
};

// He takes the beast to its honey and leaves it there: the honey keeps it, wherever he goes meanwhile, and only there do bees drive it off for good
class Bait final : public Action
{
public:
    explicit Bait(const Beast::Honey& honey) : mHoney(honey) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {}; }
    Facts ExpectedResult() const override { return {BeastEats()}; }
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; }
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Leave the beast at its honey"; }

private:
    Beast::Honey mHoney;
};

} // namespace BotCore
