#pragma once

#include "../Action.hpp"

// Knock the meat of a sack down for who eats it (a Paramite): he jumps up at it, it falls to the floor below him, and the pack is busy there while he is up on the ledge under
// the sack. Nothing is picked up and nothing thrown: it is for when he has none left. The line ends when the game says that this one eats.
// Or for himself, where it does not come to lie on the floor he stands on (a gap beside it): it is knocked down first, and then he goes to where it lies.
// May know: the sack and the eater (WorldView), and that meat falls. About 50 lines (KnockDown.cpp).
namespace BotCore {

class KnockDown final : public Action
{
public:
    KnockDown(u32 sackId, const Target& eater) : mSack(sackId), mEater(eater) {}
    // (no sack, 0: it has given already, and what it gave falls still)
    KnockDown(u32 sackId, s32 gives) : mSack(sackId), mGives(gives) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override;
    Facts ComesLater() const override;
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override;
    u32 TurnsAway() const override { return mEater.mStopKey; }
    static void Find(const WorldView& view, PossibleActions& offers); // each sack for himself; and each over a floor that an eater is on, with each such eater

private:
    u32 mSack;
    Target mEater;
    s32 mGives = 0; // for himself: so many (0: for the eater)
};

} // namespace BotCore
