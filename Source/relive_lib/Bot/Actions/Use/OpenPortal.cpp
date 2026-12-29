#include "OpenPortal.hpp"
#include "../../Moves/Line.hpp"
#include "../../Moves/PortalWay.hpp"
#include <algorithm>
#include <map>
#include <set>

namespace BotCore {

static const s32 kChantAtMost = 120; // search: a portal that hears him is open in about 45 frames

Lines OpenPortal::InputToPerform(const WorldView&) const
{
    return {{Step::HoldUntil(Bot::Btn::eChant, PortalOpen(mPortal), kChantAtMost)}};
}

static u32 PortalOf(const Bot::NavGraph& map, const Bot::NavEdge& edge)
{
    return map.Input().mFeatures[static_cast<std::size_t>(edge.mFeature)].mId;
}

static bool IsShut(const WorldView& view, const Bot::NavEdge& edge)
{
    return edge.mKind == Bot::EdgeKind::ePortal && !view.IsTrue(PortalOpen(PortalOf(view.Map(), edge)));
}

static bool HearsHim(const WorldView& view, const Bot::NavEdge& edge)
{
    const Cell here = view.CellOf(Who::Abe());
    return here >= 0 && PortalWay::HeardFrom(view.Map(), edge, here);
}

static bool HearsHimElsewhere(const WorldView& view, u32 portal)
{
    return !view.CellsOf({PlaceKind::eChantFar, portal}).empty();
}

u32 OpenPortal::OnTheWay(const WorldView& view, const std::vector<s32>& edges)
{
    for (const s32 at : edges)
    {
        const Bot::NavEdge& edge = view.Map().Edges()[static_cast<std::size_t>(at)];
        if (IsShut(view, edge) && (HearsHim(view, edge) || HearsHimElsewhere(view, PortalOf(view.Map(), edge))))
        {
            return PortalOf(view.Map(), edge);
        }
    }
    return 0;
}

// (a word reaches a Mudokon on a ledge from below, and its own ledge comes first in the list)
u32 OpenPortal::OnTheWayTo(const WorldView& view, Place place, const std::vector<s32>& frames)
{
    const std::vector<Cell> cells = view.CellsOf(place);
    const auto to = std::find_if(cells.begin(), cells.end(), [&frames](Cell cell) { return frames[static_cast<std::size_t>(cell)] >= 0; });
    return to == cells.end() ? 0 : OnTheWay(view, view.WayEdges(view.CellOf(Who::Abe()), *to));
}

bool OpenPortal::HasToBeFirst(const WorldView& view, const std::vector<s32>& edges)
{
    return std::any_of(edges.begin(), edges.end(), [&view](s32 at) {
        const Bot::NavEdge& edge = view.Map().Edges()[static_cast<std::size_t>(at)];
        return IsShut(view, edge) && !PortalWay::Taken(view.Map(), edge);
    });
}

void OpenPortal::Find(const WorldView& view, PossibleActions& offers)
{
    std::map<u32, bool> portals; // (the map has an edge for each cell he hops from) -> whether it hears him from here
    std::set<u32> notYet; // those that a stone or a lever has to make first: no way there for them alone
    std::vector<Bot::NavEdge> ways = view.Map().Edges();
    for (std::size_t i = 0; i < view.Map().Exits().size(); i++)
    {
        if (PortalWay::OpenedFromElsewhere(view.Map(), static_cast<s32>(i)))
        {
            ways.push_back(PortalWay::EdgeOut(view.Map(), static_cast<s32>(i)));
        }
    }
    for (const Bot::NavEdge& edge : ways)
    {
        if (IsShut(view, edge))
        {
            portals[PortalOf(view.Map(), edge)] |= HearsHim(view, edge);
            if (view.PortalIsNotThere(edge))
            {
                notYet.insert(PortalOf(view.Map(), edge));
            }
        }
    }
    for (const auto& [portal, hears] : portals)
    {
        if (hears || (notYet.count(portal) == 0 && HearsHimElsewhere(view, portal)))
        {
            offers.Add<OpenPortal>(portal, !hears);
        }
    }
}

} // namespace BotCore
