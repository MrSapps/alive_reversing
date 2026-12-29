#pragma once

#include "../Action.hpp"

// Call one Mudokon to follow him: hello until it answers, "follow me" until it does. One that is sad or angry is soothed first (Soothe), a sick one healed.
// May know: the words (Line).
namespace BotCore {

class Call final : public Action
{
public:
    explicit Call(u32 mudId) : mMud(mudId) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eHello, mMud}), NobodyListens(), AtEase(mMud)}; }
    Facts ExpectedResult() const override { return {Following(mMud), Fact{NobodyListens().mKey, 0}}; }
    Lines InputToPerform(const WorldView&) const override
    {
        return {{Step::Say(Speak::eHello), Step::Until(Answered(mMud)), Step::SayTo(Speak::eFollowMe, mMud), Step::Until(Following(mMud))}};
    }
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    Tried WhatItTries() const override { return Tried::eCell; } // (the one nearest to him answers)
    std::string Text() const override { return "Call Mudokon#" + std::to_string(mMud); }

private:
    u32 mMud;
};

} // namespace BotCore
