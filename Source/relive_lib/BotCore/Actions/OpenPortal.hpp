#pragma once

#include "../Action.hpp"

// Chant a bird portal of his own open from where he stands, on its screen and too far off for its doves to mind him. It stays open: he goes in when the time is
// right (Go needs it first, when its way leads through a portal that hears him from here), and whoever runs about below can scare its doves no more.
// May know: the portal's edge in the map (PortalWay). About 30 lines (OpenPortal.cpp).
namespace BotCore {

class OpenPortal final : public Action
{
public:
    explicit OpenPortal(u32 portalId) : mPortal(portalId) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {BirdsAt(mPortal)}; } // (scattered they are back when its screen is loaded again)
    Facts Changes() const override { return {PortalOpen(mPortal)}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost / 2; } // (it and the way after it cost less than the plain way)
    std::string Text() const override { return "Open portal#" + std::to_string(mPortal); }
    static void Find(const View& view, Offers& offers);
    // The first portal of his own on the way that is shut and hears him from where he stands (0: none)
    static u32 OnTheWay(const View& view, const std::vector<s32>& edges);

private:
    u32 mPortal;
};

} // namespace BotCore
