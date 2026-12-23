#include "Zones.hpp"
#include "../Bot/NavGraph.hpp"
#include <algorithm>
#include <numeric>

namespace BotCore {

static const s32 kZonesOfAFact = 64; // packing: a zone is a number below this in the id of its place

bool Zones::Note(u32 key, Cell cell)
{
    auto found = std::find_if(mLost.begin(), mLost.end(), [key](const Lost& l) { return l.mKey == key; });
    if (found == mLost.end())
    {
        mLost.push_back({});
        mLost.back().mKey = key;
        found = mLost.end() - 1;
    }
    if (std::find(found->mCells.begin(), found->mCells.end(), cell) != found->mCells.end())
    {
        return false;
    }
    found->mCells.push_back(cell);
    return true;
}

bool Zones::Knows(u32 key) const
{
    return std::any_of(mLost.begin(), mLost.end(), [key](const Lost& l) { return l.mKey == key; });
}

static s32 Root(std::vector<s32>& parent, s32 at)
{
    while (parent[static_cast<std::size_t>(at)] != at)
    {
        parent[static_cast<std::size_t>(at)] = parent[static_cast<std::size_t>(parent[static_cast<std::size_t>(at)])];
        at = parent[static_cast<std::size_t>(at)];
    }
    return at;
}

// The cells joined by an edge, the lost ones taken out: the part of each cell (-1: taken out), numbered in the order of its first cell
static std::vector<s32> Label(std::size_t nodes, const std::vector<std::pair<s32, s32>>& edges, const std::vector<bool>& out, s32& count)
{
    std::vector<s32> parent(nodes);
    std::iota(parent.begin(), parent.end(), 0);
    for (const auto& edge : edges)
    {
        const std::size_t a = static_cast<std::size_t>(edge.first);
        const std::size_t b = static_cast<std::size_t>(edge.second);
        if (a < nodes && b < nodes && !out[a] && !out[b])
        {
            parent[static_cast<std::size_t>(Root(parent, edge.first))] = Root(parent, edge.second);
        }
    }
    std::vector<s32> label(nodes, -1);
    std::vector<s32> number(nodes, -1);
    count = 0;
    for (std::size_t i = 0; i < nodes; i++)
    {
        if (out[i])
        {
            continue;
        }
        s32& part = number[static_cast<std::size_t>(Root(parent, static_cast<s32>(i)))];
        if (part < 0)
        {
            part = std::min(count++, kZonesOfAFact - 1);
        }
        label[i] = part;
    }
    return label;
}

static void TakeOut(std::vector<bool>& out, const std::vector<Cell>& cells)
{
    for (const Cell cell : cells)
    {
        if (cell >= 0 && static_cast<std::size_t>(cell) < out.size())
        {
            out[static_cast<std::size_t>(cell)] = true;
        }
    }
}

void Zones::Build(std::size_t nodes, const std::vector<std::pair<s32, s32>>& edges)
{
    std::vector<bool> all(nodes, false);
    for (Lost& lost : mLost)
    {
        std::vector<bool> out(nodes, false);
        TakeOut(out, lost.mCells);
        TakeOut(all, lost.mCells);
        lost.mZone = Label(nodes, edges, out, lost.mCount);
    }
    mPart = Label(nodes, edges, all, mParts);
    mFirstOfPart.assign(static_cast<std::size_t>(mParts), -1);
    for (std::size_t i = 0; i < nodes; i++)
    {
        const s32 part = mPart[i];
        if (part >= 0 && mFirstOfPart[static_cast<std::size_t>(part)] < 0)
        {
            mFirstOfPart[static_cast<std::size_t>(part)] = static_cast<Cell>(i);
        }
    }
}

void Zones::Build(const Bot::NavGraph& map)
{
    std::vector<std::pair<s32, s32>> edges;
    for (const Bot::NavEdge& edge : map.Edges())
    {
        edges.push_back({edge.mFrom, edge.mTo});
    }
    Build(map.Nodes().size(), edges);
}

bool Zones::IsLost(Cell cell) const
{
    return std::any_of(mLost.begin(), mLost.end(), [cell](const Lost& l) { return std::find(l.mCells.begin(), l.mCells.end(), cell) != l.mCells.end(); });
}

s32 Zones::ZoneOf(std::size_t j, Cell cell) const
{
    if (j >= mLost.size() || cell < 0 || static_cast<std::size_t>(cell) >= mLost[j].mZone.size())
    {
        return -1;
    }
    return mLost[j].mZone[static_cast<std::size_t>(cell)];
}

s32 Zones::Part(Cell cell) const
{
    return cell < 0 || static_cast<std::size_t>(cell) >= mPart.size() ? -1 : mPart[static_cast<std::size_t>(cell)];
}

bool Zones::Differs(std::size_t j, s32 a, s32 b) const
{
    if (b < 0 || b >= mParts)
    {
        return true;
    }
    const s32 zoneB = ZoneOf(j, mFirstOfPart[static_cast<std::size_t>(b)]);
    const s32 zoneA = a < 0 || a >= mParts ? -1 : ZoneOf(j, mFirstOfPart[static_cast<std::size_t>(a)]);
    return zoneA != zoneB;
}

Fact Zones::InPart(s32 part)
{
    return In(Who::Abe(), {PlaceKind::eZone, static_cast<u32>(part)});
}

} // namespace BotCore
