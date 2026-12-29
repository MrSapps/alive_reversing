#pragma once

#include "../Action.hpp"

// Call a Mudokon from a lever's stand: hello until it answers, "follow me" until it comes. One that can not see walks towards him and on past him, over
// what the lever opens (DropMud).
// May know: the Mudokon and the lever (WorldView), the words (Line).
namespace BotCore {

class CallTo final : public Action
{
public:
    CallTo(u32 mudId, u32 leverId) : mMud(mudId), mLever(leverId) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eLeverStand, mLever}), NobodyListens()}; }
    Facts ExpectedResult() const override { return {Following(mMud)}; }
    Lines InputToPerform(const WorldView&) const override
    {
        return {{Step::Say(Speak::eHello), Step::Until(Answered(mMud)), Step::SayTo(Speak::eFollowMe, mMud), Step::Until(Following(mMud))}};
    }
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    Tried WhatItTries() const override { return Tried::eCell; } // (which side of him it comes from is the cell's)
    std::string Text() const override { return "Call Mudokon#" + std::to_string(mMud) + " to lever#" + std::to_string(mLever); }

private:
    u32 mMud;
    u32 mLever;
};

} // namespace BotCore
