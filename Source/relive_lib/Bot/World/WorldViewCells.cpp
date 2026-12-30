#include "WorldView.hpp"
#include "WorldViewPlaces.hpp"
#include "NavGraph.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

// Every cell of the screen a Slig is on that he can chant in: not on the beast; onHisFeet: nor where he can only lie
static std::vector<Cell> CellsOfScreen(const Bot::NavGraph& map, s32 camera, bool onHisFeet = false)
{
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        if (!map.Nodes()[i].mRide && !(onHisFeet && map.Nodes()[i].mLow) && map.CameraOf(map.Nodes()[i].mX, map.Nodes()[i].mY) == camera)
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

static std::vector<Cell> SligScreenCells(const Bot::NavGraph& map, const Sligger& slig)
{
    return CellsOfScreen(map, slig.mCamera);
}

// Every cell of the floor of the Slig, on its screen, but its own: the game says from which of them a shot reaches
template <class Thing>
static Cell CellOfThing(const std::vector<Thing>& things, u32 id)
{
    const auto thing = std::find_if(things.begin(), things.end(), [id](const Thing& t) { return t.mId == id; });
    return thing == things.end() ? -1 : thing->mCell;
}

static const s32 kLevel = 4; // search: floors no further apart in height are level: a shot flies over the gap between them

// (of a Slig or a hunter: the other cells of the floor it is on and of those level with it, on its screen)
static std::vector<Cell> ShootFromCells(const Bot::NavGraph& map, Cell target)
{
    std::vector<Cell> cells;
    const bool isThere = target >= 0 && static_cast<std::size_t>(target) < map.Nodes().size();
    for (std::size_t i = 0; isThere && i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(target)];
        const Bot::NavNode& node = map.Nodes()[i];
        if (std::abs(node.mY - at.mY) <= kLevel && node.mHalf == at.mHalf && static_cast<Cell>(i) != target && map.CameraOf(node.mX, node.mY) == map.CameraOf(at.mX, at.mY))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

static const s32 kRunUpToAKennel = 10; // search: cells before its screen from which a Slig runs in

// (the cells of its floor on its screen, and those a walk of a few cells brings on to it)
static std::vector<Cell> BeforeKennelCells(const Bot::NavGraph& map, Cell kennel)
{
    std::vector<Cell> cells = ShootFromCells(map, kennel);
    for (s32 i = 0; i < kRunUpToAKennel; i++)
    {
        for (const Bot::NavEdge& edge : map.Edges())
        {
            const bool from = edge.mKind == Bot::EdgeKind::eWalk && std::find(cells.begin(), cells.end(), edge.mTo) != cells.end();
            if (from && edge.mFrom != kennel && std::find(cells.begin(), cells.end(), edge.mFrom) == cells.end())
            {
                cells.push_back(edge.mFrom);
            }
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

static const Lever* ById(const std::vector<Lever>& levers, u32 id)
{
    const auto lever = std::find_if(levers.begin(), levers.end(), [id](const Lever& l) { return l.mId == id; });
    return lever == levers.end() ? nullptr : &*lever;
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

std::vector<Cell> WorldView::CellsOf(Place place) const
{
    std::vector<Cell> cells = place.mKind == PlaceKind::eMount ? mBeast.Stands() : CellsOfAll(place);
    for (const auto& bar : mBarred)
    {
        if (bar.first.mKind == place.mKind && bar.first.mId == place.mId)
        {
            cells.erase(std::remove(cells.begin(), cells.end(), bar.second), cells.end());
        }
    }
    return cells;
}

void WorldView::SetBars(const std::vector<std::pair<Place, Cell>>& bars) const
{
    mLearnedTimes += mBarred != bars;
    std::vector<std::pair<Place, Cell>> changed = mBarred; // (a cell that is free again is in its place again)
    changed.insert(changed.end(), bars.begin(), bars.end());
    mBarred = bars;
    const Cell here = CellOf(Who::Abe());
    for (const auto& bar : changed)
    {
        const std::vector<Cell> cells = CellsOf(bar.first);
        mState.Set(In(Who::Abe(), bar.first).mKey, std::find(cells.begin(), cells.end(), here) != cells.end() ? 1 : 0);
    }
}

void WorldView::SetNearer(const std::vector<std::vector<Cell>>& cells) const
{
    mLearnedTimes += mNearer != cells; mNearer = cells;
    mPlaces.erase(std::remove_if(mPlaces.begin(), mPlaces.end(), [](const Place& p) { return p.mKind == PlaceKind::eNearer; }), mPlaces.end());
    const Cell here = CellOf(Who::Abe());
    for (std::size_t i = 0; i < mNearer.size(); i++)
    {
        const Place place{PlaceKind::eNearer, static_cast<u32>(i)};
        mPlaces.push_back(place);
        mState.Set(In(Who::Abe(), place).mKey, std::find(mNearer[i].begin(), mNearer[i].end(), here) != mNearer[i].end() ? 1 : 0);
        mState.Set(In(Who::Slig(0), place).mKey, mHeldCell >= 0 && std::find(mNearer[i].begin(), mNearer[i].end(), mHeldCell) != mNearer[i].end() ? 1 : 0);
    }
}

std::vector<Cell> WorldView::BarredIn(Place place) const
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
void WorldView::NoteDrops()
{
    mStretches = Drops::Stretches(mMap);
    mFloors = Drops::Stretches(mMap, true);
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

bool WorldView::Shares(const Place& one, const Place& other) const
{
    const std::vector<Cell> cells = CellsOf(one);
    const std::vector<Cell> others = CellsOf(other);
    return std::any_of(cells.begin(), cells.end(), [&others](Cell cell) { return std::find(others.begin(), others.end(), cell) != others.end(); });
}

std::vector<Place> WorldView::PlacesApartFrom(const Place& place) const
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

std::vector<Cell> WorldView::CellsOfAll(Place place) const
{
    const auto portalOf = [this](u32 id) -> const Portal* {
        const auto is = [id](const Portal& p) { return p.mId == id; };
        const auto it = std::find_if(mPortals.begin(), mPortals.end(), is), way = std::find_if(mWayPortals.begin(), mWayPortals.end(), is);
        return it != mPortals.end() ? &*it : way != mWayPortals.end() ? &*way : nullptr;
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
        {
            const Lever* lever = ById(mLevers, place.mId);
            const Lever* step = lever ? nullptr : ById(mSteps, place.mId);
            return step ? LeverStandCells(*step) : !lever ? std::vector<Cell>() : place.mKind == PlaceKind::eLeverStand ? LeverStandCells(*lever) : CellsBesideLever(mMap, *lever);
        }
        case PlaceKind::eSligScreen:
            return mAir.ScreenOf(place.mId) >= 0 ? CellsOfScreen(mMap, mAir.ScreenOf(place.mId)) : mNaked.ScreenOf(place.mId) >= 0 ? CellsOfScreen(mMap, mNaked.ScreenOf(place.mId)) : sligOf(place.mId) && sligOf(place.mId)->mCamera >= 0 ? SligScreenCells(mMap, *sligOf(place.mId)) : mGlukkons.ScreenOf(place.mId) >= 0 ? CellsOfScreen(mMap, mGlukkons.ScreenOf(place.mId)) : CellOfThing(mHunters, place.mId) >= 0 ? WhereItIsTheNearest(place.mId, CellsOfScreen(mMap, ScreenOfCell(CellOfThing(mHunters, place.mId)), true)) : std::vector<Cell>();
        case PlaceKind::eShootFrom:
            return CellOfThing(mKennels, place.mId) >= 0 ? BeforeKennelCells(mMap, CellOfThing(mKennels, place.mId)) : ShootFromCells(mMap, sligOf(place.mId) ? sligOf(place.mId)->mFloorCell : CellOfThing(mHunters, place.mId));
        case PlaceKind::eGiver:
        case PlaceKind::eBesideBomb:
        case PlaceKind::eHide:
        case PlaceKind::eThrowFrom:
            return place.mKind == PlaceKind::eGiver && !mAir.StandsAt(place.mId).empty() ? mAir.StandsAt(place.mId) : CellsToThrow(place);
        case PlaceKind::eScreenOf:
        {
            const std::vector<Cell> rings = ScreenCells(place.mId);
            return rings.empty() ? CellsToThrow(place) : rings;
        }
        case PlaceKind::eBeyond:
            return place.mId < mDrops.size() ? Drops::Beyond(mMap, mDrops[place.mId]) : std::vector<Cell>();
        case PlaceKind::eNearer:
            return place.mId < mNearer.size() ? mNearer[place.mId] : std::vector<Cell>();
        case PlaceKind::eMount: // (CellsOf: the beast's own)
        case PlaceKind::eCount: break;
        case PlaceKind::eExit:
            return place.mId < mMap.Exits().size() && mMap.Exits()[place.mId].mNode >= 0 ? CellsOfAnExit(mMap, place.mId) : std::vector<Cell>();
    }
    return {};
}

} // namespace BotCore
