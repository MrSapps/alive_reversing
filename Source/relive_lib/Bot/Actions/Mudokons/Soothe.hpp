#pragma once

#include "../Action.hpp"

// An angry or a sad Mudokon does nothing it is told: hello until it answers, then sorry, and it is itself again (Exoddus; the guide: "say Hi and Sorry to each Mudokon in turn").
// May know: the words (Line), the moods (WorldView).
namespace BotCore {

class Soothe final : public Action
{
public:
    // calls: and "follow me" at once, while it listens
    Soothe(u32 mudId, bool calls) : mMud(mudId), mCalls(calls) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eHello, mMud}), NobodyListens()}; }
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    Tried WhatItTries() const override { return Tried::eCell; } // (the one nearest to him answers)
    std::string Text() const override { return "Say sorry to Mudokon#" + std::to_string(mMud) + (mCalls ? " and call it" : ""); }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    u32 mMud;
    bool mCalls;
};

} // namespace BotCore
