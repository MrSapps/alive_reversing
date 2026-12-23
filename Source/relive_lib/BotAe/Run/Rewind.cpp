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
#include "BotHelpers.hpp"
#include "../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// A Mudokon that was to work with him is dead, and he is not: nothing takes that back but the game put back to
// before it. (Bonewerkz' first annex in the run from the Mines: its one Mudokon, told to follow, was shot by the
// Sligs of its floor as it got up; with no one for the second lever he pulled the two in turn for good.)
void Bot::RewindLoss(BaseMap& map)
{
    mLossRewind = false;
    while (mCheckpoints.size() > 1 && mCheckpoints.back().mCheckpoint.mFrame + 20 > mKillFrame)
    {
        mCheckpoints.pop_back();
    }
    const s32 key = LossRewindKey(SavesMudokons(), mAbe.mLevel, mAbe.mPath, mLossAction);
    s32& lossRewinds = mLossRewinds[key];
    if (mCheckpoints.empty() || mCheckpoints.back().mCheckpoint.mFrame + 20 > mKillFrame || lossRewinds >= 8)
    {
        return;
    }
    lossRewinds++;
    // (saving them: a try that was lost on the frame the one before was is the same try, a save further back)
    if (SavesMudokons())
    {
        const auto last = mLossRewindKillFrame.find(key);
        s32& same = mLossRewindSame[key];
        same = (last != mLossRewindKillFrame.end() && last->second == static_cast<s32>(mKillFrame)) ? same + 1 : 0;
        mLossRewindKillFrame[key] = static_cast<s32>(mKillFrame);
        std::vector<s32> frames;
        for (const Saved& c : mCheckpoints)
        {
            frames.push_back(static_cast<s32>(c.mCheckpoint.mFrame));
        }
        const s32 target = LossRewindTarget(frames, static_cast<s32>(mKillFrame), same, static_cast<s32>(mLossNotAfter));
        mLossNotAfter = 0;
        while (target >= 0 && mCheckpoints.size() > static_cast<size_t>(target) + 1)
        {
            mCheckpoints.pop_back();
        }
    }
    Saved& saved = mCheckpoints.back();
    Log("what was needed is lost: back to f=" + std::to_string(saved.mCheckpoint.mFrame) + ", try " + std::to_string(lossRewinds));
    RewindTo(map, saved);
    // (what he was at has not failed: it is to be done again. Counted as failed twice it was left out of the
    // plan, which went on to the lever its Sligs watch with both alive.)
    mFailedActions.erase(mLossAction);
    mFailedTotal.erase(mLossAction);
    // (a little later each time: begun on the same frame it is the same try)
    mHold = 7 * lossRewinds;
}

void Bot::RewindMiss(BaseMap& map)
{
    mMissRewind = false;
    // To before the rock left his hand: what was saved since has it gone already
    while (mCheckpoints.size() > 1 && mCheckpoints.back().mCheckpoint.mFrame > mThrowFrame)
    {
        mCheckpoints.pop_back();
    }
    if (mCheckpoints.empty() || mCheckpoints.back().mCheckpoint.mFrame > mThrowFrame || mMissRewinds >= 400)
    {
        return;
    }
    mMissRewinds++;
    Saved& saved = mCheckpoints.back();
    Log("taking the missed throw back: to f=" + std::to_string(saved.mCheckpoint.mFrame));
    RewindTo(map, saved);
}

bool Bot::StrandTakeBack(bool isAe, bool saves, bool optional, u32 failFlags, s32 screenNow, s32 screenAtGoal, s32 tries)
{
    return !isAe && saves && optional && (failFlags & FailFlag::kNeverLeavesItsScreen) != 0 && screenNow != screenAtGoal && tries < 2;
}

void Bot::RewindStrand(BaseMap& map)
{
    mStrandRewind = false;
    while (mCheckpoints.size() > 1 && mCheckpoints.back().mCheckpoint.mFrame > mStrandFrame)
    {
        mCheckpoints.pop_back();
    }
    if (mCheckpoints.empty() || mCheckpoints.back().mCheckpoint.mFrame > mStrandFrame)
    {
        return;
    }
    Saved& saved = mCheckpoints.back();
    Log(mStrandGoal + " can't be had where it was gone to: taken back to before it was set out on, f=" + std::to_string(saved.mCheckpoint.mFrame));
    mPilotActive = false;
    mBits = 0;
    mCurrentEdge = -1;
    RewindTo(map, saved);
}

void Bot::RewindTo(BaseMap& map, Saved& saved)
{
    // (the levels come into since are not ones he has been in: LevelGraph::Build drops the ways into those, and back
    // before RuptureFarms' way out to the Stock Yards that way out was no way on any more, aosa/a2)
    ForgetLevelsSince(mLevelsBeen, mLevelBeenAt, saved.mCheckpoint.mFrame);
    ForgetTimedRun(saved.mCheckpoint.mFrame);
    mPilotActive = false;
    mBits = 0;
    mCurrentEdge = -1;
    mInputs.resize(saved.mInputCount);
    saved.mCheckpoint.Load(map);
    mRestoring = true;
    mRestores++;
    // (what a save puts back shows within a few frames of the frame it was taken at; what changes after that is
    // done since. Counted in his turns, 60 of them, the lever FeeCo's path 9 wants pulled, pulled a while after a
    // death, was taken for put back each time and pulled on and off for good.)
    mSwitchesPutBackUntil = saved.mCheckpoint.mFrame + 10;
    mSwitchesPutBackSeen = false;
    mLastCheckpointFrame = saved.mCheckpoint.mFrame;
    mTryBeganFrame = saved.mCheckpoint.mFrame;
    // (the counts of runs from what woke are of the stretch since the checkpoint, as they were when it was saved: a try from
    // it again has them all. Kept over the deaths, the eight runs from a Slig were used up in the first tries, and in the
    // rest he walked on into its sight. The Stock Yards' way back, path 3: the Slig across the gap from the ledge of 3587.)
    if (!mIsAe)
    {
        mAmbushes = 0;
        mSlogFlees = 0;
        mScrabFlees = 0;
    }
}

// AE, save_all: the run through a door that shuts by itself is the TimedDoorTask's, and a rewind drops that task, its
// TimedRun(false) with it. Left on, every walk after was a run: the Mines' path 4, killed on the way through the trap door
// of Lever#17002 at f=46,800, every leg after was a run ("a timed run"), and in path 5, 47,000 frames later, he ran at
// the Slig asleep at 662,359 instead of sneaking, it woke, and he was left hung from its ledge at 612,360 with it below,
// to die there 100 times (seed 2).
// (and the hurry of a bone thrown to Slogs (RunFor), when the rewind is to before it was thrown: its frame is still ahead, and
// every walk until then was a run. The Brewery's Zulag 7, path 6: back from a death in the Slog pits to f=869,091 at the door
// of 437,119, ahead of the bones thrown since, he ran under the drill of 550 he had walked under timed before, "chased: off the
// end of the floor at a run (a timed run)", and died there until STUCK at f=869,726, smg11.)
void Bot::ForgetTimedRun(u32 toFrame)
{
    if (mIsAe && SavesMudokons())
    {
        mTimedRun = false;
        if (mRunSetAt > static_cast<s32>(toFrame))
        {
            mRunUntil = 0;
            mRunSetAt = 0;
        }
    }
}

// (AE, saving them: the ways kept ruled out for good stay so when the others are let go)
void Bot::KeepDeadly()
{
    if (!mIsAe && SavesMudokons() && mKnow)
    {
        const auto pocket = mPocketBans.find({mAbe.mLevel, mAbe.mPath});
        if (pocket != mPocketBans.end())
        {
            mKnow->mBannedEdges.insert(pocket->second.begin(), pocket->second.end());
        }
    }
    if (!mIsAe || !SavesMudokons() || !mKnow)
    {
        return;
    }
    const auto deadly = mDeadlyEdges.find({mAbe.mLevel, mAbe.mPath});
    if (deadly != mDeadlyEdges.end())
    {
        mKnow->mBannedEdges.insert(deadly->second.begin(), deadly->second.end());
    }
}

void Bot::PutMemoryBack(const Saved& saved)
{
    mHitExpectedUntil = 0;
    // (AE, saving them: a save made not looking ahead holds a blank memory, and the paths he has been in are kept, as
    // their nav graphs are, which are made only the first time in. The Barracks: stuck in path 15, put back past its
    // newest save, and every path been in was forgotten; out in path 7, path 15 was taken for one off the way not been
    // in and gone back into for Mudokons only a chant from a floor he can't get to would reach, 17,000 frames, s22f41rb.)
    // (AO, saving them, as well: RuptureFarms' path 18 on seed 2, stuck at 6459,314 and put back to f=62,362: paths 16 and 15, both
    // been in, were "off the way: worth the detour", and the run ended going back and forth between them, a29s2; r18's seed 1 too.)
    const std::set<std::pair<s32, s32>> visited = KeepsPathsBeenOverABlankSave(SavesMudokons(), saved.mHasMemory) ? mVisitedPaths : std::set<std::pair<s32, s32>>();
    BotMemory put = saved.mMemory;
    KeepLevelsBeen(put, *this, saved.mHasMemory);
    static_cast<BotMemory&>(*this) = put;
    mVisitedPaths.insert(visited.begin(), visited.end());
    mExplored.insert(mStallExplored.begin(), mStallExplored.end());
    for (auto& know : mKnowledge)
    {
        const auto banned = saved.mBanned.find(know.first);
        know.second.mBannedEdges = banned == saved.mBanned.end() ? std::set<s32>() : banned->second;
        const auto learnt = saved.mLearnt.find(know.first);
        know.second.mNav.PutLearnt(learnt == saved.mLearnt.end() ? std::map<s32, s32>() : learnt->second);
        const auto deadly = mDeadlyEdges.find(know.first);
        if (deadly != mDeadlyEdges.end())
        {
            know.second.mBannedEdges.insert(deadly->second.begin(), deadly->second.end());
        }
        const auto pocket = mPocketBans.find(know.first);
        if (!mIsAe && SavesMudokons() && pocket != mPocketBans.end())
        {
            know.second.mBannedEdges.insert(pocket->second.begin(), pocket->second.end());
        }
    }
    // (AO, saving them: the Mudokons a stuck with no plan gave up on stay given up, whatever memory comes back: RewindStuck)
    if (!mIsAe && SavesMudokons())
    {
        for (const auto& given : mStuckGoals)
        {
            for (const u32 id : given.second)
            {
                mGoalsGivenUp.insert({given.first, "Save Mudokon#" + std::to_string(id)});
            }
        }
    }
}

void Bot::RewindStuck(BaseMap& map)
{
    const std::string why = mStuckRewind;
    const StuckWhy whyKind = mStuckRewindKind;
    mStuckRewind.clear();
    mStuckRewindKind = StuckWhy::eOther;
    // The newest save of this path led here: the one before it, while that is of this path too
    const s32 key = mAbe.mLevel * 1000 + mAbe.mPath;
    BanTheWayIn(whyKind);
    // (AO, saving them: an errand ruled out from a floor left no way out: back to the save before the floor, with the rule taken back)
    if (UndoFloorRule(whyKind))
    {
        Saved& before = mCheckpoints.back();
        PutMemoryBack(before);
        PutStuckCountsBack(before);
        mFailedActions.clear();
        mNoPlanWaits.erase({mAbe.mLevel, mAbe.mPath});
        mDeathCells.clear();
        if (mKnow)
        {
            mKnow->mBannedEdges.clear();
        }
        KeepDeadly();
        RewindTo(map, before);
        return;
    }
    // (AO, saving them: down through a timed trap door into where there is no plan: that door not again in this path)
    if (TimedThroughDeadEnd(mIsAe, SavesMudokons(), key, mTimedThrough, mAbe.mY, whyKind, mTimedLeftAt, static_cast<s32>(mAbe.mFrame)))
    {
        const std::string thing = std::get<1>(mTimedThrough);
        mTimedDeadEnds.insert({key, thing});
        mTimedThrough = {-1, std::string(), 0};
        Log("through the door " + thing + " opens there was no plan: not through it again in this path");
    }
    mTimedThrough = {-1, std::string(), 0};
    mTimedLeftAt = -1;
    // (AO, saving them: a run from a Slog to a ledge after which there was no plan: not again in this path. The Rupture Farms return's
    // path 15 with no grenade: its Slig taken over was spent with the Sligs of 5560 alive, and he was shut in west of them; the run
    // was taken again after each rewind, twelve times, and the run ended stuck.)
    if (RunInDeadEnd(mIsAe, SavesMudokons(), key, mRunInTaken, whyKind))
    {
        mRunInDeadEnds.insert(mRunInTaken);
        Log("after the run from the Slog there was no plan: not that run again in this path");
    }
    mRunInTaken = {-1, 0};
    // AE, saving them all: stuck in a path gone into for its Mudokons only (a side trip), from the second time on: the
    // trip is given up, and the run goes on from before he went in. The Mudomo vault's secret (path 15): its Fleeches
    // got him wherever he was, and each way back led into them again.
    if (mIsAe && SavesMudokons() && mSideTrips.count(mAbe.mPath) != 0 && mTripsGivenUp.count(key) == 0 &&
        (mStuckRewinds[key] >= 2 || mCheckpoints.size() < 2 || mCheckpoints[mCheckpoints.size() - 2].mPathKey != key) &&
        GiveUpTrip(map, "stuck: " + why))
    {
        return;
    }
    // (AO, saving them: stuck in a pocket of a path just come into, DeadEndGoesBack: back to the last save before he came in, and
    // that path not gone into from there again. Scrabania's path 8, out on foot by its left end into path 7's right end, which
    // has no way on but the ride back: 6 of 348 cells, STUCK, aosa/by4 and br2.)
    std::vector<s32> saveKeys;
    for (const Saved& s : mCheckpoints)
    {
        saveKeys.push_back(s.mPathKey);
    }
    const s32 pocketFrom = DeadEndGoesBack(mIsAe, SavesMudokons(), whyKind, mPocketKey == key, saveKeys, key);
    if (pocketFrom >= 0 && mPocketExits.insert({mAbe.mLevel, pocketFrom % 1000, mAbe.mPath}).second)
    {
        while (mCheckpoints.size() >= 2 && mCheckpoints.back().mPathKey == key)
        {
            mCheckpoints.pop_back();
        }
        Saved& before = mCheckpoints.back();
        Log("stuck in a pocket of path " + std::to_string(mAbe.mPath) + " with no way on: back to the last save before this visit, f=" + std::to_string(before.mCheckpoint.mFrame) +
            ", and not into it from path " + std::to_string(pocketFrom % 1000) + " again");
        mPocketKey = -1;
        PutMemoryBack(before);
        PutStuckCountsBack(before);
        mFailedActions.clear();
        mNoPlanWaits.erase({mAbe.mLevel, mAbe.mPath});
        mDeathCells.clear();
        if (mKnow)
        {
            mKnow->mBannedEdges.clear();
        }
        KeepDeadly();
        RewindTo(map, before);
        return;
    }
    // (AO, saving them: the way out of the level shut on this visit, ShutGoesBack: back to the last save before he came in, and
    // into the path again from there)
    if (!mIsAe && SavesMudokons() && whyKind == StuckWhy::eLevelShut)
    {
        while (mCheckpoints.size() >= 2 && mCheckpoints.back().mPathKey == key)
        {
            mCheckpoints.pop_back();
        }
        if (mCheckpoints.back().mPathKey == key)
        {
            StuckNow(why);
            return;
        }
        Saved& before = mCheckpoints.back();
        Log("stuck (" + why.substr(0, 60) + "): back to the last save before this visit, f=" + std::to_string(before.mCheckpoint.mFrame) + ", " +
            std::to_string(mStuckRewinds[key]) + " of 12");
        PutMemoryBack(before);
        PutStuckCountsBack(before);
        mFailedActions.clear();
        mNoPlanWaits.erase({mAbe.mLevel, mAbe.mPath});
        mDeathCells.clear();
        if (mKnow)
        {
            mKnow->mBannedEdges.clear();
        }
        KeepDeadly();
        RewindTo(map, before);
        mHold = 11 * mStuckRewinds[key];
        return;
    }
    if (mCheckpoints.size() < 2 || mCheckpoints.back().mPathKey != key || mCheckpoints[mCheckpoints.size() - 2].mPathKey != key)
    {
        StuckNow(why);
        return;
    }
    // (AE, saving them, Brewery path 20, Zulag 13: from the third time, back to the first save made after the last rescue
    // there, as below, but found before the newest save is put aside, which may be it, and not past it from the fourth time
    // on either. Back to 1187,1260 (a save made stuck, the newest with more saved than the one before it, the one of
    // 2912,880 made just after the rescue thinned out), and from there to the path's start: 3 saved lost, p20/runs/base_sw.)
    const bool keepRescue = mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mPath == 20;
    bool keptRescue = false;
    if (keepRescue && mStuckRewinds[key] >= 3)
    {
        std::vector<std::pair<s32, s32>> saves;
        for (const Saved& s : mCheckpoints)
        {
            saves.push_back({s.mPathKey, s.mRescued});
        }
        const s32 after = FirstSaveAfterRescue(saves, key);
        if (after >= 0)
        {
            mCheckpoints.resize(static_cast<std::size_t>(after) + 1);
            keptRescue = true;
        }
    }
    if (!keptRescue)
    {
        mCheckpoints.pop_back();
    }
    // (from the third time, back to the first save of the path: the saves just before may all be after what can't
    // be done again. The brewery's Zulag 4: every lever that calls a Slig pulled, and each way back only to after
    // the last of them.)
    // (AE, saving them, Brewery path 20, Zulag 13: not back past a save made after a rescue there, and the rest of its
    // Mudokons given up: from the path's start the ones saved were lost to the slam doors' foot switches over again, 3
    // saved, then stuck at 837,1260 three times and 0 saved after, sy/runs/a_sw)
    // (AO, saving them: stuck with no plan, straight to the path's first save: the newest ones are made stuck in the dead
    // end. The Stock Yards' path 2: f=133716 at 3562,799, twice, a11.)
    const s32 backAt = StuckBackAt(mIsAe, SavesMudokons(), whyKind);
    const bool aoNoPlan = backAt == 1;
    while (!keptRescue && mStuckRewinds[key] >= backAt && mCheckpoints.size() >= 2 && mCheckpoints[mCheckpoints.size() - 2].mPathKey == key)
    {
        if (keepRescue && mCheckpoints.back().mRescued > mCheckpoints[mCheckpoints.size() - 2].mRescued)
        {
            keptRescue = true;
            break;
        }
        mCheckpoints.pop_back();
    }
    std::vector<u32> leftHere;
    for (const Entity& e : keptRescue ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (e.mKind == EntityKind::eMudokon && !e.mGone)
        {
            leftHere.push_back(e.mId);
        }
    }
    Saved& saved = mCheckpoints.back();
    if (aoNoPlan && (mCheckpoints.size() < 2 || mCheckpoints[mCheckpoints.size() - 2].mPathKey != key))
    {
        GiveUpUnsaved(key);
    }
    Log("stuck (" + why.substr(0, 60) + "): back past the newest save, to f=" + std::to_string(saved.mCheckpoint.mFrame) + ", " + std::to_string(mStuckRewinds[key]) + " of 12");
    // (what the bot knew is put back to then as well, as after a death: what it saw since is not so any more. The
    // brewery's Zulag 9, back to the path's first save: the Slig of 525 the fart had got was alive again, taken
    // for dead, and walked by.)
    PutMemoryBack(saved);
    PutStuckCountsBack(saved);
    // (nothing that failed after it is held against what comes next: it is all to be done again)
    mFailedActions.clear();
    mNoPlanWaits.erase({mAbe.mLevel, mAbe.mPath});
    mDeathCells.clear();
    // (nor the edges barred after deaths on the way: the ways down they left were what led here. The brewery's
    // Zulag 4: the hoist and the drop to the floor of the Slig the lever calls barred, the try that got by never
    // came; from the path's start, with none barred, it does.)
    if (mKnow)
    {
        mKnow->mBannedEdges.clear();
    }
    // (but those kept ruled out for good, the ways into a pocket he was stuck in: Bot::Stuck)
    KeepDeadly();
    // (and back at the path's first save, the actions given up for good on the way are tried again too: it is a try
    // of the path all over again, as from its start. The brewery's Zulag 4: the Slig lock given up for good after its
    // deaths, every try from the start had no way out.)
    if (mStuckRewinds[key] >= backAt)
    {
        mFailedTotal.clear();
        mSpotFails.clear();
        mForgaveSpot = {};
        mActionDeaths.clear();
        // (AE, saving them, in the brewery: and the uses counted as done over and over in this path start from nought
        // too: else the first use done again is given up at once. Zulag 3's path 9: Lever#1004 of the flying Slig's
        // spawner, "done 6 times, and wanted again each time" on the first pull after each rewind, and no flying Slig
        // for the bombs, nec/smg29.)
        if (mIsAe && SavesMudokons() && mWorld.mBrewery)
        {
            const std::string prefix = std::to_string(mAbe.mLevel) + "/" + std::to_string(mAbe.mPath) + " ";
            for (auto it = mUsesDone.begin(); it != mUsesDone.end();)
            {
                it = it->first.rfind(prefix, 0) == 0 ? mUsesDone.erase(it) : std::next(it);
            }
        }
    }
    for (const u32 id : leftHere)
    {
        mGoalsGivenUp.insert({key, "Save Mudokon#" + std::to_string(id)});
    }
    if (keptRescue)
    {
        Log("back to the save after the last rescue here: the " + std::to_string(leftHere.size()) + " Mudokons left on this path given up");
    }
    RewindTo(map, saved);
    // (a little later than the time before)
    mHold = 11 * mStuckRewinds[key];
}

} // namespace BotAe
