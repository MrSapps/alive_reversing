#pragma once

#include "../Action.hpp"

// Call the Mudokons of one screen together: "all o' ya" until each of them waits for a word, "follow me" until each follows. Where the game has no
// such word there is no crew that hears it, and the try says so.
// May know: the Mudokons (View), the words (Line).
namespace BotCore {

class Gather final : public Action
{
public:
    explicit Gather(const std::vector<u32>& crew) : mCrew(crew) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {In(Who::Abe(), {PlaceKind::eHello, mCrew.front()})}; }
    Facts Changes() const override;
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    Tried WhatItTries() const override { return Tried::eCell; }
    std::string Text() const override { return "Gather the " + std::to_string(mCrew.size()) + " Mudokons with #" + std::to_string(mCrew.front()); }
    static void Find(const View& view, Offers& offers); // each crew

private:
    std::vector<u32> mCrew;
};

} // namespace BotCore
