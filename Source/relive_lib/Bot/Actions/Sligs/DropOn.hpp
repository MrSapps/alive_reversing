#pragma once

#include "../Action.hpp"

// Drop a Slig through a trap door: pull the lever of a trap door in the floor it walks on, and it is dead (Dead(id) is the proof: one that lands alive is a
// failed try). When it is on the door is not reckoned: the ask's starts find it. The same lever where its switch sets a saw going in that floor, or drops a rock on it.
// A hunter that is after him runs on to the door below the lever by itself.
// May know: the lever and the Slig (WorldView), the trap doors of the map. About 60 lines (DropOn.cpp).
namespace BotCore {

class DropOn final : public Action
{
public:
    DropOn(const Lever& lever, u32 who, u32 stopKey, bool hunter = false) : mLever(lever), mWho(who), mStopKey(stopKey), mHunter(hunter) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eLeverStand, mLever.mId})}; }
    Facts ExpectedResult() const override { return {Dead(mWho), Changed(mStopKey)}; }
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    How DoneBy() const override { return How::eDrop; }
    bool IsAMatterOfWhen() const override { return true; }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    Lever mLever;
    u32 mWho;
    u32 mStopKey;
    bool mHunter; // a Scrab or a Slog
};

} // namespace BotCore
