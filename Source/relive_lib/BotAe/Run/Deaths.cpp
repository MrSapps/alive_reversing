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

s32 Bot::FirstSaveOfPath(const std::vector<s32>& keys, s32 key)
{
    s32 first = -1;
    for (std::size_t i = keys.size(); i-- > 0 && keys[i] == key;)
    {
        first = static_cast<s32>(i);
    }
    return first;
}

s32 Bot::ForgetRuledOut(std::set<std::pair<s32, std::string>>& ruledOut, s32 key)
{
    s32 n = 0;
    for (auto it = ruledOut.begin(); it != ruledOut.end();)
    {
        if (it->first == key)
        {
            it = ruledOut.erase(it);
            n++;
        }
        else
        {
            ++it;
        }
    }
    return n;
}

std::size_t Bot::RuledOutSavesKept(const std::vector<s32>& keys, s32 key)
{
    const s32 first = FirstSaveOfPath(keys, key);
    return first >= 0 ? static_cast<std::size_t>(first) + 1 : keys.size();
}

bool Bot::ZulagOneSpent(s32 tries, u32 frames)
{
    return tries >= kZulagOneTries || frames >= kZulagOneFrames;
}

bool Bot::ZulagOneTrying() const
{
    if (mZulagOneGivenUp || !mIsAe || !SavesMudokons() || !mWorld.mBrewery || mAbe.mLevel != static_cast<s32>(EReliveLevelIds::eBrewery) || mAbe.mPath != 1)
    {
        return false;
    }
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && !e.mGone)
        {
            return true;
        }
    }
    return false;
}

bool Bot::GiveUpZulagOne(BaseMap& map, const std::string& why)
{
    const s32 key = mAbe.mLevel * 1000 + mAbe.mPath;
    std::vector<s32> keys;
    for (const Saved& saved : mCheckpoints)
    {
        keys.push_back(saved.mPathKey);
    }
    const s32 first = FirstSaveOfPath(keys, key);
    if (first < 0)
    {
        return false;
    }
    mZulagOneGivenUp = true;
    mCheckpoints.resize(static_cast<std::size_t>(first) + 1);
    Saved& out = mCheckpoints.back();
    out.mStretch = Lookahead::Stretch();
    out.mHasPressed = false;
    Log("Zulag 1: its rescue is given up (" + why + "): back to f=" + std::to_string(out.mCheckpoint.mFrame) + " where he came in, its Mudokons left");
    PutMemoryBack(out);
    mLookGivenUp.erase(key);
    mFailedActions.clear();
    mDeathCells.clear();
    if (mKnow)
    {
        mKnow->mBannedEdges.clear();
    }
    mKeptPlan.clear();
    mTolerant = false;
    mPopFloor = 0;
    mTriesSince = 0;
    mTryFrames = 0;
    mHold = 0;
    mRepeat.clear();
    mRepeatAt = 0;
    mVary = Lookahead::Way::eSame;
    mTryingAgain = false;
    mErrandPath = -1;
    mRng.SetState(out.mRng);
    RewindTo(map, out);
    return true;
}

bool Bot::Zulag2Chase() const
{
    bool chase = false;
    for (const FlierAt& flier : mIsAe && SavesMudokons() && mWorld.mBrewery && mKnow && mKnow->mNav.Input().mZulag2 ? mWorld.mFliers : std::vector<FlierAt>())
    {
        chase = chase || flier.mEntity == 0;
    }
    return chase;
}

s32 Bot::RetryDelay()
{
    if (mAttempt <= 0 || LookNow())
    {
        return 0;
    }
    // (not with a flying Slig on his screen: that one is no patrol, it comes for him, and to stand is to be
    // bombed. FeeCo's Executive Offices in the run from Bonewerkz: a save at 680,408 with one on its way, from
    // which the fifth try on stood 84 frames and died there, twelve times over.)
    if (mKnow)
    {
        const s32 cam = mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5);
        for (const FlierAt& flier : mWorld.mFliers)
        {
            if (flier.mHalf == mAbe.mHalfScale && mKnow->mNav.CameraOf(flier.mX, flier.mY) == cam)
            {
                return mRng.Range(0, 6);
            }
        }
    }
    // (nor under a thing that falls again and again: there is no standing there. Bonewerkz' fourth boiler in the
    // run from the Mines: come down at 1687,960 under the crate of 1675 with the next move still to begin, he
    // held back 27 frames and was crushed, twenty times.)
    for (const RockAt& r : mWorld.mFallers)
    {
        const s32 scale = mAbe.mHalfScale ? 2 : 1;
        if (r.mFallIn >= 0 && r.mHalf == mAbe.mHalfScale && std::abs(r.mX - mAbe.mX) <= 40 / scale && r.mY < mAbe.mY - 60 / scale && mAbe.mY - r.mY < 700)
        {
            return 0;
        }
    }
    // Longer each time, never the same twice
    return mAttempt * 17 + mRng.Range(0, 12);
}

s32 Bot::QuietFrames(s32 x, s32 y, bool half) const
{
    // The screen Abe is on: as far as the same camera goes either way
    const NavGraph& nav = mKnow->mNav;
    const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
    s32 x1 = mAbe.mX;
    s32 x2 = mAbe.mX + 1;
    while (x1 > mAbe.mX - 2000 && nav.CameraOf(x1 - 25, mAbe.mY - 5) == cam)
    {
        x1 -= 25;
    }
    while (x2 < mAbe.mX + 2000 && nav.CameraOf(x2 + 25, mAbe.mY - 5) == cam)
    {
        x2 += 25;
    }
    return World::QuietFrames(mWorld.mSligs, mBeats, x, y, half, x1 - 25, x2 + 25);
}

std::pair<s32, s32> Bot::SweepScreen() const
{
    return {mAbe.mLevel * 1000 + mAbe.mPath, mKnow ? mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5) : -1};
}

s32 Bot::SweepLate() const
{
    const auto it = mSweepDeaths.find(SweepScreen());
    return it == mSweepDeaths.end() ? 0 : kSweepLate[it->second % 8];
}

void Bot::TryFailed(BaseMap& map, const std::string& what)
{
    // (AE, saving them: Zulag 1's rescue, spent, is given up, GiveUpZulagOne)
    if (ZulagOneTrying() && ZulagOneSpent(++mZulagOneTries, mZulagOneFrames) && GiveUpZulagOne(map, std::to_string(mZulagOneTries) + " tries failed, " + what))
    {
        SecretFailed();
        mTryFailed = false;
        mTries++;
        return;
    }
    SecretFailed();
    mTryFailed = false;
    mTries++;
    mTriesSince++;
    mPilotActive = false;
    mBits = 0;
    mMissRewind = false;
    mStrandRewind = false;
    mHold = 0;
    if (mCheckpoints.empty())
    {
        StuckNow(what + " with nothing to go back to");
        return;
    }
    const s32 frames = TryCost(static_cast<s32>(mAbe.mFrame - mCheckpoints.back().mCheckpoint.mFrame), mAbe.mFrame, mTryBeganFrame);
    mCurrentEdge = -1;
    // The first failure since he last got on: from here it goes back two saves at most (the saves a try takes on
    // its way are gone back over freely: they are no further back than where it began)
    if (mPopFloor == 0)
    {
        mPopFloor = mCheckpoints.size() > static_cast<std::size_t>(kPopsPerObstacle) ? mCheckpoints.size() - kPopsPerObstacle : 1;
    }
    const std::string doing = mTask ? mTask->Name() : "no task";
    // Too many without getting anywhere new: no more going back for a way through unhurt
    mTryFrames += frames;
    const bool spent = mTriesSince > kTriesPerObstacle || mTryFrames > (mTolerant ? kFramesPerObstacleDying : kFramesPerObstacle);
    // Out of tries here: no more looking ahead in this path, and on from the newest save as without it, deaths and
    // all (once a path: after that it is the end)
    bool lookGivenUp = false;
    const auto giveUpLooking = [&]()
    {
        // (AE, saving them: once at a place, not once a path: the same newest save again is the end)
        const std::tuple<s32, s32, s32> at(mAbe.mLevel * 1000 + mAbe.mPath, mCheckpoints.back().mX / 25, mCheckpoints.back().mY / 20);
        if (SavesMudokons() && mIsAe)
        {
            // (and no more than a few places in a path: each give-up leaves the one obstacle and finds the next)
            std::size_t gaveUp = 0;
            for (const std::tuple<s32, s32, s32>& place : mLookGaveUpAt)
            {
                gaveUp += std::get<0>(place) == std::get<0>(at) ? 1 : 0;
            }
            if (gaveUp >= 4 || !mLookGaveUpAt.insert(at).second)
            {
                return false;
            }
        }
        if (!mLookGivenUp.insert(mAbe.mLevel * 1000 + mAbe.mPath).second && !(SavesMudokons() && mIsAe))
        {
            return false;
        }
        Log("no try gets on here (" + what + " doing " + doing + "): on without looking ahead in this path, from the newest save");
        mTolerant = false;
        mTriesSince = 0;
        mTryFrames = 0;
        mCheckpoints.back().mStretch = Lookahead::Stretch();
        mCheckpoints.back().mHasPressed = false;
        return true;
    };
    if (spent)
    {
        mTriesSince = 0;
        mTryFrames = 0;
        if (mTolerant)
        {
            lookGivenUp = giveUpLooking();
            if (!lookGivenUp)
            {
                StuckNow("no try gets on, hurt or not (" + what + " doing " + doing + ")");
                return;
            }
        }
    }
    // What was pressed in a try the bot played itself is what the later tries from that save press
    const auto pressed = [this](std::size_t from, std::size_t to)
    {
        std::vector<u32> out;
        for (std::size_t i = from; i < to && i < mInputs.size(); i++)
        {
            if ((mInputs[i] & kModalInput) == 0)
            {
                out.push_back(mInputs[i]);
            }
        }
        return out;
    };
    if (!mCheckpoints.back().mHasPressed)
    {
        mCheckpoints.back().mPressed = pressed(mCheckpoints.back().mInputCount, mInputs.size());
        mCheckpoints.back().mHasPressed = true;
    }
    s32 delay = lookGivenUp ? 0 : -1;
    std::string givenUp;
    for (; !lookGivenUp;)
    {
        Saved& saved = mCheckpoints.back();
        delay = Lookahead::Failed(saved.mStretch, static_cast<s32>(mAbe.mFrame - saved.mCheckpoint.mFrame), (mAbe.mX / 25) * 4096 + mAbe.mY / 20);
        if (delay < 0 && !spent)
        {
            // No moment gets that through: something else at each moment
            delay = Lookahead::NextWay(saved.mStretch, SavesMudokons());
        }
        if (delay >= 0 && !spent)
        {
            break;
        }
        // Begun at every moment and none got through.
        // The same optional thing every time: the run goes on without it
        if (mTask && mTaskOptional && !mTaskAction.empty() && mFailedActions[mTaskAction] < 2 && saved.mStretch.mRounds < 2)
        {
            givenUp = mTaskAction;
            Log("giving up on " + mTaskAction + ": no try at it got through");
            saved.mHasPressed = false;
            delay = Lookahead::Again(saved.mStretch);
            break;
        }
        // Or it went wrong before this save: the try that got here from the one before has failed too. A save or
        // two back, no further: if nothing gets through unhurt from there either, hurt is the best there is
        const bool back = mCheckpoints.size() > 1 && mCheckpoints.size() > mPopFloor && (mTolerant || !spent);
        if (back)
        {
            // (what the bot pressed from the save before to get here, and then from here)
            Saved& before = mCheckpoints[mCheckpoints.size() - 2];
            if (!before.mHasPressed)
            {
                before.mPressed = pressed(before.mInputCount, saved.mInputCount);
                before.mPressed.insert(before.mPressed.end(), saved.mPressed.begin(), saved.mPressed.end());
                before.mHasPressed = true;
            }
            mCheckpoints.pop_back();
            continue;
        }
        if (!mTolerant)
        {
            mTolerant = true;
            mTolerantSaves = 0;
            mTriesSince = 0;
            mTryFrames = 0;
            // (with hurt put up with it goes back further, but not to the start of the run: what took minutes to get
            // through is not played over for a Slig at the end of it)
            mPopFloor = mCheckpoints.size() > static_cast<std::size_t>(kPopsPerObstacleDying) ? mCheckpoints.size() - kPopsPerObstacleDying : 1;
            saved.mStretch = Lookahead::Stretch();
            saved.mHasPressed = false;
            delay = 0;
            Log("nothing gets through unhurt: being hurt is put up with for now");
            break;
        }
        if (giveUpLooking())
        {
            delay = 0;
            break;
        }
        StuckNow("no try gets on from the oldest save (" + what + " doing " + doing + ")");
        return;
    }
    Saved& saved = mCheckpoints.back();
    mHold = delay;
    // (a try the bot plays itself, straight on, has nothing to repeat)
    mRepeat = saved.mHasPressed && saved.mStretch.mDelay > 0 && Lookahead::Repeats(saved.mStretch.mWay) ? saved.mPressed : std::vector<u32>();
    mVary = saved.mStretch.mWay;
    mVarySaves = 0;
    mTryingAgain = true;
    // (back in an earlier path, perhaps: that is no leaving of the one he was in)
    mErrandPath = -1;
    Log("try failed (" + what + ", " + doing + ") " + std::to_string(frames) + " frames in: back to f=" + std::to_string(saved.mCheckpoint.mFrame) + ", holding back " + std::to_string(delay) + (mVary == Lookahead::Way::eAgain ? ", planned anew" : mVary == Lookahead::Way::eQuiet ? ", sneaking" : mVary == Lookahead::Way::eFast ? ", running" : ""));
    mRepeatAt = 0;
    mRng.SetState(saved.mRng);
    PutMemoryBack(saved);
    ForgetTimedRun(saved.mCheckpoint.mFrame);
    mKeptPlan.clear();
    if (!givenUp.empty())
    {
        mFailedActions[givenUp] = 2;
    }
    mLastHealthFp = 0;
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
}

void Bot::OnDeath(BaseMap& map)
{
    // With no save of its own to go back to, the game puts him back at its continue point: waited for, then played on from there, not
    // called stuck at once (AO's paths that begin with something after him: 30 "stayed" cases that the game's restart finished).
    if (mAuto && WaitsForTheGamesRestart(!mCheckpoints.empty(), ++mNoSaveDeadLooks))
    {
        if (mNoSaveDeadLooks == 1)
        {
            mDeaths++;
            Log("died with no save of its own: waiting for the game's restart");
        }
        return;
    }
    const s32 secretPath = mIsAe && SavesMudokons() && mSecretPortal >= 0 && mSecretPortal != kSecretByWell && mSecretByWells ? mSecretPath : -1;
    SecretFailed();
    const bool look = mAuto && LookNow();
    if (!look)
    {
        mDeaths++;
    }
    // (AO: and so does one while the rock reserve shaped the plan, so that after kStockDeaths it is given up there: the
    // Stock Yards' path 4, a rock kept for path 5 made the plan blow up Mine#6004 from 1514, and that killed him 151 times)
    if ((mStockGoal || mRockReserveOn) && !look)
    {
        mStockDeaths[mAbe.mLevel * 1000 + mAbe.mPath]++;
    }
    if (mTask && mTaskTakeOver != 0 && !look)
    {
        const s32 deaths = ++mTakeOverDeaths[{mAbe.mLevel * 1000 + mAbe.mPath, mTaskTakeOver}];
        if (deaths == kTakeOverDeaths)
        {
            Log("giving up on the take-over of Slig#" + std::to_string(mTaskTakeOver >> 32) + " by any name (" + mTaskAction + "): " + std::to_string(deaths) + " deaths at it");
        }
    }
    if (mThrowPending && mAbe.mFrame - mThrowFrame > 300)
    {
        mThrowPending = false;
    }
    if (mThrowPending || (mThrowFrame != 0 && mAbe.mFrame >= mThrowFrame && mAbe.mFrame - mThrowFrame < 150))
    {
        // The blast reached him, or what the rock woke did, or the rock went on to another mine by him
        Log("a throw at the mine from " + std::to_string(mThrowSpot.mCells) + " cells killed Abe: not from there again");
        mThrowPending = true;
        ThrowMissed();
    }
    if (OwnThrowAtDeath(mAbe.mFrame, mFlyingSeenAt))
    {
        // (what the bot saw: a thing of his in the air at the death, or just before it; not the drill, whatever he waited for)
        Log("a rock or grenade of his own was in the air at f=" + std::to_string(mFlyingSeenAt) + ", last seen at " + std::to_string(mFlyingSeenX) + "," + std::to_string(mFlyingSeenY) + ": the death is put down to it");
    }
    else if (mSweepPending && mAbe.mFrame - mSweepFrame < 250)
    {
        const s32 deaths = ++mSweepDeaths[mSweepScreen];
        Log("the drill got Abe: next time on this screen as if he were " + std::to_string(kSweepLate[deaths % 8]) + " frames later than worked out");
    }
    mSweepPending = false;
    if (look)
    {
        // A drop or a jump that kills every time it is begun, whenever that is (begun at eight moments, each one
        // dead): ruled out where there is another way, and for good, past the rewinds (the Barracks' path 15: the
        // fall from 887,720, 300 tries). (Not after two deaths: dying is how the moment is looked for, and the
        // Scrab trial's running jump at 1287,880 is the way, at the right moment.)
        if (mCurrentEdge >= 0 && mKnow)
        {
            const EdgeKind kind = mKnow->mNav.Edges()[mCurrentEdge].mKind;
            if ((kind == EdgeKind::eFall || kind == EdgeKind::eHop || kind == EdgeKind::eRunJump) && !mCheckpoints.empty() &&
                (mLookEdgeDeaths[{mAbe.mLevel * 1000 + mAbe.mPath, mCurrentEdge}].insert(mCheckpoints.back().mStretch.mDelay), mLookEdgeDeaths[{mAbe.mLevel * 1000 + mAbe.mPath, mCurrentEdge}].size() >= 8) &&
                OtherWayThan(mCurrentEdge))
            {
                Log("the " + std::string(EdgeKindName(kind)) + " from " + std::to_string(mKnow->mNav.Nodes()[mKnow->mNav.Edges()[mCurrentEdge].mFrom].mX) + "," +
                    std::to_string(mKnow->mNav.Nodes()[mKnow->mNav.Edges()[mCurrentEdge].mFrom].mY) + " kills: another way from now on");
                mDeadlyEdges[{mAbe.mLevel, mAbe.mPath}].insert(mCurrentEdge);
            }
        }
        TryFailed(map, "died");
        return;
    }
    // (sweeping, last resort: nothing is given up on, it is all the same try again a little later. A death on
    // another screen is another matter, for the usual ways.)
    if (mResort > 0 && ScreenKey() != mResortScreen)
    {
        mResort = 0;
    }
    const bool sweeping = !mIsAe && mResort > 0;
    // (AE and AO, saving them: a Mudokon's death under the task, or the very death again from the same save, is no further
    // death of Abe's at this place: the six that give up the only way to a Mudokon are his own, each a different one.
    // CountsAsAbesDeath. FeeCo Depot's path 4: the same death at 1262,720 six times over from one save, "Cross well ...:
    // Abe has died 6 times"; the Mines' path 5: a Mudokon run over by the car three times, the ride given up for it.)
    const std::pair<s32, s32> deathCell{mAbe.mX / 25, mAbe.mY / 20};
    const std::array<s32, 3> deathNow{static_cast<s32>(mAbe.mFrame), mAbe.mX, mAbe.mY};
    const bool counts = CountsAsAbesDeath(SavesMudokons(), mMudDeath, mLastDeathAt, deathNow[0], deathNow[1], deathNow[2], mCellSameDeaths[deathCell]);
    mLastDeathAt = deathNow;
    if (!counts && !mMudDeath)
    {
        mCellSameDeaths[deathCell]++;
        Log("died at the frame and place of the last death: not counted as another of Abe's at it");
    }
    const s32 deathsHere = counts ? ++mDeathCells[deathCell] : mDeathCells[deathCell];
    if (mTask && !mTaskAction.empty())
    {
        mDiedDoing.insert(mTaskAction);
    }
    // (AE, saving them, in the Brewery: and the same thing again and again wherever it kills him: given up as for six at one
    // place. Zulag 9's third executive office, the fart from Brew#13005 for Slig#9010: shot at 1187, 1212, 1262 and 1312
    // in turn, never six at one, for 40,000 frames and on, s22/brew/z9_57L. Kept past the rewinds that forget what was
    // given up: after that each death at it gives it up again.)
    // (not a crossing: a way given up for good there may be the only one, and the deaths at one place see to those.
    // Candidate 25's full run, nec/smg25: "giving up on Cross walk 912,460->937,460: Abe has died 12 times at it".)
    const s32 actionDeaths = counts && mIsAe && SavesMudokons() && mWorld.mBrewery && mTask && !mTaskAction.empty() && mTaskAction.rfind("Cross ", 0) != 0 ? ++mBreweryActionDeaths[mTaskAction] : 0;
    if (counts && !sweeping && deathsHere < 6 && actionDeaths >= 8 && mFailedActions[mTaskAction] < 2)
    {
        mFailedActions[mTaskAction] = 2;
        Log("giving up on " + mTaskAction + ": Abe has died " + std::to_string(actionDeaths) + " times at it");
        if (mKnow)
        {
            mKnow->mDeathGiveUp = true;
        }
    }
    if (counts && !sweeping && (deathsHere == 6 || deathsHere == 12))
    {
        // The same place again and again: what he was doing there doesn't work
        // (where there is another way to where it goes, as below: the only way ruled out leaves no plan. FeeCo's
        // Executive Offices in the run from Bonewerkz: the walk at 1209,369, the one way back along that ledge,
        // ruled out after six deaths by its flying Slig.)
        // (AO: with a flying mine in sight on this screen, the way is one it leaves no time for after all: kept for the
        // planner as one that wants it gone, MineBlockEdge. The Stock Yards' way back, path 4's screen the alarm sets
        // its mine going round on: "throw the rock and take out the hovering mine. Make sure you are standing far to the
        // left so the shockwave doesn't kill you". Timed, he died there at 3362 and 3412 over and over.)
        // (by the map: the one that got him went up with him, and is not about to be seen. One that goes round from the
        // start, or that its switch has set going.)
        bool flying = false;
        for (const Entity& bomb : mIsAe || !mKnow ? NoneOf<Entity>() : mWorld.mEntities)
        {
            flying = flying || (bomb.mKind == EntityKind::eMovingBomb && !bomb.mGone && bomb.mHalf == mAbe.mHalfScale && (bomb.mInputs[0] <= 1 || mWorld.Switch(bomb.mInputs[0], true) != 0) &&
                                mKnow->mNav.CameraOf(bomb.CentreX(), bomb.mY2 - 5) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5));
        }
        if (mCurrentEdge >= 0 && mKnow)
        {
            if (flying && deathsHere == 6)
            {
                MineBlockEdge(mCurrentEdge);
            }
            // (Zulag 2: not a way the flying Sligs' grenades got him on: it is the way, at a run, and the timing is what changes)
            else if (DeathsMayBan(mCurrentEdge) && !Zulag2Chase())
            {
                BanEdge(mCurrentEdge);
            }
        }
        // (AE, saving them: not an action the goal has no plan without, MayGiveUp: with it given up, nothing is left to do. The Barracks'
        // path 1, RND 62: the throw at Slig#12006 given up after six deaths at 237, its only way out; "no way out known", STUCK.)
        const bool onlyWay = mIsAe && SavesMudokons() && mTask && mAltFor == mTaskAction && !MayGiveUp(mAltHas ? 1 : 0, false);
        if (onlyWay && mFailedActions[mTaskAction] < 2)
        {
            Log("not giving up on " + mTaskAction + ": Abe has died " + std::to_string(deathsHere) + " times at " + std::to_string(mAbe.mX) + "," + std::to_string(mAbe.mY) + ", but the goal has no plan without it");
        }
        if (mTask && !mTaskAction.empty() && !onlyWay)
        {
            mFailedActions[mTaskAction] = 2;
            Log("giving up on " + mTaskAction + ": Abe has died " + std::to_string(deathsHere) + " times at " + std::to_string(mAbe.mX) + "," + std::to_string(mAbe.mY));
            // (AE, saving them: and not again from somewhere else in the path either. The Barracks' path 5: the hoist down
            // at 2687,2179 into region 75, given up after six deaths at 2687,2412 and let go again as soon as the rewind
            // put him back at 2562,1760, far enough off; 38 deaths and the run's time gone.)
            // (AE, saving them: and when it was on the way somewhere new, that place is not looked for again: it was only a
            // look about. The Barracks' path 5: the hoist down at 2687,2179 into region 75, given up after six deaths and
            // gone for again as somewhere new after each rewind put him far enough off; 38 deaths. Not for good otherwise:
            // the Mines' path 4, the lift called back with Lever#11000, given up after six and done on a later try.)
            if (mIsAe && SavesMudokons() && mKeptGoalId.Is(GoalKind::eSomewhereNew) && mRegionTries[mRegionGoal] < 3)
            {
                mRegionTries[mRegionGoal] = 3;
                Log("no more looking about in region " + std::to_string(mRegionGoal.second) + ": the way there killed him");
            }
            if (mKnow)
            {
                mKnow->mDeathGiveUp = true;
            }
        }
    }
    if (counts && !sweeping && deathsHere >= 20)
    {
        const std::string why = "Abe keeps dying at " + std::to_string(mAbe.mX) + "," + std::to_string(mAbe.mY) + (mTask ? " doing " + mTask->Name() : "");
        if (!SweepInstead(map, why))
        {
            Stuck(StuckWhy::eOther, why);
        }
        return;
    }
    // (AE, saving them: a switch only tried for what it may open, that a Slog awake by him killed him on the way to: not
    // tried again in this path. Bonewerkz' path 4, Try switch 131: PullRing#10002 past the floor of the three Slogs of
    // 1551..1625,1760, which woke; 15 deaths a run, and the way on (wheel 133) never wanted it.)
    if (mIsAe && SavesMudokons() && mExploring >= 1000 && mExplored.count({mAbe.mLevel * 1000 + mAbe.mPath, mExploring}) == 0)
    {
        bool slogBy = false;
        for (const SlogAt& slog : mWorld.mSlogs)
        {
            slogBy = slogBy || (!slog.mAsleep && std::abs(slog.mX - mAbe.mX) < 300 && std::abs(slog.mY - mAbe.mY) < 100);
        }
        if (slogBy)
        {
            Log("switch " + std::to_string(mExploring - 1000) + " was tried for what it may open, and a Slog got Abe on the way: no more of it in this path");
            mExplored.insert({mAbe.mLevel * 1000 + mAbe.mPath, mExploring});
            // (and what was being done for it is not gone on with from the rewind: it went on, 14 more deaths)
            if (mTask && !mTaskAction.empty())
            {
                mFailedActions[mTaskAction] = 2;
            }
            if (mKnow)
            {
                mKnow->mDeathGiveUp = true;
            }
        }
    }
    mPilotActive = false;
    mBits = 0;
    if (mCurrentEdge >= 0 && mKnow)
    {
        const EdgeKind kind = mKnow->mNav.Edges()[mCurrentEdge].mKind;
        if (!sweeping && (kind == EdgeKind::eFall || kind == EdgeKind::eHop || kind == EdgeKind::eRunJump) && counts && ++mEdgeDeaths[mCurrentEdge] >= 2)
        {
            // (where there is another way to where it goes. The only way is tried again, a little later each
            // time, until the same cell has killed him twenty times: ruled out after two, it left no plan at
            // all. Bonewerkz' path 2, the hop at 3512,1240; the Scrab trial's last drop.)
            const bool another = DeathsMayBan(mCurrentEdge);
            if (another && !Zulag2Chase())
            {
                BanEdge(mCurrentEdge);
            }
        }
        mCurrentEdge = -1;
    }
    // (AE, saving them: a Mudokon that is not the action's died: not a death of its. The Barracks' blast that took another's and his own.)
    const auto notOwnAt = mActionNotOwnAt.find(mTaskAction);
    const bool diedHereBefore = notOwnAt != mActionNotOwnAt.end() && notOwnAt->second[0] == mAbe.mX && notOwnAt->second[1] == mAbe.mY;
    const bool ownDeath = DeathIsTasks(mIsAe, SavesMudokons(), mMudDeath, mTaskAction, mDeadMudIds, diedHereBefore);
    if (!ownDeath)
    {
        mActionNotOwnAt[mTaskAction] = {mAbe.mX, mAbe.mY};
        Log("a Mudokon that " + mTaskAction + " is not about died: not counted toward giving it up");
    }
    if (mTask && mTaskOptional && !mTaskAction.empty() && mMudDeath && ownDeath)
    {
        mActionMudDeaths[mTaskAction]++;
    }
    // Three deaths at a rescue or a kill: not worth a fourth, the run goes on without it
    // (AO, saving them: not one at the very frame and place of the last, SameDeathAgain. The Rupture Farms return's path 15: #11005
    // led under the saw of 5493..5519 died at f=7393 with the save gone back to at 7386, the Mudokon under the saw already; the same
    // death again made three with one at 6586, and the rescue was given up with the save of 7268 never tried.)
    bool sameDeath = false;
    if (mTask && mTaskOptional && !mTaskAction.empty())
    {
        const auto last = mActionDeathAt.find(mTaskAction);
        sameDeath = last != mActionDeathAt.end() && SameDeathAgain(mIsAe, SavesMudokons(), last->second, static_cast<s32>(mAbe.mFrame), mAbe.mX, mAbe.mY, mActionSameDeaths[mTaskAction]);
        mActionDeathAt[mTaskAction] = {static_cast<s32>(mAbe.mFrame), mAbe.mX, mAbe.mY};
        if (sameDeath)
        {
            mActionSameDeaths[mTaskAction]++;
            Log("died at " + mTaskAction + " at the frame and place of the last death: not counted as another try");
        }
    }
    if (mTask && mTaskOptional && !mTaskAction.empty() && !sameDeath && ownDeath && ++mActionDeaths[mTaskAction] >= 3 && mFailedActions[mTaskAction] < 2)
    {
        mFailedActions[mTaskAction] = 2;
        Log("giving up on " + mTaskAction + ": it killed Abe " + std::to_string(mActionDeaths[mTaskAction]) + " times");
        if (!mIsAe && SavesMudokons())
        {
            mDeathGiveUps[mAbe.mLevel * 1000 + mAbe.mPath].insert(mTaskAction);
        }
        // (AE, every Mudokon to save: a rescue given up for Mudokons killed alone, once, is tried again after the next saved)
        if (mIsAe && SavesMudokons() && mTaskAction.rfind("Rescue ", 0) == 0 && mActionMudDeaths[mTaskAction] >= mActionDeaths[mTaskAction] && mMudRetried.count(mTaskAction) == 0)
        {
            mMudGiveUps.insert(mTaskAction);
        }
    }
    mMissRewind = false;
    mStrandRewind = false;
    // AE, saving them all: a side trip that has killed him 15 times is given up (the Mudomo vault's secret, path 15: its
    // Fleeches and drills had him 92 times in 20,000 frames, each rewind a new try from a save in it)
    if (ZulagOneTrying() && ZulagOneSpent(++mZulagOneTries, mZulagOneFrames) && GiveUpZulagOne(map, std::to_string(mZulagOneTries) + " deaths"))
    {
        return;
    }
    if (!sweeping && mIsAe && SavesMudokons() && mSideTrips.count(mAbe.mPath) != 0 && mTripsGivenUp.count(mAbe.mLevel * 1000 + mAbe.mPath) == 0 &&
        ++mTripDeaths[mAbe.mLevel * 1000 + mAbe.mPath] >= kTripDeaths && GiveUpTrip(map, "died " + std::to_string(kTripDeaths) + " times in it"))
    {
        return;
    }
    if (mCheckpoints.empty())
    {
        Stuck(StuckWhy::eOther, "died with nothing to go back to");
        return;
    }
    if (sweeping)
    {
        if (!SweepInstead(map, "died again"))
        {
            // (AO, saving them: what he was doing is ruled out for this path for good, and the run goes on from the path's first save
            // with another plan, as it did not for the Lure of the Scrabania temple's path 3: STUCK, 632 deaths, with the way out
            // there for the taking. Only the end when what killed him was no action's.)
            if (RuleOutTheDeadlyAction())
            {
                Log("died again at every moment tried: " + mTaskAction + " is ruled out in this path, back to its first save");
                mResort = kSweepTries;
                // (the path's first save, not the run's: kept to the run's very first, the Scrabania temple's path 6 on
                // seed 1 went back to RuptureFarms' first frame with lever 7005 ruled out, and played on from there to be
                // STUCK in Paramonia, aosa/bs1)
                std::vector<s32> keys;
                for (const Saved& s : mCheckpoints)
                {
                    keys.push_back(s.mPathKey);
                }
                mCheckpoints.resize(RuledOutSavesKept(keys, mAbe.mLevel * 1000 + mAbe.mPath));
                mCheckpoints.back().mAttempts = 0;
                RewindTo(map, mCheckpoints.back());
                return;
            }
            StuckNow("died again, at every moment tried (" + std::string(mTask ? mTask->Name() : "no task") + ")");
        }
        return;
    }
    // Dead on the very frame the last try from here died on: it was settled before this checkpoint
    if (mCheckpoints.back().mLastDeathFrame == mAbe.mFrame)
    {
        mCheckpoints.back().mAttempts = std::max(mCheckpoints.back().mAttempts, kAttemptsPerCheckpoint);
    }
    mCheckpoints.back().mLastDeathFrame = mAbe.mFrame;
    // Enough tries from here: what went wrong happened earlier
    // (not back into the path before: what the bot knows is not put back with a save, and from a save of another
    // path it has each time ended with no plan, far from where things went wrong. Necrum from the Scrab vault,
    // the Executive Office from Phleg's, the vault's path 5 from the trial.)
    if (GoBackFromTriesUsed())
    {
        RewindTo(map, mCheckpoints.back());
        return;
    }
    Saved& saved = mCheckpoints.back();
    if (saved.mAttempts >= kAttemptsPerCheckpoint * 2)
    {
        const std::string why = "died " + std::to_string(saved.mAttempts) + " times from the oldest checkpoint" + (mTask ? " doing " + mTask->Name() : "");
        if (!SweepInstead(map, why))
        {
            Stuck(StuckWhy::eOther, why);
        }
        return;
    }
    saved.mAttempts++;
    mAttempt = saved.mAttempts;
    // (back in an earlier path, perhaps: that is no leaving of the one he was in)
    mErrandPath = -1;
    Log("died (" + std::string(mTask ? mTask->Name() : "no task") + "), back to f=" + std::to_string(saved.mCheckpoint.mFrame) + " try " + std::to_string(mAttempt));
    // (AO, saving them: the way out planned in the try that died, once a missed grenade left the rescues no plan, is not kept on
    // from the save before the throw: there the rescues are planned again. RuptureFarms' path 16 on seeds 3 and 4: the grenade
    // for Slig#9009 missed (it stood by Mudokon#9008 to beat it), "Leave the path" was planned, he died on it, and from the
    // save before the lever was pulled the way out was kept: 9008, 10011 and 10012 left behind.)
    if (!mKeptPlan.empty() && KeptWayOutStale(mIsAe, SavesMudokons(), mKeptLeftSaves, mKeptMadeAt, saved.mCheckpoint.mFrame))
    {
        Log("the way out kept was planned after this save, with rescues left unplanned: thought out again");
        mKeptPlan.clear();
    }
    RewindTo(map, saved);
    // (AE, saving them: dead in a secret past a Scrab, not given up yet, and back to a save in another path: the way into
    // the secret's path from there is as it was before he went in, so that it is gone into again, mSecretOutDeaths)
    if (secretPath >= 0 && mSecretPortal >= 0 && saved.mPathKey != secretPath)
    {
        mSecretOutDeaths[secretPath] = mSecretDeaths;
        const auto know = mKnowledge.find({saved.mPathKey / 1000, saved.mPathKey % 1000});
        for (std::size_t i = 0; know != mKnowledge.end() && i < know->second.mNav.Exits().size(); i++)
        {
            const NavFeature& f = know->second.mNav.Input().mFeatures[know->second.mNav.Exits()[i].mFeature];
            auto uses = know->second.mExitUses.find(static_cast<s32>(i));
            if (f.mDestPath == secretPath % 1000 && (f.mDestLevel < 0 || f.mDestLevel == secretPath / 1000) && uses != know->second.mExitUses.end() && uses->second > 0)
            {
                uses->second--;
                Log("the secret's path " + std::to_string(secretPath % 1000) + " is gone into again from the save in path " + std::to_string(saved.mPathKey % 1000) + " (" + std::to_string(mSecretDeaths) + " deaths in it)");
            }
        }
    }
    // Each try from the same save begins a little later than the one before: begun on the same frame it is the
    // same try, to the frame he dies on, wherever nothing was learnt from the death. (The Scrab trial's last
    // ledge: the Scrab stood under it each of thirteen times, as it never did in a run of the trial alone.)
    // (from the second try on: the first is as it always was, with whatever the death taught)
    mHold = 3 * std::max(0, mAttempt - 1);
}

// AO, saving them: the action he died at in every try is taken out of the plans of this path for good (Bot::Replan: three deaths
// at an action keep it out). False where there is none to rule out or it is out already.
bool Bot::RuleOutTheDeadlyAction()
{
    if (mIsAe || !SavesMudokons() || !mTask || mTaskAction.empty() || mCheckpoints.empty() || mRuledOut.count({mAbe.mLevel * 1000 + mAbe.mPath, mTaskAction}) != 0)
    {
        return false;
    }
    mRuledOut.insert({mAbe.mLevel * 1000 + mAbe.mPath, mTaskAction});
    mFailedActions[mTaskAction] = 2;
    mActionDeaths[mTaskAction] = std::max(mActionDeaths[mTaskAction], 3);
    return true;
}

bool Bot::SweepInstead(BaseMap& map, const std::string& why)
{
    // AO only, and only where the bot would otherwise stop for good: a death that keeps coming whatever is given up
    // on, with no rewinds for being stuck left in this path (Bot::Stuck). What is left is a race whose window is a
    // frame or two wide, which the game being the same each time lets a sweep find where working it out can't: the
    // newest save again, each try held back two frames more than the last, up to a Scrab's whole round. (The Scrabs'
    // nest, camera 11: in at a run, turn and jump for the hoist at 7483 with camera 10's floor Scrab after him. By
    // hand he lives when it comes onto the screen 32 or 33 frames after him, and dies at 21, 22, 34 and 38.)
    // (not while a give-up still leaves another plan: Zulag 3's path 5, a running jump past a mine that no moment
    // saves, swept from the first deaths on, never went off for the grenades that blow it up.)
    if (mIsAe || mCheckpoints.empty() || mResort >= kSweepTries || (mAuto && LookNow()))
    {
        return false;
    }
    const s32 key = mAbe.mLevel * 1000 + mAbe.mPath;
    if (mResort == 0)
    {
        if (mCheckpoints.size() >= 2 && mStuckRewinds[key] < 12)
        {
            return false;
        }
        mResortScreen = ScreenKey();
        // (from a save made before the screen of the death, in the same path: one made on it is mid-race, the thing
        // after him already, and held back there he only dies later. The Scrabs' nest: the save at 7558,798 with the
        // Scrab at 7383 coming, swept 40 times for nothing.)
        std::size_t from = mCheckpoints.size() - 1;
        while (from > 0 && mCheckpoints[from].mScreenKey == mResortScreen && mCheckpoints[from - 1].mPathKey == mCheckpoints[from].mPathKey)
        {
            from--;
        }
        mResortFrame = mCheckpoints[from].mCheckpoint.mFrame;
        mResortDeath = mAbe.mFrame > mResortFrame ? mAbe.mFrame - mResortFrame : 0;
    }
    // (each try from the same save: the ones made on the way in the try before are dropped)
    while (mCheckpoints.size() > 1 && mCheckpoints.back().mCheckpoint.mFrame > mResortFrame)
    {
        mCheckpoints.pop_back();
    }
    Saved& saved = mCheckpoints.back();
    const s32 hold = 2 * mResort;
    mResort++;
    mPilotActive = false;
    mBits = 0;
    mCurrentEdge = -1;
    mErrandPath = -1;
    Log(why + ": the last resort, back to f=" + std::to_string(saved.mCheckpoint.mFrame) + " (" + std::to_string(saved.mX) + "," + std::to_string(saved.mY) + ") held back " + std::to_string(hold) + " frames (" + std::to_string(mResort) + " of " +
        std::to_string(kSweepTries) + ")");
    RewindTo(map, saved);
    mHold = hold;
    return true;
}

bool Bot::DeathsMayBan(s32 edge) const
{
    // (AO, saving them: not the only way the ones he leads have, a fall off a floor's end: a way ruled out for its deaths is
    // ruled out for theirs too (the lead's costs), and his own ways round it, a hop or a hoist down, are no way for them.
    // The Rupture Farms return's path 4 on seed 2: the fall 2588,675->2538,774 banned after two deaths under the Sligs
    // walking the floor below while #5006 followed him; from then on "no way the ones following him can come by just now",
    // the rescue given up, and on coming back with those Sligs gone the same, c104a_s2. What killed him there is a Slig on
    // the landing, which the costs see each time as it is.)
    if (!mKnow || edge < 0)
    {
        return false;
    }
    // (only while one follows him: on his own, a fall into a floor that kills is ruled out as ever. Paramonian Temple's path 4: the
    // fall 2363,720->2388,818 into the Paramites' floor, kept, and Abe died there to the end of the run, c105t1.)
    bool led = false;
    for (const Entity& e : mWorld.mEntities)
    {
        led = led || (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing);
    }
    const EdgeKind kind = mKnow->mNav.Edges()[edge].mKind;
    const bool theirs = kind == EdgeKind::eWalk || kind == EdgeKind::eFall || kind == EdgeKind::eLift;
    const bool hisOther = OtherWayThan(edge);
    return DeathsMayBanBy(mIsAe, SavesMudokons(), led, theirs, hisOther, hisOther && OtherWayThan(edge, true));
}

s32 Bot::CountUse(const std::string& key)
{
    const auto was = mUsesDoneGone.find(key);
    s32& count = mUsesDone[key];
    count = UsesDoneAfter(count, was != mUsesDoneGone.end() ? was->second : mFliersSeenGone, mFliersSeenGone);
    mUsesDoneGone[key] = mFliersSeenGone;
    return count;
}

void Bot::ForgetVisit(s32 level, s32 path)
{
    const s32 key = level * 1000 + path;
    const std::string prefix = std::to_string(level) + "/" + std::to_string(path) + " ";
    s32 given = 0;
    for (auto it = mGoalsGivenUp.begin(); it != mGoalsGivenUp.end();)
    {
        given += it->first == key ? 1 : 0;
        it = it->first == key ? mGoalsGivenUp.erase(it) : std::next(it);
    }
    for (auto it = mGoalStarts.begin(); it != mGoalStarts.end();)
    {
        it = it->first.first == key ? mGoalStarts.erase(it) : std::next(it);
    }
    s32 uses = 0;
    for (auto it = mUsesDone.begin(); it != mUsesDone.end();)
    {
        const bool his = it->first.rfind(prefix, 0) == 0;
        uses += his ? 1 : 0;
        if (his)
        {
            // (a use given up for being done over and over is let in again with the count)
            const std::string action = it->first.substr(prefix.size());
            if (it->second >= 6 && mFailedTotal[action] == 6)
            {
                mFailedActions.erase(action);
                mFailedTotal.erase(action);
                mFailedWhere.erase(action);
            }
            mUsesDoneGone.erase(it->first);
        }
        it = his ? mUsesDone.erase(it) : std::next(it);
    }
    mStuckRewinds[key] = 0;
    mGiveUpRetries.erase(key);
    if (given > 0 || uses > 0)
    {
        Log("path " + std::to_string(path) + " come into anew: its " + std::to_string(given) + " goals given up and " + std::to_string(uses) + " uses counted on the last visit are forgotten");
    }
}

void Bot::RetryGiveUpsHere()
{
    const s32 key = mAbe.mLevel * 1000 + mAbe.mPath;
    for (const std::string& again : DeathGiveUpsAgain(mDeathGiveUps, mDeathRetried, key))
    {
        Log("back in path " + std::to_string(mAbe.mPath) + ": " + again + ", given up for a Slig of then, is tried once more");
        mFailedActions.erase(again);
        mActionDeaths.erase(again);
        mFleeTurns.erase({key, again});
    }
}

std::vector<std::string> Bot::DeathGiveUpsAgain(const std::map<s32, std::set<std::string>>& giveUps, std::set<std::string>& retried, s32 key)
{
    std::vector<std::string> again;
    const auto here = giveUps.find(key);
    for (const std::string& name : here != giveUps.end() ? here->second : std::set<std::string>())
    {
        if (retried.insert(name).second)
        {
            again.push_back(name);
        }
    }
    return again;
}

bool Bot::DeathsMayBanBy(bool ae, bool saves, bool led, bool theirs, bool hisOther, bool theirOther)
{
    return hisOther && (ae || !saves || !led || !theirs || theirOther);
}

bool Bot::OtherWayThan(s32 edge, bool theirs) const
{
    // (not by what a switch has shut: a mine's cell is no other way. Bonewerkz' path 2 in the run from the Mines:
    // the hops over its mines ruled out for the walk through them, which is no way at all.)
    const NavGraph& graph = mKnow->mNav;
    const NavEdge& dying = graph.Edges()[edge];
    const s32 to = dying.mTo;
    const NavGraph::EdgeCost cost = EdgeCostFn();
    std::vector<s32> other;
    return graph.FindPath(dying.mFrom, [to](s32 n)
                          { return n == to; }, [this, &cost, &graph, edge, theirs](const NavEdge& e) -> s32
                          {
                              if (theirs && e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eFall && e.mKind != EdgeKind::eLift)
                              {
                                  return -1;
                              }
                              s32 sw = 0;
                              s32 open = 0;
                              if (graph.Condition(e, &sw, &open) && mWorld.Switch(sw) != open)
                              {
                                  return -1;
                              }
                              return &e == &graph.Edges()[edge] ? -1 : cost(e);
                          }, other);
}

std::set<s32> Bot::BeenPaths(const Profile& profile, const std::string& levelName)
{
    std::set<s32> out;
    const std::string prefix = levelName + "/";
    for (const std::string& word : profile.mBeen)
    {
        if (word.size() > prefix.size() && word.compare(0, prefix.size(), prefix) == 0 && word.find_first_not_of("0123456789", prefix.size()) == std::string::npos)
        {
            out.insert(std::stoi(word.substr(prefix.size())));
        }
    }
    return out;
}

s32 Bot::FirstSaveAfterRescue(const std::vector<std::pair<s32, s32>>& saves, s32 key)
{
    // (the saves of this path at the end of the list: the last one of them with more saved than the one before it, and
    // the first after that with as many)
    s32 after = -1;
    for (std::size_t i = saves.size(); i-- > 1 && saves[i].first == key;)
    {
        if (saves[i - 1].first == key && saves[i].second > saves[i - 1].second)
        {
            after = static_cast<s32>(i);
            break;
        }
    }
    return after;
}

// (AO, saving them: stuck with no plan from the third rewind on, back at the path's first save, the one-way step he took
// between that save and where he got stuck, a portal, well or drop with no edge back, is kept ruled out for the tries
// after: what it leads to has no plan in it and no way out. The Stock Yards' path 2: Secret Area C by the portal of
// 1572,702 lets him out in the pocket left of the pillar of 4524; twelve rewinds took it twelve times, a10.)
void Bot::BanTheWayIn(StuckWhy why)
{
    const s32 key = mAbe.mLevel * 1000 + mAbe.mPath;
    if (!mIsAe && SavesMudokons() && mKnow && mStuckRewinds[key] >= 3 && mLastOneWay.first == key && mLastOneWay.second >= 0 && why == StuckWhy::eNoPlan &&
        mPocketBans[{mAbe.mLevel, mAbe.mPath}].insert(mLastOneWay.second).second)
    {
        Log("the way in by edge " + std::to_string(mLastOneWay.second) + " led to no plan: not that way again");
        KeepDeadly();
    }
}

bool Bot::KeepsPathsBeenOverABlankSave(bool saves, bool hasMemory)
{
    return saves && !hasMemory;
}

bool Bot::ReentryForgivesMineBlocks(bool ae, bool saves, s32 times)
{
    return !ae && saves && times >= 3;
}

s32 Bot::PathEntryLimit(bool ae, bool saves)
{
    return !ae && saves ? 4 : 6;
}

// Into a path again: the hash of what could have changed since he last came into it. AO saving them: a rescue or a death in
// between is a change (RuptureFarms return's path 1 was "back and forth" with the rescued count 1 -> 3 in between)
u64 Bot::PathEntrySeen() const
{
    u64 seen = 1469598103934665603ull;
    for (s32 sw = 0; sw < 256; sw++)
    {
        seen = (seen ^ static_cast<u64>(mWorld.Switch(sw) & 0xff)) * 1099511628211ull;
    }
    seen = (seen ^ static_cast<u64>(mWorld.mRocks + 1)) * 1099511628211ull;
    if (!mIsAe && SavesMudokons())
    {
        seen = (seen ^ static_cast<u64>(mWorld.mRescued + 1)) * 1099511628211ull;
        seen = (seen ^ static_cast<u64>(mWorld.mKilled + 1)) * 1099511628211ull;
    }
    return seen;
}

void Bot::GiveUpUnsaved(s32 key)
{
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && !e.mGone && mStuckGoals[key].insert(e.mId).second)
        {
            Log("stuck with no plan: Mudokon#" + std::to_string(e.mId) + " given up on this path");
        }
    }
}

// (AO, saving them: what a stuck with no plan gave up on stands until what shut the way on there is open: a switch that an
// action at the edge of his reach needed holds. Not any switch: Scrabania Temple's path 6, stuck at 1389,213 behind the one-way
// portal to Mudokon#10002 (nothing at the edge there), tried again for the lever on his own way out, sw21, and stuck in there
// again, back to the path's start each time, and he never left. The Rupture Farms return's path 18: stuck at 2463,313, the
// roll at 315,317 shut by sw84, the two Sligs the zone of sw49 let out killing him, and 3006, 5009 and 7012 given up; back at
// the path's first save, the Slig taken over shot both and pulled sw84, and the three are goals again.)
void Bot::StuckGoalsAgain(const Domain& domain)
{
    const s32 here = mAbe.mLevel * 1000 + mAbe.mPath;
    const auto stuck = mStuckGoals.find(here);
    if (mIsAe || !SavesMudokons() || stuck == mStuckGoals.end())
    {
        return;
    }
    const Goap::Fact open = OpenerHeld(mStuckOpeners[here], domain.mStart);
    for (const u32 id : open.mKey != 0 ? stuck->second : std::set<u32>())
    {
        if (mGoalsGivenUp.erase({here, "Save Mudokon#" + std::to_string(id)}) != 0)
        {
            Log("Mudokon#" + std::to_string(id) + " tried again: switch " + std::to_string(static_cast<s32>(open.mKey) - 1000) + " is " + std::to_string(open.mValue) + ", which shut the way on at a stuck with no plan here");
        }
    }
}

// (Bot.hpp)
bool Bot::DeathIsTasks(bool ae, bool saves, bool mudDeath, const std::string& action, const std::vector<u32>& dead, bool diedHereBefore)
{
    if (!ae || !saves || !mudDeath || dead.empty() || diedHereBefore)
    {
        return true;
    }
    for (const u32 id : dead)
    {
        const std::string tag = "Mudokon#" + std::to_string(id);
        const std::size_t at = action.find(tag);
        // (the id whole: #1005 is not #10050)
        if (at != std::string::npos && (at + tag.size() >= action.size() || action[at + tag.size()] < '0' || action[at + tag.size()] > '9'))
        {
            return true;
        }
    }
    return false;
}

bool Bot::SameDeathAgain(bool ae, bool saves, const std::array<s32, 3>& last, s32 frame, s32 x, s32 y, s32 uncounted)
{
    return !ae && saves && uncounted < kSameDeathsFree && last[0] == frame && last[1] == x && last[2] == y;
}

// (Bot.hpp)
// Who has killed the Mudokon of the action in hand (the one led or rescued, else Abe's nearest), for the log: the nearest awake Slig,
// flying Slig or Slog. The victim's own count is kept per Mudokon (mVictimDeaths).
void Bot::NoteStand(std::pair<s32, s32>& t, s32 motion)
{
    // motion 0: standing; 5: the turn that ends a stand at an end of its beat (Slig::Motion_5_TurnAroundStanding)
    if (motion == 0)
    {
        t.first++;
        return;
    }
    if (t.first > 0 && motion == 5)
    {
        t.second = t.second == 0 ? t.first : std::min(t.second, t.first);
    }
    t.first = 0;
}

void Bot::NoteStands()
{
    for (const SligAt& slig : mWorld.mSligs)
    {
        if (slig.mZShoot && !slig.mPossessed && slig.mSeen)
        {
            NoteStand(mStands[StandKey(slig)], slig.mMotion);
        }
    }
}

std::string Bot::MudokonKillerNote()
{
    s32 vx = mAbe.mX;
    s32 vy = mAbe.mY;
    u32 victim = 0;
    const std::size_t hash = mTaskAction.find("Mudokon#");
    if (hash != std::string::npos)
    {
        victim = static_cast<u32>(std::atoi(mTaskAction.c_str() + hash + 8));
        const Entity* e = mWorld.Find(victim);
        if (e)
        {
            vx = e->mLive ? e->mLiveX : e->CentreX();
            vy = e->mLive ? e->mLiveY : e->mY2;
        }
    }
    std::string who;
    s32 best = 1 << 30;
    const auto consider = [&](const std::string& what, s32 x, s32 y)
    {
        const s32 d = std::abs(x - vx) + std::abs(y - vy);
        if (d < best && d < 900)
        {
            best = d;
            who = what + " at " + std::to_string(x) + "," + std::to_string(y);
        }
    };
    for (const FlierAt& f : mWorld.mFliers)
    {
        consider("a flying Slig", f.mX, f.mY);
    }
    for (const SligAt& slig : mWorld.mSligs)
    {
        if (!slig.mAsleep && !slig.mPossessed)
        {
            consider("Slig", slig.mX, slig.mY);
        }
    }
    for (const SlogAt& slog : mWorld.mSlogs)
    {
        if (!slog.mAsleep)
        {
            consider("Slog", slog.mX, slog.mY);
        }
    }
    if (victim != 0)
    {
        ++mVictimDeaths[victim];
    }
    return victim == 0 ? std::string() : ": Mudokon#" + std::to_string(victim) + " (" + std::to_string(mVictimDeaths[victim]) + " times), nearest " + (who.empty() ? std::string("nothing awake") : who);
}

bool Bot::CountsAsAbesDeath(bool saves, bool mudokonDied, const std::array<s32, 3>& last, s32 frame, s32 x, s32 y, s32 uncounted)
{
    return !saves || (!mudokonDied && !SameDeathAgain(false, saves, last, frame, x, y, uncounted));
}

bool Bot::FleeTurnsGiveUp(bool ae, const std::string& action, s32 turns, s32 failed)
{
    return !ae && !action.empty() && turns >= kFleeTurns && failed < 2;
}

void Bot::NoteFleeTurn()
{
    if (mIsAe || mTaskAction.empty())
    {
        return;
    }
    const s32 turns = ++mFleeTurns[{mAbe.mLevel * 1000 + mAbe.mPath, mTaskAction}];
    if (FleeTurnsGiveUp(mIsAe, mTaskAction, turns, mFailedActions[mTaskAction]))
    {
        mFailedActions[mTaskAction] = 2;
        Log("giving up on " + mTaskAction + ": the reflex off a floor turned him back from it " + std::to_string(turns) + " times");
        // (a rescue or a kill so given up is tried once more back in this path from another, RetryGiveUpsHere: the Slig he ran from
        // is elsewhere by then. The Rupture Farms return's path 4: #5006's lead down off 2588,675 turned back three times by the Slig
        // of 2363..2538, and on the next visit "can't be had from here"; a few frames off, it failed with no give-up and went through.)
        if (SavesMudokons() && mTaskOptional)
        {
            mDeathGiveUps[mAbe.mLevel * 1000 + mAbe.mPath].insert(mTaskAction);
        }
    }
}

} // namespace BotAe
