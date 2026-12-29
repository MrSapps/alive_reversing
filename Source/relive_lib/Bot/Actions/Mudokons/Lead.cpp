#include "Lead.hpp"
#include "../../World/GameSide.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>

namespace BotCore {

Facts Lead::Preconditions() const
{
    Facts needs = mHello ? Facts{In(Who::Abe(), {PlaceKind::eHello, mMud}), NobodyListens()} : Facts{Following(mMud)};
    if (mStretch != 0)
    {
        needs.push_back(StandsOn(mMud, mStretch));
    }
    needs.insert(needs.end(), mGates.begin(), mGates.end());
    return needs;
}

Facts Lead::ExpectedResult() const
{
    return {StandsBy(mMud, mPortal), In(Who::Abe(), {PlaceKind::eChant, mPortal})};
}

// Where he is no more once he stands by the portal: every other place
Facts Lead::Leaves(const WorldView& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom({PlaceKind::eChant, mPortal}))
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

std::vector<Cell> Lead::CellsByWay(const WorldView& view, Place chant)
{
    const Cell from = view.CellOf(Who::Abe());
    std::vector<std::pair<s32, Cell>> cells;
    for (const Cell cell : view.CellsOf(chant))
    {
        const s32 frames = cell == from ? 0 : view.WalkFrames(from, cell);
        if (frames >= 0)
        {
            cells.push_back({frames, cell});
        }
    }
    std::stable_sort(cells.begin(), cells.end());
    std::vector<Cell> out;
    for (const auto& cell : cells)
    {
        out.push_back(cell.second);
    }
    return out;
}

Line Lead::WithHim(const WorldView& view, u32 mud, Cell to, Bot::Gait gait, bool hello)
{
    Line line;
    if (hello)
    {
        line = {Step::Say(Speak::eHello), Step::Until(Answered(mud)), Step::SayTo(Speak::eFollowMe, mud), Step::Until(Following(mud))};
    }
    const Line way = WayLine(view.Map(), view.WayEdges(view.CellOf(Who::Abe()), to, gait == Bot::Gait::eRun), gait);
    for (const Step& step : way)
    {
        // (it stops a cell or two behind him: he rides when it has come up onto the lift too)
        if (step.mKind == Step::Kind::eEdge && view.Map().Edges()[static_cast<std::size_t>(step.mEdge)].mKind == Bot::EdgeKind::eLift)
        {
            line.push_back(Step::Until(RidesWith(mud)));
        }
        line.push_back(step);
    }
    return line;
}

Line Lead::LeadLine(const WorldView& view, u32 mud, u32 portal, Cell to, Bot::Gait gait, bool hello)
{
    Line line = WithHim(view, mud, to, gait, hello);
    line.push_back(Step::Until(StandsBy(mud, portal)));
    return line;
}

Lines Lead::InputToPerform(const WorldView& view) const
{
    Lines lines;
    for (const Cell cell : CellsByWay(view, {PlaceKind::eChant, mPortal}))
    {
        for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eWalk})
        {
            lines.push_back(LeadLine(view, mMud, mPortal, cell, gait, mHello));
            lines.back().push_back(Step::Until(WaitsForAWord(mMud))); // (it has come to a stop by him: one still on its way has yet to pass what is between them)
        }
    }
    return lines;
}

std::size_t Lead::GaitsPerWay() const
{
    return 2;
}

std::string Lead::WhyNoLine(const WorldView& view) const
{
    return "chant cells with a way: " + std::to_string(CellsByWay(view, {PlaceKind::eChant, mPortal}).size()) + " of " + std::to_string(view.CellsOf({PlaceKind::eChant, mPortal}).size());
}

// The Mudokon is not to be lost on the way
Facts Lead::Keeps(const WorldView&) const
{
    return {Following(mMud)};
}

Facts Lead::Ends(const WorldView&) const
{
    return {StandsBy(mMud, mPortal)};
}

std::string Lead::Text() const
{
    return "Lead Mudokon#" + std::to_string(mMud) + " to portal#" + std::to_string(mPortal) + (mHello ? "" : " (following)");
}

// A Mudokon that follows walks, steps off the end of a floor and rides a lift with him; it goes through no door, jumps no gap and climbs nothing
static bool CanFollow(Bot::EdgeKind kind)
{
    return kind == Bot::EdgeKind::eWalk || kind == Bot::EdgeKind::eFall || kind == Bot::EdgeKind::eLift || (kind == Bot::EdgeKind::eRoll && !Bot::GameSide::Now().MudokonsStopAtLowCeilings());
}

static const s32 kNoWayYet = 5000; // search: a portal with no way to it yet comes after those with one

// The frames of the map's way from the Mudokon to the portal, and more for each edge it can not follow him over (order only, none is left out: the game says)
static s32 CostTo(const WorldView& view, const Mudokon& mud, const Portal& portal)
{
    s32 cost = kRoughCost;
    if (mud.mCell < 0 || portal.mChantCells.empty())
    {
        return cost;
    }
    const s32 frames = view.WalkFrames(mud.mCell, portal.mChantCells.front());
    cost += frames < 0 ? kNoWayYet : frames;
    for (const s32 edge : view.WayEdges(mud.mCell, portal.mChantCells.front()))
    {
        cost += CanFollow(view.Map().Edges()[static_cast<std::size_t>(edge)].mKind) ? 0 : kRoughCost;
    }
    return cost;
}

// (a wall may part the cells he chants from: the Mudokon has to be on the floor of one of them, whichever. Or it is on another ledge the portal takes one from: its own, when that is so
// short that the doves mind him everywhere on it and he chants from the next)
std::set<s32> Lead::FloorsItIsLedOn(const WorldView& view, const Mudokon& mud, const Portal& portal)
{
    std::set<s32> floors;
    for (const Cell cell : portal.mChantCells)
    {
        floors.insert(mud.mCell < 0 ? 0 : view.StretchOf(cell));
    }
    const s32 its = view.StretchOf(mud.mCell);
    if (mud.mCell >= 0 && std::any_of(portal.mTakesFrom.begin(), portal.mTakesFrom.end(), [&view, its](Cell cell) { return view.StretchOf(cell) == its; }))
    {
        floors.insert(its);
    }
    return floors.empty() ? std::set<s32>{0} : floors;
}

void Lead::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Mudokon& mud : view.Mudokons())
    {
        if (!mud.mAlive || mud.mRescuedNow || mud.mWalksOn) // (one that walks on is never left standing by a portal: WalkIn)
        {
            continue;
        }
        for (const Portal& portal : view.Portals())
        {
            const s32 cost = CostTo(view, mud, portal);
            const Facts gates = view.ShutGatesOn(mud.mCell, portal.mChantCells);
            for (const s32 stretch : FloorsItIsLedOn(view, mud, portal))
            {
                offers.Add<Lead>(mud.mId, portal.mId, true, cost, stretch, gates);
                offers.Add<Lead>(mud.mId, portal.mId, false, cost, stretch, gates);
            }
        }
    }
}

} // namespace BotCore
