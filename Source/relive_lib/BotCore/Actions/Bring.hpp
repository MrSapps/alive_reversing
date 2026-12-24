#pragma once

#include "../Action.hpp"

// Bring a Mudokon to a lever and let it wait there: he stands where the lever is pulled, calls it, and says "wait" when it has come. Then the lever can be pulled
// with it standing between the things that hang on it. When to call it (a saw on its way) is the ask's start.
// May know: the Mudokon and the lever (View), the words (Line).
namespace BotCore {

class Bring final : public Action
{
public:
    Bring(u32 mudId, u32 leverId) : mMud(mudId), mLever(leverId) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {In(Who::Abe(), {PlaceKind::eLeverStand, mLever}), NobodyListens()}; }
    Facts Changes() const override { return {WaitsBy(mMud, mLever)}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Bring Mudokon#" + std::to_string(mMud) + " to lever#" + std::to_string(mLever); }
    static void Find(const View& view, Offers& offers); // each Mudokon that works on a lever's screen

private:
    u32 mMud;
    u32 mLever;
};

} // namespace BotCore
