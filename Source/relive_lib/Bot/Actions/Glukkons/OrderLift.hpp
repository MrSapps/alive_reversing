#pragma once

#include "SligOrder.hpp"

// A Glukkon he holds can not work a lift: it stands on the platform beside a Slig that has stopped on the middle of it, and tells that one "do it". The lift goes
// to its other end with both (Slig::Brain_ListenToGlukkon_IdleListen, Slig::Motion_46_LiftGrip).
// May know: the map's rides, the Sligs (WorldView). About 60 lines (OrderLift.cpp).
namespace BotCore {

class OrderLift final : public SligOrder
{
public:
    // ride: the map's edge; floor: the one it is on then (GlukkonsHere::Floors)
    OrderLift(const Glukkon& glukkon, const Stand& slig, s32 ride, s32 floor, const GlukkonWays::Way& way) : SligOrder(glukkon, slig, way), mRide(ride), mFloor(floor) {}
    Facts ExpectedResult() const override { return {GlukkonOn(mGlukkon.mId, mFloor), IsOn(mSlig.mId, mFloor)}; }
    Lines InputToPerform(const WorldView& view) const override;
    std::string Text() const override { return Name() + " has " + ItsName() + " send the lift by way#" + std::to_string(mRide); }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    static std::vector<Cell> Platform(const WorldView& view, Cell on);
    s32 mRide;
    s32 mFloor;
};

} // namespace BotCore
