#pragma once

#include "SligOrder.hpp"

// A Glukkon he holds takes a Slig along over an end of their floor, to the lever or the lift below: "come here", and it goes over first; the Slig walks after it and falls
// too (Slig::Brain_ListenToGlukkon_Moving looks at walls only). A lift takes both by itself (OrderLift).
// May know: the map's falls, the Sligs (WorldView). About 60 lines (OrderAlong.cpp).
namespace BotCore {

class OrderAlong final : public SligOrder
{
public:
    // fall: the map's edge; floor: the one it leads to (GlukkonsHere::FloorOf)
    OrderAlong(const Glukkon& glukkon, const Stand& slig, s32 fall, s32 floor, const GlukkonWays::Way& way) : SligOrder(glukkon, slig, way), mEdge(fall), mTo(floor) {}
    Facts ExpectedResult() const override { return {GlukkonOn(mGlukkon.mId, mTo), IsOn(mSlig.mId, mTo)}; }
    Lines InputToPerform(const WorldView& view) const override;
    std::string Text() const override { return Name() + " takes " + ItsName() + " along by way#" + std::to_string(mEdge); }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    s32 mEdge;
    s32 mTo;
};

} // namespace BotCore
