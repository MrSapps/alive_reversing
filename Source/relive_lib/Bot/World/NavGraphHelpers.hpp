#pragma once
#include "../NavGraph.hpp"
#include "../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>

namespace Bot {

// eLineTypes
// What going into the stretch of a flying Slig that is left alive costs over the edge's own
inline const s32 kDangerCost = 1500;

// A hoist climbed where bats fly (AO): hung under the ledge he is set upon (NavGraph::Build, the bat boxes)
inline const s32 kBatHoistCost = 2000;

inline const s32 kFloor = 0;

inline const s32 kWallLeft = 1;

inline const s32 kWallRight = 2;

inline const s32 kCeiling = 3;

inline const s32 kBgFloor = 4;

inline const s32 kBgCeiling = 7;

// AO's bats fly along these (Collisions.hpp eTrackLine_8)
inline const s32 kTrackLine = 8;

inline const s32 kBgWallLeft = 5;

inline const s32 kBgWallRight = 6;

// Rough frames
inline const s32 kSweepReach = 20;

inline const s32 kWalkCost = 6;

inline const s32 kRollCost = 5;

inline const s32 kHopCost = 26;

inline const s32 kRunJumpCost = 60;

// A running jump: cells of run-up, cells in the air to a floor, and to a ledge it grabs
inline const s32 kRunUpCells = 3;

inline const s32 kRunJumpCells = 4;

inline const s32 kRunJumpLedgeCells = 5;

// A ledge this far over his floor is caught by a hop that starts with floor still under him
inline const s32 kHighLedge = 60;

inline const s32 kHoistCost = 55;

inline const s32 kDoorCost = 80;

inline const s32 kWellCost = 100;

s32 Mod(s32 a, s32 m);

// A hop off the end of a floor: how far out (x) and down (y) he is each frame from when he starts to drop (NavGraph::Build)
inline const s32 kHopDrop[][2] = {{72, 0}, {80, 6}, {82, 17}, {83, 33}, {88, 51}, {92, 70}, {96, 90}, {100, 110}, {101, 130}, {102, 150}, {103, 170}, {103, 1000}};

s32 YOnLine(const NavLine& line, s32 x);

// A floor counts for a few pixels past its ends: the grid and the lines don't always meet (AO puts Abe on the first
// cell of a camera and then looks for the line near him)
inline const s32 kLineEndSlack = 3;

bool Covers(const NavLine& line, s32 x);

// AO's cameras are 1024x480 apart in the world but only show 368x240 of it: the rest is a gap that is skipped
inline const s32 kAoCamW = 1024;

inline const s32 kAoCamH = 480;

inline const s32 kAoFirstCellX = 240;

inline const s32 kAoLastCellX = 615;

inline const s32 kAoFirstCellXHalf = 245;

inline const s32 kAoLastCellXHalf = 622;

// What of a camera is on the screen: past it he is on the next screen (as Pilot::StepMoveTo has it)
inline const s32 kAoShownFrom = 256;

inline const s32 kAoShownTo = 624;

inline const s32 kAoTopY = 120;

inline const s32 kAoBottomY = 360;

s32 FloorDiv(s32 a, s32 m);

// How near an electric wall's beam (to either side, and under where the map puts it) a cell is one it kills him in
inline const s32 kBeamReach = 16;

inline const s32 kBeamUnder = 30;

// AE, saving them, Zulag 2: the running jumps over its last two rows of mines (from, take-off, down at), Build
inline const s32 kZulag2Jumps[2][3] = {{2237, 2162, 2062}, {2062, 2037, 1937}};

// Elum (Elum.cpp), at full size: how it goes, in hundredths of a pixel a frame. A walk is 25/9 a frame and a run
// 25/4; a hop is put 56 on at once and goes off at 9.85 and 2.7 up, with 0.9 of fall a frame (Motion_30_HopBegin,
// RunJumpMidAndHopMid); a running jump goes off at 11.43 and 4 up with 0.8 (Motion_33_RunJumpBegin). Once below
// where it went off it falls with 1.8 and loses 2.15 (a hop) or 1.1 (a jump) of its way along each frame
// (Motion_24_JumpToFall). Nothing it falls kills it but a death drop, and it grabs no ledge.
inline const s32 kRideWalk = 278;

inline const s32 kRideHopJump = 56;

inline const s32 kRideWallHeight = 40;

// Frames a cell: walking, and the rest
inline const s32 kRideWalkCost = 9;

inline const s32 kRideHopCost = 20;

inline const s32 kRideJumpCost = 30;

inline const s32 kRideFallCost = 20;

// Getting on (Abe's Motion_139 and 136, ~87 frames) and off (137 and 138, ~72)
inline const s32 kMountCost = 90;

inline const s32 kDismountCost = 75;

// After a running jump comes down it runs on (Motion_35_RunJumpLand: 18.75), a frame of the run until it looks at the pad again (6.25),
// and, let go, slides to a stop (Motion_37_RunSlideStop: 13.3 a frame and 2.125 less each: 47.9)
inline const s32 kRideJumpRunOut = 73;

// RideFlight: it comes down nowhere it lives
inline const s32 kNoLanding = -1000000;

} // namespace Bot
