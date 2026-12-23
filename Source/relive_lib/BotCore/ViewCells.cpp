#include "View.hpp"
#include "ViewPlaces.hpp"
#include "../Bot/NavGraph.hpp"
#include <algorithm>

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
        case PlaceKind::eChantFar:
            return portalOf(place.mId) ? portalOf(place.mId)->mFarChantCells : std::vector<Cell>();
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
        case PlaceKind::eNearer:
            return place.mId < mNearer.size() ? mNearer[place.mId] : std::vector<Cell>();
        case PlaceKind::eCount:
        case PlaceKind::eZone: // (a zone is the search's: no cell is asked for)
            break;
        case PlaceKind::eExit:
            if (place.mId < mMap.Exits().size() && mMap.Exits()[place.mId].mNode >= 0)
            {
                return {mMap.Exits()[place.mId].mNode};
            }
            break;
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
