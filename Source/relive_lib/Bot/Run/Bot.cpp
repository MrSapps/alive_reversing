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
    out += mActionUse.Line() + "\n";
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
    if (mRestoring)
    {
        if (mCheckpoints.back().mCheckpoint.Loading(map, betweenFrames))
        {
            return;
        }
        mRestoring = false;
        // (the gates taken for gone for good are as they were when the checkpoint was made: one that opened
        // after it is shut again, one that was gone by then is gone. Bonewerkz' Executive Office: gone back to
        // before a lever, Director Phleg walked into the slam door that lever opens, over and over. FeeCo's
        // Executive Offices: all of them forgotten, the lever whose switch puts itself back was pulled again
        // after every death.)
        mWorld.mGatesGone = mCheckpoints.back().mGatesGone;
        // (AE, saving them: and the lifts' places as the save had them. One ridden down and put back by the game was still
        // taken for down, and nothing got down without it: Brewery's path 6, every action "a lift is away".)
        if (SavesMudokons())
        {
            mWorld.mLiftsSeen = LiftsAfterRewind(mCheckpoints.back().mLiftsSeen);
        }
        // (and the slap locks taken for slapped: one slapped after the save is whole again. The second Mudomo
        // vault: back before its two locks, he went to the door they open and stood there for good.)
        mWorld.mLocksSlapped = mCheckpoints.back().mLocksSlapped;
        // The task starts over from the world as it was
        mPilotActive = false;
        mReflex.reset();
        if (mAuto)
        {
            mTask.reset();
        }
        mLastPrimFailed.clear();
        mLastPrimNoReaction = false;
    }

    if (!betweenFrames)
    {
        // A movie: skipped, as a player who has seen it does (a tap, so the button is seen to go down)
        if (mAuto && mState == BotState::eRunning && map.GetActiveModal())
        {
            mSkipPulse = !mSkipPulse;
            Input().mAutomationInput = mSkipPulse ? static_cast<u32>(InputCommands::eUnPause_OrConfirm) : 0;
            if (mInputsStarted)
            {
                mInputs.push_back(Input().mAutomationInput | kModalInput);
            }
        }
        return;
    }

    mAbe = GameView::ReadAbe(map);
    if (mAbe.mValid)
    {
        mIsAe = GetGameType() == GameType::eAe;
        EnsureKnowledge(map);
        mWorld.mOpenGatesPen = mIsAe && SavesMudokons() && (mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) || mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery_Ender));
        GameView::ReadWorld(map, mWorld);
        for (SligAt& slig : mWorld.mSligs)
        {
            if (slig.mId == 0)
            {
                continue;
            }
            s32& bits = mSligsTurn[{mAbe.mLevel * 1000 + mAbe.mPath, slig.mId}];
            NoteSligTurn(bits, slig);
        }
        if (ZulagOneTrying() && ZulagOneSpent(mZulagOneTries, ++mZulagOneFrames) && GiveUpZulagOne(map, std::to_string(mZulagOneFrames) + " frames"))
        {
            return;
        }
        if (mIsAe && SavesMudokons())
        {
            const s32 path = mAbe.mLevel * 1000 + mAbe.mPath;
            if (path != mFlierClockPath)
            {
                mFlierClock.Clear();
                mFlierClockPath = path;
                mFliersGoneAt = 0;
                mAnyFliersBefore = false;
                mFlierLooseNode = -1;
                mFlierHeld.clear();
                mSweepSeen.clear();
            }
            mFlierClock.See(static_cast<s32>(mAbe.mFrame), mWorld.mFliers);
            mFliersGoneAt = FliersGoneAt(mFliersGoneAt, mAnyFliersBefore, !mWorld.mFliers.empty(), mWorld.mFlown.mLive, static_cast<u32>(mAbe.mFrame));
            mAnyFliersBefore = !mWorld.mFliers.empty();
            for (const SweepAt& sweep : mWorld.mSweeps)
            {
                if (sweep.mId == 0)
                {
                    continue;
                }
                std::vector<SweepSeen>& seen = mSweepSeen[sweep.mId];
                // (a rewind takes the frame back: what was after it never happened)
                while (!seen.empty() && seen.back().mFrame >= static_cast<s32>(mAbe.mFrame))
                {
                    seen.pop_back();
                }
                SweepSeen now;
                now.mFrame = static_cast<s32>(mAbe.mFrame);
                now.mX1 = sweep.mX1;
                now.mY1 = sweep.mY1;
                now.mX2 = sweep.mX2;
                now.mY2 = sweep.mY2;
                now.mMoving = sweep.mPhase != 0;
                now.mMode = sweep.Mode();
                seen.push_back(now);
                if (seen.size() > 800)
                {
                    seen.erase(seen.begin(), seen.begin() + 200);
                }
            }
        }
        for (s32 i = 0; i < 256; i++)
        {
            std::vector<u32>& flips = mSwitchFlips[i];
            // (a rewind takes the frame back: what was after it never happened)
            while (!flips.empty() && flips.back() > mAbe.mFrame)
            {
                flips.pop_back();
            }
            if (mWorld.mSwitches[i] != mSeenSwitches[i])
            {
                mSeenSwitches[i] = mWorld.mSwitches[i];
                flips.push_back(mAbe.mFrame);
                if (flips.size() > 8)
                {
                    flips.erase(flips.begin());
                }
            }
        }
        mWorld.mFleeing = mFleeFrame != 0 && mAbe.mFrame - mFleeFrame < 300;
        // (and for as long as they are still about, wherever they are: up on a ledge over them the run is not over.
        // Bonewerkz' Executive Office: off their floor at 1637,100, with a drill set going by his coming up and the
        // way on down past them again.)
        if (mWorld.mFleeing && mAbe.mFrame - mFleeFrame > 100)
        {
            for (const SlogAt& slog : mWorld.mSlogs)
            {
                if ((!slog.mAsleep || slog.mWaking) && !mWorld.SlogFed(slog) && std::abs(slog.mX - mAbe.mX) < 700 && std::abs(slog.mY - mAbe.mY) < 260)
                {
                    mFleeFrame = mAbe.mFrame - 100;
                    break;
                }
            }
        }
        if (mKnow)
        {
            for (const NavFeature& f : mKnow->mNav.Input().mFeatures)
            {
                // (not where a door of the path waits for the same switch: that has to be seen as it is. The
                // Barracks' path 5: switch 125 is a gate's by the laughing gas, and the wheel's that opens the
                // way out, which he turned and took for not turned.)
                bool doors = false;
                for (const NavFeature& g : mKnow->mNav.Input().mFeatures)
                {
                    doors = doors || (g.mKind == FeatureKind::eDoor && g.mSwitch == f.mSwitch && f.mSwitch > 1);
                }
                // (AE, saving them, Zulag 2: nor one a flying Slig spawner's switch is too, which the spawner turns off again when its
                // flying Slig is gone. The slam door of 1600,960 and spawner #2005 are both switch 4: taken for on for good, #2005 was
                // planned for Lever#2002 with its switch off, "no flying Slig came to be taken over", z2/runs/d2.end.json.)
                bool spawners = false;
                if (IsAe() && SavesMudokons() && mKnow->mNav.Input().mZulag2)
                {
                    for (const Entity& e : mWorld.mEntities)
                    {
                        spawners = spawners || (e.mKind == EntityKind::eFlierSpawner && e.mSwitch == f.mSwitch);
                    }
                }
                if (!doors && !spawners && f.mKind == FeatureKind::eBarrier && f.mSolid && f.mA == 1 && f.mSwitch > 1 && mWorld.mGatesGone.count(f.mSwitch) == 0 && (mWorld.Switch(f.mSwitch, true) != 0) == f.mStartClosed)
                {
                    mWorld.mGatesGone[f.mSwitch] = mWorld.Switch(f.mSwitch, true);
                }
            }
        }
        // The Sligs that shoot from the background of his screen: watched, to know when they look away
        {
            std::vector<SligCycle::Seen> seen;
            s32 key = -1;
            for (const SligAt& slig : mWorld.mSligs)
            {
                if (slig.mZShoot && !slig.mPossessed && mKnow && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5))
                {
                    SligCycle::Seen s;
                    s.mX = slig.mX;
                    s.mFacingLeft = slig.mFacingLeft;
                    // (Slig.hpp: Motion_5_TurnAroundStanding)
                    s.mBlind = slig.mMotion == 5;
                    s.mMotion = slig.mMotion;
                    seen.push_back(s);
                    key = mAbe.mPath * 65536 + mKnow->mNav.CameraOf(slig.mX, slig.mY - 5);
                }
            }
            // (AO, saving them: wary of the Sligs of a screen he has had to time a lever against from a cover, UseTask: the ways on
            // from that cover are in their sight too. Not of every screen's: that is as it was.)
            mSligCycle.SetWary(!mIsAe && SavesMudokons() && key >= 0 && key == mWarySligKey);
            mSligCycle.Observe(mAbe.mFrame, key, seen);
            NoteStands();
        }
        // The flying mines: watched, to know where each will be
        if (mKnow && !mBombCycle.HasTracks(mAbe.mLevel * 1000 + mAbe.mPath))
        {
            mBombCycle.SetTracks(mAbe.mLevel * 1000 + mAbe.mPath, BombCycle::Tracks(mKnow->mNav.Input()));
        }
        // (AO: one that has gone off is on its track no more. Scrabania's path 6: the circling mine the ring blew up was
        // "missing" from its track, and waited for on the beast under the fire of the Sligs in the background)
        for (const Entity& e : mKnow && !mKnow->mNav.Input().mIsAe ? mWorld.mEntities : NoneOf<Entity>())
        {
            if (e.mKind == EntityKind::eMovingBomb)
            {
                mBombCycle.SetGone(e.mId, e.mGone);
            }
        }
        // (not one still where it waits for a switch that a zone of the way sets: that is gone along with from the frame
        // the zone sets it going, BombCycle::Sleepers. Scrabania's path 7, the one of 35 over the floor by the first gap.)
        std::vector<BombCycle::Seen> bombs;
        for (const BombCycle::Seen& seen : mWorld.mBombs)
        {
            bool zoned = false;
            for (const NavFeature& f : mKnow->mNav.Input().mFeatures)
            {
                if (f.mKind != FeatureKind::eFlyingMine || f.mA <= 1 || mWorld.Switch(f.mA, true) != 0 || std::abs(seen.mX / 256 - f.mX1) > 40 || std::abs(seen.mY / 256 - f.mY1) > 40)
                {
                    continue;
                }
                for (const NavFeature& z : mKnow->mNav.Input().mFeatures)
                {
                    zoned = zoned || (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == f.mA);
                }
            }
            if (!zoned)
            {
                bombs.push_back(seen);
            }
        }
        mBombCycle.Observe(mAbe.mFrame, mAbe.mLevel * 1000 + mAbe.mPath, bombs, mAbe.mRiding || mKnow->mNav.Input().mMapLaps);
        for (const NavFeature& f : mKnow->mNav.Input().mFeatures)
        {
            if (f.mKind == FeatureKind::eFlyingMine && f.mA > 1)
            {
                mBombCycle.SetSwitch(f.mA, mWorld.Switch(f.mA, true) != 0);
            }
        }
        if (mAbe.mOnGround)
        {
            const s32 on = AbeNode();
            if (on >= 0)
            {
                mCellsBeen.insert({mAbe.mLevel * 1000 + mAbe.mPath, on});
            }
        }
        // The switch that is being tried for the sake of it has changed, if only for a moment (a trap door that
        // shuts itself again): it has been tried
        // (not when a checkpoint has just put it back)
        if (mAbe.mFrame > mSwitchesPutBackUntil && mSwitchesPutBackSeen && mExploring >= 1000 && mExploring < 1256 && mWorld.mSwitches[mExploring - 1000] != mLastSwitches[mExploring - 1000])
        {
            mExplored.insert({mAbe.mLevel * 1000 + mAbe.mPath, mExploring});
        }
        // On the floor of a Scrab that waits before it strikes, with nothing between: it has seen him
        if (mSeenByScrabAt > mAbe.mFrame)
        {
            // (the run was taken back to before then)
            mSeenByScrabAt = mAbe.mFrame;
        }
        for (const ScrabAt& scrab : mWorld.mScrabs)
        {
            // (AO: one at a running jump, 100 + Motion_13_RunJumpBegin/14_RunJumpEnd, is after him over the gaps: the
            // Scrabs' nest's)
            // (over a gap at its height: a jump down off a ledge is no chase over gaps, the Scrabanian Temple's path 7)
            if (!mIsAe && !scrab.mPossessed && scrab.mId != 0)
            {
                if (scrab.mMotion == 113 && mScrabJumpFrom.count(scrab.mId) == 0)
                {
                    mScrabJumpFrom[scrab.mId] = scrab.mY;
                }
                else if (scrab.mMotion != 113 && scrab.mMotion != 114)
                {
                    const auto from = mScrabJumpFrom.find(scrab.mId);
                    if (from != mScrabJumpFrom.end())
                    {
                        if (std::abs(from->second - scrab.mY) <= 10)
                        {
                            mScrabJumpers.insert(scrab.mId);
                        }
                        mScrabJumpFrom.erase(from);
                    }
                }
            }
            // (how long each has stood: at an end of its beat it stands for a time its TLV gives)
            // (Scrab.hpp: 0 stands. A shriek or a howl on the way is no stop.)
            // (and its pace: the steps of a walk are uneven, 1 to 4 pixels a frame in AO's, so over the frames it went)
            std::pair<s32, s32>& pace = mScrabPace[scrab.mId];
            const s32 went = std::abs(scrab.mX - pace.first);
            if (went > 0 && went < 20)
            {
                pace.second = pace.second == 0 ? went * 10 : (pace.second * 7 + went * 10) / 8;
            }
            pace.first = scrab.mX;
            std::pair<s32, u32>& still = mScrabStill[scrab.mId];
            if (still.first != scrab.mX || still.second > mAbe.mFrame || scrab.mMotion != 0)
            {
                // (seen to move: from now on its standing is timed)
                if (still.first != scrab.mX)
                {
                    mScrabMoved.insert(scrab.mId);
                }
                still = {scrab.mX, 0};
            }
            else if (still.second == 0 && mScrabMoved.count(scrab.mId))
            {
                still.second = mAbe.mFrame;
            }
            else if (still.second != 0 && mAbe.mFrame - still.second == 8)
            {
                // (a stop on its beat, if it is not after him: where it gave up a chase is no end of it. Its beat
                // lies between the last two places it stopped at: one it has left for another, lured there, is
                // learnt again from its next two stops. Eight frames in: it stands for a frame or two after a
                // shriek on its way as well.)
                if (mSeenByScrabAt == 0 || mAbe.mFrame - mSeenByScrabAt > 330)
                {
                    const auto beat = mScrabBeat.find(scrab.mId);
                    if (beat == mScrabBeat.end())
                    {
                        mScrabBeat[scrab.mId] = {scrab.mX, scrab.mX};
                    }
                    else if (std::abs(scrab.mX - beat->second.second) > 60)
                    {
                        beat->second = {beat->second.second, scrab.mX};
                    }
                    else
                    {
                        beat->second.second = scrab.mX;
                    }
                }
            }
        }
        if (mKnow && mAbe.mValid && mAbe.mMove != Move::eHang)
        {
            std::vector<Domain::LooseScrab> scrabs = Domain::LooseScrabs(mWorld, true);
            const std::vector<Domain::LooseScrab> atOnce = Domain::LooseScrabs(mWorld, false);
            scrabs.insert(scrabs.end(), atOnce.begin(), atOnce.end());
            for (const Domain::LooseScrab& scrab : scrabs)
            {
                if (scrab.mHalf == mAbe.mHalfScale && std::abs(scrab.mY - mAbe.mY) * (scrab.mHalf ? 2 : 1) < 45 && !Domain::GateBetween(mKnow->mNav, mWorld, scrab.mX, mAbe.mX, scrab.mY, scrab.mHalf) && !Domain::WallBetween(mKnow->mNav, scrab.mX, mAbe.mX, scrab.mY, scrab.mHalf))
                {
                    mSeenByScrabAt = mAbe.mFrame;
                    // (what it does now is the chase, not its beat: that is learnt again after)
                    mScrabBeat.erase(scrab.mId);
                }
            }
        }
        mWorld.mInvisComing = mAbe.mFrame < mRingDueBy && !mWorld.mInvisCharge && !mWorld.mInvisible;
        if (!mWorld.mRocksFlying.empty())
        {
            mFlyingSeenAt = mAbe.mFrame;
            mFlyingSeenX = mWorld.mRocksFlying[0].mX;
            mFlyingSeenY = mWorld.mRocksFlying[0].mY;
        }
        // Where a thrown rock really went, to hold against where it was to go if it misses
        if (mThrowPending && !mWorld.mRocksFlying.empty() && mThrowSeen.size() < 60)
        {
            mThrowSeen.push_back({mWorld.mRocksFlying[0].mX, mWorld.mRocksFlying[0].mY});
        }
    }

    // The way a flying Slig goes along its track (kept while it waits at an end of it)
    if (mWorld.mFliers.empty())
    {
        mFlierDir = 0;
        mFlierAt = -1;
    }
    else
    {
        s32 at = 0;
        s32 total = 0;
        if (TrackAt(mKnow->mNav.Input(), mWorld.mFliers[0].mX, mWorld.mFliers[0].mY, at, total))
        {
            if (mFlierAt >= 0 && at != mFlierAt)
            {
                mFlierDir = at > mFlierAt ? 1 : -1;
            }
            mFlierAt = at;
        }
    }

    // Where the Sligs walk, as it shows
    for (const SligAt& slig : mWorld.mSligs)
    {
        if (slig.mAsleep || slig.mPossessed)
        {
            continue;
        }
        bool known = false;
        for (SligBeat& beat : mBeats)
        {
            if (beat.mHalf == slig.mHalf && std::abs(beat.mY - slig.mY) <= 45 && slig.mX >= beat.mMinX - 60 && slig.mX <= beat.mMaxX + 60)
            {
                beat.mMinX = std::min(beat.mMinX, slig.mX);
                beat.mMaxX = std::max(beat.mMaxX, slig.mX);
                known = true;
                break;
            }
        }
        if (!known)
        {
            mBeats.push_back({slig.mY, slig.mHalf, slig.mX, slig.mX});
        }
    }

    // (and handed to what plans: the beat of one the map gives none, as walked)
    for (SligAt& slig : mWorld.mSligs)
    {
        s32 lo = 0;
        s32 hi = 0;
        slig.mLearnedMin = 0;
        slig.mLearnedMax = 0;
        if (!slig.mAsleep && !slig.mPossessed && BeatOf(slig, lo, hi))
        {
            slig.mLearnedMin = lo;
            slig.mLearnedMax = hi;
        }
    }

    // Looking ahead, hurt is as good as dead: the try is over
    if (mAuto && LookNow() && mState == BotState::eRunning && mAbe.mValid)
    {
        if (mLastHealthFp > 0 && mAbe.mHealthFp > 0 && mAbe.mHealthFp < mLastHealthFp)
        {
            mLastHurtFrame = mAbe.mFrame;
            // (a hit a task went for is no failed try: the first only)
            const bool expected = HitExpected(mAbe.mFrame, mHitExpectedUntil);
            if (!expected && !mTolerant && !mProfile.mHurtOk && !mCheckpoints.empty())
            {
                mTryFailed = true;
                mPilotActive = false;
                mBits = 0;
            }
        }
        mLastHealthFp = mAbe.mHealthFp;
    }

    if (mPilotPending)
    {
        // A try that goes about it another way: every step of it sneaked, or run
        if (mPendingPrim.mKind == Prim::Kind::eMoveTo && !mPendingPrim.mSlide && mPendingPrim.mRunUp == 0 && mPendingPrim.mGait != Gait::eRoll)
        {
            if (mVary == Lookahead::Way::eQuiet)
            {
                mPendingPrim.mGait = Gait::eSneak;
            }
            else if (mVary == Lookahead::Way::eFast)
            {
                mPendingPrim.mGait = Gait::eRun;
            }
        }
        mPilot.Start(Keen(mPendingPrim), mAbe);
        mPilotPending = false;
        mPilotActive = true;
    }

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
    // (AE, saving them: a Mudokon given up on that dies (by Fleeches let out in a secret left to them) is no failure:
    // going back for it led to the same each time, for good. The Mudanchee hub's Secret 13.)
    bool givenUpDied = false;
    if (mIsAe && SavesMudokons() && mWorld.mKilled > mLastKilled)
    {
        const s32 path = mAbe.mLevel * 1000 + mAbe.mPath;
        bool other = false;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind != EntityKind::eMudokon || !e.mGone || mMudsAlivePath != path || mMudsAlive.count(e.mId) == 0)
            {
                continue;
            }
            // (FeeCo: not one that died as he was at its rescue, given up on or not: gone back for)
            const bool rescuing = mWorld.mFeeco && mTaskAction.rfind("Rescue Mudokon#" + std::to_string(e.mId) + " ", 0) == 0;
            const bool gaveUp = !rescuing && (mSecretsGivenUp.count({path, e.mId}) != 0 || mGoalsGivenUp.count({path, "Save Mudokon#" + std::to_string(e.mId)}) != 0);
            givenUpDied = givenUpDied || gaveUp;
            other = other || !gaveUp;
        }
        givenUpDied = givenUpDied && !other;
        if (givenUpDied)
        {
            Log("a Mudokon given up on died (killed " + std::to_string(mWorld.mKilled) + "): no going back for it");
        }
        // (the Brewery: nor one that died off his screen in the slapping of Mudokons (Listening, brain 4, or its work, not following
        // him), which goes on once he has left them, so going back led to the same: Zulag 6's five under the shower of
        // sw30, the full run's STUCK at 862,460. Taken as killed till they are led away after it.)
        bool fightDied = false;
        bool notFight = false;
        for (const auto& seen : mMudsSeen)
        {
            const Entity* e = mWorld.Find(seen.first);
            if (!mWorld.mBrewery || !e || (e->mLive && !e->mGone) || seen.second.mLastSeen == mAbe.mFrame)
            {
                continue;
            }
            const bool offScreen = seen.second.mX / 375 != mAbe.mX / 375 || (seen.second.mY - 5) / 260 != (mAbe.mY - 5) / 260;
            // (in it, or back at its work between the slaps: it is in brain 4 only while it answers one, and went
            // back to its scrubbing (2) or chiselling (1) in between. Zulag 6's last slap found it crouched in 2. Or in
            // brain 6 (Escape) for a frame: a portal opened anywhere (Abe's chant for #9000 at 8002) puts them all in it,
            // and one too far from it is back in 4 at once; the last one seen of #1002 was that. And
            // another upset Mudokon by it, the one that slapped it: seen as late or later, as the dead one's object is
            // marked dead a frame before it is destroyed and counted, while the others are seen on.)
            const s32 brain = seen.second.mState / 100;
            bool by = false;
            for (const auto& other : mMudsSeen)
            {
                by = by || (other.first != seen.first && other.second.mLastSeen >= seen.second.mLastSeen && other.second.mUpset && std::abs(other.second.mX - seen.second.mX) <= 60 && std::abs(other.second.mY - seen.second.mY) <= 10);
            }
            // (both upset: a worker shot by a Slig, or caught by a drill, next to a calm mate is not this, and is gone back for)
            const bool fight = offScreen && !seen.second.mFollowing && seen.second.mUpset && (brain == 4 || brain == 2 || brain == 1 || brain == 6) && by;
            fightDied = fightDied || fight;
            notFight = notFight || !fight;
            Log("  (a Mudokon gone: " + std::to_string(seen.first) + " last seen f=" + std::to_string(seen.second.mLastSeen) + " at " + std::to_string(seen.second.mX) + "," + std::to_string(seen.second.mY) + " state " + std::to_string(seen.second.mState) + (seen.second.mFollowing ? " following" : "") + (seen.second.mUpset ? " upset" : "") + (by ? " by another" : "") + (offScreen ? " off his screen" : "") + (fight ? ": a fight" : ": not a fight") + ")");
        }
        if (!givenUpDied && fightDied && !notFight)
        {
            givenUpDied = true;
            Log("a Mudokon died off his screen in a fight of Mudokons (killed " + std::to_string(mWorld.mKilled) + "): no going back for it");
        }
        // (the ones gone are counted now: not again with the next)
        for (auto it = mMudsSeen.begin(); it != mMudsSeen.end();)
        {
            const Entity* e = mWorld.Find(it->first);
            it = mWorld.mBrewery && (!e || !e->mLive || e->mGone) && it->second.mLastSeen != mAbe.mFrame ? mMudsSeen.erase(it) : std::next(it);
        }
    }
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
    // (AO, saving them: the ones left behind in a level, counted as killed by the way out of it (KillUnsavedMuds, AO
    // Factory::KillUnsavedMudsAO), are no death to go back from: the rewind is to before the way out with the same ones
    // left, and the way out was taken for what killed them. RuptureFarms' way to the Stock Yards with 2 of 28 saved:
    // "a Mudokon died (killed 26)", back, and stuck in path 19, aosa/a2.)
    const bool writtenOff = !mIsAe && SavesMudokons() && mKnow && Domain::AoWrittenOff(mKnow->mNav.Input().mKillUnsaved, mWorld.mRescued, mLastKilled, mWorld.mKilled);
    if (writtenOff)
    {
        Log("the level's way out wrote off the " + std::to_string(mWorld.mKilled - mLastKilled) + " Mudokons left behind in it (killed " + std::to_string(mWorld.mKilled) + "): no going back for them");
    }
    if (!givenUpDied && !writtenOff && !fated && mAuto && mProfile.mEnding == Ending::eSaveAll && mWorld.mKilled > mLastKilled && !mCheckpoints.empty() && mState == BotState::eRunning)
    {
        Log("a Mudokon died (killed " + std::to_string(mWorld.mKilled) + ")" + MudokonKillerNote());
        mLastKilled = mWorld.mKilled;
        if (LookNow())
        {
            TryFailed(map, "a Mudokon died");
            return;
        }
        mMudDeath = true;
        OnDeath(map);
        mMudDeath = false;
        mDeaths--;
        return;
    }
    if (mWorld.mKilled != mLastKilled || mWorld.mRescued != mLastRescued)
    {
        Log("Mudokons: rescued " + std::to_string(mWorld.mRescued) + " killed " + std::to_string(mWorld.mKilled));
        // (AE, saving them, Brewery path 20, Zulag 13: a save soon after a rescue. The ones shut away by its slam doors
        // gone for after it, he was shut in by the foot switches the ones following stepped on, stuck, and back to the
        // newest save before the rescue: the start of the path, the 3 saved lost, sy/runs/a_sw.)
        if (mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mPath == 20 && mWorld.mRescued > mLastRescued && mWorld.mKilled == mLastKilled)
        {
            SaveSoon(150);
        }
        // (AE, saving them, the Brewery: a Mudokon saved is something new, so the uses done over and over in this path count
        // from nought again, and one given up for that is let in again. Zulag 9's path 17: Lever#6002 sw175 for the well up,
        // pulled once a trip, given up on the 6th, and after #2011 #1005 was "can't be had", stuck at 462,2020, s22/brew/z9h84)
        if (mIsAe && SavesMudokons() && mWorld.mBrewery && mWorld.mRescued > mLastRescued)
        {
            const std::string prefix = std::to_string(mAbe.mLevel) + "/" + std::to_string(mAbe.mPath) + " ";
            for (auto it = mUsesDone.begin(); it != mUsesDone.end();)
            {
                if (it->first.rfind(prefix, 0) != 0)
                {
                    ++it;
                    continue;
                }
                const std::string action = it->first.substr(prefix.size());
                if (it->second >= 6 && mFailedTotal[action] == 6)
                {
                    Log("a Mudokon saved: " + action + " no longer given up for being done over and over");
                    mFailedActions.erase(action);
                    mFailedTotal.erase(action);
                    mFailedWhere.erase(action);
                }
                it = mUsesDone.erase(it);
            }
        }
        // (AE, saving them: a side trip that has saved more than ever before in it starts its deaths over. Given up, it goes back
        // to before he went in, and those saved go with it: the Barracks' path 5, Secret 19's pair saved and then 15 deaths
        // on the hops back by the flying mines, given up at f=480,000 or so in full run smg11, the pair and #14000 lost.)
        const s32 tripKey = mAbe.mLevel * 1000 + mAbe.mPath;
        if (mIsAe && SavesMudokons() && mSideTrips.count(mAbe.mPath) != 0 && mTripsGivenUp.count(tripKey) == 0)
        {
            const auto best = mTripBestRescued.find(tripKey);
            const auto came = mTripRescued.find(tripKey);
            const s32 was = best != mTripBestRescued.end() ? best->second : came != mTripRescued.end() ? came->second : mWorld.mRescued;
            if (mWorld.mRescued > was || best == mTripBestRescued.end())
            {
                if (mWorld.mRescued > was && mTripDeaths[tripKey] > 0)
                {
                    Log("path " + std::to_string(mAbe.mPath) + " is a side trip that has saved " + std::to_string(mWorld.mRescued) + ": its " + std::to_string(mTripDeaths[tripKey]) + " deaths start over");
                    mTripDeaths[tripKey] = 0;
                }
                mTripBestRescued[tripKey] = mWorld.mRescued;
            }
        }
        if (mWorld.mRescued > mLastRescued && !mMudGiveUps.empty())
        {
            for (const std::string& action : mMudGiveUps)
            {
                mFailedActions.erase(action);
                mActionDeaths.erase(action);
                mActionMudDeaths.erase(action);
                mMudRetried.insert(action);
                Log(action + ", given up for the Mudokons killed at it, is tried once more: what killed them may be over");
            }
            mMudGiveUps.clear();
        }
        if (mWorld.mKilled > mLastKilled)
        {
            mKillFrame = mAbe.mFrame;
        }
        mLastKilled = mWorld.mKilled;
        mLastRescued = mWorld.mRescued;
    }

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
        // (not out of the run-up of a running jump: there he would run on off the end of the floor with no jump.
        // The Barracks' path 5: the run on the ledge at 1987,1660 woke the Slig under it, and he went off the
        // ledge's end onto the flying mine below.)
        // (Abe's Motion_71_Knockback and Motion_72_KnockbackGetUp)
        if (mIsAe && (mAbe.mMotion == 71 || mAbe.mMotion == 72))
        {
            mKnocked = true;
            mKnockFrame = mAbe.mFrame;
        }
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
        if (mAbe.mOnGround || mWorld.mLooseRocks.size() < mLooseRocksSeen)
        {
            mLooseRocksSeen = mWorld.mLooseRocks.size();
        }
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
        if (awake > mLastAwakeSligs && mPilotActive && mPilotForTask && mAuto && mAbe.mOnGround && mPilot.Current().mKind != Prim::Kind::eRunJump && !(Hurry() && ((mPilot.Current().mKind == Prim::Kind::eMoveTo && mPilot.Current().mKeen) || mPilot.Current().mKind == Prim::Kind::ePress)))
        {
            mPilot.Start(Prim::Wait(2), mAbe);
        }
        mLastAwakeSligs = awake;
        // What the task won't wait for the end of its Prim for (not a wait: that is what it does about it)
        if (mAuto && mPilotActive && mPilotForTask && !mReflex && mTask && !mAbe.mTransition && mState == BotState::eRunning && mPilot.Current().mKind != Prim::Kind::eWait && mTask->CutsIn(*this))
        {
            mPilot.Start(Prim::Wait(1), mAbe);
        }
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

    mBits = 0;
    if (mWorld.mBeams.empty())
    {
        mBeamRolling = false;
    }
    if (mPilotActive && mAuto && mAbe.mFrame > mGreeterDashUntil && BeamHolds())
    {
        // (nothing held: walking he stops at the next cell, still he stays still)
        mBeamHeld++;
        if (mBeamHeld == 60)
        {
            Log("keeping still for a motion detector, doing " + mPilot.Current().Text());
        }
        if (BeamRoll())
        {
            mBeamHeld = 0;
            mPilotResult = mPilot.Step(mAbe, mBits);
        }
        else if (mBeamHeld > 900)
        {
            // No move fits between its passes here: what was being done has failed
            Log("the motion detector leaves no time to get on");
            mBeamHeld = 0;
            mPilotActive = false;
            mPilotResult = PilotStatus::eFailed;
            if (mPilotForTask)
            {
                mLastPrimFailed = "a motion detector leaves no time to get on";
                mLastPrimNoReaction = false;
            }
        }
    }
    else if (mPilotActive)
    {
        mBeamHeld = 0;
        mPilotResult = mPilot.Step(mAbe, mBits);
        // (AO: let go while the camera changes, for a dash that wants him standing on the next screen. Run on through the
        // change into the Scrabs' nest's camera 11, he stopped at 7483 for the hoist with the Scrab after him a few frames
        // too near; come onto the screen standing at 7433 and on from there, the Scrab held up at the end of its floor at
        // 6783 and he was up the hoist first. "Keep running to the next room and jump to the ledge.")
        if (mLetGoOnScreenChange && !mIsAe && mAbe.mTransition && !mAbe.mRiding && mPilotResult == PilotStatus::eRunning)
        {
            mBits = 0;
        }
        if (mPilotResult != PilotStatus::eRunning)
        {
            mPilotActive = false;
            mBits = 0;
            if (mPilotForTask && mPilotResult == PilotStatus::eFailed)
            {
                mLastPrimFailed = mPilot.Why();
                mLastPrimNoReaction = mPilot.NoReaction();
            }
        }
    }

    if (mState == BotState::eRunning && !mPilotActive && mKnow)
    {
        Think(map);
        if (mRestoring)
        {
            Input().mAutomationInput = 0;
            return;
        }
        if (mPilotActive && mAuto && BeamHolds())
        {
        }
        else if (mPilotActive)
        {
            // The new Prim's first buttons go in this frame
            mPilotResult = mPilot.Step(mAbe, mBits);
            if (mPilotResult != PilotStatus::eRunning)
            {
                mPilotActive = false;
                mBits = 0;
                if (mPilotResult == PilotStatus::eFailed)
                {
                    mLastPrimFailed = mPilot.Why();
                    mLastPrimNoReaction = mPilot.NoReaction();
                }
            }
        }
    }

    CheckEffects();
    // Only while it is playing (and once more to let go), so a script's own hold isn't overwritten
    const bool driving = mPilotActive || mState == BotState::eRunning;
    if (driving || mWasDriving)
    {
        Input().mAutomationInput = mBits;
    }
    mWasDriving = driving;
    if (mState == BotState::eRunning)
    {
        if (!mInputsStarted)
        {
            mInputsStarted = true;
            mInputsStartFrame = mAbe.mFrame;
        }
        mInputs.push_back(mBits);
    }

    if (mTracing)
    {
        char line[160];
        snprintf(line, sizeof(line), "%u %d %d %s m=%d af=%d %c vx=%d g=%d in=%x cam=%d%s\n", mAbe.mFrame, mAbe.mX, mAbe.mY, MoveName(mAbe.mMove), mAbe.mMotion, mAbe.mAnimFrame,
                 mAbe.mFacingLeft ? 'L' : 'R', mAbe.mVelXFp / 656, mAbe.mOnGround ? 1 : 0, Input().mAutomationInput, mAbe.mCamera, mAbe.mTransition ? " T" : "");
        mTrace += line;
        // (the move the pilot is making, when it changes)
        const std::string move = mPilot.Current().Text() + (mPilot.Current().mRunUp != 0 ? " run-up " + std::to_string(mPilot.Current().mRunUp) : "");
        if (move != mTraceMove)
        {
            mTraceMove = move;
            mTrace.pop_back();
            mTrace += " [" + move + "]\n";
        }
        // (his health while it is down: a Fleech's lick takes 15 in 100 of it)
        if (mAbe.mHealthFp < 0x10000)
        {
            mTrace.pop_back();
            mTrace += " hp=" + std::to_string(mAbe.mHealthFp * 100 / 0x10000) + "\n";
        }
        // (what of him the Sligs in the background have to see none of, while there are such)
        // (and riding: his box is then the beast's with his)
        if ((!mWorld.mSligs.empty() && mWorld.mSligs[0].mZShoot) || !mWorld.mBombs.empty() || mAbe.mRiding)
        {
            mTrace.pop_back();
            mTrace += " box=" + std::to_string(mAbe.mBoxX1 - mAbe.mX) + "," + std::to_string(mAbe.mTop - mAbe.mY) + "," + std::to_string(mAbe.mBoxX2 - mAbe.mX) + "," + std::to_string(mAbe.mBoxBottom - mAbe.mY) + "\n";
        }
        // The flying mines about: the box of each
        for (const BombCycle::Seen& bomb : mWorld.mBombs)
        {
            mTrace.pop_back();
            mTrace += " bm=" + std::to_string(bomb.mX / 256 + bomb.mLeft) + "," + std::to_string(bomb.mY / 256 + bomb.mTop) + "," + std::to_string(bomb.mX / 256 + bomb.mRight) + "," + std::to_string(bomb.mY / 256 + bomb.mBottom) + "\n";
        }
        // The flying Sligs about: where, which way they face and how fast they go
        for (const FlierAt& flier : mWorld.mFliers)
        {
            mTrace.pop_back();
            mTrace += " fl=" + std::to_string(flier.mX) + "," + std::to_string(flier.mY) + (flier.mFacingLeft ? "L" : "R") + std::to_string(flier.mVelX * 10 / 256) + "\n";
        }
        // The Paramites near him: where, doing what (motion, brain and its state), facing which way
        for (const ParamiteAt& paramite : mWorld.mParamites)
        {
            if (std::abs(paramite.mX - mAbe.mX) >= 800 && std::abs(paramite.mX - mAbe.mX) < 4000)
            {
                mTrace.pop_back();
                mTrace += " far=" + std::to_string(paramite.mX) + "," + std::to_string(paramite.mY) + ",m" + std::to_string(paramite.mMotion) + ",b" + std::to_string(paramite.mBrain) + "\n";
            }
            if (std::abs(paramite.mX - mAbe.mX) < 800 && std::abs(paramite.mY - mAbe.mY) < 400)
            {
                mTrace.pop_back();
                mTrace += " para=" + std::to_string(paramite.mX) + "," + std::to_string(paramite.mY) + ",m" + std::to_string(paramite.mMotion) + ",b" + std::to_string(paramite.mBrain) + "." + std::to_string(paramite.mSub) + (paramite.mPossessed ? "P" : "") + (paramite.mFacesLeft ? "L\n" : "R\n");
            }
        }
        // The Scrabs near him: where, doing what, facing which way
        for (const std::array<s32, 3>& bat : mWorld.mBats)
        {
            if (std::abs(bat[0] - mAbe.mX) < 700 && std::abs(bat[1] - mAbe.mY) < 400)
            {
                mTrace.pop_back();
                mTrace += " bat=" + std::to_string(bat[0]) + "," + std::to_string(bat[1]) + ",s" + std::to_string(bat[2]) + "\n";
            }
        }
        for (const ScrabAt& scrab : mWorld.mScrabs)
        {
            if (std::abs(scrab.mX - mAbe.mX) < 700 && std::abs(scrab.mY - mAbe.mY) < 400)
            {
                mTrace.pop_back();
                mTrace += " scrab=" + std::to_string(scrab.mX) + "," + std::to_string(scrab.mY) + ",m" + std::to_string(scrab.mMotion) + (scrab.mFacesLeft ? "L\n" : "R\n");
            }
        }
        // The Sligs near him, or near the one he has taken over: its object id, where, the motion, the brain and its sub-state, P for the one
        // he has taken over, which way it faces (L, R); then the map's Sligs gone (dead), by id
        s32 viewX = mAbe.mX;
        s32 viewY = mAbe.mY;
        for (const SligAt& host : mWorld.mSligs)
        {
            if (host.mPossessed)
            {
                viewX = host.mX;
                viewY = host.mY;
            }
        }
        for (const SligAt& slig : mWorld.mSligs)
        {
            if ((std::abs(slig.mX - mAbe.mX) < 700 && std::abs(slig.mY - mAbe.mY) < 400) || (std::abs(slig.mX - viewX) < 700 && std::abs(slig.mY - viewY) < 400))
            {
                mTrace.pop_back();
                mTrace += " slig=" + (slig.mId ? "#" + std::to_string(slig.mId) + " " : std::string()) + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + ",m" + std::to_string(slig.mMotion) + ",b" +
                          std::to_string(slig.mBrainCode) + "." + std::to_string(slig.mBrainSub) + (slig.mPossessed ? "P" : "") + (slig.mFacingLeft ? "L" : "R") + " beat" + std::to_string(slig.mBeatMin) + ".." + std::to_string(slig.mBeatMax) + " sd" + std::to_string(slig.mSightDelay) +
                          (slig.mShootsPossessed ? "sp" : "") + " pz" + std::to_string(slig.mStandLeftNow) + "\n";
            }
        }
        for (const Entity& gone : mWorld.mEntities)
        {
            if (gone.mKind == EntityKind::eSlig && gone.mGone && std::abs(gone.CentreX() - viewX) < 700)
            {
                mTrace.pop_back();
                mTrace += " slig_gone=#" + std::to_string(gone.mId) + "\n";
            }
        }
        // The Mudokons of the map near the view: id, where (live: where it is now), ducking when it is in its motion 'look out' is answered by
        for (const Entity& mud : mWorld.mEntities)
        {
            const s32 mx = mud.mLive ? mud.mLiveX : mud.CentreX();
            if (mud.mKind == EntityKind::eMudokon && !mud.mGone && std::abs(mx - viewX) < 400 && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - viewY) < 150)
            {
                mTrace.pop_back();
                mTrace += " mud=#" + std::to_string(mud.mId) + " " + std::to_string(mx) + "," + std::to_string(mud.mLive ? mud.mLiveY : mud.mY2) + (mud.mLive ? "" : "u") + " top" + std::to_string(mud.mLiveTop) + " act" + std::to_string(static_cast<int>(mud.mAct)) + " st" + std::to_string(mud.mState) + "\n";
            }
        }
        // The Fleeches near him (a: awake, s: asleep), and the invisibility he has or can chant for
        for (s32 pass = 0; pass < 2; pass++)
        {
            for (const RockAt& fleech : pass == 0 ? mWorld.mFleechesAwake : mWorld.mFleechesAsleep)
            {
                if (std::abs(fleech.mX - mAbe.mX) < 500 && std::abs(fleech.mY - mAbe.mY) < 300)
                {
                    mTrace.pop_back();
                    mTrace += " fl=" + std::to_string(fleech.mX) + "," + std::to_string(fleech.mY) + (pass == 0 ? (fleech.mChasing ? "c\n" : "a\n") : "s\n");
                }
            }
        }
        for (const SlurgAt& slurg : mWorld.mSlurgs)
        {
            if (std::abs(slurg.mX - mAbe.mX) < 400 && std::abs(slurg.mY - mAbe.mY) < 200)
            {
                mTrace.pop_back();
                mTrace += " sl=" + std::to_string(slurg.mX1) + ".." + std::to_string(slurg.mX2) + (slurg.mDir < 0 ? "L\n" : slurg.mDir > 0 ? "R\n" : "?\n");
            }
        }
        if (mWorld.mInvisCharge || mWorld.mInvisible)
        {
            mTrace.pop_back();
            mTrace += (mWorld.mInvisible ? " invisible" + std::to_string(mWorld.mInvisLeft) : std::string(" ring")) + "\n";
        }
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
}

static const s32 kRideRun = 625;

} // namespace Bot
