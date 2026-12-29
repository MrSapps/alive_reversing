#include "Pilot.hpp"
#include <cstdlib>

namespace Bot {

Prim Prim::Wait(s32 frames, u32 bits)
{
    Prim p;
    p.mKind = Kind::eWait;
    p.mFrames = frames;
    p.mBits = bits;
    return p;
}

Prim Prim::MoveTo(s32 x, Gait gait)
{
    Prim p;
    p.mKind = Kind::eMoveTo;
    p.mX = x;
    p.mGait = gait;
    return p;
}

Prim Prim::RunRoll(s32 rollByX, s32 x)
{
    Prim p = MoveTo(x, Gait::eRoll);
    p.mRunUp = rollByX;
    return p;
}

Prim Prim::Face(bool left)
{
    Prim p;
    p.mKind = Kind::eFace;
    p.mFaceLeft = left;
    return p;
}

Prim Prim::Press(u32 bits, s32 maxFrames)
{
    Prim p;
    p.mKind = Kind::ePress;
    p.mBits = bits;
    p.mFrames = maxFrames;
    return p;
}

Prim Prim::WalkOff(bool left)
{
    Prim p;
    p.mKind = Kind::eWalkOff;
    p.mFaceLeft = left;
    return p;
}

Prim Prim::RunJump(s32 takeoffX, bool left)
{
    Prim p;
    p.mKind = Kind::eRunJump;
    p.mX = takeoffX;
    p.mFaceLeft = left;
    return p;
}

Prim Prim::Lift(s32 y)
{
    Prim p;
    p.mKind = Kind::eLift;
    p.mX = y;
    return p;
}

std::string Prim::Text() const
{
    switch (mKind)
    {
        case Kind::eWait:
            return "wait " + std::to_string(mFrames) + (mBits ? " bits=" + std::to_string(mBits) : "");
        case Kind::eMoveTo:
            return std::string(mGait == Gait::eRun ? "run" : mGait == Gait::eSneak ? "sneak" : mGait == Gait::eRoll ? "roll" : "walk") + " to " + std::to_string(mX);
        case Kind::eFace:
            return mFaceLeft ? "face left" : "face right";
        case Kind::ePress:
            return "press " + std::to_string(mBits);
        case Kind::eWalkOff:
            return mFaceLeft ? "walk off left" : "walk off right";
        case Kind::eLift:
            return "lift to " + std::to_string(mX);
        case Kind::eRunJump:
            return std::string("run jump ") + (mFaceLeft ? "left" : "right") + " from " + std::to_string(mX);
        case Kind::eRunWell:
            return std::string("run ") + (mFaceLeft ? "left" : "right") + " into the well at " + std::to_string(mX);
    }
    return "?";
}

void Pilot::Start(const Prim& prim, const AbeState& abe)
{
    mPrim = prim;
    mFrames = 0;
    mPhase = 0;
    mStill = 0;
    mSliding = false;
    mRolled = false;
    mAired = false;
    mUp = false;
    mLandings = 0;
    mStuck = 0;
    mBusy = 0;
    mCrouchUp = 0;
    mStartX = abe.mX;
    mLastX = abe.mX;
    mStartMotion = abe.mMotion;
    mWhy.clear();
}

PilotStatus Pilot::Fail(const char* why)
{
    mWhy = why;
    return PilotStatus::eFailed;
}

PilotStatus Pilot::Step(const AbeState& abe, u32& bits)
{
    const PilotStatus status = StepPrim(abe, bits);
    // (AO, riding: the buttons of the frame before held on while the camera changes, as the steps let go of them then.
    // The beast reads the pad on every frame of the change, and let go its run slides to a stop: Paramonia's path 2,
    // ridden at a run onto the screen of the Slig in the background at 4373, it stopped at 4433 short of the gap, and
    // stopped there it was shot, over and over. "Don't stop or even pause or you will be dead.")
    if (abe.mRiding && abe.mTransition && bits == 0 && status == PilotStatus::eRunning)
    {
        bits = mHeld;
    }
    mHeld = bits;
    return status;
}

PilotStatus Pilot::StepPrim(const AbeState& abe, u32& bits)
{
    bits = 0;
    if (!abe.mValid)
    {
        return Fail("no abe");
    }
    if (abe.mMove == Move::eDead)
    {
        return Fail("dead");
    }
    mFrames++;

    switch (mPrim.mKind)
    {
        case Prim::Kind::eWait:
            if (mFrames > mPrim.mFrames)
            {
                return PilotStatus::eDone;
            }
            bits = mPrim.mBits;
            return PilotStatus::eRunning;

        case Prim::Kind::eFace:
            if (abe.mTransition)
            {
                return PilotStatus::eRunning;
            }
            if (abe.mMove == Move::eIdle || abe.mMove == Move::eCrouch)
            {
                if (abe.mFacingLeft == mPrim.mFaceLeft)
                {
                    return PilotStatus::eDone;
                }
                // A tap: holding it on would start a walk
                if (mPhase == 0)
                {
                    bits = mPrim.mFaceLeft ? Btn::eLeft : Btn::eRight;
                    mPhase = 1;
                }
                else
                {
                    mPhase = 0;
                }
            }
            if (mFrames > 120)
            {
                return Fail("turn timed out");
            }
            return PilotStatus::eRunning;

        case Prim::Kind::eMoveTo:
            return StepMoveTo(abe, bits);

        case Prim::Kind::ePress:
            return StepPress(abe, bits);

        case Prim::Kind::eWalkOff:
            return StepWalkOff(abe, bits);

        case Prim::Kind::eRunJump:
            return StepRunJump(abe, bits);
        case Prim::Kind::eRunWell:
            return StepRunWell(abe, bits);

        case Prim::Kind::eLift:
            return StepLift(abe, bits);
    }
    return Fail("unknown prim");
}

PilotStatus Pilot::StepRoll(const AbeState& abe, u32& bits)
{
    const s32 grid2 = abe.Grid2();
    const s32 dx = mPrim.mX - abe.mX;
    const s32 dist2 = std::abs(dx) * 2;
    const bool left = dx < 0;
    const u32 dirBit = left ? Btn::eLeft : Btn::eRight;
    const bool there = dist2 * 2 <= grid2;
    // (AO: a cell in a screen's void, past its edge, as StepMoveTo has it: rolled into, it puts him on the next screen, and
    // over there is as far as it goes. The Stock Yards' way back, path 4: a roll to 3312 went on to 2663 on the next screen,
    // rolled back for 3312 to 3337, and so to and fro until a mine had him. At the edge on this screen he rolls on over it.)
    bool edge = false;
    if (GetGameType() == GameType::eAo)
    {
        const s32 camX = (mPrim.mX >= 0 ? mPrim.mX / 1024 : (mPrim.mX - 1023) / 1024) * 1024;
        const s32 local = mPrim.mX - camX;
        const s32 abeLocal = abe.mX - camX;
        edge = (local < 256 && abeLocal < 0 && abeLocal >= -1024) || (local > 624 && abeLocal >= 1024 && abeLocal < 2048);
        // (once rolled: before that he is on the screen before it, not over past it. The Paramonian Temple's path 6, a roll
        // from 590 to 1264, the first cell of the next screen: taken as done at 590, stood there for good.)
        edge = edge && mRolled;
    }

    if (mFrames > 1500)
    {
        return Fail("roll timed out");
    }
    // (as he comes out of a door or a well he takes no key: he stands still there, and nothing holds him up)
    const bool noKeyYet = mStuck == 0 && abe.mMove == Move::eBusy;
    if (abe.mX == mLastX && !noKeyYet)
    {
        mStuck++;
    }
    else
    {
        mStuck = 0;
        mLastX = abe.mX;
    }

    // The run-up: the roll button is looked for as the run reaches each cell (Abe's run loop), and he goes
    // down into the roll from there
    if (mPrim.mRunUp != 0 && !mRolled)
    {
        const s32 toRoll2 = (mPrim.mRunUp - abe.mX) * (left ? -1 : 1) * 2;
        // (in Exoddus who crouches on a ledge climbs down from it: a cell or two before where he is to roll he walks there first)
        const bool stands = abe.mMove == Move::eIdle || abe.mMove == Move::eWalk || abe.mMove == Move::eTurn;
        if (GetGameType() == GameType::eAe && stands && toRoll2 * 2 > grid2 && toRoll2 < grid2 * 2)
        {
            bits = dirBit;
            return mStuck > 40 ? Fail("blocked") : PilotStatus::eRunning;
        }
        if (abe.mMove == Move::eRoll || abe.mMove == Move::eCrouch || toRoll2 < grid2 * 2)
        {
            mRolled = true;
        }
        else if (abe.mMove == Move::eRun)
        {
            bits = dirBit | Btn::eRun;
            if (abe.mFacingLeft == left && toRoll2 <= grid2 * 3)
            {
                bits |= Btn::eFartOrRoll;
            }
            return PilotStatus::eRunning;
        }
        else if (abe.mMove == Move::eIdle || abe.mMove == Move::eWalk || abe.mMove == Move::eTurn)
        {
            if (mStuck > 40)
            {
                return Fail("blocked");
            }
            bits = dirBit | Btn::eRun;
            return PilotStatus::eRunning;
        }
        else
        {
            return PilotStatus::eRunning;
        }
    }

    // (a roll on off the edge of a drop, with the next move held as he lands: done once he is off into it)
    if (mPrim.mAfter != 0 && mRolled)
    {
        if (LandsInto(abe, bits))
        {
            return PilotStatus::eDone;
        }
        if (mAired)
        {
            return mStuck > 300 ? Fail("stuck") : PilotStatus::eRunning;
        }
    }

    switch (abe.mMove)
    {
        case Move::eIdle:
            if ((there && !mPrim.mEndsLow) || edge)
            {
                return PilotStatus::eDone;
            }
            // The key that crouches, as a tap (or at the low ceiling, which ducks him). In AO that is a key of its own: down on a ledge climbs down from
            // it, and down on a lift takes the rope. In AE the key of the roll farts where he stands
            if (mPhase == 0)
            {
                const u32 crouch = GetGameType() == GameType::eAo ? Btn::eFartOrRoll : Btn::eDown;
                bits = mPrim.mWalkIn && crouch == Btn::eDown ? dirBit : crouch;
            }
            mPhase = 1 - mPhase;
            return PilotStatus::eRunning;

        case Move::eCrouch:
            if (there || edge)
            {
                return ++mStill >= 2 ? PilotStatus::eDone : PilotStatus::eRunning;
            }
            mStill = 0;
            if (mStuck > 60)
            {
                return Fail("blocked");
            }
            // Turns first if he faces the other way, then rolls
            bits = dirBit;
            return PilotStatus::eRunning;

        case Move::eRoll:
            mRolled = true;
            // (out of it at a run: Prim::mRunOut)
            if (mPrim.mRunOut && mPrim.mFaceLeft == abe.mFacingLeft && dist2 * 2 <= grid2)
            {
                mPhase = 2;
            }
            if (mPrim.mRunOut && mPhase == 2)
            {
                bits = (abe.mFacingLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun;
                return PilotStatus::eRunning;
            }
            // He stops on the next cell after the button is let go
            if (abe.mFacingLeft == left && dist2 * 4 > grid2 * 5 && !edge)
            {
                bits = dirBit;
            }
            return PilotStatus::eRunning;

        case Move::eRun:
            if (mPrim.mRunOut && mPhase == 2)
            {
                bits = (abe.mFacingLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun;
                return PilotStatus::eDone;
            }
            // Already at a run that way (out of a landing with the way held): down into the roll from it
            if (abe.mFacingLeft == left && !there)
            {
                bits = dirBit | Btn::eRun | Btn::eFartOrRoll;
            }
            return PilotStatus::eRunning;

        default:
            if (mStuck > 300)
            {
                return Fail("stuck");
            }
            return PilotStatus::eRunning;
    }
}

PilotStatus Pilot::StepLift(const AbeState& abe, u32& bits)
{
    if (abe.mTransition)
    {
        return PilotStatus::eRunning;
    }
    if (mFrames > 2000)
    {
        return Fail("lift timed out");
    }
    const s32 dy = mPrim.mX - abe.mY;
    if (std::abs(dy) <= 3)
    {
        // There: he lets go of the rope by himself
        if (abe.mMove == Move::eIdle)
        {
            return ++mStill >= 2 ? PilotStatus::eDone : PilotStatus::eRunning;
        }
        return PilotStatus::eRunning;
    }
    mStill = 0;
    // Carried past it: a stop between the ends, which the lift does not stop at while the rope is pulled (Abe.cpp,
    // MoveLiftUpOrDown: the buttons are looked at on two frames of the pull, some 20 apart at 4 a frame).
    // With nothing held on one of those within 25 of the stop the lift comes to it by itself (LiftPoint.cpp,
    // eMiddleFloor). So from then on the rope is let go 20 from it. (The Mudomo vault's path 4, where he went up
    // and down past the stop at 680 for 1,500 frames.)
    const s32 side = dy < 0 ? -1 : 1;
    // (keen: let go 20 from it from the first: RescueTask::DrillRide's ride back to a stop between the ends)
    if (mPhase == 0 && mPrim.mKeen)
    {
        mPhase = 1;
        mStartX = 0;
    }
    if (mPhase == 0 && (mLastX == 1 || mLastX == -1) && mLastX != side && std::abs(dy) < 40)
    {
        mPhase = 1;
        mStartX = 0;
    }
    mLastX = side;
    if (mPhase == 1 && std::abs(dy) <= 20)
    {
        // (stood still short of it for a second: a pull more)
        mStartX = abe.mMove == Move::eLiftIdle ? mStartX + 1 : 0;
        if (mStartX < 30)
        {
            return PilotStatus::eRunning;
        }
        mStartX = 0;
    }
    if (abe.mMove == Move::eIdle && ++mStuck > 40)
    {
        return Fail("no lift here");
    }
    bits = dy < 0 ? Btn::eUp : Btn::eDown;
    return PilotStatus::eRunning;
}

PilotStatus Pilot::StepRunWell(const AbeState& abe, u32& bits)
{
    // Both games: Abe::RunTryEnterWell, from the fifth frame of the slide he stops a run with, if up is held and he
    // is in the well's box. The run can only be stopped at two frames of its sixteen (4 and 12, in AE's
    // Motion_33_RunLoop: 50 pixels apart), and the slide then takes him on: measured, 6 pixels to where it starts,
    // 21 more by its fifth frame and 45 by its last. So the way to run is let go of before the one of those frames
    // that puts the slide over the well.
    if (abe.mTransition)
    {
        return PilotStatus::eRunning;
    }
    const s32 dir = mPrim.mFaceLeft ? -1 : 1;
    const s32 nearSide = mPrim.mX;
    // (half his size in the background: half the well, half the run, half the slide)
    const s32 half = abe.mHalfScale ? 2 : 1;
    const s32 farSide = mPrim.mX + dir * 25 / half;
    if (mPhase == 0)
    {
        if (mFrames > 300)
        {
            return Fail("never got to the well");
        }
        bool letGo = false;
        // The run loop is AE's motion 33 and AO's 35 (AE's 35 is no run, AO's 33 is the running jump's middle);
        // AO's stops at the same two frames. Measured in the Scrabanian Temple's path 9, the well at 1354: with only
        // AE's number AO let go as he got to the well, and the slide took him 25 pixels past it.
        if (abe.mMove == Move::eRun && (abe.mMotion == 33 || abe.mMotion == 35))
        {
            const s32 af = abe.mAnimFrame;
            const s32 frames = af <= 4 ? 4 - af : af <= 12 ? 12 - af : 20 - af;
            // Where the slide would start if the run were stopped at the next frame it can be
            const s32 start = abe.mX + dir * (624 * (frames + 1) / 100) / half;
            letGo = (start - (nearSide - dir * 42 / half)) * dir >= 0 && (start - (farSide - dir * 24 / half)) * dir <= 0;
        }
        else if ((abe.mX - (nearSide - dir * 12 / half)) * dir >= 0)
        {
            // (not in a run by the time he is there: up as he stands in it does it too)
            letGo = true;
        }
        if (letGo)
        {
            mPhase = 1;
            mFrames = 0;
            bits = Btn::eUp;
            return PilotStatus::eRunning;
        }
        bits = (mPrim.mFaceLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun;
        return PilotStatus::eRunning;
    }
    if (mPhase == 1)
    {
        bits = Btn::eUp;
        if (abe.mMove == Move::eBusy || abe.mMove == Move::eAir)
        {
            mPhase = 2;
            mFrames = 0;
        }
        else if (mFrames > 60)
        {
            return Fail("slid past the well");
        }
        return PilotStatus::eRunning;
    }
    if (mFrames > 600)
    {
        return Fail("did not come out of the well");
    }
    return abe.Settled() && mFrames > 4 ? PilotStatus::eDone : PilotStatus::eRunning;
}

PilotStatus Pilot::StepRunJump(const AbeState& abe, u32& bits)
{
    if (abe.mTransition)
    {
        return PilotStatus::eRunning;
    }
    const u32 dirBit = mPrim.mFaceLeft ? Btn::eLeft : Btn::eRight;
    // How far the take-off cell is ahead
    const s32 ahead = mPrim.mFaceLeft ? abe.mX - mPrim.mX : mPrim.mX - abe.mX;
    if (mPhase == 0)
    {
        if (abe.mMove == Move::eAir)
        {
            mPhase = 1;
            mFrames = 0;
            return PilotStatus::eRunning;
        }
        if (mFrames > 200)
        {
            return Fail("no run up");
        }
        if (ahead < -abe.Grid2())
        {
            // Past it and still on the floor: stop
            return abe.Settled() ? Fail("missed the jump") : PilotStatus::eRunning;
        }
        // With a roll on the way (mRunUp: a cell before where it is to begin): down into it from the run, on at a
        // roll with only the way held, and with the run button again over the last two cells, so that the roll
        // comes up into the run where it ends, at the take-off (a roll goes two cells at a time). Measured in the
        // Mudomo trial: run from 2137, rolled from 2312 under the rocks at 2375, up at 2462 and off.
        if (mPrim.mRunUp != 0)
        {
            const s32 toRoll2 = (mPrim.mRunUp - abe.mX) * (mPrim.mFaceLeft ? -1 : 1) * 2;
            if (abe.mMove == Move::eRoll || abe.mMove == Move::eCrouch)
            {
                mRolled = true;
                bits = dirBit | (ahead * 2 <= abe.Grid2() * 5 / 2 ? static_cast<u32>(Btn::eRun) : 0u);
                return PilotStatus::eRunning;
            }
            if (!mRolled && abe.mMove == Move::eRun && abe.mFacingLeft == mPrim.mFaceLeft && toRoll2 <= abe.Grid2() * 3)
            {
                bits = dirBit | Btn::eRun | Btn::eFartOrRoll;
                return PilotStatus::eRunning;
            }
        }
        bits = dirBit | Btn::eRun;
        // The run looks for the hop button as it reaches each cell: asked for only on the last stretch before
        // the take-off cell, so he doesn't jump a cell early
        if (abe.mMove == Move::eRun && ahead * 2 <= abe.Grid2() * 2 / 3)
        {
            bits |= Btn::eHop;
        }
        return PilotStatus::eRunning;
    }
    if (mFrames > 600)
    {
        return Fail("did not land");
    }
    // (on at a run from where he comes down: Prim::mRunOut. The way and the run button held through the landing
    // keep him running; let go, he slides to a stop, which with Paramites a cell behind is the end of him.)
    if (mPrim.mX2 != 0)
    {
        // (and into the next jump from the run he lands in)
        bits = dirBit | Btn::eRun;
        if (abe.mOnGround && abe.mMove == Move::eRun && mFrames > 3)
        {
            mPrim.mX = mPrim.mX2;
            mPrim.mX2 = mPrim.mX3;
            mPrim.mX3 = mPrim.mX4;
            mPrim.mX4 = 0;
            mPhase = 0;
            mFrames = 0;
        }
        return PilotStatus::eRunning;
    }
    if (mPrim.mRunOut)
    {
        bits = dirBit | Btn::eRun;
        if (abe.mOnGround && abe.mMove == Move::eRun && mFrames > 3)
        {
            return PilotStatus::eDone;
        }
    }
    if (abe.Settled())
    {
        if (++mStill >= 2)
        {
            return PilotStatus::eDone;
        }
    }
    else
    {
        mStill = 0;
    }
    return PilotStatus::eRunning;
}

PilotStatus Pilot::StepMoveTo(const AbeState& abe, u32& bits)
{
    if (abe.mTransition)
    {
        return PilotStatus::eRunning;
    }
    if (mPrim.mGait == Gait::eRoll)
    {
        return StepRoll(abe, bits);
    }
    // (there, with the next move's buttons held: on through the turn the game puts first, done once he is into it)
    if (mPhase == kAfterHeld || mPhase == kAfterGone)
    {
        if (mFrames > 3000)
        {
            return Fail("move timed out");
        }
        if (mPhase == kAfterHeld && (abe.mMove == Move::eIdle || abe.mMove == Move::eTurn))
        {
            bits = mPrim.mAfter;
            return PilotStatus::eRunning;
        }
        // (and on until he stands again where it took him: up on the ledge)
        mPhase = kAfterGone;
        return abe.Settled() ? PilotStatus::eDone : PilotStatus::eRunning;
    }

    const s32 grid2 = abe.Grid2();
    const s32 dx = mPrim.mX - abe.mX;
    const s32 dist2 = std::abs(dx) * 2;
    const bool left = dx < 0;
    const u32 dirBit = left ? Btn::eLeft : Btn::eRight;

    if (mFrames > 3000)
    {
        return Fail("move timed out");
    }

    // AO: carried over a screen's edge, onto the next screen, from by where he was going: as far as it goes. The game put
    // him across, and that is where the way is thought again from. Kept going for it, he turned and went back over the edge.
    // Paramonia's path 5 on the beast: a running jump west came down at 3311 and over onto 2663; "run to 3337", it slid to
    // 2590, turned and ran back east off the floor's end; and the run to 2288 that came out at 1639 went back the same way.
    if (GetGameType() == GameType::eAo && std::abs(abe.mX - mLastX) > 300 && std::abs(mPrim.mX - mLastX) <= abe.Grid2() &&
        (mPrim.mX - abe.mX) * (abe.mX - mLastX) < 0)
    {
        return PilotStatus::eDone;
    }

    // No progress while trying: a wall, a closed door, the end of the floor. (Not while he can't move at all, a door
    // he comes out of playing out: the walk on from Zulag 2's door of 1439 from path 18 was banned so, and he went back
    // and forth through it.)
    if (abe.mX == mLastX)
    {
        // (a while at most: one that is busy for good, a chant that never ends, is stuck all the same)
        if (!(abe.mMove == Move::eBusy && ++mBusy <= 120))
        {
            mStuck++;
        }
    }
    else
    {
        mStuck = 0;
        mLastX = abe.mX;
    }

    // (frames up held in a row while he stays crouched: Move::eCrouch below)
    if (abe.mMove != Move::eCrouch)
    {
        mCrouchUp = 0;
    }

    switch (abe.mMove)
    {
        case Move::eIdle:
        {
            // (AO: a cell in a screen's void, past its edge, where he can't stand: a step into it puts him on the next
            // screen. As near as he gets on this one will do. Monsaic Lines' path 6, a walk to 4341 that went to 4364,
            // back over the edge to 3695, and on and on.)
            // (within a cell of the edge, the last cell he can stand in: grid2 is two cells' worth of pixels. Two cells off it
            // counted as near enough: the Rupture Farms return's path 11, a walk to 2288,316, 240 into its screen, taken as done
            // from 2338 every frame, and he stood there until the step failed, three times, and the path was given up.)
            bool edge = false;
            if (GetGameType() == GameType::eAo)
            {
                const s32 camX = (mPrim.mX >= 0 ? mPrim.mX / 1024 : (mPrim.mX - 1023) / 1024) * 1024;
                const s32 local = mPrim.mX - camX;
                const s32 abeLocal = abe.mX - camX;
                // (and within two cells of it when the move began on another screen and carried him over onto this one: the walk
                // on over the edge slides him a cell further in as it stops. Scrabania's path 9, a walk from 3687 to 4336, the
                // first cell of the bird portal's screen: over the edge at 4361 it stopped at 4386, and the step back for 4336
                // took him back over the edge to 3687, to and fro for 2,000 frames.)
                const s32 startCamX = (mStartX >= 0 ? mStartX / 1024 : (mStartX - 1023) / 1024) * 1024;
                const s32 near2 = startCamX != camX ? grid2 : grid2 / 2;
                edge = (local < 256 && abeLocal >= 256 && abeLocal - 256 <= near2) || (local > 624 && abeLocal <= 624 && 624 - abeLocal <= near2);
            }
            // In the cell: half a cell either side of its middle
            if (dist2 * 2 <= grid2 || edge)
            {
                // (the next move's buttons as he comes to a stand there, and done: AO's hoist starts on the first frame
                // he stands with up held, the turn it needs first and all. The Scrabs' nest's camera 11, frames short.)
                if (mPrim.mAfter != 0 && mPrim.mGait != Gait::eRoll)
                {
                    bits = mPrim.mAfter;
                    mPhase = kAfterHeld;
                    return PilotStatus::eRunning;
                }
                if (++mStill >= 2)
                {
                    return PilotStatus::eDone;
                }
                return PilotStatus::eRunning;
            }
            mStill = 0;
            if (mStuck > 40)
            {
                return Fail("blocked");
            }
            bits = dirBit;
            if (mPrim.mGait == Gait::eSneak)
            {
                bits |= Btn::eSneak;
            }
            else if (mPrim.mGait == Gait::eRun && mPrim.mSlide && mFrames < 30 && abe.mFacingLeft == left)
            {
                bits |= Btn::eRun;
                mSliding = true;
            }
            else if (mPrim.mGait == Gait::eRun && dist2 > mKin.mRunLeave2 * grid2 / 2 + grid2 - (mPrim.mKeen ? 1 : 0))
            {
                bits |= Btn::eRun;
            }
            return PilotStatus::eRunning;

        }
        case Move::eCrouch:
            // Stand up first; under a low ceiling, where he can't, rolled towards where he goes instead (crouched, the way
            // held rolls him). The Rupture Farms return's path 12: a walk to 2313 carried over the screen's edge on into the
            // crawl of 2328..2352 at 2338, where he bumped and crouched, and up was held there for 3000 frames.
            // (can't: up held that long and still crouched, mCrouchUp. Not stuck in x alone: AE, a walk at a low ceiling's edge
            // crouches him and up stands him again, over and over, and a roll then took him on under the ceiling to a cell he
            // can't stand in, in a Slig's sight. The Brewery's Zulag 1, a sneak from 787 to 887 by the crawl to 1012: crouched
            // at 862, rolled to 887, and shot there with up held.)
            if (mCrouchUp > 20 && dist2 * 2 > grid2)
            {
                bits = dirBit;
                return PilotStatus::eRunning;
            }
            mCrouchUp++;
            bits = Btn::eUp;
            return PilotStatus::eRunning;

        case Move::eTurn:
            // (with the sneak button too, or he comes out of the turn at a walk: that one loud step woke a
            // Fleech in Necrum's path 6)
            bits = dirBit | (mPrim.mGait == Gait::eSneak ? static_cast<u32>(Btn::eSneak) : 0u);
            // (and with the run button for a run that starts with the turn: he goes from the turn into the run)
            if (mPrim.mGait == Gait::eRun && mPrim.mSlide && mFrames < 30)
            {
                bits |= Btn::eRun;
                mSliding = true;
            }
            // (a keen run too, with enough of the way left: let go at the turn's end he comes out of it at a walk
            // and walks all of it, measured in the Barracks' path 14 from 1412 to 1537)
            else if (mPrim.mGait == Gait::eRun && mPrim.mKeen && dist2 > mKin.mRunLeave2 * grid2 / 2 + grid2 - 1)
            {
                bits |= Btn::eRun;
            }
            return PilotStatus::eRunning;

        case Move::eWalk:
        case Move::eSneak:
        {
            const bool movingLeft = abe.mFacingLeft;
            const s32 stop2 = (abe.mMove == Move::eSneak ? mKin.mSneakStop2 : mKin.mWalkStop2) * grid2 / 2;
            if (movingLeft == left && dist2 > stop2 + grid2 / 4)
            {
                bits = dirBit;
                if (mPrim.mGait == Gait::eSneak)
                {
                    bits |= Btn::eSneak;
                }
                else if (mPrim.mGait == Gait::eRun && dist2 > mKin.mRunLeave2 * grid2 / 2 + grid2 - (mPrim.mKeen ? 1 : 0))
                {
                    bits |= Btn::eRun;
                }
            }
            return PilotStatus::eRunning;
        }

        case Move::eRun:
        {
            const bool movingLeft = abe.mFacingLeft;
            if (mSliding)
            {
                // (held until a little under four cells are left: let go of then, the slide starts two cells
                // short of where he is to stand. Measured: let go of 3.5 cells short it does, 2.8 short he runs
                // two cells further.)
                if (movingLeft == left && std::abs(dx) * 10 > 36 * (grid2 / 2))
                {
                    bits = dirBit | Btn::eRun;
                }
                return PilotStatus::eRunning;
            }
            if (movingLeft == left && dist2 > mKin.mRunLeave2 * grid2 / 2)
            {
                bits = dirBit | Btn::eRun;
            }
            else if (movingLeft == left && dist2 > mKin.mWalkStop2 * grid2 / 2 + grid2 / 4)
            {
                // Down to a walk for the last cells
                bits = dirBit;
            }
            return PilotStatus::eRunning;
        }

        // (a gap in the floor narrower than a cell: he steps into it and is caught by its far ledge, his hands on it, and the walk goes on from on top.
        // The Stockyards' path 1, the pit of 4588..4610: "fall into the pit. You should automatically hang from the ledge")
        case Move::eHang:
            if (mStuck > 300)
            {
                return Fail("stuck");
            }
            bits = Btn::eUp;
            return PilotStatus::eRunning;

        default:
            if (mStuck > 300)
            {
                return Fail("stuck");
            }
            // (as his feet touch the game reads the way he is to go: held then he turns and runs with no stand between, Abe::Motion_16_LandSoft)
            bits = (mPrim.mGait == Gait::eRun || mPrim.mRunUp != 0) && mPrim.mKeen ? dirBit | static_cast<u32>(Btn::eRun) : 0u;
            return PilotStatus::eRunning;
    }
}

PilotStatus Pilot::StepWalkOff(const AbeState& abe, u32& bits)
{
    if (abe.mTransition)
    {
        return PilotStatus::eRunning;
    }
    if (mPrim.mRunOff > 0)
    {
        // (mStill: in the air the frame before; mPhase: the falls landed from)
        bits = (mPrim.mFaceLeft ? Btn::eLeft : Btn::eRight) | Btn::eRun;
        const bool air = abe.mMove == Move::eAir || !abe.mOnGround;
        if (air)
        {
            mStill = 1;
        }
        else if (mStill)
        {
            mStill = 0;
            mPhase++;
        }
        // (with the next move held, on out of the last landing into it: LandsInto. Done at the landing, the next step
        // held nothing while he got up, and the landing played out in full.)
        if (mPhase >= mPrim.mRunOff && mPrim.mAfter != 0 && !(mPrim.mToHang && abe.mMove == Move::eHang) && abe.mOnGround && abe.mMove == Move::eBusy && mFrames <= 300)
        {
            bits = mPrim.mAfter;
            return PilotStatus::eRunning;
        }
        if (mPhase >= mPrim.mRunOff || (mPrim.mToHang && abe.mMove == Move::eHang))
        {
            return PilotStatus::eDone;
        }
        if (mFrames > 300)
        {
            return Fail("did not run off");
        }
        return PilotStatus::eRunning;
    }
    if (mPhase == 0)
    {
        if (abe.mMove == Move::eAir || (!abe.mOnGround && !(mPrim.mIdleOffLine && abe.mMove == Move::eIdle)))
        {
            mPhase = 1;
            mFrames = 0;
            return PilotStatus::eRunning;
        }
        if (abe.mX == mLastX)
        {
            if (++mStuck > 40)
            {
                return Fail("blocked");
            }
        }
        else
        {
            mStuck = 0;
            mLastX = abe.mX;
        }
        if (std::abs(abe.mX - mStartX) > (mPrim.mWalkMax > 0 ? mPrim.mWalkMax : 60) || mFrames > 200)
        {
            return Fail("no edge to walk off");
        }
        bits = mPrim.mFaceLeft ? Btn::eLeft : Btn::eRight;
        return PilotStatus::eRunning;
    }
    if (mFrames > 600)
    {
        return Fail("did not land");
    }
    if (LandsInto(abe, bits))
    {
        return PilotStatus::eDone;
    }
    if (abe.Settled())
    {
        if (++mStill >= 2)
        {
            return PilotStatus::eDone;
        }
    }
    else
    {
        mStill = 0;
    }
    return PilotStatus::eRunning;
}

// Landing from a fall or a well with the next move's buttons held: true once he is off into that move
bool Pilot::LandsInto(const AbeState& abe, u32& bits)
{
    if (mPrim.mAfter == 0)
    {
        return false;
    }
    if (!abe.mOnGround)
    {
        mAired = true;
        return false;
    }
    if (!mAired)
    {
        return false;
    }
    bits = mPrim.mAfter;
    // (or a sneak, held from a ledge let go of beside a shadow: GoToTask's hang)
    return abe.mMove == Move::eRun || abe.mMove == Move::eWalk || ((mPrim.mAfter & Btn::eSneak) != 0 && abe.mMove == Move::eSneak);
}

PilotStatus Pilot::StepPress(const AbeState& abe, u32& bits)
{
    if (mPhase == 0)
    {
        if (abe.mTransition)
        {
            return PilotStatus::eRunning;
        }
        if (abe.mMotion != mStartMotion)
        {
            mPhase = 1;
            mFrames = 0;
        }
        else if (mFrames > mPrim.mFrames)
        {
            return Fail("no reaction");
        }
        else
        {
            bits = mPrim.mBits;
            return PilotStatus::eRunning;
        }
    }

    if (mFrames > 1500)
    {
        return Fail("did not settle");
    }
    // (held on through the moves before the last, landing after landing)
    if (mPrim.mRepeat > 1)
    {
        if (!abe.mOnGround)
        {
            mUp = true;
        }
        else if (mUp)
        {
            mUp = false;
            mLandings++;
        }
        if (mLandings < mPrim.mRepeat - 1)
        {
            bits = mPrim.mBits;
            mStill = 0;
            return PilotStatus::eRunning;
        }
    }
    if (!abe.mTransition && LandsInto(abe, bits))
    {
        return PilotStatus::eDone;
    }
    if (!abe.mTransition && abe.Settled())
    {
        if (++mStill >= 2)
        {
            return PilotStatus::eDone;
        }
    }
    else
    {
        mStill = 0;
    }
    return PilotStatus::eRunning;
}

} // namespace Bot
