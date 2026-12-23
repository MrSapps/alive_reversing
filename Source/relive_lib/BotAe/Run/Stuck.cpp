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
#include "../Moves/GoTo.hpp"
#include "BotHelpers.hpp"
#include "../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

void Bot::CheckEffects()
{
    if (!mAbe.mValid || mState != BotState::eRunning)
    {
        return;
    }
    std::vector<Expect> failed;
    std::vector<Expect> met;
    const Task* by = mPilotActive && mPilotForTask ? (mReflex ? mReflex.get() : mTask.get()) : nullptr;
    mEffects.Frame(mIsAe, mAbe, mWorld, mBits, failed, reinterpret_cast<std::uintptr_t>(by), &met);
    const std::uintptr_t current = reinterpret_cast<std::uintptr_t>(mReflex ? mReflex.get() : mTask.get());
    // (gone back past it, that press never happened; its task over, there is nothing to fail)
    if (mEffectFailed && (mAbe.mFrame < mEffectFail.mHeld || mEffectFail.mBy != current))
    {
        mEffectFailed = false;
    }
    if (mEffectMissBy != current || (mEffectMisses > 0 && mAbe.mFrame < mEffectFail.mHeld))
    {
        mEffectMisses = 0;
        mEffectMissBy = current;
    }
    for (const Expect& e : met)
    {
        if (e.mBy == current)
        {
            mEffectMisses = 0;
        }
    }
    for (const Expect& e : failed)
    {
        if (e.mBy != 0 && e.mBy == current)
        {
            mEffectFail = e;
            mEffectFailed = ++mEffectMisses >= kEffectMisses;
        }
        const u32 lastLog = mLastLogFrame;
        const u32 lastReal = mLastRealLog;
        const bool quiet = mQuietLogging;
        mQuietLogging = true;
        Log(std::string("effect failed: ") + EffectName(e.mKind) + ": " + e.Text() + (mTask ? ", task " + mTask->Name() : "") + (mReflex ? ", reflex " + mReflex->Name() : ""));
        mQuietLogging = quiet;
        mLastLogFrame = lastLog;
        mLastRealLog = lastReal;
    }
}

bool Bot::TakeEffectFailure(const Task* t, TaskStep& out)
{
    if (!mEffectFailed || !t || mEffectFail.mBy != reinterpret_cast<std::uintptr_t>(t))
    {
        return false;
    }
    mEffectFailed = false;
    mEffectMisses = 0;
    out = TaskStep::Failed(std::string("the game did not act on the keys ") + std::to_string(kEffectMisses) + " times running, the last: " + mEffectFail.Text(), FailWhy::eNoEffect);
    return true;
}

void Bot::GiveUpMudokon(u32 id, const std::string& why)
{
    if (mGoalsGivenUp.insert({mAbe.mLevel * 1000 + mAbe.mPath, "Save Mudokon#" + std::to_string(id)}).second)
    {
        Log("giving up on Save Mudokon#" + std::to_string(id) + ": " + why);
    }
}

bool Bot::TryLadderHelps(bool saves, bool hasTask, StuckWhy why)
{
    // (saving them: with no task and no plan, other timings change nothing, it is stuck at once)
    return !(saves && !hasTask && why == StuckWhy::eNoPlan);
}

void Bot::Stuck(StuckWhy kind, const std::string& why)
{
    // Looking ahead, nothing left to do is a try that failed, like one he was hurt in: what led here is taken
    // back and done another way, for as long as there is one
    if (mAuto && LookNow() && !mCheckpoints.empty() && mState == BotState::eRunning && TryLadderHelps(SavesMudokons(), mTask != nullptr, kind))
    {
        Log("this try ends with nothing to do: " + why);
        mTryWhy = "nothing to do";
        mTryFailed = true;
        mPilotActive = false;
        mBits = 0;
        return;
    }
    // Not looking ahead, with saves of this path to go back past: what led here is done again from further back,
    // a few times in a path. The deaths that brought him to the newest save may have left what it needs gone (the
    // Barracks' path 7: put back after the Slig lock had let him by, its door shut on a clock and the Slig that
    // opened it gone, there was no plan.)
    const s32 key = mAbe.mLevel * 1000 + mAbe.mPath;
    // (twelve: from the third on each is from the first save of the path, a try of it all over again)
    if (mAuto && mState == BotState::eRunning && mCheckpoints.size() >= 2 && mStuckRewinds[key] < 12)
    {
        // (AE, saving them: stuck a second time where he was stuck before, the ways ruled out there then are kept ruled out
        // for good, as deadly ones are (mDeadlyEdges): it is a pocket that has no way on, and gone into again it is the
        // end. Fewer Mudokons, not the end of the run. The Barracks' Block 2: down into 2212..2337,1760 from the floor of
        // 1660, and west only by a roll that wakes the Slig asleep at 2012 under the mine; 12 times, then STUCK.)
        // (and the ways into that pocket from outside it, where it is what he can get to from there with those ruled out:
        // not gone into again. Block 2's pocket of 2212..2687,1760 has no way out but the roll west, and Secret 19's
        // well back down into it; kept out of it, its Mudokons are left.)
        if (mIsAe && SavesMudokons() && mKnow && ++mStuckSpots[{key, mAbe.mX / 25, mAbe.mY / 25}] >= 2 && !mKnow->mBannedEdges.empty())
        {
            std::set<s32>& kept = mDeadlyEdges[{mAbe.mLevel, mAbe.mPath}];
            const std::size_t had = kept.size();
            kept.insert(mKnow->mBannedEdges.begin(), mKnow->mBannedEdges.end());
            mKnow->mBannedEdges.insert(kept.begin(), kept.end());
            const NavGraph& nav = mKnow->mNav;
            const s32 at = AbeNode();
            // (the ways the planner takes, as it takes them: the bans, the switches as they are, the Sligs that watch)
            const NavGraph::EdgeCost cost = EdgeCostFn(false, false, false);
            std::size_t ins = 0;
            if (at >= 0)
            {
                std::vector<bool> in(nav.Nodes().size(), false);
                std::vector<s32> todo{at};
                in[static_cast<std::size_t>(at)] = true;
                while (!todo.empty())
                {
                    const NavNode& n = nav.Nodes()[static_cast<std::size_t>(todo.back())];
                    todo.pop_back();
                    for (s32 k = 0; k < n.mEdgeCount; k++)
                    {
                        const s32 ei = n.mFirstEdge + k;
                        const s32 to = nav.Edges()[static_cast<std::size_t>(ei)].mTo;
                        // (as the planner has them: taken for ways out, the floor of 3437,1400 by Secret 19 was in the
                        // pocket, and the way from it down into the pocket was left)
                        if (kept.count(ei) == 0 && cost(nav.Edges()[static_cast<std::size_t>(ei)]) >= 0 && to >= 0 && !in[static_cast<std::size_t>(to)])
                        {
                            in[static_cast<std::size_t>(to)] = true;
                            todo.push_back(to);
                        }
                    }
                }
                // (only a pocket the bans make: one of them a way out of it, and it a small part of the path. Not where
                // the way out is only shut for now: full run sbk38, stuck at 1012,1380 in Block 2 with nothing of its own
                // ruled out, the 39 ways into what he could get to were kept out, and from the path's door there was
                // nowhere to go, STUCK.)
                bool made = false;
                std::size_t size = 0;
                for (std::size_t ei = 0; ei < nav.Edges().size(); ei++)
                {
                    const NavEdge& e = nav.Edges()[ei];
                    made = made || (e.mFrom >= 0 && e.mTo >= 0 && in[static_cast<std::size_t>(e.mFrom)] && !in[static_cast<std::size_t>(e.mTo)] && mKnow->mBannedEdges.count(static_cast<s32>(ei)) != 0);
                }
                for (const bool b : in)
                {
                    size += b ? 1 : 0;
                }
                if (!made || size * 3 > nav.Nodes().size())
                {
                    Log("  (what he can get to from there, " + std::to_string(size) + " of " + std::to_string(nav.Nodes().size()) + " cells, is not a pocket the bans make)");
                    std::fill(in.begin(), in.end(), false);
                    // (then the floor he stands on, along it on foot, if it is a small one: the ways onto it are kept out.
                    // Block 2's ledge of 1012,1380, its fall and hop off under flying mines that left no time: back to the
                    // path's door and out to it again, twelve times, STUCK.)
                    std::vector<s32> floor{at};
                    in[static_cast<std::size_t>(at)] = true;
                    for (std::size_t q = 0; q < floor.size(); q++)
                    {
                        const NavNode& n = nav.Nodes()[static_cast<std::size_t>(floor[q])];
                        for (s32 k = 0; k < n.mEdgeCount; k++)
                        {
                            const NavEdge& e = nav.Edges()[static_cast<std::size_t>(n.mFirstEdge + k)];
                            if ((e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll) && e.mTo >= 0 && !in[static_cast<std::size_t>(e.mTo)])
                            {
                                in[static_cast<std::size_t>(e.mTo)] = true;
                                floor.push_back(e.mTo);
                            }
                        }
                    }
                    if (floor.size() * 10 > nav.Nodes().size())
                    {
                        Log("  (nor is his floor, " + std::to_string(floor.size()) + " cells: the ways into it are left)");
                        std::fill(in.begin(), in.end(), false);
                    }
                    else
                    {
                        Log("  (his floor, " + std::to_string(floor.size()) + " cells, is kept out of instead)");
                    }
                }
                for (std::size_t ei = 0; ei < nav.Edges().size(); ei++)
                {
                    const NavEdge& e = nav.Edges()[ei];
                    if (e.mFrom >= 0 && e.mTo >= 0 && !in[static_cast<std::size_t>(e.mFrom)] && in[static_cast<std::size_t>(e.mTo)] && kept.insert(static_cast<s32>(ei)).second)
                    {
                        ins++;
                        Log("  the way " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + " -> " + std::to_string(nav.Nodes()[e.mTo].mX) + "," +
                            std::to_string(nav.Nodes()[e.mTo].mY) + " into it kept ruled out");
                    }
                }
            }
            Log("stuck at " + std::to_string(mAbe.mX) + "," + std::to_string(mAbe.mY) + " again: its " + std::to_string(kept.size() - had - ins) + " ways ruled out are kept ruled out, and the " +
                std::to_string(ins) + " ways into it");
            mKnow->mBannedEdges.insert(kept.begin(), kept.end());
        }
        mStuckRewinds[key]++;
        mStuckRewind = why;
        mStuckRewindKind = kind;
        mPilotActive = false;
        mBits = 0;
        return;
    }
    StuckNow(why);
}

void Bot::StuckNow(const std::string& why)
{
    mState = BotState::eStuck;
    mWhy = why;
    mReflex.reset();
    mTask.reset();
    Log("STUCK: " + why);
}

bool Bot::Resting()
{
    if (!mIsAe || mAbe.mHealthFp >= 0x10000)
    {
        mRestFrames = 0;
        return false;
    }
    const s32 at = AbeNode();
    if (mAbe.mHealthFp <= 0 || !mAbe.Settled() || !mAbe.mOnGround || mWorld.mInvisible || mRestFrames > 400 || !mKnow || at < 0)
    {
        return false;
    }
    const NavGraph& nav = mKnow->mNav;
    const NavNode& here = nav.Nodes()[at];
    const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
    for (const SligAt& slig : mWorld.mSligs)
    {
        if (slig.mPossessed || slig.mAsleep)
        {
            continue;
        }
        const bool onScreen = nav.CameraOf(slig.mX, slig.mY - 5) == cam;
        // (one in the background sees him anywhere on its screen out of cover; one on his floor, out of the
        // shadow, and it is on his screen before long from the next)
        if (slig.mZShoot ? onScreen && !here.mZCover : slig.mHalf == mAbe.mHalfScale && std::abs(slig.mY - mAbe.mY) <= 45 && !here.mHidden && (onScreen || std::abs(slig.mX - mAbe.mX) < 600))
        {
            return false;
        }
    }
    for (const SlogAt& slog : mWorld.mSlogs)
    {
        if (!slog.mAsleep && std::abs(slog.mX - mAbe.mX) < 600 && std::abs(slog.mY - mAbe.mY) < 260)
        {
            return false;
        }
    }
    for (const FlierAt& flier : mWorld.mFliers)
    {
        if (nav.CameraOf(flier.mX, flier.mY - 5) == cam)
        {
            return false;
        }
    }
    if (!mWorld.mScrabs.empty() || !mWorld.mParamites.empty() || !mWorld.mFleechesAwake.empty())
    {
        return false;
    }
    if (mRestFrames++ == 0)
    {
        Log("hurt: waits where nothing sees him for his health to come back");
    }
    return true;
}

// The tries from the newest save used up: back to the one before it, the same path (a floor, the first save after a rescue, excepted: AO, saving them, a
// later errand's deaths do not give the rescue back. The errand that kills him is ruled out from the floor, and the plan made anew from it. Stock Yards'
// path 2: the rescues of #8011 and #8013 given back for seven deaths at the crossing to #9006's, back to the path's entry.) True where that was done and
// the game is to be put back to the floor; what is left to rule out gone, the stuck of OnDeath goes back past it.
bool Bot::GoBackFromTriesUsed()
{
    while (mCheckpoints.size() > 1 && PopsForTries(mCheckpoints.back().mFloor, mCheckpoints.back().mAttempts, kAttemptsPerCheckpoint, mCheckpoints[mCheckpoints.size() - 2].mPathKey == mCheckpoints.back().mPathKey))
    {
        mCheckpoints.pop_back();
    }
    Saved& saved = mCheckpoints.back();
    if (saved.mFloor && saved.mAttempts >= kAttemptsPerCheckpoint && mFloorUndone[mAbe.mLevel * 1000 + mAbe.mPath] < kFloorUndoneMax && RuleOutTheDeadlyAction())
    {
        mFloorRule = FloorRule{true, mAbe.mLevel * 1000 + mAbe.mPath, saved.mCheckpoint.mFrame, mTaskAction};
        Log("died " + std::to_string(saved.mAttempts) + " times from the save after the rescue at f=" + std::to_string(saved.mCheckpoint.mFrame) + " doing " + (mTask ? mTask->Name() : "no task") + ": " + mTaskAction + " is ruled out in this path, from the same save again");
        saved.mAttempts = 0;
        mAttempt = 0;
        mErrandPath = -1;
        return true;
    }
    return false;
}

bool Bot::ThinkAgain()
{
    mTask = std::make_unique<GoToTask>("think again", [](s32)
                                       { return true; });
    mTaskAction.clear();
    return true;
}

// AE, saving them all: whether a path is nearer the level's way out than the one it was entered from (-1: not known): then
// the way on goes through it, and it is gone through again
bool Bot::TripOnTheWay(const LevelGraph& level, s32 path, s32 entryPath)
{
    return entryPath >= 0 && level.Distance(path) >= 0 && level.Distance(entryPath) > level.Distance(path);
}

// AE, saving them all: a path gone into for its Mudokons only (a side trip) given up, and the run on from the save before
// he went in, with what he knew then. False where there is no save from before it.
bool Bot::GiveUpTrip(BaseMap& map, const std::string& why)
{
    const s32 key = mAbe.mLevel * 1000 + mAbe.mPath;
    std::size_t before = mCheckpoints.size();
    while (before > 0 && mCheckpoints[before - 1].mPathKey == key)
    {
        before--;
    }
    if (before == 0)
    {
        return false;
    }
    mTripsGivenUp.insert(key);
    // (and, once it has killed him a few times, its Mudokons not saved given up on for good, as a secret's are: the goals
    // given up on go with the rewind, and a path that is on the way is gone through again. FeeCo's lobby, path 2, Secret
    // 26: given up at f=596,671 back to f=577,750, and on the way through it again the same tries at #23007, the same
    // deaths, over and over, 600 of them. Not one given up with no death in it, whose Mudokons can't be had only for
    // now: the Barracks' path 9, left at f=513,300 for "Cross walk 937,460->912,460 needs Mudokon#3002=2", and its
    // Mudokons and path 14's never gone back for, 5 lost.)
    // (not a path the way on goes through, gone through again: its Mudokons are goals again on that pass. Zulag 4, path 19: its
    // hoists and hop are the Brewery's way on, and its three given up at the third death there were never come back for.)
    const bool onTheWay = TripOnTheWay(mLevel, mAbe.mPath, mCheckpoints[before - 1].mPathKey / 1000 == mAbe.mLevel ? mCheckpoints[before - 1].mPathKey % 1000 : -1);
    for (const Entity& e : mTripDeaths[key] >= 3 && !onTheWay ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (e.mKind == EntityKind::eMudokon && !e.mGone)
        {
            mSecretsGivenUp.insert({key, e.mId});
        }
    }
    mCheckpoints.resize(before);
    Saved& out = mCheckpoints.back();
    Log("path " + std::to_string(mAbe.mPath) + " is a side trip (" + why.substr(0, 70) + "): given up, back to f=" + std::to_string(out.mCheckpoint.mFrame) + " before he went in");
    PutMemoryBack(out);
    mFailedActions.clear();
    mDeathCells.clear();
    if (mKnow)
    {
        mKnow->mBannedEdges.clear();
    }
    RewindTo(map, out);
    return true;
}

// (AO, saving them: RuptureFarms' path 15, through the door of ring #6000 onto the ledge of 694 by the Slig asleep at 8757,793:
// the landing woke it, no grenade from the ledge got it, it turned him back from every hoist down, and stuck with no plan he was
// sent back to the path's start and went in again, 12 times over. A way back out is there in the graph (the bird portal under the
// claw), so the pocket ban (BanTheWayIn) never saw it as one way.)
bool Bot::RunInDeadEnd(bool ae, bool saves, s32 key, const std::pair<s32, s32>& runIn, StuckWhy why)
{
    return !ae && saves && why == StuckWhy::eNoPlan && runIn.first == key && runIn.second > 0;
}

void Bot::NoteStuckOpeners(std::set<std::pair<u32, s32>>& openers, const Domain& domain)
{
    for (auto it = openers.begin(); it != openers.end();)
    {
        it = domain.mStart.Get(it->first) == it->second ? openers.erase(it) : std::next(it);
    }
    for (const Goap::Fact& f : domain.FrontierSwitches())
    {
        openers.insert({f.mKey, f.mValue});
    }
}

Goap::Fact Bot::OpenerHeld(const std::set<std::pair<u32, s32>>& openers, const Goap::State& start)
{
    for (const auto& o : openers)
    {
        if (start.Get(o.first) == o.second)
        {
            return {o.first, o.second};
        }
    }
    return {};
}

// (AO, saving them: the count the deaths are told from is the save's, whatever memory it holds: a blank one had "a Mudokon died
// (killed 25)" after each of these and a try of the oldest checkpoint gone with it, a11)
void Bot::PutStuckCountsBack(const Saved& saved)
{
    if (!mIsAe && SavesMudokons())
    {
        mLastKilled = saved.mKilled;
        mLastRescued = saved.mRescued;
        mMudsLeft.clear();
        mRescuePending = 0;
    }
}

// Stuck with no plan, AO saving them: straight to the path's first save (the newest ones are made stuck in the dead end, f=133716
// at 3562,799, twice, a11), else from the third rewind on
s32 Bot::StuckBackAt(bool ae, bool saves, StuckWhy why)
{
    return !ae && saves && why == StuckWhy::eNoPlan ? 1 : 3;
}

// (Bot.hpp)
bool Bot::ShutGoesBack(bool ae, bool saves, const LevelGraph& level, s32 path, bool planned, const std::vector<s32>& saveKeys, s32 key, s32 shutRewinds)
{
    if (ae || !saves || !planned || shutRewinds >= 2 || level.Distance(path) != 0)
    {
        return false;
    }
    LevelGraph probe = level;
    if (!probe.Shut(path))
    {
        return false;
    }
    // (a save of this visit, and one before it: the one gone back to, made before he came in. None is made in a path till he
    // stands, and the Rupture Farms return's path 11 was walked into straight to the take-over: its first save was after it.)
    std::size_t here = 0;
    for (std::size_t i = saveKeys.size(); i > 0 && saveKeys[i - 1] == key; i--)
    {
        here++;
    }
    return here >= 1 && here < saveKeys.size();
}

// (Bot.hpp)
bool Bot::IsPocket(s32 regions, s32 cellsInReach, s32 cells, s32 abeX, s32 abeY, s32 arrivedX, s32 arrivedY)
{
    return regions <= 1 && cellsInReach * 4 < cells && std::abs(abeX - arrivedX) <= 150 && std::abs(abeY - arrivedY) <= 40;
}

// (Bot.hpp)
s32 Bot::DeadEndGoesBack(bool ae, bool saves, StuckWhy why, bool pocket, const std::vector<s32>& saveKeys, s32 key)
{
    if (ae || !saves || !pocket || why != StuckWhy::eNoPlan)
    {
        return -1;
    }
    std::size_t i = saveKeys.size();
    while (i > 0 && saveKeys[i - 1] == key)
    {
        i--;
    }
    // (a save of this visit, and the one before it of another path of the same level: the path it was come into from)
    if (i == saveKeys.size() || i == 0 || saveKeys[i - 1] / 1000 != key / 1000)
    {
        return -1;
    }
    return saveKeys[i - 1];
}

bool Bot::FlierStuck()
{
    // (AE, saving them: the first time, the thing is given up on from here, so that another order is planned; the
    // Mines' path 6 with WorkWheel#2006 done before #6006 leaves by the east after #6006, as the committed run did.
    // Stuck on it again: only the thing itself is waited for to be clear, FlierLooseAt.)
    if (mPlanThing.empty() || mPlanNodes.empty() || mPlanNodes[0] < 0)
    {
        return false;
    }
    if (mFlierStuck[std::to_string(mAbe.mLevel) + "/" + std::to_string(mAbe.mPath) + " " + mPlanThing]++ == 0)
    {
        Log("the flying Slig never left the way on after " + mPlanThing + " clear (" + mFlierWhy + "): left out until something else is used, for another order");
        mFlierHeld[mPlanThing] = static_cast<s32>(mAbe.mFrame);
        return true;
    }
    Log("the flying Slig never left the way on after " + mPlanThing + " clear again (" + mFlierWhy + "): only the thing itself is waited for now");
    mFlierLooseNode = mPlanNodes[0];
    return false;
}

} // namespace BotAe
