#pragma once

#include "../Action.hpp"

// Drop a Mudokon through a trap door to the floor below: one that walks on past him (it can not see) is called from the lever's stand (CallTo), and the
// lever is pulled as it crosses the door. When that is is not reckoned: the ask's starts find it. StandsOn of the floor below is the proof; a portal of
// that floor it then stands in reach of (the game's own test) has it by it.
// May know: the lever and the Mudokon (WorldView), the trap doors of the map (Drops). About 60 lines (DropMud.cpp).
namespace BotCore {

class DropMud final : public Action
{
public:
    // from, to: the stretch of floor the door is in and the one under it; by: the portals it is in reach of once it is down
    DropMud(const Lever& lever, u32 mudId, s32 from, s32 to, const std::vector<u32>& by) : mLever(lever), mMud(mudId), mFrom(from), mTo(to), mBy(by) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eLeverStand, mLever.mId}), Following(mMud), StandsOn(mMud, mFrom)}; }
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Drop Mudokon#" + std::to_string(mMud) + " by lever#" + std::to_string(mLever.mId); }
    bool IsAMatterOfWhen() const override { return true; }
    // Each Mudokon that walks on, with each lever of a trap door in its floor: the call and the drop
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    Lever mLever;
    u32 mMud;
    s32 mFrom;
    s32 mTo;
    std::vector<u32> mBy;
};

} // namespace BotCore
