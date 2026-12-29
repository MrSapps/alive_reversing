#pragma once

#include "../Action.hpp"

// A chant with the ring's power on him: what the game lets the ring blow up on his screen is gone (AbilityRing::CollideWithObjects: a mine, a bomb, a flying
// mine, the claw that watches for a chant, a Slig). Where on the screen he may stand for it the game says.
// May know: the things of a screen the ring does away with (WorldView::RingTargets).
namespace BotCore {

class RingBlast final : public Action
{
public:
    RingBlast(u32 screen, const std::vector<RingTarget>& things) : mScreen(screen), mThings(things) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {HasRing(), In(Who::Abe(), {PlaceKind::eScreenOf, mThings.front().mId})}; }
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Blast screen#" + std::to_string(mScreen) + " with the ring"; }
    Tried WhatItTries() const override { return Tried::eCell; }
    static void Find(const WorldView& view, PossibleActions& offers); // every screen with something of it

private:
    u32 mScreen = 0;
    std::vector<RingTarget> mThings;
};

} // namespace BotCore
