#pragma once

#include "SligOrder.hpp"

// A Glukkon he holds has a Slig pull a lever: "hey", "come here" from beyond the lever until the Slig has stopped by it, "do it" until the switch is as the lever
// sets it. With a trap door on that switch that shuts again it goes to stand on the door before the last word, and falls with it.
// May know: the levers and the Sligs (WorldView). About 70 lines (OrderPull.cpp).
namespace BotCore {

class OrderPull final : public SligOrder
{
public:
    OrderPull(const Glukkon& glukkon, const Stand& slig, const Lever& lever, const GlukkonWays::Way& way, const Fall& fall) : SligOrder(glukkon, slig, way), mLever(lever), mFall(fall) {}
    Facts ExpectedResult() const override { return ChangesOf(mLever, mFall); }
    Lines InputToPerform(const WorldView& view) const override;
    std::string Text() const override { return Name() + " has " + ItsName() + " pull lever#" + std::to_string(mLever.mId) + (mFall.mOn >= 0 ? " and falls" : ""); }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    static bool Reaches(const WorldView& view, const Sligger& slig, const Lever& lever);
    Lines AgainstTheKennel(const WorldView& view, const Kennel& kennel) const;
    static const Kennel* LetsLoose(const WorldView& view, const Lever& lever); // the kennel on the lever's floor that its switch sets going
    Lever mLever;
    Fall mFall;
};

} // namespace BotCore
