#pragma once

#include "Facts.hpp"
#include <utility>
#include <vector>

// What the Runner has seen lost, and where: a fact (the birds of a portal, a Slig that does not know of him) false at a cell of the map, in a
// played step or in a try. With those cells taken out of the map what is left falls into parts, the ZONES of that fact: inside a zone nothing
// moves a fact the way it was lost; to cross from one to another loses it. The search has "he is in zone k of the fact" as a fact of its own.
// May know: Facts, the map's cells and edges. About 100 lines (Zones.cpp).
namespace Bot {
class NavGraph;
}
namespace BotCore {

class Zones final
{
public:
    struct Lost final
    {
        u32 mKey = 0;            // the fact's key
        std::vector<Cell> mCells; // the cells it was seen lost at
        std::vector<s32> mZone;  // for each cell of the map: its zone, -1 where the fact is lost or no way leads
        s32 mCount = 0;          // how many zones
    };

    // The fact was seen lost at this cell: true when that is new (then Build again)
    bool Note(u32 key, Cell cell);
    bool Knows(u32 key) const;
    // The zones of every fact, from the map's cells and edges
    void Build(const Bot::NavGraph& map);
    void Build(std::size_t nodes, const std::vector<std::pair<s32, s32>>& edges);
    const std::vector<Lost>& All() const
    {
        return mLost;
    }
    bool Empty() const
    {
        return mLost.empty();
    }
    void Clear()
    {
        mLost.clear();
    }
    // Whether the cell is one a fact was seen lost at
    bool IsLost(Cell cell) const;
    // The zone of a cell for the fact number j (-1: none)
    s32 ZoneOf(std::size_t j, Cell cell) const;
    // The one partition the search uses: the map without the cells ANY fact was seen lost at. Each of its parts lies in one zone of every fact, so
    // crossing from one part to another loses exactly the facts whose zones differ there. -1: a cell some fact was lost at (or none known)
    s32 Part(Cell cell) const;
    s32 Parts() const
    {
        return mParts;
    }
    // Whether the facts number j has another zone in the part b than in the part a (b is a real part; a may be -1: no part)
    bool Differs(std::size_t j, s32 a, s32 b) const;
    // The fact "he is in that part of the map" (for the search only)
    static Fact InPart(s32 part);

private:
    std::vector<Lost> mLost;
    std::vector<s32> mPart; // the part of each cell
    std::vector<Cell> mFirstOfPart; // a cell of each part, to read the zone of a fact from
    s32 mParts = 0;
};

} // namespace BotCore
