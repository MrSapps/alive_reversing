#pragma once
#include <cmath>
#include "TaskBase.hpp"
#include "../World/Enemies/SligWatch.hpp"
#include "Sligs/FlierBomb.hpp"
#include "../Moves/GoTo.hpp"
#include "../BeatWay.hpp"
#include "../ZWindow.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include "../ThrowArc.hpp"
#include "../FartFlight.hpp"
#include "../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>

namespace Bot {

// The wake-up anger of a Slog asleep (its TLV) up to which its screen is crossed at a sneak: a noise adds one a
// frame, so one of ten is awake a third of a second into a walk (Bonewerkz' path 1, the Slog at 3300: "Sneak past
// the Slog")
inline const s32 kLightSleeper = 10;

// AE, saving them all: how far off (in cells walked; a drop, hoist or jump counts four) a crossing that wants him unseen is
// chanted for, with no Scrab's or Slig's floor on the way to time it by
inline const s32 kInvisCrossLead = 6;

// The longest he watches Sligs in the background from a cover for their round before going by what he sees
inline const s32 kZWatchMost = 1500;

// From up pressed under a hoist to hanging from its ledge (measured, AE: ten frames of the crouch, eight in the air)
inline const s32 kHoistToHang = 18;

// The frames a flying Slig that has thrown at another holds where it threw from: the grenade's fall and blast
inline const s32 kFoeGrenadeFrames = 45;

// And the least it throws at another from: the blast of the other as it goes up (from 78 it got the one that threw)
inline const s32 kFoeThrowFrom = 100;

// From crouched under a hoist to stood on its ledge
inline const s32 kHoistPastDrill = 56;

u32 LandingBits(const Bot& bot, const NavGraph& nav, const std::vector<s32>& path);

u32 WalkOutOfLanding(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, std::size_t at, bool second);

void NoteSligTurns(const Bot& bot);

bool ZBacksTurnedFor(Bot& bot, const NavGraph& nav, const NavNode& here, s32 need, bool seenEnds = false);

s32 SligBackFor(const SligAt& slig, s32 x);

bool OnATimer(const SligAt& slig);

s32 GateShutsOut(const Bot& bot, const NavGraph& nav, s32 toNode, std::vector<s32>* moved = nullptr, bool relaxed = false);

s32 SligSeesIn(const Bot& bot, s32 x, s32 y, bool half, bool back = false);
s32 SligSeesIn(const Bot& bot, s32 x, s32 y, bool half, bool back);

bool OnCyclingDoor(const Bot& bot, const NavGraph& nav, s32 node);
bool OnCyclingDoor(const Bot& bot, const NavGraph& nav, s32 node);

// (the cost of a drop through a trap door that is open now, to the ones he leads: GoToTask::Next)
inline constexpr s32 kLeadThroughOpenCost = 60;

s32 ScrabRunsAt(const World& world, s32 x, s32 y, bool half, bool any = false);

bool ClawOnScreen(const World& world, const NavGraph& nav, const AbeState& abe);

// AO's climb up two hoists in one go, frame by frame from the frame after the up key is pressed while hung from the lower ledge: his box about his
// place (his y is the node's less 1), left, top, right, bottom as he faces left, and the sixth value the place's y from the stand's for the jump
// (the first 15 frames of the second hoist; after them about the upper ledge he hangs from). Measured in the Scrabanian Temple's path 6, hung at
// 390,317 and up to 390,213 past the mine that circles the shaft (trace of the run that lived): 24 frames of the pull-up and the stand, then 41
// of the hoist: the jump-up, hung, the pull-up.
inline const s32 kAoChain[24 + 41][5] = {
    {0, 4, 25, 70, 0}, {-4, -11, 17, 55, 0}, {-9, -15, 16, 48, 0}, {-12, -20, 14, 42, 0}, {-14, -26, 14, 34, 0}, {-15, -31, 16, 29, 0}, {-15, -34, 19, 26, 0}, {-14, -35, 20, 26, 0}, {-14, -36, 20, 23, 0}, {-14, -35, 19, 22, 0}, {-14, -35, 22, 21, 0}, {-13, -35, 20, 22, 0}, {-13, -35, 15, 21, 0}, {-13, -34, 16, 23, 0}, {-13, -32, 16, 22, 0}, {-14, -30, 17, 18, 0}, {-16, -28, 17, 11, 0}, {-18, -27, 17, 5, 0}, {-18, -28, 17, 2, 0}, {-17, -32, 17, 1, 0}, {-16, -36, 17, 1, 0}, {-16, -46, 15, 0, 0}, {-14, -53, 11, -2, 0}, {-23, -52, 22, -1, 0},
    
    {-20, -48, 17, -2, 0}, {-23, -43, 18, -2, 0}, {-24, -38, 27, -3, 0}, {-24, -38, 28, -3, 0}, {-23, -41, 21, -2, 0}, {-21, -46, 15, -2, 0},
    {-25, -50, 15, -3, 0}, {-34, -55, 13, -2, 0}, {-28, -59, 20, -1, 0}, {-12, -74, 12, 0, -11}, {-9, -79, 11, -1, -19}, {-9, -80, 11, -2, -26},
    {-9, -79, 12, -2, -31}, {-8, -78, 14, -2, -34}, {-6, -77, 15, -2, -36}, {-9, 7, 12, 72, 0}, {-9, 7, 12, 72, 0}, {-9, 7, 12, 72, 0},
    {0, 4, 25, 70, 0}, {-4, -11, 17, 55, 0}, {-9, -15, 16, 48, 0}, {-12, -20, 14, 42, 0}, {-14, -26, 14, 34, 0}, {-15, -31, 16, 29, 0},
    {-15, -34, 19, 26, 0}, {-14, -35, 20, 26, 0}, {-14, -36, 20, 23, 0}, {-14, -35, 19, 22, 0}, {-14, -35, 22, 21, 0}, {-13, -35, 20, 22, 0},
    {-13, -35, 15, 21, 0}, {-13, -34, 16, 23, 0}, {-13, -32, 16, 22, 0}, {-14, -30, 17, 18, 0}, {-16, -28, 17, 11, 0}, {-18, -27, 17, 5, 0},
    {-18, -28, 17, 2, 0}, {-17, -32, 17, 1, 0}, {-16, -36, 17, 1, 0}, {-16, -46, 15, 0, 0}, {-14, -53, 11, -2, 0}};

// AO's way down from a ledge by a hoist-down, the landing on the floor under it and the walk off its end to fall on: from the first frame of the
// climb down, measured in the Scrabanian Temple's path 6, 390,213 down to 390,317 (the first 65 rows) and off its right end (rows made: the walk
// off and the fall until his box is under the mine's track)
inline const s32 kAoDescent[65][6] = {
    {-28, -46, 17, -1, 0, 0}, {-28, -46, 17, -1, 0, 0}, {-27, -49, 17, -1, 0, 0}, {-27, -49, 17, -1, 0, 0}, {-22, -51, 18, -1, 0, 0}, {-23, -52, 22, -1, 0, 0}, {-14, -53, 11, -2, 0, 0}, {-16, -46, 15, 0, 0, 0}, {-16, -36, 17, 1, 0, 0}, {-17, -32, 17, 1, 0, 0}, {-18, -28, 17, 2, 0, 0}, {-18, -27, 17, 5, 0, 0}, {-16, -28, 17, 11, 0, 0}, {-14, -30, 17, 18, 0, 0}, {-13, -32, 16, 22, 0, 0}, {-13, -34, 16, 23, 0, 0}, {-13, -35, 15, 21, 0, 0}, {-13, -35, 20, 22, 0, 0}, {-14, -35, 22, 21, 0, 0}, {-14, -35, 19, 22, 0, 0}, {-14, -36, 20, 23, 0, 0}, {-14, -35, 20, 26, 0, 0}, {-15, -34, 19, 26, 0, 0}, {-15, -31, 16, 29, 0, 0}, {-14, -26, 14, 34, 0, 0}, {-12, -20, 14, 42, 0, 0}, {-9, -15, 16, 48, 0, 0}, {-4, -11, 17, 55, 0, 0}, {0, 4, 25, 70, 0, 0}, {-9, 7, 12, 72, 0, 0}, {-9, 7, 12, 72, 0, 0}, {-9, 7, 12, 72, 0, 0}, {-11, -74, 14, 0, -21, 1}, {-11, -67, 14, 1, -20, 1}, {-10, -65, 11, 1, -16, 1}, {-16, -63, 9, 0, -11, 1}, {-27, -59, 21, -1, -4, 1}, {-21, -59, 10, -1, 0, 1}, {-21, -53, 8, -1, 0, 1}, {-15, -49, 10, -1, 0, 1}, {-13, -45, 10, -1, 0, 1}, {-14, -39, 14, -1, 0, 1}, {-15, -36, 18, -1, 0, 1}, {-15, -36, 18, -1, 0, 1}, {-15, -37, 17, -1, 0, 1}, {-15, -37, 17, -1, 0, 1}, {-15, -37, 17, -1, 0, 1}, {-14, -42, 12, -1, 0, 1}, {-14, -42, 12, -1, 0, 1}, {-13, -47, 10, -1, 0, 1}, {-13, -51, 11, -1, 0, 1}, {-12, -52, 11, -1, 0, 1}, {-23, -52, 22, -1, 0, 1}, {-23, -52, 22, -1, 0, 1}, {-23, -52, 22, -1, 0, 1}, {-14, -52, 13, -1, 0, 1}, {-12, -53, 13, -1, 0, 1}, {-15, -54, 18, -1, 0, 1}, {-20, -54, 14, -1, 0, 1}, {-17, -55, 17, 0, 0, 1}, {-20, -56, 18, -1, 0, 1}, {-13, -54, 10, -1, 0, 1}, {-14, -52, 9, -1, 0, 1}, {-13, -53, 13, -1, 0, 1}, {-13, -52, 14, -1, 0, 1}};

bool RunGo(std::unique_ptr<GoToTask>& go, Bot& bot, const std::string& lastFailed, TaskStep& step);

std::unique_ptr<GoToTask> GoToNode(s32 node);

const SligAt* GlukkonsSlig(const NavGraph& nav, const World& world, const GlukkonAt& me);

bool GlukkonGuard(Bot& bot, const GlukkonAt& me, GlukkonOrders& orders, TaskStep& step, s32 spawnX = 0, const SligAt* only = nullptr);

bool GlukkonRecall(Bot& bot, const GlukkonAt& me, GlukkonOrders& orders, TaskStep& step);

bool VoiceLift(const NavGraph& nav, const World& world, s32 stopNode);

void GlukkonRide(Bot& bot, const GlukkonAt& me, s32 hereNode, GlukkonOrders& orders, TaskStep& step);

std::unique_ptr<GoToTask> GoNearMud(const NavGraph& nav, const World& world, s32 mudNode, s32 minHalfCells, s32 maxHalfCells, s32 side = 0, bool sameScreen = false, const std::vector<char>* clearOfSweeps = nullptr, bool clearOfFallers = false, s32 altLine = -1, s32 exactNode = -1);

SligScreen SligScreenOf(const Bot& bot);

bool HoldForSlig(Bot& bot, const Entity& mud, s32 need, std::unique_ptr<GoToTask>& go, s32& held, TaskStep& step);

bool ZHoldForTalk(Bot& bot, const Entity& mud, s32 need, bool close, std::unique_ptr<GoToTask>& go, u32& from, u32& until, s32& held, TaskStep& step);

s32 LineAt(const NavGraph& nav, s32 x, s32 y, bool half);

bool RaidShotClear(const NavGraph& nav, const World& world, const SligAt& me, s32 targetX, s32 aheadX);

bool DrilledSoon(const World& world, s32 x, s32 y, bool half, s32 frames);

// AE, saving them: where a Paramite he is in waits for rocks set falling onto its floor (by a foot switch he came over):
// kNoRocks if none still to come down is over it or over its way to toX; else the x of the nearest cell of its floor that
// none is over (its own x: wait there). A rock is over a cell if it is within a cell of it and the first floor under it
// is the Paramite's. The Mudomo vault's path 3: Abe's plate at 2414,1199 drops eleven rocks over
// 2287..2587, one at a time to 240 frames on, the three at 2537 on onto the ledge at 1079; the Paramite was killed at
// 2512 where it stood, 200 frames after. "move him to the right under the ledge until the rocks stop falling".
inline const s32 kNoRocks = -1000000;

// How far back from where it threw the flying Slig goes while the grenade is in the air, and how far out from
// where it waits it comes in from
inline const s32 kFlierBack = 35;

inline const s32 kFlierRunIn = 25;

// The speed it is flown at, in hundredths of a pixel a frame each way
inline const s32 kFlierPace = 300;

// How near where the grenade comes down the Slig has to be when it does: the blast is 30 to each side, and the
// Slig's own box 24 on top of that
inline const s32 kFlierBlast = 45;

// AE, a run that saves Mudokons: the Scrab of a gate's floor taken over and walked to the far end of its side of the
// gate, let go, and the lever pulled before it is back: from the lever itself at once, or, where the lever is only got
// to over the Scrab's floor, from where the way goes onto that floor, then at a run to the lever. The Mudanchee vault's
// path 2, camera 6 (Secret 15): "Possess the Scrab and move him to the right to stand over the two yellow triangles,
// then release him. Run left and jump immediately to the far ledge and pull up ... pull the upper lever to trap the
// Scrab." Measured (build-bot/nec/w7/x/c4.txt): let go at 330, he was up at the lever's ledge as it got there.
// AE motions: Scrab::Motion_26_HowlBegin, Abe::Motion_112_Chant
inline constexpr s32 kScrabHowl = 26;

inline constexpr s32 kAbeChant = 112;

// Scrab::Motion_2_Run, Motion_4_RunToStand
inline constexpr s32 kScrabRun = 2;

inline constexpr s32 kScrabRunToStand = 4;

// Scrab::Motion_1_Walk, Motion_18_Knockback
inline constexpr s32 kScrabWalk = 1;

inline constexpr s32 kScrabKnockback = 18;

// (frames a Fleech needs to him when he turns back: 150 px, as measured in the Mudanchee vault's path 2, where
// they come into being that far off as their screen comes on, leaves him the climb with a cell or two in hand.
// And the climb they have after him counts: one at the foot of the hoist he stands over is 40 frames off.)
inline const s32 kFleechDrawn = 60;

// (a slap and the turn away from it)
inline const s32 kFleechUse = 52;

inline const s32 kFleechMargin = 5;

// The frames a stint has to have to spare: this many whenever, or the fewer there are at the best moment of the
// Scrab's beat (within kWaryNearBest of that, and no fewer than kWaryLeast), for a chase that is made to be close
inline const s32 kWaryMargin = 12;

inline const s32 kWaryLeast = 4;

inline const s32 kWaryNearBest = 5;

} // namespace Bot
