#pragma once

#include "../Action.hpp"

// He takes over a Paramite or a Scrab with a chant, has it turn a switch he does not come to (a ring high over a floor beyond a web) and is himself again: one
// line, of the keys that turned it when the game was asked (BeastSurvey). None of it is played unless the whole passes.
// May know: the hunters and the levers (View), the map's errands. About 90 lines (BeastErrand.cpp).
namespace BotCore {

class BeastErrand final : public Action
{
public:
    BeastErrand(u32 beast, const Lever& ring) : mBeast(beast), mRing(ring) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {In(Who::Abe(), {PlaceKind::eSligScreen, mBeast})}; } // (his chant takes one that is on his screen)
    Facts Changes() const override;
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    bool IsAMatterOfWhen() const override { return true; } // (another may be nearer to him, or it is on its way off the screen)
    Tried WhatItTries() const override { return Tried::eCell; }
    std::string Text() const override { return "Have hunter#" + std::to_string(mBeast) + " pull ring#" + std::to_string(mRing.mId); }
    // Each ring he has no way to himself, by each beast a chant takes that is near it
    static void Find(const View& view, Offers& offers);
    // The rings he has no way to and that are not pulled
    static std::vector<Lever> RingsOutOfReach(const View& view);
    // The switches of the path the errands hang on, as one number: a gate that opens is another way for a beast
    static u64 SwitchesOf(const View& view);
    static Line TakeIt(u32 beast);                                            // the chant, until it stands and takes a key
    static Line TheLeg(u32 beast, const Bot::NavErrand::Leg& leg); // until it stands again
    static Line LetItGo();

private:
    u32 mBeast;
    Lever mRing;
};

} // namespace BotCore
