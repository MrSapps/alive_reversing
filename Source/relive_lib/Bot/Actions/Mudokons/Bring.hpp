#pragma once

#include "../Action.hpp"

// Bring a Mudokon to a lever and let it wait there: he stands by the lever, calls it, and says "wait" when it has come. Then the lever can be pulled
// with it standing between the things that hang on it. When to call it (a saw on its way) is the ask's start.
// May know: the Mudokon and the lever (WorldView), the words (Line).
namespace BotCore {

class Bring final : public Action
{
public:
    Bring(u32 mudId, u32 leverId) : mMud(mudId), mLever(leverId) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eBesideLever, mLever}), NobodyListens()}; }
    Facts ExpectedResult() const override { return {WaitsBy(mMud, mLever)}; }
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    Tried WhatItTries() const override { return Tried::eCell; } // (it stops a step short of him: where that is, is his choice)
    std::string Text() const override { return "Bring Mudokon#" + std::to_string(mMud) + " to lever#" + std::to_string(mLever); }
    static void Find(const WorldView& view, PossibleActions& offers); // each Mudokon that works on a lever's screen

private:
    u32 mMud;
    u32 mLever;
};

} // namespace BotCore
