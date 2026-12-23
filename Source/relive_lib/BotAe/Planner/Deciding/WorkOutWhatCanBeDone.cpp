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

// Builds the domain (what exists and what each action does) and the actions he can use now (fills domain, actions).
std::optional<bool> Bot::BuildWhatCanBeDone(Replanning& re)
{
    BaseMap& map = re.mMap;
    const PathKnowledge*& know = re.mKnow;
    const s32& abeNode = re.mAbeNode;

    re.mDomain = BuildDomain(know, abeNode);
    Domain& domain = re.mDomain;
    StuckGoalsAgain(domain);
    re.mActions = UsableActions(map, domain);
    mRockReserveOn = false;
    return std::nullopt;
}

// Waits for the rocks held back for later to be put back (see RockReserve).
std::optional<bool> Bot::WaitForTheRockReserve(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;

    if (RockReserve(domain, actions))
    {
        mPilot.Start(Prim::Wait(10), mAbe);
        mPilotActive = true;
        mPilotForTask = false;
        return true;
    }
    return std::nullopt;
}

// AE: a Mudokon given up on is tried again when Mudokons were rescued on its screen.
std::optional<bool> Bot::TryAGivenUpMudokonAgainWhenOthersWereRescuedNearIt(Replanning& re)
{
    // (AE, saving them: one given up on for setting out on it over and over with nothing saved, on his screen as Mudokons
    // are rescued there: tried again. Bonewerkz' path 4, Secret 25: #20003 and #20004 given up among the mines of the second
    // boiler on the way to it; #20001 and #20002 beside them rescued there, and those two left behind.)
    if (mIsAe && SavesMudokons() && mWorld.mRescued != mRevivedAtRescued)
    {
        const bool more = mRevivedAtRescued >= 0 && mWorld.mRescued > mRevivedAtRescued;
        mRevivedAtRescued = mWorld.mRescued;
        const s32 here = mAbe.mLevel * 1000 + mAbe.mPath;
        const s32 cam = mKnow ? mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5) : -1;
        for (const Entity& e : more && cam >= 0 ? mWorld.mEntities : NoneOf<Entity>())
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone && mKnow->mNav.CameraOf(e.mLive ? e.mLiveX : e.CentreX(), (e.mLive ? e.mLiveY : e.mY2) - 5) == cam &&
                mGoalsGivenUp.erase({here, "Save Mudokon#" + std::to_string(e.mId)}) != 0)
            {
                Log("Mudokon#" + std::to_string(e.mId) + " tried again: Mudokons were rescued on its screen");
            }
        }
    }
    return std::nullopt;
}

// AO: rescues that failed with ways ruled out: those ways allowed again and the rescues tried once more before
// leaving.
std::optional<bool> Bot::TryTheFailedRescuesAgainBeforeLeaving(Replanning& re)
{
    BaseMap& map = re.mMap;
    const PathKnowledge*& know = re.mKnow;
    const s32& abeNode = re.mAbeNode;
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;

    // (AO, saving them: none left here that can be gone for, but some whose rescue was tried and failed, with ways of the path
    // ruled out: those ways allowed again and the rescues tried once more before the way out is gone for. RuptureFarms' path 15:
    // walk 5535->5510 of the 794 floor ruled out after 900 frames' wait for the drill of 5493..5517 while #11012 was fetched,
    // and #11005 beside it then had no way to it; left behind at the way out, killed 1 on all four seeds of sy3g1.)
    if (!mIsAe && SavesMudokons() && mKnow && !mKnow->mBannedEdges.empty() && mGiveUpRetries[mAbe.mLevel * 1000 + mAbe.mPath] < kAoLeaveRetries &&
        (mGiveUpRetryFrame.count(mAbe.mLevel * 1000 + mAbe.mPath) == 0 || mAbe.mFrame > mGiveUpRetryFrame[mAbe.mLevel * 1000 + mAbe.mPath] + 5000))
    {
        const s32 here = mAbe.mLevel * 1000 + mAbe.mPath;
        bool anyGoable = false;
        const auto goable = [&](u32 id)
        {
            if (domain.mStart.Has({Key::Mud(id), 1}) || mSecretsGivenUp.count({here, id}) != 0)
            {
                return true;
            }
            const bool can = mGoalsGivenUp.count({here, "Save Mudokon#" + std::to_string(id)}) == 0 && Goap::Planner::Short(domain.mStart, {{Key::Mud(id), 1}}, actions) >= 0;
            anyGoable = anyGoable || can;
            return can;
        };
        const std::vector<u32> left = AoFailedRescuesLeft(mWorld, mFailedActions, goable);
        if (!anyGoable && !left.empty())
        {
            const s32 round = ++mGiveUpRetries[here];
            mGiveUpRetryFrame[here] = mAbe.mFrame;
            std::string ids;
            for (const u32 id : left)
            {
                const std::string tag = "Mudokon#" + std::to_string(id);
                ids += " " + tag;
                mGoalsGivenUp.erase({here, "Save " + tag});
                for (auto it = mFailedActions.begin(); it != mFailedActions.end();)
                {
                    const std::size_t at = it->first.find(tag);
                    const std::size_t end = at + tag.size();
                    const bool his = at != std::string::npos && (end >= it->first.size() || !std::isdigit(static_cast<unsigned char>(it->first[end])));
                    it = his ? mFailedActions.erase(it) : std::next(it);
                }
            }
            Log("the Mudokons left here had their rescues fail:" + ids + ": tried again before leaving, with the " + std::to_string(mKnow->mBannedEdges.size()) + " ways ruled out here allowed again (" +
                std::to_string(round) + " of " + std::to_string(kAoLeaveRetries) + ")");
            mKnow->mBannedEdges.clear();
            domain = BuildDomain(know, abeNode);
            StuckGoalsAgain(domain);
            actions = UsableActions(map, domain);
        }
    }
    return std::nullopt;
}

// AE: remember how many Mudokons are left on this path and the switches as they are, for a return later.
std::optional<bool> Bot::NoteHowManyMudokonsAreLeftHere(Replanning& re)
{
    // (AE, saving them: no Mudokon gone for with a flying Slig a spawner let out on his screen, while the plan has one to
    // take over: that first, before it gets him and those that follow him. The Barracks' Bombing Range: the lever of 210
    // let one out at 562,1500, the next think went for Mudokon#3006, and the flying Slig came down on him and the two wired
    // Mudokons at 787,1500, every time.)
    // (AE, saving them: how many Mudokons are left here, and the switches as they are, for a return later, ExitAllowed)
    if (mIsAe && SavesMudokons())
    {
        s32 left = 0;
        const s32 here = mAbe.mLevel * 1000 + mAbe.mPath;
        for (const Entity& e : mWorld.mEntities)
        {
            left += e.mKind == EntityKind::eMudokon && !e.mGone && !e.mRingGiver && !mWorld.CantCure(e) && mGoalsGivenUp.count({here, "Save Mudokon#" + std::to_string(e.mId)}) == 0 &&
                            mSecretsGivenUp.count({here, e.mId}) == 0
                        ? 1
                        : 0;
        }
        PathLeft& was = mPathLeft[here];
        was.mMudokons = left;
        if (mPathLeftLast != here)
        {
            was.mCams.insert(mAbe.mCamera);
            was.mArrivals++;
            mPathLeftLast = here;
        }
        for (s32 sw = 0; sw < 256; sw++)
        {
            was.mSwitches[sw] = static_cast<u8>(mWorld.Switch(sw) & 0xff);
        }
    }
    return std::nullopt;
}

// AE, Barracks: a flying Slig was let out on his screen and the plan has one to take over: no Mudokon first (fills
// flierFirst).
std::optional<bool> Bot::LookForAFlyingSligLetOutOnHisScreen(Replanning& re)
{
    std::vector<Goap::Action>& actions = re.mActions;

    re.mFlierFirst = false;
    bool& flierFirst = re.mFlierFirst;
    if (mIsAe && SavesMudokons() && mKnow && mWorld.mBarracks)
    {
        const s32 cam = mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5);
        bool onScreen = false;
        for (const FlierAt& flier : mWorld.mFliers)
        {
            onScreen = onScreen || (flier.mEntity == 0 && flier.mHalf == mAbe.mHalfScale && mKnow->mNav.CameraOf(flier.mX, flier.mY) == cam);
        }
        for (const Goap::Action& a : onScreen ? actions : NoneOf<Goap::Action>())
        {
            flierFirst = flierFirst || a.mName.find("flying Slig of FlierSpawner#") != std::string::npos;
        }
        if (flierFirst && mFlierFirstSaid != static_cast<s32>(mAbe.mFrame) / 1000)
        {
            mFlierFirstSaid = static_cast<s32>(mAbe.mFrame) / 1000;
            Log("a flying Slig let out on his screen, and the plan has one to take over: no Mudokon gone for till then");
        }
    }
    return std::nullopt;
}

} // namespace BotAe
