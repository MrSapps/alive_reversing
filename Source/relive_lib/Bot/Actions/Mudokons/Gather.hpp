#pragma once

#include "../Action.hpp"

// Call the Mudokons of one screen together: "all o' ya" until each of them waits for a word, "follow me" until each follows. Where the game has no
// such word there is no crew that hears it, and the try says so.
// May know: the Mudokons (WorldView), the words (Line).
namespace BotCore {

class Gather final : public Action
{
public:
    // screen: where each of them has to be by then, brought there from elsewhere (-1: they are all there)
    explicit Gather(const std::vector<u32>& crew, s32 screen = -1) : mCrew(crew), mScreen(screen) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    Tried WhatItTries() const override { return Tried::eCell; }
    std::string Text() const override { return "Gather the " + std::to_string(mCrew.size()) + " Mudokons with #" + std::to_string(mCrew.front()) + (mScreen >= 0 ? " and #" + std::to_string(mCrew.back()) : ""); }
    static void Find(const WorldView& view, PossibleActions& offers); // each crew

private:
    std::vector<u32> mCrew;
    s32 mScreen;
};

} // namespace BotCore
