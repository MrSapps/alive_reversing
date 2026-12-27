#pragma once

#include "../Things.hpp"
#include "../../Bot/NavGraph.hpp"
#include <vector>

// What the View holds of Exoddus' Glukkons, and what the game says of the one he holds and of the Sligs that hear it.
// May know: Bot::World (in ViewGlukkons.cpp only). About 150 lines there.
namespace Bot {
struct World;
}

namespace BotCore {

struct Glukkon final
{
    u32 mId = 0;
    Guid mGuid;       // its TLV's own id, by which a never names it
    Guid mObject;     // the game's object of it: what the Ask names the body it drives by
    Cell mCell = -1;  // where it is, or will come in
    s32 mScreen = -1; // that cell's
    bool mThere = false; // it is in, or its switch has called it
    bool mSeen = false;  // it is in, and the game has its object
    bool mHeld = false;
    s32 mCalledBy = 0;       // the switch that calls it in, and again once it is dead (0: none)
    bool mComesBack = false; // dead, it is there again by itself
    s32 mHelp = 0;           // the switch its call for help sets (0: none), and what a timer turns after it
    Facts mHelpFollows;
    s32 mFilm = 0; // one of the bosses: once this switch is on its film is shown and it dies by itself; dead before, its end lets the gas in
    bool ComesAgain() const { return mCalledBy != 0 || mComesBack; } // to lose it costs time only: the switches it has set stay set
    u32 StopperKey() const { return NumberOfGuid(mGuid); }
};
// A lock that wants to hear a Glukkon, in the words of a lever: its switch, the value it takes and what hangs on that; mStands are the cells of its box
struct VoiceLock final
{
    Lever mSets;
    Cell mPutAt = -1; // where a teleporter on the same switch puts who has answered it (-1: there is none)
};

struct GlukkonsHere final
{
    std::vector<Glukkon> mAll; // (without those that are gone for good)
    std::vector<VoiceLock> mLocks;
    std::vector<s32> mFloors; // by cell (Floors)

    s32 FloorOf(Cell cell) const { return cell < 0 || mFloors.empty() ? 0 : mFloors[static_cast<std::size_t>(cell)]; }
    s32 ScreenOf(u32 id) const; // (-1: there is no such Glukkon)
    Guid ObjectOf(u32 id) const;
    // For each cell the floor it is on: cells joined by steps alone, with no lift and no drop between them, named by the first of them (from 1; 0 is none)
    static std::vector<s32> Floors(const Bot::NavGraph& map);
    static bool HoldsOne(const Bot::World& world); // the pad is a Glukkon's, up to a key or not
    // The fact is one of a Glukkon, or of a Slig that hears one; and whether it is so now (what an Until step reads each turn)
    static bool IsAbout(const Bot::World& world, const Fact& fact);
    static bool Live(const Bot::World& world, const Bot::NavGraph& map, const Fact& fact);
};

} // namespace BotCore
