#pragma once

#include "../Planner/Plan.hpp"
#include <algorithm>
#include <map>
#include <string>
#include <vector>

// What the Runner keeps of the tries of a step: plain values, no logic (Runner.hpp says who writes them).
namespace BotCore {

class Action;
class WorldView;

// Who a never is about where a wall that is on lies on every way (RunnerBeyond.cpp)
void OnlyTheWallCounts(const Action& action, const WorldView& view, std::vector<Never::Stopper>& stoppers);

// Where the portals and wells of the way (its cells) that lie before its cell number `hit` let him out, the farthest first (RunnerNearer.cpp)
std::vector<Cell> LandingsOnTheWay(const WorldView& view, const std::vector<Cell>& way, std::size_t hit);

using JumpedThings = std::map<s32, Never::Stopper>; // things of the map that can be got rid of (their features), as what a never would be about

// An edge of the map a try died in, and what stopped it there; in force once a whole way with it has failed (RunnerWays.cpp)
struct DearEdge final
{
    s32 mEdge = -1;
    Never::Stopper mStopper;
    bool mInForce = false;
    std::vector<std::string> mGoneRound; // the actions that every way round it has failed for too: it is let go
    // (one that is ridden, or where he gets on the beast, only for those: another action goes elsewhere, and has its own way round on foot)
    bool IsLetGoFor(const std::string& action, bool ridden) const { return ridden ? std::find(mGoneRound.begin(), mGoneRound.end(), action) != mGoneRound.end() : !mGoneRound.empty(); }
};

// A try that got far: its way, its start, the steps of the line it had left and the frames it lived
struct Near final
{
    std::size_t mVariant = 0;
    s32 mStart = 0;
    s32 mStepsLeft = 0;
    s32 mLived = 0;
};

// A variant whose every start failed: how it was asked, and its steps
struct FailedLine final
{
    std::string mHow;
    std::vector<u64> mSteps; // as far as it came (LineStep::Key)
};

struct FromAStop final
{
    const Action* mAction = nullptr; // what the stop is for
    std::size_t mVariant = 0;
    s32 mCellsLeft = -1; // of its way where the farthest try without the stop ended
    bool mFarther = false; // one from the stop got farther than that
    Near mNearest; // the try from there that got furthest (mLived 0: none did)
    bool mLooksClose = false; // every start around that one is asked
};

} // namespace BotCore
