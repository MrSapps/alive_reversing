#include "PortalWay.hpp"
#include "../World/GameSide.hpp"
#include "../World/WorldViewPlaces.hpp"
#include "../../Collisions.hpp"
#include "../../Grid.hpp"
#include "../../ObjectInit/BirdPortalInit.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const s32 kAboveFloor = 5; // search: lifts a point off the floor line so the map finds the camera it is in

// Where the game puts the portal and the floor it finds for it: its own placement (BirdPortalInit: a ray through the TLV) on the path's own lines.
// Where the ray meets no line (a table world has none) the floor is the TLV's bottom.
PortalSpot SpotOf(const Bot::NavGraph& map, const Placement::Rect& tlv, bool half)
{
    std::vector<PathLine> lines;
    for (const Bot::NavLine& l : map.Input().mLines)
    {
        // (only those the ray can meet)
        if (std::max(l.mX1, l.mX2) < tlv.mX || std::min(l.mX1, l.mX2) > tlv.mX + tlv.mW)
        {
            continue;
        }
        PathLine line;
        line.mRect = {static_cast<s16>(l.mX1), static_cast<s16>(l.mY1), static_cast<s16>(l.mX2), static_cast<s16>(l.mY2)};
        line.mLineType = static_cast<eLineTypes>(l.mType);
        lines.push_back(line);
    }
    const BirdPortalInit::Result at = BirdPortalInit::Run(Bot::GameSide::Now().PlacementRules(), tlv, half, CollisionLineView{lines.data(), static_cast<s32>(lines.size())});
    return {FP_GetExponent(FP_FromRaw(at.mXRaw)), at.mFound ? FP_GetExponent(FP_FromRaw(at.mHitYRaw)) : tlv.mY + tlv.mH};
}

FP ScaleOf(bool half)
{
    return half ? FP_FromDouble(0.5) : FP_FromInteger(1); // the two sprite scales
}

static const s32 kAtHisFeet = 30; // search: how far under or over his floor the lower edge of a thing that lies on it may be

static const Bot::NavFeature& PortalOf(const Bot::NavGraph& map, const Bot::NavEdge& edge)
{
    return map.Input().mFeatures[static_cast<std::size_t>(edge.mFeature)];
}

static PortalSpot SpotOfFeature(const Bot::NavGraph& map, const Bot::NavFeature& portal)
{
    const s32 index = static_cast<s32>(&portal - map.Input().mFeatures.data());
    const auto spot = [&]() { return SpotOf(map, {portal.mX1, portal.mY1, portal.mX2 - portal.mX1, portal.mY2 - portal.mY1}, portal.mHalf); };
    return {map.Once(Bot::NavGraph::Known::eSpotAcross, index, [&]() { return spot().mX; }), map.Once(Bot::NavGraph::Known::eSpotDown, index, [&]() { return spot().mY; })};
}

// A thing of the map (a mine) that lies on the floor between the cell he chants from and the portal, and is not gone; -1: none
s32 PortalWay::ThingBefore(const Bot::NavGraph& map, const Bot::NavEdge& edge, const std::vector<s32>& gone)
{
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const Bot::NavNode& hop = map.Nodes()[static_cast<std::size_t>(std::max(0, HopFrom(map, edge)))];
    const std::vector<Bot::NavFeature>& things = map.Input().mFeatures;
    for (std::size_t i = 0; i < things.size(); i++)
    {
        const Bot::NavFeature& thing = things[i];
        const bool between = thing.mX2 >= std::min(from.mX, hop.mX) && thing.mX1 <= std::max(from.mX, hop.mX) && std::abs(thing.mY2 - from.mY) <= kAtHisFeet;
        if (thing.mKind == Bot::FeatureKind::eHazard && thing.mSwitch > 0 && thing.mHalf == from.mHalf && between && std::find(gone.begin(), gone.end(), static_cast<s32>(i)) == gone.end())
        {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

// The first cell on his way to the portal from which a jump that reaches so many cells takes him in (Abe::kCellsAHopIntoAPortal), on the floor he chants from; -1: none
static Cell FirstToJumpFrom(const Bot::NavGraph& map, const Bot::NavEdge& edge, s32 reachesCells)
{
    const s32 x = SpotOfFeature(map, PortalOf(map, edge)).mX;
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const s32 reach = FP_GetExponent(ScaleToGridSize(ScaleOf(from.mHalf)) * FP_FromInteger(reachesCells));
    Cell best = -1;
    s32 farthest = -1;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        const s32 before = edge.mLeft ? n.mX - x : x - n.mX;
        if (n.mLine == from.mLine && n.mHalf == from.mHalf && !n.mRide && before >= 0 && before <= reach && before > farthest)
        {
            farthest = before;
            best = static_cast<Cell>(i);
        }
    }
    return best;
}

Cell PortalWay::HopFrom(const Bot::NavGraph& map, const Bot::NavEdge& edge)
{
    const auto first = [&]() { return FirstToJumpFrom(map, edge, Bot::GameSide::Now().CellsAHopIntoAPortal()); };
    return edge.mTo < 0 ? first() : map.Once(Bot::NavGraph::Known::eHopFrom, static_cast<s32>(&edge - map.Edges().data()), first); // (EdgeOut: none of the map's own)
}

bool PortalWay::HeardFrom(const Bot::NavGraph& map, const Bot::NavEdge& edge, Cell cell)
{
    const Bot::NavFeature& portal = PortalOf(map, edge);
    const PortalSpot spot = SpotOfFeature(map, portal);
    const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(cell)];
    const FP dx = FP_FromInteger(std::abs(at.mX - spot.mX));
    const FP dy = FP_FromInteger(std::abs(at.mY - spot.mY));
    return map.CameraOf(at.mX, at.mY - kAboveFloor) == map.CameraOf(spot.mX, spot.mY - kAboveFloor) && !Bot::GameSide::Now().ScaresDoves(ReliveTypes::eAbe, dx, dy, ScaleOf(at.mHalf), ScaleOf(portal.mHalf));
}

bool PortalWay::Taken(const Bot::NavGraph& map, const Bot::NavEdge& edge, bool isOpen)
{
    const Bot::NavFeature& portal = PortalOf(map, edge);
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const PortalSpot spot = SpotOfFeature(map, portal);
    const FP dx = FP_FromInteger(std::abs(from.mX - spot.mX));
    const FP dy = FP_FromInteger(std::abs(from.mY - spot.mY));
    return (isOpen || !Bot::GameSide::Now().ScaresDoves(ReliveTypes::eAbe, dx, dy, ScaleOf(from.mHalf), ScaleOf(portal.mHalf))) && HopFrom(map, edge) >= 0;
}

std::vector<Bot::LineStep> PortalWay::Steps(const Bot::NavGraph& map, const Bot::NavEdge& edge, const LiveFact& live, bool byRun)
{
    const Cell hop = HopFrom(map, edge);
    if (hop < 0)
    {
        return {};
    }
    const Fact open = PortalOpen(PortalOf(map, edge).mId);
    const Fact out = At(Who::Abe(), edge.mTo);
    std::vector<Bot::LineStep> steps = {Bot::LineStep::HoldUntil(Bot::Btn::eChant, live(open), kUntilCap, FactText(open))};
    const s32 x = SpotOfFeature(map, PortalOf(map, edge)).mX;
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const s32 step = Bot::NavGraph::GridStep(from.mHalf);
    // (by a run he jumps as soon as the game takes the jump; begun nearer than that, after the first cell of the run)
    const s32 side = edge.mLeft ? 1 : -1; // the side of it he comes from
    const s32 cells = Bot::GameSide::Now().CellsARunJumpIntoAPortal();
    const s32 takeOff = x + side * std::min(cells * step, (from.mX - x) * side - step);
    std::vector<Bot::Prim> prims = {Bot::Prim::MoveTo(map.Nodes()[static_cast<std::size_t>(hop)].mX, Bot::Gait::eRun), Bot::Prim::Face(edge.mLeft), Bot::Prim::Press(Bot::Btn::eHop)};
    if (byRun)
    {
        prims = {Bot::Prim::RunJump(takeOff, edge.mLeft)};
    }
    prims.push_back(Bot::Prim::MoveTo(map.Nodes()[static_cast<std::size_t>(edge.mTo)].mX, Bot::Gait::eWalk)); // (out of the portal he lands near the cell, not always in it)
    for (const Bot::Prim& prim : prims)
    {
        Bot::LineStep one;
        one.mPrim = prim;
        steps.push_back(one);
    }
    steps.push_back(Bot::LineStep::Until(live(out), kUntilCap, FactText(out)));
    return steps;
}

// The way out as an edge that ends nowhere
Bot::NavEdge PortalWay::EdgeOut(const Bot::NavGraph& map, s32 exitIndex)
{
    const Bot::NavExit& exit = map.Exits()[static_cast<std::size_t>(exitIndex)];
    Bot::NavEdge edge;
    edge.mKind = Bot::EdgeKind::ePortal;
    edge.mFrom = exit.mNode;
    edge.mTo = -1;
    edge.mFeature = exit.mFeature;
    edge.mLeft = map.Input().mFeatures[static_cast<std::size_t>(exit.mFeature)].mDir == 1;
    return edge;
}

std::vector<Cell> PortalWay::CellsToLeaveFrom(const Bot::NavGraph& map, s32 exitIndex)
{
    const Bot::NavEdge edge = EdgeOut(map, exitIndex);
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const s32 x = SpotOfFeature(map, PortalOf(map, edge)).mX;
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (n.mLine == from.mLine && n.mHalf == from.mHalf && !n.mRide && (edge.mLeft ? n.mX > x : n.mX < x) && HeardFrom(map, edge, static_cast<Cell>(i)))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

std::vector<Cell> PortalWay::CellsToHopOutFrom(const Bot::NavGraph& map, s32 exitIndex)
{
    std::vector<Cell> cells = CellsToLeaveFrom(map, exitIndex);
    const Cell hop = cells.empty() ? HopFrom(map, EdgeOut(map, exitIndex)) : -1;
    cells.insert(cells.end(), hop >= 0 ? 1 : 0, hop);
    return cells;
}

bool PortalWay::OpenedFromElsewhere(const Bot::NavGraph& map, s32 exitIndex)
{
    const Bot::NavExit& exit = map.Exits()[static_cast<std::size_t>(exitIndex)];
    return map.Input().mFeatures[static_cast<std::size_t>(exit.mFeature)].mKind == Bot::FeatureKind::ePortal && exit.mNode >= 0 && CellsToLeaveFrom(map, exitIndex).empty();
}

Lines PortalWay::StepsOut(const Bot::NavGraph& map, s32 exitIndex)
{
    const Bot::NavEdge edge = EdgeOut(map, exitIndex);
    const Cell hop = HopFrom(map, edge);
    if (hop < 0)
    {
        return {};
    }
    const Step open = Step::HoldUntil(Bot::Btn::eChant, PortalOpen(PortalOf(map, edge).mId));
    // (a running jump goes in from farther off: over a mine that lies before it)
    const Cell takeOff = FirstToJumpFrom(map, edge, Bot::GameSide::Now().CellsARunJumpIntoAPortal());
    return {{open, Step::MoveTo(hop, Bot::Gait::eRun), Step::Face(edge.mLeft), Step::HoldUntil(Bot::Btn::eHop, Left(exitIndex))}, {open, Step::RunJump(takeOff, edge.mLeft), Step::Until(Left(exitIndex))}};
}

} // namespace BotCore
