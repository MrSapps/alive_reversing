#pragma once

#include "../Action.hpp"

// Knock the meat of a sack down for who eats it (a Paramite): he jumps up at it, it falls to the floor below him, and the pack is busy there while he is up on the ledge under
// the sack. Nothing is picked up and nothing thrown: it is for when he has none left. The line ends when the game says that this one eats.
// May know: the sack and the eater (View), and that meat falls. About 50 lines (KnockDown.cpp).
namespace BotCore {

class KnockDown final : public Action
{
public:
    KnockDown(u32 sackId, const Target& eater) : mSack(sackId), mEater(eater) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {In(Who::Abe(), {PlaceKind::eGiver, mSack})}; }
    Facts Changes() const override { return {Changed(mEater.mStopKey), Thrown(Throwing::eGiven)}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override;
    u32 TurnsAway() const override { return mEater.mStopKey; }
    static void Find(const View& view, Offers& offers); // each sack over a floor that an eater is on, with each such eater

private:
    u32 mSack;
    Target mEater;
};

} // namespace BotCore
