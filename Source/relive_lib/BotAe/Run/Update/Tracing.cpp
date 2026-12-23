#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include "../../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../../ThrowArc.hpp"
#include "../../../BaseMap.hpp"
#include "../../../GameType.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Sligs/Hide.hpp"
#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../BotHelpers.hpp"
#include "../../World/NavGraphHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

#include "UpdateNotes.hpp"

namespace BotAe {

// Where he is, the move under way, in a line of the trace.
void Bot::TraceWhereHeIs()
{
    char line[160];
    snprintf(line, sizeof(line), "%u %d %d %s m=%d af=%d %c vx=%d g=%d in=%x cam=%d%s\n", mAbe.mFrame, mAbe.mX, mAbe.mY, MoveName(mAbe.mMove), mAbe.mMotion, mAbe.mAnimFrame,
             mAbe.mFacingLeft ? 'L' : 'R', mAbe.mVelXFp / 656, mAbe.mOnGround ? 1 : 0, Input().mAutomationInput, mAbe.mCamera, mAbe.mTransition ? " T" : "");
    mTrace += line;
    // (the move the pilot is making, when it changes)
    const std::string move = mPilot.Current().Text() + (mPilot.Current().mRunUp != 0 ? " run-up " + std::to_string(mPilot.Current().mRunUp) : "");
    if (move != mTraceMove)
    {
        mTraceMove = move;
        mTrace.pop_back();
        mTrace += " [" + move + "]\n";
    }
}

// His health while it is down.
void Bot::TraceHisHealth()
{
    // (his health while it is down: a Fleech's lick takes 15 in 100 of it)
    if (mAbe.mHealthFp < 0x10000)
    {
        mTrace.pop_back();
        mTrace += " hp=" + std::to_string(mAbe.mHealthFp * 100 / 0x10000) + "\n";
    }
}

// What of him the Sligs in the background have to see (and riding: his box is then the beast's with his).
void Bot::TraceHisBox()
{
    // (what of him the Sligs in the background have to see none of, while there are such)
    // (and riding: his box is then the beast's with his)
    if ((!mWorld.mSligs.empty() && mWorld.mSligs[0].mZShoot) || !mWorld.mBombs.empty() || mAbe.mRiding)
    {
        mTrace.pop_back();
        mTrace += " box=" + std::to_string(mAbe.mBoxX1 - mAbe.mX) + "," + std::to_string(mAbe.mTop - mAbe.mY) + "," + std::to_string(mAbe.mBoxX2 - mAbe.mX) + "," + std::to_string(mAbe.mBoxBottom - mAbe.mY) + "\n";
    }
}

// The flying mines about: the box of each.
void Bot::TraceTheFlyingMines()
{
    // The flying mines about: the box of each
    for (const BombCycle::Seen& bomb : mWorld.mBombs)
    {
        mTrace.pop_back();
        mTrace += " bm=" + std::to_string(bomb.mX / 256 + bomb.mLeft) + "," + std::to_string(bomb.mY / 256 + bomb.mTop) + "," + std::to_string(bomb.mX / 256 + bomb.mRight) + "," + std::to_string(bomb.mY / 256 + bomb.mBottom) + "\n";
    }
}

// The flying Sligs about: where, which way they face and how fast they go.
void Bot::TraceTheFlyingSligs()
{
    // The flying Sligs about: where, which way they face and how fast they go
    for (const FlierAt& flier : mWorld.mFliers)
    {
        mTrace.pop_back();
        mTrace += " fl=" + std::to_string(flier.mX) + "," + std::to_string(flier.mY) + (flier.mFacingLeft ? "L" : "R") + std::to_string(flier.mVelX * 10 / 256) + "\n";
    }
}

// The Paramites near him: where, doing what, facing which way.
void Bot::TraceTheParamites()
{
    // The Paramites near him: where, doing what (motion, brain and its state), facing which way
    for (const ParamiteAt& paramite : mWorld.mParamites)
    {
        if (std::abs(paramite.mX - mAbe.mX) >= 800 && std::abs(paramite.mX - mAbe.mX) < 4000)
        {
            mTrace.pop_back();
            mTrace += " far=" + std::to_string(paramite.mX) + "," + std::to_string(paramite.mY) + ",m" + std::to_string(paramite.mMotion) + ",b" + std::to_string(paramite.mBrain) + "\n";
        }
        if (std::abs(paramite.mX - mAbe.mX) < 800 && std::abs(paramite.mY - mAbe.mY) < 400)
        {
            mTrace.pop_back();
            mTrace += " para=" + std::to_string(paramite.mX) + "," + std::to_string(paramite.mY) + ",m" + std::to_string(paramite.mMotion) + ",b" + std::to_string(paramite.mBrain) + "." + std::to_string(paramite.mSub) + (paramite.mPossessed ? "P" : "") + (paramite.mFacesLeft ? "L\n" : "R\n");
        }
    }
}

// The bats near him.
void Bot::TraceTheBats()
{
    // The Scrabs near him: where, doing what, facing which way
    for (const std::array<s32, 3>& bat : mWorld.mBats)
    {
        if (std::abs(bat[0] - mAbe.mX) < 700 && std::abs(bat[1] - mAbe.mY) < 400)
        {
            mTrace.pop_back();
            mTrace += " bat=" + std::to_string(bat[0]) + "," + std::to_string(bat[1]) + ",s" + std::to_string(bat[2]) + "\n";
        }
    }
}

// The Scrabs near him: where, doing what, facing which way.
void Bot::TraceTheScrabs()
{
    for (const ScrabAt& scrab : mWorld.mScrabs)
    {
        if (std::abs(scrab.mX - mAbe.mX) < 700 && std::abs(scrab.mY - mAbe.mY) < 400)
        {
            mTrace.pop_back();
            mTrace += " scrab=" + std::to_string(scrab.mX) + "," + std::to_string(scrab.mY) + ",m" + std::to_string(scrab.mMotion) + (scrab.mFacesLeft ? "L\n" : "R\n");
        }
    }
}

// The Sligs near him, or near the one he has taken over, and the Mudokons of the map near the view.
void Bot::TraceTheSligsAndMudokonsNearTheView()
{
    // The Sligs near him, or near the one he has taken over: its object id, where, the motion, the brain and its sub-state, P for the one
    // he has taken over, which way it faces (L, R); then the map's Sligs gone (dead), by id
    s32 viewX = mAbe.mX;
    s32 viewY = mAbe.mY;
    for (const SligAt& host : mWorld.mSligs)
    {
        if (host.mPossessed)
        {
            viewX = host.mX;
            viewY = host.mY;
        }
    }
    for (const SligAt& slig : mWorld.mSligs)
    {
        if ((std::abs(slig.mX - mAbe.mX) < 700 && std::abs(slig.mY - mAbe.mY) < 400) || (std::abs(slig.mX - viewX) < 700 && std::abs(slig.mY - viewY) < 400))
        {
            mTrace.pop_back();
            mTrace += " slig=" + (slig.mId ? "#" + std::to_string(slig.mId) + " " : std::string()) + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + ",m" + std::to_string(slig.mMotion) + ",b" +
                      std::to_string(slig.mBrainCode) + "." + std::to_string(slig.mBrainSub) + (slig.mPossessed ? "P" : "") + (slig.mFacingLeft ? "L" : "R") + " beat" + std::to_string(slig.mBeatMin) + ".." + std::to_string(slig.mBeatMax) + " sd" + std::to_string(slig.mSightDelay) +
                      (slig.mShootsPossessed ? "sp" : "") + " pz" + std::to_string(slig.mStandLeftNow) + "\n";
        }
    }
    for (const Entity& gone : mWorld.mEntities)
    {
        if (gone.mKind == EntityKind::eSlig && gone.mGone && std::abs(gone.CentreX() - viewX) < 700)
        {
            mTrace.pop_back();
            mTrace += " slig_gone=#" + std::to_string(gone.mId) + "\n";
        }
    }
    // The Mudokons of the map near the view: id, where (live: where it is now), ducking when it is in its motion 'look out' is answered by
    for (const Entity& mud : mWorld.mEntities)
    {
        const s32 mx = mud.mLive ? mud.mLiveX : mud.CentreX();
        if (mud.mKind == EntityKind::eMudokon && !mud.mGone && std::abs(mx - viewX) < 400 && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - viewY) < 150)
        {
            mTrace.pop_back();
            mTrace += " mud=#" + std::to_string(mud.mId) + " " + std::to_string(mx) + "," + std::to_string(mud.mLive ? mud.mLiveY : mud.mY2) + (mud.mLive ? "" : "u") + " top" + std::to_string(mud.mLiveTop) + " act" + std::to_string(static_cast<int>(mud.mAct)) + " st" + std::to_string(mud.mState) + "\n";
        }
    }
}

// The Fleeches near him (awake, asleep).
void Bot::TraceTheFleeches()
{
    // The Fleeches near him (a: awake, s: asleep), and the invisibility he has or can chant for
    for (s32 pass = 0; pass < 2; pass++)
    {
        for (const RockAt& fleech : pass == 0 ? mWorld.mFleechesAwake : mWorld.mFleechesAsleep)
        {
            if (std::abs(fleech.mX - mAbe.mX) < 500 && std::abs(fleech.mY - mAbe.mY) < 300)
            {
                mTrace.pop_back();
                mTrace += " fl=" + std::to_string(fleech.mX) + "," + std::to_string(fleech.mY) + (pass == 0 ? (fleech.mChasing ? "c\n" : "a\n") : "s\n");
            }
        }
    }
}

// The Slurgs near him.
void Bot::TraceTheSlurgs()
{
    for (const SlurgAt& slurg : mWorld.mSlurgs)
    {
        if (std::abs(slurg.mX - mAbe.mX) < 400 && std::abs(slurg.mY - mAbe.mY) < 200)
        {
            mTrace.pop_back();
            mTrace += " sl=" + std::to_string(slurg.mX1) + ".." + std::to_string(slurg.mX2) + (slurg.mDir < 0 ? "L\n" : slurg.mDir > 0 ? "R\n" : "?\n");
        }
    }
}

// The invisibility he has or can chant for.
void Bot::TraceTheInvisibility()
{
    if (mWorld.mInvisCharge || mWorld.mInvisible)
    {
        mTrace.pop_back();
        mTrace += (mWorld.mInvisible ? " invisible" + std::to_string(mWorld.mInvisLeft) : std::string(" ring")) + "\n";
    }
}

} // namespace BotAe
