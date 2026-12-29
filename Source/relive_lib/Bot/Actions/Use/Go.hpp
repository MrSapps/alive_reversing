#pragma once

#include "../Action.hpp"

// Into a place: one variant for each cell of it, the nearest by the map's way first, each the whole way as ONE line (a MoveTo for the first
// floor, an Edge for each edge after it) so that the game is asked once for the way and he does not stop at every cell. No cell is thrown out;
// they come in order, and the game says which works. It needs nothing: the line is made from where he stands when it is asked.
// May know: the map's way (WorldView::WayEdges), the place's cells. About 70 lines in all (Go.cpp).
namespace BotCore {

static const s32 kTimesByAKennel = 12; // search: dearer than to fetch what does away with the Slogs first

class Go final : public Action
{
public:
    // portal: one of his own on the way there that is to be opened first (0: none)
    // byAKennel: the way passes a kennel that has Slogs left: only when no other plan does
    Go(Who who, Place place, u32 portal = 0, bool byAKennel = false) : mWho(who), mPlace(place), mPortal(portal), mByAKennel(byAKennel) {}

    Who WhoDoes() const override
    {
        return mWho;
    }
    Facts Preconditions() const override
    {
        // (the Slig's is the pad's while he holds it)
        return mWho.mKind == Who::Kind::eSlig ? Facts{Holds(mWho.mId)} : mPortal != 0 ? Facts{PortalOpen(mPortal)} : Facts{};
    }
    Facts ExpectedResult() const override
    {
        // (off the portal's screen its object is gone and the game makes it anew: its birds are back)
        return mPlace.mKind == PlaceKind::eOffScreen ? Facts{In(mWho, mPlace), BirdsAt(PortalOfOffScreen(mPlace.mId))} : Facts{In(mWho, mPlace)};
    }
    bool Destination(Place& place) const override
    {
        place = mPlace;
        return true;
    }
    Lines InputToPerform(const WorldView& view) const override;
    bool LinesAreOfTheViewAlone() const override { return true; }
    std::size_t GaitsPerWay() const override;
    Cell EndCell(const WorldView& view, std::size_t variant) const override;
    std::string WhyNoLine(const WorldView& view) const override;
    Facts Leaves(const WorldView& view) const override;
    bool WaitsThere() const override { return mPlace.mKind == PlaceKind::eNearer || mPlace.mKind == PlaceKind::eHide; } // (a stop on a way)
    // (with the portal to open first it is the better way still: the plain one, which opens it on the way, is for when he can not chant here)
    s32 Cost(const Bot::NavGraph&) const override
    {
        return mPortal != 0 ? 0 : mByAKennel ? kTimesByAKennel * kRoughCost : kRoughCost;
    }
    std::string Text() const override;

    // One for each place the view has
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    // The cells of the place he tries, each with the frames of the way to it, in the order they are asked
    std::vector<std::pair<s32, Cell>> WaysFrom(const WorldView& view) const;
    void OrderByTheKind(const WorldView& view, std::vector<std::pair<s32, Cell>>& ways) const;
    Who mWho;
    Place mPlace;
    u32 mPortal;
    bool mByAKennel;
};

} // namespace BotCore
