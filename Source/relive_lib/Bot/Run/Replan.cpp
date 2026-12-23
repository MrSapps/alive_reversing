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
#include "../Actions/Items/BlowMine.hpp"
#include "../Moves/GoTo.hpp"
#include "../Actions/Scrabs/ScrabWary.hpp"
#include "BotHelpers.hpp"

namespace Bot {

bool Bot::Replan(BaseMap& map)
{
    mUnseenMerged = false;
    if (mIsAe && SavesMudokons() && mSideTrips.count(mAbe.mPath) != 0)
    {
        mTripRescued.emplace(mAbe.mLevel * 1000 + mAbe.mPath, mWorld.mRescued);
    }
    const PathKnowledge* know = mKnow;
    const s32 abeNode = AbeNode();
    NoteGrenadeTargets(know, abeNode);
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

    // A mine has gone since the last look: throws that had nothing to hit but the mine in front may work now
    const s32 mines = BlowMineTask::LiveMines(mWorld);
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
    Domain domain = BuildDomain(know, abeNode);
    StuckGoalsAgain(domain);
    std::vector<Goap::Action> actions = UsableActions(map, domain);
    mRockReserveOn = false;
    if (RockReserve(domain, actions))
    {
        mPilot.Start(Prim::Wait(10), mAbe);
        mPilotActive = true;
        mPilotForTask = false;
        return true;
    }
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
    // (AE, saving them, the Brewery: Zulag 1's two angry workers, once their rescue is spent (GiveUpZulagOne), are left, and
    // the path is got out of as a run to the ending does it, by the Glukkon to the exit. Their rescue needs the guide's three
    // Glukkons, the lift and a Slig at the lever of 157; planned for with no bound, they had him die hundreds of times and end
    // STUCK in the path.)
    const bool zulagOneForNow = mZulagOneGivenUp && mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 1;
    if (zulagOneForNow)
    {
        bool first = false;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone)
            {
                first = mGoalsGivenUp.insert({mAbe.mLevel * 1000 + mAbe.mPath, "Save Mudokon#" + std::to_string(e.mId)}).second || first;
            }
        }
        if (first && !mZulagOneSaid)
        {
            mZulagOneSaid = true;
            Log("Zulag 1: its Mudokons are left for now, out by the way a run to the ending takes");
        }
    }
    // (AE, saving them, the Brewery: none left here that can be gone for, given up on or their rescues ruled out, but some
    // that could be with those allowed again: tried again, a few times over, before the way out is gone for. The way out
    // shuts the hub door on them: each rescue failure was a Mudokon lost. Zulag 4's path 19: the rescues of the three cured
    // ones failed twice each on twenty presses, and he turned the exit wheel.)
    // (a round at most every 5,000 frames: rounds one after another as a crossing fails use them all up for nothing)
    if (mIsAe && SavesMudokons() && mWorld.mBrewery && !zulagOneForNow && mGiveUpRetries[mAbe.mLevel * 1000 + mAbe.mPath] < 3 &&
        (mGiveUpRetryFrame.count(mAbe.mLevel * 1000 + mAbe.mPath) == 0 || mAbe.mFrame > mGiveUpRetryFrame[mAbe.mLevel * 1000 + mAbe.mPath] + 5000))
    {
        const s32 here = mAbe.mLevel * 1000 + mAbe.mPath;
        bool goable = false;
        std::vector<u32> blocked;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind != EntityKind::eMudokon || e.mGone || e.mRingGiver || mWorld.CantCure(e) || mSecretsGivenUp.count({here, e.mId}) != 0 || domain.mStart.Has({Key::Mud(e.mId), 1}))
            {
                continue;
            }
            const std::vector<Goap::Fact> goal{{Key::Mud(e.mId), 1}};
            const bool givenUp = mGoalsGivenUp.count({here, "Save Mudokon#" + std::to_string(e.mId)}) != 0;
            if (!givenUp && Goap::Planner::Short(domain.mStart, goal, actions) >= 0)
            {
                goable = true;
                break;
            }
            if (Goap::Planner::Short(domain.mStart, goal, domain.mActions) >= 0)
            {
                blocked.push_back(e.mId);
            }
        }
        if (!goable && !blocked.empty())
        {
            const s32 round = ++mGiveUpRetries[here];
            mGiveUpRetryFrame[here] = mAbe.mFrame;
            std::string ids;
            for (const u32 id : blocked)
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
            Log("the Mudokons left here were all given up on or their rescues ruled out:" + ids + ": tried again before leaving (" + std::to_string(round) + " of 3)");
            actions = UsableActions(map, domain);
        }
    }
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
    bool flierFirst = false;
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
    // The goals in the order they matter: the Mudokons this ending rescues (the cheapest first), then the way out
    std::vector<GoalSpec> goals;
    u32 mudIndex = 0;
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon)
        {
            continue;
        }
        if (!e.mGone && mProfile.Rescues(mudIndex) && flierFirst)
        {
            mudIndex++;
            continue;
        }
        if (!e.mGone && mProfile.Rescues(mudIndex))
        {
            // (AE, saving them: not one given up on for setting out on it over and over with nothing saved)
            // (nor a sick one while he has no power to cure it: Domain::SickForNow. Necrum's path 3, till after the trials.)
            // (nor one in a secret area given up on: Bot::SecretFailed)
            if (SaveGoalSkipped(e))
            {
                mudIndex++;
                continue;
            }
            goals.push_back({"Save Mudokon#" + std::to_string(e.mId), {{Key::Mud(e.mId), 1}}, GoalId{GoalKind::eSaveMud, e.mId}});
        }
        // (AE, killing them: not one whose rescue sets a switch, a door's or a lift's: the way on can need it. The Mines' path 1,
        // #7005's rescue opens the slam door of sw101 at 2500: slapped dead, there was no way on, ka/k0)
        else if (!e.mGone && mProfile.Kills(mudIndex) && !(mIsAe && e.mSwitch > 1))
        {
            goals.push_back({"Kill Mudokon#" + std::to_string(e.mId), {{Key::Mud(e.mId), 2}}, GoalId{GoalKind::eKillMud, e.mId}});
        }
        mudIndex++;
    }
    // (AE, saving them, the Barracks: the ways banned for the Sligs in the background of a screen open again once none of
    // those is left. Block 1: the fall 987,340 -> 1012,420 banned under #5009 and the other, which a take-over then burst;
    // the way #5016 had to follow him down to the portal stayed shut, "no way the ones following him can come by".)
    if (mIsAe && SavesMudokons() && mWorld.mBarracks && mKnow)
    {
        for (auto it = mZBans.begin(); it != mZBans.end();)
        {
            if (it->first.first != mAbe.mLevel * 1000 + mAbe.mPath)
            {
                ++it;
                continue;
            }
            bool left = false;
            for (const SligAt& slig : mWorld.mSligs)
            {
                left = left || (slig.mZShoot && !slig.mPossessed && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == it->first.second);
            }
            if (left)
            {
                ++it;
                continue;
            }
            for (const s32 edge : it->second)
            {
                mKnow->mBannedEdges.erase(edge);
            }
            Log("the Sligs in the background of camera " + std::to_string(it->first.second) + " are gone: " + std::to_string(it->second.size()) + " ways banned for them open again");
            it = mZBans.erase(it);
        }
    }
    // (AE, saving them, the Barracks: on a screen where a task ran out of steps under Sligs in the background, those Sligs
    // first, while that can be done: Bot::mZStalled. AO, saving them, anywhere: Domain's lone one in the background,
    // RuptureFarms' "chant and explode that tiny Slig in the background".)
    if (SavesMudokons() && (!mIsAe || mWorld.mBarracks) && mKnow)
    {
        std::vector<GoalSpec> bursts;
        for (const SligAt& slig : mWorld.mSligs)
        {
            const s32 cam = mKnow->mNav.CameraOf(slig.mX, slig.mY - 5);
            if (slig.mZShoot && !slig.mPossessed && slig.mId != 0 && mZStalled.count({mAbe.mLevel * 1000 + mAbe.mPath, cam}) != 0 &&
                Goap::Planner::Short(domain.mStart, {{Key::Mud(slig.mId), 2}}, actions) >= 0)
            {
                bursts.push_back({"Burst Slig#" + std::to_string(slig.mId), {{Key::Mud(slig.mId), 2}}, GoalId{}});
            }
        }
        if (!bursts.empty())
        {
            goals = bursts;
        }
    }
    // (AE, saving them, the Barracks: a flying Slig let out on his screen for the plan, and an orb over a rescue portal it
    // can burst by: that first, while the screen on the way to it has no other flying Slig. The Barracks' path 14: let out
    // by the lever of 210, it went to pull the lever of 214 first, which lets out another on that lever's screen; on to the
    // orb #5001 after, it met that one and the one of the orb's screen, and was shot every time. Guide: "Fly the Slig to
    // the right and blow up the other Sligs you encounter, then ... pull the lever".)
    if (flierFirst && mIsAe && SavesMudokons() && mWorld.mBarracks && mKnow)
    {
        std::vector<GoalSpec> orbs;
        for (const Entity& orb : mWorld.mEntities)
        {
            if (orb.mKind != EntityKind::eSecurityOrb || orb.mGone)
            {
                continue;
            }
            const std::vector<Goap::Fact> gone{{Key::Switch(World::HazardSwitch(orb.mId)), 1}};
            if (Goap::Planner::Short(domain.mStart, gone, actions) >= 0)
            {
                orbs.push_back({"Burst SecurityOrb#" + std::to_string(orb.mId) + " with the flying Slig first", gone, GoalId{}});
            }
        }
        if (!orbs.empty())
        {
            goals = orbs;
        }
    }

    // The ones that look nearest first: after a few that can be done the rest aren't worth the thinking
    std::vector<std::pair<s32, std::size_t>> order;
    std::string unreachable;
    bool unreachableSave = false;
    mSaveMisses = 0;
    for (std::size_t i = 0; i < goals.size(); i++)
    {
        const s32 est = Goap::Planner::Short(domain.mStart, goals[i].second, actions);
        if (est < 0)
        {
            CantBeHadDiag(goals[i].first, goals[i].mId, actions, domain);
            unreachable += goals[i].first + ": can't be had from here; ";
            unreachableSave = unreachableSave || goals[i].mId.Is(GoalKind::eSaveMud);
            if (goals[i].mId.Is(GoalKind::eSaveMud))
            {
                mSaveMisses++;
            }
            continue;
        }
        order.push_back({est, i});
    }
    std::stable_sort(order.begin(), order.end());
    // (AE, saving them, the Barracks: of the Mudokons saved at the bird portal of the cheapest one, not that one where another
    // lies well below it: the Barracks' lifts are ridden up, their rides down are shot. Block 2: #14000 at 937,720 was saved
    // first and #10008/#10009 on the floor at 837,1500 were left behind lift 33, whose ride down the Sligs in the background
    // shoot. "Slap some sense into the Mudokons. Bring them right to the lift. Ride the lift up ... Take the Mudokons left to
    // meet another Mudokon, and rescue all 3 at once".)
    if (mIsAe && SavesMudokons() && mWorld.mBarracks && !order.empty())
    {
        const auto portalOf = [&](std::size_t gi) -> std::string
        {
            if (!goals[gi].mId.Is(GoalKind::eSaveMud))
            {
                return "";
            }
            const std::string head = "Rescue " + goals[gi].first.substr(5) + " via BirdPortal#";
            for (const Goap::Action& a : actions)
            {
                if (a.mName.rfind(head, 0) == 0)
                {
                    const std::size_t end = a.mName.find_first_not_of("0123456789", head.size());
                    return a.mName.substr(head.size(), end == std::string::npos ? std::string::npos : end - head.size());
                }
            }
            return "";
        };
        const auto lyingAt = [&](std::size_t gi) -> s32
        {
            const Entity* mud = mWorld.Find(goals[gi].second[0].mKey - Key::Mud(0));
            return !mud ? -1 : mud->mLive ? mud->mLiveY : mud->mY2;
        };
        const std::string portal = portalOf(order[0].second);
        const s32 topY = lyingAt(order[0].second);
        std::size_t lowest = 0;
        for (std::size_t k = 1; k < order.size() && !portal.empty() && topY >= 0; k++)
        {
            if (portalOf(order[k].second) == portal && lyingAt(order[k].second) > std::max(topY + 200, lyingAt(order[lowest].second)))
            {
                lowest = k;
            }
        }
        // (the higher one is left out of this think, not the lower put first: the other plans are still weighed. With
        // #10008 put first and only its plan made, #25004 by Abe was left, and he died at 3212,2300 over and over.)
        if (lowest != 0)
        {
            Log(goals[order[0].second].first + " left for later, lying at " + std::to_string(topY) + " above " + goals[order[lowest].second].first + " at " + std::to_string(lyingAt(order[lowest].second)) +
                ", both saved at BirdPortal#" + portal + ": the lifts are ridden up");
            order.erase(order.begin());
        }
    }

    // (AE, saving them, the Brewery: a hand of the wheels whose switch a way out of the path needs, while that switch is
    // still off, is kept as it is whatever else seems to give that switch: by all of the path's actions, kept out of the
    // plan or not. Zulag 10: the only way out is door 2037,1180, which needs sw205, the wheels of SwitchLogic#15009,
    // worked with #16003 and #16004, or with #16005 and #11000 with sw62 off, whose Lever#4000 is under its own drill
    // ("the drill leaves no time to get through"). #16003 and #16004 were saved first, the wheels could no longer be
    // worked, STUCK at 512,880, nec/smg33. The walkthrough: "take them right to the wheels first and Work them all at
    // once, then bring them back down the lift and right to the bird portal".)
    const bool brewHands = mIsAe && SavesMudokons() && mWorld.mBrewery;
    // (and one that stands with a hand on its floor, near it: the hands are picked by where they are as the domain is
    // built, and another may be picked next time. Zulag 10's three of 1587..1737,1180: #16005, led on first, followed him
    // to the lift and was left there ("goal cells 0"); the next domain's hands were #16005 and #16004, so #16003 was "no
    // longer wanted as it is" and saved, then #16004, and the wheels had no hands, nec/smg35. The walkthrough: "For the
    // last 3, you have to take them right to the wheels first and Work them all at once".)
    const auto withHand = [&](const Goap::Fact& hand, const Goap::Fact& goal)
    {
        const Entity* h = hand.mKey > Key::Mud(0) && hand.mValue == 0 ? mWorld.Find(hand.mKey - Key::Mud(0)) : nullptr;
        const Entity* g = goal.mKey > Key::Mud(0) ? mWorld.Find(goal.mKey - Key::Mud(0)) : nullptr;
        return h && g && h != g && h->mKind == EntityKind::eMudokon && g->mKind == EntityKind::eMudokon && !h->mGone && !g->mGone && h->mHalf == g->mHalf &&
               std::abs((h->mLive ? h->mLiveY : h->mY2) - (g->mLive ? g->mLiveY : g->mY2)) <= 10 && std::abs((h->mLive ? h->mLiveX : h->CentreX()) - (g->mLive ? g->mLiveX : g->CentreX())) <= 250;
    };
    const auto handForExit = [&](const Goap::Fact& goal)
    {
        const Goap::Fact asItIs{goal.mKey, 0};
        for (const Goap::Action& a : brewHands ? domain.mActions : NoneOf<Goap::Action>())
        {
            // (not its own rescue, which may set a switch too)
            bool hand = std::find(a.mPre.begin(), a.mPre.end(), asItIs) != a.mPre.end();
            for (const Goap::Fact& p : hand || a.mName.rfind("Work together ", 0) != 0 ? NoneOf<Goap::Fact>() : a.mPre)
            {
                hand = hand || withHand(p, goal);
            }
            if (!hand || std::find(a.mEffects.begin(), a.mEffects.end(), goal) != a.mEffects.end())
            {
                continue;
            }
            for (const Goap::Fact& e : a.mEffects)
            {
                if (e.mKey < Key::Switch(2) || e.mKey >= Key::Switch(1000) || e.mValue != 1 || domain.mStart.Has(e))
                {
                    continue;
                }
                for (const Goap::Action& x : domain.mActions)
                {
                    if (domain.mSteps[x.mTag].mKind == StepKind::eExit && std::find(x.mPre.begin(), x.mPre.end(), e) != x.mPre.end())
                    {
                        return true;
                    }
                }
            }
        }
        return false;
    };
    std::string misses;
    Goap::Plan best = KeptPlan(domain, actions, order.size());
    // (AE, with every Mudokon to save: nor once one that was left as it was for something else then is free of that and
    // can be got at: it is weighed against the plan while he is by it. The Mines' path 1: the two wired Mudokons of the
    // wheels of 110, free once they had turned them, were left there for the plan for #6001 far off, and the door of 66
    // behind which they are was shut for good when its Slig died. The walkthrough: "Have them both Work to operate them,
    // then bring them ahead to the next portal and free them".)
    std::set<u32> wantedNow;
    mGriefWaited = false;
    for (const auto& entry : mIsAe && SavesMudokons() ? order : NoneOf<std::pair<s32, std::size_t>>())
    {
        const Goap::Fact& fact = goals[entry.second].second[0];
        if (Domain::WantedAsItIs(domain.mStart, fact, actions, false))
        {
            wantedNow.insert(fact.mKey);
        }
        else if (best.mFound && mKeptWanted.count(fact.mKey) != 0 && !handForExit(fact))
        {
            Log(goals[entry.second].first + " is no longer wanted as it is: the plan for " + mKeptGoalName + " thought out again");
            best = Goap::Plan{};
            // (it first, and the ones that stood by it with it: the wheels of 110 had #32003 in the plan's team and
            // #32002 tagging along, both at the wheels after. Weighed by cost alone the plan for #6001 came first again.)
            mFreed.insert(fact.mKey);
            if (const Entity* freed = mWorld.Find(fact.mKey - Key::Mud(0)))
            {
                const s32 fx = freed->mLive ? freed->mLiveX : freed->CentreX();
                const s32 fy = freed->mLive ? freed->mLiveY : freed->mY2;
                for (const Entity& e : mWorld.mEntities)
                {
                    const s32 ex = e.mLive ? e.mLiveX : e.CentreX();
                    const s32 ey = e.mLive ? e.mLiveY : e.mY2;
                    if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mHalf == freed->mHalf && std::abs(ex - fx) <= 150 && std::abs(ey - fy) <= 30)
                    {
                        mFreed.insert(Key::Mud(e.mId));
                    }
                }
            }
        }
    }
    // (the ones come free first, while they are still to be got at)
    if (!mFreed.empty())
    {
        std::set<u32> still;
        for (const auto& entry : order)
        {
            const u32 key = goals[entry.second].second[0].mKey;
            if (mFreed.count(key) != 0)
            {
                still.insert(key);
            }
        }
        mFreed = still;
        std::stable_partition(order.begin(), order.end(), [&](const std::pair<s32, std::size_t>& entry)
                              { return mFreed.count(goals[entry.second].second[0].mKey) != 0; });
    }
    // (AE, saving them, the Brewery's path 20: not a way out kept from before a path off the way worth the detour was open. The
    // plan [Use WorkWheel#9004 sw116 on, Exit 2737,980 to path 25] was made while the wheel's switch was an errand that let no
    // other way out be had; kept on once it was turned, the way to Secret 27's door (path 15) was never planned, c48 seed 1)
    if (best.mFound && !best.mSteps.empty() && mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 20 &&
        mKeptGoalId.Is(GoalKind::eLeavePath) && !mSideTripExits.empty() && mSideTripExits.count(actions[static_cast<std::size_t>(best.mSteps.back())].mName) == 0)
    {
        Log("the way out kept is not the path off the way: thought out again");
        best = Goap::Plan{};
    }
    bool tookFreed = false;
    bool bestLetsOut = false;
    bool bestWastesRing = false;
    bool bestGainsShrykull = false;
    bool bestStrandsSaves = false;
    bool bestLeavesAtHand = false;
    std::string bestGoal = best.mFound ? mKeptGoalName : std::string();
    GoalId bestGoalId = best.mFound ? mKeptGoalId : GoalId{};
    bool missedSave = false;
    const bool keptOn = best.mFound;

    misses += unreachable;
    missedSave = missedSave || unreachableSave;
    const std::size_t openGoals = order.size();
    if (keptOn)
    {
        order.clear();
    }
    // Is there a way out as things stand? Then nothing is done to a Mudokon that would leave none: some are
    // needed where they are (to turn a wheel, or because only rescuing them opens the door)
    // (out of a path with a bag of bones he has none of, with them where that can be had: a bag by a way out
    // is for what is behind it, and there is no coming back for it. Feeco's lobby: "Hit the Bone Sack and pick up
    // the bones. Enter the door.", and four Slogs behind the door.)
    Goap::Plan withBones;
    for (const Entity& bag : mWorld.mEntities)
    {
        if (!keptOn && !withBones.mFound && bag.mKind == EntityKind::eRockSack && bag.mInputs[1] == 3 && !bag.mGone && mWorld.mRocks == 0)
        {
            withBones = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}, {Key::kRocks, bag.mInputs[0] > 0 ? bag.mInputs[0] : 5}}, actions);
        }
    }
    // (with the beast he rides about in this path, or on it: out on it if there is a way, it is wanted further on.
    // Scrabania's path 4: left eating honey, he went on foot to path 6, whose way on is only ridden, and back by its
    // well, over and over. "Run to the left right past the Elum. The bees will swarm him until he loses his appetite.
    // Now he will follow you.")
    Goap::Plan rideOut;
    if (!keptOn && mKnow && mWorld.mMount.mLive && (mWorld.mMount.mRidden || mWorld.mMount.mPath == mKnow->mNav.Input().mPath))
    {
        rideOut = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}, {Key::kRodeOut, 1}}, actions);
        // (only on, to a path nearer the level's end or not been in: back the way he came with it is no way out of
        // its own. Scrabania's path 2: ridden back to path 1 and in again, over and over.)
        for (const s32 k : rideOut.mFound ? rideOut.mSteps : std::vector<s32>{})
        {
            const DomainStep& st = domain.mSteps[actions[k].mTag];
            if (st.mKind == StepKind::eExit && st.mEdge >= 0)
            {
                const NavFeature& f = mKnow->mNav.Input().mFeatures[mKnow->mNav.Exits()[st.mEdge].mFeature];
                // (nor the menu: Scrabania's paths 1 and 9 have ways out tagged as going there)
                std::set<s32> beenIn{static_cast<s32>(EReliveLevelIds::eMenu)};
                for (const auto& visited : mVisitedPaths)
                {
                    if (visited.first != mAbe.mLevel)
                    {
                        beenIn.insert(visited.first);
                    }
                }
                const s32 here = mLevel.DistanceOn(mAbe.mPath, beenIn);
                const s32 there = mLevel.DistanceOn(f.mDestPath, beenIn);
                const bool on = f.mDestLevel >= 0 && f.mDestLevel != mAbe.mLevel ? beenIn.count(f.mDestLevel) == 0
                                                                                  : (there >= 0 && (here < 0 || there < here)) || (there < 0 && mVisitedPaths.count({mAbe.mLevel, f.mDestPath}) == 0);
                if (!on)
                {
                    rideOut = Goap::Plan{};
                    break;
                }
            }
        }
    }
    // (and with no way out on it as things stand, not out without it either while there is what to look into first: what
    // is done here on foot may be what lets it on. Scrabania's path 6, ridden into: down its well back to path 4 over
    // and over, where the guide goes on foot to the right for a ring and Sligs, and comes back for the beast.)
    const bool withMount = mKnow && mWorld.mMount.mLive && (mWorld.mMount.mRidden || mWorld.mMount.mPath == mKnow->mNav.Input().mPath);
    // (AO: not for a beast on a background floor, at half size: nothing is ridden from there, and what is looked into on foot
    // first can take him where the way out no longer is. Paramonia's path 9, come in riding on the ledge of 245..323,266:
    // off it to look round, down the well to 1321, and the Slig of the ledge to be taken over from it was left behind.)
    const bool mountOnHalf = !mIsAe && withMount && mKnow->mNav.NodeAt(mWorld.mMount.mX, mWorld.mMount.mY, false, 8) < 0 && mKnow->mNav.NodeAt(mWorld.mMount.mX, mWorld.mMount.mY, true, 8) >= 0;
    const bool lookFirst = withMount && !mountOnHalf && !rideOut.mFound && mLookedForMount.count(mAbe.mLevel * 1000 + mAbe.mPath) == 0;
    // (AO: where the game ends, that before any way out: the Boardroom's only door goes back the way he came)
    const Goap::Plan endGame = mIsAe || keptOn ? Goap::Plan{} : Goap::Planner::Find(domain.mStart, {{Key::kGameEnded, 1}}, actions);
    // (AE, saving them: a path off the way worth the detour before the way on, wherever in this path he is. Its cheap way
    // out only won where it was nearer than the way on: the Mines' path 1 was left for path 2 by the wheels of sw109 from
    // the far end, and path 7's 12 Mudokons, behind the door at 862,1758, were never gone for. The ways on are kept
    // out of the plan by wanting it done already, so the plan's steps still index the actions.)
    Goap::Plan sideTrip;
    if (mIsAe && SavesMudokons() && !keptOn && !lookFirst && !endGame.mFound && !rideOut.mFound && !withBones.mFound && !mSideTripExits.empty())
    {
        std::vector<Goap::Action> sideOnly = actions;
        for (Goap::Action& a : sideOnly)
        {
            if (domain.mSteps[a.mTag].mKind == StepKind::eExit && mSideTripExits.count(a.mName) == 0)
            {
                a.mPre.push_back({Key::kExited, 1});
            }
        }
        // (AE, saving them, the Brewery's path 20: a longer search for it. Secret 27's door (path 15) is 20 steps off from the
        // wheel at 2837,880: the bottom floor's slam doors by their foot switches, the well up and the mines)
        const bool longTrip = mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 20;
        // (200,000: at 40,000 it was not found from the same cell, 2762,880, once Zulag 13's rescues had gone otherwise, and
        // the run left for path 25 without the secret, s27 build 14)
        sideTrip = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, sideOnly, longTrip ? 200000 : 5000);
        // (and once more at 1,500,000 where 200,000 gave up, not again for 1500 frames: with the pair of Zulag 2 saved, the
        // full run's foot switches of the bottom floor stood otherwise on the way back, it was not found from 2487,1260, and
        // the run left for path 25 with the Shrykull and without Secret 27's three, nec/c69_full)
        if (longTrip && !sideTrip.mFound && sideTrip.mGaveUp)
        {
            static constexpr u32 kSideTripKey = 0xFFFFFFF0u;
            const auto failed = mLongSearchFailed.find(kSideTripKey);
            if (failed == mLongSearchFailed.end() || mAbe.mFrame < failed->second || mAbe.mFrame - failed->second > 1500)
            {
                sideTrip = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, sideOnly, 1500000);
                Log(std::string("a path off the way: the longer search ") + (sideTrip.mFound ? "found it, " + std::to_string(sideTrip.mSteps.size()) + " steps" : "didn't find it either: " + sideTrip.mMiss));
                if (sideTrip.mFound)
                {
                    mLongSearchFailed.erase(kSideTripKey);
                }
                else
                {
                    mLongSearchFailed[kSideTripKey] = mAbe.mFrame;
                }
            }
        }
        if (longTrip && !sideTrip.mFound)
        {
            Log("no plan for a path off the way from here (" + std::to_string(mSideTripExits.size()) + " ways into one): " + sideTrip.mMiss);
        }
        // (and before this path's own Mudokons, while it can be got to: what is done here first can shut the way back
        // to it. The Mines' path 1: up by the lift and door 5037 (sw66) for #6001, and the Slig spawner on the 1400 floor
        // put sw66 back; the only way down left was the run-jump at 3637,1400, which lands short. The guide does "Secret
        // #1" from the first screen too.)
        // (the Brewery: not before the ones here that can be had now. Its "way back" is any way on out of the other path,
        // not one back to them: Zulag 9's office 2, Lever#10001 pulled by the Slig, out to path 21 first by door 1787,1500,
        // and path 21's way on came back into path 17 at 1212,1920, where #10008 and #10014 were "can't be had from here"
        // for the rest of the run, s22/brew/z9h85 and z9h86. The guide does the office first.)
        if (sideTrip.mFound && !order.empty() && mWorld.mBrewery)
        {
            Log("no path off the way first: the " + std::to_string(order.size()) + " Mudokons here first");
            sideTrip = Goap::Plan{};
        }
        if (sideTrip.mFound && !order.empty())
        {
            Log("a path off the way first, before the " + std::to_string(order.size()) + " Mudokons here");
            order.clear();
        }
    }
    const Goap::Plan leave = keptOn || lookFirst ? Goap::Plan{} : endGame.mFound ? endGame : rideOut.mFound ? rideOut : withBones.mFound ? withBones : sideTrip.mFound ? sideTrip : Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, actions);
    const bool wayOut = leave.mFound;
    // No way out as things stand, and there is one with Sligs taken over from a floor of the other scale: that is
    // how this path is gone through. Found here, before anything is explored: Scrabania's path 1, where the Slig of
    // the floor under the bell is to be armed a bomb for before he goes up to the bell, and where an exploration up
    // there was a trap. (Only then: offered where there is a way without, it changes the plans of the AE run.)
    if (!keptOn && !wayOut && mKnow && !mKnow->mAcrossScales)
    {
        mKnow->mAcrossScales = true;
        mWorld.mTakeOverAcross = true;
        const Domain across = BuildDomain(know, abeNode);
        if (Goap::Planner::Find(across.mStart, {{Key::kExited, 1}}, UsableActions(map, across)).mFound)
        {
            Log("a way out with Sligs taken over from the other scale: so through this path");
            return ThinkAgain();
        }
        mKnow->mAcrossScales = false;
        mWorld.mTakeOverAcross = false;
    }
    // AE: no way out as things stand, after Abe has been killed into giving something up here, and there is one with a lift
    // that is away called back with the lever of its mover (off and on again): that way. Zulag 10 (Brewery path 10), the lift
    // at 1962: sent back up by a rewind (the mover's speed is restored as it was), its switch 74 still on, the walk onto it at
    // 1987,1500 wanted it brought back, and only the wheels' Mudokon was known to work its lever: the hoist at 2287 tried
    // until it was the end. (Only then: offered sooner, it changes the plans of the AE run, which got by without it.)
    // (AE, saving them: and with Mudokons of this path still to rescue, killed or not. Bonewerkz' path 3 after Secret 24,
    // done with no death: lift 6 left at the top (sw5 on), its stop at 1946,379 wanted for #13005/#13009/#13010, and the
    // run stuck at 1933,439; given up after deaths at the secret's hop, the same lever call got him there.)
    bool mudsLeft = false;
    for (const DomainStep& step : mIsAe && SavesMudokons() ? domain.mSteps : NoneOf<DomainStep>())
    {
        mudsLeft = mudsLeft || step.mKind == StepKind::eRescue;
    }
    if (mIsAe && !keptOn && !wayOut && mKnow && (mKnow->mDeathGiveUp || mudsLeft) && !mKnow->mCallLifts)
    {
        mKnow->mCallLifts = true;
        mWorld.mCallLifts = true;
        const Domain calls = BuildDomain(know, abeNode);
        const std::vector<Goap::Action> callActions = UsableActions(map, calls);
        const Goap::Plan callOut = Goap::Planner::Find(calls.mStart, {{Key::kExited, 1}}, callActions);
        bool leverCall = false;
        for (const s32 a : callOut.mFound ? callOut.mSteps : std::vector<s32>{})
        {
            const DomainStep& step = calls.mSteps[callActions[static_cast<std::size_t>(a)].mTag];
            const Entity* lever = step.mKind == StepKind::eLiftCall ? mWorld.Find(step.mEntity) : nullptr;
            leverCall = leverCall || (lever && lever->mKind == EntityKind::eLever);
        }
        if (leverCall)
        {
            Log("a way out with a lift away called back with its lever: so through this path");
            return ThinkAgain();
        }
        mKnow->mCallLifts = false;
        mWorld.mCallLifts = false;
    }
    s32 plansFound = 0;
    std::vector<Goap::Fact> bestFacts;
    // (AO, saving them: the goals one plan's Slig kills are weighed against, and the Sligs there are, PlanSparingWantedSligs)
    std::vector<std::vector<Goap::Fact>> aloneGoals;
    std::set<u32> sligKeys;
    if (!mIsAe && SavesMudokons())
    {
        for (const auto& g : goals)
        {
            aloneGoals.push_back(g.second);
        }
        for (const s32 sw : mLevel.Wanted(mAbe.mPath))
        {
            if (mWorld.Switch(sw) == 0)
            {
                aloneGoals.push_back({{Key::Switch(sw), 1}});
            }
        }
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eSlig && !e.mGone)
            {
                sligKeys.insert(Key::Mud(e.mId));
            }
        }
    }
    // (AO, saving them: a save with no plan from here where a pair of Sligs that spare each other as the map has them face was refused
    // only for being further than a screen off (Domain::mFarGuessed): planned again with those facings trusted (World::mFarGuess).
    // The way there of that plan, as far as it goes by this domain's actions, is its plan from here: once there, it is planned
    // again from what is seen. And it counts for the plans that would strand it (StrandsSaves). The Rupture Farms return's path
    // 15: #13011 and #14006, under the pairs of Sligs of cams 13 and 14, had no plan from cam 4, and the one-way trip west went
    // first.)
    std::map<u32, std::vector<Goap::Fact>> guessedWays;
    std::vector<std::vector<Goap::Fact>> guessedSaves;
    std::vector<Goap::Action> guessActions;
    if (!keptOn && !mIsAe && SavesMudokons() && mKnow && domain.mFarGuessed)
    {
        mWorld.mFarGuess = true;
        const Domain guess = BuildDomain(know, abeNode);
        mWorld.mFarGuess = false;
        const std::set<std::string> sideTrips = mSideTripExits;
        guessActions = UsableActions(map, guess);
        mSideTripExits = sideTrips;
        for (std::size_t i = 0; i < goals.size(); i++)
        {
            const auto& g = goals[i];
            if (!g.mId.Is(GoalKind::eSaveMud) || Goap::Planner::Short(domain.mStart, g.second, actions) >= 0)
            {
                continue;
            }
            const Goap::Plan gp = Goap::Planner::Find(guess.mStart, g.second, guessActions);
            const std::vector<Goap::Fact> way = gp.mFound ? Domain::GuessedWay(domain.mStart, gp, guessActions, actions) : std::vector<Goap::Fact>{};
            // (with a way out after it all, by the guess: the way there alone may have none in this domain, which knows no way on
            // past the Sligs it can't plan for)
            const bool out = gp.mFound && !way.empty() && Goap::Planner::Find(Goap::Planner::Apply(guess.mStart, gp, guessActions), {{Key::kExited, 1}}, guessActions).mFound;
            const s32 est = !out ? -1 : Goap::Planner::Short(domain.mStart, way, actions);
            if (est >= 0)
            {
                guessedWays[g.second[0].mKey] = way;
                guessedSaves.push_back(g.second);
                // (looked at with the others: the "can't be had from here" left it out)
                order.push_back({est + gp.mCost + kGuessedWayCost, i});
            }
        }
        std::stable_sort(order.begin(), order.end());
    }
    // (AE, saving them, the Brewery: what a Mudokon is wanted for is had another way, once it is saved, only by actions that
    // haven't failed yet. Zulag 10's wheels of sw205 (the only way out, door 2037,1180) take #16003 and #16004, or #16005 and #11000
    // with sw62 off, and Lever#4000 of 62 is under its own drill ("the drill leaves no time to get through"): #16003 and
    // #16004 were saved first, the wheels could no longer be worked, STUCK at 512,880, nec/smg33. The walkthrough: "take
    // them right to the wheels first and Work them all at once".)
    // (AE, saving them, FeeCo's path 5: a Mudokon is left as it is only for what the way out needs, Domain::WantedAsItIs)
    const bool feecoUsedOnly = mIsAe && SavesMudokons() && mWorld.mFeeco && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) && mAbe.mPath == 5;
    std::vector<Goap::Action> unfailed;
    const bool brewSpare = mIsAe && SavesMudokons() && mWorld.mBrewery;
    for (const Goap::Action& a : brewSpare ? actions : std::vector<Goap::Action>{})
    {
        const auto failed = mFailedTotal.find(a.mName);
        if (failed == mFailedTotal.end() || failed->second <= 0)
        {
            unfailed.push_back(a);
        }
    }
    for (const auto& entry : order)
    {
        if (plansFound >= 3)
        {
            break;
        }
        const auto& goal = goals[entry.second];
        // (AE, killing them: not while its death would take a sad hand with it, KillWaitsForHand)
        if (KillsLed() && mKnow && goal.second[0].mValue == 2 && goal.second[0].mKey > Key::Mud(0) && mGriefLet != mAbe.mLevel * 1000 + mAbe.mPath)
        {
            const Entity* victim = mWorld.Find(goal.second[0].mKey - Key::Mud(0));
            u32 hand = 0;
            for (const u32 key : victim && victim->mKind == EntityKind::eMudokon ? wantedNow : std::set<u32>{})
            {
                const Entity* h = mWorld.Find(key - Key::Mud(0));
                if (!h || h == victim || h->mKind != EntityKind::eMudokon || h->mGone)
                {
                    continue;
                }
                const auto cam = [&](const Entity& e) { return mKnow->mNav.CameraOf(e.mLive ? e.mLiveX : e.CentreX(), (e.mLive ? e.mLiveY : e.mY2) - 5); };
                if (KillWaitsForHand(true, wantedNow.count(goal.second[0].mKey) != 0, h->mSad || (h->mLive && h->mMood == MudMood::eUpset), h->mHalf == victim->mHalf, cam(*victim), cam(*h)))
                {
                    hand = h->mId;
                    break;
                }
            }
            if (hand != 0)
            {
                misses += goal.first + ": its death would be heard by sad Mudokon#" + std::to_string(hand) + ", needed as it is; ";
                missedSave = missedSave || goal.mId.Is(GoalKind::eSaveMud);
                mGriefWaited = true;
                continue;
            }
        }
        // Something else has a use for this Mudokon as it is (its rescue sets a switch, or it is one of the hands
        // for a set of wheels): it is left for that, whether or not the whole way out is known yet
        // (AE, with every Mudokon to save: only for what can't be had another way once it is saved, Domain::WantedAsItIs)
        const bool wanted = Domain::WantedAsItIs(domain.mStart, goal.second[0], actions, mIsAe && SavesMudokons(), brewSpare ? &unfailed : nullptr, feecoUsedOnly) || handForExit(goal.second[0]);
        if (wanted)
        {
            misses += goal.first + ": something else needs it as it is; ";
            missedSave = missedSave || goal.mId.Is(GoalKind::eSaveMud);
            continue;
        }
        Goap::Plan plan = Goap::Planner::Find(domain.mStart, goal.second, actions);
        // (AO, saving them: none, and a guessed one: its way there, above)
        const auto guessedWay = plan.mFound ? guessedWays.end() : guessedWays.find(goal.second[0].mKey);
        if (guessedWay != guessedWays.end())
        {
            plan = Goap::Planner::Find(domain.mStart, guessedWay->second, actions);
            // (after any save with a plan of its own that strands nothing: a guess is for when the rest would leave it behind. The
            // Stock Yards' path 2: #10007's guessed way, cheaper than #8011's real plan, went first and he was shot past the portal)
            plan.mCost += kGuessedWayCost;
            Log(goal.first + ": no plan from here; by its guess, as the map has the Sligs there face, first to region " + std::to_string(guessedWay->second[0].mValue - 1) +
                (plan.mFound ? " (" + std::to_string(plan.mSteps.size()) + " steps)" : ": no way"));
        }
        bool leftNoPlan = false;
        if (!mIsAe && SavesMudokons() && plan.mFound)
        {
            std::string why;
            plan = PlanSparingWantedSligs(domain.mStart, guessedWay != guessedWays.end() ? guessedWay->second : goal.second, actions, plan, aloneGoals, sligKeys, &why);
            if (!why.empty())
            {
                Log(goal.first + ": " + why);
                leftNoPlan = true;
            }
        }
        // (AE, saving them, the Brewery's path 20, Zulag 13: a Mudokon's rescue that 5,000 states don't find is looked for
        // again in 200,000, as the way off to path 15 is (longTrip). Seed 2 with the path 2 work: after a death on the way
        // to FootSwitch#5005, #1014 and #1017 got "search gave up after 5000 states" for the rest of the visit, were left,
        // and with them the Shrykull that opens path 15 (Secret 27): -5. Not again for a while once that failed too.)
        if (!plan.mFound && mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 20 &&
            plan.mGaveUp)
        {
            const u32 key = goal.second[0].mKey;
            const auto failed = mLongSearchFailed.find(key);
            if (failed == mLongSearchFailed.end() || mAbe.mFrame < failed->second || mAbe.mFrame - failed->second > 1500)
            {
                plan = Goap::Planner::Find(domain.mStart, goal.second, actions, 200000);
                Log(goal.first + ": the longer search " + (plan.mFound ? "found it, " + std::to_string(plan.mSteps.size()) + " steps" : "didn't find it either: " + plan.mMiss));
                if (plan.mFound)
                {
                    mLongSearchFailed.erase(key);
                }
                else
                {
                    mLongSearchFailed[key] = mAbe.mFrame;
                }
            }
        }
        // AE, a run that saves Mudokons: not down where there is no coming back from, unless the way back is planned with it.
        // The Mines' path 4: off 1612,460 into Secret 6 by the hop that hangs and lets go (NavInput::mSaves), whose way back
        // is the well up to the mine of 1812,460, there still: shut in. ("Blow up the mines ... then jump across the gap so
        // that you hang from the far edge.") Back to where the hop was from, with the rest of the goal.
        std::vector<Goap::Fact> facts = guessedWay != guessedWays.end() ? guessedWay->second : goal.second;
        for (std::size_t k = 0; mIsAe && SavesMudokons() && mKnow && plan.mFound && k < plan.mSteps.size(); k++)
        {
            const Goap::Action& a = actions[plan.mSteps[k]];
            const DomainStep& st = domain.mSteps[a.mTag];
            if (st.mKind != StepKind::eCross || st.mEdge < 0)
            {
                continue;
            }
            const NavEdge& e = mKnow->mNav.Edges()[st.mEdge];
            const NavNode& from = mKnow->mNav.Nodes()[e.mFrom];
            if (e.mKind != EdgeKind::eHop || !e.mHung || mKnow->mNav.Nodes()[e.mTo].mY <= from.mY + 30)
            {
                continue;
            }
            s32 region = -1;
            for (const Goap::Fact& p : a.mPre)
            {
                region = p.mKey == Key::kRegion ? p.mValue : region;
            }
            if (region < 0 || Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, plan, actions), {{Key::kRegion, region}}, actions).mFound)
            {
                break;
            }
            facts.push_back({Key::kRegion, region});
            plan = Goap::Planner::Find(domain.mStart, facts, actions);
            if (!plan.mFound)
            {
                misses += goal.first + ": no coming back from it; ";
                missedSave = missedSave || goal.mId.Is(GoalKind::eSaveMud);
            }
            break;
        }
        if (!plan.mFound && facts.size() > goal.second.size())
        {
            continue;
        }
        // (AE, saving them: with a Slog loose after him, a rescue that leaves him with no way out is planned again with the
        // Slog seen to first. Bonewerkz' Secret 23: up on the ledge at 2412,1141 with the Slog of 1562 under him, the plan
        // was the running jump in and the chant, with no coming back down onto its floor after; the bone under the crates
        // of 2525 first, as the walkthrough does, was never looked at, and all five were left.)
        if (mIsAe && SavesMudokons() && wayOut && plan.mFound && !plan.mSteps.empty() && domain.mStart.Has({Key::kSlogLoose, 1}) &&
            !Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, plan, actions), {{Key::kExited, 1}}, actions).mFound)
        {
            std::vector<Goap::Fact> withSlog = facts;
            withSlog.push_back({Key::kSlogLoose, 0});
            const Goap::Plan again = Goap::Planner::Find(domain.mStart, withSlog, actions);
            if (again.mFound && Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, again, actions), {{Key::kExited, 1}}, actions).mFound)
            {
                Log(goal.first + ": with the Slog seen to first, so that there is a way out after");
                plan = again;
                facts = withSlog;
            }
        }
        // (AE, saving them: a rescue that leaves him with no way out is planned again with the way out in its goal, so that
        // what the way out needs is done on the way. FeeCo's path 5: #2008/#2009's portal floor at 880 is below falls with
        // no way back up, and the way on from there, 912,1240, needs Lever#2016 (sw154), up at 2162,460: pulled first, as
        // the run from the Mines did, the rescue has a way out; planned alone it was dropped, "no way out after 11 steps".)
        // (AO too: the Rupture Farms return's and Stock Yards' rescues that "the way out needs as it is", 8 of them)
        // (a guessed one's way out is the guess's, above)
        const bool byGuess = guessedWay != guessedWays.end();
        if (SavesMudokons() && wayOut && !byGuess && plan.mFound && !plan.mSteps.empty() &&
            !Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, plan, actions), {{Key::kExited, 1}}, actions).mFound)
        {
            const Goap::Plan upTo = PlanWithWayOut(domain.mStart, facts, actions, !mIsAe);
            if (upTo.mFound)
            {
                Log(goal.first + ": planned with the way out, so that there is one after (" + std::to_string(upTo.mSteps.size()) + " steps)");
                plan = upTo;
            }
            else if (!mIsAe)
            {
                Log(goal.first + ": not planned with the way out either: " + upTo.mMiss + " (" + std::to_string(upTo.mExpanded) + " states)");
                // (AO, saving them: what the way out lacks, done as a goal of its own first, then the rescue: RuptureFarms' path 15,
                // #15016 and #15005 in Secret A: the way back up the hoist at 1564,693 needs Slig#2002 dead, which is plannable
                // alone; with both in one search the planner gave up at 5000 states)
                const Goap::Plan staged = PlanLackedFirst(domain.mStart, facts, plan, actions);
                if (staged.mFound)
                {
                    Log(goal.first + ": planned in stages, what the way out lacks first (" + std::to_string(staged.mSteps.size()) + " steps)");
                    plan = staged;
                }
                else
                {
                    Log(goal.first + ": not planned in stages either:" + staged.mMiss);
                }
            }
        }
        const bool freedGoal = mFreed.count(goal.second[0].mKey) != 0;
        // (saving them: a plan that sets off a Slig spawner, after any that doesn't: what it lets out is on the way to the rest.
        // The Rupture Farms return's path 16: #8005's rescue sets the switch of three chasing Sligs on the only floor west,
        // and the five there and path 15's thirteen were never had. PlanLetsOutSligs)
        // (AO, saving them: but a plan that has the Shrykull's power of a bird portal's group, before any that doesn't, and what it
        // lets out no matter: the Shrykull is for what comes. The Rupture Farms return's path 16, #6002 led to #8005 at the portal
        // of 2: "Three Sligs come running in from nowhere so quickly chant to kill them all"; gone west first for #1003, he
        // never came back for them.)
        const bool gainsShrykull = !mIsAe && SavesMudokons() && plan.mFound && PlanGainsShrykull(plan, actions, domain);
        const bool letsOut = SavesMudokons() && plan.mFound && !gainsShrykull && PlanLetsOutSligs(plan, actions, mWorld);
        // (AO, saving them: and a plan that lets a held ring go on a chant for something else, after any that doesn't: it is had
        // for what only it does. The Rupture Farms return's path 16: brought in for Mine#6022 by #6002, it went on the take-over of
        // Slig#7012 on the way west, and #6002 and #8005's Shrykull were never had.)
        const bool wastesRing = !mIsAe && SavesMudokons() && plan.mFound && PlanWastesRing(plan, actions, domain);
        // (AO, saving them: and a plan after which another save goal with a plan now has none comes after every plan that strands
        // nothing: what is left behind it can't be come back for. The Rupture Farms return's path 15: #1003's rescue in the far
        // west sets the switch of door 9001, the only way back east, and HEAD's first goal there was that one, with ten to save
        // behind the door. Domain::StrandsSaves)
        std::vector<std::vector<Goap::Fact>> otherSaves;
        for (const auto& g : !mIsAe && SavesMudokons() && plan.mFound && goal.mId.Is(GoalKind::eSaveMud) ? goals : NoneOf<GoalSpec>())
        {
            if (&g != &goal && g.mId.Is(GoalKind::eSaveMud))
            {
                otherSaves.push_back(g.second);
            }
        }
        // (and the saves planned only by a guess, by the guessed domain's actions)
        std::vector<std::vector<Goap::Fact>> otherGuessed;
        for (const std::vector<Goap::Fact>& g : !otherSaves.empty() ? guessedSaves : NoneOf<std::vector<Goap::Fact>>())
        {
            if (g != goal.second)
            {
                otherGuessed.push_back(g);
            }
        }
        // (AO, saving them: a grenade errand to another path is not a way a plan may count on to leave another save to be had after it:
        // the ways the others are got to are those without. The Rupture Farms return's path 15, #1003's plan west shuts the door of
        // 2462 behind him and #15001's rocks are in the sack on this side: with the errand counted, #1003 first stranded nothing,
        // and the errand out by path 18 died at 276,317 and was given up, with #15000 and #15001 left, all four seeds.)
        bool strandsSaves = !otherSaves.empty() && (Domain::StrandsSavesWithoutErrands(domain.mStart, plan, actions, domain.mSteps, otherSaves) ||
                                                    (!otherGuessed.empty() && Domain::StrandsSaves(domain.mStart, plan, actions, otherGuessed, &guessActions)));
        if (strandsSaves)
        {
            Log(goal.first + ": its plan leaves another save with no way to it: after the others");
        }
        // (and a plan of its own after which the way a guessed save starts by, there now, is gone: the guess has no plan to
        // lose, only that way. The Rupture Farms return's path 15, #12009 and #12010 rescued and Slig#3009 dead: #1003's plan
        // west sets the switch that shuts door 9001 behind him, the guess for #13011 and #14006 in the east was "first to
        // region 21", and both were left: 42 of 44.)
        if (!strandsSaves && !byGuess && !otherSaves.empty())
        {
            const Goap::State then = Goap::Planner::Apply(domain.mStart, plan, actions);
            for (const std::pair<const u32, std::vector<Goap::Fact>>& way : guessedWays)
            {
                if (way.first != goal.second[0].mKey && !way.second.empty() && !then.HasAll(way.second) && Goap::Planner::Short(then, way.second, actions) < 0 &&
                    Goap::Planner::Short(domain.mStart, way.second, actions) >= 0)
                {
                    strandsSaves = true;
                    Log(goal.first + ": its plan leaves a guessed save's way with no way to it: after the others");
                    break;
                }
            }
        }
        // (and one that kills a Slig and after which another save's plan from here is gone all the same, by a search and not
        // the estimate, whatever took it: the Slig-sparing plan could not spare it. The Rupture Farms return's path 15, seed 1
        // with Slig#3009 out and seen: #1003's plan west has to take Slig#3009 over to get by it and shuts door 9001 behind
        // him; #18022 and #18023, which had a plan, "can't be had from here" from then on, 80 of 82.)
        if (!strandsSaves && leftNoPlan && !byGuess && !otherSaves.empty())
        {
            const Goap::State then = Goap::Planner::Apply(domain.mStart, plan, actions);
            for (const std::vector<Goap::Fact>& other : otherSaves)
            {
                if (!other.empty() && !then.HasAll(other) && Goap::Planner::Find(domain.mStart, other, actions).mFound && !Goap::Planner::Find(then, other, actions).mFound)
                {
                    strandsSaves = true;
                    Log(goal.first + ": its plan kills a Slig and leaves another save no plan: after the others");
                    break;
                }
            }
        }
        // (AO, saving them: and below that, a plan that goes one way only away from a save that is one step from here now, after the
        // plans that don't: that save first. The Rupture Farms return's path 15: past the way in, #4004 and #4005 free to be led to
        // the portal by the lift, and the west taken first for #1005 at 1640 against 2077, by the walk 4336,213->3687,216 that
        // only comes back east past the Slig placed facing that edge; both never had on any seed, c104a. "Now go to the right
        // where you can lead Mudokons 66-67 to the Bird Portal back by the elevator before returning to this area".)
        const bool leavesAtHand = !strandsSaves && !otherSaves.empty() && Domain::LeavesAtHand(domain.mStart, plan, actions, otherSaves);
        if (leavesAtHand)
        {
            Log(goal.first + ": its plan goes one way away from a save that is one step from here: after the others");
        }
        if (plan.mFound && !plan.mSteps.empty() &&
            (!best.mFound || SaveGoalBefore({strandsSaves, leavesAtHand, wastesRing, gainsShrykull, letsOut, freedGoal, plan.mCost},
                                            {bestStrandsSaves, bestLeavesAtHand, bestWastesRing, bestGainsShrykull, bestLetsOut, tookFreed, best.mCost})))
        {
            if (wayOut && !byGuess && !Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, plan, actions), {{Key::kExited, 1}}, actions).mFound)
            {
                misses += goal.first + ": the way out needs it as it is; ";
                missedSave = missedSave || goal.mId.Is(GoalKind::eSaveMud);
                // (saving them: say what the way out then lacks)
                if (SavesMudokons())
                {
                    const Goap::State after = Goap::Planner::Apply(domain.mStart, plan, actions);
                    std::string steps;
                    for (const s32 k : plan.mSteps)
                    {
                        steps += (steps.empty() ? "" : ", ") + actions[static_cast<std::size_t>(k)].mName;
                    }
                    Log(goal.first + ": no way out after " + std::to_string(plan.mSteps.size()) + " steps: " + Goap::Planner::Find(after, {{Key::kExited, 1}}, actions).mMiss +
                        (mIsAe ? std::string() : " [" + steps + "] frontier:" + FrontierDiag(after, actions)));
                }
                continue;
            }
            best = plan;
            bestGoal = goal.first;
            bestGoalId = goal.mId;
            bestFacts = facts;
            tookFreed = freedGoal;
            bestLetsOut = letsOut;
            bestWastesRing = wastesRing;
            bestGainsShrykull = gainsShrykull;
            bestStrandsSaves = strandsSaves;
            bestLeavesAtHand = leavesAtHand;
            // (one that strands other saves does not count towards the plans looked for: the looking goes on past it)
            plansFound += strandsSaves || leavesAtHand ? 0 : 1;
        }
        else if (!plan.mFound)
        {
            misses += goal.first + ": " + plan.mMiss + "; ";
            missedSave = missedSave || goal.mId.Is(GoalKind::eSaveMud);
            // (diag, AE saving them: a Save Mudokon whose real plan fails though the estimate was fine, what its rescue
            // actions need and how that stands now, once a path and goal)
            if (mIsAe && SavesMudokons() && goal.mId.Is(GoalKind::eSaveMud) &&
                mCantBeHadSaid.insert({mAbe.mLevel * 1000 + mAbe.mPath, goal.first + " real"}).second)
            {
                const std::string id = goal.first.substr(5);
                std::string d = "(diag) no real plan for " + goal.first + ":";
                for (const Goap::Action& a : actions)
                {
                    if (a.mName.rfind("Rescue " + id + " ", 0) != 0)
                    {
                        continue;
                    }
                    d += " [" + a.mName + " needs";
                    for (const Goap::Fact& f : a.mPre)
                    {
                        d += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue) + "(now " + std::to_string(domain.mStart.Get(f.mKey)) + ")";
                    }
                    d += "]";
                }
                for (const Entity& e : mWorld.mEntities)
                {
                    if (e.mKind == EntityKind::eMudokon && ("Mudokon#" + std::to_string(e.mId)) == id)
                    {
                        d += "; it is at " + std::to_string(e.mLiveX) + "," + std::to_string(e.mLiveY) + " live=" + std::to_string(e.mLive ? 1 : 0) +
                             " following=" + std::to_string(e.mFollowing ? 1 : 0) + " mood=" + std::to_string(static_cast<s32>(e.mMood));
                    }
                }
                Log(d);
            }
        }
    }
    // (AE, with every Mudokon to save: a plan that rides the mine car, after which others that can be had now can't: one of
    // those first, the cheapest whose plan leaves this one to be had after it, and the way out. The car goes on one way, and
    // where it is left is where it is ridden on from. The Mines' path 5: the car up to 3937,200 for #16000 left #9000, #10005
    // and #10006 by the portal of 3312 for good: "Bring all 3 blind Mudokons to the bird portal and chant ... Take the mine car
    // up the wall and across the ceiling, then up".)
    bool rides = false;
    for (const s32 k : mIsAe && SavesMudokons() && !keptOn && best.mFound && bestGoalId.Is(GoalKind::eSaveMud) ? best.mSteps : NoneOf<s32>())
    {
        rides = rides || domain.mSteps[actions[static_cast<std::size_t>(k)].mTag].mKind == StepKind::eRide;
    }
    // (the Brewery: so too a plan without the blind Mudokons gathered to be led down over the Slogs' floors, while they
    // can be: his way down there goes off ledges he can't get back up. Zulag 7: #13009 at the bottom was gone for first,
    // and #1000, #3003 and #11000 were left up top for good, Domain's BlindSlogEscorts.)
    bool escortLeft = false;
    if (!rides && mIsAe && SavesMudokons() && mWorld.mBrewery && !keptOn && best.mFound && bestGoalId.Is(GoalKind::eSaveMud))
    {
        for (const Goap::Action& a : actions)
        {
            escortLeft = escortLeft || domain.mSteps[a.mTag].mKind == StepKind::eBlindEscort;
        }
        for (const s32 k : escortLeft ? best.mSteps : NoneOf<s32>())
        {
            escortLeft = escortLeft && domain.mSteps[actions[static_cast<std::size_t>(k)].mTag].mKind != StepKind::eBlindEscort;
        }
    }
    if (rides || escortLeft)
    {
        const Goap::State after = Goap::Planner::Apply(domain.mStart, best, actions);
        Goap::Plan first;
        std::string firstGoal;
        GoalId firstGoalId;
        std::vector<Goap::Fact> firstFacts;
        for (const auto& entry : order)
        {
            const auto& goal = goals[entry.second];
            if (goal.first == bestGoal || Domain::WantedAsItIs(domain.mStart, goal.second[0], actions, true, nullptr, feecoUsedOnly) || Goap::Planner::Find(after, goal.second, actions).mFound)
            {
                continue;
            }
            const Goap::Plan plan = Goap::Planner::Find(domain.mStart, goal.second, actions);
            if (!plan.mFound || plan.mSteps.empty() || (first.mFound && plan.mCost >= first.mCost))
            {
                continue;
            }
            const Goap::State then = Goap::Planner::Apply(domain.mStart, plan, actions);
            if (!Goap::Planner::Find(then, bestFacts, actions).mFound || (wayOut && !Goap::Planner::Find(then, {{Key::kExited, 1}}, actions).mFound))
            {
                continue;
            }
            first = plan;
            firstGoal = goal.first;
            firstGoalId = goal.mId;
            firstFacts = goal.second;
        }
        if (first.mFound)
        {
            Log(firstGoal + " first: the " + (rides ? "ride" : "plan") + " for " + bestGoal + " leaves it out of reach");
            best = first;
            bestGoal = firstGoal;
            bestGoalId = firstGoalId;
            bestFacts = firstFacts;
        }
    }
    // (AE, saving them, the Barracks' path 14: a rescue by Secret 20's flying Slig, Domain::Builder::SecretFlierPulls, is not
    // to be had before a door's errand that can be: that, and the rest of the path it opens, first. Gone for first, the
    // flying Slig over the secret threw at him on his way down into it, and the blast scared off its bird portal's doves,
    // s20/runs/n5s1. "Don't leave yet, though, because there's a secret".)
    bool secretBest = false;
    if (mIsAe && SavesMudokons() && mWorld.mBarracks && mAbe.mPath == 14 && best.mFound)
    {
        for (const s32 k : best.mSteps)
        {
            secretBest = secretBest || actions[static_cast<std::size_t>(k)].mName.find("(the map's flying Slig)") != std::string::npos;
        }
    }
    // (AO: out for a ring for another path, eRingFetch: got here, and back with it)
    if (PlanRingErrand(domain, actions, best))
    {
        bestGoal = mWorld.mRing ? "Back to path " + std::to_string(mRingErrand.mBack) + " with the ring" : "Get the ring for path " + std::to_string(mRingErrand.mBack);
        bestGoalId = GoalId{};
        bestFacts = mWorld.mRing ? std::vector<Goap::Fact>{{Key::kExited, 1}} : std::vector<Goap::Fact>{{Key::kRing, 1}, {Key::kExited, 1}};
    }
    // (AO: out for grenades for another path, eGrenadeFetch: on to a boom machine, stocked up there, and back with them)
    std::vector<Goap::Fact> errandFacts;
    if (PlanGrenadeErrand(domain, actions, best, errandFacts))
    {
        bestGoal = mWorld.mRocks > 0 ? "Back to path " + std::to_string(mGrenadeErrand.mBack) + " with grenades" : "Get grenades for path " + std::to_string(mGrenadeErrand.mBack);
        bestGoalId = GoalId{};
        bestFacts = errandFacts;
    }
    // What a door of another path wants and can be set here: that is what he is in this path for
    for (const s32 sw : best.mFound && !secretBest ? std::vector<s32>() : mLevel.Wanted(mAbe.mPath))
    {
        const std::vector<Goap::Fact> facts{{Key::Switch(sw), 1}};
        if (mWorld.Switch(sw) != 0)
        {
            continue;
        }
        // (one given up on for want of a way is taken up again when there is one: the Scrabanian Temple's path 4, the
        // torch's lever on the ledge of camera 6, given up below and got to by the well up to the ledge next to it. AO
        // only: the AE run's errands given up stay so, its Brewery is gone through that way.)
        const bool givenUp = mErrandsLeft.count({mAbe.mLevel * 1000 + mAbe.mPath, sw}) != 0;
        if (givenUp && mIsAe)
        {
            continue;
        }
        Goap::Plan plan = Goap::Planner::Find(domain.mStart, facts, actions);
        if (!mIsAe && SavesMudokons() && plan.mFound)
        {
            std::string why;
            plan = PlanSparingWantedSligs(domain.mStart, facts, actions, plan, aloneGoals, sligKeys, &why);
            if (!why.empty())
            {
                Log("Set switch " + std::to_string(sw) + " for a door of another path: " + why);
            }
        }
        if (plan.mFound && mErrandsLeft.erase({mAbe.mLevel * 1000 + mAbe.mPath, sw}) != 0)
        {
            Log("a way to set switch " + std::to_string(sw) + " for the door of another path after all");
        }
        const std::vector<Goap::Fact>& errandFacts = facts;
        if (plan.mFound && !plan.mSteps.empty() && (!best.mFound || secretBest || plan.mCost < best.mCost))
        {
            if (secretBest)
            {
                Log("the door's errand of switch " + std::to_string(sw) + " before " + bestGoal + ", by Secret 20's flying Slig");
            }
            secretBest = false;
            best = plan;
            bestGoal = "Set switch " + std::to_string(sw) + " for a door of another path";
            bestGoalId = GoalId{GoalKind::eSetSwitch, static_cast<u32>(sw)};
            bestFacts = errandFacts;
        }
    }
    // (AO: the Bell Song first, where there is one to learn here nearer than the door's errand: the way out is by its
    // bells, and the errand may be past what is not to be gone back over. The Scrabanian Temple's path 5: the stone by the
    // door he came in at, fetched after the torch back over the floor of the Scrab lured down for it. Not one further
    // on: path 2's is past the torch, and the torch first is the way back out by the door he came in at.)
    for (const Entity& stone : best.mFound && bestGoalId.Is(GoalKind::eSetSwitch) && !mIsAe ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (stone.mKind != EntityKind::eHandStone || stone.mSwitch <= 1 || mWorld.Switch(stone.mSwitch) != 0)
        {
            continue;
        }
        const std::vector<Goap::Fact> facts{{Key::Switch(stone.mSwitch), 1}};
        const Goap::Plan plan = Goap::Planner::Find(domain.mStart, facts, actions);
        if (plan.mFound && !plan.mSteps.empty() && plan.mCost < best.mCost)
        {
            best = plan;
            bestGoal = "Learn the Bell Song of switch " + std::to_string(stone.mSwitch) + " first";
            bestGoalId = GoalId{};
            bestFacts = facts;
        }
    }
    // (AO: the moving bombs a grenade can get at their stoppers, got first where the door's errand is still to be had after
    // it: Zulag 3's Door #2, path 5, "throw a grenade to blow up a mine ... When both mines are gone, continue to the right".
    // Timed past them instead, the mine of the left gap (#1008, always going) killed him on every way up and down by the
    // lever, and the one the lever sets going (#1006) on the jump over the right gap; the bans that left gave the errand up,
    // and he went back and forth into path 13 till that was the end. From the ledge he comes in on, the left one is got
    // before the lever, and the right one after it, from there too.)
    // (and so for a rescue: the same door's Mudokon, #2010 at 1339, is got to over the gap the right one flies in and led back
    // over it, "jump the gap and have the Mudokon drop down and follow you". Timed past them, the jumps to 565 killed him up to
    // 70 times and were given up, and he left without it: saved in 4 of path 5's 32 cases (with their grenades), 32 with this.)
    for (s32 once = 0; once < 1 && best.mFound && MovingBombsFirstFor(mIsAe, bestGoal, bestGoalId); once++)
    {
        std::vector<Goap::Fact> gone;
        for (const Goap::Action& a : actions)
        {
            if (domain.mSteps[a.mTag].mKind != StepKind::eGrenadeOrb || a.mName.rfind("Burst a grenade by the moving bomb #", 0) != 0)
            {
                continue;
            }
            for (const Goap::Fact& f : a.mEffects)
            {
                if (!domain.mStart.Has(f) && std::find(gone.begin(), gone.end(), f) == gone.end())
                {
                    gone.push_back(f);
                }
            }
        }
        // (one at a time, the one with the cheapest plan first: the left one, got from where he stands, before the lever.
        // Planned for both at once, the lever came first, and the way down to it by the left one killed him 12 times.)
        Goap::Plan cheapest;
        std::vector<Goap::Fact> cheapestFacts;
        for (const Goap::Fact& f : gone)
        {
            const std::vector<Goap::Fact> want{f};
            const Goap::Plan blowUp = Goap::Planner::Find(domain.mStart, want, actions);
            // (and not by a way timed past one of them: that is what it is to spare him)
            bool past = false;
            for (const s32 a : blowUp.mFound ? blowUp.mSteps : NoneOf<s32>())
            {
                past = past || actions[static_cast<std::size_t>(a)].mName.find("past the moving bomb") != std::string::npos;
            }
            if (!blowUp.mFound || blowUp.mSteps.empty() || past || (cheapest.mFound && blowUp.mCost >= cheapest.mCost) ||
                !Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, blowUp, actions), bestFacts, actions).mFound)
            {
                continue;
            }
            cheapest = blowUp;
            cheapestFacts = want;
        }
        if (cheapest.mFound)
        {
            best = cheapest;
            bestGoal = "Blow up the moving bombs first";
            bestGoalId = GoalId{};
            bestFacts = cheapestFacts;
        }
    }
    // (AO: with a grenade in hand, a Slig asleep by a boom machine of the path (Domain's RockSackThing: the grenade coming out
    // wakes it) killed first with one thrown from a floor above it, before anything else: it never wakes, and the boom
    // machine is his then. Zulag 3's Door #3, path 7: "climb up the ledge on the right. Move to the right and turn and crouch
    // and throw a grenade after 4 beeps to kill the Slig". Come in with one, it went on the orb of 2007 instead, which woke
    // the Slig asleep at 1453 by the boom machine of 1404; taking it over from the ledge, or the boom machine with it
    // awake under him, killed him 540 and 241 times and he was stuck. Proven by hand: a lob from 1539,214 facing left,
    // held 40 frames, killed it asleep.)
    for (std::size_t k = 0; !mIsAe && mKnow && mWorld.mRocks > 0 && !bestGoalId.Is(GoalKind::eStockUp) && k < mWorld.mEntities.size() && k < mWorld.mTlvs.size(); k++)
    {
        const Entity& machine = mWorld.mEntities[k];
        if (machine.mKind != EntityKind::eRockSack || machine.mGone || static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType != ReliveTypes::eBoomMachine)
        {
            continue;
        }
        bool done = false;
        for (const Entity& slig : mWorld.mEntities)
        {
            const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
            const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mHalf != machine.mHalf || std::abs(sy - machine.mY2) > 40 ||
                std::abs(sx - machine.CentreX()) > 200 || domain.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                continue;
            }
            // (asleep now, as the game has it)
            bool asleep = false;
            for (const SligAt& s : mWorld.mSligs)
            {
                asleep = asleep || (s.mId == slig.mId && s.mAsleep && !s.mPossessed);
            }
            if (!asleep)
            {
                continue;
            }
            // (only crossings and the grenade at it, thrown from another floor: a throw from its own floor is heard as it lands)
            std::vector<Goap::Action> only;
            for (const Goap::Action& a : actions)
            {
                const DomainStep& st = domain.mSteps[a.mTag];
                const bool toss = st.mKind == StepKind::eGrenade && st.mEntity == slig.mId && st.mEdge >= 0 && st.mEdge < static_cast<s32>(mKnow->mNav.Nodes().size()) &&
                                  std::abs(mKnow->mNav.Nodes()[st.mEdge].mY - sy) > 40;
                if (toss || st.mKind == StepKind::eCross)
                {
                    only.push_back(a);
                }
            }
            const std::vector<Goap::Fact> rid{{Key::Mud(slig.mId), 2}};
            const Goap::Plan first = Goap::Planner::Find(domain.mStart, rid, only);
            if (first.mFound && !first.mSteps.empty())
            {
                // (the plan's step numbers are of the actions it was found with: made those of all of them)
                Goap::Plan mapped = first;
                mapped.mSteps.clear();
                for (const s32 a : first.mSteps)
                {
                    for (std::size_t n = 0; n < actions.size(); n++)
                    {
                        if (actions[n].mTag == only[static_cast<std::size_t>(a)].mTag && actions[n].mName == only[static_cast<std::size_t>(a)].mName)
                        {
                            mapped.mSteps.push_back(static_cast<s32>(n));
                            break;
                        }
                    }
                }
                if (mapped.mSteps.size() != first.mSteps.size())
                {
                    continue;
                }
                best = mapped;
                bestGoal = "Kill the Slig asleep by the boom machine with a grenade first";
                bestGoalId = GoalId{};
                bestFacts = rid;
                done = true;
                break;
            }
        }
        if (done)
        {
            break;
        }
    }
    // (and while one of them is still to be set here, the way out is not what he wants: he looks for a way to it)
    bool errandOpen = false;
    for (const s32 sw : mLevel.Errands(mAbe.mPath))
    {
        // (not one a tasks door here sets by itself once its hubs are on: the way out through that door is the way
        // to it, and nothing else is. The Scrab vault's path 8: 176 is its door's own, its hubs two slap locks;
        // kept from the way out for it, he went trying levers over the Scrab's floor instead.)
        bool doorsOwn = false;
        for (const Entity& e : mWorld.mEntities)
        {
            doorsOwn = doorsOwn || (e.mKind == EntityKind::eSwitchLogic && e.mSwitch >= 256 && e.mState == sw);
        }
        errandOpen = errandOpen || (!doorsOwn && mWorld.Switch(sw) == 0 && mErrandsLeft.count({mAbe.mLevel * 1000 + mAbe.mPath, sw}) == 0);
    }
    // Electric walls on across the floor of Sligs they have not got yet: that first, whatever else there is to do.
    // What turned them on may be turned back by the next thing done (Bonewerkz' first annex: "When both Sligs
    // are vaporized, chant to free him. This will also turn the electric walls back off.")
    if (!best.mFound)
    {
        for (std::size_t i = 0; i < actions.size(); i++)
        {
            if (domain.mSteps[actions[i].mTag].mKind == StepKind::eZapWait && Goap::Planner::Can(domain.mStart, actions[i]))
            {
                best.mFound = true;
                best.mSteps = {static_cast<s32>(i)};
                best.mCost = actions[i].mCost;
                bestGoal = "Let the walls get the Sligs";
                bestGoalId = GoalId{};
                bestFacts = actions[i].mEffects;
                break;
            }
        }
    }
    if (!best.mFound)
    {
        const Goap::Plan& plan = leave;
        // (an errand open is no bar once a door into a path not yet been in has all it wants: NoWayOut)
        // AE, saving them all: in a side trip none of whose Mudokons can be had any more, and none saved in it, the trip is
        // given up from the save before he went in, not left from where he is. The Mudomo vault's path 15: its angry worker
        // given up after its drills had him, the way out from the floor of its bird portal is up a hoist a drill goes over
        // for good once the Fleeches are dead, 10,000 frames waited there.
        const s32 tripKey = mAbe.mLevel * 1000 + mAbe.mPath;
        if (mIsAe && SavesMudokons() && plan.mFound && mSideTrips.count(mAbe.mPath) != 0 && mTripsGivenUp.count(tripKey) == 0 &&
            mTripRescued.count(tripKey) != 0 && mTripRescued[tripKey] == mWorld.mRescued && missedSave &&
            GiveUpTrip(map, "none of its Mudokons can be had now"))
        {
            // (rewound: planned again from there on the next frame)
            return false;
        }
        if (plan.mFound && !plan.mSteps.empty() && (!errandOpen || mNewPathWanted == mAbe.mPath))
        {
            // (AO, saving them: a way out of the level planned on this visit, its last step an exit into another level: ShutGoesBack)
            const DomainStep& last = domain.mSteps[actions[static_cast<std::size_t>(plan.mSteps.back())].mTag];
            if (!mIsAe && SavesMudokons() && mKnow && last.mKind == StepKind::eExit && last.mEdge >= 0 && mLevel.Distance(mAbe.mPath) == 0)
            {
                const NavFeature& f = mKnow->mNav.Input().mFeatures[mKnow->mNav.Exits()[static_cast<std::size_t>(last.mEdge)].mFeature];
                if (f.mDestLevel >= 0 && f.mDestLevel != mAbe.mLevel)
                {
                    mWayOutPlanned = mAbe.mLevel * 1000 + mAbe.mPath;
                }
            }
            best = plan;
            bestGoal = endGame.mFound ? "End the game" : rideOut.mFound ? "Leave the path riding" : "Leave the path";
            bestGoalId = !endGame.mFound && !rideOut.mFound ? GoalId{GoalKind::eLeavePath, 0} : GoalId{};
            bestFacts = endGame.mFound ? std::vector<Goap::Fact>{{Key::kGameEnded, 1}} : rideOut.mFound ? std::vector<Goap::Fact>{{Key::kExited, 1}, {Key::kRodeOut, 1}} : std::vector<Goap::Fact>{{Key::kExited, 1}};
            // (AO: with no grenades, and a boom machine here: stocked up first. Zulag 3's doors 2 and 3 want them and have
            // none to be had safely on the way in: "Enter the door on the right and stock up on grenades", path 9's)
            // (and with no rocks, a sack of rocks hopped into off a floor's end here (Domain's RockSackThing), whose sack
            // never runs out: the Stock Yards' way back, path 4 on into path 3, whose own sack is back past its Slog and
            // whose bird portal has mines by it: "make sure to go back and reload your rock supply. You'll want 2 rocks
            // before you continue")
            // (and with fewer than such a sack gives, which it does only to one who has none: the one left spent first where
            // the plan has a use for it, and the sack hopped into again. The Stock Yards' way back: one of its two rocks
            // gone on the flying mines, he came into path 3 with one, and its bird portal wants two)
            // (up to what the sack gives at a time, which is all it can: it gives only while no rock is in his hands or out of
            // them (World::mThrowablesOut), so the rock it gave is picked up before it is hopped into again, and one in hand
            // is thrown down off the floor's end first, which helps only if that one is lost. "You'll want 2 rocks before you
            // continue": the sack's two. A hop with its rock still lying below gave nothing, and he hopped on for ever.)
            // (and, as a last resort, a plain sack of rocks, with none in hand)
            // (AO: with no ring, a giver of it here and the way out into a path not yet done that has mines and no giver of its
            // own: the ring got first, as it is kept over the paths of a level (Abe::VScreenChanged lets it go only between
            // levels). The Rupture Farms return's path 18 into path 16, the giver of 365 by the way out: "Get some more Spirit
            // Rings and return to clear that bomb out of the way", Mine#6022 by #6002, which nothing else there clears.)
            if (!mIsAe && !mWorld.mRing && !mWorld.mShrykull && !endGame.mFound && !rideOut.mFound && mKnow && mLevel.Level() == mAbe.mLevel)
            {
                const NavGraph& nav = mKnow->mNav;
                const DomainStep& last = domain.mSteps[actions[static_cast<std::size_t>(plan.mSteps.back())].mTag];
                const s32 dest = last.mKind == StepKind::eExit && last.mEdge >= 0 && last.mEdge < static_cast<s32>(nav.Exits().size()) ?
                                     nav.Input().mFeatures[nav.Exits()[last.mEdge].mFeature].mDestPath : -1;
                const s32 destLevel = dest >= 0 ? nav.Input().mFeatures[nav.Exits()[last.mEdge].mFeature].mDestLevel : -1;
                const PathSummary* next = dest >= 0 && dest != mAbe.mPath && (destLevel < 0 || destLevel == mAbe.mLevel) ? mLevel.Summary(dest) : nullptr;
                const s32 fetchKey = (mAbe.mLevel * 1000 + mAbe.mPath) * 1000 + dest;
                bool giver = false;
                for (const Entity& e : mWorld.mEntities)
                {
                    giver = giver || (e.mKind == EntityKind::eRingMud && !e.mGone && e.mInputs[0] == 1);
                }
                if (giver && next && next->WantsRingBrought() && mLevel.Mudokons(dest) > 0 &&
                    (mRingFetches.count(fetchKey) == 0 || static_cast<s32>(mAbe.mFrame) - mRingFetches[fetchKey] < 5000))
                {
                    const std::vector<Goap::Fact> ringOut{{Key::kRing, 1}, {Key::kExited, 1}};
                    const Goap::Plan withRing = Goap::Planner::Find(domain.mStart, ringOut, actions);
                    if (withRing.mFound && withRing.mSteps.size() > plan.mSteps.size() && withRing.mCost <= plan.mCost + 2000)
                    {
                        if (mRingFetches.count(fetchKey) == 0)
                        {
                            mRingFetches[fetchKey] = static_cast<s32>(mAbe.mFrame);
                            Log("the ring got before leaving for path " + std::to_string(dest) + ", which has mines and no giver of it");
                        }
                        best = withRing;
                        bestGoal = "Get the ring before leaving";
                        bestGoalId = GoalId{};
                        bestFacts = ringOut;
                    }
                }
            }
            const s32 pathKey = mAbe.mLevel * 1000 + mAbe.mPath;
            if (mStockPath != pathKey)
            {
                mStockPath = pathKey;
                mStockRounds = 0;
                mSackHops = 0;
                mStockWaitOut = false;
            }
            // (not one that has killed him over and over on the way: done without. The Rupture Farms return's Zulag 4, the hub's
            // boom machine behind the lever of 140 among the Sligs of its upper floors, a hundred deaths: "a BOOM MACHINE that
            // spits out 9 grenades at a time. Big Deal! Leave it alone and keep going")
            const bool stockKills = mStockDeaths[pathKey] >= kStockDeaths;
            if (stockKills && mStockGoal)
            {
                Log("stocking up here has killed him " + std::to_string(mStockDeaths[pathKey]) + " times: on without it");
            }
            for (std::size_t i = 0; !mIsAe && !mWorld.ThrowablesAreMeat() && !stockKills && i < actions.size(); i++)
            {
                const DomainStep& st = domain.mSteps[actions[i].mTag];
                // (a sack hopped into here, kept from giving by a rock in the air (Domain's RockSackThing offers no hop then):
                // thought again once it has come down or is gone. The Stock Yards' way back, path 4: the rock thrown down
                // for the sack was still falling as he set off for path 3 with none.)
                if (st.mKind == StepKind::eRocks && st.mOther == 2 && mWorld.mThrowablesOut > 0 && mWorld.mLooseRocks.empty())
                {
                    mStockWaitOut = true;
                }
                // (and one come to rest, the sack's own or the one thrown down: picked up, up to what the sack gives at a
                // time. Its hop is not offered while one lies there, and he left path 4 with the sack's rock lying below.)
                if (st.mKind == StepKind::eRocks && st.mOther == 2 && mWorld.mThrowablesOut > 0 && !mWorld.mLooseRocks.empty())
                {
                    const Entity* sack = mWorld.Find(st.mEntity);
                    const s32 amount = sack && sack->mInputs[0] > 0 ? sack->mInputs[0] : 1;
                    if (mWorld.mRocks < amount)
                    {
                        const std::vector<Goap::Fact> pick{{Key::kRocks, mWorld.mRocks + 1}};
                        const Goap::Plan got = Goap::Planner::Find(domain.mStart, pick, actions);
                        if (got.mFound && !got.mSteps.empty())
                        {
                            best = got;
                            bestGoal = "Stock up on rocks before leaving";
                            bestGoalId = GoalId{GoalKind::eStockUp, 0};
                            bestFacts = pick;
                            break;
                        }
                    }
                }
                if (st.mKind != StepKind::eRocks || st.mOther == 2)
                {
                    continue;
                }
                s32 gives = 0;
                for (const Goap::Fact& f : actions[i].mEffects)
                {
                    gives = f.mKey == Key::kRocks ? f.mValue : gives;
                }
                bool machine = false;
                bool plainRocks = false;
                for (std::size_t k = 0; k < mWorld.mEntities.size() && k < mWorld.mTlvs.size(); k++)
                {
                    const bool it = mWorld.mEntities[k].mId == st.mEntity;
                    machine = machine || (it && static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType == ReliveTypes::eBoomMachine);
                    plainRocks = plainRocks || (it && static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType == ReliveTypes::eRockSack);
                }
                const bool hopSack = st.mOther == 1;
                // (AO: and with fewer grenades than kFewGrenades, where the boom machine gives more: the ones left spent
                // first where the plan has a use for them, for it gives only to one who has none (BoomMachine::VUpdate).
                // Zulag 3's Door #3, path 7: come in with three, the Slig asleep by the boom machine and the orb of 3000
                // took two, and he left for Door #2, path 5, with one. It went on the moving bomb #1008, and #1006 was
                // timed past instead, onto the floor of the Slig asleep at 1364 with no grenade for it: it woke, the way
                // on was shut, and the way back past #1006 killed him 800 times. "When both mines are gone, continue")
                const bool few = machine && mWorld.mRocks > 0 && mWorld.mRocks < kFewGrenades && gives > mWorld.mRocks;
                if ((!hopSack && mWorld.mRocks > 0 && !few) || (hopSack && mWorld.mRocks >= std::max(1, gives)))
                {
                    continue;
                }
                std::vector<Goap::Fact> want = actions[i].mEffects;
                bool throwDown = false;
                if (hopSack)
                {
                    // (what the way out spends first: stocked up after that. Stocked up first, the flying mines on the way
                    // took them all, and he left with none)
                    bool spends = false;
                    for (const s32 a : plan.mSteps)
                    {
                        spends = spends || actions[static_cast<std::size_t>(a)].mSpend.mKey == Key::kRocks;
                    }
                    if (spends)
                    {
                        continue;
                    }
                    // (none in hand and none out: the sack. One lying: picked up. One in the air: it comes to rest first.
                    // Some in hand and none out: one thrown down for it to give again, which is no good unless it is lost.)
                    const s32 lying = static_cast<s32>(mWorld.mLooseRocks.size());
                    if (mWorld.mRocks == 0 && mWorld.mThrowablesOut == 0)
                    {
                        if (mSackHops >= kStockHops)
                        {
                            continue;
                        }
                        want = {{Key::kRocks, gives}};
                    }
                    else if (lying > 0)
                    {
                        want = {{Key::kRocks, mWorld.mRocks + 1}};
                    }
                    else if (mWorld.mThrowablesOut > 0)
                    {
                        // (thought again once it is gone: the last flying mine's rock of the Stock Yards' way back, path 4,
                        // was still in the air as he set off for path 3 with one)
                        mStockWaitOut = true;
                        continue;
                    }
                    else
                    {
                        if (mStockRounds >= kStockRounds)
                        {
                            continue;
                        }
                        mStockRounds++;
                        want = {{Key::kRocks, mWorld.mRocks - 1}};
                        throwDown = true;
                    }
                }
                // (the one thrown down off the floor's end for this sack, not spent on whatever else takes a rock: the Stock
                // Yards' way back, path 4, it went at the mine by the alarm's flying mine, which killed him)
                std::vector<Goap::Action> only;
                if (throwDown)
                {
                    only = actions;
                    for (Goap::Action& a : only)
                    {
                        const DomainStep& other = domain.mSteps[a.mTag];
                        if (a.mSpend.mKey == Key::kRocks && !(other.mKind == StepKind::eRocks && other.mOther == 2 && other.mEdge == st.mEdge))
                        {
                            a.mSpend = Goap::Fact{};
                        }
                    }
                }
                Goap::Plan stock = machine || hopSack || plainRocks ? Goap::Planner::Find(domain.mStart, want, throwDown ? only : actions) : Goap::Plan{};
                // (one lying where it can't be got to, the one thrown down for the sack: the sack again, not nothing. The
                // Stock Yards' way back, path 4: it fell past the floor below, and he left for path 3 with none)
                if (hopSack && !stock.mFound && mWorld.mRocks == 0 && mSackHops < kStockHops)
                {
                    want = {{Key::kRocks, gives}};
                    stock = Goap::Planner::Find(domain.mStart, want, actions);
                }
                // (AO: a boom machine or plain sack, which is only a hedge, not one whose way crosses the floor of a Slig
                // that is awake: done without. The Rupture Farms return's path 16, come in at 6759,214 with its way out to
                // path 18 right there: the way to the boom machine of RockSack#10004 went down onto the floor of the Slig
                // walking its beat at 6509,314, which woke and kept him from that way out for good, 492 deaths and stuck.)
                if (!hopSack && stock.mFound && mKnow)
                {
                    const NavGraph& nav = mKnow->mNav;
                    // (and the ones whose camera is not loaded yet, where they start)
                    const std::vector<SligAt> threats = mWorld.Threats();
                    const SligAt* past = nullptr;
                    for (const s32 a : stock.mSteps)
                    {
                        const DomainStep& step = domain.mSteps[actions[static_cast<std::size_t>(a)].mTag];
                        if (step.mKind != StepKind::eCross || step.mEdge < 0)
                        {
                            continue;
                        }
                        const NavEdge& edge = nav.Edges()[step.mEdge];
                        for (const s32 n : {edge.mFrom, edge.mTo})
                        {
                            const NavNode& at = nav.Nodes()[n];
                            for (const SligAt& slig : threats)
                            {
                                const bool beat = slig.mBeatMax > slig.mBeatMin;
                                const bool onBeat = beat ? at.mX >= slig.mBeatMin - 100 && at.mX <= slig.mBeatMax + 100 : std::abs(at.mX - slig.mX) <= 400;
                                if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == at.mHalf && std::abs(slig.mY - at.mY) <= 30 && onBeat)
                                {
                                    past = past ? past : &slig;
                                }
                            }
                        }
                    }
                    if (past)
                    {
                        if (mStockPastSligs.insert({pathKey, st.mEntity}).second)
                        {
                            Log("not stocking up from #" + std::to_string(st.mEntity) + ": its way crosses the floor of the Slig awake at " + std::to_string(past->mX) + "," + std::to_string(past->mY));
                        }
                        continue;
                    }
                }
                // (AO: nor one whose way is a run from a Slog it wakes (Domain's ZoneSlogRunIns): a hedge is not worth a way in that
                // is one way. The Rupture Farms return's path 15 with no grenade: the boom machine of RockSack#17013 was gone for by the
                // run to the ledge of 6509,214, its Slig spent with the Sligs of 5560 alive, and he was shut in there, stuck.)
                if (!hopSack && stock.mFound && Domain::PlanRunsFromSlog(domain, actions, stock))
                {
                    if (mStockPastSligs.insert({pathKey, st.mEntity}).second)
                    {
                        Log("not stocking up from #" + std::to_string(st.mEntity) + ": its way runs from a Slog it wakes");
                    }
                    continue;
                }
                // (AO: nor a plain sack of rocks whose way goes on foot over the screen of a Slig in the background that
                // shoots into the foreground (Domain::ZShotScreen), from off it: there and back again past it for a hedge.
                // Scrabania's path 6, the UXB of 2539 off and the beast ready at 2313 for path 7: sent back over the
                // screen of the two Sligs at 1690 to the sack of 4511,797, he hopped in, had the lift away from 1757, saw no
                // way out to path 7 and went back to path 4, stuck going to and fro. The guide takes no rock there.)
                if (plainRocks && !machine && stock.mFound && mKnow && !mAbe.mRiding && AbeNode() >= 0 && !Domain::ZShotScreen(mKnow->mNav, mWorld, AbeNode()))
                {
                    const NavGraph& nav = mKnow->mNav;
                    s32 at = AbeNode();
                    s32 shotAt = -1;
                    for (const s32 a : stock.mSteps)
                    {
                        const DomainStep& step = domain.mSteps[actions[static_cast<std::size_t>(a)].mTag];
                        if (step.mKind != StepKind::eCross || step.mEdge < 0)
                        {
                            continue;
                        }
                        const NavEdge& edge = nav.Edges()[step.mEdge];
                        std::vector<s32> way;
                        if (at >= 0 && shotAt < 0 && nav.FindPath(at, edge.mFrom, EdgeCostFn(), way))
                        {
                            for (const s32 w : way)
                            {
                                const s32 n = nav.Edges()[w].mTo;
                                shotAt = shotAt < 0 && !nav.Nodes()[n].mRide && Domain::ZShotScreen(nav, mWorld, n) ? n : shotAt;
                            }
                        }
                        at = edge.mTo;
                    }
                    if (shotAt >= 0)
                    {
                        if (mStockPastSligs.insert({pathKey, st.mEntity}).second)
                        {
                            Log("not stocking up from #" + std::to_string(st.mEntity) + ": its way goes on foot over the screen of the Slig in the background at " +
                                std::to_string(nav.Nodes()[shotAt].mX) + "," + std::to_string(nav.Nodes()[shotAt].mY));
                        }
                        continue;
                    }
                }
                if (stock.mFound && !stock.mSteps.empty())
                {
                    best = stock;
                    bestGoal = machine ? "Stock up on grenades before leaving" : "Stock up on rocks before leaving";
                    bestGoalId = GoalId{GoalKind::eStockUp, 0};
                    bestFacts = want;
                    break;
                }
            }
            // (AO: with no grenades, a boom machine of the path kept from by a Slig asleep by it (Domain's RockSackThing: the
            // grenade coming out wakes it) got rid of first, and stocked up from after that. The Rupture Farms return's path 7,
            // Zulag 3's Door #3: its two grenades went on the orbs of 2007 and 3000, the Slig asleep at 1453 by the boom
            // machine of 1404 was never taken over, and he left for Door #2, path 5, with none for its two moving bombs:
            // stuck there timing them, "throw a grenade to blow up a mine ... When both mines are gone, continue to the right")
            for (std::size_t k = 0; !mIsAe && !stockKills && mWorld.mRocks == 0 && !mWorld.ThrowablesAreMeat() && !bestGoalId.Is(GoalKind::eStockUp) && k < mWorld.mEntities.size() && k < mWorld.mTlvs.size(); k++)
            {
                const Entity& machine = mWorld.mEntities[k];
                if (machine.mKind != EntityKind::eRockSack || machine.mGone || static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType != ReliveTypes::eBoomMachine)
                {
                    continue;
                }
                bool offered = false;
                for (const Goap::Action& a : actions)
                {
                    offered = offered || (domain.mSteps[a.mTag].mKind == StepKind::eRocks && domain.mSteps[a.mTag].mEntity == machine.mId);
                }
                if (offered)
                {
                    continue;
                }
                bool done = false;
                for (const Entity& slig : mWorld.mEntities)
                {
                    const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
                    const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
                    if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState != 1 || slig.mSwitch > 1 || slig.mHalf != machine.mHalf || std::abs(sy - machine.mY2) > 40 ||
                        std::abs(sx - machine.CentreX()) > 200 || domain.mStart.Has({Key::Mud(slig.mId), 2}))
                    {
                        continue;
                    }
                    const std::vector<Goap::Fact> rid{{Key::Mud(slig.mId), 2}};
                    const Goap::Plan first = Goap::Planner::Find(domain.mStart, rid, actions);
                    if (first.mFound && !first.mSteps.empty())
                    {
                        best = first;
                        bestGoal = "Get rid of the Slig asleep by the boom machine, to stock up";
                        bestGoalId = GoalId{};
                        bestFacts = rid;
                        done = true;
                        break;
                    }
                }
                if (done)
                {
                    break;
                }
            }
            // (AO: with none in hand, where a sack of rocks is: one lying about picked up first, the one thrown last as like
            // as not, which keeps the sack from giving while it lies there. The Stock Yards' way back, path 3: the last rock
            // went on Mine#2004 by the bird portal, and he left for path 2 with none for its Mine#4010.)
            // (only one on his screen or the next: not one back across the path past its Slog and Slig. The Stock Yards' way
            // back, path 3: the rock at 466,698 from 4611,798, killed six times on the way.)
            bool near = false;
            for (const RockAt& r : mWorld.mLooseRocks)
            {
                near = near || (r.mHalf == mAbe.mHalfScale && std::abs(r.mX - mAbe.mX) <= 1024 && std::abs(r.mY - mAbe.mY) <= 240);
            }
            if (!mIsAe && !stockKills && mWorld.mRocks == 0 && near && !bestGoalId.Is(GoalKind::eStockUp) && RockSackHere(mWorld))
            {
                const std::vector<Goap::Fact> pick{{Key::kRocks, 1}};
                const Goap::Plan got = Goap::Planner::Find(domain.mStart, pick, actions);
                if (got.mFound && !got.mSteps.empty())
                {
                    best = got;
                    bestGoal = "Stock up on rocks before leaving";
                    bestGoalId = GoalId{GoalKind::eStockUp, 0};
                    bestFacts = pick;
                }
            }
            // (AO: with a rock in hand, a flying mine going round the screen of the sack hopped into here blown up first, from
            // as far off it as that floor goes: Domain's FlyingMineRocks. The hops into the sack and the ways to and from it are
            // safe from then on. The Stock Yards' way back, path 4: timed against it, he died at the sack, at 3362 and 3512
            // again and again, gave the stock-up up and left with one rock: "throw the rock and take out the hovering mine")
            for (std::size_t i = 0; !mIsAe && mWorld.mRocks > 0 && !mWorld.ThrowablesAreMeat() && i < actions.size(); i++)
            {
                const DomainStep& st = domain.mSteps[actions[i].mTag];
                if (st.mKind != StepKind::eRockBombs || st.mOther != 3)
                {
                    continue;
                }
                const Goap::Plan first = Goap::Planner::Find(domain.mStart, actions[i].mEffects, actions);
                if (first.mFound && !first.mSteps.empty())
                {
                    best = first;
                    bestGoal = "Blow up the flying mine by the rock sack first";
                    bestGoalId = GoalId{};
                    bestFacts = actions[i].mEffects;
                    break;
                }
            }
        }
        else
        {
            const s32 decided = NoWayOut(domain, actions, plan, errandOpen, plansFound, best, bestGoal, bestGoalId, bestFacts, misses, missedSave);
            if (decided >= 0)
            {
                return decided != 0;
            }
        }
    }
    else if (!keptOn)
    {
        mExploring = 0;
    }
    if (!bestGoalId.Is(GoalKind::eTrySwitch))
    {
        mExploring = 0;
    }

    mPlanText.clear();
    if (!keptOn)
    {
        mKeptGoal = bestFacts;
        mKeptGoalName = bestGoal;
        mKeptGoalId = bestGoalId;
        mKeptForMudokon = !bestFacts.empty() && bestFacts[0].mKey >= 1000000;
        mKeptOpen = openGoals;
        mKeptWanted = wantedNow;
        mKeptMadeAt = mAbe.mFrame;
        mKeptLeftSaves = std::find(bestFacts.begin(), bestFacts.end(), Goap::Fact{Key::kExited, 1}) != bestFacts.end() && missedSave;
    }
    // The power to go invisible, and a step ahead that wants him unseen: kept for that, and used as late as can
    // be (it lasts some 390 frames and the way from there to safety is about that long): before that step or
    // the one that leads into it. Not in a path with security orbs: there it is used where it is got (the
    // screens after have an orb each, the walkthrough's "chant on this screen").
    mInvisSaved = false;
    mInvisChantNow = false;
    mInvisChantSoon = false;
    mInvisAtOnce = false;
    mInvisCross = false;
    mUnseenUse = 0;
    {
        bool orbs = false;
        for (const Entity& e : mWorld.mEntities)
        {
            orbs = orbs || (e.mKind == EntityKind::eSecurityOrb && !e.mGone);
        }
        std::size_t done = 0;
        // (the step at hand, if it is a crossing that ends where a Scrab gets at him: that one leads into it)
        bool leadsIn = false;
        for (std::size_t i = 0; !orbs && i < best.mSteps.size(); i++)
        {
            const Goap::Action& a = actions[best.mSteps[i]];
            if (done == 0 && domain.mSteps[a.mTag].mKind == StepKind::eCross && mKnow)
            {
                const NavNode& to = mKnow->mNav.Nodes()[mKnow->mNav.Edges()[domain.mSteps[a.mTag].mEdge].mTo];
                leadsIn = Domain::HuntedAt(mKnow->mNav, mWorld, to.mX, to.mY, to.mHalf);
            }
            bool unseen = false;
            for (const Goap::Fact& f : a.mPre)
            {
                unseen = unseen || (f.mKey == Key::kInvisNow && f.mValue == 1);
            }
            if (unseen)
            {
                mInvisSaved = true;
                // (a crossing: when it is the step at hand, and then where the way goes onto the Scrab's floor,
                // see GoToTask. Anything else: from the step before it as well, if that one ends on the Scrab's
                // floor. One that only leads over another Scrab's floor on its way does not: that floor is
                // crossed by its Scrab's beat, and the power kept for the thing itself.)
                const bool cross = domain.mSteps[a.mTag].mKind == StepKind::eCross;
                mInvisChantNow = done == 0 || (!cross && done == 1 && leadsIn);
                mInvisChantSoon = done <= 1;
                mUnseenUse = cross ? 0 : domain.mSteps[a.mTag].mEntity;
                mInvisCross = cross;
                break;
            }
            // (what the game does by itself is no step of his)
            done += domain.mSteps[a.mTag].mKind == StepKind::eLogic ? 0 : 1;
        }
    }
    // (in a path with orbs: got and used at once when the step at hand is the one that wants him unseen)
    if (!mInvisSaved)
    {
        for (std::size_t i = 0; i < best.mSteps.size(); i++)
        {
            const Goap::Action& a = actions[best.mSteps[i]];
            if (domain.mSteps[a.mTag].mKind == StepKind::eLogic)
            {
                continue;
            }
            if (std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) != a.mPre.end())
            {
                mInvisSaved = true;
                mInvisChantNow = true;
                mInvisChantSoon = true;
                mInvisAtOnce = true;
                mInvisCross = domain.mSteps[a.mTag].mKind == StepKind::eCross;
            }
            break;
        }
    }
    // Levers one flying Slig is to pull one after the other: the one that lets another flying Slig out last (it
    // comes out by that lever, and the one he flies is burst there with nothing more to do; pulled first, the
    // new one had it on its way to the next). The Barracks' path 14, the levers of 214 and 208: the
    // walkthrough's "pull the lever to ... release another flying Slig. Blow him and yourself up."
    {
        const auto lets = [&](s32 stepIdx)
        {
            for (const Goap::Fact& e : actions[stepIdx].mEffects)
            {
                for (const Entity& spawner : mWorld.mEntities)
                {
                    if (spawner.mKind == EntityKind::eFlierSpawner && spawner.mSwitch > 1 && e.mKey == Key::Switch(spawner.mSwitch))
                    {
                        return true;
                    }
                }
            }
            return false;
        };
        for (std::size_t i = 0; i + 1 < best.mSteps.size(); i++)
        {
            const DomainStep& a = domain.mSteps[actions[best.mSteps[i]].mTag];
            const DomainStep& b = domain.mSteps[actions[best.mSteps[i + 1]].mTag];
            // (but never past the burst by an orb, which is the end of it: Domain::Builder::Fliers)
            const Entity* bOther = b.mKind == StepKind::eFlierPull ? mWorld.Find(b.mOther) : nullptr;
            const bool bBurst = bOther && bOther->mKind == EntityKind::eSecurityOrb;
            if (a.mKind == StepKind::eFlierPull && b.mKind == StepKind::eFlierPull && a.mEntity == b.mEntity && lets(best.mSteps[i]) && !lets(best.mSteps[i + 1]) && !bBurst)
            {
                std::swap(best.mSteps[i], best.mSteps[i + 1]);
            }
        }
        // (AE, saving them, the Barracks: a lever of his own that lets a flying Slig out, pulled after the other levers of
        // his own that come straight after it, so that it is out only once he is on the way to take it over. The
        // Barracks' path 14: with the lever of 210 before the one of 208 at 1537, the flying Slig it let out was after
        // him there, and he hid from it in the invisible zone at 1662 for good.)
        if (IsAe() && SavesMudokons() && mWorld.mBarracks)
        {
            for (std::size_t i = 0; i + 1 < best.mSteps.size(); i++)
            {
                if (domain.mSteps[actions[best.mSteps[i]].mTag].mKind != StepKind::eUse || !lets(best.mSteps[i]))
                {
                    continue;
                }
                std::size_t j = i;
                while (j + 1 < best.mSteps.size() && domain.mSteps[actions[best.mSteps[j + 1]].mTag].mKind == StepKind::eUse && !lets(best.mSteps[j + 1]))
                {
                    j++;
                }
                if (j > i)
                {
                    Log("the lever that lets the flying Slig out, " + actions[best.mSteps[i]].mName + ", after the " + std::to_string(j - i) + " of his own that come after it");
                    std::rotate(best.mSteps.begin() + static_cast<std::ptrdiff_t>(i), best.mSteps.begin() + static_cast<std::ptrdiff_t>(i) + 1, best.mSteps.begin() + static_cast<std::ptrdiff_t>(j) + 1);
                    i = j;
                }
            }
        }
    }
    // A bone for Slogs is eaten in a couple of seconds: thrown just before the step that wants them fed, not where
    // the search happened to put it. Later by as many steps as do nothing to where he is and want nothing of it.
    // (Terminal 4: thrown first, with two levers a few floors up to pull before the way down to the Slogs.)
    for (std::size_t i = best.mSteps.size(); i-- > 0;)
    {
        const StepKind kind = domain.mSteps[actions[best.mSteps[i]].mTag].mKind;
        if (kind != StepKind::eFeedSlogs && kind != StepKind::eFeedAway)
        {
            continue;
        }
        const std::vector<Goap::Fact>& gives = actions[best.mSteps[i]].mEffects;
        std::size_t to = i;
        for (std::size_t j = i + 1; j < best.mSteps.size(); j++)
        {
            const Goap::Action& next = actions[best.mSteps[j]];
            bool stops = false;
            for (const Goap::Fact& pre : next.mPre)
            {
                for (const Goap::Fact& give : gives)
                {
                    stops = stops || pre.mKey == give.mKey;
                }
            }
            for (const Goap::Fact& effect : next.mEffects)
            {
                stops = stops || effect.mKey == Key::kRegion || effect.mKey == Key::kRocks;
            }
            stops = stops || next.mSpend.mKey == Key::kRocks;
            if (stops)
            {
                break;
            }
            to = j;
        }
        if (to != i)
        {
            std::rotate(best.mSteps.begin() + static_cast<std::ptrdiff_t>(i), best.mSteps.begin() + static_cast<std::ptrdiff_t>(i) + 1, best.mSteps.begin() + static_cast<std::ptrdiff_t>(to) + 1);
        }
    }
    // (AE, saving them, in the brewery: a lever that has a Slig made pulled after the farts the plan flies, where the
    // plan is still done that way: the Slig walks the floor he goes back along from the machine. Zulag 9's third
    // executive office: Lever#9015 pulled, then the orb's fart from Brew#13005, and back up to the Glukkon by the
    // floor of 980 into the beat the made Slig walks, 1612..1762: shot at 1587, s22/brew/z9o65. The guide: "Fart and
    // possess it, then fly right and blow up the Chant Protector. Run and climb to the right upper ledge, jump the gap
    // on the right and pull the upper lever.")
    if (mIsAe && SavesMudokons() && mWorld.mBrewery && best.mFound && best.mSteps.size() > 1)
    {
        const auto valid = [&](const std::vector<s32>& steps)
        {
            Goap::State state = domain.mStart;
            for (s32 step : steps)
            {
                if (!Goap::Planner::Can(state, actions[step]))
                {
                    return false;
                }
                Goap::Planner::Do(state, actions[step]);
            }
            return state.HasAll(bestFacts);
        };
        for (std::size_t i = 0; i + 1 < best.mSteps.size(); i++)
        {
            const DomainStep& use = domain.mSteps[actions[best.mSteps[i]].mTag];
            const Entity* lever = use.mKind == StepKind::eUse ? mWorld.Find(use.mEntity) : nullptr;
            bool spawns = false;
            for (const Entity& e : lever && lever->mKind == EntityKind::eLever && lever->mSwitch > 1 ? mWorld.mEntities : NoneOf<Entity>())
            {
                spawns = spawns || (e.mKind == EntityKind::eSlig && !e.mGone && e.mSwitch == lever->mSwitch);
            }
            for (std::size_t j = best.mSteps.size(); spawns && j-- > i + 1;)
            {
                if (domain.mSteps[actions[best.mSteps[j]].mTag].mKind != StepKind::eFartBomb)
                {
                    continue;
                }
                std::vector<s32> moved = best.mSteps;
                std::rotate(moved.begin() + static_cast<std::ptrdiff_t>(i), moved.begin() + static_cast<std::ptrdiff_t>(i) + 1, moved.begin() + static_cast<std::ptrdiff_t>(j) + 1);
                if (valid(moved))
                {
                    if (actions[best.mSteps[0]].mName != mTaskAction)
                    {
                        Log(actions[best.mSteps[i]].mName + " after " + actions[best.mSteps[j]].mName + ": it has a Slig made");
                    }
                    best.mSteps = moved;
                    spawns = false;
                }
            }
        }
    }
    // (AE, saving them, in the brewery: at a Brew machine the plan farts from, a Brew left over goes on a Slig awake
    // that stands by where a drop lands, as the guide does: "fly your farts up the shaft on the left
    // to destroy all of the Sligs EXCEPT THE ONE ON LEVEL 3". Such a drop is one GoToTask won't take (the Slig turns to
    // the landing and shoots), and the drop may be inside a region, so no plan asks for that Slig dead. Zulag 9: the one
    // of level 5 at 537,980 under the ledge of 462..512,880, the way down the left tunnel after the executive offices,
    // when the machine is out of reach. Not one on the floor of a lever: the guide keeps level 3's for lever 5003.)
    if (mIsAe && SavesMudokons() && mWorld.mBrewery && mKnow && best.mFound && !best.mSteps.empty())
    {
        const NavGraph& nav = mKnow->mNav;
        std::string guardWhy;
        const auto guards = [&](const Entity& slig)
        {
            guardWhy.clear();
            const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
            const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
            const s32 cam = nav.CameraOf(sx, sy - 5);
            // (a lever that sets a switch: TLVs the world keeps no Entity kind for, as an enemy stopper, are left with
            // the default, eLever, and no switch. Zulag 9: "lever#3018", the stopper at 500..525,980, kept #3005.)
            for (const Entity& lever : mWorld.mEntities)
            {
                if (lever.mKind == EntityKind::eLever && lever.mSwitch > 1 && !lever.mGone && lever.mHalf == slig.mHalf && std::abs(lever.mY2 - sy) <= 30 && nav.CameraOf(lever.CentreX(), lever.mY2 - 5) == cam)
                {
                    guardWhy = " lever#" + std::to_string(lever.mId);
                    return false;
                }
            }
            for (const NavEdge& e : nav.Edges())
            {
                const NavNode& from = nav.Nodes()[e.mFrom];
                const NavNode& to = nav.Nodes()[e.mTo];
                if (std::abs(to.mY - sy) <= 60 && std::abs(to.mX - sx) <= 150 && guardWhy.size() < 300)
                {
                    guardWhy += std::string(" ") + EdgeKindName(e.mKind) + " " + std::to_string(from.mX) + "," + std::to_string(from.mY) + "->" + std::to_string(to.mX) + "," + std::to_string(to.mY) +
                                (to.mHidden ? " hidden" : "") + (to.mHiddenStill ? " still" : "") + (to.mHalf ? " half" : "");
                }
                if ((e.mKind != EdgeKind::eFall && e.mKind != EdgeKind::eHoistDown) || to.mY <= from.mY + 30 || to.mHidden || to.mHiddenStill || to.mHalf != slig.mHalf ||
                    std::abs(to.mY - sy) > 30 || std::abs(to.mX - sx) > 75)
                {
                    continue;
                }
                // (beside a shadow or not: one that stands there turns to the landing and shoots before he is in
                // it, and GoToTask keeps off it (LandsBySlig, and the Brewery's stand-turner rule). Zulag 9's level 5,
                // the shadow of the left tunnel by 512,980: "guards no drop" here, s22/brew/z9h66.)
                return true;
            }
            guardWhy = " at " + std::to_string(sx) + "," + std::to_string(sy) + (slig.mLive ? " live" : "") + (slig.mHalf ? " half" : "") + ":" + guardWhy;
            return false;
        };
        const Goap::Action& first = actions[best.mSteps[0]];
        std::string whyNot;
        bool added = true;
        for (s32 round = 0; added && round < 4; round++)
        {
            added = false;
            // (after the plan's last fart from a machine, or first where he can fart from one now)
            for (s32 at = static_cast<s32>(best.mSteps.size()); at >= 0 && !added; at--)
            {
                const std::string prev = at > 0 ? actions[best.mSteps[at - 1]].mName : std::string();
                const std::size_t brewAt = prev.find(" to ");
                if (at > 0 && (prev.rfind("Fly a fart from Brew#", 0) != 0 || brewAt == std::string::npos))
                {
                    continue;
                }
                const std::string prefix = at > 0 ? prev.substr(0, brewAt) + " to Slig#" : std::string("Fly a fart from Brew#");
                Goap::State state = domain.mStart;
                for (s32 j = 0; j < at; j++)
                {
                    Goap::Planner::Do(state, actions[best.mSteps[j]]);
                }
                for (std::size_t c = 0; c < actions.size() && !added; c++)
                {
                    const Goap::Action& cand = actions[c];
                    const DomainStep& step = domain.mSteps[cand.mTag];
                    const Entity* slig = mWorld.Find(step.mEntity);
                    if (step.mKind != StepKind::eFartBomb || cand.mName.rfind(prefix, 0) != 0 || cand.mName.find(" to Slig#") == std::string::npos || !slig ||
                        slig->mKind != EntityKind::eSlig || slig->mGone || slig->mSwitch > 1 || slig->mState == 1 || state.Has({Key::Mud(slig->mId), 2}))
                    {
                        continue;
                    }
                    const bool failedBefore = mFailedActions.count(cand.mName) != 0 && mFailedActions.at(cand.mName) >= 2;
                    const bool can = Goap::Planner::Can(state, cand);
                    const bool guarding = guards(*slig);
                    if (failedBefore || !can || !guarding)
                    {
                        if (first.mName != mTaskAction && whyNot.find(cand.mName) == std::string::npos)
                        {
                            whyNot += " " + cand.mName + (failedBefore ? " (failed)" : "") + (can ? "" : " (not then)") + (guarding ? "" : " (guards no drop" + guardWhy + ")");
                        }
                        continue;
                    }
                    // (and the rest of the plan still done, with the machine's next Brew for each of its own)
                    Goap::State then = state;
                    Goap::Planner::Do(then, cand);
                    std::vector<s32> rest(best.mSteps.begin() + at, best.mSteps.end());
                    bool ok = true;
                    for (std::size_t j = 0; j < rest.size() && ok; j++)
                    {
                        if (!Goap::Planner::Can(then, actions[rest[j]]))
                        {
                            ok = false;
                            for (std::size_t k = 0; k < actions.size() && !ok; k++)
                            {
                                if (actions[k].mName == actions[rest[j]].mName && Goap::Planner::Can(then, actions[k]))
                                {
                                    rest[j] = static_cast<s32>(k);
                                    ok = true;
                                }
                            }
                        }
                        if (ok)
                        {
                            Goap::Planner::Do(then, actions[rest[j]]);
                        }
                    }
                    if (!ok || !then.HasAll(bestFacts))
                    {
                        if (first.mName != mTaskAction)
                        {
                            whyNot += " " + cand.mName + (ok ? " (goal not kept)" : " (rest of the plan not done)");
                        }
                        continue;
                    }
                    best.mSteps.resize(static_cast<std::size_t>(at));
                    best.mSteps.push_back(static_cast<s32>(c));
                    best.mSteps.insert(best.mSteps.end(), rest.begin(), rest.end());
                    added = true;
                    if (first.mName != mTaskAction)
                    {
                        Log("a Brew left at the machine for " + cand.mName + ": it stands by a drop GoToTask won't take");
                    }
                }
            }
        }
        if (!whyNot.empty())
        {
            Log("no Brew left over for:" + whyNot);
        }
    }
    mKeptPlan.clear();
    mPlanLiftStops.clear();
    for (s32 stepIdx : best.mSteps)
    {
        mPlanText += (mPlanText.empty() ? "" : ", ") + actions[stepIdx].mName;
        mKeptPlan.push_back(actions[stepIdx].mName);
    }
    mPlanLiftStops = PlanLiftStops(best.mSteps, actions, domain, mKnow ? &mKnow->mNav : nullptr, mIsAe, SavesMudokons());
    // Where the next two things to do are (the crossings on the way to them don't count)
    mPlanNodes.clear();
    mPlanEntity = 0;
    mPlanThing.clear();
    for (s32 stepIdx : best.mSteps)
    {
        const DomainStep& planStep = domain.mSteps[actions[stepIdx].mTag];
        if (planStep.mKind == StepKind::eCross || planStep.mKind == StepKind::eLogic)
        {
            continue;
        }
        if (planStep.mKind == StepKind::eExit && planStep.mEdge >= 0 && planStep.mEdge < static_cast<s32>(mKnow->mNav.Exits().size()))
        {
            mPlanNodes.push_back(mKnow->mNav.Exits()[planStep.mEdge].mNode);
        }
        else if (const Entity* target = mWorld.Find(planStep.mEntity))
        {
            if (mPlanNodes.empty() && (planStep.mKind == StepKind::eUse || planStep.mKind == StepKind::eTimedDoor))
            {
                mPlanEntity = target->mId;
            }
            if (mPlanNodes.empty())
            {
                mPlanThing = actions[stepIdx].mName;
            }
            mPlanNodes.push_back(Domain::UseNode(mKnow->mNav, *target, nullptr));
        }
        else
        {
            mPlanNodes.push_back(-1);
        }
        if (mPlanNodes.size() >= 2)
        {
            break;
        }
    }
    mStockGoal = bestGoalId.Is(GoalKind::eStockUp);
    const Goap::Action& first = actions[best.mSteps[0]];
    // (AE, saving them: whether giving this plan's goal up would leave something to do, MayGiveUp: another goal has a plan, or
    // leaving does)
    if (mIsAe && SavesMudokons())
    {
        mOthersHavePlans = plansFound >= 2 || Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, actions).mFound;
        // (and, for an action Abe has died doing, whether the goal still has a plan without it: its deaths give it up only then)
        mAltFor.clear();
        if (mDiedDoing.count(first.mName) != 0)
        {
            mAltHas = PlanWithout(domain.mStart, bestFacts, actions, static_cast<std::size_t>(best.mSteps[0]));
            mAltFor = first.mName;
        }
    }
    // (AE, saving them: a flying Slig lost with its spawner off, and the plan made after it has Mudokons less to save than the plan
    // before: nothing of his sets the spawner on again, so the loss is taken back, not accepted. Zulag 2's #2005: both flying Sligs
    // gone, the five Mudokons of the path "can't be had from here" and the path left, nec/f_m11)
    if (mFlierLossAt != 0)
    {
        const s32 used = mLossRewinds[LossRewindKey(SavesMudokons(), mAbe.mLevel, mAbe.mPath, mFlierLossAction)];
        const u32 lossAt = mFlierLossAt;
        mFlierLossAt = 0;
        if (SavesMudokons() && LossCostsMudokons(mFlierLossMisses, mSaveMisses, used, 8))
        {
            const std::string keep = mTaskAction;
            mTaskAction = mFlierLossAction;
            WantLossRewind(lossAt, mFlierLossTaskBegan);
            mTaskAction = keep;
            Log("the flying Slig's loss costs " + std::to_string(mSaveMisses - mFlierLossMisses) + " Mudokons: rewound");
        }
    }
    if (first.mName != mTaskAction)
    {
        Log("goal " + bestGoal + " plan=[" + mPlanText + "]" + (misses.empty() ? "" : " (no plan for: " + misses + ")"));
        if (bestGoal != mGoalBegun)
        {
            mGoalBegun = bestGoal;
            mGoalBegunFrame = mAbe.mFrame;
            mGoalBegunScreen = ScreenKey();
        }
        // (AE, saving them: a Mudokon goal set out on kGoalStartsMax times with not one Mudokon saved meanwhile is given
        // up on in this path, and the next is gone for: it does not come of what is done for it. The Mines' path 5: "Save
        // Mudokon#9000" set out on 943 times in 790,000 frames, each time cut off by the Slig at 3137 the alarm woke, and
        // the run never left the path. Fewer once one is given up there: the next is likely held up by the same.)
        // (FeeCo: nor once all that is left of it is the Mudokon's own rescue, he there: given up on as he led it, its death
        // was not gone back for. FeeCo's path 10, the blind #2008 "set out on 23 times", given up at 1987,880 by its portal,
        // led all the same, and it died, "a Mudokon given up on died (killed 1)", nec/smg35.)
        // (AO, saving them: two goals whose plans undo each other, set out on by turns from the same two cells with nothing changed:
        // put in order, the Save goal of the two held back until something has changed (the other done), and given up on in this
        // path if they come to it again after that. RuptureFarms' path 15 on seed 2: "Save Mudokon#18001" from 6634,791 (the fall
        // to 1174, where it has no plan) and "Stock up on grenades" from 6684,1174 (the hoist back up), 13,865 times each, a27s2.)
        if (!mIsAe && SavesMudokons())
        {
            const s32 here = mAbe.mLevel * 1000 + mAbe.mPath;
            const u64 seen = PathEntrySeen();
            if (here != mGoalStartLogPath)
            {
                mGoalStartLog.clear();
                mGoalsHeld.clear();
                mGoalStartLogPath = here;
            }
            if (!mGoalsHeld.empty() && seen != mGoalsHeldSeen)
            {
                Log("something has changed: the " + std::to_string(mGoalsHeld.size()) + " goals held back are gone for again");
                mGoalsHeld.clear();
            }
            GoalStart start;
            start.mGoal = bestGoal;
            start.mId = bestGoalId;
            start.mNode = AbeNode();
            start.mSeen = seen;
            mGoalStartLog.push_back(start);
            if (mGoalStartLog.size() > 8)
            {
                mGoalStartLog.erase(mGoalStartLog.begin());
            }
            if (GoalsPingPong(mGoalStartLog))
            {
                const std::string other = mGoalStartLog[mGoalStartLog.size() - 2].mGoal;
                const std::string hold = GoalToHold(other, mGoalStartLog[mGoalStartLog.size() - 2].mId, bestGoal, bestGoalId);
                const std::string& sooner = hold == other ? bestGoal : other;
                if (hold.empty())
                {
                    Log(other + " and " + bestGoal + " undo each other with nothing changed, and neither is a Mudokon's to hold back");
                }
                else if (!mGoalsOrdered.insert({here, hold}).second)
                {
                    Log("giving up on " + hold + ": it and " + sooner + " undo each other again, with nothing changed");
                    mGoalsGivenUp.insert({here, hold});
                }
                else
                {
                    Log(hold + " and " + sooner + " undo each other with nothing changed: " + sooner + " first, the other held back until it is done");
                    mGoalsHeld.insert({here, hold});
                    mGoalsHeldSeen = seen;
                }
                mGoalStartLog.clear();
            }
        }
        const bool ownRescue = mWorld.mFeeco && best.mSteps.size() == 1 && first.mName.rfind("Rescue Mudokon#" + bestGoal.substr(13) + " ", 0) == 0;
        if (mIsAe && SavesMudokons() && bestGoalId.Is(GoalKind::eSaveMud) && !ownRescue)
        {
            if (mWorld.mRescued != mGoalStartsRescued)
            {
                mGoalStartsRescued = mWorld.mRescued;
                mGoalStarts.clear();
            }
            const s32 here = mAbe.mLevel * 1000 + mAbe.mPath;
            bool givenUpHere = false;
            for (const auto& g : mGoalsGivenUp)
            {
                givenUpHere = givenUpHere || g.first == here;
            }
            const s32 starts = ++mGoalStarts[{here, bestGoal}];
            // (nor one whose first step has failed three times over with no Mudokon saved since: Bonewerkz' path 7, Secret 22,
            // "Cross teleport 62,360->212,460" refused (the walk to it banned) from 862,1141 every 1,200 frames, the way out
            // and the goal by turns for good)
            const auto firstFails = mFailedTotal.find(first.mName);
            const bool firstFailing = firstFails != mFailedTotal.end() && firstFails->second >= 3 && starts >= 3;
            if ((firstFailing || starts >= (givenUpHere ? kGoalStartsMax / 2 : kGoalStartsMax)) && !MayGiveUp(mOthersHavePlans ? 1 : 0, false))
            {
                // (AE, saving them: with nothing else to do it is kept at, the count started again, and said now and then)
                if (starts % 10 == 0)
                {
                    Log("not giving up on " + bestGoal + ": set out on " + std::to_string(starts) + " times, but no other goal and no way out has a plan");
                }
            }
            else if (firstFailing || starts >= (givenUpHere ? kGoalStartsMax / 2 : kGoalStartsMax))
            {
                Log("giving up on " + bestGoal + ": set out on " + std::to_string(starts) + " times with no Mudokon saved meanwhile");
                mGoalsGivenUp.insert({here, bestGoal});
                mGoalStarts.erase({here, bestGoal});
            }
        }
    }
    // In a Glukkon, and the next thing is Abe's to do: waited for until he is himself again (the Glukkon's last
    // errand may be the end of it: General Dripik, taken off after the last voice lock), then chanted out of
    {
        bool inGlukkon = false;
        for (const GlukkonAt& g : mWorld.mGlukkons)
        {
            inGlukkon = inGlukkon || g.mPossessed;
        }
        const StepKind kind = domain.mSteps[first.mTag].mKind;
        // (in a Glukkon, or just out of one: not chanting for anything else. The Scrab vault's path 2: begun as he
        // chanted, the leading off of its Fleeches was put off twelve times and then had no way.)
        // (a wall that is to get a Slig the Glukkon has by it is the Glukkon's to see to as well: "Kill 'em", ZapWaitTask)
        if (mIsAe && mAbe.mMotion == 112 && (inGlukkon || mInGlukkon) && kind != StepKind::eVoiceLock && kind != StepKind::eSligLever && !(kind == StepKind::eZapWait && inGlukkon) && mGlukkonWaits < 120)
        {
            mGlukkonWaits++;
            mTask.reset();
            mTaskAction.clear();
            // (let go of on purpose: no loss of it)
            // (what it was in is done with: taken off by the game after its last errand, or chanted out of. No loss.)
            mGlukkonLetGo = true;
            mPilot.Start(Prim::Wait(10, inGlukkon && mGlukkonWaits > 40 ? static_cast<u32>(Btn::eChant) : 0u), mAbe);
            mPilotActive = true;
            mPilotForTask = false;
            return true;
        }
        mGlukkonWaits = mAbe.mMotion == 112 ? mGlukkonWaits : 0;
    }
    // (the task before it gone first: what it held the route to is let go of before the next is looked for)
    mReflex.reset();
    mTask.reset();
    // (AE, saving them: in a secret gone into past a Scrab, its Mudokons called and led, and the Fleeches drawn off its
    // way out, before the plan's step: SecretMudsStep)
    if (std::unique_ptr<Task> secret = SecretMudsStep())
    {
        mTask = std::move(secret);
        return true;
    }
    mTask = MakeTask(domain, first);
    // Crossings on foot that follow one another the same way along a floor are gone in one go, not a stop
    // at each
    if (mTask && domain.mSteps[first.mTag].mKind == StepKind::eCross && mKnow->mNav.Edges()[domain.mSteps[first.mTag].mEdge].mKind == EdgeKind::eWalk)
    {
        const NavGraph& nav = mKnow->mNav;
        const NavEdge& firstEdge = nav.Edges()[domain.mSteps[first.mTag].mEdge];
        s32 to = firstEdge.mTo;
        for (std::size_t i = 1; i < best.mSteps.size(); i++)
        {
            const DomainStep& next = domain.mSteps[actions[best.mSteps[i]].mTag];
            if (next.mKind == StepKind::eLogic)
            {
                // (what the game does by itself)
                continue;
            }
            if (next.mKind != StepKind::eCross)
            {
                break;
            }
            const NavEdge& e = nav.Edges()[next.mEdge];
            // (in AO a walk goes on from one screen's floor to the next's over the gap between cameras, and the
            // first cell past the gap is no place to stop: a step back from it is a step back over the gap.
            // Rupture Farms' path 15, to and fro between 7783 and 8437 for a thousand frames.)
            // (nor on past one that ends on a lift's platform: the ride is between. Zulag 3's path 7, onto the lift at
            // 440,1274 and off it at 390,694: gone for in one, the ride was kept off and there was no way.)
            if (e.mKind != EdgeKind::eWalk || e.mLeft != firstEdge.mLeft || (mIsAe && nav.Nodes()[e.mTo].mLine != nav.Nodes()[firstEdge.mTo].mLine) || nav.Nodes()[to].mLiftStop >= 0)
            {
                break;
            }
            to = e.mTo;
        }
        if (to != firstEdge.mTo)
        {
            // (and past the drills at work it would end under, as MakeTask has it)
            to = PastRunningDrills(to, nav.Nodes()[firstEdge.mFrom].mX);
            to = PastScreenGap(to, true);
            mTask = std::make_unique<GoToTask>(first.mName, [to](s32 node)
                                               { return node == to; });
        }
    }
    // And with a crowd after him (three Fleeches or more, or Paramites on the hunt) every crossing that follows is
    // gone in the same go, whatever kind: a stop to think at the end of each is where they have him (the Mudomo
    // trial: 120 frames lost that way over its first three screens)
    const Goap::Action* doing = &first;
    // (not a crossing that is timed against a Scrab, nor with one loose: those are waited at)
    bool scrabs = false;
    for (const ScrabAt& scrab : mWorld.mScrabs)
    {
        scrabs = scrabs || !scrab.mPossessed;
    }
    mUnseenMerged = false;
    if (mTask && domain.mSteps[first.mTag].mKind == StepKind::eCross && domain.mSteps[first.mTag].mOther == 0 && !scrabs)
    {
        s32 fleeches = 0;
        bool hunted = false;
        for (const RockAt& f : mWorld.mFleechesAwake)
        {
            fleeches += f.mChasing && f.mHalf == mAbe.mHalfScale && std::abs(f.mX - mAbe.mX) < 600 && std::abs(f.mY - mAbe.mY) < 250 && !Domain::ParamiteWall(mKnow->mNav, f.mX, mAbe.mX, mAbe.mY, mAbe.mHalfScale) ? 1 : 0;
        }
        for (const ParamiteAt& p : mWorld.mParamites)
        {
            hunted = hunted || (!p.mPossessed && p.mBrain == 2 && p.mHalf == mAbe.mHalfScale);
        }
        // (AE, saving them all: and a run of crossings that want him unseen, with the power held or on: all of them in the
        // one go, with no stop to think at the end of each. The power of a tomb's lock is short: FeeCo's path 3, the lock
        // of 1087,1880 gives 95 frames and the 140 of the fade; chanted for at 1912,1940 (off the orb's screen), walked to
        // the edge, stopped, walked off, stopped, and there were 143 left at 1787,2020 for the run under the Sligs to the
        // electric wall at 912: too few, back to the lock, for good. The walkthrough's "chant to become invisible and
        // start running left. Quickly roll under ...")
        const auto wantsUnseen = [](const Goap::Action& a)
        {
            return std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) != a.mPre.end();
        };
        const bool unseenRun = SavesMudokons() && mIsAe && (mWorld.mInvisible || mWorld.mInvisCharge) && wantsUnseen(first);
        if (fleeches >= 3 || hunted || RecentlyChased() || unseenRun)
        {
            const NavGraph& nav = mKnow->mNav;
            s32 to = nav.Edges()[domain.mSteps[first.mTag].mEdge].mTo;
            s32 merged = 0;
            bool outOfSight = false;
            for (std::size_t i = 1; i < best.mSteps.size(); i++)
            {
                const DomainStep& next = domain.mSteps[actions[best.mSteps[i]].mTag];
                if (next.mKind == StepKind::eLogic)
                {
                    continue;
                }
                // (that run: crossings on foot that want him unseen, and the one on foot after them that takes him out of
                // sight, on up off the floor as the power fades: FeeCo's path 3, out of the roll under the fence at 887,2020
                // the hoist up at 837 to the ledge of 1960, the walkthrough's "jump up the small platforms as your
                // invisibility fades". Stopped to think at 837 with the power gone, the Slig of 1037 shot him there.)
                if (unseenRun && !(fleeches >= 3 || hunted || RecentlyChased()))
                {
                    if (next.mKind != StepKind::eCross || next.mOther != 0 || outOfSight)
                    {
                        break;
                    }
                    outOfSight = !wantsUnseen(actions[best.mSteps[i]]);
                }
                // (a thing to use or the way out at the end of them: that step itself, which goes there by the
                // same way and does not stop where the last crossing ends)
                if ((next.mKind == StepKind::eUse || next.mKind == StepKind::eExit) && doing == &first)
                {
                    doing = &actions[best.mSteps[i]];
                    break;
                }
                if (next.mKind != StepKind::eCross || next.mOther != 0)
                {
                    break;
                }
                // (AE, saving them all: not on into a crossing that wants him unseen: that one is a step of its own, to be
                // thought about with the power as it is by then. The Mudomo vault's path 12: from the Fleeches of 1500
                // straight on to the way out, past the lock of 612,1160 that gives the power again, the power used on
                // the Fleeches ran out before the cornered Paramites above)
                const std::vector<Goap::Fact>& nextPre = actions[best.mSteps[i]].mPre;
                if (SavesMudokons() && mIsAe && !unseenRun && std::find(nextPre.begin(), nextPre.end(), Goap::Fact{Key::kInvisNow, 1}) != nextPre.end())
                {
                    break;
                }
                to = nav.Edges()[next.mEdge].mTo;
                merged++;
            }
            if (doing != &first)
            {
                Log("a crowd after him: straight on to " + doing->mName);
                mTask = MakeTask(domain, *doing);
            }
            else if (merged > 0)
            {
                mUnseenMerged = unseenRun;
                to = PastRunningDrills(to, nav.Nodes()[nav.Edges()[domain.mSteps[first.mTag].mEdge].mFrom].mX);
                Log("a crowd after him: the next " + std::to_string(merged + 1) + " crossings in one go, to " + std::to_string(nav.Nodes()[to].mX) + "," + std::to_string(nav.Nodes()[to].mY));
                to = PastScreenGap(to, true);
                mTask = std::make_unique<GoToTask>(first.mName, [to](s32 node)
                                                   { return node == to; });
            }
        }
    }
    // Crossings that only take him to where wheels are worked together from: straight on to that. Its task goes
    // to the Mudokons wherever they are and leads them there by the same way, so the crossings first are a walk
    // there and back. (The final Zulag: from the last UXB at 1637,980, beside the Mudokon at 1562, over the drill
    // to the wheel at 1812 and back for him, under it a third time with him; and through the gate of 1212,1500
    // and back to the two at 1262 and 1287.)
    // (on foot along and between floors only: what a door, well, lift, teleporter or bird portal takes him through
    // is a crossing of its own. Necrum after the trials: the bird portal at 2337,980 out to the sick Mudokons at
    // 4037,1240, left to the task that leads them, was walked at for 50000 frames.)
    const auto onFoot = [&](const DomainStep& st)
    {
        if (st.mKind != StepKind::eCross || st.mOther != 0 || st.mEdge < 0)
        {
            return false;
        }
        const EdgeKind kind = mKnow->mNav.Edges()[st.mEdge].mKind;
        return kind == EdgeKind::eWalk || kind == EdgeKind::eRoll || kind == EdgeKind::eHop || kind == EdgeKind::eRunJump || kind == EdgeKind::eFall || kind == EdgeKind::eHoistUp || kind == EdgeKind::eHoistDown;
    };
    // (and only where they are walked back: the way from where they end to each Mudokon goes by where they
    // begin. Zulag 14: the drop at 487,1400 down to the wheels of 1500, with the two Mudokons at 912 on the
    // floor of 1400, which the Glukkon's Slig clears; gone straight at, along it past the two Sligs there.)
    const auto walkedBack = [&](s32 lastEdge, const Goap::Action& together)
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 start = nav.Edges()[domain.mSteps[first.mTag].mEdge].mFrom;
        const NavGraph::EdgeCost plain = [](const NavEdge& e) -> s32
        {
            return e.mCost;
        };
        for (const Goap::Fact& pre : together.mPre)
        {
            for (const Entity& mud : pre.mKey >= Key::Mud(0) && pre.mKey < Key::Mud(1000000) ? mWorld.mEntities : NoneOf<Entity>())
            {
                const s32 at = mud.mId == pre.mKey - Key::Mud(0) ? nav.NodeAt(mud.mLive ? mud.mLiveX : mud.CentreX(), mud.mLive ? mud.mLiveY : mud.mY2, mud.mHalf) : -1;
                std::vector<s32> way;
                if (at < 0)
                {
                    continue;
                }
                if (!nav.FindPath(nav.Edges()[lastEdge].mTo, at, plain, way) || std::none_of(way.begin(), way.end(), [&](s32 e)
                                                                                               { return nav.Edges()[e].mTo == start; }))
                {
                    return false;
                }
            }
        }
        return true;
    };
    if (mTask && doing == &first && onFoot(domain.mSteps[first.mTag]))
    {
        s32 lastEdge = domain.mSteps[first.mTag].mEdge;
        for (std::size_t i = 1; i < best.mSteps.size(); i++)
        {
            const DomainStep& next = domain.mSteps[actions[best.mSteps[i]].mTag];
            if (next.mKind == StepKind::eLogic || onFoot(next))
            {
                lastEdge = onFoot(next) ? next.mEdge : lastEdge;
                continue;
            }
            if (next.mKind == StepKind::eTogether && walkedBack(lastEdge, actions[best.mSteps[i]]))
            {
                doing = &actions[best.mSteps[i]];
                Log("the crossings are on the way to the wheels: straight on to " + doing->mName);
                mTask = MakeTask(domain, *doing);
            }
            break;
        }
    }
    // (AO: walks that lead to a walk into a zone that lets out a Slig to take over: straight on to that, so that it is taken
    // over however soon on the way he sets the zone off. The Rupture Farms return's path 2: the walk to 3437,233 stopped at
    // 3459, in the zone of 200 from 3448, which let Slig#5006 out with the step that was to take it over not begun; it came
    // under him, and he was shot on the drop to the floor of 333 eleven times.)
    if (mTask && doing == &first && !mIsAe)
    {
        const s32 zone = ZoneTakeOverAfterWalks(best, actions, domain, mKnow->mNav);
        if (zone >= 0)
        {
            doing = &actions[static_cast<std::size_t>(zone)];
            Log("the walks lead into a zone that lets out a Slig to take over: straight on to " + doing->mName);
            mTask = MakeTask(domain, *doing);
        }
    }
    mTaskAction = doing->mName;
    mTaskTakeOver = !mIsAe && SavesMudokons() ? TakeOverKey(domain, *doing) : 0;
    mGoalStandFrames = 0;
    mSaveMissesAtTaskStart = mSaveMisses;
    mTaskBeganAt = static_cast<u32>(mAbe.mFrame);
    mTaskOptional = domain.mSteps[doing->mTag].mKind == StepKind::eRescue || domain.mSteps[doing->mTag].mKind == StepKind::eKill || domain.mSteps[doing->mTag].mKind == StepKind::eSickGather ||
                    domain.mSteps[doing->mTag].mKind == StepKind::eSickGroup || domain.mSteps[doing->mTag].mKind == StepKind::eTrapGather || domain.mSteps[doing->mTag].mKind == StepKind::eMudAside ||
                    domain.mSteps[doing->mTag].mKind == StepKind::eZapPulse || domain.mSteps[doing->mTag].mKind == StepKind::eBlindLedge;
    if (!mTask)
    {
        // A switch that follows from others: it takes the game a moment
        if (++mLogicWaits > 40)
        {
            mFailedActions[first.mName] = 2;
            mLogicWaits = 0;
        }
        // (where the step after it is, if that is the way out: a door a slapped lock opens is waited for at the
        // door, got to quietly. Where he slapped it is where what guards it finds him.)
        s32 waitAt = -1;
        for (std::size_t i = 1; i < best.mSteps.size() && waitAt < 0; i++)
        {
            const DomainStep& next = domain.mSteps[actions[best.mSteps[i]].mTag];
            if (next.mKind == StepKind::eLogic)
            {
                continue;
            }
            if (next.mKind == StepKind::eExit && next.mEdge >= 0 && next.mEdge < static_cast<s32>(mKnow->mNav.Exits().size()))
            {
                waitAt = mKnow->mNav.Exits()[next.mEdge].mNode;
            }
            break;
        }
        if (waitAt >= 0 && waitAt != abeNode && !mWorld.mFleechesAwake.empty())
        {
            std::unique_ptr<GoToTask> go = std::make_unique<GoToTask>("wait for " + first.mName + " at the way out", [waitAt](s32 node)
                                                                      { return node == waitAt; });
            go->SetQuiet(true);
            mTask = std::move(go);
            return true;
        }
        mTask = std::make_unique<GoToTask>("wait for " + first.mName, [](s32)
                                           { return true; });
        mPilot.Start(Prim::Wait(15), mAbe);
        mPilotActive = true;
        mPilotForTask = true;
        return true;
    }
    mLogicWaits = 0;
    return true;
}

} // namespace Bot
