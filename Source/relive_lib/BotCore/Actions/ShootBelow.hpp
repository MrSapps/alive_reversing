#pragma once

#include "../Action.hpp"
#include "../Drops.hpp"

// The held Slig goes for a Slig on the floor below: it walks off the end of its own floor and shoots as soon as it stands. It is one line: a step between
// the two and the other shoots first. Whether it lives through the fall and which way it has to face the game says.
// May know: the two Sligs (View), the ends of floors (Drops).
namespace BotCore {

class ShootBelow final : public Action
{
public:
    ShootBelow(u32 sligId, const Sligger& target, const Drop& drop) : mSligId(sligId), mTarget(target.mId), mTargetStopKey(target.StopperKey()), mTargetCell(target.mFloorCell), mDrop(drop) {}
    Who WhoDoes() const override { return Who::Slig(mSligId); }
    Facts Needs() const override { return {Holds(mSligId)}; }
    Facts Changes() const override { return {Dead(mTarget), Changed(mTargetStopKey)}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return 2 * kRoughCost; }
    std::string Text() const override;
    How DoneBy() const override { return How::eTake; }
    Cell EndCell(const View&, std::size_t) const override { return -1; } // (where it comes down is the game's)
    static void Find(const View& view, Offers& offers);

private:
    u32 mSligId;
    u32 mTarget;
    u32 mTargetStopKey;
    Cell mTargetCell;
    Drop mDrop;
};

} // namespace BotCore
