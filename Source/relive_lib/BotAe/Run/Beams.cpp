#include "../Bot.hpp"
#include "../OpenPiece.hpp"
#include "../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../ThrowArc.hpp"
#include "../../BaseMap.hpp"
#include "../../GameType.hpp"
#include "../../logger.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../Actions/Slogs/SlogMine.hpp"
#include "BotHelpers.hpp"
#include "../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

bool Bot::BeamRoll()
{
    const Prim& prim = mPilot.Current();
    const bool crouched = mAbe.mMove == Move::eCrouch;
    // (crouched for the roll, what the task does next is stand him up again: the roll goes where the move that
    // was held up was going)
    const bool standsUp = prim.mKind == Prim::Kind::ePress && (prim.mBits & Btn::eUp) && mBeamRolling && crouched;
    const bool moves = prim.mKind == Prim::Kind::eMoveTo && prim.mGait != Gait::eRoll;
    if (!mKnow || !(moves || standsUp) || (mAbe.mMove != Move::eIdle && !crouched) || !(mBeamHeld > 150 || (mBeamRolling && crouched)))
    {
        return false;
    }
    // A roll and a hop are heard (so is a walk: only sneaking isn't), and a Slig asleep on the screen wakes
    for (const SligAt& slig : mWorld.mSligs)
    {
        if (slig.mAsleep && slig.mHalf == mAbe.mHalfScale && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5))
        {
            mBeamRolling = false;
            return false;
        }
    }
    if (mBeamRolling && mBeamHeld > 500)
    {
        // No roll fits either: as it was
        mBeamRolling = false;
        return false;
    }
    const NavGraph& nav = mKnow->mNav;
    const s32 cell = NavGraph::GridStep(mAbe.mHalfScale);
    const s32 toX = moves ? prim.mX : mBeamToX;
    const s32 dir = toX > mAbe.mX ? 1 : -1;
    const s32 here = AbeNode();
    // As far as the floor is plain and the move wants to go, three cells at most
    s32 cells = 0;
    for (s32 k = 1; k <= 3 && here >= 0; k++)
    {
        const s32 n = nav.NodeAt(mAbe.mX + dir * k * cell, mAbe.mY, mAbe.mHalfScale, 8);
        if (n < 0 || nav.Nodes()[n].mHazard || nav.Nodes()[n].mLine != nav.Nodes()[here].mLine || (toX - nav.Nodes()[n].mX) * dir < 0)
        {
            break;
        }
        cells = k;
    }
    if (!crouched)
    {
        // Standing: a hop of three cells if that fits (over whatever lies between, onto plain floor), else down
        // into a crouch to roll from
        const s32 land = here >= 0 ? nav.NodeAt(mAbe.mX + dir * 3 * cell, mAbe.mY, mAbe.mHalfScale, 8) : -1;
        const bool onward = land >= 0 && !nav.Nodes()[land].mHazard && nav.Nodes()[land].mLine == nav.Nodes()[here].mLine && (toX - nav.Nodes()[land].mX) * dir >= 0;
        if (onward && mAbe.mFacingLeft == (dir < 0) && mWorld.BeamClear(mAbe.mX, mAbe.mY, mAbe.mHalfScale, dir, 3 * cell, 24))
        {
            Log("hopping on behind the motion detector's beam");
            mPilot.Start(Prim::Press(Btn::eHop), mAbe);
            return true;
        }
        if (cells >= 1 && mWorld.BeamClear(mAbe.mX, mAbe.mY, mAbe.mHalfScale, 0, 0, 9))
        {
            Log("crouching to roll on behind the motion detector's beam");
            mBeamRolling = true;
            mBeamToX = toX;
            mPilot.Start(Prim::Press(Btn::eDown), mAbe);
            return true;
        }
        return false;
    }
    for (; cells >= 1; cells--)
    {
        if (mWorld.BeamClear(mAbe.mX, mAbe.mY, mAbe.mHalfScale, dir, cells * cell, 4 * cells + (crouched ? 4 : 12)))
        {
            Log("rolling " + std::to_string(cells) + " cells behind the motion detector's beam");
            mBeamRolling = true;
            mBeamToX = toX;
            mPilot.Start(Prim::MoveTo(mAbe.mX + dir * cells * cell, Gait::eRoll), mAbe);
            return true;
        }
    }
    return false;
}

bool Bot::PennedGreeterBeams() const
{
    const NavGraph& nav = mKnow->mNav;
    std::vector<s32> penned;
    for (const Entity& greeter : mWorld.mEntities)
    {
        if (greeter.mKind != EntityKind::eGreeter || greeter.mGone || greeter.mHalf != mAbe.mHalfScale || std::abs(greeter.mY2 - mAbe.mY) > 150 || std::abs(greeter.CentreX() - mAbe.mX) > 400)
        {
            continue;
        }
        bool shut = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            shut = shut || (f.mKind == FeatureKind::eBarrier && f.mSolid && !f.mBeam && f.mSwitch > 1 && f.mHalf == greeter.mHalf && f.mY1 <= greeter.mY2 + 10 && f.mY2 >= greeter.mY2 - 40 &&
                            f.mX2 >= std::min(greeter.CentreX(), mAbe.mX) && f.mX1 <= std::max(greeter.CentreX(), mAbe.mX) && mWorld.Switch(f.mSwitch) == (f.mStartClosed ? 0 : 1));
        }
        if (!shut)
        {
            return false;
        }
        penned.push_back(greeter.CentreX());
    }
    if (penned.empty())
    {
        return false;
    }
    // (and every beam about him is one of theirs)
    for (const BeamAt& beam : mWorld.mBeams)
    {
        if (beam.mHalf != mAbe.mHalfScale || std::abs((beam.mX1 + beam.mX2) / 2 - mAbe.mX) > 400)
        {
            continue;
        }
        bool theirs = false;
        for (const s32 x : penned)
        {
            theirs = theirs || std::abs((beam.mX1 + beam.mX2) / 2 - x) <= 300;
        }
        if (!theirs)
        {
            return false;
        }
    }
    return true;
}

bool Bot::BeamHolds() const
{
    if (mWorld.mBeams.empty() || !mAbe.mValid)
    {
        return false;
    }
    // (AO: not with a flying mine about him: the detectors' alarm sets them going, and one going already has done its
    // worst there. The Stock Yards' way back, the screen of lever 22: kept still for the beam under the loop of the mine
    // it had set off, it came round onto him.)
    if (!mIsAe)
    {
        for (const BombCycle::Seen& bomb : mWorld.mBombs)
        {
            if (std::abs(bomb.mX / 256 - mAbe.mX) <= 200 && std::abs(bomb.mY / 256 - mAbe.mY) <= 150)
            {
                return false;
            }
        }
    }
    // (AO: nor while a Slog is lured onto a mine (SlogMineTask): it is on its way, and kept still for a beam in the pit he
    // was stood at 415 for 33 frames as it came, short of the cell out of the blast. The Stock Yards' way back, path 2.)
    if (!mIsAe && dynamic_cast<const SlogMineTask*>(mTask.get()) != nullptr)
    {
        return false;
    }
    // (AE, saving them: nor for the beam of a Greeter shut away from him by a slam door on its floor: it comes after him
    // only as far as the door, and zaps no further than 60 from itself. Necrum's path 5, secret 12: the Greeter of 2375
    // behind the slam door of 2450, its beam over the door onto 2562 where he runs to jump for the ledge.)
    if (mIsAe && SavesMudokons() && mKnow && PennedGreeterBeams())
    {
        return false;
    }
    // Only where holding still is a thing he can do: standing, crouched, or walking (he stops at the next cell)
    const bool still = mAbe.mMove == Move::eIdle || mAbe.mMove == Move::eCrouch;
    if (!still && mAbe.mMove != Move::eWalk && mAbe.mMove != Move::eSneak)
    {
        return false;
    }
    const Prim& prim = mPilot.Current();
    // (AE: a button act, a held Wait or a Press, that has begun is let play out. Held back in its last frames by the beam and let go 26 frames
    // later, the Pilot played its owed frame: a second slap on the UXB, in the beam, that turned it on again. The Mines' path 5, 2887.)
    if (mIsAe && mPilot.Begun() && ((prim.mKind == Prim::Kind::eWait && prim.mBits != 0) || prim.mKind == Prim::Kind::ePress))
    {
        return false;
    }
    const s32 facing = mAbe.mFacingLeft ? -1 : 1;
    s32 dir = 0;
    s32 travel = 0;
    s32 frames = 12;
    switch (prim.mKind)
    {
        case Prim::Kind::eWait:
            if (prim.mBits == 0)
            {
                return false;
            }
            frames = std::max(12, prim.mFrames);
            break;
        case Prim::Kind::eMoveTo:
            dir = prim.mX > mAbe.mX ? 1 : -1;
            // (a cell at a time: 25 on and about 13 frames to be standing again)
            travel = prim.mGait == Gait::eRun ? 120 : 25;
            frames = prim.mGait == Gait::eRun ? 24 : 13;
            // (AE: a walk in its loop is let go of only at a footfall, 18 frames on at most, and the stop is 4 more: held for a beam
            // due in 13 frames, he walked on 11 frames and 45 px into it. The Mines' path 5, back from the UXB of 2437 with the beam
            // of 2300..2527 coming up behind him at 4 px a frame to his 2.8: it woke the Slig of 2762 at 2323.)
            if (mIsAe && !still && prim.mGait != Gait::eRun && prim.mGait != Gait::eRoll)
            {
                travel = 60;
                frames = 22;
            }
            if (prim.mGait == Gait::eRoll)
            {
                // (begun by BeamRoll when it fitted: it is let run)
                return false;
            }
            break;
        case Prim::Kind::eFace:
            break;
        case Prim::Kind::ePress:
            if (mBeamRolling && mAbe.mMove == Move::eCrouch && (prim.mBits & Btn::eUp))
            {
                // Crouched to roll on: not stood up again while that may still be done
                return true;
            }
            if (mBeamRolling || mBeamHeld == 0)
            {
                // (begun by BeamRoll when it fitted, or already under way)
                if (!still)
                {
                    return false;
                }
            }
            if (prim.mBits & Btn::eHop)
            {
                dir = facing;
                travel = 75;
                frames = 24;
            }
            else
            {
                frames = 9;
            }
            break;
        case Prim::Kind::eWalkOff:
            dir = prim.mFaceLeft ? -1 : 1;
            travel = 60;
            frames = 32;
            break;
        case Prim::Kind::eRunJump:
            dir = prim.mFaceLeft ? -1 : 1;
            travel = 220;
            frames = 50;
            break;
        case Prim::Kind::eRunWell:
            dir = prim.mFaceLeft ? -1 : 1;
            travel = std::abs(prim.mX - mAbe.mX) + 25;
            frames = 30;
            break;
        case Prim::Kind::eLift:
            return false;
    }
    if (mAbe.mHalfScale)
    {
        travel /= 2;
    }
    return !mWorld.BeamClear(mAbe.mX, mAbe.mY, mAbe.mHalfScale, dir, travel, frames);
}

} // namespace BotAe
