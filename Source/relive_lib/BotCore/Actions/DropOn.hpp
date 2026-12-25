#pragma once

#include "../Action.hpp"

// Drop a Slig through a trap door: pull the lever of a trap door in the floor it walks on, and it is dead (Dead(id) is the proof: one that lands alive is a
// failed try). When it is on the door is not reckoned: the ask's starts find it. The same lever where its switch sets a saw going in that floor.
// May know: the lever and the Slig (View), the trap doors of the map. About 60 lines (DropOn.cpp).
namespace BotCore {

class DropOn final : public Action
{
public:
    DropOn(const Lever& lever, u32 sligId, u32 stopKey) : mLever(lever), mSlig(sligId), mStopKey(stopKey) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {In(Who::Abe(), {PlaceKind::eLeverStand, mLever.mId})}; }
    Facts Changes() const override { return {Dead(mSlig), Changed(mStopKey)}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    How DoneBy() const override { return How::eDrop; }
    bool IsAMatterOfWhen() const override { return true; }
    static void Find(const View& view, Offers& offers);

private:
    Lever mLever;
    u32 mSlig;
    u32 mStopKey;
};

} // namespace BotCore
