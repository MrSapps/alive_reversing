#pragma once

#include "SligOrder.hpp"

// A Glukkon he holds has a Slig shoot: it hears "hey", turns to the Glukkon, and "kill 'em" has it fire that way for a while. So the Glukkon speaks from the side
// the target is on, seen from the Slig, and from another height than theirs: what flies there flies past it too.
// May know: the Sligs and the hunters (View). About 60 lines (OrderFire.cpp).
namespace BotCore {

class OrderFire final : public SligOrder
{
public:
    OrderFire(const Glukkon& glukkon, const Sligger& slig, u32 target, u32 stopKey, Cell at, const GlukkonWays::Way& way) : SligOrder(glukkon, slig, way), mTarget(target), mStopKey(stopKey), mAt(at) {}
    Facts Changes() const override { return {Dead(mTarget), Changed(mStopKey)}; }
    Lines Do(const View& view) const override;
    std::string Text() const override { return Name() + " has " + ItsName() + " shoot #" + std::to_string(mTarget); }
    static void Find(const View& view, Offers& offers);

private:
    static std::vector<Cell> From(const View& view, Cell slig, Cell target);
    u32 mTarget;
    u32 mStopKey;
    Cell mAt; // where the target is
};

} // namespace BotCore
