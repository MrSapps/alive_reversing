#include "Hang.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

bool Hang::EndsOnALedge(const Bot::NavGraph& map, s32 edge)
{
    const Bot::NavEdge& jump = map.Edges()[static_cast<std::size_t>(edge)];
    const bool jumps = jump.mKind == Bot::EdgeKind::eHop || jump.mKind == Bot::EdgeKind::eRunJump;
    const bool thrownThere = jump.mKind == Bot::EdgeKind::eWell && jump.mHung;
    return thrownThere || (jumps && jump.mFeature >= 0 && map.Input().mFeatures[static_cast<std::size_t>(jump.mFeature)].mKind == Bot::FeatureKind::eEdge);
}

bool Hang::HasALedge(const Bot::NavGraph& map, Cell cell)
{
    const auto look = [&map, cell]() {
        s32 edge = static_cast<s32>(map.Edges().size()) - 1;
        while (edge >= 0 && !(map.Edges()[static_cast<std::size_t>(edge)].mTo == cell && EndsOnALedge(map, edge)))
        {
            edge--;
        }
        return edge >= 0 ? 1 : 0;
    };
    return map.Once(Bot::NavGraph::Known::eLedge, cell, look) != 0;
}

std::vector<Bot::LineStep> Hang::Steps(const Bot::NavEdge& edge, const LiveFact& live)
{
    std::vector<Bot::LineStep> out(2);
    out[0].mPrim = Bot::Prim::Face(edge.mLeft);
    out[1].mPrim = Bot::Prim::Press(Bot::Btn::eHop);
    if (edge.mKind == Bot::EdgeKind::eRunJump)
    {
        out.erase(out.begin());
        out[0].mPrim = Bot::Prim::RunJump(edge.mX, edge.mLeft);
    }
    if (edge.mKind == Bot::EdgeKind::eWell)
    {
        out = {Bot::LineStep::HoldUntil(Bot::Btn::eUp, live(InWell()), kUntilCap, FactText(InWell()))};
    }
    // (a jump may carry him right on to the far floor: there is nothing to hang for then)
    const std::function<bool()> hangs = live(HangsBy(edge.mTo));
    const std::function<bool()> stands = live(OnFloorOf(edge.mTo));
    out.push_back(Bot::LineStep::Until([hangs, stands]() { return hangs() || stands(); }, kUntilCap, FactText(HangsBy(edge.mTo))));
    return out;
}

static const s32 kLetGoDrop = 30; // search: the floor he lands on is at least this far under the one he hopped from (a ledge level with it is pulled up on to)

bool Hang::LetsGo(const Bot::NavGraph& map, const Bot::NavEdge& edge)
{
    const bool reckoned = edge.mHung && edge.mFeature < 0 && map.Nodes()[static_cast<std::size_t>(edge.mTo)].mY > map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mY + kLetGoDrop;
    return edge.mKind == Bot::EdgeKind::eHop && (edge.mLetsGo || reckoned);
}

std::vector<Bot::LineStep> Hang::LetGoSteps(const Bot::NavEdge& edge, const LiveFact& live)
{
    std::vector<Bot::LineStep> out(2);
    out[0].mPrim = Bot::Prim::Face(edge.mLeft);
    out[1].mPrim = Bot::Prim::Press(Bot::Btn::eHop);
    out.push_back(Bot::LineStep::Until(live(HangsBy(-1)), kUntilCap, FactText(HangsBy(-1))));
    out.push_back(Bot::LineStep::HoldUntil(Bot::Btn::eDown, live(At(Who::Abe(), edge.mTo)), kUntilCap, FactText(At(Who::Abe(), edge.mTo))));
    return out;
}

Line Hang::PullUp(const WorldView& view, Who who)
{
    const Cell cell = view.CellOf(who);
    // (or he waits ducked where he could stand: up first. Under a low ceiling the crouch is no choice of his)
    if (who.mKind == Who::Kind::eAbe && view.Ducks() && cell >= 0 && !view.Map().Nodes()[static_cast<std::size_t>(cell)].mLow)
    {
        return {Step::Press(Bot::Btn::eUp)};
    }
    if (!view.Hangs() || who.mKind != Who::Kind::eAbe)
    {
        return {};
    }
    return {Step::HoldUntil(Bot::Btn::eUp, ComesUpOn(cell)), Step::Until(OnFloorOf(cell))};
}

std::vector<s32> Hang::WayTo(const WorldView& view, Cell from, Cell to, bool byRun)
{
    s32 best = -1;
    s32 frames = 0;
    const std::size_t count = HasALedge(view.Map(), to) ? view.Map().Edges().size() : 0;
    for (std::size_t i = 0; i < count; i++)
    {
        const Bot::NavEdge& edge = view.Map().Edges()[i];
        if (edge.mTo != to || !EndsOnALedge(view.Map(), static_cast<s32>(i)) || view.GoesElsewhereNow(edge))
        {
            continue;
        }
        const s32 walk = edge.mFrom == from ? 0 : view.WalkFrames(from, edge.mFrom);
        if (walk >= 0 && (best < 0 || walk + edge.mCost < frames))
        {
            best = static_cast<s32>(i);
            frames = walk + edge.mCost;
        }
    }
    if (best < 0)
    {
        return {};
    }
    const Cell before = view.Map().Edges()[static_cast<std::size_t>(best)].mFrom;
    std::vector<s32> way = before == from ? std::vector<s32>() : view.WayEdges(from, before, byRun);
    way.push_back(best);
    return way;
}

std::vector<Cell> Hang::LedgesOf(const WorldView& view, const std::vector<Cell>& way, std::size_t upTo)
{
    std::vector<Cell> cells;
    for (std::size_t i = std::min(way.size(), upTo + 1); i-- > 1;)
    {
        if (HasALedge(view.Map(), way[i]))
        {
            cells.push_back(way[i]);
        }
    }
    return cells;
}

static const s32 kUnderHisFeet = 16; // packing: how far below him the games look for the hoist

bool Hang::DownClimbsDown(const Bot::NavGraph& map, Cell cell)
{
    const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(cell)];
    const std::vector<Bot::NavFeature>& all = map.Input().mFeatures;
    return std::any_of(all.begin(), all.end(), [&at](const Bot::NavFeature& f) { return f.mKind == Bot::FeatureKind::eHoist && at.mX >= f.mX1 && at.mX <= f.mX2 && at.mY + kUnderHisFeet >= f.mY1 && at.mY + kUnderHisFeet <= f.mY2; });
}

void Hang::RollsOff(u32 keys, Cell to, const LiveFact& live, std::vector<Bot::LineStep>& out)
{
    const Fact lands = OnFloorOf(to);
    const auto over = [stands = live(lands), hangs = live(HangsBy(-1))]() { return stands() || hangs(); };
    out.push_back(Bot::LineStep::HoldUntil(keys, over, kUntilCap, FactText(lands)));
    out.push_back(Bot::LineStep::HoldUntil(Bot::Btn::eUp, live(ComesUpOn(to)), kUntilCap, FactText(ComesUpOn(to))));
    out.push_back(Bot::LineStep::Until(live(lands), kUntilCap, FactText(lands)));
}

static const std::size_t kCellsToGoUpFrom = 8; // search: the cells of other floors looked at, a screen's floor has about fifteen

std::vector<Cell> Hang::CellsOfItsScreen(const Bot::NavGraph& map, s32 x, s32 y)
{
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (!n.mRide && !n.mLow && map.CameraOf(n.mX, n.mY) == map.CameraOf(x, y))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

// The ledges he can hang from on a bomb's screen, but those of its own floor; where there is none, the cells of its other floors nearest to it
std::vector<Cell> Hang::HidesBy(const Bot::NavGraph& map, const Bomb& bomb)
{
    if (bomb.mStands.empty())
    {
        return {};
    }
    const auto node = [&map](Cell cell) -> const Bot::NavNode& { return map.Nodes()[static_cast<std::size_t>(cell)]; };
    const Bot::NavNode& its = node(bomb.mStands[0]);
    std::vector<Cell> floors = CellsOfItsScreen(map, its.mX, its.mY);
    floors.erase(std::remove_if(floors.begin(), floors.end(), [&](Cell cell) { return node(cell).mHalf != its.mHalf || std::abs(node(cell).mY - its.mY) < Bot::NavGraph::GridStep(its.mHalf); }), floors.end());
    std::vector<Cell> ledges;
    std::copy_if(floors.begin(), floors.end(), std::back_inserter(ledges), [&map](Cell cell) { return HasALedge(map, cell); });
    std::stable_sort(floors.begin(), floors.end(), [&](Cell a, Cell b) { return std::abs(node(a).mX - bomb.mX) < std::abs(node(b).mX - bomb.mX); });
    floors.resize(std::min(floors.size(), kCellsToGoUpFrom));
    return ledges.empty() ? floors : ledges;
}

} // namespace BotCore
