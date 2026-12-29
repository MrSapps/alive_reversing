#pragma once

#include "../Action.hpp"
#include "../../World/Drops.hpp"

// The held Slig goes for a Slig on a floor below: it walks off the end of its own floor, and of those between, and shoots as soon as it stands there. It is one line: a step between
// the two and the other shoots first. Whether it lives through the fall and which way it has to face the game says.
// May know: the two Sligs (WorldView), the ends of floors (Drops).
namespace BotCore {

class ShootBelow final : public Action
{
public:
    ShootBelow(u32 sligId, const Sligger& target, const std::vector<Drop>& way) : mSligId(sligId), mTarget(target.mId), mTargetStopKey(target.StopperKey()), mTargetCell(target.mFloorCell), mWay(way) {}
    Who WhoDoes() const override { return Who::Slig(mSligId); }
    Facts Preconditions() const override { return {Holds(mSligId)}; }
    Facts ExpectedResult() const override { return {Dead(mTarget), Changed(mTargetStopKey)}; }
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return static_cast<s32>(mWay.size() + 1) * kRoughCost; }
    std::string Text() const override;
    How DoneBy() const override { return How::eTake; }
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (where it comes down is the game's)
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    std::vector<u32> InTheWay(const WorldView& view, bool left) const;
    u32 mSligId;
    u32 mTarget;
    u32 mTargetStopKey;
    Cell mTargetCell;
    std::vector<Drop> mWay;
};

} // namespace BotCore
