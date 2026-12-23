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

// When the power to go unseen was last in hand, and whether a run was chanted for.
void Bot::NoteWhenHeIsUnseen()
{
    // Saving them all: a Mudokon lost is as bad as Abe lost, so back and try again
    // (when the power to go unseen was last in hand: chanted for, it is gone a few frames before he is unseen)
    if (mWorld.mInvisCharge)
    {
        mChargeFrame = mAbe.mFrame;
    }
    // (and whether the power he is unseen by was chanted for a crossing: then it is a run against its clock,
    // for as long as it lasts, whatever step is at hand by then)
    if (!mWorld.mInvisible)
    {
        mInvisRun = false;
    }
    else if (!mWasInvisible)
    {
        mInvisRun = mInvisCross;
    }
    mWasInvisible = mWorld.mInvisible;
}

// AO, saving Mudokons: the bird portals on his screen are told once when their doves are gone, and what made them go.
void Bot::TellWhenABirdPortalsDovesAreGone()
{
    // (AO, saving them: the bird portals on his screen, open, waiting for the chant or gone, and what made one go: told once on
    // the change. The Stock Yards' path 2, the portal of 3661: dead when he got to the column, and by what not found, a11.)
    if (!mIsAe && SavesMudokons() && mKnow)
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 abeCam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
        for (std::size_t i = 0; i < nav.Input().mFeatures.size(); i++)
        {
            const NavFeature& portal = nav.Input().mFeatures[i];
            if (portal.mKind != FeatureKind::ePortal)
            {
                continue;
            }
            const s32 px = (portal.mX1 + portal.mX2) / 2;
            if (nav.CameraOf(px, portal.mY2 - 5) != abeCam)
            {
                mPortalState.erase(static_cast<s32>(i));
                continue;
            }
            s32 state = GoToTask::DovesGone(mWorld, nav, portal, mAbe) ? 2 : 1;
            for (const RockAt& at : mWorld.mPortalsOpen)
            {
                state = std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 120 ? 0 : state;
            }
            s32& was = mPortalState[static_cast<s32>(i)];
            if (state == 2 && was != 2)
            {
                s32 awake = 0;
                s32 shooting = 0;
                for (const SligAt& slig : mWorld.mSligs)
                {
                    if (!slig.mAsleep && !slig.mPossessed && nav.CameraOf(slig.mX, slig.mY - 5) == abeCam)
                    {
                        awake++;
                        shooting += slig.mMotion == 6 ? 1 : 0;
                    }
                }
                Log("the bird portal at " + std::to_string(px) + ": its doves are gone (Sligs on his screen: " + std::to_string(awake) + " awake, " + std::to_string(shooting) +
                    " shooting; he is " + std::to_string(std::abs(mAbe.mX - px)) + " off it)");
            }
            was = state;
        }
    }
}

// AE, the Brewery: where each Mudokon was seen last, kept for a while after it is gone.
void Bot::NoteWhereTheMudokonsAreInTheBrewery()
{
    if (mIsAe && SavesMudokons() && mWorld.mBrewery)
    {
        std::map<u32, MudSeen> now;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind != EntityKind::eMudokon || !e.mLive || e.mGone)
            {
                continue;
            }
            MudSeen& m = now[e.mId];
            const auto was = mMudsSeen.find(e.mId);
            m.mState = e.mState / 100 != 5 || was == mMudsSeen.end() ? e.mState : was->second.mState;
            m.mFollowing = e.mFollowing;
            m.mX = e.mLiveX;
            m.mY = e.mLiveY;
            m.mLastSeen = mAbe.mFrame;
            m.mUpset = e.mMood == MudMood::eUpset;
        }
        // (one no longer there is kept a while: see MudSeen::mLastSeen)
        for (const auto& was : mMudsSeen)
        {
            if (now.count(was.first) == 0 && was.second.mLastSeen + 150 >= mAbe.mFrame && was.second.mLastSeen <= mAbe.mFrame)
            {
                now[was.first] = was.second;
            }
        }
        mMudsSeen = std::move(now);
    }
}

// AO, saving Mudokons: one that dies again and again while he is at other things is lost, no going back for it (and
// who was rescued is named).
void Bot::FindWhetherAMudokonDiedThatDiesWhateverHeDoes(UpdateNotes& notes)
{
    // (AO, saving them: a Mudokon that dies again and again while he is at other things, whatever he goes back to, is
    // lost: no going back for it. Stock Yards' path 6: the one at 4436,346 on the Scrab's floor ("Hesitate and he is
    // Scrab-bait") died at f=255820 from every checkpoint back to the landing, each death booked to Abe's cell on the
    // walkway over it, the cell given up and its edge shut for the "flying mines": STUCK with 23 cells in reach, aosa/a3.)
    bool fated = false;
    if (SavesMudokons())
    {
        NameRescued();
    }
    if (!mIsAe && SavesMudokons() && mWorld.mKilled > mLastKilled && mMudsAlivePath == mAbe.mLevel * 1000 + mAbe.mPath)
    {
        bool any = false;
        bool other = false;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind != EntityKind::eMudokon || !e.mGone || mMudsAlive.count(e.mId) == 0)
            {
                continue;
            }
            any = true;
            const bool atIt = mTaskAction.rfind("Rescue Mudokon#" + std::to_string(e.mId) + " ", 0) == 0;
            s32& deaths = mAoMudDeaths[{mMudsAlivePath, e.mId}];
            // (not one that died with the Slig he is in on its screen: that is his shot, and the try is what is wrong)
            const bool ownSlig = mKnow && SligHeIsInSees(mWorld, mKnow->mNav, e);
            const bool ownThrow = !mIsAe && OwnThrowAtDeath(mAbe.mFrame, mFlyingSeenAt);
            deaths += AoMudDeathCount(atIt, ownSlig, ownThrow);
            Log("  (a Mudokon gone: " + std::to_string(e.mId) + " of " + std::to_string(e.CentreX()) + "," + std::to_string(e.mY2) + ", " + std::to_string(deaths) + " times with him at other things)");
            other = other || ownSlig || ownThrow || !AoMudDeathIsFate(deaths);
        }
        fated = any && !other;
        if (fated)
        {
            Log("a Mudokon died that dies whatever he does (killed " + std::to_string(mWorld.mKilled) + "): lost, no going back for it");
        }
    }

    notes.mFated = fated;
}

// AE, saving Mudokons: which Mudokons are gone now, read before the list is made again.
void Bot::NoteWhichMudokonsAreGone()
{
    // (AE, saving them: which Mudokons are gone now, read before the list is made again: the deaths are counted for those)
    mDeadMudIds.clear();
    if (mIsAe && SavesMudokons() && mWorld.mKilled > mLastKilled && mMudsAlivePath == mAbe.mLevel * 1000 + mAbe.mPath)
    {
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && e.mGone && mMudsAlive.count(e.mId) != 0)
            {
                mDeadMudIds.push_back(e.mId);
            }
        }
    }
}

// Which Mudokons of this path are alive now.
void Bot::NoteWhichMudokonsAreAlive()
{
    if (SavesMudokons())
    {
        mMudsAlive.clear();
        mMudsAlivePath = mAbe.mLevel * 1000 + mAbe.mPath;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone)
            {
                mMudsAlive.insert(e.mId);
            }
        }
    }
}

// AO, saving Mudokons: the ones left behind in a level, counted as killed by the way out of it, are no death to go
// back from.
void Bot::FindWhetherTheWayOutWroteMudokonsOff(UpdateNotes& notes)
{
    // (AO, saving them: the ones left behind in a level, counted as killed by the way out of it (KillUnsavedMuds, AO
    // Factory::KillUnsavedMudsAO), are no death to go back from: the rewind is to before the way out with the same ones
    // left, and the way out was taken for what killed them. RuptureFarms' way to the Stock Yards with 2 of 28 saved:
    // "a Mudokon died (killed 26)", back, and stuck in path 19, aosa/a2.)
    const bool writtenOff = !mIsAe && SavesMudokons() && mKnow && Domain::AoWrittenOff(mKnow->mNav.Input().mKillUnsaved, mWorld.mRescued, mLastKilled, mWorld.mKilled);
    if (writtenOff)
    {
        Log("the level's way out wrote off the " + std::to_string(mWorld.mKilled - mLastKilled) + " Mudokons left behind in it (killed " + std::to_string(mWorld.mKilled) + "): no going back for them");
    }

    notes.mWrittenOff = writtenOff;
}

// Saving them all: a Mudokon lost is as bad as Abe lost, so back and try again (the frame is over).
bool Bot::GoBackWhenAMudokonDied(BaseMap& map, UpdateNotes& notes)
{
    const auto& givenUpDied = notes.mGivenUpDied;
    const auto& fated = notes.mFated;
    const auto& writtenOff = notes.mWrittenOff;

    if (!givenUpDied && !writtenOff && !fated && mAuto && mProfile.mEnding == Ending::eSaveAll && mWorld.mKilled > mLastKilled && !mCheckpoints.empty() && mState == BotState::eRunning)
    {
        Log("a Mudokon died (killed " + std::to_string(mWorld.mKilled) + ")" + MudokonKillerNote());
        mLastKilled = mWorld.mKilled;
        if (LookNow())
        {
            TryFailed(map, "a Mudokon died");
            return true;
        }
        mMudDeath = true;
        OnDeath(map);
        mMudDeath = false;
        mDeaths--;
        return true;
    }

    return false;
}

} // namespace BotAe
