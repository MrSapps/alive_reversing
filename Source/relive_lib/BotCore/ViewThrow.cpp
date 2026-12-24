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
    for (const Bomb& bomb : mBombs)
    {
        if (place.mKind == PlaceKind::eBesideBomb && bomb.mId == place.mId)
        {
            return bomb.mStands;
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

// Where the game has him press a boom machine's button: he stands in its TLV (Abe's action key looks for the TLV at his place)
static std::vector<Cell> GiverStands(const Bot::NavGraph& map, const Bot::Entity& machine)
{
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (!n.mRide && !n.mLow && n.mHalf == machine.mHalf && Inside(machine, n))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

static const s32 kReachOfHisHand = 60; // search: cells looked at on each side of a bomb (full scale); from which one he reaches it the game says

static std::vector<Cell> BesideBomb(const Bot::NavGraph& map, const Bot::Entity& bomb)
{
    std::vector<Cell> cells;
    const s32 reach = bomb.mHalf ? kReachOfHisHand / 2 : kReachOfHisHand;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (!n.mRide && !n.mLow && !n.mHazard && n.mHalf == bomb.mHalf && std::abs(n.mX - bomb.CentreX()) <= reach && std::abs(n.mY - bomb.mY2) <= reach / 2)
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
    for (const Throwing what : {Throwing::eCarries, Throwing::eGiven, Throwing::eBusy})
    {
        Put(Thrown(what).mKey, ThrowFacts::Now(what) ? 1 : 0);
    }
    mCarried = ThrowFacts::Carried();
    mThrowsBurn = !world.mRealRocks;
    for (std::size_t i = 0; i < world.mEntities.size(); i++)
    {
        const Bot::Entity& e = world.mEntities[i];
        if (CanBeBlownUp(e) || IsOrb(e))
        {
            Put(Dead(e.mId).mKey, IsOrb(e) ? OrbGone(world, abe, e) : e.mGone);
        }
        if (e.mKind == Bot::EntityKind::eUxb && (!e.mGone || IsOnlyOff(world, i)))
        {
            mBombs.push_back({e.mId, NumberOfGuid(e.mGuid), e.CentreX(), BesideBomb(mMap, e), !e.mGone});
        }
        const bool machine = e.mKind == Bot::EntityKind::eRockSack && i < world.mTlvs.size() && static_cast<const relive::Path_TLV*>(world.mTlvs[i])->mTlvType == ReliveTypes::eBoomMachine;
        if (machine)
        {
            mGivers.push_back({e.mId, GiverStands(mMap, e)});
        }
    }
    if (mGivers.empty() && mCarried == 0)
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
        if (slig.mAlive && !slig.mHeld && slig.mFloorCell >= 0)
        {
            const Bot::NavNode& at = mMap.Nodes()[static_cast<std::size_t>(slig.mFloorCell)];
            mTargets.push_back({slig.mId, slig.StopperKey(), at.mX, at.mY, at.mHalf, true, ThrowFacts::HasObject(slig.mGuid)});
        }
    }
}

} // namespace BotCore
