#include "Drops.hpp"
#include "../Bot/World/GameSide.hpp"
#include "../Collisions.hpp"
#include <algorithm>
#include <cstdlib>
#include <numeric>
#include <set>

namespace BotCore {

static const s32 kStep = 25;     // search: a cell of the map; the step it takes off the edge
static const s32 kScreenAt = 5;  // search: a point above the floor line, on the screen the floor is seen on

// (not where he has to roll: a Mudokon stops for the low ceiling as for a wall, Mudokon's WallHit at the height of its head)
static bool AFollowerGoes(Bot::EdgeKind kind)
{
    return kind == Bot::EdgeKind::eWalk || kind == Bot::EdgeKind::eLift || (kind == Bot::EdgeKind::eRoll && !Bot::GameSide::Now().MudokonsStopAtLowCeilings());
}

std::vector<s32> Drops::Stretches(const Bot::NavGraph& map, bool underLowCeilings)
{
    std::vector<s32> of(map.Nodes().size());
    std::iota(of.begin(), of.end(), 0);
    const auto first = [&of](s32 cell) {
        while (of[static_cast<std::size_t>(cell)] != cell)
        {
            cell = of[static_cast<std::size_t>(cell)] = of[static_cast<std::size_t>(of[static_cast<std::size_t>(cell)])];
        }
        return cell;
    };
    for (const Bot::NavEdge& edge : map.Edges())
    {
        if (AFollowerGoes(edge.mKind) || (underLowCeilings && edge.mKind == Bot::EdgeKind::eRoll))
        {
            const s32 a = first(edge.mFrom);
            const s32 b = first(edge.mTo);
            of[static_cast<std::size_t>(std::max(a, b))] = std::min(a, b);
        }
    }
    std::vector<s32> names(of.size());
    for (std::size_t i = 0; i < of.size(); i++)
    {
        names[i] = first(static_cast<s32>(i)) + 1;
    }
    return names;
}

s32 Drops::StretchOf(const Bot::NavGraph& map, Cell cell)
{
    // (asked for in every frame of a try)
    return cell < 0 ? 0 : map.Once(Bot::NavGraph::Known::eStretch, cell, [&]() { return Stretches(map)[static_cast<std::size_t>(cell)]; });
}

bool Drops::Joined(const Bot::NavGraph& map, Cell a, Cell b)
{
    return a >= 0 && b >= 0 && StretchOf(map, a) == StretchOf(map, b);
}

// A wall between the end of the floor and the step off it: there it stops for the wall
static bool WallBeside(const Bot::NavGraph& map, const Bot::NavNode& at, s32 x)
{
    return std::any_of(map.Input().mLines.begin(), map.Input().mLines.end(), [&](const Bot::NavLine& l) {
        const eLineTypes type = static_cast<eLineTypes>(l.mType);
        const bool wall = at.mHalf ? type == eLineTypes::eBackgroundWallLeft_5 || type == eLineTypes::eBackgroundWallRight_6 : type == eLineTypes::eWallLeft_1 || type == eLineTypes::eWallRight_2;
        return wall && std::min(at.mX, x) <= l.mX1 && l.mX1 <= std::max(at.mX, x) && std::min(l.mY1, l.mY2) < at.mY && at.mY <= std::max(l.mY1, l.mY2);
    });
}

// The first cell straight below a point (-1: none)
static Cell Below(const Bot::NavGraph& map, s32 x, const Bot::NavNode& from)
{
    Cell found = -1;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (!n.mRide && n.mHalf == from.mHalf && n.mY > from.mY && std::abs(n.mX - x) * 2 <= kStep && (found < 0 || n.mY < map.Nodes()[static_cast<std::size_t>(found)].mY))
        {
            found = static_cast<Cell>(i);
        }
    }
    return found;
}

Cell Drops::DoorOf(const Bot::NavGraph& map, s32 switchId)
{
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const s32 door = map.Nodes()[i].mTrapDoor;
        if (door >= 0 && switchId > 1 && map.Input().mFeatures[static_cast<std::size_t>(door)].mSwitch == switchId)
        {
            return static_cast<Cell>(i);
        }
    }
    return -1;
}

static const s32 kBesideTheDoor = 200; // search: how far along a run through a door may carry him before he comes down

bool Drops::IsUnder(const Bot::NavGraph& map, Cell cell, Cell door)
{
    const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(cell)];
    const Bot::NavNode& top = map.Nodes()[static_cast<std::size_t>(door)];
    return at.mHalf == top.mHalf && at.mY > top.mY + kStep && std::abs(at.mX - top.mX) <= kBesideTheDoor;
}

Cell Drops::UnderDoor(const Bot::NavGraph& map, s32 switchId)
{
    const Cell door = DoorOf(map, switchId);
    return door < 0 ? -1 : Below(map, map.Nodes()[static_cast<std::size_t>(door)].mX, map.Nodes()[static_cast<std::size_t>(door)]);
}

std::vector<Drop> Drops::Find(const Bot::NavGraph& map)
{
    std::set<std::pair<s32, bool>> goesOn; // the cells it can walk on from, and to which side
    for (const Bot::NavEdge& edge : map.Edges())
    {
        const s32 dx = map.Nodes()[static_cast<std::size_t>(edge.mTo)].mX - map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mX;
        if (AFollowerGoes(edge.mKind) && dx != 0)
        {
            goesOn.insert({edge.mFrom, dx < 0});
        }
    }
    const std::vector<s32> stretches = Stretches(map);
    std::vector<Drop> drops;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& node = map.Nodes()[i];
        for (const bool left : {true, false})
        {
            const s32 x = node.mX + (left ? -kStep : kStep);
            if (node.mRide || goesOn.count({static_cast<s32>(i), left}) != 0 || WallBeside(map, node, x))
            {
                continue;
            }
            const Cell to = Below(map, x, node);
            if (to >= 0 && stretches[static_cast<std::size_t>(to)] != stretches[i])
            {
                drops.push_back({static_cast<Cell>(i), left, stretches[i], stretches[static_cast<std::size_t>(to)], to});
            }
        }
    }
    return drops;
}

std::vector<Cell> Drops::Beyond(const Bot::NavGraph& map, const Drop& drop)
{
    std::vector<Cell> cells;
    if (drop.mEdge < 0)
    {
        return cells;
    }
    const Bot::NavNode& edge = map.Nodes()[static_cast<std::size_t>(drop.mEdge)];
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (!n.mRide && !n.mHazard && n.mX != edge.mX && (n.mX < edge.mX) == drop.mLeft && map.CameraOf(n.mX, n.mY - kScreenAt) == map.CameraOf(edge.mX, edge.mY - kScreenAt))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

std::vector<std::vector<Drop>> Drops::WaysDown(const std::vector<Drop>& drops, s32 from, s32 to)
{
    std::vector<std::vector<Drop>> ways;
    for (const Drop& first : drops)
    {
        std::vector<std::vector<Drop>> open;
        if (first.mFrom == from)
        {
            open.push_back({first});
        }
        std::set<s32> seen = {from, first.mTo};
        for (std::size_t i = 0; i < open.size(); i++)
        {
            const std::vector<Drop> way = open[i];
            if (way.back().mTo == to)
            {
                ways.push_back(way);
                break;
            }
            for (const Drop& next : drops)
            {
                if (next.mFrom == way.back().mTo && seen.insert(next.mTo).second)
                {
                    open.push_back(way);
                    open.back().push_back(next);
                }
            }
        }
    }
    return ways;
}

std::vector<Drop> Drops::OnTheWay(std::vector<Drop> drops, const std::vector<s32>& from, const std::vector<s32>& to)
{
    std::set<s32> after(from.begin(), from.end());
    std::set<s32> before(to.begin(), to.end());
    for (std::size_t round = 0; round < drops.size(); round++)
    {
        for (const Drop& drop : drops)
        {
            if (after.count(drop.mFrom) != 0)
            {
                after.insert(drop.mTo);
            }
            if (before.count(drop.mTo) != 0)
            {
                before.insert(drop.mFrom);
            }
        }
    }
    for (Drop& drop : drops)
    {
        if (after.count(drop.mFrom) == 0 || before.count(drop.mTo) == 0)
        {
            drop.mEdge = -1;
        }
    }
    return drops;
}

// No way of the map comes to the cell he leaves by this edge but rolling, going the way he leaves it
bool Drops::OnlyRolledTo(const Bot::NavGraph& map, const Bot::NavEdge& off)
{
    const auto comes = [&](Bot::EdgeKind kind) { return std::any_of(map.Edges().begin(), map.Edges().end(), [&](const Bot::NavEdge& edge) { return edge.mKind == kind && edge.mTo == off.mFrom && edge.mLeft == off.mLeft; }); };
    return comes(Bot::EdgeKind::eRoll) && !comes(Bot::EdgeKind::eWalk);
}

} // namespace BotCore
