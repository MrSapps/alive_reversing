#pragma once

#include "../Types.hpp"
#include "World.hpp"
#include <utility>
#include <vector>

namespace BotAe {

// How many frames it is CERTAIN that a Slig of the background cannot look at a leg of Abe's way (AO and AE; research/bgsligs_plan.md,
// section W). Pure: the numbers it is given, nothing of the world, no state.
//
// A Slig can only be late. To look at his x it has to be on the screen shown, facing a place of the leg, and not turning (W1); a seen
// state fixes the least time that takes: walk on at the most speed to the end of its beat ahead, stand there the least pause (less
// what it was seen to stand already), turn, and walk back. The random part (the stand, 30..59 frames) only adds. So the result is a
// true lower bound, and a leg of that many frames less a margin cannot be seen.
// It is void (0 frames) when a Slig is in any other motion than walking, standing, turning and the shoot motion: a shot, a word, a run.
class ZWindow final
{
public:
    // What a Slig is seen to be doing (not the game's motion numbers: Phase turns those into this)
    enum class Phase
    {
        eWalk,
        // Standing out its pause at an end of its beat, facing outward (or the stand in between that makes no difference)
        eStand,
        eTurn,
        eShoot,
        // A shot, a word, a run, a fall: nothing is certain
        eOther,
    };
    struct Slig final
    {
        s32 mX = 0;
        bool mFacingLeft = false;
        Phase mPhase = Phase::eWalk;
        // The ends of its beat (where it turns; both 0 when not known: then nothing is certain)
        s32 mLeftEnd = 0;
        s32 mRightEnd = 0;
        // The least it stands at the left end and at the right, and the most (a pause is some number between: AO 30..59; the most 0 when
        // not known: then the span of AO's)
        s32 mPauseLeft = 0;
        s32 mPauseRight = 0;
        s32 mPauseLeftMax = 0;
        s32 mPauseRightMax = 0;
        // The least frames in motion 0 this Slig has been SEEN to stand at an end of its beat (0 until one has been seen): the data's pause
        // is not used, it begins while the Slig still walks on to its stand
        s32 mLeastStand = 0;
        // Frames it has been seen standing at the end it is at (AO), or -1
        s32 mStoodFor = -1;
        // The frames left of its stand where the game's own timer is read (AE's mPauseLeftNow), or -1
        s32 mPauseLeftNow = -1;
    };
    // The leg: his x from the first frame his box is not wholly in a cover to the one he is at rest wholly in one (xa <= xb), and the
    // floor x of the screens it shows: the Slig has to be on one of them to look
    struct Leg final
    {
        s32 mXa = 0;
        s32 mXb = 0;
        s32 mScreenLo = 0;
        s32 mScreenHi = 0;
    };
    // The numbers of the game: its speed in hundredths of a pixel a frame (the most; AO half size 1.45, the bot's AE figure 1.6) and
    // the frames of its turn (blind)
    struct Params final
    {
        s32 mSpeed100 = 150;
        s32 mTurn = 9;
        // Where a Slig that walks off the floor of one screen is put on the next in the same frame (AO's MapFollowMeAO: the margin between
        // screens costs 0 frames): (from, to) in x, the ends of the gap, in ascending order. Empty: one floor.
        std::vector<std::pair<s32, s32>> mGaps;
    };
    // A piece of a leg: one stretch of frames [mT0, mT1] counted from the go in which his box is not wholly in a cover, on one screen
    // (the floor x of that screen), with his x range there. A Slig is asked about a piece only (it matters while it and he are on
    // the same screen and he is in the open)
    struct Piece final
    {
        s32 mXa = 0;
        s32 mXb = 0;
        s32 mScreenLo = 0;
        s32 mScreenHi = 0;
        s32 mT0 = 0;
        s32 mT1 = 0;
        // Where he is when: (frame from the go, left edge of his box, right edge) at the nodes of the way over it, in time order (a cell of
        // the cover beside it counts with no box: it is wholly in it). A Slig facing one way sees him only
        // while he is on that side of it, so what counts is his x over the frames it can look in, not the whole piece's. Empty: the
        // whole of [mXa, mXb] throughout
        struct Mark final
        {
            s32 mT = 0;
            s32 mLo = 0;
            s32 mHi = 0;
        };
        std::vector<Mark> mTrack;
    };
    // The most a Slig can be late on its fastest schedule: a pause begun is 29 more at most (AO's 30..59), 4 % of the time (its true
    // speed is 1.447 against the 1.5 taken) and 2
    static const s32 kPauseSpan = 29;
    // Never within the horizon
    static const s32 kForever = 1 << 20;
    static const s32 kHorizon = 6000;
    // The frames a leg has to be shorter than the window by
    static const s32 kMargin = 10;
    // The frames from the end of a Slig's z delay to its first bullet (AO: the shoot motion's frame 7, measured 15 + 6 = 21 to the first)
    static const s32 kBulletLag = 6;
    // The px a bullet has to clear his box by before it is counted a miss (the aim is the game's own, the frames and boxes are the bot's)
    static const s32 kAimMargin = 8;
    // The frames a Slig is taken to see him before the bot's timing says (its steps are estimates, a run's start is one frame)
    static const s32 kStartSlack = 1;

    static Params ParamsFor(bool ae)
    {
        return ae ? Params{160, 9} : Params{150, 9};
    }
    // The game's motion number as a Phase. atEnd: it is by an end of its beat (a stand between is a walk that has not begun)
    static Phase PhaseOf(bool ae, s32 motion, bool atEnd);
    // A Slig the bot saw: stoodFor as in Slig. (AE: its timer is read.) atEnd is worked out from its beat.
    static Slig From(const SligAt& s, bool ae, s32 stoodFor);

    // x without the gaps (what a Slig walks), and back
    static s32 ToU(s32 x, const Params& p);
    static s32 ToX(s32 u, const Params& p);
    // The frames from now before this Slig can look at the leg: 0 when it looks (or may) now
    static s32 FramesCertain(const Slig& slig, const Leg& leg, const Params& p);
    // W6: whether a burst of this Slig, begun at a frame it can first see him, can find him in the open. Its fastest schedule from what is
    // seen (walk on to the end, stand the least, turn, walk back) is walked frame by frame; the state of frame t can come at any real frame
    // from t to t + (29 for each pause begun by t whose length is not read) + 4 % of t + 2. At each frame it looks at him in the open (the
    // pieces: where he is when) the burst is fired from that sight on: shots bullets, the first shootDelay + kBulletLag frames after and
    // one every 2, each aimed as the game aims it (a piece with a track of his x: the bullet is a miss if it is more than kAimMargin from his
    // box). The result is true when he is in the open on its screen at one of those frames and a bullet can find him. It is true at once for a Slig in its
    // shoot motion with a piece begun, and when nothing of it is known. The pieces are all of the leg.
    static bool MayHit(const Slig& slig, const std::vector<Piece>& pieces, const Params& p, s32 shootDelay, s32 shots);
    // The least over these (kForever for none)
    static s32 FramesCertain(const std::vector<Slig>& sligs, const Leg& leg, const Params& p);
    // The leg of that many frames fits: it is over, with kMargin to spare, before any of them can look
    static bool Fits(const std::vector<Slig>& sligs, const Leg& leg, const Params& p, s32 legFrames)
    {
        return FramesCertain(sligs, leg, p) >= legFrames + kMargin;
    }
    // Whether there is ANY state this Slig can be in (where on its beat, facing which way, walking or standing out its pause at an end, the
    // pause just begun) from which the leg of legFrames is certain not to be looked at (Fits). Pure, from the ends of its beat and its pauses
    // only (beat.mX, its facing and phase are not read). False when its beat is not known: nothing is certain of it then. Leading, a Mudokon
    // beside him that no first sight may find, this is the question: where it is never, the Slig has to be gone first.
    static bool EverFits(const Slig& beat, const Leg& leg, const Params& p, s32 legFrames);
    // The least a wait for a leg can be counted from this: 0 (the Slig is void or looks), else the same
    static bool Void(const Slig& slig)
    {
        return slig.mPhase == Phase::eOther;
    }
};

} // namespace BotAe
