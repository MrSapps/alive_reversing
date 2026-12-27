#pragma once

#include "SligOrder.hpp"

// A Glukkon he holds has a Slig pull a lever: "hey", "come here" from beyond the lever until the Slig has stopped by it, "do it" until the switch is as the lever
// sets it. With a trap door on that switch that shuts again it goes to stand on the door before the last word, and falls with it.
// May know: the levers and the Sligs (View). About 70 lines (OrderPull.cpp).
namespace BotCore {

class OrderPull final : public SligOrder
{
public:
    OrderPull(const Glukkon& glukkon, const Sligger& slig, const Lever& lever, const GlukkonWays::Way& way, const Fall& fall) : SligOrder(glukkon, slig, way), mLever(lever), mFall(fall) {}
    Facts Changes() const override { return ChangesOf(mLever, mFall); }
    Lines Do(const View& view) const override;
    std::string Text() const override { return Name() + " has " + ItsName() + " pull lever#" + std::to_string(mLever.mId) + (mFall.mOn >= 0 ? " and falls" : ""); }
    static void Find(const View& view, Offers& offers);

private:
    static bool Reaches(const View& view, const Sligger& slig, const Lever& lever);
    Lever mLever;
    Fall mFall;
};

} // namespace BotCore
