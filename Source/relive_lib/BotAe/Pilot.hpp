#pragma once

#include "GameView.hpp"
#include <string>

namespace BotAe {

enum class Gait : u8
{
    eWalk,
    eRun,
    eSneak,
    eRoll, // crouched: ends crouched
};

// One thing for Abe to do, small enough to be steered by watching what he does
struct Prim final
{
    enum class Kind : u8
    {
        eWait,   // mFrames frames with mBits held
        eMoveTo, // end standing in the grid cell of mX, by mGait
        eFace,   // turn to mFaceLeft
        ePress,  // hold mBits until Abe starts something (at most mFrames frames), then let it play out
        eWalkOff, // walk off the end of the floor to mFaceLeft and land
        eLift,    // on a lift: ride it to the stop at height mX
        eRunJump, // run to mFaceLeft and jump from the cell of mX, until Abe lands or hangs from a ledge
        eRunWell, // run to mFaceLeft at the well whose near side is at mX and into it without stopping: the run is
                  // let go a few pixels short and up held, which takes him in as he slides over it
    };

    Kind mKind = Kind::eWait;
    s32 mX = 0;
    Gait mGait = Gait::eWalk;
    bool mFaceLeft = false;
    u32 mBits = 0;
    s32 mFrames = 0;
    // A move by rolling that is run up to: the cell the roll has to have begun by (0: none). He goes from the
    // run into the roll without stopping.
    s32 mRunUp = 0;
    // A run from a stand that ends in a slide: let go of, he slides two cells from the next cell but one and
    // stands (measured: four cells in 27 frames, six in 35, against 40 and more walked). For a number of cells
    // that is even and at least four, with nothing to wait for on the way.
    bool mSlide = false;
    // A run begun with as few as five cells to go (one run, four stopping), not six: with a flying Slig after him.
    // A lift ride (eLift): the rope let go 20 short of the stop from the first, not only once carried past it
    bool mKeen = false;
    // A fall or a well: the buttons of the move after it, held as he lands. Both games go from the landing
    // straight into a walk or a run when a direction is held as his feet touch, and skip the rest of it.
    u32 mAfter = 0;
    // A press held on through this many moves in a row (a hop after hop): let go once the last has begun. "Stand
    // beside the first mine, and hold the hop button to triple-jump over all of them" (Bonewerkz' fifth annex).
    s32 mRepeat = 1;
    // A walk off the end of the floor that is a run through this many falls without a stop, done as he lands
    // from the last of them still running (0: a walk off one edge). With something after him on the floor he
    // comes down on: measured in the Mudomo vaults' path 7, from 1187,1400 down two ledges to 1345,1520 in 34
    // frames, against 100 and more a ledge at a time.
    s32 mRunOff = 0;
    // (and done as he is caught hung from an edge he goes past: GoToTask::HangGap)
    bool mToHang = false;
    // A roll that ends in a run: the run button again once he is past the last cell of it, so that the roll
    // comes up into the run at its end, and done as he runs (no stop to crouch and stand up)
    bool mRunOut = false;
    // A running jump: where the next ones take off, on at a run from each landing (0: none)
    s32 mX2 = 0;
    s32 mX3 = 0;
    s32 mX4 = 0;
    // A roll from where down is the way to climb down a hoist: he walks at the low ceiling instead, and both
    // games duck him under it (a wall at his head and none at his knees, where his walk starts)
    bool mWalkIn = false;
    // A walk off where he can stand idle with no floor under him (stopped right at its end, BaseAliveGameObjectCollisionLine
    // gone): not in the air until he moves. Mines path 2, at 3524,1680 after the Slig set off the mine below: the walk
    // off was taken to have begun, and ended, before a press.
    bool mIdleOffLine = false;
    // A walk off (eWalkOff): the farthest it may walk looking for the edge (0: 60)
    s32 mWalkMax = 0;

    static Prim Wait(s32 frames, u32 bits = 0);
    static Prim MoveTo(s32 x, Gait gait = Gait::eWalk);
    static Prim RunRoll(s32 rollByX, s32 x);
    static Prim Face(bool left);
    static Prim Press(u32 bits, s32 maxFrames = 12);
    static Prim WalkOff(bool left);
    static Prim RunJump(s32 takeoffX, bool left);
    static Prim RunWell(s32 nearSideX, bool left);
    static Prim Lift(s32 y);
    std::string Text() const;
};

enum class PilotStatus : u8
{
    eRunning,
    eDone,
    eFailed,
};

// How far Abe goes on after the button is let go, per game: measured, see BOT_DESIGN.md
struct Kinematics final
{
    // From the walk loop's last decision frame to standing still, in grid cells x2
    s32 mWalkStop2 = 2;
    s32 mSneakStop2 = 2;
    // A run is left for a walk this many cells x2 before the target
    s32 mRunLeave2 = 8;
    // The distance in px (cell kCell) from which a Prim by run really runs: Pilot::StepMoveTo walks a shorter one (dist2 > mRunLeave2*grid2/2 + grid2)
    s32 RunFromPx(s32 cell) const
    {
        return (mRunLeave2 / 2 + 1) * cell;
    }
};

// Turns a Prim into pad buttons, a frame at a time
class Pilot final
{
public:
    void Start(const Prim& prim, const AbeState& abe);
    // The buttons to hold for the next frame
    PilotStatus Step(const AbeState& abe, u32& bits);
    const std::string& Why() const
    {
        return mWhy;
    }
    // (the prim failed because nothing happened when it was pressed)
    bool NoReaction() const
    {
        return mNoReaction;
    }
    const Prim& Current() const
    {
        return mPrim;
    }
    // The prim has had its first frame: a button act that has begun is let play out, never split by a hold and resumed later
    bool Begun() const
    {
        return mFrames > 0 || mPhase > 0;
    }

    Kinematics mKin;

private:
    PilotStatus Fail(const char* why);
    PilotStatus StepPrim(const AbeState& abe, u32& bits);
    PilotStatus StepMoveTo(const AbeState& abe, u32& bits);
    PilotStatus StepPress(const AbeState& abe, u32& bits);
    PilotStatus StepWalkOff(const AbeState& abe, u32& bits);
    PilotStatus StepRoll(const AbeState& abe, u32& bits);
    bool LandsInto(const AbeState& abe, u32& bits);
    PilotStatus StepRunJump(const AbeState& abe, u32& bits);
    PilotStatus StepRunWell(const AbeState& abe, u32& bits);
    PilotStatus StepLift(const AbeState& abe, u32& bits);

    Prim mPrim;
    s32 mFrames = 0;
    s32 mPhase = 0;
    // The buttons of the frame before (Step: held on over a camera change while he rides)
    u32 mHeld = 0;
    // (a move to with its next move held as he stands there: Prim::mAfter; held, then he is off into it)
    static const s32 kAfterHeld = 100;
    static const s32 kAfterGone = 101;
    s32 mStill = 0;
    bool mSliding = false;
    bool mRolled = false;
    // Seen off the ground in this prim
    bool mAired = false;
    // (ePress with mRepeat: in the air now, and the landings so far)
    bool mUp = false;
    s32 mLandings = 0;
    s32 mStartX = 0;
    s16 mStartMotion = 0;
    s32 mLastX = 0;
    s32 mStuck = 0;
    // (AO: frames he was busy and didn't move, which aren't counted stuck at first: a door played out)
    s32 mBusy = 0;
    // (frames up held in a row with him still crouched: he can't stand there, a low ceiling)
    s32 mCrouchUp = 0;
    std::string mWhy;
    bool mNoReaction = false;
};

} // namespace BotAe
