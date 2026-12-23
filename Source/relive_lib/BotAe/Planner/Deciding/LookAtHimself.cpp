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
#include "../../Actions/Items/BlowMine.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Run/BotHelpers.hpp"

#include "Replanning.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// AE: in a side trip, remember how many Mudokons were rescued when he came in (gives no plan).
std::optional<bool> Bot::NoteTheSideTripRescueCount(Replanning& re)
{
    mUnseenMerged = false;
    if (mIsAe && SavesMudokons() && mSideTrips.count(mAbe.mPath) != 0)
    {
        mTripRescued.emplace(mAbe.mLevel * 1000 + mAbe.mPath, mWorld.mRescued);
    }
    return std::nullopt;
}

// Finds his cell on the map and notes the targets worth a grenade (fills know, abeNode).
std::optional<bool> Bot::FindWhereHeIsAndNoteGrenadeTargets(Replanning& re)
{
    re.mKnow = mKnow;
    const PathKnowledge*& know = re.mKnow;
    re.mAbeNode = AbeNode();
    const s32& abeNode = re.mAbeNode;
    NoteGrenadeTargets(know, abeNode);
    return std::nullopt;
}

// AE: loaded from a save made in a secret: act as if he had gone in by its bird portal.
std::optional<bool> Bot::GoIntoTheSecretASaveBelongsTo(Replanning& re)
{
    const PathKnowledge*& know = re.mKnow;
    const s32& abeNode = re.mAbeNode;

    // (AE, saving them: in a secret by a save made in it (loaded there), by its bird portal's far end, as if gone in by
    // the portal: mSecretPortal. The save there is the one before it.)
    if (mIsAe && SavesMudokons() && mSecretPortal < 0 && !mCheckpoints.empty() && know && abeNode >= 0)
    {
        const NavGraph& nav = know->mNav;
        const NavNode& at = nav.Nodes()[abeNode];
        std::vector<char> hot;
        for (s32 k = 0; k < static_cast<s32>(nav.Edges().size()); k++)
        {
            const NavEdge& e = nav.Edges()[k];
            const NavNode& out = nav.Nodes()[e.mTo];
            if (e.mKind != EdgeKind::ePortal || out.mLine != at.mLine || std::abs(out.mX - at.mX) > 3 * NavGraph::GridStep(at.mHalf))
            {
                continue;
            }
            if (hot.empty())
            {
                hot = ScrabWaryTask::Hot(*this);
            }
            if (hot[e.mFrom] && IntoSecret(k, false))
            {
                break;
            }
        }
    }
    return std::nullopt;
}

// AE: the plan in hand is for a Mudokon of a secret given up on: drop it.
std::optional<bool> Bot::ThinkAgainAboutAGivenUpSecret(Replanning& re)
{
    // (nor is the plan in hand for a Mudokon of a secret given up on kept: going back puts it back, and it led into the
    // secret again, three more deaths at its portal's Scrab, seed 2 from the Mudanchee hub)
    if (mIsAe && SavesMudokons() && !mKeptPlan.empty() && mKeptGoalId.Is(GoalKind::eSaveMud) && !mSecretsGivenUp.empty())
    {
        const u32 id = mKeptGoalId.mSubject;
        if (mSecretsGivenUp.count({mAbe.mLevel * 1000 + mAbe.mPath, id}) != 0)
        {
            Log("the plan in hand is for Mudokon#" + std::to_string(id) + " of a secret given up on: thought out again");
            mKeptPlan.clear();
        }
    }
    return std::nullopt;
}

// AE: he is in a Paramite that no task has: chant out of it.
std::optional<bool> Bot::ChantOutOfAParamiteNoTaskHas(Replanning& re)
{
    // AE, saving them: in a Paramite no task has: chanted out of. The chant for a rescue takes the nearest Paramite on his
    // screen as well, of the other size where there is none of his ("after releasing the Paramite that you unintentionally
    // possessed while keeping the bird portal open"): the Mudomo vault's path 14, the one on the plate at 412,379.
    if (mIsAe && SavesMudokons())
    {
        bool inParamite = false;
        for (const ParamiteAt& p : mWorld.mParamites)
        {
            inParamite = inParamite || p.mPossessed;
        }
        if (inParamite && mStrayParamiteChants < 60)
        {
            if (mStrayParamiteChants++ == 0)
            {
                Log("in a Paramite that no task has: chanted out of");
            }
            mPilot.Start(Prim::Wait(20, Btn::eChant), mAbe);
            mPilotActive = true;
            mPilotForTask = false;
            return true;
        }
        mStrayParamiteChants = inParamite ? mStrayParamiteChants : 0;
    }
    return std::nullopt;
}

// AE: in a trance and what he is in is out of sight (on its way somewhere): look again shortly.
std::optional<bool> Bot::WaitWhileTheThingHeIsInIsOnItsWay(Replanning& re)
{
    // In his trance (Abe's Motion_112_Chant, with nothing held) and what he is in not to be seen: it is on its way
    // somewhere (a Glukkon through a teleporter, to another level's copy of the path). Looked at again shortly.
    if (mIsAe && mAbe.mMotion == 112 && !(mBits & Btn::eChant))
    {
        bool in = mWorld.mCrawlerMine;
        for (const GlukkonAt& g : mWorld.mGlukkons)
        {
            in = in || g.mPossessed;
        }
        for (const SligAt& s : mWorld.mSligs)
        {
            in = in || s.mPossessed;
        }
        // (AE, saving them, the Barracks' path 14, Secret 20: in the map's flying Slig, kept after lever 70 for lever 61: on
        // at once, the moving mines lever 70 lets go are on their way. Waited for here, one got it where it was, 210
        // frames on, s20/runs/n13s2)
        in = in || (SavesMudokons() && mWorld.mBarracks && mAbe.mPath == 14 && mWorld.mFlown.mLive);
        if (!in && ++mTranceWaits < 150)
        {
            mPilot.Start(Prim::Wait(10), mAbe);
            mPilotActive = true;
            mPilotForTask = false;
            return true;
        }
        mTranceWaits = in ? 0 : mTranceWaits;
    }
    return std::nullopt;
}

// AO: he is in a Slig that no task has: chant out of it.
std::optional<bool> Bot::ChantOutOfASligNoTaskHas(Replanning& re)
{
    // AO: in a Slig no task has, the plan begun as Abe: chanted out of, it bursts. Abe stands in his trance meanwhile
    // and what the plan presses moves the Slig. (A take-over given up on just as the chant had picked the Slig, which is
    // his 30 frames on: the Rupture Farms return's path 18 from the Stock Yards, rf/exp/syr4b.txt, "walk from 2313,215
    // stuck" for good.)
    if (!mIsAe)
    {
        bool inSlig = false;
        for (const SligAt& s : mWorld.mSligs)
        {
            inSlig = inSlig || s.mPossessed;
        }
        if (inSlig && mStraySligChants < 60)
        {
            if (mStraySligChants++ == 0)
            {
                Log("in a Slig that no task has: chanted out of");
            }
            mTask.reset();
            mTaskAction.clear();
            mPilot.Start(Prim::Wait(20, Btn::eChant), mAbe);
            mPilotActive = true;
            mPilotForTask = false;
            return true;
        }
        mStraySligChants = inSlig ? mStraySligChants : 0;
    }
    return std::nullopt;
}

// In the air, on a lift or in a door: wait and look again shortly, or give up (STUCK) when it takes too long.
std::optional<bool> Bot::WaitToLandOrToComeOutOfADoor(Replanning& re)
{
    const s32& abeNode = re.mAbeNode;

    // (in a door, AE's Motion_114_DoorEnter and Motion_115_DoorExit: he is where he was until he is out of it,
    // and in FeeCo's path 4 that was a cell of the path he had come into)
    // (AO's are 156 and 157: Zulag 3's path 12, come in at its door of 2602 from path 9 while still at 315,317 as he
    // was in path 9, its door of 305 to the hub taken for where he was, and back to path 9 he went, over and over)
    const bool inDoor = mIsAe ? (mAbe.mMotion == 114 || mAbe.mMotion == 115) : (mAbe.mMotion == 156 || mAbe.mMotion == 157);
    if (abeNode < 0 || inDoor || (mAbe.mMove == Move::eAir && !mAbe.mOnGround))
    {
        // In the air (out of a bird portal as well, which leaves him at a floor's height before he has landed), on
        // a lift, mid door: look again shortly
        // (out of a bird portal he hangs in the air for a second or two)
        // (in a door the wait is the door's, however long the path behind it takes to come)
        if (!inDoor && ++mLogicWaits > (abeNode < 0 ? 60 : 400))
        {
            Stuck(StuckWhy::eNoPlan, "no_plan: Abe isn't on a floor the nav graph knows, at " + std::to_string(mAbe.mX) + "," + std::to_string(mAbe.mY));
            return false;
        }
        mTask = std::make_unique<GoToTask>("wait to land", [](s32)
                                           { return true; });
        mTaskAction.clear();
        return true;
    }
    return std::nullopt;
}

// A mine has gone since the last look: throws that had only the mine to hit may work now.
std::optional<bool> Bot::AllowThrowsAgainWhenAMineIsGone(Replanning& re)
{
    // A mine has gone since the last look: throws that had nothing to hit but the mine in front may work now
    re.mMines = BlowMineTask::LiveMines(mWorld);
    const s32& mines = re.mMines;
    if (mines < mLastMines)
    {
        for (auto it = mFailedActions.begin(); it != mFailedActions.end();)
        {
            it = it->first.compare(0, 8, "Blow up ") == 0 ? mFailedActions.erase(it) : std::next(it);
        }
        // (and the mines given up on are worth another go)
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eMine && !e.mGone)
            {
                mExplored.erase({mAbe.mLevel * 1000 + mAbe.mPath, Key::Switch(e.mSwitch)});
            }
        }
    }
    mLastMines = mines;
    return std::nullopt;
}

// A switch tried for the sake of it has changed: do not try it again (unless a checkpoint put it back).
std::optional<bool> Bot::NoteSwitchesThatChanged(Replanning& re)
{
    // A switch tried for the sake of it has changed: don't try it again
    // (one that a checkpoint put back is as it was before it was tried, and is to be tried again: taken for tried,
    // there was nothing left to do after a death past the sensor of Bonewerkz' Executive Office, and that was the
    // end)
    for (s32 i = 0; i < 256; i++)
    {
        if (mWorld.mSwitches[i] != mLastSwitches[i])
        {
            if (mAbe.mFrame <= mSwitchesPutBackUntil || !mSwitchesPutBackSeen)
            {
                mExplored.erase({mAbe.mLevel * 1000 + mAbe.mPath, Key::Switch(i)});
            }
            else
            {
                mExplored.insert({mAbe.mLevel * 1000 + mAbe.mPath, Key::Switch(i)});
            }
            mLastSwitches[i] = mWorld.mSwitches[i];
        }
    }
    mSwitchesPutBackSeen = true;
    return std::nullopt;
}

} // namespace BotAe
