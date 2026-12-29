#pragma once

#include "../Action.hpp"

// Chant a Mudokon out: one that is by a portal, on its height and within a screen of it, runs in by itself when that opens (Mudokon::FindBirdPortal), at its
// work or beside him. So he only stands where the doves do not mind him and chants until the portal has taken it. When to begin (a saw on its way) is
// the ask's start. One offer for each Mudokon and portal, and one from the other floors of the portal's screen, which comes after it.
// May know: the Mudokon and the portal (WorldView). About 40 lines (Rescue.cpp).
namespace BotCore {

class Rescue final : public Action
{
public:
    // chant: where he chants from, the portal's own floor (eChant) or another one of its screen (eChantFar)
    Rescue(const Mudokon& mud, Place chant) : mMud(mud.mId), mPortal(chant.mId), mChant(chant), mSwitch(mud.mRescueSwitch), mHangs(mud.mHangs) {}

    Who WhoDoes() const override
    {
        return Who::Abe();
    }
    Facts Preconditions() const override;
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    Facts Keeps(const WorldView& view) const override;
    Facts Ends(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override;
    // (a chant with a Slig on the screen scatters the birds, BirdPortal::VUpdate: it is for when the Slig has walked off it)
    bool IsAMatterOfWhen() const override { return true; }

    static void Find(const WorldView& view, PossibleActions& offers);

private:
    u32 mMud;
    u32 mPortal;
    Place mChant;
    s32 mSwitch;
    std::vector<u32> mHangs;
};

} // namespace BotCore
