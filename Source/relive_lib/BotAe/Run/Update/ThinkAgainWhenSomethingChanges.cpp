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

// Which Sligs and Slogs are about and asleep, and how many Sligs are awake: a Slig that was not there a moment ago
// means think again.
void Bot::NoteWhichSligsAndSlogsAreAbout(UpdateNotes& notes)
{
    std::string sligs;
    for (const SligAt& slig : mWorld.mSligs)
    {
        sligs += std::string(slig.mAsleep ? "z" : slig.mFacingLeft ? "L" : "R");
    }
    for (const SlogAt& slog : mWorld.mSlogs)
    {
        sligs += slog.mAsleep ? "s" : "S";
    }
    // A Slig that wasn't there a moment ago (its screen has just come in): whatever Abe was on his way to do
    // was decided without it, so stop and think again
    s32 awake = 0;
    for (const SligAt& slig : mWorld.mSligs)
    {
        awake += slig.mAsleep || slig.mPossessed ? 0 : 1;
    }

    notes.mSligs = sligs;
    notes.mAwake = awake;
}

// AE: knocked down, or getting up from it: noted with the frame.
void Bot::NoteBeingKnockedDown()
{
    // (not out of the run-up of a running jump: there he would run on off the end of the floor with no jump.
    // The Barracks' path 5: the run on the ledge at 1987,1660 woke the Slig under it, and he went off the
    // ledge's end onto the flying mine below.)
    // (Abe's Motion_71_Knockback and Motion_72_KnockbackGetUp)
    if (mIsAe && (mAbe.mMotion == 71 || mAbe.mMotion == 72))
    {
        mKnocked = true;
        mKnockFrame = mAbe.mFrame;
    }
}

// A naked Slig on his floor that can get to a locker for its pants: he is in a hurry.
void Bot::NoteThatACrawlingSligWithALockerToGetToIsAboutHurry()
{
    // (nor out of a run by a naked Slig that has just come by its gun: that run is what gets him by it)
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind != EntityKind::eCrawler || e.mGone || e.mHalf != mAbe.mHalfScale || std::abs(e.mY2 - mAbe.mY) > 40 || (e.mInputs[0] != 1 && !mWorld.Switch(e.mInputs[0])) ||
            mKnow->mNav.CameraOf(e.CentreX(), e.mY2 - 5) != mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5))
        {
            continue;
        }
        for (const RockAt& crawler : mWorld.mCrawlers)
        {
            // (with a locker on its floor that it can get to: one shut in behind a gate only crawls about. The
            // Barracks' Slig bunks.)
            bool locker = false;
            for (const Entity& l : mWorld.mEntities)
            {
                locker = locker || (l.mKind == EntityKind::ePantsLocker && l.mHalf == crawler.mHalf && std::abs(l.mY2 - crawler.mY) <= 30 && std::abs(l.CentreX() - crawler.mX) <= World::kLockerReach &&
                                    Domain::FloorOpen(mKnow->mNav.Input(), mWorld, crawler.mX, l.CentreX(), crawler.mY, crawler.mHalf));
            }
            if (locker && crawler.mHalf == e.mHalf && std::abs(crawler.mY - e.mY2) <= 40 && std::abs(crawler.mX - e.CentreX()) <= 400)
            {
                mHurrySeen = true;
                mHurryFrame = mAbe.mFrame;
            }
        }
    }
}

// A rock has come to rest to be picked up, that was not when the plan was made: think again at once.
void Bot::ThinkAgainWhenARockCameToRest()
{
    // A rock come to rest to be picked up, that was not when the plan was made: thought again at once (Scrabania's path
    // 4, the one the well's flight knocks out of its sack comes down after he lands, as he runs off for the way out)
    if (mWorld.mLooseRocks.size() > mLooseRocksSeen && mAuto && mTask && mAbe.mOnGround && !mAbe.mTransition && mState == BotState::eRunning)
    {
        Log("a rock has come to rest at " + std::to_string(mWorld.mLooseRocks.back().mX) + "," + std::to_string(mWorld.mLooseRocks.back().mY) + ": thinking again");
        mTask.reset();
        mTaskAction.clear();
        mKeptPlan.clear();
        mPilotActive = false;
    }
}

// How many loose rocks there were when last he was on the ground.
void Bot::NoteHowManyRocksAreLoose()
{
    if (mAbe.mOnGround || mWorld.mLooseRocks.size() < mLooseRocksSeen)
    {
        mLooseRocksSeen = mWorld.mLooseRocks.size();
    }
}

// AO: the stock-up before leaving waited for a rock out of his hands that is now gone: think again at once.
void Bot::ThinkAgainWhenTheRockWaitedForIsGone()
{
    // AO: the stock-up before leaving waited for a rock out of his hands that is now gone (World::mThrowablesOut): thought
    // again at once, before he leaves
    if (mStockWaitOut && mWorld.mThrowablesOut == 0 && mAuto && mTask && mAbe.mOnGround && !mAbe.mTransition && mState == BotState::eRunning)
    {
        Log("no rock is out of his hands now: thinking again");
        mStockWaitOut = false;
        mTask.reset();
        mTaskAction.clear();
        mKeptPlan.clear();
        mPilotActive = false;
    }
}

// Bees after him: on at a run, a walk under way too.
void Bot::HurryWhenBeesAreAfterHim()
{
    // Bees after him: on at a run, a walk under way too (Monsaic Lines' path 2: walked on to a stop by the nest of
    // 2394,1123 as its bees came, stung where he stood until he died)
    if (!mWorld.mBeesAfter.empty())
    {
        if (!Hurry() && mAuto && mPilotActive && mPilotForTask && mPilot.Current().mKind == Prim::Kind::eMoveTo && !mPilot.Current().mKeen)
        {
            mPilot.Start(Keen(mPilot.Current()), mAbe);
        }
        mHurrySeen = true;
        mHurryFrame = mAbe.mFrame;
    }
}

// A Slig has woken while he is on his way: wait a moment (not out of the run-up of a running jump), and note how many
// are awake.
void Bot::WaitAMomentWhenASligWakes(UpdateNotes& notes)
{
    const auto& awake = notes.mAwake;

    if (awake > mLastAwakeSligs && mPilotActive && mPilotForTask && mAuto && mAbe.mOnGround && mPilot.Current().mKind != Prim::Kind::eRunJump && !(Hurry() && ((mPilot.Current().mKind == Prim::Kind::eMoveTo && mPilot.Current().mKeen) || mPilot.Current().mKind == Prim::Kind::ePress)))
    {
        mPilot.Start(Prim::Wait(2), mAbe);
    }
    mLastAwakeSligs = awake;
}

// What the task won't wait for the end of its move for: it cuts in.
void Bot::CutInWhereTheTaskWontWait()
{
    // What the task won't wait for the end of its Prim for (not a wait: that is what it does about it)
    if (mAuto && mPilotActive && mPilotForTask && !mReflex && mTask && !mAbe.mTransition && mState == BotState::eRunning && mPilot.Current().mKind != Prim::Kind::eWait && mTask->CutsIn(*this))
    {
        mPilot.Start(Prim::Wait(1), mAbe);
    }
}

// A Slog (or a Scrab) is after him while he is on his way: what he waits out gives way to the run away from it that
// has to start.
void Bot::RunFromASlogOrAScrabThatIsAfterHim()
{
    // Coming down next to a Slog: what he was waiting out in the air gives way to the run that has to start
    // as he lands. And one that wakes or comes while he is on his way somewhere is not left until he is there.
    if (mAuto && mPilotActive && !mReflex && !mAbe.mTransition && mState == BotState::eRunning)
    {
        std::unique_ptr<Task> flee = MakeSlogFlee();
        const bool fromSlog = flee != nullptr;
        if (!flee)
        {
            flee = MakeScrabFlee();
        }
        if (flee)
        {
            const TaskStep step = flee->Next(*this, "");
            if (step.mKind == TaskStep::Kind::ePrim)
            {
                mReflex = std::move(flee);
                mPilot.Start(Keen(step.mPrim), mAbe);
                mPilotForTask = true;
                // (a run off a Slog on the way counts against the step as one between steps does: uncounted, the Rupture
                // Farms return's path 2 had him down the hoist of 2363 onto the floor of a Slog awake at 2662 and back up,
                // every 71 frames for 200,000 frames, the step taken again each time. Not a Scrab's: one wanders off its
                // spot in time, and counted, the Scrabanian Temple's path 4 was given up on the Scrab of 3487, seed 2.)
                if (fromSlog)
                {
                    NoteFleeTurn();
                }
            }
        }
    }
}

// AO: at a run along a floor at a Scrab on it, over it with a running jump as it comes, and on.
void Bot::RunOverAScrabWithARunningJump()
{
    // AO: at a run along a floor at a Scrab on it, over it with a running jump as it comes, onto the floor past it, and
    // on. Measured in the Scrabanian Temple's path 4 ("A Scrab is on a ledge but you have the element of surprise.
    // Run right at him"): run from 2288 at the one at 2513, the jump from 2488, 25 short of it, cleared it and he ran on
    // off the screen (a running jump goes some 100; from 150 short he came down in front of it). It strikes from 38
    // off, and the run only takes the jump on its frames 0, 4, 8 and 12 (Abe::Motion_35_RunLoop), some 25 apart: the
    // hop is held for the one that comes 45 to 70 short of it.
    if (!mIsAe && mAuto && mPilotActive && mPilotForTask && !mReflex && !mAbe.mTransition && mState == BotState::eRunning && mAbe.mOnGround && mAbe.mMove == Move::eRun && mKnow)
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 dir = mAbe.mFacingLeft ? -1 : 1;
        const s32 scale = mAbe.mHalfScale ? 2 : 1;
        for (const ScrabAt& scrab : mWorld.mScrabs)
        {
            const s32 toCheck = (4 - mAbe.mAnimFrame % 4) % 4;
            const s32 ahead = (scrab.mX - mAbe.mX) * dir * scale - toCheck * 624 / 100;
            const s32 land = nav.NodeAt(scrab.mX + dir * 75 / scale, mAbe.mY, mAbe.mHalfScale, 12);
            const s32 here = AbeNode();
            if (scrab.mPossessed || scrab.mHalf != mAbe.mHalfScale || std::abs(scrab.mY - mAbe.mY) * scale > 30 || ahead < 45 || ahead > 70 || land < 0 || here < 0 ||
                nav.Nodes()[land].mLine != nav.Nodes()[here].mLine || nav.Nodes()[land].mHazard)
            {
                continue;
            }
            Log("at a run at the Scrab at " + std::to_string(scrab.mX) + "," + std::to_string(scrab.mY) + ": over it with a running jump");
            mPilot.Start(Prim::Wait(toCheck + 1, (dir < 0 ? Btn::eLeft : Btn::eRight) | Btn::eRun | Btn::eHop), mAbe);
            mPilotForTask = true;
            break;
        }
    }
}

// AE, the Brewery: at a run along a floor at a Sloggie that runs at him, over it with a running jump.
void Bot::RunOverASloggieWithARunningJump()
{
    // AE, saving them, in the Brewery: at a run along a floor at a Sloggie that runs at him, over it with a running
    // jump. Zulag 8's third lever (#6001): the Sloggie it lets out at 2525 comes along the floor at him, and the run
    // to the running jump up onto the ledge over where it came out met it at 2424, bitten in 6 tries of 7. It leaps
    // at him from 3 grid off when facing him and level with him, on its run's frames 4 and 7 (Slog.cpp), and level
    // with it is up to the jump's 4th frame and from its 13th (his middle against its middle). Over it from 56 short
    // as the jump began, he came down at 2486 with it turning behind him and was up the hoist of 2537 before it was
    // back (s22/brew/zjd). Some 9.4 a frame closer on the ground and 12.5 in the air: taken from 70 to 140 short as
    // the jump begins. The run takes the jump on its frames 0, 4, 8 and 12 only (Abe::Motion_33_RunLoop).
    if (mIsAe && SavesMudokons() && mWorld.mBrewery && mAuto && mPilotActive && mPilotForTask && !mReflex && !mAbe.mTransition && mState == BotState::eRunning && mAbe.mOnGround && mAbe.mMotion == 33 &&
        !mAbe.mHalfScale && mKnow)
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 dir = mAbe.mFacingLeft ? -1 : 1;
        const s32 toCheck = (4 - mAbe.mAnimFrame % 4) % 4;
        const s32 here = AbeNode();
        // (where he comes down: some 100 on from where he leaves the floor, on the same floor)
        const s32 land = nav.NodeAt(mAbe.mX + dir * ((toCheck + 1) * 624 / 100 + 100), mAbe.mY, false, 13);
        for (const SlogAt& slog : mWorld.mSlogs)
        {
            // (how far off it is as the jump begins, the frame after the one it is taken on)
            const s32 ahead = (slog.mX - mAbe.mX) * dir - (toCheck + 1) * 94 / 10;
            if (!slog.mHalf || slog.mAsleep || !slog.mChasing || slog.mMotion != 2 || slog.mFacesLeft != (dir > 0) || std::abs(slog.mY - mAbe.mY) > 15 || ahead < 70 || ahead > 140 || land < 0 || here < 0 ||
                nav.Nodes()[land].mLine != nav.Nodes()[here].mLine || nav.Nodes()[land].mHazard)
            {
                continue;
            }
            Log("at a run at the Sloggie at " + std::to_string(slog.mX) + "," + std::to_string(slog.mY) + ": over it with a running jump");
            mPilot.Start(Prim::Wait(toCheck + 1, (dir < 0 ? Btn::eLeft : Btn::eRight) | Btn::eRun | Btn::eHop), mAbe);
            mPilotForTask = true;
            break;
        }
    }
}

// The Sligs and Slogs about have changed: say where they are.
void Bot::SayWhereTheSligsAndSlogsAre(UpdateNotes& notes)
{
    const auto& sligs = notes.mSligs;

    if (sligs != mLastSligs)
    {
        std::string slogs;
        for (const SlogAt& slog : mWorld.mSlogs)
        {
            slogs += " " + std::to_string(slog.mX) + "," + std::to_string(slog.mY) + (slog.mAsleep ? " asleep" : "");
        }
        if (!slogs.empty())
        {
            Log("Slogs:" + slogs);
        }
        std::string text = "Sligs:";
        for (const SligAt& slig : mWorld.mSligs)
        {
            text += " " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + (slig.mAsleep ? " asleep" : slig.mFacingLeft ? " L" : " R");
        }
        Log(text);
        mLastSligs = sligs;
    }
}

} // namespace BotAe
