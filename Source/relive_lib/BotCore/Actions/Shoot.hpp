#pragma once

#include "../Action.hpp"

// The held Slig shoots another Slig: from a cell of its floor (the place eShootFrom, every cell of it: what a shot reaches is the game's, asked
// at each start, never reckoned), facing it, the throw key until it is dead (Dead(id) is the proof). With a Mudokon in between the first line warns it: "look out",
// then waits until it is seen to duck, then shoots over it (nobody dies: the ask's own watch). Offered for each Slig the view sees on its feet, and for each
// hunter (a Slog, a Scrab) where it is now.
// May know: the target's cell (View). About 40 lines (Shoot.cpp).
namespace BotCore {

class Shoot final : public Action
{
public:
    Shoot(u32 sligId, u32 targetId, u32 targetStopKey, bool hunter = false) : mSligId(sligId), mTarget(targetId), mTargetStopKey(targetStopKey), mHunter(hunter) {}
    Who WhoDoes() const override { return Who::Slig(mSligId); }
    Facts Needs() const override { return {Holds(mSligId), In(Who::Slig(mSligId), {PlaceKind::eShootFrom, mTarget})}; }
    Facts Changes() const override { return {Dead(mTarget), Changed(mTargetStopKey)}; }
    Lines Do(const View& view) const override; // {Face(target), Press(throw key), Until(Dead(id))}
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    How DoneBy() const override { return How::eTake; }
    static void Find(const View& view, Offers& offers);

private:
    std::vector<u32> Between(const View& view, Cell from, Cell to) const;
    u32 mSligId;
    u32 mTarget;
    u32 mTargetStopKey;
    bool mHunter; // the target is a Slog or a Scrab: whether a shot kills it the game says
};

} // namespace BotCore
