#include "View.hpp"
#include "PortalWay.hpp"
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

static const s32 kBesideALever = 50; // search: two cells to each side

// The cells by a lever on the floor it is pulled from
static std::vector<Cell> CellsBesideLever(const Bot::NavGraph& map, const Lever& lever)
{
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < map.Nodes().size() && !lever.mStands.empty(); i++)
    {
        const Bot::NavNode& stand = map.Nodes()[static_cast<std::size_t>(lever.mStands[0].mCell)];
        const Bot::NavNode& node = map.Nodes()[i];
        if (node.mLine == stand.mLine && node.mHalf == stand.mHalf && !node.mLow && std::abs(node.mX - lever.mX) <= kBesideALever)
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

// The cells off a portal's screen on the side of it the place id says
std::vector<Cell> OffCellsOnASide(const Bot::NavGraph& map, const Portal& portal, bool left)
{
    std::vector<Cell> cells;
    for (const Cell cell : portal.mOffCells)
    {
        if ((map.Nodes()[static_cast<std::size_t>(cell)].mX < portal.mX) == left)
        {
            cells.push_back(cell);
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

// On which stretch of floor each Mudokon is, and the drops that bring one of them nearer to a portal
void View::NoteDrops()
{
    mStretches = Drops::Stretches(mMap);
    std::vector<s32> from;
    std::vector<s32> to;
    for (const Mudokon& mud : mMuds)
    {
        Put(StandsOn(mud.mId, 0).mKey, StretchOf(mud.mCell));
        if (mud.mAlive && !mud.mRescuedNow)
        {
            from.push_back(StretchOf(mud.mCell));
        }
    }
    for (const Portal& portal : mPortals)
    {
        for (const Cell cell : portal.mChantCells)
        {
            to.push_back(StretchOf(cell));
        }
    }
    for (const Lever& lever : mLevers)
    {
        const Cell door = Drops::DoorOf(mMap, lever.mSwitch);
        Put(Through(lever.mId).mKey, door >= 0 && CellOf(Who::Abe()) >= 0 && Drops::IsUnder(mMap, CellOf(Who::Abe()), door) ? 1 : 0);
    }
    mDrops = Drops::OnTheWay(Drops::Find(mMap), from, to);
}

// Where he stands to leave: at a door its own cell. An exit that is walked through takes him while he is still walking to a cell inside it, so nobody ever
// stands there: it is the nearest cell on each side of it, on its floor (its own cell if the floor has no other)
static std::vector<Cell> ExitCells(const Bot::NavGraph& map, std::size_t index)
{
    const Bot::NavExit& exit = map.Exits()[index];
    const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(exit.mFeature)];
    const auto& nodes = map.Nodes();
    const Bot::NavNode& at = nodes[static_cast<std::size_t>(exit.mNode)];
    if (way.mKind == Bot::FeatureKind::ePortal)
    {
        return PortalWay::CellsToLeaveFrom(map, static_cast<s32>(index));
    }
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

bool View::Shares(const Place& one, const Place& other) const
{
    const std::vector<Cell> cells = CellsOf(one);
    const std::vector<Cell> others = CellsOf(other);
    return std::any_of(cells.begin(), cells.end(), [&others](Cell cell) { return std::find(others.begin(), others.end(), cell) != others.end(); });
}

std::vector<Place> View::PlacesApartFrom(const Place& place) const
{
    std::vector<bool> in(mMap.Nodes().size(), false);
    for (const Cell cell : CellsOf(place))
    {
        in[static_cast<std::size_t>(cell)] = true;
    }
    std::vector<Place> apart;
    for (const Place& other : Places())
    {
        const std::vector<Cell> cells = CellsOf(other);
        const bool same = other.mKind == place.mKind && other.mId == place.mId;
        const auto is = [](const Place& a, const Place& b) { return a.mKind == b.mKind && a.mId == b.mId; };
        const bool shown = std::any_of(mApart.begin(), mApart.end(), [&](const auto& pair) { return is(pair.first, place) && is(pair.second, other); });
        if (!same && (shown || std::none_of(cells.begin(), cells.end(), [&in](Cell cell) { return in[static_cast<std::size_t>(cell)]; })))
        {
            apart.push_back(other);
        }
    }
    return apart;
}

std::vector<Cell> View::CellsOfAll(Place place) const
{
    const auto portalOf = [this](u32 id) -> const Portal* {
        const auto it = std::find_if(mPortals.begin(), mPortals.end(), [id](const Portal& p) { return p.mId == id; });
        return it == mPortals.end() ? nullptr : &*it;
    };
    const auto sligOf = [this](u32 id) -> const Sligger* {
        const auto it = std::find_if(mSligs.begin(), mSligs.end(), [id](const Sligger& s) { return s.mId == id; });
        return it == mSligs.end() ? nullptr : &*it;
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
        case PlaceKind::eChantFar:
            return !portalOf(place.mId) ? std::vector<Cell>() : place.mKind == PlaceKind::eChant ? portalOf(place.mId)->mChantCells : portalOf(place.mId)->mFarChantCells;
        case PlaceKind::eOffScreen:
            return portalOf(PortalOfOffScreen(place.mId)) ? OffCellsOnASide(mMap, *portalOf(PortalOfOffScreen(place.mId)), place.mId % 2 == 0) : std::vector<Cell>(); // packing
        case PlaceKind::eLeverStand:
        case PlaceKind::eBesideLever:
            for (const Lever& lever : mLevers)
            {
                if (lever.mId == place.mId)
                {
                    return place.mKind == PlaceKind::eLeverStand ? LeverStandCells(lever) : CellsBesideLever(mMap, lever);
                }
            }
            break;
        case PlaceKind::eSligScreen:
            return sligOf(place.mId) && sligOf(place.mId)->mCamera >= 0 ? SligScreenCells(mMap, *sligOf(place.mId)) : std::vector<Cell>();
        case PlaceKind::eShootFrom:
            return sligOf(place.mId) && sligOf(place.mId)->mFloorCell >= 0 ? ShootFromCells(mMap, *sligOf(place.mId)) : std::vector<Cell>();
        case PlaceKind::eGiver:
        case PlaceKind::eBesideBomb:
        case PlaceKind::eHide:
        case PlaceKind::eThrowFrom:
            return CellsToThrow(place);
        case PlaceKind::eBeyond:
            return place.mId < mDrops.size() ? Drops::Beyond(mMap, mDrops[place.mId]) : std::vector<Cell>();
        case PlaceKind::eNearer:
            return place.mId < mNearer.size() ? mNearer[place.mId] : std::vector<Cell>();
        case PlaceKind::eCount:
            break;
        case PlaceKind::eExit:
            return place.mId < mMap.Exits().size() && mMap.Exits()[place.mId].mNode >= 0 ? ExitCells(mMap, place.mId) : std::vector<Cell>();
    }
    return {};
}

} // namespace BotCore
