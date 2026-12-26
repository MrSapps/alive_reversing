#include "Hang.hpp"
#include "View.hpp"
#include "ViewPlaces.hpp"
#include "ThrowFacts.hpp"
#include "../Bot/NavGraph.hpp"
#include "../Bot/World.hpp"
#include "../data_conversion/relive_tlvs.hpp"
#include <algorithm>
#include <cstdlib>

// The places of throwing: where a machine is used, and from where a throw at a thing is asked.
namespace BotCore {

static const std::size_t kRestsOfABall = 1; // search: the nearest floor of another level from which he sets out to throw meat beyond a ball's switch, and is back on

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
        const bool there = !target.mHere || map.CameraOf(n.mX, n.mY) == map.CameraOf(target.mX, target.mY);
        if (there && !n.mHazard && n.mHalf == target.mHalf && std::abs(n.mX / width - target.mX / width) <= 1 && (up == 0 || up == 1))
        {
            cells.push_back(static_cast<Cell>(i));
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
    for (const Bomb& bomb : mBombs)
    {
        places.push_back({PlaceKind::eBesideBomb, bomb.mId});
        places.push_back({PlaceKind::eHide, bomb.mId});
    }
    for (const Plate& plate : mPlates)
    {
        places.push_back({PlaceKind::eThrowFrom, plate.mBall}); // (of no ball: no cells)
    }
    for (const Target& target : mTargets)
    {
        places.push_back({PlaceKind::eThrowFrom, target.mId});
        if (IsTrue(Thrown(Throwing::eShrykull)))
        {
            places.push_back({PlaceKind::eScreenOf, target.mId});
        }
    }
    const Cell here = CellOf(Who::Abe());
    for (const Place& place : places)
    {
        const std::vector<Cell> cells = CellsOf(place);
        mPlaces.push_back(place);
        const bool there = std::find(cells.begin(), cells.end(), here) != cells.end() && (place.mKind != PlaceKind::eHide || mHangs || !Hang::HasALedge(mMap, here)); // (he hides hanging where he can)
        Put(In(Who::Abe(), place).mKey, there ? 1 : 0);
    }
}

static const std::size_t kCellsToGoUpFrom = 8; // search: the cells of other floors looked at, a screen's floor has about fifteen

static std::vector<Cell> CellsOfItsScreen(const Bot::NavGraph& map, s32 x, s32 y)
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
static std::vector<Cell> HidesBy(const Bot::NavGraph& map, const Bomb& bomb)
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
    std::copy_if(floors.begin(), floors.end(), std::back_inserter(ledges), [&map](Cell cell) { return Hang::HasALedge(map, cell); });
    std::stable_sort(floors.begin(), floors.end(), [&](Cell a, Cell b) { return std::abs(node(a).mX - bomb.mX) < std::abs(node(b).mX - bomb.mX); });
    floors.resize(std::min(floors.size(), kCellsToGoUpFrom));
    return ledges.empty() ? floors : ledges;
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
    for (const Bomb& bomb : mBombs)
    {
        if (bomb.mId == place.mId && (place.mKind == PlaceKind::eBesideBomb || place.mKind == PlaceKind::eHide))
        {
            return place.mKind == PlaceKind::eHide ? HidesBy(mMap, bomb) : bomb.mStands;
        }
    }
    for (const Plate& plate : mPlates)
    {
        if (place.mKind == PlaceKind::eThrowFrom && plate.mBall == place.mId)
        {
            return Rests(plate.mOn, plate.mBeyond, false, kRestsOfABall);
        }
    }
    for (const Target& target : mTargets)
    {
        if (place.mKind == PlaceKind::eThrowFrom && target.mId == place.mId)
        {
            return ThrowFromCells(mMap, target);
        }
        if (place.mKind == PlaceKind::eScreenOf && target.mId == place.mId)
        {
            return CellsOfItsScreen(mMap, target.mX, target.mY);
        }
    }
    return {};
}

// He is under it: on the first floor below, in the cell it hangs over or the one beside that. Whether a jump up from there touches it is asked, not reckoned
static bool HangsOver(const Bot::NavGraph& map, const Bot::Entity& sack, const Bot::NavNode& n)
{
    const auto below = [&](const Bot::NavNode& at) { return at.mHalf == sack.mHalf && !at.mRide && at.mY >= sack.mY2 && std::abs(at.mX - sack.CentreX()) < Bot::NavGraph::GridStep(sack.mHalf); };
    return below(n) && std::none_of(map.Nodes().begin(), map.Nodes().end(), [&](const Bot::NavNode& other) { return below(other) && other.mY < n.mY && other.mLine != n.mLine; });
}

// Where the game has him press a boom machine's button: he stands in its TLV (Abe's action key looks for the TLV at his place); under a sack he jumps up at it
static std::vector<Cell> GiverStands(const Bot::NavGraph& map, const Bot::Entity& machine, bool sack)
{
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (!n.mRide && !n.mLow && n.mHalf == machine.mHalf && (Inside(machine, n) || (sack && HangsOver(map, machine, n))))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

// A sack gives when his body is in its own (RockSack::VUpdate), jumped up at or flown through: the jumps and drops off a floor level with it (his feet no more
// under its box than the room he stands in) that pass where it hangs. Which of them touch it the game says
static Giver SackOrMachine(const Bot::NavGraph& map, const Bot::Entity& e, bool sack)
{
    Giver giver{e.mId, GiverStands(map, e, sack), sack, false, {}, -1, std::min(e.mInputs[0], kMostGiven)}; // packing: how many, as the reader keeps it
    // (a mine in the cell under it: he can not jump up at it there, and the jumps over the mine along that floor pass it too)
    const auto mined = std::find_if(giver.mStands.begin(), giver.mStands.end(), [&map](Cell cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mHazard; });
    const s32 minedFloor = sack && mined != giver.mStands.end() ? map.Nodes()[static_cast<std::size_t>(*mined)].mLine : -1;
    for (std::size_t i = 0; sack && i < map.Edges().size(); i++)
    {
        const Bot::NavEdge& edge = map.Edges()[i];
        const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
        const s32 toX = map.Nodes()[static_cast<std::size_t>(edge.mTo)].mX;
        const bool flies = edge.mKind == Bot::EdgeKind::eHop || edge.mKind == Bot::EdgeKind::eRunJump || edge.mKind == Bot::EdgeKind::eFall;
        const bool level = from.mY <= e.mY2 + map.Input().mStandRoom / (e.mHalf ? 2 : 1) || (from.mLine == minedFloor && edge.mKind != Bot::EdgeKind::eFall);
        if (flies && from.mHalf == e.mHalf && from.mY >= e.mY1 && level && std::min(from.mX, toX) <= e.mX2 && std::max(from.mX, toX) >= e.mX1)
        {
            giver.mThrough.push_back(static_cast<s32>(i));
            if (std::find(giver.mStands.begin(), giver.mStands.end(), edge.mFrom) == giver.mStands.end())
            {
                giver.mStands.push_back(edge.mFrom);
            }
        }
    }
    return giver;
}

static const s32 kNear = 75; // search: three cells, a step or two from where it lies

static std::vector<Cell> NearOnItsFloor(const Bot::NavGraph& map, Cell cell)
{
    std::vector<Cell> cells;
    for (std::size_t i = 0; cell >= 0 && i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(cell)];
        if (!n.mRide && !n.mHazard && n.mLine == at.mLine && n.mHalf == at.mHalf && std::abs(n.mX - at.mX) <= kNear)
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

static const s32 kReachOfHisHand = 60; // search: cells looked at on each side of a bomb (full scale); from which one he reaches it the game says

// (a cell another bomb lay in is one of them once that bomb is off)
static std::vector<Cell> BesideBomb(const Bot::NavGraph& map, const Bot::Entity& bomb, const std::vector<s32>& gone)
{
    std::vector<Cell> cells;
    const s32 reach = bomb.mHalf ? kReachOfHisHand / 2 : kReachOfHisHand;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        const bool free = !n.mHazard || std::find(gone.begin(), gone.end(), n.mClear) != gone.end();
        if (!n.mRide && !n.mLow && free && n.mHalf == bomb.mHalf && std::abs(n.mX - bomb.CentreX()) <= reach && std::abs(n.mY - bomb.mY2) <= reach / 2)
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

// A bomb the world calls gone (it can hurt nobody) that has not blown up: it is off (the TLV of one that has is destroyed and no object of it is about)
static bool IsOnlyOff(const Bot::World& world, std::size_t i)
{
    const relive::Path_TLV* tlv = i < world.mTlvs.size() ? static_cast<const relive::Path_TLV*>(world.mTlvs[i]) : nullptr;
    return tlv && (!tlv->mTlvFlags.Get(relive::eBit2_Destroyed) || tlv->mTlvFlags.Get(relive::eBit1_Created));
}


// What he has to throw, what gives it and what it can be thrown at; the bombs he can turn off by hand
void View::NoteThrowing(const Bot::World& world, const Bot::AbeState& abe)
{
    for (const Throwing what : ThrowFacts::Asked())
    {
        Put(Thrown(what).mKey, ThrowFacts::Now(what) ? 1 : 0);
    }
    mCarried = ThrowFacts::Carried();
    // (while one eats, what lies is its meal)
    if (ThrowFacts::Now(Throwing::eGiven) && mCarried == 0 && std::none_of(mHunters.begin(), mHunters.end(), [this](const Hunter& hunter) { return IsTrue(Eats(hunter.mId)); }))
    {
        s32 x = 0, y = 0;
        bool half = false;
        const Cell lies = ThrowFacts::LiesAt(x, y, half) ? mMap.NodeAt(x, y, half) : -1; // (in the air still: it comes down near him)
        mGivers.push_back({0, NearOnItsFloor(mMap, lies >= 0 ? lies : CellOf(Who::Abe())), false, true, {}, lies});
    }
    mThrowsBurn = !world.mRealRocks;
    for (std::size_t i = 0; i < world.mEntities.size(); i++)
    {
        const Bot::Entity& e = world.mEntities[i];
        if (CanBeBlownUp(e) || IsOrb(e))
        {
            Put(Dead(e.mId).mKey, IsOrb(e) ? OrbGone(world, abe, e) : e.mGone);
        }
        if (e.mKind == Bot::EntityKind::eTimedMine ? !e.mGone : e.mKind == Bot::EntityKind::eUxb && (!e.mGone || IsOnlyOff(world, i)))
        {
            mBombs.push_back({e.mId, NumberOfGuid(e.mGuid), e.CentreX(), BesideBomb(mMap, e, mGoneFeatures), !e.mGone && e.mKind == Bot::EntityKind::eUxb, e.mKind == Bot::EntityKind::eTimedMine});
        }
        if (e.mKind == Bot::EntityKind::eRockSack && i < world.mTlvs.size())
        {
            mGivers.push_back(SackOrMachine(mMap, e, static_cast<const relive::Path_TLV*>(world.mTlvs[i])->mTlvType != ReliveTypes::eBoomMachine));
        }
    }
    if (mGivers.empty() && mCarried == 0 && !ThrowFacts::Now(Throwing::eShrykull))
    {
        return;
    }
    for (const Bot::Entity& e : world.mEntities)
    {
        if (IsOrb(e) ? !OrbGone(world, abe, e) : CanBeBlownUp(e) && !e.mGone)
        {
            mTargets.push_back({e.mId, NumberOfGuid(e.mGuid), e.CentreX(), e.mY2, e.mHalf, false, ThrowFacts::HasObject(e.mGuid), IsOrb(e)});
        }
    }
    for (const Sligger& slig : mSligs)
    {
        if (slig.mAlive && !slig.mHeld && slig.mFloorCell >= 0 && (mThrowsBurn || ThrowFacts::OnAFloorWithAMine(mMap, mTargets, slig.mFloorCell))) // (a rock is nothing to it: only what blasts, or a mine on its floor that the rock sets off)
        {
            const Bot::NavNode& at = mMap.Nodes()[static_cast<std::size_t>(slig.mFloorCell)];
            mTargets.push_back({slig.mId, slig.StopperKey(), at.mX, at.mY, at.mHalf, true, ThrowFacts::HasObject(slig.mGuid)});
        }
    }
    for (const Hunter& hunter : mHunters)
    {
        if (hunter.mCell >= 0 && (hunter.mEatsMeat || mThrowsBurn)) // (meat for the one that eats it; at another only what blasts: a rock is nothing to it)
        {
            const Bot::NavNode& at = mMap.Nodes()[static_cast<std::size_t>(hunter.mCell)];
            Target target{hunter.mId, NumberOfGuid(hunter.mGuid), at.mX, at.mY, at.mHalf, false, ThrowFacts::HasObject(hunter.mGuid)};
            target.mEats = hunter.mEatsMeat;
            mTargets.push_back(target);
        }
    }
}

} // namespace BotCore
