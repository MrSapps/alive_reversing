#include "OpenPortal.hpp"
#include "../Line.hpp"
#include "../PortalWay.hpp"
#include <algorithm>
#include <set>

namespace BotCore {

static const s32 kChantAtMost = 120; // search: a portal that hears him is open in about 45 frames

Lines OpenPortal::Do(const View&) const
{
    return {{Step::HoldUntil(Bot::Btn::eChant, PortalOpen(mPortal), kChantAtMost)}};
}

static u32 PortalOf(const Bot::NavGraph& map, const Bot::NavEdge& edge)
{
    return map.Input().mFeatures[static_cast<std::size_t>(edge.mFeature)].mId;
}

static bool HearsHim(const View& view, const Bot::NavEdge& edge)
{
    const Cell here = view.CellOf(Who::Abe());
    return here >= 0 && edge.mKind == Bot::EdgeKind::ePortal && !view.IsTrue(PortalOpen(PortalOf(view.Map(), edge))) && PortalWay::HeardFrom(view.Map(), edge, here);
}

u32 OpenPortal::OnTheWay(const View& view, const std::vector<s32>& edges)
{
    const auto portal = std::find_if(edges.begin(), edges.end(), [&view](s32 edge) { return HearsHim(view, view.Map().Edges()[static_cast<std::size_t>(edge)]); });
    return portal == edges.end() ? 0 : PortalOf(view.Map(), view.Map().Edges()[static_cast<std::size_t>(*portal)]);
}

void OpenPortal::Find(const View& view, Offers& offers)
{
    std::set<u32> portals; // (the map has an edge for each cell he hops from)
    for (const Bot::NavEdge& edge : view.Map().Edges())
    {
        if (HearsHim(view, edge))
        {
            portals.insert(PortalOf(view.Map(), edge));
        }
    }
    for (const u32 portal : portals)
    {
        offers.Add<OpenPortal>(portal);
    }
}

} // namespace BotCore
