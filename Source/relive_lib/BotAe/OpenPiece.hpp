#pragma once

#include "../Types.hpp"
#include <vector>

namespace BotAe {

struct SligAt;

// AE, saving them: the OPEN PIECE of an errand onto a floor an awake Slig walks (research/ae_mines5_plan.md, sections 5 and 7).
// A piece runs from a safe place (another floor, a hang, a shadow, a car) to the next, and Abe is in the open all of it. The piece
// is let begin only when it is CERTAIN that no Slig of that floor can be on his screen, facing him, before it is over: one owner
// times the whole piece, not parts of it. Pure: the numbers it is given, nothing of the world.
//
// A Slig can only be late. To look at him it has to have its own point on the screen shown (it sees and hears only then), so the
// lower bound for one off the screen is the least time it takes to come on to it by its beat: walk on at the most speed, stand the
// least pause at an end where it turns, walk back. The random part (a stand of 30..59) only adds. One on the screen, or in any
// motion that is not a walk, a stand or a turn at an end (a shot, a word, a run, a slide to a stand), is 0: nothing is certain.
class OpenPiece final
{
public:
    // What a Slig is seen to be doing (not the game's motion numbers: PhaseOf turns those into this)
    enum class Phase
    {
        eWalk,
        // A stand at an end of its beat (its pause), or the stand before a walk begins
        eStand,
        // The turn round at an end of its beat
        eTurn,
        // Anything else: a shot, a word, a run, a slide, a fall: nothing is certain
        eOther,
    };
    struct Slig final
    {
        s32 mX = 0;
        bool mHalf = false;
        bool mFacingLeft = false;
        Phase mPhase = Phase::eOther;
        // The ends of its beat (both 0 when not known: then only that it has to walk on to the screen is certain)
        s32 mLeftEnd = 0;
        s32 mRightEnd = 0;
        // The least it stands at the left end and at the right (0 when not known)
        s32 mPauseLeft = 0;
        s32 mPauseRight = 0;
        // The most it stands at each end, where the bot has it (0 when not known: the least and kPauseSpan then)
        s32 mPauseLeftMax = 0;
        s32 mPauseRightMax = 0;
        // The frames left of the stand it is in, where the game's own timer is read; -1 when not
        s32 mPauseNow = -1;
        // The frames left of the stand where it is before it turns (a Slig that turns where it stands, by its timer), -1 when not read
        s32 mIdleNow = -1;
    };
    // The screen shown: the floor x it covers, [mLo, mHi)
    struct Screen final
    {
        s32 mLo = 0;
        s32 mHi = 0;
        // The x he is at in the open, from the least to the most (0, 0: not given): a Slig on the screen with its back to all of it, standing out
        // a timer that is read, is certain for what is left of it and its turn
        s32 mXa = 0;
        s32 mXb = 0;
    };
    // Never within the horizon
    static const s32 kForever = 1 << 20;
    // The frames a piece has to be shorter than the window by
    static const s32 kMargin = 10;
    // A pause is some number of frames between its least and its least and this more
    static const s32 kPauseSpan = 29;
    // A Slig's walk: 25/9 px a frame at full size (Slig.cpp 811), half of it at half size
    static const s32 kWalkNum = 25;
    static const s32 kWalkDen = 9;
    // A Slig stops about two of its own cells short of the end of its beat's bounds (a cell is 25 px at full size)
    static const s32 kCell = 25;
    // The pieces of a way, in frames from the key press, measured (research/ae_mines5_plan.md section 4, 11a)
    static const s32 kLetDown = 48;   // Down at the hoist to stood on the floor below (92747 to 92796 where the walk begins, trace w150)
    static const s32 kHopDown = 40;   // the hop down to landed and turned round
    static const s32 kFall = 35;
    static const s32 kHoist = 35;
    static const s32 kStep = 25;      // any other edge
    static const s32 kBoardCar = 28;  // Up to in the car (motion 117: out of reach of a bullet and the beam)
    // A piece waited for 4,000 frames with no window: the step fails with its reason, it never goes blind
    static const s32 kNoWindowSteps = 4000;
    // The most frames he stands for the beam before one unit of a piece (OpenPieceGo): a unit that no stand of that many lets go can never go
    static const s32 kBeamStandMost = 400;
    // The turn of a Slig, blind (its stand over, it has not turned to face along its beat yet)
    static const s32 kTurn = 9;
    // The game's Slig motion as a Phase (AE: 0 stand, 1 stand to walk, 2 walking, 5 turn, 18 walk to stand). atEnd: it is by an end of its
    // beat (a stand or a turn between is a walk not begun or a noise's, which is nothing certain: a turn off an end is eOther)
    static Phase PhaseOf(s32 motion, bool atEnd);
    // A Slig of the world, with the ends of its beat as the bot has them (lo >= hi: not known)
    static Slig From(const SligAt& slig, s32 lo, s32 hi);
    // The most frames FramesCertain can be for this Slig in ANY state it can be in (the longest the screen is certain to be clear of it): a
    // piece of more frames than this, and kMargin, can never fit. (Turn taken as it is, the stand at its most: its least and 29.)
    static s32 MostCertain(const Slig& slig, const Screen& screen);
    // Frames a Slig takes to walk px (the fewest: truncated)
    static s32 Walk(s32 px, bool half);
    // The frames Abe takes to walk dx px along a floor (25 px in 9: measured, 2312 to 2287 in 92796..92805)
    static s32 WalkFrames(s32 dx);
    // The frames from now before this Slig can have its own point on the screen and face along it: 0 when it may now
    static s32 FramesCertain(const Slig& slig, const Screen& screen);
    // The least over these (kForever for none)
    static s32 FramesCertain(const std::vector<Slig>& sligs, const Screen& screen);
    // The piece of that many open frames fits: over, with kMargin to spare, before any of them can be on the screen
    static bool Fits(const std::vector<Slig>& sligs, const Screen& screen, s32 openFrames)
    {
        return FramesCertain(sligs, screen) >= openFrames + kMargin;
    }
};

} // namespace BotAe
