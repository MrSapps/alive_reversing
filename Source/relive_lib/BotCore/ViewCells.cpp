#include "View.hpp"
#include "ViewPlaces.hpp"
#include "../Bot/NavGraph.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

// Every cell of the screen a Slig is on
static std::vector<Cell> SligScreenCells(const Bot::NavGraph& map, const Sligger& slig)
{
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        if (map.CameraOf(map.Nodes()[i].mX, map.Nodes()[i].mY) == slig.mCamera)
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

// Every cell of the floor of the Slig, on its screen, but its own: the game says from which of them a shot reaches
static std::vector<Cell> ShootFromCells(const Bot::NavGraph& map, const Sligger& slig)
{
    std::vector<Cell> cells;
    const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(slig.mFloorCell)];
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& node = map.Nodes()[i];
        if (node.mLine == at.mLine && node.mHalf == at.mHalf && static_cast<Cell>(i) != slig.mFloorCell && map.CameraOf(node.mX, node.mY) == map.CameraOf(at.mX, at.mY))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

// Every cell he can stand in on the thing's screen, the ones beside it and those above them (what he throws falls): the game says from which it is hit
static std::vector<Cell> ThrowFromCells(const Bot::NavGraph& map, const Target& target)
{
    std::vector<Cell> cells;
    const s32 width = map.Input().mCamW;
    const s32 height = map.Input().mCamH;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        const s32 up = (target.mY - 1) / height - (n.mY - 1) / height;
        if (!n.mRide && !n.mHazard && n.mHalf == target.mHalf && std::abs(n.mX / width - target.mX / width) <= 1 && (up == 0 || up == 1))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

static std::vector<Cell> LeverStandCells(const Lever& lever)
{
    std::vector<Cell> cells;
    for (const Lever::Stand& stand : lever.mStands)
    {
        if (std::find(cells.begin(), cells.end(), stand.mCell) == cells.end())
        {
            cells.push_back(stand.mCell);
        }
    }
    return cells;
}

// The places of what gives him things to throw and of what he can throw them at
void View::NoteThrowPlaces()
{
    std::vector<Place> places;
    for (const Giver& giver : mGivers)
    {
        places.push_back({PlaceKind::eGiver, giver.mId});
    }
    for (const Target& target : mTargets)
    {
        places.push_back({PlaceKind::eThrowFrom, target.mId});
    }
    const Cell here = CellOf(Who::Abe());
    for (const Place& place : places)
    {
        const std::vector<Cell> cells = CellsOf(place);
        mPlaces.push_back(place);
        Put(In(Who::Abe(), place).mKey, std::find(cells.begin(), cells.end(), here) != cells.end() ? 1 : 0);
    }
}

std::vector<Cell> View::CellsToThrow(Place place) const
{
    for (const Giver& giver : mGivers)
    {
        if (place.mKind == PlaceKind::eGiver && giver.mId == place.mId)
        {
            return giver.mStands;
        }
    }
    for (const Target& target : mTargets)
    {
        if (place.mKind == PlaceKind::eThrowFrom && target.mId == place.mId)
        {
            return ThrowFromCells(mMap, target);
        }
    }
    return {};
}

std::vector<Cell> View::CellsOf(Place place) const
{
    std::vector<Cell> cells = CellsOfAll(place);
    for (const auto& bar : mBarred)
    {
        if (bar.first.mKind == place.mKind && bar.first.mId == place.mId)
        {
            cells.erase(std::remove(cells.begin(), cells.end(), bar.second), cells.end());
        }
    }
    return cells;
}

void View::SetBars(const std::vector<std::pair<Place, Cell>>& bars) const
{
    mBarred = bars;
    const Cell here = CellOf(Who::Abe());
    for (const auto& bar : mBarred)
    {
        const std::vector<Cell> cells = CellsOf(bar.first);
        mState.Set(In(Who::Abe(), bar.first).mKey, std::find(cells.begin(), cells.end(), here) != cells.end() ? 1 : 0);
    }
}

void View::SetNearer(const std::vector<std::vector<Cell>>& cells) const
{
    mNearer = cells;
    mPlaces.erase(std::remove_if(mPlaces.begin(), mPlaces.end(), [](const Place& p) { return p.mKind == PlaceKind::eNearer; }), mPlaces.end());
    const Cell here = CellOf(Who::Abe());
    for (std::size_t i = 0; i < mNearer.size(); i++)
    {
        const Place place{PlaceKind::eNearer, static_cast<u32>(i)};
        mPlaces.push_back(place);
        mState.Set(In(Who::Abe(), place).mKey, std::find(mNearer[i].begin(), mNearer[i].end(), here) != mNearer[i].end() ? 1 : 0);
    }
}

std::vector<Cell> View::BarredIn(Place place) const
{
    std::vector<Cell> cells;
    for (const auto& bar : mBarred)
    {
        if (bar.first.mKind == place.mKind && bar.first.mId == place.mId)
        {
            cells.push_back(bar.second);
        }
    }
    return cells;
}

// Where he stands to leave: at a door its own cell. An exit that is walked through takes him while he is still walking to a cell inside it, so nobody ever
// stands there: it is the nearest cell on each side of it, on its floor (its own cell if the floor has no other)
static std::vector<Cell> ExitCells(const Bot::NavGraph& map, const Bot::NavExit& exit)
{
    const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(exit.mFeature)];
    const auto& nodes = map.Nodes();
    const Bot::NavNode& at = nodes[static_cast<std::size_t>(exit.mNode)];
    if (way.mKind != Bot::FeatureKind::ePathExit)
    {
        return {exit.mNode};
    }
    Cell before = -1;
    Cell after = -1;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const Bot::NavNode& node = nodes[i];
        if (node.mLine != at.mLine || node.mHalf != at.mHalf || node.mRide != at.mRide || static_cast<Cell>(i) == exit.mNode)
        {
            continue;
        }
        if (node.mX < std::min(way.mX1, at.mX) && (before < 0 || node.mX > nodes[static_cast<std::size_t>(before)].mX))
        {
            before = static_cast<Cell>(i);
        }
        if (node.mX > std::max(way.mX2, at.mX) && (after < 0 || node.mX < nodes[static_cast<std::size_t>(after)].mX))
        {
            after = static_cast<Cell>(i);
        }
    }
    std::vector<Cell> cells;
    for (const Cell cell : {before, after})
    {
        if (cell >= 0)
        {
            cells.push_back(cell);
        }
    }
    return cells.empty() ? std::vector<Cell>{exit.mNode} : cells;
}

std::vector<Cell> View::CellsOfAll(Place place) const
{
    const auto portalOf = [this](u32 id) -> const Portal* {
        const auto it = std::find_if(mPortals.begin(), mPortals.end(), [id](const Portal& p) { return p.mId == id; });
        return it == mPortals.end() ? nullptr : &*it;
    };
    switch (place.mKind)
    {
        case PlaceKind::eHello:
            for (const Mudokon& mud : mMuds)
            {
                if (mud.mId == place.mId)
                {
                    return mud.mTalkCells;
                }
            }
            break;
        case PlaceKind::eChant:
            return portalOf(place.mId) ? portalOf(place.mId)->mChantCells : std::vector<Cell>();
        case PlaceKind::eOffScreen:
            return portalOf(PortalOfOffScreen(place.mId)) ? OffCellsOnASide(mMap, *portalOf(PortalOfOffScreen(place.mId)), place.mId % 2 == 0) : std::vector<Cell>(); // packing
        case PlaceKind::eLeverStand:
            for (const Lever& lever : mLevers)
            {
                if (lever.mId == place.mId)
                {
                    return LeverStandCells(lever);
                }
            }
            break;
        case PlaceKind::eSligScreen:
            for (const Sligger& slig : mSligs)
            {
                if (slig.mId == place.mId && slig.mCamera >= 0)
                {
                    return SligScreenCells(mMap, slig);
                }
            }
            break;
        case PlaceKind::eShootFrom:
            for (const Sligger& slig : mSligs)
            {
                if (slig.mId == place.mId && slig.mFloorCell >= 0)
                {
                    return ShootFromCells(mMap, slig);
                }
            }
            break;
        case PlaceKind::eGiver:
        case PlaceKind::eThrowFrom:
            return CellsToThrow(place);
        case PlaceKind::eNearer:
            return place.mId < mNearer.size() ? mNearer[place.mId] : std::vector<Cell>();
        case PlaceKind::eCount:
        case PlaceKind::eZone: // (a zone is the search's: no cell is asked for)
            break;
        case PlaceKind::eExit:
            return place.mId < mMap.Exits().size() && mMap.Exits()[place.mId].mNode >= 0 ? ExitCells(mMap, mMap.Exits()[place.mId]) : std::vector<Cell>();
    }
    return {};
}

} // namespace BotCore

namespace BotCore {

// His part of the map is a fact of the state: the search's Go and Lead cross from part to part, and lose what the parts' zones differ in
void View::SetZones(const Zones& zones) const
{
    for (s32 part = 0; part < mZones.Parts(); part++)
    {
        mState.Set(Zones::InPart(part).mKey, 0);
    }
    mZones = zones;
    const s32 part = mZones.Part(CellOf(Who::Abe()));
    if (part >= 0)
    {
        mState.Set(Zones::InPart(part).mKey, 1);
    }
}

std::vector<Cell> View::InHisZone(const std::vector<Cell>& cells) const
{
    const s32 mine = mZones.Part(CellOf(Who::Abe()));
    std::vector<Cell> same;
    std::vector<Cell> notLost;
    for (const Cell cell : cells)
    {
        if (mine >= 0 && mZones.Part(cell) == mine)
        {
            same.push_back(cell);
        }
        if (!mZones.IsLost(cell))
        {
            notLost.push_back(cell);
        }
    }
    return !same.empty() ? same : !notLost.empty() ? notLost : cells;
}

} // namespace BotCore
