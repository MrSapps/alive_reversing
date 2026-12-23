#pragma once
#include <optional>
#include "../Actions/TaskBase.hpp"
#include "../Actions/Items/Disarm.hpp"
#include "../Actions/Sligs/FlierClock.hpp"
#include "Go/WhenAsk.hpp"
#include "Hurry.hpp"

namespace Bot {

// Walk, hop, climb... to a cell the goal accepts, by the nav graph
enum class OneThreatVerdict;
class GoToTask final : public Task
{
public:
    // (AO, saving them) The bird portal's doves are gone: Abe is on its screen and it is neither open nor waiting nor opening there
    // (World::mAoPortalsIdle), so BirdPortal::IdlePortal_1 scared them off and it is dead until its screen is come back to
    static bool DovesGone(const World& world, const NavGraph& nav, const NavFeature& portal, const AbeState& abe);
    // (AO, saving them) The nearest cell off the portal's screen he can get to without a bird portal (a portal edge's own
    // portal may be the one gone), from cur: leaving its screen and coming back brings its doves back (its TLV is reset when
    // it dies, BirdPortal's destructor, and loaded again with the screen). -1: none.
    static s32 DovesOffCell(const NavGraph& nav, const NavGraph::EdgeCost& cost, s32 cur, const NavFeature& portal);
    // (AO) Two Paramites or more about (down from their webs, not taken over) on Abe's level of his screen at x,y: they team up on him
    static bool PackAwakeAt(const World& world, const NavGraph& nav, s32 x, s32 y, bool half);
    // The cell two off an open bird portal (px its middle, side the side it is entered from) he is sent to before he hops into it,
    // -1 where there is none (a hole): hopped into from three off then, over the hole. The Rupture Farms return's path 15, the portal
    // of 7471 at the end of the floor of 7408..7508, the hole of 7533 before the floor of 7558 he chants from: sent to 7533, he
    // turned back over the hole for good.
    static s32 PortalHopX(const NavGraph& nav, s32 px, s32 side, s32 y, bool half);
    // (AE) A fall off the end of a floor (full size) that is made at a run, over the well under it: a well between the end
    // and where it comes down, and a fall short enough to be lived through without the well (one longer kills him once the
    // run has carried him past it: the Barracks' path 7, off 887,720 down to 962,980, 260)
    static bool RunPastWell(const NavGraph& nav, const NavNode& from, const NavNode& to);
    // (AE, saving them, the Brewery) Whether a Mudokon has no walk, drop or lift to Abe's node with the switches as they
    // are (over: as some are to be)
    static bool ShutAway(const NavGraph& nav, const World& world, const Entity& mud, s32 abeNode, const std::map<s32, s32>* over = nullptr);
    // (AE, saving them, leading) Whether "follow me" is due again in a wait: now - last of 250 frames, with last restarted
    // when unset or over 260 old; last is set to now when true (only when canSay)
    static bool LeadTalkDue(s32 now, s32& last, bool canSay = true);
    // (AE, saving them, leading) The first of followers that has stopped following within 200 in x and 30 in y of Abe, on
    // his scale (half), else 0
    static u32 StoppedFollowerBy(const World& world, const std::vector<u32>& followers, s32 abeX, s32 abeY, bool half);
    // (AE, saving them) Whether a Mudokon that follows him is by him (100 in x, 30 in y), on a lift
    static bool LedOnLift(const World& world, s32 abeX, s32 abeY);
    // (AE save_all, the Brewery's path 15, Secret 27) A Slig of the floor he goes along, with where it may stop at each end
    // of its beat to pause and turn: from mLeftSoon/mRightSoon on, and mLeftEnd/mRightEnd at the furthest (its bounds 50
    // in, Slig::Brain_21_Walking, and on to where its walk can stop); its pauses there at least. One not yet seen (its
    // screen not loaded) is where the map starts it, and may stand there for a time before it walks on the way it faces.
    struct FloorSlig final
    {
        SligAt mSlig;
        s32 mLeftEnd = 0;
        s32 mLeftSoon = 0;
        s32 mRightSoon = 0;
        s32 mRightEnd = 0;
        bool mUnseen = false;
    };
    // (how far past its bounds less 50 its walk goes on before it stands: measured on path 15, it turned at 537 and 887 in
    // bounds of 528..900)
    static const s32 kSligStopMin = 25;
    static const s32 kSligStopMax = 45;
    // ... and his way along it: from x to x at that many hundredths of a pixel a frame (a sneak 250, a run 625), after
    // mStart frames, then on where he gets to for mAfter (0 for a shadow, where he is not seen)
    struct FloorLeg final
    {
        s32 mFromX = 0;
        s32 mToX = 0;
        s32 mSpeed100 = 250;
        s32 mStart = 4;
        s32 mAfter = 0;
        // A run: heard by every Slig on his screen as he goes (Abe::Motion_33_RunLoop's kEventSuspiciousNoise, which
        // Slig::Brain_21_Walking turns to). A sneak is heard by none.
        bool mNoisy = false;
    };
    // The frames a floor leg must stay unseen after he gets there: what the task stands there for, when that is longer
    static s32 FloorLegAfter(s32 after, s32 standFrames)
    {
        return std::max(after, standFrames);
    }
    // (a Slig walks 25/9 of a pixel a frame; its turn takes some frames, and it faces the other way from early in it:
    // Slig::VIsFacingMe, from the turn's sixth frame on)
    static const s32 kSligWalk9 = 25;
    static const s32 kSligTurnMin = 6;
    static const s32 kSligTurnMax = 20;
    static const s32 kSligTurnFlip = 4;
    // The first frame from now that one of them may see him on that way, -1 for none: each Slig as the game moves it,
    // every length of each pause from its least up (and of its turn) tried. It sees him when it is on his screen (the
    // camera he is in) facing him (Slig::VIsFacingMe, Brain_15_Idle, Brain_21_Walking).
    static s32 FloorLegSeen(const std::vector<FloorSlig>& sligs, const FloorLeg& leg, const std::function<s32(s32 x)>& camOf);
    // His way from node from onto the foot switch target at node plate and back, by walks and hops, onto no other foot
    // switch, every door open as he comes to it. steps: {x, 0 walk to x / 1 hop from x / 2 on the plate, left}.
    // state: the switches he changes, as they are when he is back.
    static bool PlateTrip(const NavGraph& nav, const World& world, s32 from, s32 plate, const Entity& target, std::map<s32, s32>& state, std::vector<std::array<s32, 3>>& steps);
    // Whether the first `count` edges of a way can be gone now without a drill reaching Abe on any of them: each
    // edge has him in the cell it leaves and the one it leads to for as long as it may take
    // late: frames he is later (or, negative, sooner) than worked out
    // The drill that goes over Abe's head at a cell and is moving or will be, or null
    static const Entity* SweepHigh(const NavGraph& nav, const World& world, s32 node);
    // Where he is a frame of a way: his feet, how tall he is then, and whether he is off the floor
    struct Body final
    {
        s32 mX = 0;
        s32 mY = 0;
        s32 mTall = 0;
        bool mHalf = false;
        // His box about his feet at full scale: how far up, and to the back and the front of the way he goes
        // (and how far down past them: hung from a ledge)
        s32 mUp = 53;
        s32 mDown = 0;
        s32 mBack = 14;
        s32 mFront = 14;
        bool mLeft = false;
        // Off the floor, in the air over it (a hop, a running jump)
        bool mAir = false;
    };
    // Where he is each frame of `count` edges of a way from the edge `first` on (rest: and for a moment where it
    // ends), added to out
    // (ran: the walks run, about 4 frames a cell)
    // (dwell: the frames of that moment where the way ends, if more than the 12 it is otherwise)
    static void Bodies(const NavGraph& nav, const std::vector<s32>& path, std::size_t first, std::size_t count, bool rolled, bool rest, std::vector<Body>& out, bool ran = false, s32 dwell = 0, bool sneaks = false, std::size_t upright = 0);
    // His box as the flying mines are kept clear of
    static BombCycle::Box BombBody(const Body& body);
    // A body on a riding cell made the beast's and his together
    static void Ridden(const NavNode& n, Body& body);
    // A cell no flying mine ever reaches him at: standing, or (duck) only crouched
    static bool BombStop(const NavGraph& nav, const BombCycle& bombs, s32 node, bool& duck);
    // At a run along the first `count` edges of the way, walks (on along the next screen's floor if they end over a
    // screen's edge, and on into a running jump there): true with the jump to make, else the walks to run in roll
    bool RunOn(Bot& bot, const std::vector<s32>& path, std::size_t count, s32 screen, std::size_t& roll, TaskStep& step);
    // A flying mine's track goes over that cell, clear of him only while he is crouched there
    static bool MinesOverhead(Bot& bot, s32 node);
    // Whether the first `count` edges of a way can be gone now without a flying mine meeting him
    // delay: frames he stands where he is first; later: as it will be that many frames from now
    // (ran: the walks of it at a run)
    // (hang: run off into the gap of the first jump of it and hung from its far edge that many frames, then up: HangGap)
    // A mine that a zone of the way sets going (BombCycle::Sleepers) is gone along with from the frame it is.
    // (AE) How long he stands at a lever's pull that the mines must stay clear for (see BombsClear dwell)
    // Whether an edge that led to the cell cur instead of where it goes is learnt as going there (NavGraph::LearnEdge): not a
    // hoist that left him on the floor it starts from, which is a hoist not made (he walked or turned there), not a hoist that
    // goes elsewhere. The Rupture Farms return's path 2: the hoist of 2488,794 up to the lever's ledge, learnt as going to
    // 2538,794 after a press that walked him on; then the Slig lock's swap found no hoist up to the ledge, and he chanted from
    // under it as the called Slig came down onto him, shot 20 times.
    static bool LearnsWhereLed(const NavGraph& nav, const NavEdge& e, s32 cur)
    {
        // (nor a well that left him on the floor he went in from: he did not go through it, a way cut short. The Scrabanian Temple's path 9: the well of 390,1277 to the bells at 290,684,
        // re-pointed to 490,1277 after a go cut short beside it, and then there was no way out known)
        const bool hoist = e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eWell;
        return !(hoist && cur >= 0 && nav.Nodes()[cur].mLine == nav.Nodes()[e.mFrom].mLine);
    }
    static s32 LeverDwell(bool isAe, bool saves, s32 stand, bool downTurns)
    {
        return isAe ? (saves ? std::min(stand, 33) : 0) : std::min(stand, 22) + (downTurns ? 12 : 0);
    }
    // How wide a grow of the mine's box (0..12 px) leaves the pull-up from the ledge node and the climb after it by the hoist-up edge clear (AO, up held through,
    // measured poses), the key pressed `later` frames from the last seen; -1: hit as it is.
    static s32 ChainGap(const NavGraph& nav, const BombCycle& bombs, s32 ledge, s32 edge, bool facingLeft, s32 later);
    // The same for the way down from the ledge node by the hoist-down edge, the landing and the walk off its end (the second edge's from)
    static s32 DescentGap(const NavGraph& nav, const BombCycle& bombs, s32 upper, s32 edge, bool facingLeft, s32 later);
    // AO: whether the way down off a floor may be timed against the mines now: every mine in sight has been watched round its lap (BombCycle::Ready),
    // else its gaps are guesses and the general code that watches them first is the way. Scrabania's path 7 (any): down the hoist at 1414,1758 on a guess, shot on
    // the way back up, the same try 39 times
    static bool DescentTimable(const BombCycle& bombs);
    static bool BombsClear(const NavGraph& nav, const BombCycle& bombs, const std::vector<s32>& path, std::size_t count, bool rolled, s32 delay, s32 later = 0, bool ran = false, s32 hang = -1, s32 dwell = 0, bool crouched = false);
    static bool CrouchedWaits(bool crouched, bool rolled);
    // Of the first `count` edges of a way: a hop or running jump over a gap at his own height with an edge to catch
    // hold of on its far side, after nothing but walks that way (-1: none). He runs off the end of the floor into it
    // and is caught there (as AO's Abe catches an edge he falls past: Scrabania's path 7, "a mine will start coming
    // at you. Start running and jump the gap"; the mine goes over him as he hangs).
    // (hangX: where he hangs, the middle of that edge, as Abe is put there)
    static s32 HangGap(const NavGraph& nav, const std::vector<s32>& path, std::size_t count, s32* hangX = nullptr);
    // The running jump of path[at] taken on into those after it, where a mine is about to come after him: the last
    // edge of them (at, if none)
    static std::size_t ChainJumps(Bot& bot, const std::vector<s32>& path, std::size_t at, Prim& jump, bool hurry = false);
    // rolled: as it goes if the walking of it is rolled, from a crouch
    // dwell: the frames he then stays where the way ends (Bodies)
    // AO, saving them: a hop along a floor over cells of it that a meat saw comes down on or a trap door of ones that take turns
    // opens under, and no other: timed as a drill in a gap is (Bot's EdgeCostFn lets it be)
    static bool AoHopOverSweep(const NavGraph& nav, const NavEdge& hop);
    // Doors of that switch take turns as TrapCycle works out (NavFeature::mCycles): crossed as timed sweeps
    static bool TimedTrapSwitch(const NavGraph& nav, s32 sw);
    // Whether a drill comes up and down in the gap the hop crosses (hungAcross: the hop ends hung from the far ledge)
    static bool DrillInHopGap(const NavGraph& nav, const NavEdge& hop, bool hungAcross);
    // AO, saving them: whether to roll under the drill alone (the first `lead` edges of `count` timed through drills) and stop:
    // the whole stretch is not clear (a hop on by another drill never out of the way at the same time) and the roll alone is
    static bool RollAloneClear(std::size_t count, std::size_t lead, bool wholeClear, bool rollClear);
    // The first `lead` edges of the way, and on along the floor the same way by walks (a roll) until out from under any drill
    // (SweepOver): empty if there is no getting out that way within four cells
    static std::vector<s32> RollOutPast(const NavGraph& nav, const World& world, const std::vector<s32>& path, std::size_t lead);
    // AE, a timed leg: what is held as he lands from a fall so that he walks out of the landing, for the edge the path goes on with
    // (null: it ends with the fall): the way of a walk, else nothing
    static u32 LandWalkBits(const NavEdge* next);
    // (AE, saving them) whether the walk out of a landing at x,y (half scale) goes towards an awake Slog of its floor within ten cells ahead
    // (or stays level with one right at it): there he stands the landing as before. The walk out was made for the trap door over the Fleeches
    // of Secret 13 where what comes after him is behind him; Brewery 14's drop under PullRing#3008: landed at 1287,460, the Slog at 1320.
    static bool SlogAheadOfLandWalk(const std::vector<SlogAt>& slogs, s32 x, s32 y, bool half, bool left);
    // AE: the cell a run into a roll is to have begun by, for a roll that ends at endX going `way` (-1 left, 1 right): 3.5 cells before it
    // (the roll goes five cells and is pressed 1.5 cells before this one)
    static s32 RollBy(s32 endX, s32 way, s32 cell)
    {
        return endX - way * (7 * cell / 2);
    }
    // AE: walked in off the top of a hoist under a drill that goes over his head: the drill reaches the top cell (here) while he walks
    // off it, frames 0 to 9, or the next cell while he stands in it before he is down, frames 9 to 18 (the drill kills within 3 of him,
    // 6 with the frame's slack)
    static bool WalkInGot(const SweepAt& sweep, s32 hereX, s32 nextX, s32 y, s32 tall);
    // AE: the cell of his floor to go on to so that Mudokons waiting on a floor over it, who walk off the end `fall` leaves from, come
    // down after him: the nearest one 36 or more past that end the way they walk (-1: none)
    static s32 FetchStand(const NavGraph& nav, const NavEdge& fall, s32 line, bool half);
    static bool SweepsClear(const NavGraph& nav, const World& world, const std::vector<s32>& path, std::size_t count, s32 late = 0, bool rolled = false, bool ran = false, s32 dwell = 0, std::size_t upright = 0, s32 slack = 9);
    // (AE, saving them: where the way on out of a cover to `far` goes into a roll, the cell it is to begin by; 0: none)
    static s32 ZRollBy(const Bot& bot, const NavGraph& nav, const std::vector<s32>& path, std::size_t far);
    // The same for a roll from a crouch where he is, frame by frame as it was measured: for a row of drills that
    // SweepsClear's margins never find a moment under
    // Whether he can stand up where he crouches at x, y and stay stood for that many frames, clear of drills
    // A thing that falls over and over comes down on him stood at x, y (AE's FallingItem)
    static bool UnderFaller(const World& world, s32 x, s32 y, bool half);
    // One that comes down between x1 and x2 on the floor at y, or none
    static const RockAt* FallerBetween(const World& world, s32 x1, s32 x2, s32 y, bool half);
    // The frames until it lands on the floor at floorY, from where it waits at topY
    static s32 FramesToSmash(const RockAt& r, s32 topY, s32 floorY);
    // A follow me now gets the Mudokon at mudX past the things that fall between it and toX unhurt, if it sets off that many
    // frames after
    static bool FollowMeClear(const World& world, s32 mudX, s32 floorY, s32 toX, bool half, s32 topY, s32 setOffMin, s32 setOffMax);
    // A Mudokon that follows him and has stopped off the lift he waits on, near enough to come on to it: the end of the lift to
    // step to, for it to come on after him (0: none). walksOnCounts: (the Barracks' path 10) one still on the move is not stopped
    static bool StepsToTheLiftsFarEnd(bool isAe, bool saves, bool barracksOrBrewery);
    static s32 OffLiftFarEnd(const Entity& e, const LiftAt& lift, bool walksOnCounts);
    // (AO) A Slig asleep and not taken over on the screen of x,y: a word there wakes it (AO Slig::Brain_Sleeping:
    // kEventSpeaking, anywhere on its screen), and so does a walk near it (kEventNoise): sneak, and say nothing
    static bool AoSleeperOnScreen(const NavGraph& nav, const World& world, s32 x, s32 y);
    static bool StandClear(const World& world, s32 x, s32 y, bool half, s32 frames);
    // (AO, leading them) A fall off a lift's stop: the one following him stays on the lift, which has no floor's end for it to be
    // called down off (the call down), and the lift is left at that stop. The Rupture Farms return's path 7: #3006 led down from the
    // top by the fall off the stop of 694 to the portal's floor of 814: it stood on the lift at 440,694 for good.
    static bool AoLeadFallOffLift(const NavGraph& nav, const NavEdge& e)
    {
        return e.mKind == EdgeKind::eFall && nav.Nodes()[e.mFrom].mLiftStop >= 0 && nav.Nodes()[e.mTo].mLiftStop < 0;
    }
    // The screen to talk to a Mudokon from (at mudNode), minHalfCells..maxHalfCells off on its floor (and altLine) on the given side
    // (0: either): its own if there is a place for it there, else -1 (any screen)
    static s32 TalkCamera(const NavGraph& nav, s32 mudNode, s32 minHalfCells, s32 maxHalfCells, s32 side, s32 altLine);
    // Whether there is a cell to talk from, minHalfCells..maxHalfCells off mudX on its floor (line) on the given side, that
    // he can stand up in (not under a low ceiling), safe, and on the Mudokon's screen (mudCam; < 0: any)
    // (AE, saving them) A cell of the portal's screen (cam) off the portal at `left`,`py` by minOff (scaled) if on its floor, any floor
    static bool DovesSpotAny(const NavGraph& g, const World& w, s32 n, s32 cam, s32 left, s32 py, s32 scale, s32 minOff);
    // (AE, saving them) Crouched at cell `cur` under flying mines at the end of a ledge, whether the edge `off` is a fall from it
    // to a cell no further than a grid step off that a roll over the edge can take, in the time between the mines
    static bool RollsOffUnderMines(const NavGraph& nav, const BombCycle& bombs, s32 cur, const NavEdge& off);
    static bool StandCellBy(const NavGraph& nav, s32 line, s32 mudX, s32 minHalfCells, s32 maxHalfCells, s32 half, s32 side, s32 mudCam);
    // The frames he can stand at the cell from `from` on before a mine meets him, up to `within` (within + 1: none does;
    // 0: one whose way isn't known yet can)
    // (up: how tall he is there, standing or as low as a roll leaves him)
    static s32 MinesClearFor(const NavGraph& nav, const BombCycle& bombs, s32 node, s32 from, s32 within, s32 up = kStandUp);
    // How tall he is to the mines standing, and at most along a roll (crouched as it starts and ends: RollClear)
    static const s32 kStandUp = 53;
    static const s32 kRollUp = 34;
    // The cell run to along the floor from `from`, by cells each clear as he goes by, where he can stand longest once
    // there before a mine meets him, if that is at least `frames` (else -1), and how long (clear)
    // (rolled: that it is rolled to, under where the mines go by too high for that and not for a run)
    // AO: the index in `path` of a hoist up that walks along plain floor its way lead to, grabbed facing that way, its foot
    // four cells or more ahead of abeX (then the walk and a running jump that catches its ledge are one run, no stop under
    // it), else -1
    static s32 RunIntoJump(const NavGraph& nav, const std::vector<s32>& path, s32 abeX, bool half);
    // AO: whether a running jump taken off at `takeoff` on the floor at `y` the way `left` says would go into an open bird
    // portal there (Abe::Motion_34_RunJumpLand and the run's hop: VIntoBirdPortal(3), three cells ahead of the takeoff, and
    // he takes off a cell on from where the hop is pressed at a run)
    // AO: whether Abe stood at x,y is too near a bird portal to chant it open: its doves fly from him there
    // (BirdPortal::IsScaredAway: within 75 of it and 30 of its floor). From the ledge over it he is not: Rupture Farms'
    // path 15, the rock sack's ledge of 8757,694 over the portal of 8761,794 (GetRocksTask::PortalBeforeSack).
    static bool ChantScaresPortal(const NavFeature& portal, s32 x, s32 y);
    // AO: whether a chant now would have a claw (SecurityClaw, World's eSecurityOrb) on his screen zap him while he holds
    // throwables: the zap drops each of them live (Abe::VTakeDamage, eSecurityClaw: thrown about with VTimeToExplodeRandom),
    // and the grenades go off round him. Rupture Farms' path 15: back on the ledge of 8757,694 with grenades from its boom
    // machine, the portal of 8761 below chanted open under the claw of 8544, dead each time.
    static bool ClawScattersThrowables(const World& world, const NavGraph& nav, const AbeState& abe);
    // A flying mine within 100 px of the leg and 150 above or below it: a leg ZCrossing sends direct is cut at its stop and timed step by step then (Scrabanian 6, f=171895)
    static bool MineOnLeg(const std::vector<BombCycle::Seen>& bombs, s32 fromX, s32 toX, s32 y);
    static bool JumpIntoOpenPortal(const World& world, const NavGraph& nav, s32 takeoff, s32 y, bool left, bool half);
    static bool PortalJump(const World& world, const NavGraph& nav, const NavEdge& portalEdge, s32 abeX, bool left, bool half, s32* takeoff);
    static bool OpenPortalWithin(const World& world, const NavGraph& nav, s32 x, s32 y, bool left, bool half, s32 cells);
    // With a mine going round: whether the time a mine leaves him (`clear` frames) has been more than `need`, `kSteadyCalls` times running
    // (`run` counts them). Its stops' waits make that jump about: Scrabania's path 9, 63 frames, then 199 for one frame, then 66.
    static bool IsClearSteadily(s32& run, s32 clear, s32 need);
    static constexpr s32 kSteadyCalls = 3;
    static s32 MineRefuge(const NavGraph& nav, const BombCycle& bombs, s32 from, s32 frames, s32* clear = nullptr, bool* rolled = nullptr);
    // The frames a walk (or run) from one cell to another along its floor takes, about
    static s32 WalkFrames(const NavGraph& nav, s32 from, s32 to, bool run = false);
    // Whether the cells along the floor from one to another are each clear of mines as he goes by, walking or running
    static bool WayClearOfMines(const NavGraph& nav, const BombCycle& bombs, s32 from, s32 to, bool run, s32 up = kStandUp);
    static bool RollClear(const NavGraph& nav, const World& world, const std::vector<s32>& path, std::size_t count);
    // The drill that reaches a cell and runs as things are, or null
    static const Entity* SweepOver(const NavGraph& nav, const World& world, s32 node);
    // A lift ride (a lift edge) whose way goes through where a drill goes along across the shaft between its stops
    static bool LiftThroughSweep(const NavGraph& nav, const NavEdge& ride);
    // The drill that goes across a lift ride's shaft (LiftThroughSweep), or null
    static const NavFeature* LiftSweep(const NavGraph& nav, const NavEdge& ride);
    // Whether a ride from y0 to y1 on the lift at x, begun `late` frames from now (the platform moving 4 a frame two frames
    // after the pull), keeps him and one beside him (within 30) clear of every drill as the world has them
    // A fall from x0,y0 down to x1,y1 (walked off: 3 frames to the edge, then the drop, about 1.8 a frame faster each frame) that
    // goes by no drill on its way down: his box at each frame of it, give or take 6 frames, met by none, late frames on. The
    // Rupture Farms' path 16: the fall 3637,795 -> 3562,1174 goes past the drill of 3571..3595,1084..1107 near its end; leading
    // #9008 down it, he fell into the drill twice.
    static bool FallClear(const World& world, s32 x0, s32 y0, s32 x1, s32 y1, bool half, s32 late);
    static bool RideClear(const World& world, s32 x, s32 y0, s32 y1, bool half, s32 late);
    // The lever or ring that stops a drill for good and can be got to from a cell without passing any drill
    static const Entity* StopFor(Bot& bot, const Entity& drill, s32 from);
    GoToTask(std::string name, std::function<bool(s32 node)> isGoal);
    // The cell at a world position
    static std::unique_ptr<GoToTask> To(Bot& bot, s32 x, s32 y, bool half);
    // Got to the cell, or to the one beside it on its screen for a cell by a screen's edge (NavGraph::AtScreenEdge).
    // regions: the plan's (Domain::mRegions), when the cell is a crossing's end: the one beside it only in the same one
    // from: where he sets off from, if known (AO: whether the cell over a screen's edge is the side he goes to)
    static std::function<bool(s32 node)> CellGoal(const NavGraph& nav, s32 target, const std::vector<s32>* regions = nullptr, s32 from = -1);

    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // AE: the Slig that stands guard (awake, not on a beat) on the floor at y within ten cells of x, or null. It
    // turns where it stands, by a wait the game draws, and shoots what it sees in front of it on its floor; what
    // hangs from the end of its floor it does not see (measured in the Barracks' first path, the guard at 2137,1739:
    // hung at 2087 for 150 frames with it turned his way).
    static const SligAt* Sentry(const World& world, s32 x, s32 y, bool half);
    // It has begun to turn its back to x: from now it looks away for as long as it ever does (there, 9 frames
    // of the turn and 30 at least stood, against the 24 it takes him to pull himself up)
    static bool TurnsFrom(const SligAt& slig, s32 x);
    // (AO, saving them: the side a meat thrown as he is let out comes down on, towards the pack that is up and about on his floor, and the throw: false when there is no
    // pack of two or more or no throw puts meat down that way)
    static bool ArrivalTowardPack(const NavGraph& nav, const World& world, const NavNode& here, bool& left, s32& kind);
    // (AO, saving them: the decisions of a fall off a ledge, of the arrival's throw and of a landing out of a portal on a pack's floor, each one a function of what it
    // was told, for the tests)
    static bool RunsOffTheFall(bool onAlong, bool wallBy, bool pack);
    static bool ArrivalDone(s32 frames, s32 seen, bool after, bool packNear);
    static bool DoneOnLanding(const NavGraph& nav, const World& world, EdgeKind kind, s32 cur, s32 builtTo, bool ae, bool saves);
    // AE, saving them: a wired follower is not taken onto the screen of a sleeping Slig (it runs, and a run is a noise that wakes it)
    static bool WiredFollowerPastASleeper(const World& world, bool saves, s32 camFrom, s32 camTo, const NavGraph& nav);
    static bool StopSlidesIntoWall(const NavGraph& nav, const NavNode& stopAt, bool left);
    // Hung from the ledge at that cell with such a guard on its floor: now is when to pull himself up. The guard
    // has begun to turn its back, and no other Slig comes to where it sees that floor in the frames it takes him
    // to be up and off it (there, the one whose beat on the floor below ends at 1912: it shot him at 2087,1738 as
    // he came up). why: the Slig waited for.
    static bool UpBehind(const NavGraph& nav, const World& world, s32 ledge, const SligAt** why);
    // AE: a Slig that waits for a noise (Brain_33_Paused: no timer, it never turns by itself) stands at motion 0 with its face to the
    // ledge he hangs from: the moment it turns its back never comes, and the hang fails at once (it is not waited for either way: its
    // back turned it is the other Sligs' part, UpBehind's last loop)
    // AE: it has turned away from x and walks to the other end of its beat (not one that comes, nor one still turning)
    static bool WalksAwayFrom(const SligAt& slig, s32 x);
    static bool NeverTurns(const SligAt& guard, s32 ledgeX);
    // What a hang does this frame: wait (the moment is not here, within the frames given it), up (it is), or give up (the wait ran
    // out). Never up in the face of what was waited for: a wait that runs out is a failure, for another moment or another way.
    enum class HangMove : u8
    {
        eWait,
        eUp,
        eGiveUp,
    };
    static HangMove HangMoveFor(bool wait, s32 waits, s32 limit);
    // The frames a hang waits under a Slig that waits for a noise before it is given up (two rounds of a walker's beat), and under any other
    static constexpr s32 kNoiseHangWaitsMax = 600;
    // The frames after a run jump past a Slig that waits for a noise in which its one certain hit is expected
    static constexpr s32 kHitExpectedFrames = 90;
    static constexpr s32 kHangWaitsMax = 3000;
    // Whether a run jump past a Slig that waits for a noise (one hit is certain, it hears the run) may be begun at this health: only a whole one
    static bool WholeForTheHit(s32 healthFp);
    // AE, saving them: a Slig that walks the ledge's floor and has not its back to the ledge for the pull up (UpBehind
    // does not see the ones that walk). why: that Slig.
    static bool PullUpSeen(const NavGraph& nav, const World& world, s32 ledge, const SligAt** why);
    // AO: an edge that ends hung from the ledge of a floor across a gap, caught in a hop or a running jump (its feature an
    // edge's), and pulled up from
    static bool CatchesLedge(const NavGraph& nav, const NavEdge& e);
    // AO: whether a way (edges of nav) has a hop on it that catches the far ledge of a gap: he hangs there, where the retry's delay can be spent out
    // of the Sligs' line (the delay is kept for the cell he stands on where none follows)
    static bool WayHangs(const NavGraph& nav, const std::vector<s32>& path);
    // AO: whether, hung at abeX,abeY from a ledge that a running jump e caught on its way, he lets go: the jump was for the floor under
    // him (a cell of e's landing's floor right under where he hangs). RuptureFarms' return path 7, the way back west from 4361 over the
    // mines to 3612,1275: it caught the ledge's end of 3587,1178 on its way down, he climbed up, and the moving bomb's place shut him in.
    static bool LetsGoAfterJump(const NavGraph& nav, const NavEdge& e, s32 abeX, s32 abeY);
    // AO: a Slig awake on that cell's floor (at its height) and screen: one that sees him come up from hanging there, as a
    // hanging Abe it does not (Slig::VOnSameYLevel). why: that Slig.
    static bool SligOnLedgeScreen(const NavGraph& nav, const World& world, s32 ledge, const SligAt** why);
    // Whether he stays hung from the ledge `top` caught by lastEdge for that Slig (SligOnLedgeScreen): not on a way he runs
    // as chased (SetChased): the Slig a lever makes that he runs ahead of to chant at as it comes
    static bool HangsForLedgeSlig(const NavGraph& nav, const World& world, s32 top, s32 lastEdge, bool chased, const SligAt** why);
    // AO, saving them: hung after a hop or a running jump, stays hung until the pull up and the run on are out of every Slig's line
    // (BeatWayTask::PullUpWindowOpen), not on a way he runs as chased: the Slig a lever makes comes to him to be chanted at
    static bool HangsForPullUpWindow(const NavGraph& nav, const World& world, s32 top, s32 lastEdge, bool chased);
    // AO: a hop or a running jump over a gap that lands him stood on the floor of a Slig awake that faces the landing, or asleep near
    // enough to wake at it (its mWake), where a jump from the same floor catches the ledge of that cell instead
    static bool LandsBySligWithCatch(const NavGraph& nav, const World& world, const NavEdge& e);
    // AO: whether a running jump that catches a rim is worth taking: only where the plain jump to the same cell lands by a Slig
    // (LandsBySligWithCatch); with none watching the landing the way is the plain one. True for any other edge.
    static bool CatchingRunJumpWanted(const NavGraph& nav, const World& world, const NavEdge& e);
    // Whether one of these Sligs, awake on the screen of `at` and at its level, sees him chant there
    static bool ChantSeenBy(const NavGraph& nav, const std::vector<SligAt>& sligs, const NavNode& at);
    // (AO) Whether a Slig awake and not taken over, of the level of `at` and on its screen, listens to a noise (SligAt::mListening)
    static bool ListeningSligOnLevel(const NavGraph& nav, const std::vector<SligAt>& sligs, const NavNode& at);
    static constexpr s32 kListenWaitMax = 600;
    // A crossing through the bird portal `edge`: done at a cell of `goal`, or, where the plan's next crossing `next` starts on the floor
    // the portal's landing is on, at a cell of that floor it starts from or from which another edge goes where it goes. The portal lets
    // him out where it does, not at a cell, and the walk to the landing cell and on is time stood in the open: the Stock Yards' path 1,
    // Secret B, out at 4436,1278 for 4386 (the next crossing the running jump from 4386 to 4536, the hop from 4436 there too) with the
    // Slig of 4711 facing him, shot as he walked back. (Not any cell of that floor: done where it let him out, the plans from there
    // went other ways, and the Stock Yards' path 2 lost #9006.)
    // Whether an awake Slig of his scale is level with him on his screen: it shoots him where he stands
    static bool SligHasHimInLine(const NavGraph& nav, const World& world, s32 x, s32 y, bool half);
    // Whether the fall `e` lands in the line of an awake Slig (SligHasHimInLine at its landing)
    static bool FallLandsInLine(const NavGraph& nav, const World& world, const NavEdge& e);
    // watched: an awake Slig is on the landing's screen (the Stock Yards' path 3, three, chasers a zone of the landing lets out among
    // them): done at once, at any cell within three of the landing on its floor, whatever the next step is, as he walks back from where it
    // let him out to the landing cell and the chasers drop onto his floor.
    // Whether an awake Slig of the landing's screen is one that looks at the landing: a shooter of the background, or one on the landing's floor (its y
    // within 30 px, 15 in the half-size scale's own px) of the landing's
    static bool SligWatchesLanding(bool zShoot, s32 sligY, s32 landY, bool landHalf)
    {
        return zShoot || std::abs(sligY - landY) * (landHalf ? 2 : 1) <= 30;
    }
    static std::function<bool(s32 node)> PortalLandingGoal(const NavGraph& nav, s32 edge, s32 next, std::function<bool(s32 node)> goal, bool watched = false);
    // AE, saving them, FeeCo: wait before the step out of a shadow to a hoist because of this Slig (topSlig: of the floor it comes up on)
    static bool HoistSortieWaits(const SligAt& slig, bool topSlig, bool hoistTopHidden, s32 hoistTopX, s32 hereX);
    // AE, saving them: out of cover at hereX to the next cover at coverX behind a Slig's back, by its own timer (see Tasks.cpp)
    static bool OutBehindItsBack(const SligAt& slig, s32 hereX, s32 coverX, s32 need, bool heard = false);
    static bool ComesBackBefore(const SligAt& slig, s32 x, s32 camX1, s32 camX2, s32 need);
    // (AO) whether to wait under a hoist for the back of a Slig of the floor he stands on (topSlig false) or of the one above, at x
    static bool ClimbSortieWaits(const SligAt& slig, bool topSlig, s32 x);
    // A Slig's beat goes over x: it turns 14 short of each end (ZCrossing::kTurnShort), so it walks by there and is seen to be at x on its way
    static bool BeatCrossesFoot(s32 beatMin, s32 beatMax, s32 x)
    {
        return beatMax > beatMin && x > beatMin + 14 && x < beatMax - 14;
    }
    static constexpr s32 kClimbHereBack = 20;
    static constexpr s32 kClimbTopBack = 60;
    static constexpr s32 kClimbSligWaitMax = 600;
    // AE, saving them: the frames a leap out of a cover to a landing in the open takes on from the landing to the next cover: the
    // turn if the way on faces the other way and the walk over the open edges to that cover (0 for a landing in a cover)
    // (AE, saving them) whether a lead out of a cover waits instead of going at the best frame, where some of the Sligs would still see it: with one following, up to 1,500 waits
    static bool LeadWaitsAtBest(bool follower, s32 spotters, s32 waited)
    {
        return follower && spotters > 0 && waited < 1500;
    }
    // (AE, saving them) the arm of a word or a slap reaches 26 px on the side he faces (13 the other way), more than his box at rest: whether that box is not wholly in one cover at x,y
    static bool LeadHoldKeeps(bool owned, s32 holdSince, bool settled);
    static bool LeadWordDue(s32 now, s32 holdSince, s32 wordAt);
    static bool StepStaysInCover(const NavGraph& nav, s32 toX, s32 toY, s32 fromX, s32 fromY);
    static bool LeadRunStop(const NavGraph& nav, s32 x, s32 y, s32 dist);
    static bool SpeechShows(const NavGraph& nav, s32 x, s32 y, bool facingLeft);
    // (AE, the Barracks, leading) the frames of a walk and of the short run over dist px to the next cover, and which of them a window of that
    // many certain frames lets go: 0 none, 1 the walk, 2 the run (-1 for a gait that cannot be had)
    static s32 LeadWalkFrames(s32 dist);
    static s32 LeadRunFrames(s32 dist);
    static s32 LeadChoose(s32 certain, s32 runFrames, s32 walkFrames);
    // (the frames a leg is shorter than the window by: the window is certain already (least stands seen, 1.5 px a frame at the most); measured windows are 12 wide, aimed 6 in)
    static constexpr s32 kLeadMargin = 5;
    static constexpr s32 kLeadLaps = 4;
    static s32 OpenChainAfterLeap(const NavGraph& nav, const std::vector<s32>& path, std::size_t lead);
    // The wait for the Sligs of a ledge to turn away goes on for 1500 frames at most, then he goes up
    static bool LedgeWaitOn(s32 waits, bool go, s32 comes)
    {
        return waits < 1500 && (!go || comes < 60);
    }
    // AE, saving them all: whether every Slig that turns where it stands by its timer has its back to him for as long as each
    // step of the way from cur sees him (what the long comment at its definition says). why: the Slig that does not
    static bool TimedSligsClear(const World& world, const NavGraph& nav, s32 cur, const std::vector<s32>& path, std::string& why);
    // (AO) The step of path (edges from the cell cur) that goes onto the screen of Slig spawners a claw's alarm lets out with
    // that alarm on now (Domain::AlarmLetsOut), along a floor from cur; -1 when none. frames: the alarm's length, when given.
    // What the Scrab's run covers while he stands in a landing: its 14 run frames are 100 px (Scrab.cpp's table), the landing is stood in 18 frames
    // (measured), and it has him within a box's reach (37) of where it is
    static constexpr s32 kScrabRunPx = 100;
    static constexpr s32 kScrabRunFrames = 14;
    static constexpr s32 kLandStandFrames = 18;
    static constexpr s32 kScrabBoxReach = 37;
    static constexpr s32 kLandRunReach = kLandStandFrames * kScrabRunPx / kScrabRunFrames + kScrabBoxReach;
    static bool HoldsRunThroughLanding(EdgeKind kind, s32 gap);
    static u32 LandRunAfter(const NavGraph& nav, const World& world, const std::vector<s32>& path);
    static s32 AlarmEntry(const NavGraph& nav, const World& world, s32 cur, const std::vector<s32>& path, s32* frames = nullptr);
    // AE, saving them: the frames from the cell path[first] starts at that he is in the open: up to the first shadow or well, or
    // (oneFloor) the first step that takes him off that floor, counted as TimedSligsClear counts the steps. windows, when given,
    // gets the floor and the frames of each stretch of them seen from.
    struct SeenWindow
    {
        s32 mY;
        s32 mFrom;
        s32 mTo;
    };
    static s32 FramesSeenFrom(const NavGraph& nav, const std::vector<s32>& path, std::size_t first, bool half, bool oneFloor, std::vector<SeenWindow>* windows = nullptr);
    // AE, saving them: the drop onto a Slig's floor is made when it is behind his way on from the landing, walking away from him
    static bool SligBehindWayOn(const SligAt& slig, s32 landX, bool goesLeft);
    // The quiet a drop onto a Slig's floor asks for, for a way on that is seen for that many frames: the way's own, and 10, 120 at most
    static s32 HopQuietAsked(s32 seen)
    {
        return std::min(120, seen + 10);
    }
    // The waits for a drop onto a Slig's floor are 600 frames at most: then it is made blind, but not with Mudokons to save: the step fails
    // (with Mudokons to save it goes on for 600 more, for the moment HopLateGo gives, and only then does the step fail)
    static bool HopWaitFails(bool saves, bool waits, s32 waited)
    {
        return saves && waits && waited >= 1200;
    }
    // After the first 600 waits, with Mudokons to save: the drop is made when every Slig of the landing's floor is clear of it (off its
    // screen and facing away, or behind his way on) and that has just begun, or has held for 600 steps. Never part way through a stand.
    static bool HopLateGo(bool clear, s32 clearFor)
    {
        return clear && (clearFor <= 1 || clearFor >= 600);
    }
    // Whether a Slig of the landing's floor is clear of the landing: off its screen and facing away from it, or behind his way on
    static bool SligClearOfLanding(const SligAt& slig, bool onLandingScreen, s32 landX, bool goesLeft)
    {
        return onLandingScreen ? SligBehindWayOn(slig, landX, goesLeft) : slig.mFacingLeft != (slig.mX > landX);
    }
    // AE, saving them: the OWNER of an errand across floor a Slig walks (OpenPiece.hpp, research/ae_mines5_plan.md section 7). From the key
    // press of the first edge of path to the next safe place (a shadow, a well, the floor changing, or the car he boards: kBoardCar more)
    // he is in the open; the piece may begin only when no Slig of that floor can be on its screen in that many frames and 10, and no moving
    // beam is on him in any of them. mFrames: the open frames; mCertain: the least frames before a Slig can; mBeam: the beam clears it.
    struct OpenVerdict
    {
        bool mGo = true;
        s32 mFrames = 0;
        s32 mCertain = 0;
        bool mBeam = true;
        // The piece ends in a mine car he boards (he is safe in it)
        bool mCar = false;
        // The most frames a Slig of that floor can ever be certain away for (OpenPiece::MostCertain, least over them: kForever for none)
        s32 mMost = OpenPiece::kForever;
        // No certain window can ever come: a Slig of the floor is always back on the screen sooner than the piece is long (MostCertain), or a unit
        // of it is longer than the beam is ever away from its place (mBeamNever). The piece is then not owned by OpenPiece (see OpenOwns).
        bool mNever = false;
        bool mBeamNever = false;
    };
    static OpenVerdict OpenPieceGo(const Bot& bot, const std::vector<s32>& path);
    // Whether OpenPiece owns the piece of path (the three callers): not when no certain window can ever come (v.mNever), nor when the first edge is
    // marked (Bot::MarkNoWindow): then the older rule of the step decides, logged once. A unit that the beam never lets go (v.mBeamNever) on an
    // edge not marked yet fails the step with kNoWindow and marks it (fail is set, and false returned).
    bool OpenOwns(Bot& bot, const std::vector<s32>& path, const OpenVerdict& v, const char* what, TaskStep& fail);
    // The frames of one edge of an open piece
    static s32 OpenEdgeFrames(const NavGraph& nav, const NavEdge& e);
    // AE, saving them: whether a Slig on the floor of the next hoist up lets him come up to its ledge at x (it walks away for long
    // enough). A Slig that turns where it stands by its timer has no beat to walk, and is TimedSligsClear's, not this one's: true.
    static bool NextHoistSligClear(const SligAt& slig, s32 x);
    // From that cell, with such a guard between him and a hoist three cells on that faces him: where the running
    // jump that catches the hoist takes off (0: no such jump). Measured in the Barracks' first path, from a stand
    // at 2087,1739 behind the guard at 2137: the run is one he can jump from two cells on (off at 2137, the hop
    // held from the start), and the jump catches the hoist in the very next cell: hung from 2162,1660 eleven
    // frames after the run began, where walking there and jumping up at it takes some forty with it a cell off.
    // The walkthrough's "hoist up and quickly run and jump up to the next ledge above him".
    // hurry: off the floor of a Slig that has woken, where one further on than the hoist counts too
    static s32 JumpUpPastGuard(const NavGraph& nav, const World& world, s32 cell, const NavEdge& hoistUp, bool hurry = false);
    // The frames from hung to up (24) and to off its floor by a running jump (12), and some over
    static const s32 kUpAndOff = 60;
    // Never faster than this (Mudokons in tow don't stop at wheels when they have to run to keep up)
    // Crouched on purpose for a drill that goes over his head, till the way under it is clear
    bool Ducked() const
    {
        return mSweepDuck;
    }
    // (AE, saving them: crouched in a cover on purpose, timing the Sligs of the background, ZStance: whoever runs this
    // walk leaves Abe down. Bonewerkz' Secret 22: crouched at 637,360 for the walk to the Mudokon of 562, stood up by the
    // rescue and down again for 9,000 frames.)
    bool ZDown() const
    {
        return mZStanceEdge >= 0 && !mZStanceUp;
    }
    // Crouched by a UXB on the way: whoever runs this walk leaves Abe down
    bool Disarming() const
    {
        return mDisarm != nullptr;
    }
    void SetTopGait(Gait gait)
    {
        mTopGait = gait;
    }
    // Run whatever is about: for getting away from what has already seen or heard him
    // Seen, every step of it is sneaked: for a wait with Fleeches about that have taken no notice of him
    void SetQuiet(bool quiet)
    {
        mQuiet = quiet;
    }
    // (AO, saving them) Settled at that cell now: whether that is the sixth return to the cell he was at before the last one, over
    // and over (A, B, A, B, A, B, A). The Stock Yards' path 6 and Rupture Farms' path 18 went back and forth for 12,000 frames
    // a time with no word in the log, until the 400 steps were up.
    bool TurnedBack(s32 node);
    s32 TurnBacks() const
    {
        return mTurnBacks;
    }
    s32 TurnCell() const
    {
        return mTurnCell;
    }
    s32 TurnPrev() const
    {
        return mTurnPrev;
    }
    static const s32 kTurnBacksMax = 6;
    // (AO, saving them) Leading, at the cell of a lift's stop with the lift to be ridden: whether to wait first, for a Mudokon seen
    // following within 200 px on his level that is not on the platform yet (the lift is ridden from the middle of it: only
    // with them on it). Rupture Farms' path 15, #5004 and #4002 stopped at 9656, off the platform of 9670..9744, as he rode.
    static bool LeadLiftWaits(const NavGraph& nav, const World& world, const AbeState& abe, s32 cur);
    // (calls, each two frames)
    static const s32 kLeadLiftWaitMax = 150;
    // Frames he spends where he is before the leap out of a cover that is timed by the Sligs in the background
    void SetZHold(s32 frames)
    {
        mZHold = frames;
    }
    // A gate on the way shut by a lever he can get to: the lever is pulled (Work together's ways, which go through a
    // pen whose lever opens one gate as it shuts the other)
    void SetPullGates(bool pull)
    {
        mPullGates = pull;
    }
    // Leading: the ones following told to wait while he goes past a thing that falls over and over on his own, to be told
    // to follow again from there (AE saving them)
    bool FallerLeading() const
    {
        return mFallerLead != 0 || mBgSplit != 0;
    }
    // Leading: the ones following told to wait under Sligs in the background while he crosses alone (the Brewery)
    bool BgSplitting() const
    {
        return mBgSplit != 0;
    }
    // (AE, saving them, the Barracks: 2 while he is off bringing a lift for the ones he leads, see mLiftStage)
    s32 LiftStage() const
    {
        return mLiftStage;
    }
    // Leading: the ones following split up at a fast drill, to be led under it one at a time (AE saving them, FeeCo):
    // whoever of them follows from there is led on
    bool DrillSplitting() const
    {
        return mDrillSplit != 0;
    }
    // The frames he stays at the goal once there, kept clear of drills with the way (DisarmTask: crouched by a UXB
    // and up again)
    void SetDwell(s32 frames)
    {
        mDwell = frames;
    }
    // The frames he stands at the goal once there, doing what he came for (a lever's pull), that an AO Slig walking off
    // ahead of him has to leave him before it turns (WalkStep's "behind its back")
    void SetStand(s32 frames)
    {
        mStand = frames;
    }
    // Crouched where the way ends (a roll's end), he stays down: what comes next is done crouched
    void SetStayDown()
    {
        mStayDown = true;
    }
    // AO, saving them: hung at this node he is done, whatever the holds for a hang (a greeting follows that times the climb itself)
    void ErrandHang(s32 node)
    {
        mErrandHang = node;
    }
    void SetHurry(bool hurry)
    {
        mHurry = hurry;
    }
    // AO: a take-over from a rim he hangs under (DomainStep::mWindow): hung there until the Slig `target` is on the screen and none of
    // `level` is, for the whole chant (BeatWayTask::WindowOpen), up only then
    void SetWindow(u32 target, std::vector<u32> level)
    {
        mWindowTarget = target;
        mWindowLevel = std::move(level);
    }
    // The plan's first thing is what this task is the end of (a lever pulled, gone through at once): the walk out of a landing is
    // for the one after it
    void SetPlanSecond()
    {
        mPlanSecond = true;
    }
    // As if chased all the way: at a run, and into the running jumps, rolls and drops from the run with no stop
    void SetChased(bool chased)
    {
        mChased = chased;
    }
    // AE: in a hurry, a roll that ends at the edge of a drop goes on off it with no stop, as AO's does (TimedDoorTask: the
    // way off a drill's floor after a ring's trap door, timed against what waits below)
    void SetRollOff()
    {
        mRollOff = true;
    }
    // Over the floors of Scrabs too, the way being by them or none (Bot::EdgeCostFn's pastScrabs)
    void SetPastScrabs(bool past)
    {
        mPastScrabs = past;
    }
    // The way down onto a floor Sligs walk is timed by whoever runs this walk, by their beats: none of its own waits
    // for them (SligLockTask, down behind the Slig it is to be seen by)
    void SetDropTimed()
    {
        mDropTimed = true;
    }
    // With Mudokons in tow: by a way they can come along (they walk and drop off ledges, nothing else), never
    // far ahead of them, never faster than a walk
    // Cells his way keeps out of, whatever the costs say
    void SetRefuse(std::function<bool(s32)> refuse)
    {
        mRefuse = std::move(refuse);
    }
    void SetLeading(bool leading)
    {
        mLeading = leading;
        if (leading)
        {
            mTopGait = Gait::eWalk;
        }
    }

private:
    // AE, saving them: crouched at the start of a row of drills along the floor (the cells of `path` on, at a roll),
    // the next roll to make, a cell or more on to one where he can stay crouched till the next, or a frame's wait.
    // False when the drills leave no way through in the frames looked at and where he is won't stay clear.
    bool LaneHop(Bot& bot, const std::vector<s32>& path, TaskStep& step);

    // What GoToTask::Next has found by the time it comes to the step along the edge in hand
    struct Way final
    {
        const AbeState& mAbe;
        NavGraph& mNav;
        s32 mCur;
        std::vector<s32>& mPath;
        bool mAtGoal;
        bool mLed;
        bool mZOther;
        std::size_t mSweepStop;
        bool mSweepWalk;
        std::size_t mSweepRoll;
        bool mWasDucked;
        const NavEdge& mFirst;
        bool mOverGap;
    };

    // What the rules of Next hand on to each other: filled in the order of the rules, read only by the rules behind the one that fills it
    struct Going final
    {
        Bot& mBot;
        const std::string& mLastFailed;
        s32 mCur = -1;   // filled by FindWhereHeIs
        std::vector<s32> mPath;   // filled by FindTheWayTheFollowersCanTake
        bool mAtGoal = false;   // filled by FindTheWayTheFollowersCanTake
        bool mLed = false;   // filled by FindTheWayTheFollowersCanTake
        bool mZOther = false;   // filled by AvoidLeapsThatGotHimShot
        NavGraph::EdgeCost mGoCost;   // filled by FindTheWayToTheGoal
        bool mWindowOwnsCrossing = false;   // filled by StayInCoverWhileTheHoldLasts
        bool mStepInCover = false;   // filled by FindIfTheStepStaysInOneCover
        std::size_t mSweepStop = 0;   // filled by WorkOutHowFarPastTheDrills
        bool mSweepWalk = false;   // filled by WorkOutHowFarPastTheDrills
        std::size_t mSweepRoll = 0;   // filled by WorkOutHowFarPastTheDrills
        bool mWasDucked = false;   // filled by WorkOutHowFarPastTheDrills
        bool mRollingOn = false;   // filled by WorkOutHowFarPastTheDrills
        bool mHoistRun = false;   // filled by TimeTheStepForFlyingMines
        const NavEdge* mFirst = nullptr;   // filled by TakeTheFirstEdgeOfTheWay
        bool mOverGap = false;   // filled by WaitForTheScrabUnderTheLedge
        std::optional<Way> mWay;   // filled by GatherWhatTheStepIsWorkedOutFrom
    };

    // One rule of Next: gives a step, or nothing, and then the next rule looks
    struct Rule final
    {
        const char* mName;
        std::optional<TaskStep> (GoToTask::*mAsk)(Going&);
    };
    static const Rule kRules[];

    // rules: Next (written by cut_next.py from cut_next_table.py)
    // KeepGoingWithWhatWasBegun: What an earlier step began goes on first, before anything looks at the world.
    // He began a climb down off a ledge and its floor in one go: keep the down button held until he is on the floor
    // below.
    std::optional<TaskStep> KeepClimbingDown(Going& going);
    // He began a climb up two ledges in one go: keep the up button held until he hangs from the upper ledge.
    std::optional<TaskStep> KeepClimbingUp(Going& going);
    // AO: the walk ran on into the jump through the portal, so this step is over: the portal is the next step.
    std::optional<TaskStep> FinishAfterRunningOnToThePortal(Going& going);
    // AO: the doves of a bird portal on the way are gone: walk off its screen and back before going on.
    std::optional<TaskStep> LeaveTheBirdPortalScreenFirst(Going& going);
    // AO: let out of a bird portal onto Paramites that team up: throw a piece of meat down for them before going on.
    std::optional<TaskStep> ThrowMeatForTheParamites(Going& going);
    // AE: stay on the lift's rope, short of a drill across the shaft, until the drill has passed.
    std::optional<TaskStep> HoldTheLiftBeforeTheDrill(Going& going);
    // AE: he has run off the floor a teleporter let him out on: that step is over, he does not go back to the
    // landing.
    std::optional<TaskStep> FinishWhenTheRunOffTheTeleporterIsDone(Going& going);
    // AE: let out of a teleporter where the way on is off its screen: run off the end of that floor as he lands.
    std::optional<TaskStep> RunOffTheTeleporterFloorAtOnce(Going& going);
    // AO: landed from a jump on the beast with more screen to ride: carry on at a run, do not slide to a stop.
    std::optional<TaskStep> KeepRunningAfterTheRiddenJump(Going& going);
    // AE: remember since when the Slig that can hear him has faced the way it faces (gives no step).
    std::optional<TaskStep> NoteWhichWayTheListeningSligFaces(Going& going);
    // A Slig was sent to a flying mine: its next step.
    std::optional<TaskStep> ContinueTakingTheSligToTheFlyingMine(Going& going);
    // A mine on the floor (UXB) is being turned off: the next step of that.
    std::optional<TaskStep> ContinueTurningTheMineOff(Going& going);
    // He is on his way back into the shadow: the next step of that.
    std::optional<TaskStep> ContinueBackIntoTheShadow(Going& going);
    // Standing in a shadow: remember that cell as a safe one to go back to (gives no step).
    std::optional<TaskStep> RememberTheShadowAsSafe(Going& going);
    // A lift is being called: the next step of that.
    std::optional<TaskStep> ContinueCallingTheLift(Going& going);
    // The lever that stops the drill in the way is being pulled: the next step of that.
    std::optional<TaskStep> ContinuePullingTheLeverThatStopsTheDrill(Going& going);
    // GiveUpOnWalksThatGoNowhere: Steps are counted: a walk that goes nowhere is given up, a try after a death waits.
    // A walk of more than 400 steps is given up.
    std::optional<TaskStep> GiveUpAfter400Steps(Going& going);
    // AO: he keeps turning back between the same two cells: the way is given up after a few turns.
    std::optional<TaskStep> GiveUpWhenTurningBackAndForth(Going& going);
    // A try after a death waits a little first: most of what kills is on a timer or a patrol.
    std::optional<TaskStep> WaitABitAfterADeath(Going& going);
    // HangingFromALedge: Hanging from a ledge.
    // Hanging from a ledge: when to pull up or let go (still one long rule).
    std::optional<TaskStep> DecideWhenToPullUpOrLetGo(Going& going);
    // RidingALift: On a lift.
    // On a lift that is between two stops (a ride cut short): wait while it glides on to the next one.
    std::optional<TaskStep> LetTheLiftGlideOnToTheNextStop(Going& going);
    // WhereHeIs: Where he is, and what the last edge did.
    // Finds the map cell he stands on (gives no step).
    std::optional<TaskStep> FindWhereHeIs(Going& going);
    // He got off a ridden lift on its platform: the way from there is worked on foot, and he gets on again where it
    // stops.
    std::optional<TaskStep> GetBackOnTheLiftHeLeft(Going& going);
    // He stands on no cell of the map: stand up from a crouch, or step onto the next cell.
    std::optional<TaskStep> GetOntoAKnownCell(Going& going);
    // Let down beside a shadow on a Slig's floor: sneak into the shadow before anything else.
    std::optional<TaskStep> SneakIntoTheShadowBesideTheLanding(Going& going);
    // What the last edge did: he waited in a door, went nowhere (the edge is banned), got meat, or where it led
    // (learned).
    std::optional<TaskStep> JudgeWhatTheLastEdgeDid(Going& going);
    // LeadingMudokons: Leading Mudokons: waiting for them, calling them, keeping them out of harm.
    // AO: a follower above him can step off its ledge: stop waiting, it is called down instead.
    std::optional<TaskStep> StopWaitingWhenAFollowerAboveCanStepOff(Going& going);
    // Leading: move on from under the drop and wait for the followers to come down and catch up.
    std::optional<TaskStep> WaitBelowTheDropForFollowers(Going& going);
    // Leading: a follower close by on his floor has stopped following: tell it to follow again before going on.
    std::optional<TaskStep> TellAFollowerWhoStoppedToFollowAgain(Going& going);
    // AE: followers wait before a lift that is away, he brings the lift, then calls them on to it.
    std::optional<TaskStep> BringTheLiftToTheFollowers(Going& going);
    // Leading: finds the way the followers can go by (fills the path, whether he is at the goal, whether he leads).
    std::optional<TaskStep> FindTheWayTheFollowersCanTake(Going& going);
    // AO: a follower stops at the end of its floor after he went down: from below he calls it down.
    std::optional<TaskStep> CallAFollowerDownFromAbove(Going& going);
    // Leading and no way the followers can take just now: wait for a while (or send the lift away, or wait for the
    // doves).
    std::optional<TaskStep> WaitWhenTheFollowersHaveNoWay(Going& going);
    // AE: past a thing that falls over and over: followers wait short of it, he passes, then calls them just after it
    // lands.
    std::optional<TaskStep> GetPastFallingThingsBeforeTheFollowers(Going& going);
    // AE: out of cover into the open under Slig(s) in the background: followers wait, he crosses alone, then calls
    // them over.
    std::optional<TaskStep> LeaveFollowersBehindBeforeBackgroundSligs(Going& going);
    // AE: two or more following with a fast drill ahead: split them up before the drill.
    std::optional<TaskStep> SplitUpFollowersBeforeAFastDrill(Going& going);
    // AE: a slam door keeps a follower from him: press the foot switch that works it, come back, call the follower.
    std::optional<TaskStep> PressTheFootSwitchForAFollowerShutAway(Going& going);
    // AE: keep the foot switch of a slam door pressed while the followers come through.
    std::optional<TaskStep> KeepTheSlamDoorOpenForTheFollowers(Going& going);
    // Leading onto a lift: wait until the followers stand on it.
    std::optional<TaskStep> WaitForTheFollowersToStandOnTheLift(Going& going);
    // FindingTheWay: The way to the goal, and the rules that look at it before it is walked.
    // Looks for a way without the leaps out of a cover that got him shot, if it is not much longer (fills the way).
    std::optional<TaskStep> AvoidLeapsThatGotHimShot(Going& going);
    // The way down lands in front of a Slig that faces it: wait where he is until the Slig has turned or gone.
    std::optional<TaskStep> WaitForASligToTurnAwayFromTheLanding(Going& going);
    // AO: in a shadow on the floor of a Slig on its beat: leave it only while the Slig walks away with room enough.
    std::optional<TaskStep> LeaveTheShadowWhenTheSligWalksAway(Going& going);
    // Finds the way to the goal; with none: a lift comes, a lift is called, a gate is pulled, or the step fails.
    std::optional<TaskStep> FindTheWayToTheGoal(Going& going);
    // AO: a fall onto a floor where a Slog is awake is not made now: wait, up to a limit.
    std::optional<TaskStep> WaitForASlogAtTheLanding(Going& going);
    // AO: Sligs in the background shoot into the floor: wait at rest until none can see the next stretch, then go it
    // whole.
    std::optional<TaskStep> CrossBackgroundSligsFromStopToStop(Going& going);
    // AE: the way keeps changing as he walks it: from the fourth turn back on, the way on does not walk back.
    std::optional<TaskStep> StopWalkingBackAndForthAlongAFloor(Going& going);
    // Leading and a mine (UXB) to hop: the followers cannot hop, so turn it off first.
    std::optional<TaskStep> TurnOffAMineTheFollowersCannotHop(Going& going);
    // Leading: wait for the followers behind him before the next step.
    std::optional<TaskStep> WaitForTheFollowersToCatchUp(Going& going);
    // AE: do not drop onto a floor beside a Greeter: wait up there until it is off the landing.
    std::optional<TaskStep> WaitForAGreeterToLeaveTheLanding(Going& going);
    // AE: along a Greeter's floor to the hoist past it: walk onto its screen and stop, to see it first.
    std::optional<TaskStep> WalkOntoAGreetersScreenAndStop(Going& going);
    // AE, leading: a run leg once begun is run to its end; a used-up go-ahead is cleared.
    std::optional<TaskStep> FinishTheRunLegWithFollowers(Going& going);
    // A hold in cover goes on while he is not settled (a bullet hurt him there).
    std::optional<TaskStep> StayInCoverWhileTheHoldLasts(Going& going);
    // Finds whether the next step stays inside one cover: a walk inside a cover is free (gives no step).
    std::optional<TaskStep> FindIfTheStepStaysInOneCover(Going& going);
    // AE, leading: not out of cover into the open while a Slig in the background will face him there.
    std::optional<TaskStep> LeadOutOfCoverOnlyWhenTheBackgroundSligLooksAway(Going& going);
    // Out of cover under Sligs in the background: the crossing is timed so that none sees him.
    std::optional<TaskStep> CrossOpenGroundWatchedByBackgroundSligs(Going& going);
    // ArrivingAtTheGoal: At the goal, or about to stand up from a crouch.
    // At the goal, crouched under a flying mine's track: stay down.
    std::optional<TaskStep> StayCrouchedUnderAFlyingMinesTrack(Going& going);
    // Crouched after a roll: stand up, unless there is more to roll or no room to stand.
    std::optional<TaskStep> StandUpAfterARoll(Going& going);
    // At the goal: the step is done.
    std::optional<TaskStep> FinishAtTheGoal(Going& going);
    // A Slig is awake on the floor the way leads along and a drill over it can be dropped: do that first.
    std::optional<TaskStep> DropADrillOnTheSligFirst(Going& going);
    // DrillsThatSweep: Drills that sweep the cells ahead.
    // A drill sweeps the cells ahead: works out how far to go before it and whether to roll on (fills the sweep
    // values).
    std::optional<TaskStep> WorkOutHowFarPastTheDrills(Going& going);
    // A drill sweeps cells ahead: go up to the last cell it does not reach, then on when all the way through fits in
    // before it is back.
    std::optional<TaskStep> GoPastTheSweepingDrills(Going& going);
    // DangersOnTheStep: What can hurt him on the step: Sligs, mines, falling things, swinging things.
    // AE: a hop onto a floor where a Slig is awake: wait for quiet to follow it.
    std::optional<TaskStep> HopOntoAFloorASligWalks(Going& going);
    // Under flying mines: the step is timed by what the mines do.
    std::optional<TaskStep> TimeTheStepForFlyingMines(Going& going);
    // Takes the first edge of the way as the one to walk now (fills the first edge).
    std::optional<TaskStep> TakeTheFirstEdgeOfTheWay(Going& going);
    std::optional<TaskStep> WhenToGo(Going& going);
    // AE: not onto the screen of a sleeping Slig with a wired follower: wired, it runs, and the noise wakes the Slig.
    std::optional<TaskStep> KeepAWiredFollowerAwayFromASleepingSlig(Going& going);
    // AE: hidden, where he can only roll: roll two cells just after the Slig has turned its back.
    std::optional<TaskStep> RollOnlyAfterTheListeningSligHasTurnedItsBack(Going& going);
    // Writes down in the log where a Scrab that is after him is (gives no step).
    std::optional<TaskStep> SayWhereTheScrabAfterHimIs(Going& going);
    // A hop that ends hanging from a ledge with a Scrab loose just under it: not while the Scrab is by that ledge.
    std::optional<TaskStep> WaitForTheScrabUnderTheLedge(Going& going);
    // The roll or run that was worked out before.
    std::optional<TaskStep> RollOrRunAsWorkedOut(Going& going);
    // AO: over a foot switch whose rock falls on the way on: go to the cell past the switch and stop there.
    std::optional<TaskStep> StopPastTheFootSwitchWhoseRockFalls(Going& going);
    // AO: swinging balls and bats about the next step: hold back, crouched if need be, until it is clear.
    std::optional<TaskStep> WaitForSwingingBallsAndBats(Going& going);
    // A thing that falls from the ceiling over and over on the stretch ahead: go just after it has fallen.
    std::optional<TaskStep> WaitBetweenFallingThings(Going& going);
    // AO: no roll out towards a Slig in the background that faces him or is turning.
    std::optional<TaskStep> DoNotRollTowardsABackgroundSligThatFacesHim(Going& going);
    // AE: in the open on a floor Sligs walk: go to the next shadow on the way and no further.
    std::optional<TaskStep> WalkInTheOpenOnlyToTheNextShadow(Going& going);
    // AE: off a floor onto one with Sligs that turn on timers: only when each has its back to him.
    std::optional<TaskStep> LeaveTheFloorWhenTheTimerSligsLookAway(Going& going);
    // AE: along a floor out of one shadow to the next: only when no Slig of the floor can see him on the way.
    std::optional<TaskStep> SneakFromShadowToShadow(Going& going);
    // AE: out of a shadow on a Slig's floor to a hoist, a jump or the next shadow: only while they walk away.
    std::optional<TaskStep> LeaveTheShadowWhileTheSligsWalkAway(Going& going);
    // Trap doors and fences that a switch turns over and over: pass when it is safe.
    std::optional<TaskStep> PassTrapDoorsAndFencesAtTheRightTime(Going& going);
    // He would walk back to the cell he just left and then back again: he stands and looks at the way again.
    std::optional<TaskStep> StandInsteadOfWalkingBackAndForth(Going& going);
    // TheStepItself: The step along the first edge of the way, and what comes just before it.
    // Gathers what the step along the edge is worked out from (fills the way values).
    std::optional<TaskStep> GatherWhatTheStepIsWorkedOutFrom(Going& going);
    // AE: onto the screen of a bird portal with a flying Slig near: wait, and chant the portal open.
    std::optional<TaskStep> WaitForAFlyingSligByTheBirdPortal(Going& going);
    // Riding the beast with a mine after him: hop at a run, as the beast's running jump.
    std::optional<TaskStep> HopAsARunningJumpWithAMineAfterHim(Going& going);
    // AO: a bird portal not open yet that the way passes within three cells: chant it open first.
    std::optional<TaskStep> ChantTheBirdPortalOpenBeforeGoingNear(Going& going);
    // AO: riding over the screen of a Slig in the background: the walks and jumps taken in one run, not stopped.
    std::optional<TaskStep> RideThroughABackgroundSligsScreenInOneRun(Going& going);
    // AO: down onto the floor of a bird portal, into its scare reach: chant it open from up here first.
    std::optional<TaskStep> ChantTheBirdPortalOpenBeforeDroppingToIt(Going& going);
    // AE: run on from a teleporter onto a Slig's floor: run off its end without a stop.
    std::optional<TaskStep> RunOnFromTheTeleporterOntoASligFloor(Going& going);
    // AO: a Slig that has heard one noise listens: no hop, running jump or roll until it has turned its back.
    std::optional<TaskStep> NoSecondNoiseWhileASligListens(Going& going);
    // The step along the first edge of the way, by its kind: walk, hop, climb, lift, door, portal...
    std::optional<TaskStep> WalkTheEdge(Going& going);
    // end of rules: Next
    // The step along each kind of edge
    TaskStep RollStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep RunJumpStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep WalkStep(Bot& bot, const std::string& lastFailed, const Way& way);
    struct Walking;
    // Whether the walk edge i of the way crosses more than three cells (a screen's edge, where the game puts him across what lies between)
    bool CrossesAScreenEdge(Walking& walk, std::size_t i);
    struct Walking;
    // parts of WalkStep (written by cut_inner.py from walk_inner.py)
    // HOW (AO): a running jump whose run-up starts on the first cell of a screen: no stop there, at a run and off at
    // its takeoff.
    std::optional<TaskStep> RunStraightFromTheFirstCellOfAScreenIntoARunningJump(Walking& walk);
    // HOW (AO): in a hurry, a walk along plain floor the way of a running jump that comes next, its takeoff three
    // cells or more ahead.
    std::optional<TaskStep> RunOnTowardsARunningJumpInAHurry(Walking& walk);
    // HOW (AO): the walk's run into a running jump (RunIntoJump), not past a Slig seen on the floor, not into an open
    // bird portal.
    std::optional<TaskStep> RunIntoARunningJumpFromTheWalk(Walking& walk);
    // HOW (AO): back a cell for a run up to a running jump: the walk to its takeoff and the jump in one, at a run.
    std::optional<TaskStep> WalkBackACellForARunUp(Walking& walk);
    // HOW (AO), in a hurry: a walk to the foot of a hoist that is climbed next is a running jump.
    std::optional<TaskStep> RunUpToAHoistAsARunningJumpInAHurry(Walking& walk);
    // WHERE: as far as the walk goes the same way, and not on through an electric wall others can turn on.
    std::optional<TaskStep> FindHowFarTheWalkGoesTheSameWay(Walking& walk);
    // WHEN: stopped two cells short of an electric wall, looked at again, waited for up to 150 frames.
    std::optional<TaskStep> StopShortOfAnElectricWallOthersTurnOn(Walking& walk);
    // WHERE: on through the whole of the wall and a cell on in one go, or the stop before it.
    std::optional<TaskStep> GoThroughAnElectricWallInOneGo(Walking& walk);
    // HOW: running jumps with no stop between: straight into them from the run; the lifts waited for (mLiftWaits) are
    // a WHEN inside.
    std::optional<TaskStep> RunStraightThroughRunningJumpsWithNoStop(Walking& walk);
    // WHERE: with followers no further than three cells; short of the drills the sweep found; or the roll through
    // them.
    std::optional<TaskStep> LimitTheWalkToWhatIsLedAndTheDrills(Walking& walk);
    // WHERE (AO): a step from one screen's floor to the next's that leaves fewer than four cells to where this ends
    // is no place for a run.
    std::optional<TaskStep> StopShortOfAnEdgeThatLeavesNoRoomToStop(Walking& walk);
    // WHERE (AO): the walk's end is moved back so that a stop is not made less than four cells after a screen
    // crossing.
    std::optional<TaskStep> LeaveRoomToStopAfterAScreenCrossing(Walking& walk);
    // HOW (AE): a Slig that stands guard between him and a hoist three cells on: up it by a running jump.
    std::optional<TaskStep> RunUpAHoistPastAGuardSligInAE(Walking& walk);
    // HOW (AE): a Slig that stands guard on this floor between him and a well, its back to him: through it at a run
    // and into the well.
    std::optional<TaskStep> RunPastAGuardSligIntoAWellInAE(Walking& walk);
    // HOW: the flags of the walk: sneak, run, hold, the cell he is on.
    std::optional<TaskStep> StartTheGaitFlags(Walking& walk);
    // HOW (AO): a Slog awake that an invisible switch ahead sets on him: at a run from here, over the switch and on.
    std::optional<TaskStep> RunOverAnAngerSwitchAheadOfAnAwakeSlog(Walking& walk);
    // Mixed (cut again): for each Slig on the floor how he gets past it, sneaking, running, waiting; the delays are
    // WHEN, the cells WHERE, the gait HOW.
    std::optional<TaskStep> WorkOutHowTheSligsOnTheFloorAreGotPast(Walking& walk);
    // WHEN: no further than the cell before a Slurg; waited for up to 80 frames (mSlurgWaits).
    std::optional<TaskStep> StopTheCellBeforeASlurg(Walking& walk);
    // WHEN: no further than the cell before a motion detector's sweep, and walked in it a step at a time, each timed
    // between its passes.
    std::optional<TaskStep> WalkAStepAtATimeInAMotionDetectorsSweep(Walking& walk);
    // WHERE (AO): the first cell of the next screen, or the edge of the screen of a Slig in the background that
    // shoots into the foreground, is no place to stop: one cell on.
    std::optional<TaskStep> DoNotStopAtTheFirstCellOfTheNextScreen(Walking& walk);
    // WHERE (AO): not the last cell before a screen crossing: a walk's stop slides him on over it.
    std::optional<TaskStep> DoNotStopRightBeforeAScreenCrossing(Walking& walk);
    // WHERE (AO): where the way goes on down off the end of the floor onto the other screen: walked on off it, as the
    // fall it is.
    std::optional<TaskStep> WalkOnOffTheEndOfTheFloorOntoTheOtherScreen(Walking& walk);
    // WHERE (AO): the same one more cell on.
    std::optional<TaskStep> DoNotStopRightBeforeAWalkOffTheScreen(Walking& walk);
    // HOW (AE, saving them all): unseen for a while only, and a low stretch where the walk ends: run to its mouth and
    // on into the roll.
    std::optional<TaskStep> RunToTheMouthOfALowStretchWhileUnseen(Walking& walk);
    // HOW: the gait the bot asks for this step; a run is left for a walk a few cells short of its end; a run over a
    // screen's edge is from a full run.
    std::optional<TaskStep> TakeTheGaitOfTheStep(Walking& walk);
    // HOW: a sleeping Fleech within earshot of where he is or is going: quietly.
    std::optional<TaskStep> SneakPastASleepingFleech(Walking& walk);
    // HOW: one asleep on the next screen, which is not there to be seen until he is on it: by where the level has it.
    std::optional<TaskStep> SneakPastASleepingSligOnTheNextScreen(Walking& walk);
    // HOW (AO): a Slig asleep, which a step heard within its TLV's wake distance wakes.
    std::optional<TaskStep> SneakPastASleepingSligInAO(Walking& walk);
    // HOW: a flying Slig about and no shadow to stand in: at a run.
    std::optional<TaskStep> RunPastAFlyingSligWithNoShadowToStandIn(Walking& walk);
    // HOW: a Fleech awake on his screen crawls faster than he walks and slower than he runs; invisible, nothing hears
    // or sees him.
    std::optional<TaskStep> RunFromAFleechAwakeOnHisScreen(Walking& walk);
    // WHEN (AO): a Scrab on a ledge over his floor that is ahead of him, or not far enough behind: waited for where
    // he is, up to 600 frames.
    std::optional<TaskStep> WaitForAScrabOnALedgeOverHisFloor(Walking& walk);
    // HOW: a Scrab loose on his floor: there is only running; unseen with a floor Sligs watch on the way: run like a
    // chase.
    std::optional<TaskStep> RunFromAScrabLooseOnHisFloor(Walking& walk);
    // HOW: each Scrab about, by where it is and whether it is after him.
    std::optional<TaskStep> RunFromEachScrabOnHisFloor(Walking& walk);
    // HOW: a Slog up on his floor, or about to be, is the same.
    std::optional<TaskStep> RunFromASlogUpOnHisFloor(Walking& walk);
    // HOW: Paramites that are after him, a team or one set on him, and ones on their way down a web.
    std::optional<TaskStep> RunFromParamitesAfterHim(Walking& walk);
    // HOW (AO, saving them): a pack up and about on his floor within its sight: no stopping to walk.
    std::optional<TaskStep> RunFromAPackOfParamitesInSight(Walking& walk);
    // HOW: a pack is chased from; once chased in a path, in a hurry for the rest of it; through something that shuts
    // by itself; told to be.
    std::optional<TaskStep> RunOnceChasedUntilThePathIsDone(Walking& walk);
    // HOW (AE): a pack of Paramites on this floor in the way, a few cells on: over them at a running jump, and on
    // beyond.
    std::optional<TaskStep> RunningJumpOverAPackOfParamitesInAE(Walking& walk);
    // HOW: chased: no walking the last cells to stop on the right one; into the roll, the drop or the climb at a run;
    // cut again.
    std::optional<TaskStep> RunTheWayWhenChased(Walking& walk);
    // WHERE (AO): quiet: not to a cell in a screen's void past its edge but to the first cell out of it.
    std::optional<TaskStep> SneakToTheFirstCellOutOfTheVoid(Walking& walk);
    // WHERE: behind a Slig in the background no nearer than a cell and a half behind it; in front of it at a run.
    std::optional<TaskStep> StayBehindASligInTheBackground(Walking& walk);
    // The flags of the walk, for the log.
    std::optional<TaskStep> NoteTheWalkFlagsForTheLog(Walking& walk);
    // HOW: crossing under Sligs in the background: at a run to the cell.
    std::optional<TaskStep> RunBetweenBackgroundSligs(Walking& walk);
    // HOW: run, sneak, walk or roll by what the flags say; and if the way goes on under something low, from the run
    // into the roll.
    std::optional<TaskStep> PickTheGaitOfTheStep(Walking& walk);
    // AO, a diagnostic: the way he goes past a Slig asleep in reach of the way's end.
    std::optional<TaskStep> NoteHowHeGoesPastASligAsleepAtTheWaysEnd(Walking& walk);
    // HOW: past a Slog asleep: a few cells at a time, and a look at what is ahead between.
    std::optional<TaskStep> WalkPastASleepingSlogAFewCellsAtATime(Walking& walk);
    // HOW: a sneak is made to the stop before a Slurg.
    std::optional<TaskStep> SneakToTheStopBeforeASlurg(Walking& walk);
    // HOW: on to the plate of a teleporter that is next, if it is the cell after.
    std::optional<TaskStep> StopAtTheEdgeOfATeleportersPlateWhileInvisible(Walking& walk);
    // HOW: out from under a thing that falls: at a run.
    std::optional<TaskStep> RunOutFromUnderAFallingThing(Walking& walk);
    // HOW (AO, saving them): with a pack of Paramites about, a walk to a cell a few before an open bird portal is not
    // stopped at.
    std::optional<TaskStep> RunPastAPackToABirdPortal(Walking& walk);
    // HOW: the move, and into the run from the turn five frames sooner.
    std::optional<TaskStep> MakeTheMove(Walking& walk);
    // end of parts of WalkStep
    // parts of RunStraightThroughRunningJumpsWithNoStop (written by cut_inner.py from walk_inner.py)
    // HOW: the run into the next running jump goes on into it, without the stop at the cell the run-up would begin
    // at.
    std::optional<TaskStep> RunIntoTheNextRunningJumpWithNoStop(Walking& walk);
    // WHEN: the lifts the chain of running jumps goes over: watched, and waited for until they are all just come.
    std::optional<TaskStep> WatchTheLiftsOfTheRunningJumpsBeforeCrossing(Walking& walk);
    // end of parts of RunStraightThroughRunningJumpsWithNoStop
    // parts of WatchTheLiftsOfTheRunningJumpsBeforeCrossing (written by cut_inner.py from walk_inner.py)
    // WHERE: the lifts the chain goes over: which of them are here, moving, worked by a mover.
    std::optional<TaskStep> FindTheLiftsOnTheRunningJumpChain(Walking& walk);
    // WHEN: lifts a mover works are watched a while first (130 frames), to see whether they come and go.
    std::optional<TaskStep> WatchTheLiftsAMoverWorksBeforeTheChain(Walking& walk);
    // WHEN: waited for until all of them have just come, then crossed at a run in one go, the led ones with him.
    std::optional<TaskStep> WaitUntilTheLiftsAreAllJustCome(Walking& walk);
    // end of parts of WatchTheLiftsOfTheRunningJumpsBeforeCrossing
    // parts of RunTheWayWhenChased (written by cut_inner.py from walk_inner.py)
    // The way the run goes: left or right.
    std::optional<TaskStep> NoteWhichWayTheRunGoes(Walking& walk);
    // HOW: up a hoist at the end of the run: by the running jump into it from here, if there is one.
    std::optional<TaskStep> RunUpAHoistAtTheEndOfTheRunByARunningJump(Walking& walk);
    // HOW: off the end of the floor at the end of the run, where the way goes on down: without stopping.
    std::optional<TaskStep> RunOffTheEndOfTheFloorWithoutStopping(Walking& walk);
    // WHERE: a run off the end carries him a quarter of the drop past the walk's landing.
    std::optional<TaskStep> NoteWhetherTheRunCarriesIntoAWall(Walking& walk);
    // HOW: run off the end into the fall the same way.
    std::optional<TaskStep> RunOffTheEndOfTheFloorBeforeTheFallLandsOnTheWay(Walking& walk);
    // HOW: run off the end of the floor and on after the fall.
    std::optional<TaskStep> RunOffTheEndOfTheFloorAndOnAfterTheFall(Walking& walk);
    // HOW: into a well at the end of the run without stopping.
    std::optional<TaskStep> RunIntoAWellAtTheEndOfTheRun(Walking& walk);
    // WHERE: on under something low: from the run into the roll and through it.
    std::optional<TaskStep> FindTheEndOfALowStretch(Walking& walk);
    // WHERE: and on under the next low thing a few cells on, and the next: one roll under the lot.
    std::optional<TaskStep> RollUnderTheNextLowThingsInOne(Walking& walk);
    // HOW: and on from there with a running jump the same way: the run-up, the roll under and the jump.
    std::optional<TaskStep> RunUpTheRollIntoARunningJump(Walking& walk);
    // WHEN: through a gate only if it is one that stands open now.
    std::optional<TaskStep> RunIntoTheRollOnlyThroughAGateThatIsOpen(Walking& walk);
    // HOW: from the run straight into the roll.
    std::optional<TaskStep> RunIntoTheRollUnderTheLowThing(Walking& walk);
    // HOW: the last cells of the way at a run.
    std::optional<TaskStep> RunTheLastCellsOfTheWay(Walking& walk);
    // end of parts of RunTheWayWhenChased
    struct OneThreat;
    // parts of WorkOutHowTheSligsOnTheFloorAreGotPast (written by cut_inner.py from walk_inner.py)
    // WHERE (AE): a sortie, and this one has walked off his screen: nothing of it to mind until it is back.
    std::optional<OneThreatVerdict> SkipASligOnASortieThatIsOffHisScreen(OneThreat& threat);
    // HOW (AO): a sleeping one hears steps on any floor of its screen; one awake sees along its own floor.
    std::optional<OneThreatVerdict> SneakPastASleepingSligOnAnotherFloorOfItsScreen(OneThreat& threat);
    // WHERE: a Slig possessed, or awake and on another floor or too far above or below, is not minded.
    std::optional<OneThreatVerdict> SkipASligNotOnHisFloor(OneThreat& threat);
    // The screen of the Slig; how far it reaches; which cells are close to it and which open to it.
    std::optional<OneThreatVerdict> NoteTheSligsReachAndWhereItSeesHim(OneThreat& threat);
    // Whether he is near it now, and from which of the cells ahead.
    std::optional<OneThreatVerdict> NoteWhetherHeIsNearAndWhichCellsAreInItsReach(OneThreat& threat);
    // Not past it from its front to behind its back; nor past it from behind as it walks on, into its sight.
    std::optional<OneThreatVerdict> NoteWhetherHeWouldBePastItFromFrontToBack(OneThreat& threat);
    // Nor to a stop by it: the wait is cut short by one that he comes at from within three cells.
    std::optional<OneThreatVerdict> NoteWhetherTheStopIsNearIt(OneThreat& threat);
    // WHEN: nor where he is in front of it, out in the open, for longer than it waits.
    std::optional<OneThreatVerdict> NoteWhereHeIsInFrontOfItInTheOpen(OneThreat& threat);
    // The walk's flags: past it, near it.
    std::optional<OneThreatVerdict> NoteWhatIsPastAndNearForTheLog(OneThreat& threat);
    // HOW: the Slig's sight delay is outrun: sneak.
    std::optional<OneThreatVerdict> SneakWhenItWillOutrunTheDelay(OneThreat& threat);
    // WHERE: a Slig asleep: as far as it does not wake.
    std::optional<OneThreatVerdict> StopShortOfASleepingSligInTheOpen(OneThreat& threat);
    // The cells ahead up to the first he could see Abe in.
    std::optional<OneThreatVerdict> FindTheFirstCellHeCouldBeSeenIn(OneThreat& threat);
    // Out in the open next: only behind his back, as far as the next cover.
    std::optional<OneThreatVerdict> FindTheLastOpenCellBehindItsBack(OneThreat& threat);
    // Whether every open cell is behind its back for as long as he is there.
    std::optional<OneThreatVerdict> FindIfHeIsBehindItsBackAllTheOpenWay(OneThreat& threat);
    // WHEN (AO): behind its back is behind it as it walks away from him, and with the time for it.
    std::optional<OneThreatVerdict> TimeTheOpenWayByTheSligsWalk(OneThreat& threat);
    // WHEN (AE): a Slig standing or turning.
    std::optional<OneThreatVerdict> TimeTheOpenWayByItsStandingStill(OneThreat& threat);
    // WHEN (AE): two more ways of being out of its sight for as long as the way to the next cover takes, by its beat.
    std::optional<OneThreatVerdict> TimeTheOpenWayByItsBeatInAE(OneThreat& threat);
    // WHEN (AO): the same by its beat.
    std::optional<OneThreatVerdict> TimeTheOpenWayByItsBeatInAO(OneThreat& threat);
    // WHEN: in cover, one not about yet can't be watched; waited for while it is seen, up to 4000 frames (AE) or 1500
    // (AO).
    std::optional<OneThreatVerdict> WaitInCoverWhileItWatches(OneThreat& threat);
    // WHERE: caught in the open with it coming: back into a shadow on the side away from it, if one is near.
    std::optional<OneThreatVerdict> RetreatIntoAShadowWhenCaughtInTheOpen(OneThreat& threat);
    // WHERE: no further than the cell after the open stretch.
    std::optional<OneThreatVerdict> CutTheWalkShortAtTheOpenWay(OneThreat& threat);
    // end of parts of WorkOutHowTheSligsOnTheFloorAreGotPast
    // end of the parts of WalkStep (written by cut_inner.py)
    // (the running jump told of last by WalkStep's run into it)
    s32 mRunIntoJumpTold = -1;
    // (AO, saving them: the walk was cut short by the run on into the portal's jump, and the step is done: the portal is the next step's)
    bool mRanOnThrough = false;
    TaskStep FallStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep HopStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep ClimbStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep HoistDownStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep PortalStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep TeleportStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep MountStep(Bot& bot, const Way& way);
    TaskStep RideLiftStep(Bot& bot, const Way& way);
    // Whether to wait before a lift ride from fromY on to toY for a Slig of a floor in between to turn its back to the shaft
    bool ShaftSligHold(Bot& bot, s32 fromY, s32 toY);
    // (AO) Held off the screen AlarmEntry finds till the alarm ends: true with the step to take
    bool AlarmHold(Bot& bot, const NavGraph& nav, s32 cur, const std::vector<s32>& path, TaskStep& step);
    TaskStep DismountStep(Bot& bot, const Way& way);
    std::string mName;
    std::function<bool(s32)> mIsGoal;
    Gait mTopGait = Gait::eRun;
    bool mQuiet = false;
    s32 mLastEdge = -1;
    // A lift ridden with the beast (RideLiftStep) that he has got off on to work: its edge, kept to until he is on again
    s32 mRideLiftEdge = -1;
    s32 mRideLiftSteps = 0;
    // (and the cell off its platform he gets on again from, where it stops at a floor: on the platform up works the lift)
    s32 mRideLiftOff = -1;
    // The last walk begun, from and to which cell and when, and how often one has gone straight back on it: see
    // GoToTask::Next, to and fro
    s32 mWalkedFrom = -1;
    s32 mWalkedTo = -1;
    s32 mWalkedAt = 0;
    // Presses to get on the beast that left him where he was (GoToTask::Next)
    s32 mMountPresses = 0;
    // When Elum was last called over to be got on
    s32 mCalledMount = -100000;
    s32 mToAndFro = 0;
    s32 mToAndFroWaits = 0;
    s32 mReflexes = -1;
    bool mPastScrabs = false;
    bool mHurry = false;
    bool mPlanSecond = false;
    bool mChased = false;
    bool mRollOff = false;
    bool mDropTimed = false;
    // Turned away from a running jump with a one-cell run-up, so that its run starts out of the turn
    bool mJumpTurned = false;
    // AO: stepped back a cell for a run up to a running jump whose takeoff is where he stood (RunJumpStep)
    bool mJumpBackedUp = false;
    // (AE, saving Mudokons: the running jump last told of in the log, with its run in the open under Sligs)
    s32 mJumpTold = -1;
    // AO: chants at a bird portal not open yet, before the way goes within three cells of it
    s32 mNearPortalChants = 0;
    // (AO, saving them: off the screen of a bird portal on the way whose doves are gone, and back, DovesOffStep)
    std::unique_ptr<GoToTask> mDovesOff;
    s32 mDovesOffs = 0;
    bool DovesOffStep(Bot& bot, const NavFeature& portal, TaskStep& out);
    // (AO: let out by a bird portal onto the level of Paramites that team up there, with meat: a piece thrown down on his screen at
    // once, for them to go after, before he goes on. 0 none, 1 to face and take it in hand, 2 to throw, 3 until they are after it.)
    s32 mArrivalFeed = 0;
    s32 mArrivalFrames = 0;
    bool mArrivalLeft = false;
    s32 mArrivalKind = 0;
    bool ArrivalFeedStep(Bot& bot, TaskStep& out);
    // (AO, saving them: the frames the chant for a bird portal waited for the Slig on the screen to go)
    s32 mPortalSligWaits = 0;
    // The frames waited at the top of a hoist for the Sligs below to walk away
    s32 mDropWait = 0;
    s32 mLastFrom = -1;
    s32 mSameSpot = 0;
    s32 mOffGraph = 0;
    s32 mSteps = 0;
    bool mWaited = false;
    // Frames spent waiting for a Slig to look the other way
    s32 mHiding = 0;
    // (frames waited for a Scrab on the ledge over him to be behind him, AO)
    s32 mLedgeScrabWaits = 0;
    // How long the nearest Slig of his floor has stood with its face to him (the way out of a shadow)
    s32 mNearStood = 0;
    // A Slig that stands (where, and the way it faces): the frame it was first seen to, and the last it was
    struct Stood final
    {
        s32 mX = 0;
        bool mLeft = false;
        u32 mSince = 0;
        u32 mLast = 0;
    };
    std::vector<Stood> mStood;
    // AE, a screen with Sligs that shoot from its background: the next move between its covers, if there is one
    // to make now
    bool ZWatched(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, TaskStep& step);
    bool ZMove(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, std::size_t far, TaskStep& step);
    // The same walked, from a cover he can't crouch in (on a lift, at the top of a hoist: down is something else there)
    bool ZWalk(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, std::size_t far, TaskStep& step);
    // The way out of a cover is a hop, a drop or a hoist: it waits there for the frame to make it on
    // (`lead`: the cells of floor before it, rolled if he is crouched and walked if he stands)
    bool ZLeap(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, std::size_t lead, TaskStep& step);
    // AE, saving Mudokons: down or up in a cover, for the way's first edge (logged as it changes); stood up and crouched
    // again and again in one cell, the way's first edge differing with the stance: the one he stood up for is left out
    // (mZAvoid), and the crouched one kept
    void ZStance(Bot& bot, const NavGraph& nav, s32 cur, bool up, s32 edge, const char* why);
    s32 mZStanceAt = -1;
    // AE, saving them, the Barracks: steps back into a cover for a leap that would start in the open
    s32 mZStepBacks = 0;
    bool mZStanceUp = false;
    s32 mZStanceEdge = -1;
    s32 mZStanceUpEdge = -1;
    s32 mZStanceFlips = 0;
    std::string mZStanceSaid;
    // Such a way was made and the cover it was for is not reached yet
    bool mZLeapt = false;
    // Frames such a way has been held back for flying mines over it
    s32 mZBombWait = 0;
    // (AE, saving them, the Barracks: how often a leap out of a cover was decided at once from the same cell for the same
    // edge, with him still there: ZLeap)
    s32 mZGoCell = -1;
    s32 mZGoEdge = -1;
    s32 mZGoCount = 0;
    // Where such a way lands with another to make from there, and the cover a step or two aside of it to go to
    // first (0: none)
    s32 mZSideAt = -1;
    // The cover he is in and the frame he came into it on
    s32 mZCoverCur = -1;
    // AO: the one owner of the way over a screen with Sligs in the background (ZCrossing.hpp)
    ZCrossing mZCross;
    s32 mZArrived = 0;
    // Leaps out of the cover he is in that would get him shot, left out of the way while another is looked for,
    // and none other found: the best of them is made
    std::set<s32> mZAvoid;
    bool mZSettle = false;
    s32 mZBest = -1;
    s32 mZBestBursts = 0;
    // The frame the leap was last timed on
    s32 mZPlanned = 0;
    s32 mZSideX = 0;
    // The frames waited in cover for them with no period known, and what was last said of it
    s32 mZWaits = 0;
    s32 mZSaid = -1;
    // (AE, saving them, the Brewery: the frame the ones he leads were last told to follow while he waits in a cover, ZLeap)
    s32 mZLeadTalk = -1;
    // (AO: the cell where the ride past a flying mine before a screen of Sligs in the background was last said to be timed)
    s32 mMinesFirstSaid = -1;
    // (AO: where to run on to from the landing of a ridden jump over a screen of Sligs in the background, 0: none)
    s32 mRunOnTo = 0;
    std::string mZWhat;
    // The next roll as last worked out: for which cell, cover and periods, the frame to make it on and where to
    s32 mZFrom = -1;
    s32 mZPeriods = 0;
    s32 mZFar = 0;
    s32 mZGo = 0;
    s32 mZHold = 0;
    // The cell a leap ends at under a cover that only hides him crouched (as worked out, and as gone for)
    s32 mZLowLand = -1;
    s32 mZCrouchAt = -1;
    // With no beat known: the frames waited for each Slig of the background to walk away
    s32 mZAwayWaits = 0;
    s32 mZTo = 0;
    // Chants at a bird portal that has not opened yet
    s32 mPortalChants = 0;
    // (AE, saving them, the Barracks' path 14, Secret 20: frames waited, before going down onto its bird portal's screen, for
    // the flying Slig over it to be elsewhere)
    s32 mSecretWait = 0;
    s32 mSecretChants = 0;
    // Times he was sent to two cells before an open portal
    s32 mPortalBacks = 0;
    // Times he was sent off to chant at a portal not open yet
    s32 mPortalOffs = 0;
    // Tries at a teleporter that goes off when its plate is stood on
    s32 mPlateSteps = 0;
    // Steps spent waiting for a Slurg to get out of the way
    s32 mSlurgWaits = 0;
    s32 mHopWaits = 0;
    // (AO) the frames waited for a Slig that listens to a noise of his to be done (ListeningSligOnLevel)
    s32 mListenWaits = 0;
    // (AO) the frames waited under a hoist for the Sligs of both floors to have their backs turned (ClimbSortieWaits)
    s32 mClimbSligWaits = 0;
    // (AO: frames held off the screen of Slig spawners while a claw's alarm that lets them out is on, AlarmHold)
    s32 mAlarmWaits = 0;
    // (AE save_all: the steps an open piece was held for, OpenPieceGo)
    s32 mOpenWaits = 0;
    // (AE save_all: the steps in a row the Sligs of the landing's floor have been clear of it, HopLateGo)
    s32 mHopClearFor = 0;
    // (the older rule of the step is in use, logged once, OpenOwns)
    bool mOpenNeverLogged = false;
    s32 mFallSligWaits = 0;
    s32 mFallSweepWaits = 0;
    // Frames waited before an electric wall for the Mudokons following to be clear of the plates that work it
    s32 mWallWaits = 0;
    // Frames waited in a shadow for the Sligs of its floor to walk away
    s32 mShadowWaits = 0;
    // (AE save_all, the Brewery's path 15: frames waited in a shadow for a way to the next that no Slig sees, FloorLegSeen)
    // (AE save_all, the Brewery: frames stood below a hoist for Sligs that turn where they stand, TimedSligsClear)
    s32 mTimedWaits = 0;
    // Over what a switch that keeps turning over shuts (see Next): waits for it, and whether he is on it now
    s32 mHangSeenWaits = 0;
    s32 mCycleWaits = 0;
    // (AE, saving them, Zulag 1: frames waited on a switch only seen turning over before, for it to turn over now)
    s32 mCycledBeforeWaits = 0;
    s32 mCycleSwitch = -1;
    bool mCycleOn = false;
    // The dash over it: where to, which way, and where the step in hand was to end
    s32 mCycleDashTo = -1;
    s32 mCycleDashDir = 0;
    s32 mCycleGoalX = 0;
    // Frames a move through Sligs' sight was put off for a Greeter's beam
    s32 mGreeterWaits = 0;
    // For each Slig about (as World::mSligs has them): the frame it last did anything but stand
    std::vector<s32> mSligMoved;
    s32 mHopFaced = -1;
    s32 mFallerWaits = 0;
    s32 mFallerLeft = -1;
    s32 mDrillWaits = 0;
    // (the hoist timed with 3 either side of him, not 12: no time for it in a whole stroke the wider way)
    bool mHoistNarrow = false;
    s32 mHoistCommit = -1;
    s32 mSlogHangs = 0;
    // (AO: the frames hung from a ledge caught across a gap while a Slig awake is on the screen of its floor)
    s32 mSligScreenHangs = 0;
    // AO: the frames hung waiting for the pull up and the run on to be out of the Sligs' line
    s32 mRunHangs = 0;
    s32 mErrandHang = -1;
    // The retry's delay, kept for the hang that follows the first hop (a try after a death in the line of an awake Slig)
    s32 mHangDelay = 0;
    u32 mWindowTarget = 0;
    std::vector<u32> mWindowLevel;
    s32 mWindowHolds = 0;
    bool mWindowOpened = false;
    std::map<u32, std::pair<s32, s32>> mWindowStood;
    s32 mHopOverAt = -1;
    bool mFallerUnder = false;
    bool mFleechAwakeHere = false;
    s32 mLandWaits = 0;
    // Frames held back for AO's swinging balls and bats (AoSwingHold)
    s32 mSwingWaits = 0;
    // (down on purpose for them: not stood up again by the way on, AoSwingHold says when)
    bool mSwingDuck = false;
    // (AO: stopped on a foot switch whose rock comes down on the way on: where, and when the stop was asked for, WalkStep)
    s32 mPlateStopX = 0;
    u32 mPlateStopFrame = 0;
    // Steps spent at a door waiting for a lock's ghost to open it
    s32 mGhostWaits = 0;
    // Steps spent under a hoist until the Slig that walks the floor over it has its back to him
    s32 mSligWaits = 0;
    // (AE, saving Mudokons: the waits under a hoist up out of a shadow on a floor awake Sligs walk)
    s32 mShadeHoistWaits = 0;
    // AO: frames spent under a hoist for a Scrab running at him to start its slide to a stop (ClimbStep)
    s32 mScrabHoistWaits = 0;
    // The frames until a Slig that walks the level of this cell can be on its screen with its face to it (9999:
    // none does), from where it is, the way it goes and the ends of its beat
    // (withStand: a Slig that walks away is taken to stand at the end it walks to as long as its beat says at least)
    static s32 SligComes(const Bot& bot, const NavGraph& nav, const NavNode& at, bool withStand = false);
    // AE, saving them: a teleporter onto a floor a Slig walks, where it is never long enough off his screen (SligComes):
    // 1 when each Slig of that floor will have its back to the stretch he lands on and walks along to his way off it
    // (the plan's next edges, else the nearest teleporter with a lever on that floor) and can't turn round before he is
    // off it; 0 to wait; -1 when that can't be told (then SligComes decides). why: what it went by.
    // (or 1 at once when a Slig of the floor he waits on has its face to him: there is no waiting there)
    s32 TeleBehind(const Bot& bot, const NavGraph& nav, s32 cur, const std::vector<s32>& path, std::string& why);
    std::string mTeleWhy;
    // (where each Slig was seen to turn round: [0] its left end, [1] its right end, 0 while not seen; and the way it last faced)
    // (the frame a Slig of his own floor was first seen to face him as he waited, -1: none does)
    s32 mUrgentSince = -1;
    // (the way on from where the teleporter lets him out leaves its screen along that floor: run, not sneaked)
    bool mTeleOff = false;
    s32 mTeleOffDir = 0;
    // (the run off was begun at the goal of this GoTo: done when it is over, not back to the goal)
    bool mTeleRunOffAtGoal = false;
    TaskStep TeleRunOffStep(Bot& bot, const std::string& lastFailed);
    // (that run, held off the end of the floor: Next)
    std::unique_ptr<Task> mTeleRunOff;
    // Under a ledge a Slig stands on: whether it has been seen with its face to him, has its back to him now and
    // since which frame, the waits for it to turn, and the times he went back to a shadow from there
    bool mLedgeToward = false;
    bool mLedgeAway = false;
    u32 mLedgeSince = 0;
    s32 mLedgeWaits = 0;
    // (AE, saving them: the height of the floor last said to have a Slig over the next hoist up)
    s32 mTopSligSaid = -1;
    s32 mLedgeRetreats = 0;
    // The last cell he was in that is in a shadow, and the way back to it
    s32 mSafeNode = -1;
    std::unique_ptr<GoToTask> mBack;
    // Waits at a teleporter for the Slig of the floor it goes to to leave
    s32 mTeleWaits = 0;
    // Waits for a Slig that faces where a drop on his way lands to turn or go
    s32 mFacingWaits = 0;
    // AO, saving them: waits in a shadow for a Slig walking its beat on that floor to be far enough off, BeatRoom
    s32 mBeatWaits = 0;
    // AE, saving them, the Barracks: the way's first walk, its way (-1 left, 1 right) and the cell it set out from, and
    // how often it has turned back from another cell (a way that changes as he walks it, back and forth)
    s32 mFlipDir = 0;
    s32 mFlipCur = -1;
    s32 mFlips = 0;
    // Waits for a Scrab loose under a ledge he is about to hang from to be gone from under it
    s32 mScrabUnderWaits = 0;
    // Waits over a floor a Slig walks for it to leave before he drops onto it
    s32 mFallWaits = 0;
    // The flying Slig of the screen he is about to drop onto out of a tunnel, and the frames waited for it to
    // have gone by under the tunnel's end
    FlierWatch mFlierWatch;
    s32 mFlierWaits = 0;
    // (AE, saving them: waited at the top of a hoist under a drill over his head for the walk on, RollStep)
    s32 mWalkInWaits = 0;
    static bool FlierUnderFall(const Bot& bot, const NavGraph& nav, s32 edge);
public:
    // AO, saving them: whether Slig s, awake on the floor of a shadow he is in, gives him `need` frames on x1..x2 of that floor
    // (the walk along it out of the shadow to the way off it): it walks away from all of it, and its walk to the end of its beat
    // that way, its stand there and its wait to shoot after its turn are as long. Facing any of it, it sees him there at once.
    static bool BeatRoom(const SligAt& s, s32 x1, s32 x2, s32 need);
    // No flying mine got rid of by a Slig on the way (the way to where that is done from, ClearSligTask::IntoMine)
    void NoBombSlig()
    {
        mBombSligTried = true;
    }
    // AE: what a thing that falls over and over (FallingItem) says of the way ahead from the cell cur: go, wait
    // where he is, or walk to the cell beside where it comes down and wait there. His box's sides, whether he
    // stands settled, the frames it had left when last asked (-1: not asked) and how long he has waited.
    struct FallerCall final
    {
        enum Kind
        {
            eGo,
            eWait,
            eBeside
        };
        Kind mKind = eGo;
        // He stands under one: nothing is waited for, and he is to be out from under it at a run
        bool mUnder = false;
        // Go, because it is down before his box is in under it / because it has just smashed
        bool mAllButDown = false;
        bool mSmashed = false;
        s32 mBeside = 0;
        s32 mLeft = 0;
        s32 mNeed = 0;
        s32 mEnters = 0;
        s32 mFar = 0;
        const RockAt* mWhat = nullptr;
    };
    static FallerCall Faller(const NavGraph& nav, const World& world, const std::vector<s32>& path, s32 cur, s32 boxX1, s32 boxX2, bool settled, s32& lastLeft, s32 waits);
    // A Slig in the background of the screen of (x, y) that shoots: awake, not his
    // The way ahead is a walk in under such a thing and out again within a hop's length (three cells) to a cell
    // clear of it: it is hopped over from here ("hop over the impact point of the right-most falling crate")
    static bool HopsOver(const NavGraph& nav, const World& world, const std::vector<s32>& path);
    // The walk ahead goes in under such a thing some cells on: the cell to stop at before it (the last one clear of
    // it), where what to do about it is decided. -1: no such thing on the walk, or he is at that cell.
    static s32 StopBefore(const NavGraph& nav, const World& world, const std::vector<s32>& path);
    // A hoist up at x from the floor at footY to the ledge at ledgeY: some drill is in what he goes through within
    // the frames that takes. unknownHits: with no drill to be seen at all, yes (there is one, by the map)
    // frames: within so many, where it is not the hoist's time
    static bool PastDrills(const World& world, s32 x, s32 footY, s32 ledgeY, bool half, bool unknownHits, s32 frames = 0);
    // Hung from the ledge at (x, y) for so many frames: to stay hung, for a Slog that is on that floor or asleep by it
    static bool HungBySlog(const World& world, s32 x, s32 y, bool half, s32 hung);
    // At a run from Slogs with a drill on its way to the cell he is in: no waiting there
    static bool DrivenOn(const Bot& bot, s32 node);
    // A drill that a switch turns reaches that cell and stands still as things are
    static bool DormantDrillOver(const World& world, s32 x, s32 y, bool half);
    static bool ZShooterAbout(const NavGraph& nav, const World& world, s32 x, s32 y);
    // The hop down to a Slig's level: now, on a back it has just turned (it faced him no more than 8 frames ago).
    // faced: the frame it last faced where he lands, -1 for never seen to
    static bool HopOnBack(bool faces, s32 frame, s32& faced);
    // The hurry of Bot::RunFor (Moves/Hurry.hpp)
    static s32 HurryUntil(s32 frame, s32 frames)
    {
        return Hurry::Until(frame, frames);
    }
    static bool HurryOn(s32 frame, s32 until, s32 askedPath, s32 path)
    {
        return Hurry::On(frame, until, askedPath, path);
    }


private:
    // The Slig on his level and screen that would hear him where he is hidden: the way it faced when last looked
    // at (-1: none there), the frame it turned that way, and whether that turn was seen (not just found so)
    s32 mHushFacing = -1;
    u32 mHushSince = 0;
    bool mHushKnown = false;
    bool mHushLogged = false;
    bool mChaseLogged = false;
    s32 mLureWaits = 0;
    // Frames waited for a Slog under the ledge to leap up, and whether it was in the air the frame before
    s32 mSlogWaits = 0;
    bool mSlogUp = false;
    // For each Slog of the world's list: how many frames it has been in its leap up (-1: not leaping)
    std::vector<s32> mLeapAge;
    // Frames waited at an electric wall that an angry Mudokon's lever turns on and off
    s32 mFenceWaits = 0;
    // The shadow cell to step into once let down beside it (HoistDownStep), where he lands, and steps so far
    s32 mShadeAfterDrop = -1;
    s32 mShadeFrom = -1;
    s32 mShadeSteps = 0;
    // Frames waited for a lift that is on its way to the stop he would walk onto, and where it was last
    // Pulling the lever that sends a lift to the stop the way goes onto
    // (also a lever pulled for a gate on the way, leading: mGateCalls)
    std::unique_ptr<Task> mLiftCall;
    s32 mLiftCalls = 0;
    s32 mGateCalls = 0;
    bool mPullGates = false;
    s32 mLiftComeWaits = 0;
    s32 mLiftComeY = -100000;
    s32 mUnseenWaits = 0;
    // Chants made to go invisible
    s32 mInvisChants = 0;
    s32 mInvisWaits = 0;
    // Frames spent waiting for a drill to be out of the way
    s32 mSweepWait = 0;
    // (AO, saving them) The drill being waited for has been logged
    bool mSweepSaid = false;
    // (AO, saving them, leading) Frame of the last hello to the ones following, said to keep them by him through the wait
    s32 mSweepHelloAt = -1;
    // (AE, saving them: under a row of drills too long to roll under in one, a cell or more at a time, crouched between
    // (LaneHop); and the frames waited so with no way through in sight)
    bool mLaneHop = false;
    s32 mLaneWait = 0;
    // Walking the stretch a drill sweeps is never clear in the frames ahead, as worked out when the wait began
    bool mWalkHopeless = false;
    s32 mDwell = 0;
    // Frames waited for a Slog to leave the landing of a fall, and the most waited
    s32 mLandingWait = 0;
    static const s32 kLandingWaitMax = 600;
    s32 mStand = 0;
    bool mStayDown = false;
    // Frames waited for a drill in a gap to be clear of a running jump over it
    s32 mJumpDrillWaits = 0;
    // (AE, saving them, the Brewery: frames waited to ride a lift through where a drill goes across its shaft)
    s32 mLiftDrillWaits = 0;
    // (and a ride down held short of it while its screen isn't on yet: 1 riding to mShaftHoldY, 2 held there, 0 none; the
    // ride's edge)
    s32 mShaftHold = 0;
    s32 mShaftHoldY = 0;
    s32 mShaftHoldEdge = -1;
    s32 mShaftHoldStill = 0;
    s32 mShaftHoldLastY = 0;
    // The step of a held ride, if one is on (true with it in out)
    bool ShaftHoldStep(Bot& bot, TaskStep& out);
    // Frames waited for a door he is on his way through before it is judged
    s32 mDoorWaits = 0;
    // Frames a hop or a drop that comes down under a thing that falls was put off for it
    s32 mHopFallerWaits = 0;
    // Pulling the lever that stops the drill in the way
    std::unique_ptr<Task> mStop;
    s32 mStops = 0;
    bool mTrapTried = false;
    s32 mRetreats = 0;
    bool mLeading = false;
    // (AE, saving them: frames waited up there for a Greeter by where a leap lands)
    s32 mGreeterLandWaits = 0;
    // (and for a Greeter by a roll along its floor, ZWatched)
    s32 mGreeterRollSince = -1;
    // (AE, saving them, the Barracks: the frame he began waiting in a cover for the Sligs to let the Mudokons he leads
    // through the open, -1 when not)
    s32 mLeadZSince = -1;
    // (the Barracks owner: the frames of a run leg begun and its buttons; of a walk leg begun, nothing holds or times him till then)
    s32 mLeadBest = 0;
    s32 mLeadRunStopX = 0;
    s32 mLeadRunHeldNow = 6;
    s32 mLeadRunFrom = -1;
    s32 mLeadRunUntil = -1;
    u32 mLeadRunBits = 0;
    s32 mLeadGoUntil = -1;
    s32 mLeadGoFrom = -1;
    s32 mLeadWordAt = -1000000;
    // Leading: the ones seen following him, and how often one was told to again
    std::vector<u32> mFollowers;
    // Leading past a thing that falls over and over (AE saving them): 1 the ones following told to wait, he on his way past
    // it; 2 told to follow again, timed for it (RecruitTask). Its box, and the ones got past already.
    s32 mFallerLead = 0;
    // Leading (AE saving them, the Brewery): one of them shut away by a slam door, the foot switch on his side stepped on:
    // >0 the ones following told to wait, then the steps of his trip there and back (PlateTrip; counts them); how many times
    s32 mPlateStage = 0;
    s32 mPlateStep = 0;
    std::vector<std::array<s32, 3>> mPlateTrip;
    s32 mPlateOpens = 0;
    s32 mFallerLeadX1 = 0;
    s32 mFallerLeadX2 = 0;
    s32 mFallerLeadFrames = 0;
    // (AE, saving them, the Brewery: out of a cover under Sligs in the background, the ones following told to wait, he
    // over alone, then they are called: 1 told to wait, 2 called. Where from, when, and who.)
    s32 mBgSplit = 0;
    s32 mBgSplitFrom = -1;
    s32 mBgSplitX = 0;
    s32 mBgSplitSince = 0;
    std::vector<u32> mBgWaiters;
    // (the cover past the open he goes to alone and calls them from, and whether he was sent there)
    s32 mBgSplitCover = -1;
    s32 mBgSplitGos = 0;
    std::vector<s32> mFallersPast;
    s32 mRegains = 0;
    // Crouched before a drill, to roll through under it
    bool mSweepDuck = false;
    // A roll timed through drills that goes on past a drop: the cell it goes on to, and how many steps it has
    s32 mRollTo = -1;
    s32 mRollOn = 0;
    bool mHoistRun = false;
    // Frames waited, leading, for a way the ones following can come by
    s32 mLeadNoWay = 0;
    // (AO, saving them) the cell he was settled at, the one before, and the returns to the one before (TurnedBack); what the
    // last step of the walk was by, for the log of the second return
    s32 mTurnCell = -1;
    s32 mTurnPrev = -1;
    s32 mTurnBacks = 0;
    std::string mWalkFlags;
    // (AO, saving them) frames waited, leading, for the ones following to be on the lift's platform
    s32 mLeadLiftWaits = 0;
    // (AE, saving them, the Barracks: a lift on the way of the ones he leads, away from the stop they walk onto. 1 leading
    // them to the cell before it (mLiftBoard, the goal for now), 2 bringing the lift to its stop (mLiftStopAt), 3 done)
    // (AE, saving them, the Barracks: all o' ya said to the ones he leads, follow me next, and when; see the ones that stop)
    s32 mAllYaAt = -1;
    s32 mLiftStage = 0;
    s32 mLiftBoard = -1;
    s32 mLiftStopAt = -1;
    s32 mLiftBoardWaits = 0;
    // (and the words to them about it: 1 all o' ya said, at mLiftTalkAt)
    s32 mLiftTalk = 0;
    s32 mLiftTalkAt = 0;
    std::function<bool(s32)> mGoalAfterLift;
    // Lift stops seen without their lift while he was at this, when each lift last came to its stop, and the frames
    // waited for them all to have just come (WalkStep)
    std::set<s32> mLiftAway;
    std::map<s32, s32> mLiftCame;
    s32 mLiftWaits = 0;
    // (the frame watching them began, -1 not yet)
    s32 mLiftWatchFrom = -1;
    // That, from standing: at a run
    bool mRunOn = false;
    // Flying mines that only leave the time for the way on at a run (BombStep)
    bool mRunOnly = false;
    // Flying mines: frames spent watching them and waiting for them, and crouched where one goes over his head
    s32 mBombWatch = 0;
    s32 mBombWait = 0;
    // Up two hoists in one go (Next): frames since the press, the node he hangs from at the end, the waits for the mines hung
    s32 mChain = 0;
    s32 mChainTo = -1;
    s32 mChainWaits = 0;
    // Down a hoist and off the floor under it in one go (Next): frames since the press, the y of that floor, the way off its end, the waits for the mines
    s32 mDescend = 0;
    s32 mDescendFloor = 0;
    bool mDescendLeft = false;
    s32 mDescendWaits = 0;
    // (AE, saving them: a roll and the floor after it only leave the time rolled through (BombStep)
    bool mRollAlong = false;
    // (and that roll on under way: he stays down for it, see GoToTask::Next)
    bool mRollAlongOn = false;
    // (AO: and waiting for their laps to be known before a way they leave no time for is given up)
    s32 mBombUnknownWaits = 0;
    bool mBombDuck = false;
    // Hung from a far edge for the flying mines to go over (HangGap): up when they leave the time
    bool mMineHang = false;
    s32 mMineHangWaits = 0;
    // (hung from a ledge, the frames waited to let go onto a floor a Slig is on)
    s32 mHungDropWaits = 0;
    // (AE, saving them, FeeCo: the ones following split up at a fast drill: 1 told to wait, 2 one of them told to follow again)
    s32 mDrillSplit = 0;
    s32 mDrillSplitWaits = 0;
    s32 mDrillSplitTries = 0;
    bool DrillSplitStep(Bot& bot, const char* where, TaskStep& step);
    // A Slig taken over and walked into a flying mine that is in the way (once a walk)
    std::unique_ptr<Task> mBombSlig;
    bool mBombSligTried = false;
    // The cell he is set to go on from when the mines were out of the way, and until when
    s32 mBombUp = -1;
    u32 mBombUpAt = 0;
    bool BombStep(Bot& bot, s32 cur, const std::vector<s32>& path, std::size_t& stop, std::size_t& roll, TaskStep& step);
    s32 mHangFails = 0;
    // The game's say on when to go (WhenToGo)
    WhenAsk mWhen;
    // Hung under a Slig that stands guard: the frames waited for it to turn its back, and whether that was said
    s32 mHangWaits = 0;
    bool mHangSaid = false;
    // (AE save_all: the way on from the ledge he hangs under, for the Sligs that turn where they stand, TimedSligsClear)
    s32 mHangRestTop = -1;
    std::vector<s32> mHangRest;
    s32 mLiftGlide = 0;
    // AE, saving Mudokons: the screen of a lift's stop last turned back from for its Sligs in the background, and when
    std::map<s32, s32> mLiftFaced;
    // Where the lift was a step ago, and the steps it has stood there between two stops
    s32 mLiftGlideY = -100000;
    s32 mLiftStood = 0;
    s32 mLiftHold = 0;
    // AE, saving them, the Brewery's path 9: the caged Slig whose floor a lift ride passes, timed (ShaftSligHold): seen facing
    // the shaft, the frame it was first seen with its back to it after that, frames waited
    bool mShaftSawFace = false;
    s32 mShaftBackSince = -1;
    s32 mShaftWaits = 0;
    s32 mLeadWaits = 0;
    std::function<bool(s32)> mRefuse;
    // (AO, saving them: one that follows called down off the end of its floor from the floor below: which, the calls so far, when the
    // last was, the wait for it to stand at the end, and where it was last)
    u32 mCallMud = 0;
    u32 mCallNone = 0;
    s32 mCallDowns = 0;
    s32 mCallAt = -1000;
    s32 mCallWaits = 0;
    s32 mCallMudX = 0;
    std::unique_ptr<DisarmTask> mDisarm;
    s32 mDisarms = 0;
    // After a drop with Mudokons in tow: the cell a few on from the ledge to wait in. They only walk off it after
    // Abe when he is more than two cells away, and lose interest if he stands under them for long.
    s32 mAwayNode = -1;
    s32 mAwayTries = 0;
};

} // namespace Bot
