#pragma once

#include "../Planner/Facts.hpp"
#include "NavGraph.hpp"
#include <utility>
#include <vector>

// What the WorldView holds of the beast he rides (AO's Elum).
namespace BotCore {

class WorldView;

struct Beast final
{
    Cell mCell = -1; // the cell it stands in with nobody on it (-1: none in this path, or he is on it)
    bool mLives = false; // one is alive in this path, wherever it is and whoever is on it
    bool mOnRails = false; // it comes to no call: he walks to it (the place PlaceKind::eMount), and it stands on that spot
    s32 mX = 0;
    s32 mY = 0;
    std::vector<Cell> Stands() const { return mOnRails && mCell >= 0 ? std::vector<Cell>{mCell} : std::vector<Cell>(); }
    // Whether it comes to a cell by itself when he calls it: along the floor it stands on and down off its ends (a lift it rides only with him on the platform)
    bool ComesTo(const Bot::NavGraph& map, Cell cell) const;
    // Riding: the ways to where he would miss it come once more behind the others, for his own feet
    static void AgainOnFoot(const WorldView& view, Cell from, std::vector<std::pair<s32, Cell>>& ways);
    mutable std::vector<bool> mComes; // by cell, worked out once for where it stands
    mutable Cell mComesFrom = -1;
    // The bells of the path that bring a beast, while the game has none (BellHammer)
    struct Bell final
    {
        Guid mGuid;
        s32 mSwitch = 0;
    };
    std::vector<Bell> mBells;
    // The honey of the path that holds it (the numbers of its Guids): none while it has been driven from it by bees and goes to none
    struct Honey final
    {
        u32 mId = 0;
        Cell mCell = -1;
    };
    std::vector<Honey> mHoneys;
    // What a way may do with it: get on where it is, get on anywhere (is the beast all that is lacking?), nothing ridden at all (a way on his own feet), or what a Slig he holds does (it walks, drops off
    // a floor's end and rides a lift; it neither hops nor climbs)
    enum class Way : u8
    {
        eAsItIs,
        eAnywhere,
        eOnFoot,
        eSligs,
        eRidesFar, // as it is, but his own steps are dear: he gets off it as late as the way lets him
    };
};

} // namespace BotCore
