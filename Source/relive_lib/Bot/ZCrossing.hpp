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

namespace Bot {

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
    static bool Watched(const std::vector<const SligAt*>& shooters, s32 x, s32 camW);
    // The frames from the bot's go to his first step of a run, facing the way (traced: the go at 173142, the first step at 173144, Scrabanian Temple's
    // path 6; the plan's ten goes are first steps, by `bot_do move`, 12 after its command); the other
    // way first, kTurnFrames more
    static const s32 kFirstStep = 2;
    // His box at a run: 22 behind and 23 ahead, 52 tall over his feet (a stand is 53), and 6.24 px a frame; he slows over the last kRunStop
    // before the stop he is sent to
    static const s32 kRunTall = 52;
    static const s32 kStandTall = 53;
    // The laps a hold lasts before it gives up
    static const s32 kLaps = 4;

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
    bool Active() const
    {
        return mStop >= 0;
    }
    s32 Stop() const
    {
        return mStop;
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

} // namespace Bot
