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
    Rescue(u32 mudId, u32 portalId, bool hello) : mMud(mudId), mPortal(portalId), mHello(hello) {}

    Who WhoDoes() const override
    {
        return Who::Abe();
    }
    bool Destination(Place& place) const override
    {
        place = {PlaceKind::eChant, mPortal};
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
        return kRoughCost;
    }
    std::string Text() const override;

    static void Find(const View& view, Offers& offers);

private:
    u32 mMud;
    u32 mPortal;
    bool mHello; // else it follows him already: no hello
};

} // namespace BotCore
