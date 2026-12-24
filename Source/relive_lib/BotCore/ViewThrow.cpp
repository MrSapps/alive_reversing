#include "View.hpp"
#include "../Bot/NavGraph.hpp"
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

} // namespace BotCore
