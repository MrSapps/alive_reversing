#pragma once

#include "../Action.hpp"
#include "../Drops.hpp"

// Call a Mudokon off the end of its floor: he stands beyond the edge on its screen, says "follow me", it comes as far as the edge and waits; "follow me"
// once more and it steps off and falls to the floor below (Drops.hpp has the game's rule). When to say it (a saw on its way) is the ask's start.
// May know: the Mudokon and the drop (View), the words (Line). About 60 lines (CallOff.cpp).
namespace BotCore {

class CallOff final : public Action
{
public:
    // number: the drop's place in View::DropsOfPath; hello: it does not follow him yet
    CallOff(u32 mudId, u32 number, const Drop& drop, bool hello) : mMud(mudId), mNumber(number), mDrop(drop), mHello(hello) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override;
    Facts Changes() const override { return {StandsOn(mMud, mDrop.mTo), Following(mMud)}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    static void Find(const View& view, Offers& offers);

private:
    u32 mMud;
    u32 mNumber;
    Drop mDrop;
    bool mHello;
};

} // namespace BotCore
