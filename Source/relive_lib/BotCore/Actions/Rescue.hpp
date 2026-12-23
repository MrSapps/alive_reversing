#pragma once

#include "../Action.hpp"

// Bring a Mudokon to a portal and chant it out: hello until it answers, follow me until it follows, to a chant cell until it stands by the
// portal, chant until the portal has taken it. The saws, a dropper or a Slig on the way are the game's to say: the follower is kept alive in
// every pass of the ask (Keeps). One offer for each Mudokon and portal; a variant for each chant cell, the nearest first.
// May know: the Mudokon and the portal (View), the words and keys (Line). About 80 lines in all (Rescue.cpp).
namespace BotCore {

class Rescue final : public Action
{
public:
    enum class From : u8
    {
        eHello,       // he says hello to it first
        eFollowing,   // it follows him already
        eStandsThere, // it works or stands by the portal and runs in by itself when that opens (Mudokon::FindBirdPortal): only a chant
    };
    // chant: where he chants from, the portal's own floor (eChant) or another one of its screen (eChantFar)
    Rescue(u32 mudId, Place chant, From from) : mMud(mudId), mPortal(chant.mId), mChant(chant), mFrom(from) {}

    Who WhoDoes() const override
    {
        return Who::Abe();
    }
    bool Destination(Place& place) const override
    {
        place = mChant;
        return true;
    }
    Facts Needs() const override;
    Facts Changes() const override;
    Lines Do(const View& view) const override;
    std::size_t GaitsPerWay() const override;
    std::string WhyNoLine(const View& view) const override;
    Facts Keeps(const View& view) const override;
    Facts Ends(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override
    {
        // (from another floor only when nothing on the portal's own floor does it: dearer than waiting there for a Mudokon to give up)
        static const s32 kFromAnotherFloor = 12; // search: orders the plans only
        return mChant.mKind == PlaceKind::eChantFar ? kFromAnotherFloor * kRoughCost : kRoughCost;
    }
    std::string Text() const override;

    static void Find(const View& view, Offers& offers);

private:
    u32 mMud;
    u32 mPortal;
    Place mChant;
    From mFrom;
};

} // namespace BotCore
