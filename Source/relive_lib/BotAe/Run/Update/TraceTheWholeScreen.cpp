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

// The Mudokons, Greeters, beams, lifts, things that fall, mines, Sligs, Slogs and drills on the screen: where and in
// which state.
void Bot::TraceTheWholeScreen()
{
    // The Mudokons on the screen: where and in which brain state
    if (!mWorld.mEntities.empty())
    {
        mTrace.pop_back();
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && e.mLive && e.mCamera != -1 && std::abs(e.mLiveX - mAbe.mX) < 400 && std::abs(e.mLiveY - mAbe.mY) < 130)
            {
                mTrace += " " + std::to_string(e.mLiveX) + "," + std::to_string(e.mLiveY) + ":" + std::to_string(e.mState) + (e.mFollowing ? "f" : "");
            }
        }
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eGreeter && !e.mGone && std::abs(e.CentreX() - mAbe.mX) < 600 && std::abs(e.mY2 - mAbe.mY) < 300)
            {
                mTrace += " grt" + std::to_string(e.mId) + (e.mLive ? "@" + std::to_string(e.mLiveX) + "," + std::to_string(e.mLiveY) + (e.mLiveFacingLeft ? "L" : "R") + std::to_string(e.mState) : std::string("?"));
            }
        }
        for (const BeamAt& beam : mWorld.mBeams)
        {
            mTrace += " beam" + std::to_string(beam.mX1) + ".." + std::to_string(beam.mX2) + "v" + std::to_string(beam.mVel256 / 256) + (beam.mDrift256 ? "g" : "");
        }
        for (const LiftAt& lift : mWorld.mLifts)
        {
            mTrace += " lift" + std::to_string(lift.mX1) + ".." + std::to_string(lift.mX2) + "," + std::to_string(lift.mY);
        }
        for (const RockAt& r : mWorld.mFallers)
        {
            if (std::abs(r.mX - mAbe.mX) < 200)
            {
                mTrace += " fall" + std::to_string(r.mBoxX1) + ".." + std::to_string(r.mBoxX2) + "," + std::to_string(r.mY) + "i" + std::to_string(r.mFallIn);
            }
        }
        for (const RockAt& r : mWorld.mLooseRocks)
        {
            mTrace += " rock" + std::to_string(r.mX) + "," + std::to_string(r.mY);
        }
        for (const RockAt& b : mWorld.mMovingBombs)
        {
            mTrace += " mbomb" + std::to_string(b.mX) + "," + std::to_string(b.mY);
        }
        // (AO: each UXB on the screen, green, red or off: when a slap went wrong)
        for (const UxbAt& u : mIsAe ? NoneOf<UxbAt>() : mWorld.mUxbs)
        {
            if (std::abs(u.mX - mAbe.mX) <= 200 && std::abs(u.mY - mAbe.mY) <= 60)
            {
                mTrace += " uxb" + std::to_string(u.mX) + (u.mOff ? "o" : u.mGreen ? "g" : "r");
            }
        }
        for (const World::ListenerAt& l : mWorld.mListeners)
        {
            mTrace += " ringmud" + std::to_string(l.mX) + "," + std::to_string(l.mY) + (l.mWantsHello ? "h" : "") + (l.mListens ? "l" : "") + (mWorld.mRing ? "R" : "");
        }
        if (mWorld.mMount.mLive)
        {
            const World::MountAt& m = mWorld.mMount;
            mTrace += " elum" + std::to_string(m.mX) + "," + std::to_string(m.mY) + (m.mRidden ? "r" : "") + (m.mReady ? "y" : "") + (m.mStaying ? "s" : "") + ":" + std::to_string(m.mMotion);
        }
        for (const SligAt& slig : mWorld.mSligs)
        {
            mTrace += " slig" + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + (slig.mFacingLeft ? "L" : "R") + "m" + std::to_string(slig.mMotion);
        }
        if (mWorld.mFlown.mLive)
        {
            mTrace += " flown" + std::to_string(mWorld.mFlown.mX100 / 100) + "," + std::to_string(mWorld.mFlown.mY100 / 100);
        }
        for (const FlierAt& flier : mWorld.mFliers)
        {
            mTrace += " flier" + std::to_string(flier.mX) + "," + std::to_string(flier.mY);
        }
        for (const GlukkonAt& glukkon : mWorld.mGlukkons)
        {
            mTrace += " gluk" + std::to_string(glukkon.mX) + "," + std::to_string(glukkon.mY) + (glukkon.mFacingLeft ? "L" : "R") + "m" + std::to_string(glukkon.mMotion) + (glukkon.mPossessed ? "*" : "");
        }
        for (const RockAt& crawler : mWorld.mCrawlers)
        {
            mTrace += " crawl" + std::to_string(crawler.mX) + "," + std::to_string(crawler.mY) + "m" + std::to_string(crawler.mMotion);
        }
        for (const RockAt& rock : mWorld.mRocksFlying)
        {
            mTrace += " fly" + std::to_string(rock.mX) + "," + std::to_string(rock.mY);
        }
        for (const SlogAt& slog : mWorld.mSlogs)
        {
            mTrace += " slog" + std::to_string(slog.mX) + "," + std::to_string(slog.mY) + (slog.mAsleep ? "z" : "") + "m" + std::to_string(slog.mMotion) + (slog.mFacesLeft ? "L" : "R");
        }
        for (const SweepAt& sweep : mWorld.mSweeps)
        {
            if (std::abs(sweep.mX1 - mAbe.mX) < 400 && std::abs(sweep.mY1 - mAbe.mY) < 260)
            {
                mTrace += " drill" + std::to_string(sweep.mX1) + "," + std::to_string(sweep.mY1) + "," + std::to_string(sweep.mX2) + "," + std::to_string(sweep.mY2) + "p" + std::to_string(sweep.mPhase) + " top" + std::to_string(mAbe.mTop);
            }
        }
        mTrace += "\n";
    }
}

} // namespace BotAe
