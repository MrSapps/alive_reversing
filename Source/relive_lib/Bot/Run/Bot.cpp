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
#include "../Actions/Sligs/Hide.hpp"
#include "../NavGraph.hpp"
#include "../BombCycle.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "BotHelpers.hpp"
#include "../World/NavGraphHelpers.hpp"
#include "../../data_conversion/relive_tlvs.hpp"
#include "Update/UpdateNotes.hpp"

namespace Bot {

Bot::Bot() = default;

Bot::~Bot()
{
    Input().mAutomationInput = 0;
    // (the task first, while the rest is still there: a ScrabWaryTask puts back the cells the bot was kept to as
    // it goes, and the bot's set of them is gone by the time its members are)
    mReflex.reset();
    mTask.reset();
}

void Bot::Do(const Prim& prim)
{
    mPendingPrim = prim;
    mPilotPending = true;
    mPilotForTask = false;
}

void Bot::Run(std::unique_ptr<Task> task)
{
    mTask = std::move(task);
    mState = BotState::eRunning;
    mWhy.clear();
    mAttempt = 0;
    mCheckpoints.clear();
    mLastCheckpointFrame = 0;
}

void Bot::Start(const Profile& profile)
{
    mProfile = profile;
    AllowAsking(!profile.mNoAsk);
    mRng.Seed(profile.mSeed);
    mAuto = true;
    mReflex.reset();
    mTask.reset();
    mState = BotState::eRunning;
    mWhy.clear();
    mAttempt = 0;
    mCheckpoints.clear();
    mLastCheckpointFrame = 0;
    mFailedActions.clear();
    mHold = 0;
    mLastHealthFp = 0;
    mLastHurtFrame = 0;
    mTryFailed = false;
    mTries = 0;
    mTriesSince = 0;
    mTolerant = false;
    mVary = Lookahead::Way::eSame;
    mTryingAgain = false;
    mSavePlaces.clear();
    mLookGaveUpAt.clear();
    mStallExplored.clear();
    mPopFloor = 0;
    mTryFrames = 0;
    mTryBeganFrame = 0;
    mRepeat.clear();
    mRepeatAt = 0;
    mStartWaits = 0;
    // (the level's graph depends on where the profile says the run has been: made again, in case something was
    // done with the bot before the profile was given, as a script's bot_goto does)
    mLevel = LevelGraph();
    Log("start profile " + profile.Text());
}

void Bot::Stop()
{
    mAuto = false;
    mReflex.reset();
    mTask.reset();
    mPilotActive = false;
    mPilotPending = false;
    mGoToPending = false;
    mState = BotState::eIdle;
}

u32 Bot::SpeakHello() const
{
    return Btn::eSpeak1;
}

u32 Bot::SpeakFollow() const
{
    return Btn::eSpeak2;
}

u32 Bot::SpeakSorry() const
{
    return Btn::eSpeak7;
}

u32 Bot::SpeakSlap() const
{
    return Btn::eSpeak5;
}

u32 Bot::SpeakWork() const
{
    return Btn::eSpeak4;
}

u32 Bot::SpeakAll() const
{
    return Btn::eSpeak6;
}

u32 Bot::SpeakWait() const
{
    // (the third word in both: measured in AO, the third button is Abe's wait (Motion_13_Speak) and the fourth his
    // anger (Motion_10_Speak), as relive's input has them)
    return Btn::eSpeak3;
}

std::string Bot::Report() const
{
    std::string out = "bot f=" + std::to_string(mAbe.mFrame) + " " + GameView::LevelName(mAbe.mLevel) + "/" + std::to_string(mAbe.mPath) + "/" + std::to_string(mAbe.mCamera) + " profile=" + mProfile.Text()
                    + " state=" + (mState == BotState::eDone ? "done" : mState == BotState::eStuck ? "stuck" : mState == BotState::eRunning ? "running" : "idle") + " deaths=" + std::to_string(mDeaths) + " restores=" + std::to_string(mRestores) + (LookNow() ? " tries=" + std::to_string(mTries) : "")
                    + " rescued=" + std::to_string(mWorld.mRescued) + " killed=" + std::to_string(mWorld.mKilled) + "\n";
    if (!mWhy.empty())
    {
        out += "why " + mWhy + "\n";
    }
    out += "task " + (mTask ? mTask->Name() : std::string("none")) + " plan=[" + mPlanText + "]\n";
    out += "effects met=" + std::to_string(mEffects.mMet) + " failed=" + std::to_string(mEffects.mFailed) + "\n";
    out += "abe x=" + std::to_string(mAbe.mX) + " y=" + std::to_string(mAbe.mY) + " " + MoveName(mAbe.mMove) + " face=" + (mAbe.mFacingLeft ? "L" : "R") + " node=" + std::to_string(AbeNode()) + "\n";
    for (const Entity& e : mWorld.mEntities)
    {
        // What is on Abe's screen, and every Mudokon
        if (e.mCamera != mAbe.mCamera && e.mKind != EntityKind::eMudokon)
        {
            continue;
        }
        out += std::string(EntityKindName(e.mKind)) + "#" + std::to_string(e.mId) + " x=" + std::to_string(e.mLive ? e.mLiveX : e.CentreX()) + " y=" + std::to_string(e.mLive ? e.mLiveY : e.mY2);
        if (e.mKind == EntityKind::eMudokon)
        {
            out += e.mGone ? " gone" : e.mFollowing ? " following" : e.mLive ? " here" : " away";
        }
        if (e.mSwitch)
        {
            out += " sw" + std::to_string(e.mSwitch) + "=" + std::to_string(mWorld.Switch(e.mSwitch));
        }
        out += "\n";
    }
    for (const LiftAt& lift : mWorld.mLifts)
    {
        out += "Lift x=" + std::to_string(lift.mX1) + ".." + std::to_string(lift.mX2) + " y=" + std::to_string(lift.mY) + "\n";
    }
    for (const SligAt& slig : mWorld.mSligs)
    {
        out += "Slig x=" + std::to_string(slig.mX) + " y=" + std::to_string(slig.mY) + (slig.mFacingLeft ? " face=L" : " face=R") + (slig.mAsleep ? " asleep" : "") + (slig.mPossessed ? " possessed" : "") + "\n";
    }
    // The last of the log
    std::size_t from = mLog.size();
    for (s32 lines = 0; lines < 25 && from > 0; lines++)
    {
        from = mLog.rfind('\n', from - 2);
        if (from == std::string::npos)
        {
            from = 0;
            break;
        }
    }
    out += "log:\n" + mLog.substr(from == 0 ? 0 : from + 1);
    return out;
}

void Bot::GoTo(s32 x, s32 y, bool half)
{
    mGoToPending = true;
    mGoToX = x;
    mGoToY = y;
    mGoToHalf = half;
    mState = BotState::eRunning;
    mWhy.clear();
}

void Bot::Log(const std::string& text)
{
    char head[96];
    snprintf(head, sizeof(head), "f=%u %d,%d ", mAbe.mFrame, mAbe.mX, mAbe.mY);
    mLog += head;
    mLog += text;
    mLog += "\n";
    LOG_INFO("[bot] %s%s", head, text.c_str());
    mLastLogFrame = mAbe.mFrame;
    if (!mQuietLogging)
    {
        mLastRealLog = mAbe.mFrame;
    }
}

std::string Bot::InputsText() const
{
    std::string out = "start " + std::to_string(mInputsStartFrame) + "\n";
    char line[16];
    for (u32 bits : mInputs)
    {
        snprintf(line, sizeof(line), "%x\n", bits);
        out += line;
    }
    return out;
}

bool Bot::TakeLookBack(s32 key, s32 x, s32 y)
{
    if (mLookGivenUp.count(key) == 0 || mLookGaveUpAt.count({key, x / 25, y / 20}) != 0)
    {
        return false;
    }
    // (a place a save was taken at while looking is not new either)
    if (mSavePlaces.count({key, x / 25, y / 20, static_cast<s32>(mAbe.mMove)}) != 0)
    {
        return false;
    }
    mLookGivenUp.erase(key);
    return true;
}

bool Bot::LookNow() const
{
    // (a level, or one path of it: barracks, barracks/1)
    if (mLookGivenUp.count(mAbe.mLevel * 1000 + mAbe.mPath) != 0)
    {
        return false;
    }
    const std::string level = GameView::LevelName(mAbe.mLevel);
    return mProfile.mLook || std::find(mProfile.mLookIn.begin(), mProfile.mLookIn.end(), level) != mProfile.mLookIn.end() ||
           std::find(mProfile.mLookIn.begin(), mProfile.mLookIn.end(), level + "/" + std::to_string(mAbe.mPath)) != mProfile.mLookIn.end();
}

bool Bot::Hurry() const
{
    return (mHurrySeen && mAbe.mFrame - mHurryFrame <= 90) || TeleRunning();
}

Prim Bot::Keen(Prim prim) const
{
    // (AE, saving them, Zulag 2, the spawner's flying Sligs after him: a running jump begun from a run, not a stand, with its
    // take-off cell on a mine: from the cell before it. At a run from 3062 into the jump over the mines of 2400..2474 he set
    // the one of 2450 off, "run jump left from 2462".)
    if (prim.mKind == Prim::Kind::eRunJump && Zulag2Chase())
    {
        const s32 cell = NavGraph::GridStep(mAbe.mHalfScale);
        const auto offMine = [&](s32& x)
        {
            for (s32 tries = 0; tries < 3 && x != 0; tries++)
            {
                bool onMine = false;
                for (const Entity& mine : mWorld.mEntities)
                {
                    onMine = onMine || (mine.mKind == EntityKind::eMine && !mine.mGone && mine.mHalf == mAbe.mHalfScale && std::abs(mine.mY2 - mAbe.mY) <= 20 && x + 12 >= mine.mX1 && x - 12 <= mine.mX2);
                }
                if (!onMine)
                {
                    break;
                }
                x += prim.mFaceLeft ? cell : -cell;
            }
        };
        // (the jumps chained on from the run he lands in, and this one when it is begun from a run)
        if (!mAbe.Settled())
        {
            offMine(prim.mX);
        }
        offMine(prim.mX2);
        offMine(prim.mX3);
        offMine(prim.mX4);
        // (the jump over 2100..2149 and the one over 1975..2024 as one: let go after the first, he slid onto the mine of 2000)
        // (in whichever place of the chain it comes)
        s32* const chain[4] = {&prim.mX, &prim.mX2, &prim.mX3, &prim.mX4};
        for (s32 k = 0; k < 3 && mKnow->mNav.Input().mZulag2; k++)
        {
            if (*chain[k] != 0 && *chain[k + 1] == 0 && NavGraph::Zulag2NextTakeoff(*chain[k]) != 0)
            {
                *chain[k + 1] = NavGraph::Zulag2NextTakeoff(*chain[k]);
                break;
            }
        }
    }
    // (what was to be sneaked is run too, unless a Slig with a gun is near on his floor with nothing shut between
    // them: the Barracks' Slig bunks, where one walks the floor the naked ones crawl on)
    bool hears = false;
    for (const SligAt& s : mWorld.mSligs)
    {
        hears = hears || (!s.mAsleep && !s.mPossessed && s.mHalf == mAbe.mHalfScale && std::abs(s.mY - mAbe.mY) <= 45 && std::abs(s.mX - mAbe.mX) <= 600 && mKnow &&
                          Domain::FloorOpen(mKnow->mNav.Input(), mWorld, s.mX, mAbe.mX, mAbe.mY, mAbe.mHalfScale));
    }
    // (and with a bone's worth of time among Slogs: what would be walked is run. Zulag 7's first pen, the four
    // cells out through the gate to its ring walked, and the Slog had eaten.)
    const bool timed = BoneRunOn() && (prim.mGait == Gait::eWalk || prim.mGait == Gait::eRun);
    if ((Hurry() || timed) && prim.mKind == Prim::Kind::eMoveTo && !prim.mSlide && prim.mRunUp == 0 && (prim.mGait == Gait::eWalk || prim.mGait == Gait::eRun || (prim.mGait == Gait::eSneak && (!hears || TeleRunning()))) && !mWorld.mInvisible)
    {
        const s32 cells = std::abs(prim.mX - mAbe.mX) / NavGraph::GridStep(mAbe.mHalfScale);
        prim.mGait = Gait::eRun;
        prim.mKeen = true;
        // (from a stand, an even number of cells: run and slid to a stop, see Prim::mSlide)
        prim.mSlide = mAbe.mMove == Move::eIdle && mAbe.Settled() && cells >= 4 && cells <= 8 && cells % 2 == 0;
        return prim;
    }
    // With a flying Slig within two screens of him what would be walked is run, and a run is begun with five cells
    // to go, not six (Pilot): once it is after him it bombs where he was some 50 frames before, on its screen or
    // off it. The Barracks' path 14: the five cells to the lever of 208 walked in 45 frames, he was bombed as he
    // turned from it.
    if (prim.mKind == Prim::Kind::eMoveTo && !prim.mSlide && prim.mRunUp == 0 && (prim.mGait == Gait::eWalk || prim.mGait == Gait::eRun) && mIsAe && !mWorld.mInvisible)
    {
        for (const FlierAt& f : mWorld.mFliers)
        {
            if (f.mHalf == mAbe.mHalfScale && std::abs(f.mX - mAbe.mX) < 750 && std::abs(f.mY - mAbe.mY) < 300)
            {
                prim.mGait = Gait::eRun;
                prim.mKeen = true;
            }
        }
    }
    return prim;
}

// (AE, saving Mudokons: who stands him up from a crouch, said once for each place and asker. The Barracks' Block 1, path 10:
// up and down at 2212,460 for good, by nothing GoToTask says)
void Bot::SayStandUp(const Prim& prim, const std::string& who)
{
    if (!IsAe() || !SavesMudokons() || prim.mKind != Prim::Kind::ePress || (prim.mBits & Btn::eUp) == 0 || mAbe.mMove != Move::eCrouch)
    {
        return;
    }
    const std::string said = "stood up at " + std::to_string(mAbe.mX) + "," + std::to_string(mAbe.mY) + " by " + who;
    if (said != mStandUpSaid)
    {
        mStandUpSaid = said;
        Log(said);
    }
}

void Bot::Think(BaseMap& map)
{
    if (mGoToPending)
    {
        mGoToPending = false;
        Run(GoToTask::To(*this, mGoToX, mGoToY, mGoToHalf));
    }

    // Nothing said for a long while: what it is doing, for whoever reads the log
    if (mAbe.mFrame < mLastLogFrame)
    {
        mLastLogFrame = mAbe.mFrame;
    }
    if (mAbe.mFrame < mLastRealLog)
    {
        mLastRealLog = mAbe.mFrame;
    }
    if (mState == BotState::eRunning && mAbe.mFrame - mLastLogFrame > 600)
    {
        mQuietLogging = true;
        Log(std::string("quiet for a while: task ") + (mTask ? mTask->Name() : "none") + (mReflex ? ", reflex " + mReflex->Name() : "") + ", last did " + mPilot.Current().Text() + (mPilotActive ? "" : " (over)") + (mLastPrimFailed.empty() ? "" : ", which failed: " + mLastPrimFailed) + (mAbe.mTransition ? ", in a transition" : "") + (mRestoring ? ", restoring" : "") + ", abe " + std::to_string(static_cast<s32>(mAbe.mMove)) + " node " + std::to_string(AbeNode()));
        mQuietLogging = false;
    }
    // AO: switch 70 on is the end of the game, done (Key::kGameEnded). GameEnderController plays the ending 50 frames on
    // whatever has become of him: measured in the Boardroom (rf/exp/br_h1.txt), the lever pulled on landing, he was shot
    // by the Sligs it brings 30 frames later and the movie (DRAG, BADEND) began 30 frames after that. Being shot there is
    // the story ("they come in and knock you out"), not a death to take back: the bot took it back every time.
    if (!mIsAe && mAuto && mState == BotState::eRunning && mWorld.Switch(70, true) != 0)
    {
        Log("switch 70 is on: the game is ending");
        mState = BotState::eDone;
        mReflex.reset();
        mTask.reset();
        mPilotActive = false;
        mBits = 0;
        return;
    }
    // AE: Abe gone in the final Zulag is the end of the game, done (GameEndedWithAbeGone, every profile). GameEnderController takes him away
    // as he goes through the ending's bird portal (Exit to path -1) and shows the ending's first screen, all of whose
    // are in brewery_ender. Left running, the Exit "ran 20000 frames without an end", he was "off the nav graph at 0,0",
    // and the rewinds that followed put a save back with no Abe: the new one Abe::CreateFromSaveState makes zeroes the
    // tally (Engine::Init_GameStates). nec/p4full: GDENDING with 253 rescued, then "rescued 1" and STUCK, rescued=0.
    if (GameEndedWithAbeGone(mIsAe, mProfile.mEnding, mAuto, mState == BotState::eRunning, mRestoring, mAbe.mValid, mWorld.mGameEnds))
    {
        Log("Abe is gone in the final Zulag: the game is ending, rescued " + std::to_string(mWorld.mRescued) + " killed " + std::to_string(mWorld.mKilled));
        mState = BotState::eDone;
        mReflex.reset();
        mTask.reset();
        mPilotActive = false;
        mBits = 0;
        return;
    }
    if (mTryFailed)
    {
        const std::string what = mTryWhy.empty() ? "hurt" : mTryWhy;
        mTryWhy.clear();
        TryFailed(map, what);
        if (mRestoring || mState != BotState::eRunning)
        {
            return;
        }
    }
    if (mMissRewind)
    {
        RewindMiss(map);
        if (mRestoring)
        {
            return;
        }
    }
    if (mStrandRewind)
    {
        RewindStrand(map);
        if (mRestoring)
        {
            return;
        }
    }
    if (mLossRewind)
    {
        RewindLoss(map);
        if (mRestoring)
        {
            return;
        }
    }
    if (!mStuckRewind.empty())
    {
        RewindStuck(map);
        if (mRestoring)
        {
            return;
        }
    }

    mFlierRun = false;
    if (mKnow && mIsAe && !mWorld.mFliers.empty())
    {
        bool hidden = false;
        for (const NavNode& n : mKnow->mNav.Nodes())
        {
            hidden = hidden || n.mHidden;
        }
        // (one that is a threat as FlierThreat has it: not one he only runs by or that is nowhere near. The Mines'
        // way out went 800 frames sooner with this for any flying Slig, and into its explosions.)
        // (and on his screen now: it sees what is on its screen)
        bool onScreen = false;
        for (const FlierAt& flier : mWorld.mFliers)
        {
            onScreen = onScreen || (flier.mHalf == mAbe.mHalfScale && mKnow->mNav.CameraOf(flier.mX, flier.mY) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5));
        }
        // (at half size only, which is where it was measured to help: FeeCo's Executive Offices, three screens of
        // flying Sligs got through. At full size the Mines' way out, path 6, went into its explosions three
        // times with it. Open: which of what a timed run changes it is that helps there, and why not here.)
        mFlierRun = mAbe.mHalfScale && !hidden && onScreen && FlierThreat();
    }
    // The Glukkon he was in is no more, and he is out of his trance: what it was for cannot be done now. As a
    // death of his own: back to the last checkpoint.
    {
        bool inGlukkon = false;
        for (const GlukkonAt& g : mWorld.mGlukkons)
        {
            inGlukkon = inGlukkon || g.mPossessed;
        }
        if (mInGlukkon && !inGlukkon && mAbe.mMotion != 112 && mGlukkonLetGo)
        {
            mInGlukkon = false;
            mGlukkonLetGo = false;
        }
        if (mInGlukkon && !inGlukkon && mWorld.mGlukkons.empty() && mAbe.mMotion != 112 && mAbe.mMove != Move::eDead && mAuto && !mCheckpoints.empty())
        {
            mInGlukkon = false;
            Log("the Glukkon he was in is dead");
            OnDeath(map);
            return;
        }
        mInGlukkon = inGlukkon || (mInGlukkon && mAbe.mMotion == 112);
    }

    for (s32 guard = 0; guard < 8 && mState == BotState::eRunning && !mPilotActive; guard++)
    {
        if (mAbe.mMove == Move::eDead)
        {
            // Let what killed him play out first: it isn't in the save, and some of it (an electrocution) would
            // go on to kill the Abe that is put back
            if (++mDeadFrames < 30)
            {
                return;
            }
            mDeadFrames = 0;
            OnDeath(map);
            return;
        }
        mDeadFrames = 0;
        mNoSaveDeadLooks = 0;
        // Nothing before there is something to go back to: the first checkpoint, once he stands
        // (but not with an awake Slig on his screen: AO Rupture Farms' path 20, come in at 1364,1274 with the Slig of
        // 1589,1172 on the ledge over him, it came down to 1489 and shot him as he stood waiting at 80 frames)
        // (nor with an awake Slog as near as holds a save off: the Rupture Farms return's path 18, begun at 5560,314 with the
        // Slog of 5793 after him, he stood the wait out and was bitten 108 frames in)
        if (mAuto && !mIsAe && mCheckpoints.empty() && mStartWaits < 150 && mKnow &&
            (NoWaitForFirstSave(mKnow->mNav, mWorld.mSligs, mWorld.mSlogs, mAbe.mX, mAbe.mY, mAbe.mHalfScale) ||
             NoWaitForFirstSaveForWhatMoves(mAbe.mRiding, mWorld.mBombs, mAbe.mX, mAbe.mY, mAbe.mHalfScale)))
        {
            Log("an awake Slig on his screen, an awake Slog near him, a mount or a mine that moves: not waiting to stand for the first save");
            mStartWaits = 150;
        }
        if (mAuto && mCheckpoints.empty() && mStartWaits < 150)
        {
            MaybeCheckpoint(map);
            if (mCheckpoints.empty())
            {
                mStartWaits++;
                return;
            }
        }
        // Looking ahead: this try begins a little later than the last
        if (mHold > 0)
        {
            mHold--;
            return;
        }
        // Then the same buttons as the first try, to where that failed; from there it is played on as it comes
        if (mRepeatAt < mRepeat.size())
        {
            mBits = mRepeat[mRepeatAt++];
            return;
        }
        if (!mRepeat.empty())
        {
            mRepeat.clear();
            mBits = 0;
        }
        if (!mTask)
        {
            if (!mAuto)
            {
                mState = BotState::eDone;
                return;
            }
            if (Resting())
            {
                return;
            }
            if (!Replan(map) || mPilotActive)
            {
                return;
            }
        }
        MaybeCheckpoint(map);
        if (!mReflex)
        {
            mReflex = MakeReflex();
        }
        if (mReflex)
        {
            TaskStep step;
            if (!TakeEffectFailure(mReflex.get(), step))
            {
                step = mReflex->Next(*this, mLastPrimFailed);
            }
            mLastPrimFailed.clear();
            mLastPrimNoReaction = false;
            if (step.mKind == TaskStep::Kind::ePrim)
            {
                SayStandUp(step.mPrim, "reflex " + mReflex->Name());
                mPilot.Start(Keen(step.mPrim), mAbe);
                mPilotActive = true;
                mPilotForTask = true;
                break;
            }
            Log(std::string(step.mKind == TaskStep::Kind::eDone ? "done: " : "gave up: ") + mReflex->Name() + (step.mWhy.empty() ? "" : ": " + step.mWhy));
            if (mIsAe && SavesMudokons() && step.mKind == TaskStep::Kind::eFailed && dynamic_cast<const HideTask*>(mReflex.get()) && AbeNode() >= 0 &&
                ++mHideFails[{mAbe.mLevel * 1000 + mAbe.mPath, AbeNode()}] == 3)
            {
                Log("the flying Slig never went by in three hides here: no more hides at this cell, the plan goes on");
            }
            mReflex.reset();
            mReflexesRun++;
            // What was being done is planned anew from where he is now
            mTask.reset();
            mTaskAction.clear();
            mKeptPlan.clear();
            continue;
        }
        if (mWasRiding && !mAbe.mRiding)
        {
            mSayStay = true;
        }
        mWasRiding = mAbe.mRiding;
        if (mSayStay && mAbe.mRiding)
        {
            mSayStay = false;
        }
        if (mSayStay && mAbe.mMove == Move::eIdle)
        {
            mSayStay = false;
            const World::MountAt& mount = mWorld.mMount;
            if (mount.mLive && !mount.mRidden && !mount.mStaying && FollowingEndangers())
            {
                Log("off Elum: telling it to wait");
                mPilot.Start(Prim::Press(SpeakWait()), mAbe);
                mPilotActive = true;
                mPilotForTask = true;
                break;
            }
        }
        // A person doesn't press the next button the frame the last move ends
        if (mAuto && mProfile.mHuman && !mDawdled && mLastPrimFailed.empty() && mAbe.mMove == Move::eIdle && mRng.Chance(15))
        {
            mDawdled = true;
            mPilot.Start(Prim::Wait(mRng.Range(3, 16)), mAbe);
            mPilotActive = true;
            mPilotForTask = true;
            break;
        }
        mDawdled = false;
        if (!mTask->mTimed || mAbe.mFrame < mTask->mBegan)
        {
            mTask->mTimed = true;
            mTask->mBegan = mAbe.mFrame;
        }
        // (AO: nor 2,000 frames with nothing new to say, to and fro or stood still: the Paramonian Temple's path 4, stood by
        // a Paramite eating in the way for 16,000 frames; its path 6, rolled over a screen's edge and back for 10,000)
        const bool stalled = !mIsAe && mAbe.mFrame - std::max(mLastRealLog, mTask->mBegan) > 2000;
        // (AE, saving them, the Barracks: a switch tried only for what it may do, and Abe on the one cell for 5,000 frames of
        // it: given up, and not tried again in the path. More than the 4,000 a wait in a shadow for a Slig to go can be. Path
        // 1's boom machine floor, Try switch 14015, the orb of 62,1240 to be burst for the sake of it: stood at 262,1240
        // between the two Sligs of that floor for 20,000 frames, then again, 40,000 of the run's frames, s22f44rb.)
        bool tryStill = false;
        if (mIsAe && SavesMudokons() && mWorld.mBarracks && mExploring >= 1000)
        {
            const s32 node = AbeNode();
            if (node != mTryStillNode || mAbe.mFrame < mTryStillSince)
            {
                mTryStillNode = node;
                mTryStillSince = mAbe.mFrame;
            }
            tryStill = mAbe.mFrame - std::max(mTryStillSince, mTask->mBegan) > 5000;
            if (tryStill && NoteStallGivenUp(mAbe.mLevel * 1000 + mAbe.mPath, mExploring))
            {
                Log("switch " + std::to_string(mExploring - 1000) + " tried for what it may do, and 5000 frames on one cell for it: no more of it in this path");
            }
        }
        // (saving them: Abe still in a flying Slig with nothing in the plan for it: burst before his own steps, which he
        // can't take in his trance)
        const bool flierLeft = SavesMudokons() && FlierLeftOver(mWorld.mFlown.mLive, mTask->Name(), mKeptPlan) && mFlierLetGo < 600;
        if (!mWorld.mFlown.mLive)
        {
            mFlierLetGo = 0;
        }
        else if (flierLeft && mFlierLetGo++ == 0)
        {
            Log("still in a flying Slig with nothing left for it: bursting it");
        }
        mTimedLeftAt = TimedThroughLeftAt(mAbe.mLevel * 1000 + mAbe.mPath, mTimedThrough, mAbe.mY, static_cast<s32>(mAbe.mFrame), mTimedLeftAt);
        // (hung where the greeting after the crossing starts: what fails from then on is the greeting's, not the hoist's the rescue needs later)
        if (mErrandHangNode >= 0 && !mErrandHandedOver && mAbe.mMove == Move::eHang && AbeNode() == mErrandHangNode)
        {
            mErrandHandedOver = true;
        }
        TaskStep noEffect;
        const bool effectFailed = TakeEffectFailure(mTask.get(), noEffect);
        const TaskStep step = effectFailed                                ? noEffect :
                              mAbe.mFrame - mTask->mBegan > kTaskFrames ? TaskStep::Failed("ran " + std::to_string(kTaskFrames) + " frames without an end") :
                              tryStill                                   ? TaskStep::Failed("5000 frames on one cell, trying a switch", FailWhy::eStuckOnCell) :
                              stalled                                    ? TaskStep::Failed("2000 frames with nothing new") :
                              flierLeft                                  ? TaskStep::Do(Prim::Wait(1, Btn::eChant)) :
                                                                           mTask->Next(*this, mLastPrimFailed);
        mLastPrimFailed.clear();
        mLastPrimNoReaction = false;
        switch (step.mKind)
        {
            case TaskStep::Kind::ePrim:
                SayStandUp(step.mPrim, "task " + mTask->Name());
                mPilot.Start(Keen(step.mPrim), mAbe);
                mPilotActive = true;
                mPilotForTask = true;
                break;
            case TaskStep::Kind::eDone:
                Log("done: " + mTask->Name());
                if (!mIsAe && SavesMudokons() && !TimedPullThing(mTask->Name()).empty())
                {
                    mTimedThrough = {mAbe.mLevel * 1000 + mAbe.mPath, TimedPullThing(mTask->Name()), mAbe.mY};
                    mTimedLeftAt = -1;
                }
                // (AO: the same done at once in the same frames, over and over, with nothing moving: given up as failed, so
                // that it is not planned again for good. The Stock Yards' path 4, camera 6: "Cross hop 1314,215->615,218"
                // done 8 times a frame for 33,000 frames; the stall check is kept off by those very lines.) (Only a planned
                // action's own task: "wait to land" as a path is come into is done at once a few frames running, rightly.)
                if (!mIsAe && mAuto && mTask->Name() == mTaskAction && mTask->Name() == mDoneAgainName && mAbe.mFrame - mDoneAgainFrame <= 1 && mAbe.mX == mDoneAgainX && mAbe.mY == mDoneAgainY)
                {
                    mDoneAgain++;
                }
                else
                {
                    mDoneAgain = 0;
                }
                // (what was left out for a flying Slig, FlierStuck, is let in again once something else is used)
                if (mIsAe && SavesMudokons() && mTask->Name().rfind("Use #", 0) == 0)
                {
                    mFlierHeld.clear();
                }
                // (AE, a run that saves Mudokons: a use done over and over, whose switch is back as it was each time it is planned
                // again, is given up for good. The Mines' path 4, Secret 7: the four wheels by the lift of 179, turned one by one,
                // each off again once the next was turned; 21001 and 21002 by turns for 30,000 frames.)
                // (not the lever of a flying Slig spawner in the Brewery, up to 20 times: the spawner turns its switch off again each
                // time its flying Slig is lost, and the lever is pulled anew for the next. Zulag 11 (path 9) in the full run c41: Lever#1004
                // given up after 6, "no flying Slig came to be taken over", and all 6 Mudokons of the path "can't be had".)
                {
                    // (AE, saving them: a use whose effect something seen took back is not done over and over: the flying Slig it let out
                    // was seen to go, UsesDoneAfter. It was "20 for a spawner's lever in the Brewery" here, a gate on the level.)
                    if (mIsAe && SavesMudokons() && mAuto && mTask->Name().rfind("Use #", 0) == 0 && mTaskAction.rfind("Use ", 0) == 0 && mTaskAction.find(" and at once ") == std::string::npos)
                    {
                        const std::string usesKey = std::to_string(mAbe.mLevel) + "/" + std::to_string(mAbe.mPath) + " " + mTaskAction;
                        const s32 count = CountUse(usesKey);
                        // (and never when it leaves nothing to do: MayGiveUp)
                        if (count >= 6 && !MayGiveUp(mOthersHavePlans ? 1 : 0, false))
                        {
                            Log("action_failed: " + mTask->Name() + ": done " + std::to_string(count) + " times, but nothing else has a plan: kept at");
                            mUsesDone[usesKey] = 5;
                        }
                    }
                    if (mIsAe && SavesMudokons() && mAuto && mTask->Name().rfind("Use #", 0) == 0 && mTaskAction.rfind("Use ", 0) == 0 && mTaskAction.find(" and at once ") == std::string::npos &&
                        mUsesDone[std::to_string(mAbe.mLevel) + "/" + std::to_string(mAbe.mPath) + " " + mTaskAction] >= 6)
                    {
                        Log("action_failed: " + mTask->Name() + ": done 6 times, and wanted again each time");
                        mFailedActions[mTaskAction] = 2;
                        mFailedTotal[mTaskAction] = 6;
                        mFailedWhere[mTaskAction] = {mAbe.mX, mAbe.mY};
                    }
                }
                mDoneAgainName = mTask->Name();
                mDoneAgainFrame = mAbe.mFrame;
                mDoneAgainX = mAbe.mX;
                mDoneAgainY = mAbe.mY;
                if (mDoneAgain >= 24)
                {
                    Log("action_failed: " + mTask->Name() + ": done at once over and over, going nowhere");
                    mDoneAgain = 0;
                    mFailedActions[mTaskAction] = 2;
                    mFailedTotal[mTaskAction]++;
                    mFailedWhere[mTaskAction] = {mAbe.mX, mAbe.mY};
                }
                mTask.reset();
                break;
            case TaskStep::Kind::eFailed:
                if (mAuto)
                {
                    // Another way, or the same again if it was a fluke: twice and the action is given up
                    Log("action_failed: " + mTask->Name() + ": " + step.mWhy);
                    // (hung where the greeting starts: the failure is the greeting's, not the hoist's the rescue needs later)
                    if (mErrandHandedOver && !mErrandAction.empty())
                    {
                        mTaskAction = mErrandAction;
                        mErrandHandedOver = false;
                    }
                    // (AO, saving them: a pull and through at once that ended with no route, the door shut before he was at it: the game's
                    // times do not change, so the second such miss is the last, for every way through that door by that pull in this path.
                    // RuptureFarms' path 15, ring #6000: the door of 8632..8682 is open some 35 frames from the pull, he is 45 from the pull
                    // to its edge; tried 8 to 10 times a run, and gone back to path 15 for, a25..a30.)
                    if (!mIsAe && SavesMudokons())
                    {
                        const std::string thing = TimedPullMissed(mTask->Name(), step.mWhy, step.mFail);
                        if (!thing.empty() && ++mTimedMissed[{mAbe.mLevel * 1000 + mAbe.mPath, thing}] == kTimedMissesMax)
                        {
                            Log("the door " + thing + " opens is shut again before he can be through it, " + std::to_string(kTimedMissesMax) + " times: not tried again in this path");
                        }
                    }
                    // (AE, saving them: the same action failed the same way from the same cell a second time is stuck, back past the
                    // newest save, not planned a third time over 5000 frames each. barracks_ender 11's Lever#6008 pull, 7 times.)
                    if (mIsAe && SavesMudokons() && (step.mFail == FailWhy::eStuckOnCell) &&
                        SameFailureAgain(++mSameFailures[{mAbe.mLevel * 1000 + mAbe.mPath, mTaskAction, AbeNode()}]))
                    {
                        Log("action_failed: " + mTaskAction + " failed the same way from the same cell again");
                        const std::string again = "the same failure again: " + mTaskAction + ": " + step.mWhy;
                        mTask.reset();
                        Stuck(StuckWhy::eOther, again);
                        break;
                    }
                    // (AE, saving them, the Barracks' path 14, Secret 20: its bird portal not opened, its doves scared off by a blast
                    // somewhere on the path as he came: the secret's Mudokons, those of the screen of the one gone for, given up on
                    // here, not gone for over and over, s20/runs/n7s2)
                    if (mIsAe && SavesMudokons() && mWorld.mBarracks && mKnow && mAbe.mPath == 14 && ((step.mFail == FailWhy::ePortalShut) || (step.mFail == FailWhy::eMapFlierLost)) &&
                        mKeptGoalId.Is(GoalKind::eSaveMud))
                    {
                        const Entity* mud = mWorld.Find(mKeptGoalId.mSubject);
                        const s32 cam = mud ? mKnow->mNav.CameraOf(mud->CentreX(), mud->mY2 - 5) : -1;
                        std::string ids;
                        for (const Entity& e : mud ? mWorld.mEntities : NoneOf<Entity>())
                        {
                            if (e.mKind == EntityKind::eMudokon && !e.mGone && mKnow->mNav.CameraOf(e.CentreX(), e.mY2 - 5) == cam &&
                                mSecretsGivenUp.insert({mAbe.mLevel * 1000 + mAbe.mPath, e.mId}).second)
                            {
                                ids += " #" + std::to_string(e.mId);
                            }
                        }
                        if (!ids.empty())
                        {
                            Log("Secret 20 failed (" + step.mWhy + "): its Mudokons" + ids + " given up on");
                        }
                    }
                    // (AE, saving them, the Barracks: out of steps waiting under Sligs in the background, which are never all looking
                    // away for long enough: those of the screen are burst first from here on. Block 1, path 10, past the orb #5006:
                    // "Payback time. Possess the Sligs and kill them"; the rescues of 937,340 and 712,340 waited 9,000 frames each.)
                    // (or the way out of a cover there given up for them: the same screen, #5017 led from 937,340 by the drop to 887)
                    if (SavesMudokons() && (!mIsAe || mWorld.mBarracks) && mKnow && ((step.mFail == FailWhy::eTooManySteps) || ((step.mFlags & FailFlag::kShotLeavingCover) != 0)))
                    {
                        const s32 cam = mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5);
                        bool zHere = false;
                        for (const SligAt& slig : mWorld.mSligs)
                        {
                            zHere = zHere || (slig.mZShoot && !slig.mPossessed && !slig.mAsleep && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == cam);
                        }
                        if (zHere && mZStalled.insert({mAbe.mLevel * 1000 + mAbe.mPath, cam}).second)
                        {
                            Log("  the Sligs in the background of this screen are to be burst first");
                            // (AO: at once, not after the plan in hand has run out of steps a second time: RuptureFarms' path
                            // 18, the burst of the lone one waited another 9,200 frames, zs_t1)
                            if (!mIsAe)
                            {
                                mKeptPlan.clear();
                            }
                        }
                    }
                    // (AO, saving them: a rescue or a kill a Slig that never leaves its screen keeps him from, gone to from another screen:
                    // given up, and taken back to before its goal was set out on, as a death there would have been. The Stock Yards' path 3,
                    // #7010: through the portal of 4561,795 to 290,314, the Slig of 565,214 watching the bird portal and no place to chant at
                    // it from out of another's sight; left there, the way out was past the Slig awake at 365,313 to the mines of 1364,214,
                    // and he died there 85 times. Dying at the rescue instead, the rewind had put him back by the portal and he left east.)
                    if (StrandTakeBack(mIsAe, SavesMudokons(), mTaskOptional, step.mFlags, ScreenKey(), mGoalBegunScreen, mStrandRewinds[mAbe.mLevel * 1000 + mAbe.mPath]))
                    {
                        mStrandRewinds[mAbe.mLevel * 1000 + mAbe.mPath]++;
                        mFailedActions[mTaskAction] = 2;
                        // (for good: back where its goal was set out on he is far from where it failed, which lets a failure go)
                        mFailedTotal[mTaskAction] = std::max(mFailedTotal[mTaskAction], 6);
                        mStrandRewind = true;
                        mStrandFrame = mGoalBegunFrame;
                        mStrandGoal = mGoalBegun;
                    }
                    // (a switch tried for the sake of it under the eye of a Slig that never goes: tried, no more)
                    if (mExploring >= 1000 && (((step.mFlags & FailFlag::kNeverLeavesItsScreen) != 0) || ((step.mFlags & FailFlag::kOutOfTime) != 0)))
                    {
                        mExplored.insert({mAbe.mLevel * 1000 + mAbe.mPath, mExploring});
                    }
                    // (AE, saving them, the Brewery: a flying Slig lost on its way, its spawner off again, is no failure of what it was
                    // sent for: the spawner's lever is pulled anew for the next, up to 8 times. Zulag 11 in the full run c41: the pull of
                    // Lever#9005 given up after its second flying Slig was got by the other one on its round by the lever, and the
                    // path's 6 Mudokons with it.)
                    const bool flierLost = mIsAe && SavesMudokons() && mWorld.mBrewery && ((step.mFlags & FailFlag::kSpawnerOff) != 0) && mFailedTotal[mTaskAction] < 8;
                    // (AE, saving them: no window of an open piece in 4,000 frames is the Sligs' doing: no count toward giving the action up, the ride
                    // that other goals hang on is waited for again, never banned)
                    const bool noWindow = (step.mFlags & FailFlag::kNoWindow) != 0;
                    if (!flierLost && !noWindow)
                    {
                        mFailedActions[mTaskAction]++;
                    }
                    // (AE, saving them: a route refused again from where it was refused a moment ago is not counted
                    // again toward giving it up for good. Mudanchee vault path 2, come into by the bird portal at
                    // 262,900 over the Scrab's floor: every way down refused while the Scrab was there, the well of
                    // 237,1140 failed twelve times in six frames, and after the Mudokons, with it given up on, there
                    // was no way out of the path.)
                    bool counted = true;
                    if (mIsAe && SavesMudokons() && (step.mFail == FailWhy::eNoRoute))
                    {
                        const auto last = mNoRouteCounted.find(mTaskAction);
                        if (last != mNoRouteCounted.end() && mAbe.mFrame - last->second.first < 600 && std::abs(last->second.second.first - mAbe.mX) <= 100 &&
                            std::abs(last->second.second.second - mAbe.mY) <= 60)
                        {
                            counted = false;
                        }
                        else
                        {
                            mNoRouteCounted[mTaskAction] = {mAbe.mFrame, {mAbe.mX, mAbe.mY}};
                        }
                    }
                    if (counted && !noWindow && CountsTowardGivingUp(mIsAe, SavesMudokons(), step.mFlags))
                    {
                        mFailedTotal[mTaskAction]++;
                    }
                    // (no way for a lift being somewhere else: AO's only go where they are ridden, so it holds until one has)
                    if (mKnow && !mKnow->mNav.Input().mIsAe && ((step.mFlags & FailFlag::kLiftAway) != 0))
                    {
                        mLiftAwayFails[mTaskAction] = LiftsKey();
                    }
                    // (a Scrab that gives him no moment: given up on until what else there is has been tried, then
                    // gone for anyway, ScrabWaryTask's kNoMoment)
                    if ((step.mFlags & FailFlag::kNoMoment) != 0)
                    {
                        mFailedActions[mTaskAction] = 2;
                    }
                    // (AE, saving them: a sack that gave nothing to three jumps with nothing in his hands gives nothing from there:
                    // for good, at once. sixteen tries of 1,000 frames at Zulag 7's RockSack#9002, s22/brew/z7b11.)
                    if (mIsAe && SavesMudokons() && (step.mFail == FailWhy::eSackEmpty) && mWorld.mRocks == 0 && mWorld.mAeThrowablesOut == 0)
                    {
                        mFailedActions[mTaskAction] = 2;
                        mFailedTotal[mTaskAction] = 6;
                    }
                    // (what will be no different from anywhere else or at any other time: for good, at once)
                    if (((step.mFlags & FailFlag::kNeverLeavesScreen) != 0) || ((step.mFlags & FailFlag::kExitLedNowhere) != 0))
                    {
                        mFailedActions[mTaskAction] = 2;
                        mFailedTotal[mTaskAction] = 6;
                    }
                    // (AE, saving them: and for the rest of the run, and no path it is the way to is a way on from here. The
                    // Barracks' path 7, come into from a save: the door to path 2 at 1037,980, not been in, is no way out, so
                    // back to path 15 and in again, six times, and the run was stuck.)
                    // (only in the Barracks: elsewhere a door can fail once and work later. FeeCo's path 4 on the second visit, the
                    // door at 2162,900 to path 9: failed once, held for good, and the other ways led into a pocket of path 9.)
                    if (mIsAe && SavesMudokons() && mWorld.mBarracks && mKnow && ((step.mFlags & FailFlag::kExitLedNowhere) != 0))
                    {
                        for (const NavExit& x : mKnow->mNav.Exits())
                        {
                            if (Domain::ExitName(mKnow->mNav, x) == mTaskAction && mExitsNowhere.insert({mAbe.mLevel, mAbe.mPath, x.mFeature}).second)
                            {
                                Log(mTaskAction + " leads nowhere: not gone for again");
                            }
                        }
                    }
                    mFailedWhere[mTaskAction] = {mAbe.mX, mAbe.mY};
                    if (!mIsAe && SavesMudokons() && !mTaskAction.empty() && mTaskAction.rfind("Exit ", 0) != 0)
                    {
                        SpotFail& f = mSpotFails[{mAbe.mLevel * 1000 + mAbe.mPath, Domain::FailKey(mTaskAction)}];
                        NoteSpotFail(f, mAbe.mX, mAbe.mY, WorldStateKey());
                        if (f.mCount == kSpotFails)
                        {
                            Log(mTaskAction + ": failed " + std::to_string(kSpotFails) + " times from here with nothing changed: left until something does");
                        }
                    }
                    mTask.reset();
                }
                else
                {
                    Stuck(StuckWhy::eOther, mTask->Name() + ": " + step.mWhy);
                }
                break;
        }
    }
}

void Bot::Update(BaseMap& map, bool betweenFrames)
{
    // What the game shows is read and noted, the buttons for this frame are made, and the run is traced: by the pieces in Run/Update/, in this order.
    UpdateNotes notes;
    if (RestoreAfterARewind(map, betweenFrames))
    {
        return;
    }
    if (SkipAMovieBetweenFrames(map, betweenFrames))
    {
        return;
    }
    mAbe = GameView::ReadAbe(map);
    if (mAbe.mValid)
    {
        LookAtTheGame(map);
        NoteWhichWayEachSligTurns();
        if (GiveUpZulagOneWhenItTakesTooLong(map))
        {
            return;
        }
        WatchTheFlyingSligsAndTheDrills();
        NoteWhenEachSwitchTurnedOver();
        KeepRunningFromSlogsWhileTheyAreAbout();
        NoteWhichGatesAreGoneForGood();
        WatchTheSligsInTheBackground();
        WatchTheFlyingMines();
        NoteTheCellHeIsOn();
        NoteASwitchThatWasTriedForItsOwnSake();
        LearnWhatTheScrabsDo();
        NoteWhenALooseScrabHasSeenHim();
        NoteTheRingComingAndTheRocksInTheAir();
    }
    FollowTheWayAFlyingSligGoes();
    LearnWhereTheSligsWalk();
    HandOnWhatWasLearnedOfTheBeats();
    CountBeingHurtAsDyingWhileLookingAhead();
    StartThePendingTry();
    NoteWhenHeIsUnseen();
    TellWhenABirdPortalsDovesAreGone();
    FindWhetherAMudokonGivenUpOnDied(notes);
    NoteWhereTheMudokonsAreInTheBrewery();
    FindWhetherAMudokonDiedThatDiesWhateverHeDoes(notes);
    NoteWhichMudokonsAreGone();
    NoteWhichMudokonsAreAlive();
    FindWhetherTheWayOutWroteMudokonsOff(notes);
    if (GoBackWhenAMudokonDied(map, notes))
    {
        return;
    }
    NoteRescuesAndKillsOfMudokons();
    {
        NoteWhichSligsAndSlogsAreAbout(notes);
        NoteBeingKnockedDown();
        NoteThatACrawlingSligWithALockerToGetToIsAboutHurry();
        ThinkAgainWhenARockCameToRest();
        NoteHowManyRocksAreLoose();
        ThinkAgainWhenTheRockWaitedForIsGone();
        HurryWhenBeesAreAfterHim();
        WaitAMomentWhenASligWakes(notes);
        CutInWhereTheTaskWontWait();
        RunFromASlogOrAScrabThatIsAfterHim();
        RunOverAScrabWithARunningJump();
        RunOverASloggieWithARunningJump();
        SayWhereTheSligsAndSlogsAre(notes);
    }
    StepThePilot();
    if (ThinkWhenNothingIsBeingDone(map))
    {
        return;
    }
    PutTheButtonsIn();
    if (mTracing)
    {
        TraceWhereHeIs();
        TraceHisHealth();
        TraceHisBox();
        TraceTheFlyingMines();
        TraceTheFlyingSligs();
        TraceTheParamites();
        TraceTheBats();
        TraceTheScrabs();
        TraceTheSligsAndMudokonsNearTheView();
        TraceTheFleeches();
        TraceTheSlurgs();
        TraceTheInvisibility();
        TraceTheWholeScreen();
    }
}

static const s32 kRideRun = 625;

} // namespace Bot
