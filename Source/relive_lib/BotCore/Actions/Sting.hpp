#pragma once

#include "../Action.hpp"

// Bees for the beast he rides, which eats honey and hears nobody: he pulls the lever that lets them out of their nest, they come after him, and he runs to where it
// eats. Whom they take then, and when it stands free, is the game's answer.
// May know: the lever (View), where the beast is. About 50 lines (Sting.cpp).
namespace BotCore {

class Sting final : public Action
{
public:
    Sting(const Lever& lever, const std::vector<u32>& honeys) : mLever(lever), mHoneys(honeys) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {In(Who::Abe(), {PlaceKind::eLeverStand, mLever.mId})}; }
    Facts Changes() const override;
    Cell EndCell(const View&, std::size_t) const override { return -1; } // (where he is by then is the game's)
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Bring the bees of lever#" + std::to_string(mLever.mId) + " to the beast"; }
    static void Find(const View& view, Offers& offers);

private:
    Lever mLever;
    std::vector<u32> mHoneys;
};

} // namespace BotCore
