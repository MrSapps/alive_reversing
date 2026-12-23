#pragma once

#include "BombCycle.hpp"
#include "GameView.hpp"
#include "NavGraph.hpp"
#include "Pilot.hpp"
#include "World.hpp"
#include "ZWindow.hpp"
#include <map>
#include <string>
#include <vector>

namespace BotAe {

// AO: the ONE owner of the way over a screen with Sligs in the background that shoot into the foreground (research/bgsligs_plan.md,
// section 5; the foot twin of aeb9's FlierFlight::ZCross). It answers, frame by frame, for the way a GoTo is on:
//  - Hold: stay at rest in this stop (his whole box in one cover, or a screen no such Slig can look at);
//  - Go: the leg, from stop to stop, with the stop it ends at. A leg begun is finished: no stop, no turning back, no new plan until at rest
//    on the stop's cell;
//  - None: not its business (no such Slig, no open on the way);
//  - Fail: no window in the longest wait it allows itself (never "at best", never standing for ever).
// A leg goes only when ZWindow says it is certain that no Slig can look at it before it is over (the time the leg takes, and
// kMargin). The old deciders it replaced (GoToTask::ZWatched/ZMove/ZLeap for AO, SligCycle's "none looks as they are now") are gone for AO.
class ZCrossing final
{
public:
    enum class Kind
    {
        eNone,
        eHold,
        eGo,
        eFail,
    };
    struct Answer final
    {
        Kind mKind = Kind::eNone;
        // The cell the leg ends at (Go)
        s32 mStop = -1;
        // Go: the way is flat ground on foot to the stop, and is gone at this gait straight to the stop's cell (Direct); else the task's
        // own way along the path cut at the stop
        bool mDirect = false;
        Gait mGait = Gait::eWalk;
        // Direct: the x the pilot is sent to (the stop's cell, or short of it over a gap)
        s32 mAim = 0;
        // Go: the frames the leg is timed to take
        s32 mFrames = 0;
        // What to say in the log, once ("" for nothing)
        std::string mSay;
        // Go: a flying mine's track is over the leg, and this answer has timed the go against it (RunClearOfMines): the leg is run through to its
        // stop in one piece and the mine code of the task is not asked for it
        bool mMine = false;
    };
    // The frames each kind of edge takes from the pilot's measurements: a walk 9 a cell and 3 to start, a roll 4 a cell, a hop, a fall and
    // a hoist, a running jump at 6.24 px a frame and 4 more. The step over the gap between two screens costs one cell's time, not its
    // pixels (a Slig or Abe walking into the side margin is put onto the next screen in the same frame): gaps are the ends of each
    static s32 EdgeFrames(const NavEdge& e, const NavNode& from, const NavNode& to, const std::vector<std::pair<s32, s32>>& gaps);
    // The pixels of an edge from x1 to x2 that count: those over the gaps between them, less one cell each, are not walked
    // Where the pilot is sent for a leg on foot: the stop's cell, but a walk over the gap between screens counts the gap as one cell
    static s32 AimOf(s32 fromX, s32 stopX, Gait gait, bool direct, const std::vector<std::pair<s32, s32>>& gaps);
    static s32 WalkedPx(s32 x1, s32 x2, const std::vector<std::pair<s32, s32>>& gaps);
    // The cell's width in x, a run's stop (px a run needs to come to rest: measured 5454 to 5510) and the frames to be at rest after it
    static const s32 kCell = 25;
    static const s32 kRunStop = 56;
    static const s32 kRest = 10;
    // The frames a hello and a follow me take, said in the open before a lead (measured: 42879 to 42931)
    static const s32 kTalk = 52;
    // The frames of his turn on the spot before a first step the other way
    static const s32 kTurnFrames = 12;
    // A walking Slig turns this far short of the end of its beat, and its box (half size) is this far to each side of it and this tall
    static const s32 kTurnShort = 14;
    static const s32 kSligHalfBox = 13;
    static const s32 kSligHeight = 19;
    // The frames from the go to his first step of a run (measured: 6702 at +16 from 6609 at 6.24 a frame)
    static const s32 kRunStart = 1;
    // A leg as it is timed: when he is at each node of the way, the stretches he is in the open on one screen, and the gait
    struct Plan final
    {
        // Frames from the go to the arrival at node k of the way (k 0 the start)
        std::vector<s32> mAt;
        std::vector<ZWindow::Piece> mPieces;
        Gait mGait = Gait::eWalk;
        bool mDirect = false;
        s32 mFrames = 0;
    };
    // Times the way path[0..end] (edge indices) at a gait and cuts it into pieces; work: frames he works where it ends, in the open
    // (a UXB's slap; then the way back to where he began is the leg's too). False where the gait cannot be had (a run over under
    // kRunStop + a cell, or a way that is not on foot on one floor)
    static bool PlanLeg(const NavGraph& nav, const std::vector<s32>& path, std::size_t end, Gait gait, const std::vector<std::pair<s32, s32>>& gaps, s32 work, Plan& out);
    // Leading: whether the way (edges, from where the pair begins) is a lead there is any certain leg for against this Slig of the background,
    // at a walk: each stretch of it in the open on a screen its beat reaches must fit some state of the Slig (ZWindow::EverFits). A Mudokon
    // with him is hit by any bullet of a burst begun at ABE, so nothing but "no first sight" passes. True where no stretch of it is watched
    // A run to a cover's stop slides kRunStop on past it: it is no leg if that leaves the cover (Scrabanian Temple 1: the run to 5385 in 5338..5422 fell at 5460)
    // The Sligs of the background that can shoot into the foreground (index: their places in sligs), whether a screen is one they reach, and the one test of a
    // place to stand: a stop (his box in one cover that pins none of them, or a screen none of them reaches)
    static std::vector<const SligAt*> Shooters(const NavGraph& nav, const std::vector<SligAt>& sligs, std::vector<std::size_t>* index);
    static bool Watched(const std::vector<const SligAt*>& shooters, s32 x, s32 camW);
    static bool IsStop(const NavGraph& nav, const std::vector<const SligAt*>& shooters, const NavNode& n);
    static bool RunSlideStaysCovered(const NavGraph& nav, const NavNode& stop, s32 dir);
    static bool LeadEverFits(const NavGraph& nav, const std::vector<s32>& path, const SligAt& slig);
    // Whether a stop is a place his whole box can be at rest in, wholly in one cover
    static bool Covered(const NavGraph& nav, const NavNode& n);
    // The same for a point of the floor: his standing box (22 left, 23 right, 52 tall in px of the game) wholly in one cover
    static bool StandingCovered(const NavGraph& nav, s32 x, s32 y);
    // ... or a box of this many px to each side (game px)
    static bool BoxCovered(const NavGraph& nav, s32 x, s32 y, s32 left, s32 right);
    // The frames from the bot's go to his first step of a run, facing the way (traced: the go at 173142, the first step at 173144, Scrabanian Temple's
    // path 6; the plan's ten goes are first steps, by `bot_do move`, 12 after its command); the other
    // way first, kTurnFrames more
    static const s32 kFirstStep = 2;
    // His box at a run: 22 behind and 23 ahead, 52 tall over his feet (a stand is 53), and 6.24 px a frame; he slows over the last kRunStop
    // before the stop he is sent to
    static const s32 kRunTall = 52;
    static const s32 kStandTall = 53;
    // Whether a mine of the bombs' tracks can touch a standing box at x,y at any place of its lap (such a cell is no stop)
    static bool MineTouchesStand(const BombCycle& bombs, bool half, s32 x, s32 y);
    // ... or the box of a run to x from where it slows (kRunStop before it) on in the direction dir: the stop must be clear of that
    static bool MineTouchesStop(const BombCycle& bombs, bool half, s32 x, s32 y, s32 dir);
    // Whether a mine's track is over the way from x1 to x2 at his height
    static bool MineOnWay(const BombCycle& bombs, bool half, s32 x1, s32 x2, s32 y);
    // Whether a run commanded `delay` frames from now, from x,y to toX, is clear of every mine at each frame: the first step comes kFirstStep
    // frames after the command, then 6.24 a frame, slowing over the last kRunStop, then standing at the stop
    static bool RunClearOfMines(const BombCycle& bombs, bool half, s32 x, s32 y, s32 toX, s32 delay, s32 back = 22, s32 front = 23);
    // The laps a hold lasts before it gives up
    static const s32 kLaps = 4;
    // The cells of the screens' floors, the gaps between them: where the floor of one screen ends and the next begins (x ascending)
    static std::vector<std::pair<s32, s32>> Gaps(const NavGraph& nav);

    // Asked every frame the way is looked at, with the path the GoTo has for its goal from cur. A Go's answer comes with the stop.
    // work: the frames the task works at the way's end if that is in the open (its dwell)
    Answer Ask(const NavGraph& nav, const AbeState& abe, const std::vector<SligAt>& sligs, const std::vector<s32>& path, s32 cur, s32 work = 0, bool leading = false, const BombCycle* bombs = nullptr);
    // (leading: a Mudokon is with him, and every bullet of a burst begun at Abe kills it at its x, with no cover test: only "no first sight" passes a
    // piece, ZWindow::Fits for each, never W6's "seen but covered at the bullet frames"; a run past a Slig that walks is not allowed leading)
    // A leg that goes on past the goal of the task it was begun in (a fall into the open: the way out of there is the leg's too): handed to the
    // next task's ZCrossing, which finishes it (the Bot keeps it between the two)
    struct Leg final
    {
        s32 mStop = -1;
        s32 mStart = 0;
        s32 mFromX = 0;
        s32 mFrames = 0;
        bool mDirect = false;
        s32 mAim = 0;
        Gait mGait = Gait::eWalk;
    };
    Leg Carry() const
    {
        Leg leg;
        if (mCarry && mStop >= 0)
        {
            leg = Leg{mStop, mLegStart, mLegFromX, mLegFrames, mDirect, mAim, mGait};
        }
        return leg;
    }
    void Adopt(const Leg& leg)
    {
        mStop = leg.mStop;
        mLegStart = leg.mStart;
        mLegFromX = leg.mFromX;
        mLegFrames = leg.mFrames;
        mDirect = leg.mDirect;
        mAim = leg.mAim;
        mGait = leg.mGait;
        mCarry = true;
    }
    bool Active() const
    {
        return mStop >= 0;
    }
    s32 Stop() const
    {
        return mStop;
    }
    void Reset()
    {
        mStop = -1;
        mCarry = false;
        mMineLeg = false;
        mHoldSince = -1;
        mHeldWay.clear();
        mSaid.clear();
    }
    // The least stand seen of this Slig, from the first frame of motion 0 to the turn (0 until one has been seen)
    s32 LeastStand(const SligAt& s, s32 index) const;
    // The frames this one has been holding, for the log and "nothing new"
    s32 HeldSince() const
    {
        return mHoldSince;
    }

private:
    struct Watch final
    {
        s32 mX = 0;
        ZWindow::Phase mPhase = ZWindow::Phase::eWalk;
        // The frame it was last asked about, and the one its stand began on (-1: not seen to begin)
        s32 mLast = -1000;
        s32 mStoodSince = -1;
        // Frames in motion 0 of the stand in hand, and the least of the stands seen to the end (-1: none yet)
        s32 mZeroFrames = 0;
        s32 mLeast = -1;
    };
    void Note(const std::vector<SligAt>& sligs, s32 frame);
    s32 StoodFor(const SligAt& s, s32 index, s32 frame) const;

    std::map<s32, Watch> mWatch;
    // Per shooter (its key): the last frame he stood in the open on a screen it reaches. Its burst of that sight is pending until that frame + its delay + 6 +
    // 2 per shot (research/bgsligs_plan.md 9c, rule 16): the bullets of it hit him in any go that is open then
    std::map<s32, s32> mLastOpen;
    s32 mStop = -1;
    bool mCarry = false;
    s32 mLegStart = 0;
    // Where the leg began: a stop within two cells counts as reached only after he has gone three cells or more (the overshoot after a gap)
    s32 mLegFromX = 0;
    s32 mLegFrames = 0;
    bool mDirect = false;
    bool mMineLeg = false;
    s32 mAim = 0;
    Gait mGait = Gait::eWalk;
    // The mines' tracks of the map (what they can ever touch), for a stop asked before the mine is in the world
    BombCycle mGeo;
    const NavGraph* mGeoFor = nullptr;
    std::size_t mGeoNodes = 0;
    s32 mHoldSince = -1;
    // The cell and the frame up to which a leg with no window within one round of the Sligs' beats is the older tactic's (SligCycle's watching from cover), not ZCrossing's
    s32 mHandedCur = -1;
    s32 mHandedUntil = 0;
    s32 mDeadline = 0;
    // The way held for (rule 10, the edges): the cell he was at, the Sligs of those screens and the graph's size when it was begun
    std::vector<s32> mHeldWay;
    // The held way was taken on past the goal of its task (a fall into the open)
    bool mHeldBeyond = false;
    s32 mHeldFrom = -1;
    std::vector<s32> mHeldSligs;
    std::size_t mHeldNodes = 0;
    std::string mSaid;
    // The gaps, worked out for the graph asked about
    const NavGraph* mGapsFor = nullptr;
    std::size_t mGapNodes = 0;
    std::vector<std::pair<s32, s32>> mGaps;
};

} // namespace BotAe
