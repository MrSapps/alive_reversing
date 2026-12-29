#include "SligTeleport.hpp"
#include "../Use/TeleportTo.hpp"
#include <algorithm>
#include <iterator>

namespace BotCore {

static const s32 kPull = 4; // search: turns the key is held: it is taken away in the middle of the pull, so nobody sees the end of that

Facts SligTeleport::Leaves(const WorldView& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom(mPlace))
    {
        left.push_back(In(Who::Slig(mSlig), place));
    }
    return left;
}

static bool Walks(const WorldView& view, Cell from, Cell to)
{
    return from == to || !view.SligsWay(from, to).empty();
}

static Cell NearestOf(const WorldView& view, Cell from, const std::vector<Cell>& cells)
{
    Cell nearest = -1;
    std::size_t edges = 0;
    for (const Cell cell : cells)
    {
        const std::size_t way = cell == from ? 0 : view.SligsWay(from, cell).size();
        if ((cell == from || way > 0) && (nearest < 0 || way < edges))
        {
            nearest = cell;
            edges = way;
        }
    }
    return nearest;
}

Lines SligTeleport::InputToPerform(const WorldView& view) const
{
    Lines lines;
    const Cell here = view.CellOf(Who::Slig(mSlig));
    const auto lever = std::find_if(view.Levers().begin(), view.Levers().end(), [this](const Lever& l) { return l.mId == mLever; });
    const auto walk = [&view](Cell from, Cell to) { return from == to ? Line() : WayLine(view.Map(), view.SligsWay(from, to), Bot::Gait::eWalk); };
    for (const Lever::Stand& stand : here < 0 || lever == view.Levers().end() ? std::vector<Lever::Stand>() : lever->mStands)
    {
        const Cell lands = TeleportTo::Lands(view, *lever, stand.mCell);
        const Cell to = lands >= 0 && Walks(view, here, stand.mCell) ? NearestOf(view, lands, view.CellsOf(mPlace)) : -1;
        if (to < 0)
        {
            continue;
        }
        Line line = walk(here, stand.mCell);
        line.insert(line.end(), {Step::Face(stand.mFaceLeft), Step::Hold(Bot::Btn::eAction, kPull), Step::Until(At(Who::Slig(mSlig), lands))});
        const Line on = walk(lands, to);
        line.insert(line.end(), on.begin(), on.end());
        lines.push_back(line);
    }
    return lines;
}

// What a held Slig goes to a place for: a lever, a cell to shoot from (Go::Find)
static std::vector<Place> PlacesForASlig(const WorldView& view)
{
    std::vector<Place> places;
    std::copy_if(view.Places().begin(), view.Places().end(), std::back_inserter(places), [](const Place& place) { return place.mKind == PlaceKind::eLeverStand || place.mKind == PlaceKind::eShootFrom; });
    return places;
}

void SligTeleport::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Lever& lever : view.Levers())
    {
        for (const Lever::Stand& stand : lever.mStands)
        {
            const Cell lands = TeleportTo::Lands(view, lever, stand.mCell);
            for (const Sligger& slig : lands >= 0 ? view.Sligs() : std::vector<Sligger>())
            {
                if (!slig.mDrivable || slig.mFloorCell < 0 || !Walks(view, slig.mFloorCell, stand.mCell))
                {
                    continue;
                }
                for (const Place& place : PlacesForASlig(view))
                {
                    if (!view.WalksTo(slig, place) && NearestOf(view, lands, view.CellsOf(place)) >= 0)
                    {
                        offers.Add<SligTeleport>(slig.mId, lever.mId, place);
                    }
                }
            }
        }
    }
}

} // namespace BotCore
