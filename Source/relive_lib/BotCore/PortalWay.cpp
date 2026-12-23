#include "PortalWay.hpp"
#include "../../AliveLibAO/Abe.hpp"
#include "../../AliveLibAO/BirdPortal.hpp"
#include "../../AliveLibAO/Math.hpp"
#include "ViewPlaces.hpp"
#include <cstdlib>

namespace BotCore {

static const Bot::NavFeature& PortalOf(const Bot::NavGraph& map, const Bot::NavEdge& edge)
{
    return map.Input().mFeatures[static_cast<std::size_t>(edge.mFeature)];
}

static PortalSpot SpotOfFeature(const Bot::NavGraph& map, const Bot::NavFeature& portal)
{
    return SpotOf(map, {portal.mX1, portal.mY1, portal.mX2 - portal.mX1, portal.mY2 - portal.mY1}, portal.mHalf);
}

// The first cell on his way to the portal from which a hop takes him in (Abe::kCellsAHopIntoAPortal), on the floor he chants from; -1: none
Cell PortalWay::HopFrom(const Bot::NavGraph& map, const Bot::NavEdge& edge)
{
    const s32 x = SpotOfFeature(map, PortalOf(map, edge)).mX;
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const s32 reach = FP_GetExponent(ScaleToGridSize(ScaleOf(from.mHalf)) * FP_FromInteger(AO::Abe::kCellsAHopIntoAPortal));
    Cell best = -1;
    s32 farthest = -1;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        const s32 before = edge.mLeft ? n.mX - x : x - n.mX;
        if (n.mLine == from.mLine && n.mHalf == from.mHalf && !n.mHazard && !n.mRide && before >= 0 && before <= reach && before > farthest)
        {
            farthest = before;
            best = static_cast<Cell>(i);
        }
    }
    return best;
}

bool PortalWay::Taken(const Bot::NavGraph& map, const Bot::NavEdge& edge)
{
    const Bot::NavFeature& portal = PortalOf(map, edge);
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const PortalSpot spot = SpotOfFeature(map, portal);
    const FP dx = FP_FromInteger(std::abs(from.mX - spot.mX));
    const FP dy = FP_FromInteger(std::abs(from.mY - spot.mY));
    return !AO::BirdPortal::ScaresDoves(ReliveTypes::eAbe, dx, dy, ScaleOf(from.mHalf), ScaleOf(portal.mHalf)) && HopFrom(map, edge) >= 0;
}

std::vector<Bot::LineStep> PortalWay::Steps(const Bot::NavGraph& map, const Bot::NavEdge& edge, const LiveFact& live)
{
    const Cell hop = HopFrom(map, edge);
    if (hop < 0)
    {
        return {};
    }
    const Fact open = PortalOpen(PortalOf(map, edge).mId);
    const Fact out = At(Who::Abe(), edge.mTo);
    std::vector<Bot::LineStep> steps = {Bot::LineStep::HoldUntil(Bot::Btn::eChant, live(open), kUntilCap, FactText(open))};
    for (const Bot::Prim& prim : {Bot::Prim::MoveTo(map.Nodes()[static_cast<std::size_t>(hop)].mX, Bot::Gait::eRun), Bot::Prim::Face(edge.mLeft), Bot::Prim::Press(Bot::Btn::eHop),
                                  Bot::Prim::MoveTo(map.Nodes()[static_cast<std::size_t>(edge.mTo)].mX, Bot::Gait::eWalk)}) // (out of the portal he lands near the cell, not always in it)
    {
        Bot::LineStep step;
        step.mPrim = prim;
        steps.push_back(step);
    }
    steps.push_back(Bot::LineStep::Until(live(out), kUntilCap, FactText(out)));
    return steps;
}

} // namespace BotCore
