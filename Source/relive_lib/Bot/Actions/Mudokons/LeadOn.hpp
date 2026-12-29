#pragma once

#include "../Action.hpp"
#include "../../World/Drops.hpp"

// Lead a Mudokon along its own floor to the screen where that floor ends, so that it can be called off the end there (CallOff): it hears him on his screen only.
// Hello until it answers, follow me, and he walks before it until it has come after him onto that screen and waits for a word.
// May know: the Mudokon and the drop (WorldView), the words and the map's way (Lead::Call, WayLine). About 80 lines (LeadOn.cpp).
namespace BotCore {

class LeadOn final : public Action
{
public:
    // number: the drop's place in WorldView::DropsOfPath; screen: that of the end of the floor
    LeadOn(u32 mudId, u32 number, const Drop& drop, s32 screen) : mMud(mudId), mNumber(number), mDrop(drop), mScreen(screen) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override { return {BidesOn(mMud, mScreen), Following(mMud)}; }
    Facts Leaves(const WorldView& view) const override;
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (how far on he is when it has come is the game's)
    Lines InputToPerform(const WorldView& view) const override;
    std::size_t GaitsPerWay() const override { return 2; }
    Facts Keeps(const WorldView&) const override { return {Following(mMud)}; }
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    static void Find(const WorldView& view, PossibleActions& offers); // each Mudokon whose floor ends on another screen than its own

private:
    u32 mMud;
    u32 mNumber;
    Drop mDrop;
    s32 mScreen;
};

// Tell one that follows to wait where it is: his way from there to beyond the edge goes over another screen, and one that follows walks after him meanwhile, off its floor
// or back. He stands by until it listens to nobody any more (150 idle frames, MudokonListens), and later it is called off by a new hello.
class Halt final : public Action
{
public:
    Halt(u32 mudId, s32 screen) : mMud(mudId), mScreen(screen) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {Following(mMud), BidesOn(mMud, mScreen)}; }
    Facts ExpectedResult() const override { return {Fact{Following(mMud).mKey, 0}, NobodyListens()}; }
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost / 2; }
    std::string Text() const override { return "Tell Mudokon#" + std::to_string(mMud) + " to wait"; }
    static void Find(const WorldView& view, PossibleActions& offers); // each Mudokon with each screen where a floor ends that he can not go round without leaving it
    static bool HasTo(const WorldView& view, u32 number);    // his way from the end of that floor to where he calls it off goes over another screen

private:
    u32 mMud;
    s32 mScreen;
};

} // namespace BotCore
