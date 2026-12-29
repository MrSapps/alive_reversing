#pragma once

#include "../Action.hpp"

// Chant a bird portal of his own open from where he stands, on its screen and too far off for its doves to mind him, or else from another place on its screen,
// where he goes first: a ledge over it, out of the reach of whoever runs about below, or across a gap where its own floor is too short. It stays open: he goes in when the time is right (Go needs it first, when
// its way leads through such a portal), and nobody can scare its doves any more.
// May know: the portal's edge in the map (PortalWay). About 40 lines (OpenPortal.cpp).
namespace BotCore {

class OpenPortal final : public Action
{
public:
    // fromElsewhere: he goes to where it hears him first, else it hears him from here
    OpenPortal(u32 portalId, bool fromElsewhere) : mPortal(portalId), mFromElsewhere(fromElsewhere) {}
    Who WhoDoes() const override { return Who::Abe(); }
    // (its birds scattered are back when its screen is loaded again)
    Facts Preconditions() const override { return mFromElsewhere ? Facts{In(Who::Abe(), {PlaceKind::eChantFar, mPortal}), BirdsAt(mPortal)} : Facts{BirdsAt(mPortal)}; }
    Facts ExpectedResult() const override { return {PortalOpen(mPortal)}; }
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost / 2; } // (it and the way after it cost less than the plain way)
    std::string Text() const override { return "Open portal#" + std::to_string(mPortal); }
    static void Find(const WorldView& view, PossibleActions& offers);
    // The first portal of his own on the way that is shut and hears him from where he stands or from elsewhere on its screen (0: none)
    static u32 OnTheWay(const WorldView& view, const std::vector<s32>& edges);
    // The same for the way to a place: to the first of its cells that he has a way to, by the frames to each cell of the map (WorldView::FramesFrom)
    static u32 OnTheWayTo(const WorldView& view, Place place, const std::vector<s32>& frames);
    // The way leads through one that can not be opened from where he would hop in: it is no way before that is done
    static bool HasToBeFirst(const WorldView& view, const std::vector<s32>& edges);

private:
    u32 mPortal;
    bool mFromElsewhere;
};

} // namespace BotCore
