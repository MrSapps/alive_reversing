#pragma once

#include "../Action.hpp"
#include "../Drops.hpp"

// Lead a Mudokon along its own floor to the screen where that floor ends, so that it can be called off the end there (CallOff): it hears him on his screen only.
// Hello until it answers, follow me, and he walks before it until it has come after him onto that screen and waits for a word.
// May know: the Mudokon and the drop (View), the words and the map's way (Lead::Call, WayLine). About 80 lines (LeadOn.cpp).
namespace BotCore {

class LeadOn final : public Action
{
public:
    // number: the drop's place in View::DropsOfPath
    LeadOn(u32 mudId, u32 number, const Drop& drop) : mMud(mudId), mNumber(number), mDrop(drop) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override;
    Facts Changes() const override { return {Following(mMud)}; }
    Facts Leaves(const View& view) const override;
    Cell EndCell(const View&, std::size_t) const override { return -1; } // (how far on he is when it has come is the game's)
    Lines Do(const View& view) const override;
    std::size_t GaitsPerWay() const override { return 2; }
    Facts Keeps(const View&) const override { return {Following(mMud)}; }
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    static void Find(const View& view, Offers& offers); // each Mudokon whose floor ends on another screen than its own

private:
    u32 mMud;
    u32 mNumber;
    Drop mDrop;
};

} // namespace BotCore
