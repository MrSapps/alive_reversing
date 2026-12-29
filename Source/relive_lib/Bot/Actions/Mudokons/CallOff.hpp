#pragma once

#include "../Action.hpp"
#include "../../World/Drops.hpp"

// Call a Mudokon off the end of its floor: he stands beyond the edge on its screen, says "follow me", it comes as far as the edge and waits; "follow me"
// once more and it steps off and falls to the floor below (Drops.hpp has the game's rule). When to say it (a saw on its way) is the ask's start.
// May know: the Mudokon and the drop (WorldView), the words (Line). About 60 lines (CallOff.cpp).
namespace BotCore {

class CallOff final : public Action
{
public:
    // number: the drop's place in WorldView::DropsOfPath; hello: it does not follow him yet
    // ledTo: the screen of the edge, where it is on another now: it hears a hello on its own screen only, and is led on first (LeadOn); -1: it need not be
    CallOff(u32 mudId, u32 number, const Drop& drop, bool hello, s32 ledTo = -1) : mMud(mudId), mNumber(number), mDrop(drop), mHello(hello), mLedTo(ledTo) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override { return {StandsOn(mMud, mDrop.mTo), Following(mMud)}; }
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    u32 mMud;
    u32 mNumber;
    Drop mDrop;
    bool mHello;
    s32 mLedTo;
};

} // namespace BotCore
