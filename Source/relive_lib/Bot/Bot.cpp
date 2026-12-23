#include "Bot.hpp"
#include "OpenPiece.hpp"
#include "BeatWay.hpp"
#include <array>
#include <cctype>
#include "ThrowArc.hpp"
#include "../BaseMap.hpp"
#include "../GameType.hpp"
#include "../logger.hpp"
#include "../../AliveLibAE/Input.hpp"
#include <cstdio>

namespace Bot {

// Marks a line of the input log as held while a modal (a movie) ran, not for a game frame
static const u32 kModalInput = 0x80000000u;
// AO: stocking up before leaving a path with a sack hopped into: the rocks thrown down for the sack to give again at most in
// a path (they may be lost), and the hops into it at most in a path (the Stock Yards' way back, path 4: four of them go on
// the flying mines and the mine by the alarm's flying mine before the stock-up)
// AO: deaths on the way to stock up in a path after which it is done without
static const s32 kStockDeaths = 6;
// AO: the times the reflex off a Slig's floor may turn him back from the same step of a plan in a path before that step is
// given up (Bot::MakeReflex)
static const s32 kFleeTurns = 3;
static const s32 kStockRounds = 3;
static const s32 kStockHops = 8;
// AO: fewer grenades than this in hand on the way out of a path with a boom machine: spent, and stocked up from it.
// (Zulag 3's Door #2, path 5, wants two for its moving bombs, and more for its Sligs and orbs past them.)
static const s32 kFewGrenades = 3;

// AO: a sack of rocks in the path (any kind, hopped into or not)
static bool RockSackHere(const World& world)
{
    for (std::size_t k = 0; k < world.mEntities.size() && k < world.mTlvs.size(); k++)
    {
        if (static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvType == ReliveTypes::eRockSack)
        {
            return true;
        }
    }
    return false;
}
static const s32 kMaxCheckpoints = 8;
static const s32 kAttemptsPerCheckpoint = 6;
static const s32 kTripDeaths = 15;
// AO: the last-resort tries from one save, each held back two frames more: 0 to 78 frames, past a Scrab's whole
// round (Bot::SweepInstead)
static const s32 kSweepTries = 40;
static const u32 kCheckpointEveryFrames = 90;
// AE, saving them: how often a Mudokon goal is set out on with none saved meanwhile before it is given up in the path
// (the most a goal that was then had took in the runs so far: 74, Mudokon#22005)
static const s32 kGoalStartsMax = 120;
// Looking ahead: how often a save is taken with a Slig awake on the screen, and how many tries may fail without a
// save somewhere new before being hurt is put up with (and as many again before it is given up)
static const u32 kCheckpointEveryFramesWatched = 30;
static const s32 kTriesPerObstacle = 600;
// The same in frames of the game played in tries that failed: for a way through unhurt, and for one at all
static const s32 kFramesPerObstacle = 6000;
static const s32 kPopsPerObstacleDying = 8;
static const s32 kFramesPerObstacleDying = 60000;
// and how many saves it goes back for a way through unhurt before that
static const s32 kPopsPerObstacle = 2;
// What a switch tried to see what it does costs more when nothing known takes him back from it
static const s32 kNoWayBackCost = 200000;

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

bool Bot::FollowingEndangers() const
{
    if (!mKnow || !mWorld.mMount.mLive)
    {
        return false;
    }
    // (a moving bomb that waits for a switch, at its level: it walks along that, floor to floor, after him; or a Slig asleep
    // there, which its steps wake as it comes near (Slig::Brain_Sleeping, a noise in its wake-up distance). Scrabania's
    // path 8: "dismount after the last gap so you can sneak onto the next screen", the Slig asleep at 1539,319.)
    for (const Entity& e : mWorld.mEntities)
    {
        const bool bomb = e.mKind == EntityKind::eMovingBomb && e.mInputs[0] > 1 && !e.mHalf && mWorld.mMount.mY >= e.mY1 && mWorld.mMount.mY <= e.mY2 + 60;
        const bool sleeper = e.mKind == EntityKind::eSlig && e.mState == 1 && e.mSwitch <= 1 && !e.mHalf && std::abs(e.mY2 - mWorld.mMount.mY) <= 30;
        if (!e.mGone && (bomb || sleeper))
        {
            return true;
        }
    }
    return false;
}

void Bot::ZapFailed(u32 sligId)
{
    if (mKnow)
    {
        mKnow->mZapFailed.insert(sligId);
    }
}

void Bot::SligNeverTurns(u32 sligId)
{
    if (mKnow)
    {
        mKnow->mSligNeverTurns.insert(sligId);
        mWorld.mSligNeverTurns.insert(sligId);
    }
}

u32 Bot::SpeakWait() const
{
    // (the third word in both: measured in AO, the third button is Abe's wait (Motion_13_Speak) and the fourth his
    // anger (Motion_10_Speak), as relive's input has them)
    return Btn::eSpeak3;
}

bool Bot::SwitchTurns(s32 sw) const
{
    if (sw <= 1)
    {
        return false;
    }
    return SwitchCycles(sw, nullptr) || WorkerTurns(sw);
}

bool Bot::ZoneCyclesHere(s32 sw) const
{
    return SavesMudokons() && mKnow && IsAe() && Domain::ZoneCycled(mKnow->mNav, sw, mAbe.mX, mAbe.mY);
}

std::array<bool, 256> Bot::ZonesOver(const NavInput& in, s32 x, s32 y)
{
    std::array<bool, 256> here{};
    for (const NavFeature& z : in.mFeatures)
    {
        if (z.mKind == FeatureKind::eSwitchZone && z.mA == 2 && z.mSwitch > 1 && z.mSwitch < 256 && x >= z.mX1 && x <= z.mX2 && y >= z.mY1 && y <= z.mY2 + 20)
        {
            here[static_cast<std::size_t>(z.mSwitch)] = true;
        }
    }
    return here;
}

bool Bot::WorkerTurns(s32 sw) const
{
    if (sw <= 1)
    {
        return false;
    }
    for (const Entity& lever : mWorld.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mSwitch != sw)
        {
            continue;
        }
        for (const Entity& mud : mWorld.mEntities)
        {
            if (Domain::AngryWorker(mud) && std::abs((mud.mLive ? mud.mLiveX : mud.CentreX()) - lever.CentreX()) < 60 && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - lever.mY2) < 40)
            {
                return true;
            }
        }
    }
    return false;
}

// (AE, saving them: a crossing (and those gone through with it) that ends under a drill at work, with a cell past the drills
// along that floor and no gate between: on to the first of those, not stopped under it. The Mudanchee hub's Secret 13: the
// walk through where slam door #9017 was ends at 887,1240 under the first of the four drills of 875..975, the way to
// Lever#9005; no moment to stop there was ever found in 1,000 frames. fromX is where the walk comes from, for its way.)
s32 Bot::PastSweptCells(const NavGraph& nav, const World& world, bool ae, bool saves, s32 to, s32 fromX)
{
    // (AO: a meat saw seen about that comes down on him stood there, by his middle (MeatSaw::GrindUpObjects). RuptureFarms'
    // path 15, Secret A: "Cross walk 1439,798->1464,798" through the electric wall into the cell under the saw of 1447..1473,
    // then on to the lever at 1489 as the next step: he stood there between the two and the saw had him, three times.)
    const auto over = [&nav, &world, ae](s32 node)
    {
        if (ae)
        {
            return GoToTask::SweepOver(nav, world, node) != nullptr;
        }
        const NavNode& n = nav.Nodes()[node];
        const s32 tall = n.mHalf ? 30 : 60;
        for (const SweepAt& sweep : world.mSweeps)
        {
            const s32 margin = sweep.mByMiddle ? 0 : 12;
            if (sweep.mHalf == n.mHalf && sweep.mVertical && sweep.Hits(0, 200, n.mX - margin, n.mY - tall, n.mX + margin, n.mY))
            {
                return true;
            }
        }
        return false;
    };
    if (!saves || to < 0 || !over(to))
    {
        return to;
    }
    const bool left = nav.Nodes()[to].mX < fromX;
    s32 past = to;
    for (s32 guard = 0; guard < 12 && over(past); guard++)
    {
        s32 next = -1;
        const NavNode& n = nav.Nodes()[past];
        for (s32 k = n.mFirstEdge; k < n.mFirstEdge + n.mEdgeCount; k++)
        {
            if (nav.Edges()[k].mKind == EdgeKind::eWalk && nav.Edges()[k].mLeft == left && (ae || !nav.Nodes()[nav.Edges()[k].mTo].mHazard))
            {
                next = nav.Edges()[k].mTo;
            }
        }
        if (next < 0)
        {
            break;
        }
        past = next;
    }
    // (and on one more cell where that one is the foot of a hoist: the run into a roll under the drills ends there, to be up at once,
    // and not a cell short of it and walked on. The hand run of Mudanchee's Secret 13: rolled to 1012, up held.)
    if (ae && past != to && !over(past))
    {
        const NavNode& n = nav.Nodes()[past];
        for (s32 k = n.mFirstEdge; k < n.mFirstEdge + n.mEdgeCount; k++)
        {
            const NavEdge& e = nav.Edges()[k];
            if (e.mKind != EdgeKind::eWalk || e.mLeft != left || over(e.mTo))
            {
                continue;
            }
            const NavNode& m = nav.Nodes()[e.mTo];
            for (s32 j = m.mFirstEdge; j < m.mFirstEdge + m.mEdgeCount; j++)
            {
                if (nav.Edges()[j].mKind == EdgeKind::eHoistUp)
                {
                    past = e.mTo;
                }
            }
        }
    }
    // (no region check: with the drills known to run, the cells under them are regions of their own, and the cells past
    // them another; a gate between is what would make it another way)
    if (past != to && !over(past) && nav.Nodes()[past].mLine == nav.Nodes()[to].mLine &&
        !Domain::GateBetween(nav, world, nav.Nodes()[to].mX, nav.Nodes()[past].mX, nav.Nodes()[to].mY, nav.Nodes()[to].mHalf))
    {
        return past;
    }
    return to;
}

s32 Bot::PastRunningDrills(s32 to, s32 fromX)
{
    const s32 past = PastSweptCells(mKnow->mNav, mWorld, mIsAe, SavesMudokons(), to, fromX);
    if (past != to)
    {
        Log("the walk ends under a drill at work: on past the drills to " + std::to_string(mKnow->mNav.Nodes()[past].mX) + "," + std::to_string(mKnow->mNav.Nodes()[past].mY));
    }
    return past;
}

s32 Bot::PastScreenGap(s32 node, bool log)
{
    // (told to stop there, he stood two cells short of it for good, the pilot taking the walk as done: the Rupture Farms
    // return's path 11, 2288,316, 240 into its screen, from 2338 three times 400 steps, and the path given up; first by
    // the Cross step's own target, then by the walks that follow one another gone in one go, Replan)
    if (mIsAe || !mKnow || node < 0 || node >= static_cast<s32>(mKnow->mNav.Nodes().size()))
    {
        return node;
    }
    const NavGraph& nav = mKnow->mNav;
    const NavNode& t = nav.Nodes()[node];
    const s32 camX = (t.mX >= 0 ? t.mX / 1024 : (t.mX - 1023) / 1024) * 1024;
    if (t.mX - camX >= 256 && t.mX - camX <= 624)
    {
        return node;
    }
    for (s32 k = t.mFirstEdge; k < t.mFirstEdge + t.mEdgeCount; k++)
    {
        const NavEdge& w = nav.Edges()[k];
        // (and only on, away from where he is: a gap cell on the far side of a step over from his screen is reached by that
        // step, and sent back over it he went to and fro, the Rupture Farms return's path 11's 4336,317 from 3687 on the
        // screen before it)
        const s32 at = AbeNode();
        const bool back = at >= 0 && nav.CameraOf(nav.Nodes()[w.mTo].mX, nav.Nodes()[w.mTo].mY - 5) == nav.CameraOf(nav.Nodes()[at].mX, nav.Nodes()[at].mY - 5);
        // (or, the cell being the first one of its screen, 240 into it, the next cell on along that screen: walked to from the
        // screen before, he comes out of the gap past it, and back to it he went over the gap again, to and fro for good. The
        // Paramonian Temple's path 2, 3687 to 4336 and on to the meat sack at 4536; rolled, its path 6, 615 to 1264.)
        const NavNode& wTo = nav.Nodes()[w.mTo];
        const s32 wLocal = wTo.mX - (wTo.mX >= 0 ? wTo.mX / 1024 : (wTo.mX - 1023) / 1024) * 1024;
        const bool onAlong = (w.mKind == EdgeKind::eWalk || w.mKind == EdgeKind::eRoll) && !back && at >= 0 && nav.CameraOf(wTo.mX, wTo.mY - 5) == nav.CameraOf(t.mX, t.mY - 5) && wLocal >= 256 && wLocal <= 624 &&
                             std::abs(wTo.mX - t.mX) <= NavGraph::GridStep(t.mHalf) && (wTo.mX - t.mX) * (t.mX - nav.Nodes()[at].mX) > 0;
        if (onAlong || (w.mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[w.mTo].mX - t.mX) > 3 * NavGraph::GridStep(t.mHalf) && !back))
        {
            if (log)
            {
                Log("the cell at " + std::to_string(t.mX) + "," + std::to_string(t.mY) + " is past the screen's edge: on over it to " + std::to_string(nav.Nodes()[w.mTo].mX) + "," + std::to_string(nav.Nodes()[w.mTo].mY));
            }
            return w.mTo;
        }
    }
    // (a gap cell on the far side of a step over from his screen: the first cell in from it on its own screen instead. Told
    // to walk to the gap cell itself, he came over the edge and stopped a cell and a half into the screen, outside what the
    // pilot takes as by the edge, walked back for it and over the edge again, to and fro for 20,000 frames: the Rupture
    // Farms return's path 11, 4336,317 from 3487, the way to the board room's door.)
    const s32 cam = nav.CameraOf(t.mX, t.mY - 5);
    // (only for one across the edge from where he is: on its own screen already, he goes on into the gap himself, toward
    // the edge. The Rupture Farms return's path 18, the walk from 265,317 to 240,317 and out to path 16: sent back to 265,
    // where he stood, it was done at once, over and over, in one frame for good.)
    const s32 here = AbeNode();
    const bool across = here >= 0 && nav.CameraOf(nav.Nodes()[here].mX, nav.Nodes()[here].mY - 5) != cam;
    for (s32 k = t.mFirstEdge; across && k < t.mFirstEdge + t.mEdgeCount; k++)
    {
        const NavEdge& w = nav.Edges()[k];
        const NavNode& in = nav.Nodes()[w.mTo];
        const s32 inX = in.mX - camX;
        if (w.mKind == EdgeKind::eWalk && in.mLine == t.mLine && std::abs(in.mX - t.mX) <= 3 * NavGraph::GridStep(t.mHalf) && nav.CameraOf(in.mX, in.mY - 5) == cam && inX >= 256 && inX <= 624)
        {
            if (log)
            {
                Log("the cell at " + std::to_string(t.mX) + "," + std::to_string(t.mY) + " is in its screen's gap: to " + std::to_string(in.mX) + "," + std::to_string(in.mY) + ", the first cell in from it");
            }
            return w.mTo;
        }
    }
    return node;
}

bool Bot::NoStopAt(s32 node) const
{
    if (!mKnow || node < 0 || node >= static_cast<s32>(mKnow->mNav.Nodes().size()))
    {
        return false;
    }
    const NavGraph& nav = mKnow->mNav;
    const NavNode& at = nav.Nodes()[node];
    if (at.mTrapDoor >= 0 && SwitchTurns(nav.Input().mFeatures[at.mTrapDoor].mSwitch))
    {
        return true;
    }
    // (the game's wall gets what is within 4 of where the map puts it, and he is some 12 to a side)
    const s32 reach = 4 + (at.mHalf ? 6 : 12);
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eBarrier && f.mBeam && f.mHalf == at.mHalf && f.mY1 <= at.mY && f.mY2 >= at.mY - 40 && std::abs(at.mX - f.mX1) <= reach && WorkerTurns(f.mSwitch))
        {
            return true;
        }
    }
    return false;
}

// AO: a cell along from under where the Slig a lever has let out comes down, once he is done pulling it, out of the way
// of its first shots (Domain's SpawnedSligTakeOvers)
class StepAsideTask final : public Task
{
public:
    explicit StepAsideTask(s32 x)
        : mX(x)
    {
    }
    std::string Name() const override
    {
        return "a cell along from under the Slig";
    }
    TaskStep Next(Bot& bot, const std::string& /*lastFailed*/) override
    {
        if (mGiven)
        {
            return TaskStep::Done();
        }
        if (!bot.Abe().Settled() && ++mWaits < 60)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        mGiven = true;
        return TaskStep::Do(Prim::MoveTo(mX, Gait::eWalk));
    }

private:
    s32 mX;
    bool mGiven = false;
    s32 mWaits = 0;
};

// AO: a timed mine slapped from the cell beside it, crouched, and back out of its blast at a roll (Domain's TimedMines). On
// the same floor already, rolled to that cell (under the low ceiling there a roll is the only way); else to the cell to
// roll back to first.
// (slog: for a Slog asleep on the far side of the mine. Onto the mine's floor and no further, in at a sneak (a walk wakes
// it), and away at a run once it is slapped: the run wakes the Slog, which comes after him and is at the mine as it goes
// off. paramonia_temple path 7, measured (build-bot/t2/tm1.txt): sneaked from 590 to 440, slapped the mine of 411 facing
// left, ran to 590; the Slog of 291 woke as he ran and was gone in the blast 66 frames after the slap. Walked in from
// 590 instead, it woke with him at 548 and was over the mine before it was set.)
class ArmMineTask final : public Task
{
public:
    ArmMineTask(u32 mine, s32 arm, s32 retreat, u32 slig, bool slog = false)
        : mMine(mine)
        , mArm(arm)
        , mRetreat(retreat)
        , mSlig(slig)
        , mSlog(slog)
    {
    }
    std::string Name() const override
    {
        return "Arm TimedMine#" + std::to_string(mMine);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override
    {
        const NavGraph& nav = bot.Nav();
        const AbeState& abe = bot.Abe();
        const NavNode& arm = nav.Nodes()[mArm];
        const NavNode& back = nav.Nodes()[mRetreat];
        const Entity* mine = bot.GetWorld().Find(mMine);
        if (++mSteps > 200)
        {
            return TaskStep::Failed("the mine was never set off");
        }
        switch (mPhase)
        {
            case 0:
            {
                // (on that floor already, by its height: the run past the Slig of 2651 left him at 3437,773, a cell the nav
                // graph has as another than the one the plan has, and a GoTo to where he stood waited on the Slig for good)
                const s32 at = bot.AbeNode();
                if ((at >= 0 && nav.Nodes()[at].mLine == arm.mLine) || (abe.mOnGround && std::abs(abe.mY - arm.mY) <= 12 && std::abs(abe.mX - back.mX) <= 3 * NavGraph::GridStep(arm.mHalf)))
                {
                    bot.Log("at the mine's floor by " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": for TimedMine#" + std::to_string(mMine));
                    mPhase = 1;
                    return Next(bot, lastFailed);
                }
                if (!mGo && mSlog)
                {
                    // (to a cell off it that walks onto it, over a screen's edge as a rule: the rest at a sneak. Walked onto
                    // it, the stop there slid him on a cell, and the Slog woke: paramonia_temple path 7, in from 1264 to 615 and
                    // on to 590.)
                    const NavGraph* graph = &nav;
                    const s32 line = arm.mLine;
                    std::vector<bool> into(nav.Nodes().size(), false);
                    bool any = false;
                    for (const NavEdge& e : nav.Edges())
                    {
                        if (e.mKind == EdgeKind::eWalk && nav.Nodes()[e.mFrom].mLine != line && nav.Nodes()[e.mTo].mLine == line && nav.Nodes()[e.mFrom].mHalf == arm.mHalf &&
                            std::abs(nav.Nodes()[e.mFrom].mY - arm.mY) <= 12)
                        {
                            into[static_cast<std::size_t>(e.mFrom)] = true;
                            any = true;
                        }
                    }
                    mGo = std::make_unique<GoToTask>("to the mine's floor", [graph, line, into, any](s32 n)
                                                     { return any ? into[static_cast<std::size_t>(n)] : graph->Nodes()[n].mLine == line; });
                }
                if (!mGo)
                {
                    const s32 to = mRetreat;
                    mGo = std::make_unique<GoToTask>("to the mine's floor", [to](s32 n)
                                                     { return n == to; });
                }
                const TaskStep step = mGo->Next(bot, lastFailed);
                if (step.mKind != TaskStep::Kind::eDone)
                {
                    return step;
                }
                mPhase = 1;
                return TaskStep::Do(Prim::Wait(1));
            }
            case 1:
            {
                // (with the Slig awake, from the cell he rolls back to, out of its sight behind the tube's walls, and only
                // once it walks off away from him: rolled in while it stood facing him there, or turned to, he was shot as
                // he turned to roll back. The Rupture Farms return's path 4, the Slig of 3612 woken by the alarm: from
                // 3437 as it walked off right from 3537, the mine got it each time (measured); as it stood at 3537, it got
                // him.)
                const SligAt* awake = nullptr;
                // (looked at in the world's own list: a pointer into a copy of it, as a conditional over the list makes, is
                // gone after the loop)
                for (const SligAt& s : bot.GetWorld().mSligs)
                {
                    awake = mSlig != 0 && s.mId == mSlig && !s.mAsleep && !s.mPossessed ? &s : awake;
                }
                const bool walkingOff = awake && (awake->mMotion == 1 || awake->mMotion == 2) && awake->mFacingLeft == (abe.mX > awake->mX);
                if (awake && !mStarted && !walkingOff)
                {
                    if (mWaits == 0)
                    {
                        bot.Log("the Slig at " + std::to_string(awake->mX) + " is awake: waiting at " + std::to_string(back.mX) + " for it to walk off");
                    }
                    if (std::abs(abe.mX - back.mX) > 6)
                    {
                        return TaskStep::Do(Prim::MoveTo(back.mX, Gait::eWalk));
                    }
                    if (++mWaits > 750)
                    {
                        return TaskStep::Failed("the Slig never walked off");
                    }
                    mSteps--;
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (!mStarted)
                {
                    bot.Log(awake ? "the Slig walks off from " + std::to_string(awake->mX) + ": in to the mine" : std::string("in to the mine"));
                }
                mStarted = true;
                if (std::abs(abe.mX - arm.mX) > 6)
                {
                    if (mSlog && abe.mMove == Move::eCrouch)
                    {
                        return TaskStep::Do(Prim::Press(Btn::eUp));
                    }
                    return TaskStep::Do(Prim::MoveTo(arm.mX, mSlog ? Gait::eSneak : Gait::eRoll));
                }
                mWaits = 0;
                mPhase = 2;
                return TaskStep::Do(Prim::Wait(1));
            }
            case 2:
                // (facing it: the sneak in may have ended turned away)
                if (mSlog && mine && abe.mMove != Move::eCrouch && abe.Settled() && abe.mFacingLeft != (mine->CentreX() < abe.mX))
                {
                    return TaskStep::Do(Prim::Face(mine->CentreX() < abe.mX));
                }
                // (crouched: standing, the action is a shrug)
                if (abe.mMove != Move::eCrouch)
                {
                    return abe.Settled() ? TaskStep::Do(Prim::Press(Btn::eDown)) : TaskStep::Do(Prim::Wait(1));
                }
                mPhase = 3;
                return TaskStep::Do(Prim::Press(Btn::eAction));
            case 3:
                mPhase = 4;
                return TaskStep::Do(Prim::MoveTo(back.mX, mSlog ? Gait::eRun : Gait::eRoll));
            default:
                // (until it has gone off)
                if (!mine || mine->mGone || ++mWaits > 120)
                {
                    return TaskStep::Done();
                }
                return TaskStep::Do(Prim::Wait(2));
        }
    }

private:
    u32 mMine;
    s32 mArm;
    s32 mRetreat;
    u32 mSlig;
    bool mSlog = false;
    bool mStarted = false;
    s32 mPhase = 0;
    s32 mSteps = 0;
    s32 mWaits = 0;
    std::unique_ptr<GoToTask> mGo;
};

// AO: the cells and the timings of PlateAmbushTask, from the switch, its droppers, the screen's edge and the barrier
PlateAmbushRules::Cells PlateAmbushRules::CellsOf(const NavGraph& nav, const std::vector<Entity>& entities, s32 backNode, s32 pastNode, s32 onNode, s32 dir)
{
    Cells c;
    const NavNode& past = nav.Nodes()[pastNode];
    const NavNode& back = nav.Nodes()[backNode];
    const NavNode& on = nav.Nodes()[onNode];
    const s32 cell = NavGraph::GridStep(on.mHalf);
    // (the last cell of the webs' screen on the way out: the one past the first from them whose walk goes over the screen's edge)
    c.mEdgeX = back.mX;
    for (s32 x = past.mX; (x - back.mX) * dir > 0; x -= dir * cell)
    {
        const s32 n = nav.NodeAt(x, past.mY, past.mHalf, 12);
        if (n >= 0 && nav.AtScreenEdge(n))
        {
            // (the walk from the cell over the edge starts on the far side: the cell on the webs' side of it is the last of the screen)
            c.mEdgeX = nav.Nodes()[n].mX + dir * cell;
            break;
        }
    }
    // (the rock nearest to the switch, its near edge: the cell before it, at a run, is where the barrier ends and the roll starts)
    s32 nearEdge = 0;
    for (const Entity& drop : entities)
    {
        const s32 off = (drop.CentreX() - on.mX) * dir;
        if (drop.mKind == EntityKind::eDropper && !drop.mGone && drop.mHalf == on.mHalf && off >= 50 && off <= 220 && (c.mRockX == 0 || off < (c.mRockX - on.mX) * dir))
        {
            c.mRockX = drop.CentreX();
            nearEdge = dir > 0 ? drop.mX1 : drop.mX2;
        }
    }
    if (c.mRockX == 0)
    {
        c.mRockX = on.mX + dir * 6 * cell;
        nearEdge = c.mRockX;
    }
    c.mRunX = on.mX + dir * (std::abs(nearEdge - on.mX) / cell) * cell;
    c.mTunnelX = on.mX + dir * cell;
    // (both in the rock's reach, 50 past its middle at most, when it lands: a runner is 7 a frame, a rock 16 frames, his roll over the
    // switch 4 more, and a margin)
    c.mRollAt = 50 + kRunnerStep * (kFall + kRoll) + 29;
    return c;
}

// (the Paramite after him that is running and nearest to the first rock is within the reach of it by the time the rock lands)
bool PlateAmbushRules::RollNow(const std::vector<ParamiteAt>& paramites, s32 abeY, const Cells& c, s32 dir)
{
    s32 best = 100000;
    for (const ParamiteAt& p : paramites)
    {
        if (!p.mPossessed && !p.Hidden() && p.mBrain == 2 && p.mSub == 7 && std::abs(p.mY - abeY) < 40)
        {
            best = std::min(best, (p.mX - c.mRockX) * dir);
        }
    }
    return best <= c.mRollAt;
}

// (one after him at the last motion of its hiss: its run is 40 frames after the hiss began)
bool PlateAmbushRules::Cue(const std::vector<ParamiteAt>& paramites, s32 abeY)
{
    for (const ParamiteAt& p : paramites)
    {
        if (!p.mPossessed && !p.Hidden() && p.mBrain == 2 && p.mMotion == 17 && std::abs(p.mY - abeY) < 40)
        {
            return true;
        }
    }
    return false;
}

// AO: Paramites up webs set coming down and led onto the rocks of a foot switch (Domain's PlateAmbushes). Made RUNNERS, as they
// are by the guide ("run and jump down and to the left, drop and roll in mid-run to slip beneath the barrier and roll across the
// plate just in time to crush the pursuing Paramites"), measured in paramonia_temple path 5 (research/ao_pt5_plan.md, the second
// plan, 16 starts by hand): run past the webs to set them coming down, back to the last cell of their screen and stand there
// facing out until two are after him (seen), and out at once, so that they are made a pack on that screen and come at a run, one
// speed, 21 px apart; to the barrier at a run and rolled into its tunnel, crouched, until both will be in the first rock's reach as
// it lands (16 frames after the switch, his roll onto it 4 more, a runner's 7 px a frame); rolled on over the switch, up and
// turned to the rocks: the third hisses, and runs 40 frames after its hiss began, so he is on the switch again as its last
// motion begins (the rocks come down on it as it runs by). Done when none is after him. No checkpoint from the run past the webs
// on (a checkpoint taken in the race was where the old runs' hundreds of deaths came from).
class PlateAmbushTask final : public Task
{
public:
    PlateAmbushTask(s32 back, s32 past, s32 on, s32 off)
        : mBack(back)
        , mPast(past)
        , mOn(on)
        , mOff(off)
    {
    }
    std::string Name() const override
    {
        return "the web Paramites onto the foot switch's rocks";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override
    {
        const NavGraph& nav = bot.Nav();
        const AbeState& abe = bot.Abe();
        const NavNode& back = nav.Nodes()[mBack];
        const NavNode& on = nav.Nodes()[mOn];
        const s32 cell = NavGraph::GridStep(on.mHalf);
        const bool toWebs = nav.Nodes()[mPast].mX > back.mX;
        const s32 dir = toWebs ? 1 : -1;
        if (++mSteps > 600)
        {
            return TaskStep::Failed("never got through the ambush");
        }
        if (mPhase > 0)
        {
            bot.HoldCheckpoints(abe.mFrame + 4);
        }
        if (!mReady)
        {
            mReady = true;
            const PlateAmbushRules::Cells c = PlateAmbushRules::CellsOf(nav, bot.GetWorld().mEntities, mBack, mPast, mOn, dir);
            mEdgeX = c.mEdgeX;
            mRockX = c.mRockX;
            mRunX = c.mRunX;
            mTunnelX = c.mTunnelX;
            mRollAt = c.mRollAt;
        }
        // (its phase is read from the world: Paramites already after him are not run past the webs to set off: the pack is down, to the
        // cell off the switch at once, and the way on from there)
        if (mPhase == 0 && !mGo && Pack(bot) > 0)
        {
            bot.Log("the Paramites are down already: not past the webs again, to the cell off the switch at " + std::to_string(nav.Nodes()[mOff].mX));
            mPhase = 20;
        }
        switch (mPhase)
        {
            case 20:
            {
                if (bot.AbeNode() != mOff)
                {
                    if (!mGo)
                    {
                        const s32 at = mOff;
                        mGo = std::make_unique<GoToTask>("to the cell off the switch", [at](s32 n)
                                                         { return n == at; });
                        mGo->SetChased(true);
                    }
                    const TaskStep step = mGo->Next(bot, lastFailed);
                    if (step.mKind != TaskStep::Kind::eDone)
                    {
                        return step;
                    }
                }
                mPhase = 10;
                return TaskStep::Do(Prim::Wait(1));
            }
            case 0:
            {
                if (bot.AbeNode() != mBack)
                {
                    if (!mGo)
                    {
                        const s32 at = mBack;
                        mGo = std::make_unique<GoToTask>("to the rocks' far side", [at](s32 n)
                                                         { return n == at; });
                    }
                    const TaskStep step = mGo->Next(bot, lastFailed);
                    if (step.mKind != TaskStep::Kind::eDone)
                    {
                        return step;
                    }
                }
                bot.Log("past the webs to " + std::to_string(nav.Nodes()[mPast].mX) + ", back to the last cell of their screen at " + std::to_string(mEdgeX) +
                        ", and their Paramites onto the rocks of the switch at " + std::to_string(on.mX));
                mPhase = 1;
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[mPast].mX, Gait::eRun));
            }
            case 1:
                mPhase = 2;
                return TaskStep::Do(Prim::Face(toWebs));
            case 2:
                mPhase = 3;
                mWait = 0;
                return TaskStep::Do(Prim::MoveTo(mEdgeX, Gait::eRun));
            case 3:
            {
                // (until two are after him, seen; out at once then, before the one nearest turns and hisses at him)
                if (Pack(bot) >= 2 || ++mWait > 120)
                {
                    bot.Log(std::string(Pack(bot) >= 2 ? "two are after him" : "no two after him in 120 frames") + ": out at a run to " + std::to_string(mRunX) + ", rolled into the tunnel at " + std::to_string(mTunnelX) + " (the nearest rock at " + std::to_string(mRockX) + ")");
                    mPhase = 4;
                    mWait = 0;
                    return TaskStep::Do(Prim::MoveTo(mRunX, Gait::eRun));
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            case 4:
                mPhase = 5;
                mWait = 0;
                return TaskStep::Do(Prim::MoveTo(mTunnelX, Gait::eRoll));
            case 5:
            {
                // (crouched in the tunnel, the switch before him: on over it when both will be in the first rock's reach as it lands)
                if (++mWait > 150 || PlateAmbushRules::RollNow(bot.GetWorld().mParamites, abe.mY, PlateAmbushRules::Cells{mEdgeX, mRockX, mRunX, mTunnelX, mRollAt}, dir))
                {
                    mPhase = 6;
                    return TaskStep::Do(Prim::MoveTo(nav.Nodes()[mOff].mX, Gait::eRoll));
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            case 6:
                mPhase = 10;
                return abe.mMove == Move::eCrouch ? TaskStep::Do(Prim::Press(Btn::eUp)) : TaskStep::Do(Prim::Wait(1));
            case 10:
                mPhase = 11;
                mWait = 0;
                return TaskStep::Do(Prim::Face(!toWebs));
            case 11:
            {
                // (armed, facing the rocks: looked at every frame. Onto the switch as the last motion of the hiss of one that is not
                // yet running begins, its run 40 frames after the hiss began; or when one stands or runs where a rock lands)
                if (mWait >= 6 && Pack(bot) == 0)
                {
                    return TaskStep::Done();
                }
                const bool cue = PlateAmbushRules::Cue(bot.GetWorld().mParamites, abe.mY);
                if (++mWait > 150 || cue || Under(bot, on.mX, PlateAmbushRules::kLook))
                {
                    mPhase = 12;
                    mAfter = 0;
                    return TaskStep::Do(Prim::MoveTo(on.mX, Gait::eWalk));
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            default:
                // (done only when every Paramite that came down is seen gone; one left is led on again, from the cell off the switch)
                if (++mAfter < 14)
                {
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (Pack(bot) > 0 && mTries < 4)
                {
                    mTries++;
                    mPhase = 21;
                    return TaskStep::Do(Prim::Wait(1));
                }
                return TaskStep::Done();
            case 21:
                mPhase = 10;
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[mOff].mX, Gait::eWalk));
        }
    }


    // The Paramites after him on his floor
    static s32 Pack(const Bot& bot)
    {
        s32 n = 0;
        for (const ParamiteAt& p : bot.GetWorld().mParamites)
        {
            n += !p.mPossessed && p.mBrain == 2 && std::abs(p.mY - bot.Abe().mY) < 40 ? 1 : 0;
        }
        return n;
    }

private:
private:
    // Whether a Paramite on his floor stands, or runs at him, where a rock lands in the frames ahead
    static bool Under(const Bot& bot, s32 switchX, s32 ahead)
    {
        const World& world = bot.GetWorld();
        s32 lo = 0;
        s32 hi = 0;
        for (const Entity& drop : world.mEntities)
        {
            if (drop.mKind == EntityKind::eDropper && !drop.mGone && std::abs(drop.CentreX() - switchX) <= 260 && std::abs(drop.CentreX() - switchX) >= 50)
            {
                lo = lo == 0 ? drop.CentreX() : std::min(lo, drop.CentreX());
                hi = std::max(hi, drop.CentreX());
            }
        }
        if (lo == 0)
        {
            return false;
        }
        lo -= 22;
        hi += 50;
        for (const ParamiteAt& p : world.mParamites)
        {
            if (p.mPossessed || p.Hidden() || std::abs(p.mY - bot.Abe().mY) >= 40)
            {
                continue;
            }
            const bool runs = p.mMotion == 3 && p.mBrain == 2 && p.mSub == 7;
            const s32 at = runs ? p.mX + (p.mFacesLeft ? -1 : 1) * PlateAmbushRules::kRunnerStep * ahead : p.mX;
            if (at >= lo && at <= hi)
            {
                return true;
            }
        }
        return false;
    }

    s32 mBack;
    s32 mPast;
    s32 mOn;
    s32 mOff;
    s32 mPhase = 0;
    s32 mSteps = 0;
    s32 mWait = 0;
    s32 mAfter = 0;
    s32 mTries = 0;
    bool mReady = false;
    s32 mEdgeX = 0;
    s32 mRockX = 0;
    s32 mRunX = 0;
    s32 mTunnelX = 0;
    s32 mRollAt = 0;
    std::unique_ptr<GoToTask> mGo;
};

// AO: a Paramite led over a foot switch whose rock comes down behind him onto it (Domain's PlateLures). To the cell by it,
// turned to it until it has seen him and backed off (it follows only once it has), then away at a walk with no stop over the
// switch and on to the cell past it, and a wait for the rock.
class PlateLureTask final : public Task
{
public:
    PlateLureTask(u32 paramite, s32 from, s32 to)
        : mParamite(paramite)
        , mFrom(from)
        , mTo(to)
    {
    }
    std::string Name() const override
    {
        return "Lead Paramite#" + std::to_string(mParamite) + " over the foot switch";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override
    {
        const NavGraph& nav = bot.Nav();
        const AbeState& abe = bot.Abe();
        const NavNode& from = nav.Nodes()[mFrom];
        const NavNode& to = nav.Nodes()[mTo];
        if (++mSteps > 400)
        {
            return TaskStep::Failed("the Paramite was never led off");
        }
        const ParamiteAt* para = nullptr;
        for (const ParamiteAt& p : bot.GetWorld().mParamites)
        {
            para = p.mId == mParamite ? &p : para;
        }
        switch (mPhase)
        {
            case 0:
            {
                if (bot.AbeNode() != mFrom)
                {
                    if (!mGo)
                    {
                        const s32 at = mFrom;
                        mGo = std::make_unique<GoToTask>("to the Paramite", [at](s32 n)
                                                         { return n == at; });
                        mGo->SetTopGait(Gait::eWalk);
                    }
                    const TaskStep step = mGo->Next(bot, lastFailed);
                    if (step.mKind != TaskStep::Kind::eDone)
                    {
                        return step;
                    }
                }
                mPhase = 1;
                mWaits = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            case 1:
            {
                // (facing it for 30 frames: measured, it backed off from 515 to 365 in that time, and then came after him)
                const bool left = from.mX > to.mX;
                if (abe.mFacingLeft == left && abe.Settled())
                {
                    return TaskStep::Do(Prim::Face(!left));
                }
                if (mWaits == 0)
                {
                    bot.Log("by the Paramite at " + std::to_string(para ? para->mX : 0) + ": led away over the foot switch to " + std::to_string(to.mX));
                }
                if (++mWaits < 15)
                {
                    return TaskStep::Do(Prim::Wait(2));
                }
                mPhase = 2;
                return TaskStep::Do(Prim::Face(left));
            }
            case 2:
                mPhase = 3;
                mWaits = 0;
                return TaskStep::Do(Prim::MoveTo(to.mX, Gait::eWalk));
            default:
                // (until the rock is down)
                if (++mWaits > 30 || !para)
                {
                    return TaskStep::Done();
                }
                return TaskStep::Do(Prim::Wait(2));
        }
    }

private:
    u32 mParamite;
    s32 mFrom;
    s32 mTo;
    s32 mPhase = 0;
    s32 mSteps = 0;
    s32 mWaits = 0;
    std::unique_ptr<GoToTask> mGo;
};

// AO: held at a run the one way until he is on the floor of the cell at (x, y) and that far, whatever comes between (a
// screen's edge, a drop): Domain's RunPasts
class RunThroughTask final : public Task
{
public:
    // stopAtIt: the run is let go of in time to be walking at x (a door gone into), Domain::EasesRunForDoor
    RunThroughTask(bool left, s32 x, s32 y, bool stopAtIt = false)
        : mLeft(left)
        , mX(x)
        , mY(y)
        , mStopAtIt(stopAtIt)
    {
    }
    std::string Name() const override
    {
        return std::string("at a run to the ") + (mLeft ? "left" : "right") + " to " + std::to_string(mX) + "," + std::to_string(mY);
    }
    TaskStep Next(Bot& bot, const std::string& /*lastFailed*/) override
    {
        const AbeState& abe = bot.Abe();
        if (!mThere && abe.mOnGround && std::abs(abe.mY - mY) <= 20 && (mLeft ? abe.mX <= mX + 12 : abe.mX >= mX - 12))
        {
            mThere = true;
        }
        if (mThere)
        {
            return abe.Settled() ? TaskStep::Done() : TaskStep::Do(Prim::Wait(1));
        }
        if ((mFrames += 2) > 400)
        {
            return TaskStep::Failed("never got there at a run");
        }
        // (a run only slides to a stop on its two frames of a step, so far on: let go of it early enough, the direction held)
        const bool ease = mStopAtIt && Domain::EasesRunForDoor(mLeft ? abe.mX - mX : mX - abe.mX);
        return TaskStep::Do(Prim::Wait(2, static_cast<u32>(mLeft ? Btn::eLeft : Btn::eRight) | (ease ? 0u : static_cast<u32>(Btn::eRun))));
    }

private:
    bool mLeft;
    s32 mX;
    s32 mY;
    bool mStopAtIt;
    bool mThere = false;
    s32 mFrames = 0;
};

std::unique_ptr<Task> Bot::ZoneTask(const Goap::Action& action, const DomainStep& step)
{
    // (AO: the Slig the zone lets out, onto a floor under him, taken over as it comes and walked to the Sligs to shoot:
    // Domain's SpawnedSligTakeOvers)
    // (or, mEntity, the chaser it lets out onto his floor, taken over as it comes and burst: Domain's ChaserBurst)
    for (const Entity& spawner : !mIsAe && (step.mTarget != 0 || step.mEntity != 0) ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (spawner.mKind == EntityKind::eSlig && spawner.mSwitch == static_cast<s32>(step.mOther) && !spawner.mLive && !spawner.mGone &&
            (step.mEntity == 0 || spawner.mId == step.mEntity))
        {
            Log("the zone of switch " + std::to_string(step.mOther) + " makes Slig#" + std::to_string(spawner.mId) + ": chanting at it as soon as it is out");
            std::unique_ptr<ClearSligTask> take = ClearSligTask::Ambush();
            take->Taking(spawner.mId);
            if (step.mTarget != 0)
            {
                take->ShootFirst(step.mTarget);
            }
            for (const u32 next : step.mTargetsAfter)
            {
                take->ShootNext(next);
            }
            // (a chaser: chanted at from the cell of its screen it can't come back to, gone to at once, Domain's ChaserBurst)
            if (step.mLure > 0 && mKnow)
            {
                const s32 chant = step.mLure - 1;
                Log("it comes onto his floor: chanted at from " + std::to_string(mKnow->mNav.Nodes()[chant].mX) + "," + std::to_string(mKnow->mNav.Nodes()[chant].mY) +
                    ", where it can't come back to");
                auto go = std::make_unique<GoToTask>(action.mName, [chant](s32 n) { return n == chant; });
                go->SetChased(true);
                auto then = std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(take));
                return std::make_unique<SequenceTask>(action.mName, std::make_unique<SwitchZoneTask>(static_cast<s32>(step.mOther), step.mEdge), std::move(then));
            }
            return std::make_unique<SequenceTask>(action.mName, std::make_unique<SwitchZoneTask>(static_cast<s32>(step.mOther), step.mEdge), std::move(take));
        }
    }
    return std::make_unique<SwitchZoneTask>(static_cast<s32>(step.mOther), step.mEdge);
}

std::unique_ptr<Task> Bot::MakeTask(const Domain& domain, const Goap::Action& action)
{
    std::unique_ptr<Task> task = MakeStepTask(domain, action);
    // (AO, saving them: a take-over with floors swapped with the Slig first, Domain::SwapSpotOf)
    const DomainStep& step = domain.mSteps[action.mTag];
    if (task && step.mKind == StepKind::eBurstSlig && step.mSwap != 0)
    {
        // (its way to the run's start past Sligs whose beats go from screen to screen, as the take-over's own way to its
        // cell, below: BeatWayTask)
        const s32 start = SwapFloorsTask::StartOf(mKnow->mNav, step.mSwap - 1);
        std::unique_ptr<Task> way;
        if (!mIsAe && BeatWayTask::Wanted(*this, start))
        {
            way = std::make_unique<BeatWayTask>(action.mName, start);
        }
        return std::make_unique<SequenceTask>(action.mName, std::make_unique<SwapFloorsTask>(step.mEntity, step.mSwap - 1, std::move(way)), std::move(task));
    }
    return task;
}

std::unique_ptr<Task> Bot::MakeStepTask(const Domain& domain, const Goap::Action& action)
{
    const DomainStep& step = domain.mSteps[action.mTag];
    switch (step.mKind)
    {
        case StepKind::eCross:
        {
            // (or the cell past the Scrab's reach that a crossing onto its floor makes for)
            s32 to = step.mOther != 0 ? static_cast<s32>(step.mOther) - 1 : mKnow->mNav.Edges()[step.mEdge].mTo;
            // AE, saving them, in the Brewery: a fall down onto a floor an awake Slig walks on that screen, from where there is
            // a hoist down onto that floor too, is gone by the hoist: hung, the drop is timed to its back and he steps into the
            // shadow beside (GoToTask::HoistDownStep). Zulag 9's sixth level, "lower yourself over the edge when the Slig is
            // facing right, drop and immediately sneak one step forward to the shadow": walked off at 512,1660 to 487 by the
            // fall, the walk's first step was heard (Abe's Motion_6_WalkBegin) and it turned and shot him as he landed,
            // s22/brew/z9u.
            if (step.mOther == 0 && mIsAe && SavesMudokons() && mWorld.mBrewery && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eFall)
            {
                const NavGraph& nav = mKnow->mNav;
                const NavNode& from = nav.Nodes()[nav.Edges()[step.mEdge].mFrom];
                const NavNode& onto = nav.Nodes()[to];
                bool walked = false;
                for (const SligAt& s : mWorld.mSligs)
                {
                    walked = walked || (!s.mAsleep && !s.mPossessed && s.mHalf == onto.mHalf && std::abs(s.mY - onto.mY) <= 30 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(onto.mX, onto.mY - 5));
                }
                for (s32 k = 0; walked && k < from.mEdgeCount; k++)
                {
                    const NavEdge& h = nav.Edges()[from.mFirstEdge + k];
                    if (h.mKind == EdgeKind::eHoistDown && nav.Nodes()[h.mTo].mLine == onto.mLine && std::abs(nav.Nodes()[h.mTo].mX - onto.mX) <= 2 * NavGraph::GridStep(onto.mHalf))
                    {
                        Log("a Slig walks the floor under " + std::to_string(from.mX) + "," + std::to_string(from.mY) + ": down by the hoist to " + std::to_string(nav.Nodes()[h.mTo].mX) + ", not the fall");
                        // (and done there, or in the shadow beside it that he steps into: not back out of it to where the fall
                        // lands)
                        std::vector<bool> goal(nav.Nodes().size(), false);
                        const NavNode& land = nav.Nodes()[h.mTo];
                        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                        {
                            const NavNode& c = nav.Nodes()[n];
                            goal[n] = static_cast<s32>(n) == h.mTo || ((c.mHidden || c.mHiddenStill) && c.mLine == land.mLine && std::abs(c.mX - land.mX) <= 2 * NavGraph::GridStep(land.mHalf));
                        }
                        // (timed by HoistDownStep, to its back at the near end of its beat: not also held up until it no longer
                        // faces the landing, which is that same moment gone by. Waited for so, he went down 4,000 frames on at
                        // whatever moment the waits ran out, z9_54.)
                        auto go = std::make_unique<GoToTask>(action.mName, [goal](s32 n)
                                                             { return n >= 0 && n < static_cast<s32>(goal.size()) && goal[n]; });
                        go->SetDropTimed();
                        return go;
                    }
                }
            }
            // AE, a run that saves Mudokons: into a bird portal on the floors of a Scrab that strikes at once, by the wells
            // that loop there (ScrabPortalTask, the Mudanchee vault's path 2, Secret 15), or on a loose Scrab's floor, from a
            // ledge over it: down behind the Scrab as it walks off and a running jump in (ScrabPortalDashTask, the Mudanchee
            // hub's Secret 13). Either way a secret: no saves in it, given up after a few deaths (mSecretPortal).
            if (step.mOther == 0 && mIsAe && SavesMudokons() && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::ePortal)
            {
                ScrabPortalTask::Dash wells;
                std::string why;
                if (!ScrabPortalTask::Find(*this, step.mEdge, wells, why))
                {
                    Log("not by the wells into the bird portal: " + why);
                }
                else
                {
                    Log("the bird portal at " + std::to_string(mKnow->mNav.Nodes()[mKnow->mNav.Edges()[step.mEdge].mFrom].mX) + " is on the floors of Scrab #" + std::to_string(wells.mScrab) + ": by the wells");
                    // (the Mudokons only had through it: the ones on its far screen's column, from its screen down, but
                    // not on his: the Mudanchee vault's path 2, cameras 6 and 7. By the nav they were got to neither
                    // way: their gates are shut.)
                    if (mSecretPortal < 0 && IntoSecret(step.mEdge, true))
                    {
                        mSecretByWells = true;
                        mSecretDoorSave = mCheckpoints.empty() || mCheckpoints.back().mPathKey != mSecretPath;
                        mSecretDoorX = mAbe.mX;
                        mSecretDoorY = mAbe.mY;
                        mSecretDoorFrame = mAbe.mFrame;
                    }
                    return std::make_unique<ScrabPortalTask>(wells);
                }
                ScrabPortalDashTask::Dash dash;
                if (ScrabPortalDashTask::Find(*this, step.mEdge, dash))
                {
                    if (mSecretPortal < 0)
                    {
                        IntoSecret(step.mEdge, true);
                    }
                    return std::make_unique<ScrabPortalDashTask>(action.mName, dash);
                }
            }
            // AO: up into the zone that drops web Paramites onto the ledge: hung from it until they have run off past him
            if (step.mOther == 0 && Domain::ParamiteWebHoist(mKnow->mNav, mWorld, mKnow->mNav.Edges()[step.mEdge]))
            {
                return std::make_unique<SequenceTask>(action.mName, std::make_unique<ScrabLureTask>(to, true), std::make_unique<GoToTask>(action.mName, [to](s32 node)
                                                                                                                                         { return node == to; }));
            }
            // In a hurry (a bone's worth of time among Slogs, a door that shuts): the crossings that follow this one
            // in the plan are gone through in one, to the far end of the last. Stopped at each he walks: a run
            // wants a few cells to get going. (Terminal 4's cage: the gate by the lever is two crossings a cell
            // apart, then the hoist; walked, the Slogs had him under it.)
            // (at a run from Slogs the same)
            // (and so are the ones that follow a crossing that ends where there is no stopping: on a trap door an
            // angry Mudokon's lever opens again and again, or by an electric wall it turns on. Zulag 6's top floor:
            // through the wall at 900, over the doors of 925..1026 and down through them, stopped at 912 between
            // wall and doors, he was got as the wall came on.)
            // (running jumps the same way one after another, with a mine the way sets going after him: in one go, at a run
            // through all of them with no stop, GoToTask::ChainJumps. Scrabania's path 7 on the beast: "keep running and
            // jump the gap and jump again over the second gap with the mines".)
            if (step.mOther == 0 && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eRunJump && (!mBombCycle.Sleepers().empty() || mBombCycle.Chasing()) && !mKeptPlan.empty() && mKeptPlan[0] == action.mName)
            {
                const NavGraph& nav = mKnow->mNav;
                const NavEdge& jump = nav.Edges()[step.mEdge];
                s32 last = jump.mTo;
                for (std::size_t i = 1; i < mKeptPlan.size(); i++)
                {
                    const DomainStep* next = nullptr;
                    for (const Goap::Action& other : domain.mActions)
                    {
                        if (other.mName == mKeptPlan[i])
                        {
                            next = &domain.mSteps[other.mTag];
                            break;
                        }
                    }
                    if (!next || next->mKind != StepKind::eCross || next->mOther != 0 || next->mEdge < 0 || nav.Edges()[next->mEdge].mKind != EdgeKind::eRunJump ||
                        nav.Edges()[next->mEdge].mLeft != jump.mLeft)
                    {
                        break;
                    }
                    last = nav.Edges()[next->mEdge].mTo;
                }
                if (last != jump.mTo)
                {
                    Log("running jumps one after another with a mine about to come after him: in one go, to " + std::to_string(nav.Nodes()[last].mX) + "," + std::to_string(nav.Nodes()[last].mY));
                    // (AO: or come down further on that way, at its height, within a screen: the run held over the last landing takes
                    // him on, and back to the end cell was back into the mine after him. Scrabania's path 7 on the beast: on past
                    // 3687 over the screen's edge to 4436, he turned back for 3687 and the mine of 98 had him at 4430.)
                    const bool on = !mIsAe;
                    const s32 lastX = nav.Nodes()[last].mX;
                    const s32 lastY = nav.Nodes()[last].mY;
                    const bool left = jump.mLeft;
                    const NavGraph* graph = &nav;
                    return std::make_unique<GoToTask>(action.mName, [last, on, lastX, lastY, left, graph](s32 node)
                                                      {
                                                          const NavNode& n = graph->Nodes()[node];
                                                          return node == last || (on && n.mRide == graph->Nodes()[last].mRide && std::abs(n.mY - lastY) <= 10 &&
                                                                                  (left ? lastX - n.mX : n.mX - lastX) > 0 && std::abs(n.mX - lastX) <= 1024);
                                                      });
                }
            }
            // (hops the same way along a floor one after another: in one go, held on through them, HopStep)
            if (step.mOther == 0 && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eHop && !mKeptPlan.empty() && mKeptPlan[0] == action.mName)
            {
                const NavGraph& nav = mKnow->mNav;
                const NavEdge& hop = nav.Edges()[step.mEdge];
                s32 last = hop.mTo;
                for (std::size_t i = 1; i < mKeptPlan.size(); i++)
                {
                    const DomainStep* next = nullptr;
                    for (const Goap::Action& other : domain.mActions)
                    {
                        if (other.mName == mKeptPlan[i])
                        {
                            next = &domain.mSteps[other.mTag];
                            break;
                        }
                    }
                    if (!next || next->mKind != StepKind::eCross || next->mOther != 0 || next->mEdge < 0)
                    {
                        break;
                    }
                    const NavEdge& e = nav.Edges()[next->mEdge];
                    if (e.mKind != EdgeKind::eHop || e.mLeft != hop.mLeft || e.mFrom != last || nav.Nodes()[e.mTo].mLine != nav.Nodes()[hop.mFrom].mLine)
                    {
                        break;
                    }
                    last = e.mTo;
                }
                if (last != hop.mTo)
                {
                    Log("hop after hop along the floor: in one go, to " + std::to_string(nav.Nodes()[last].mX) + "," + std::to_string(nav.Nodes()[last].mY));
                    return std::make_unique<GoToTask>(action.mName, [last](s32 node)
                                                      { return node == last; });
                }
            }
            const bool noStop = NoStopAt(to);
            // (and once chased in this path by what hunts him on its floor, a pack of Paramites: in one run, a stop at
            // each is where they get him. The second Mudomo vault: from the well at 1687,480 to the plate by the lock
            // at 1312, walked a cell at a time past the two Paramites there, twelve deaths.)
            const bool hunted = RecentlyChased();
            if ((TimedRunOn() || mWorld.mFleeing || noStop || hunted) && step.mOther == 0 && !mKeptPlan.empty() && mKeptPlan[0] == action.mName && (mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eWalk || mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eRoll))
            {
                std::size_t i = 1;
                for (; i < mKeptPlan.size() && mKeptPlan[i].rfind("Cross ", 0) == 0 && (TimedRunOn() || mWorld.mFleeing || hunted || NoStopAt(to)); i++)
                {
                    const DomainStep* next = nullptr;
                    for (const Goap::Action& other : domain.mActions)
                    {
                        if (other.mName == mKeptPlan[i])
                        {
                            next = &domain.mSteps[other.mTag];
                            break;
                        }
                    }
                    if (!next || next->mKind != StepKind::eCross || next->mOther != 0)
                    {
                        break;
                    }
                    to = mKnow->mNav.Edges()[next->mEdge].mTo;
                }
                // (and on to the cell a lever or ring is used from, where that is next and on along the same floor
                // the same way: one run, not two short walks. Zulag 7's first pen: from where the second bone was
                // thrown out through the gate to its ring, four cells and four, walked, and the Slog had eaten.)
                const s32 dir = mKnow->mNav.Edges()[step.mEdge].mLeft ? -1 : 1;
                // (hunted, on onto the plate that is stepped on next, where that is along the same floor the same way:
                // "stop on the first pressure plate beside the Ghost Lock to trap them outside")
                if (hunted && i < mKeptPlan.size() && mKeptPlan[i].rfind("Step on ", 0) == 0)
                {
                    for (const Goap::Action& other : domain.mActions)
                    {
                        const DomainStep& onIt = domain.mSteps[other.mTag];
                        if (other.mName != mKeptPlan[i] || onIt.mKind != StepKind::eStepOn || onIt.mEdge < 0)
                        {
                            continue;
                        }
                        const NavNode& end = mKnow->mNav.Nodes()[to];
                        const NavNode& plateAt = mKnow->mNav.Nodes()[onIt.mEdge];
                        std::vector<s32> way;
                        bool flat = plateAt.mHalf == end.mHalf && std::abs(plateAt.mY - end.mY) <= 10 && (plateAt.mX - end.mX) * dir > 0 && mKnow->mNav.FindPath(to, onIt.mEdge, EdgeCostFn(), way);
                        for (const s32 e : way)
                        {
                            flat = flat && mKnow->mNav.Edges()[e].mKind == EdgeKind::eWalk && mKnow->mNav.Edges()[e].mLeft == (dir < 0);
                        }
                        if (flat)
                        {
                            to = onIt.mEdge;
                        }
                        break;
                    }
                }
                if (BoneRunOn() && i < mKeptPlan.size() && mKeptPlan[i].rfind("Use ", 0) == 0)
                {
                    for (const Goap::Action& other : domain.mActions)
                    {
                        const DomainStep& use = domain.mSteps[other.mTag];
                        const Entity* thing = other.mName == mKeptPlan[i] && use.mKind == StepKind::eUse ? mWorld.Find(use.mEntity) : nullptr;
                        const s32 at = thing ? Domain::UseNode(mKnow->mNav, *thing, nullptr) : -1;
                        if (at < 0)
                        {
                            continue;
                        }
                        const NavNode& end = mKnow->mNav.Nodes()[to];
                        const NavNode& lever = mKnow->mNav.Nodes()[at];
                        std::vector<s32> way;
                        bool flat = lever.mHalf == end.mHalf && std::abs(lever.mY - end.mY) <= 10 && (lever.mX - end.mX) * dir > 0 && mKnow->mNav.FindPath(to, at, EdgeCostFn(), way);
                        for (const s32 e : way)
                        {
                            flat = flat && mKnow->mNav.Edges()[e].mKind == EdgeKind::eWalk && mKnow->mNav.Edges()[e].mLeft == (dir < 0);
                        }
                        if (flat)
                        {
                            to = at;
                        }
                        break;
                    }
                }
            }
            // (AO: past a cell in the gap at a screen's edge, PastScreenGap. Not through ScrabWaryTask and the rest, which go
            // for the cell itself.)
            if (step.mOther == 0)
            {
                to = PastScreenGap(to, true);
            }
            // (AE, saving them: one that ends under a drill at work: on past the drills, PastRunningDrills)
            if (step.mOther == 0 && to >= 0)
            {
                to = PastRunningDrills(to, mKnow->mNav.Nodes()[mKnow->mNav.Edges()[step.mEdge].mFrom].mX);
            }
            // (AO: more than one Scrab on the floor the way leads over: the one on his screen set on the next first,
            // ScrabFightTask)
            if (!mIsAe)
            {
                ScrabFightTask::Fight fight;
                s32& fights = mScrabFights[{mAbe.mLevel, mAbe.mPath}];
                if (fights < kScrabFights && ScrabFightTask::Find(*this, to, fight))
                {
                    fights++;
                    return std::make_unique<ScrabFightTask>(fight);
                }
            }
            std::string note;
            bool wary = ScrabWaryTask::Wanted(*this, to, 0, &note, step.mOther != 0);
            // (with Fleeches awake a Scrab's floor is not waited at, unless there is no other way at all)
            if (!wary && step.mOther == 0 && AbeNode() >= 0)
            {
                std::vector<s32> plain;
                if (!mKnow->mNav.FindPath(AbeNode(), to, EdgeCostFn(), plain))
                {
                    wary = ScrabWaryTask::Wanted(*this, to, 0, &note, true);
                }
            }
            if (!note.empty())
            {
                Log(note + (wary ? "" : ": not enough, so by the old way"));
            }
            // (AO: a Scrab on a ledge over the way that comes down after him: no waiting for a moment it is far off, a
            // run without a stop to where it can't get at him. The Scrabs' nest: "Run to the right. Keep running and jump
            // the gap in this room and the gap in the middle of the next and jump to the ledge on the right and climb up.")
            // (not where a stretch of a Scrab's floor on the way is timed: path 5's, after its Scrabs are lured down)
            ScrabWellLureTask::Lure lure;
            if (!mIsAe && ScrabWellLureTask::FindDash(*this, to, lure) && (!wary || lure.mJumper))
            {
                return std::make_unique<ScrabWellLureTask>(lure);
            }
            if (wary)
            {
                return std::make_unique<ScrabWaryTask>(action.mName, to, 0, 0);
            }
            // (AO: past a Scrab that sees him on the way, with a well behind him that throws him back past it: it is led
            // away to the well first, ScrabWellLureTask)
            // (AO: no way but over a Scrab's floor and none of the above for it: over it at a run. The Scrabs' nest, up
            // from its safe zone at 3612: "jump up to the elevator and ride it to the top. Run to the right as a Scrab moves
            // in from the shadows on the left".)
            if (!mIsAe && !wary && AbeNode() >= 0)
            {
                std::vector<s32> plain;
                std::vector<s32> past;
                if (!mKnow->mNav.FindPath(AbeNode(), to, EdgeCostFn(), plain) && mKnow->mNav.FindPath(AbeNode(), to, EdgeCostFn(true), past) && !ScrabWellLureTask::Find(*this, to, lure))
                {
                    Log("no way but over a Scrab's floor: at a run");
                    auto go = std::make_unique<GoToTask>(action.mName, GoToTask::CellGoal(mKnow->mNav, to, &domain.mRegions));
                    go->SetHurry(true);
                    go->SetPastScrabs(true);
                    return go;
                }
            }
            if (!mIsAe && ScrabWellLureTask::Find(*this, to, lure))
            {
                Log("a Scrab on the way at " + std::to_string(mKnow->mNav.Nodes()[lure.mEntry].mX) + ", a well behind at " + std::to_string(mKnow->mNav.Nodes()[mKnow->mNav.Edges()[lure.mWell].mFrom].mX) + " that throws him back past it: it is led away to that first");
                return std::make_unique<ScrabWellLureTask>(lure);
            }
            // (AO: a cell by a screen's edge gone to over that edge from the screen before: only a cell of its region on its own
            // screen will do. CellGoal takes the cell across the edge as good, which is the one he stands in then, so the
            // crossing was made at once, over and over, 8 times a frame. The Paramonian Temple's path 1, 1639 -> 2288.)
            if (!mIsAe && step.mOther == 0 && AbeNode() >= 0 && to >= 0 && to < static_cast<s32>(domain.mRegions.size()) && mKnow->mNav.AtScreenEdge(to))
            {
                const NavGraph& nav = mKnow->mNav;
                const s32 at = AbeNode();
                const s32 toCam = nav.CameraOf(nav.Nodes()[to].mX, nav.Nodes()[to].mY - 5);
                bool over = false;
                for (s32 k = nav.Nodes()[at].mFirstEdge; k < nav.Nodes()[at].mFirstEdge + nav.Nodes()[at].mEdgeCount; k++)
                {
                    over = over || (nav.Edges()[k].mKind == EdgeKind::eWalk && nav.Edges()[k].mTo == to);
                }
                if (over && nav.CameraOf(nav.Nodes()[at].mX, nav.Nodes()[at].mY - 5) != toCam)
                {
                    std::vector<bool> goal(nav.Nodes().size(), false);
                    for (std::size_t n = 0; n < nav.Nodes().size() && n < domain.mRegions.size(); n++)
                    {
                        goal[n] = domain.mRegions[n] == domain.mRegions[to] && nav.CameraOf(nav.Nodes()[n].mX, nav.Nodes()[n].mY - 5) == toCam;
                    }
                    return std::make_unique<GoToTask>(action.mName, [goal](s32 n)
                                                      { return n >= 0 && n < static_cast<s32>(goal.size()) && goal[n]; });
                }
            }
            // (AO: past Sligs whose beats go from screen to screen, once one of them has been run from: from shadow to shadow,
            // timed by their beats. The Rupture Farms return's hub, the walk 1264,316 -> 615,319 past the Slig of 1364.)
            // (AO: not where the cell he stands in already meets the goal though it is of another region than where the
            // crossing ends: done at once, and planned again, over and over in the same frame for good. The Stock Yards'
            // path 4, camera 6: "Cross hop 1314,215->615,218", stood at 1314 by the screen's edge, 33,000 frames. Any cell of
            // that region then.)
            std::function<bool(s32)> goal = GoToTask::CellGoal(mKnow->mNav, to, &domain.mRegions, AbeNode());
            const s32 here = AbeNode();
            if (!mIsAe && step.mOther == 0 && here >= 0 && to >= 0 && goal(here) && here < static_cast<s32>(domain.mRegions.size()) && to < static_cast<s32>(domain.mRegions.size()) &&
                domain.mRegions[here] != domain.mRegions[to])
            {
                Log("the cell he stands in is taken for the end of " + action.mName + ", but is of another region: to that region's cells");
                const std::vector<s32> regions = domain.mRegions;
                const s32 region = regions[to];
                goal = [regions, region](s32 n)
                {
                    return n >= 0 && n < static_cast<s32>(regions.size()) && regions[n] == region;
                };
            }
            // (AO: through a bird portal, any cell within two of where it is built to let him out on that floor: it lets him out 25 off the cell
            // the graph has, and the walk on to that cell was a walk toward whatever he came in beside. The Stock Yards' path 4, in at 340,1276
            // by the portal of 315 with the Slog of 279 about to wake: sneaked back to 315, bitten as he ran from there.)
            // (only with a danger at the landing, an awake or waking Slog on its floor within reach (DangerAtLanding): that is what the walk back
            // to the graph cell was bitten in. Otherwise the walk is made, and the next step starts from the cell the graph has: a doves round trip
            // planned from a cell 76 off a bird portal killed him on the Scrabanian Temple's path 1.)
            if (!mIsAe && step.mOther == 0 && step.mEdge >= 0 && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::ePortal && to >= 0 && DangerAtLanding(mKnow->mNav, mWorld.mSlogs, to))
            {
                const NavGraph* graph = &mKnow->mNav;
                const s32 destNode = to;
                const std::function<bool(s32)> inner = goal;
                goal = [inner, destNode, graph](s32 n) { return inner(n) || Bot::NearPortalLanding(*graph, destNode, n); };
            }
            bool landing = false;
            // (AO, saving them: through a bird portal, done where it lets him out where that is where the next crossing of the plan
            // starts, or with an awake Slig on the landing's screen: PortalLandingGoal)
            if (!mIsAe && SavesMudokons() && step.mOther == 0 && step.mEdge >= 0 && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::ePortal && !mKeptPlan.empty() &&
                mKeptPlan[0] == action.mName)
            {
                s32 nextEdge = -1;
                for (const Goap::Action& other : domain.mActions)
                {
                    const DomainStep& st = domain.mSteps[other.mTag];
                    if (mKeptPlan.size() >= 2 && other.mName == mKeptPlan[1] && st.mKind == StepKind::eCross && st.mOther == 0 && st.mEdge >= 0)
                    {
                        nextEdge = st.mEdge;
                        break;
                    }
                    // (or a take-over from a rim he is hung under, waited for there: the hop that hangs him there starts the crossing)
                    if (mKeptPlan.size() >= 2 && other.mName == mKeptPlan[1] && st.mKind == StepKind::eBurstSlig && st.mWindow && st.mEdge >= 0)
                    {
                        const NavGraph& nav = mKnow->mNav;
                        for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()) && nextEdge < 0; i++)
                        {
                            const NavEdge& e = nav.Edges()[i];
                            nextEdge = e.mTo == st.mEdge && e.mKind == EdgeKind::eHop && GoToTask::CatchesLedge(nav, e) ? i : -1;
                        }
                        break;
                    }
                }
                const NavGraph& pnav = mKnow->mNav;
                const NavNode& land = pnav.Nodes()[pnav.Edges()[step.mEdge].mTo];
                const s32 landCam = pnav.CameraOf(land.mX, land.mY - 5);
                bool watched = false;
                // (a Slig on his screen that looks at the landing: on the landing's own floor, or one of the background that shoots into the foreground,
                // which looks at any floor. One on a floor far under the ledge does not: the Scrabanian Temple's path 1, Slig#7000 on 318 under the
                // portal's landing on 213, the walk on from 1539 to the cell of 1589 was cut short by it, and with it the doves' round trip)
                for (const SligAt& s : mWorld.mSligs)
                {
                    watched = watched || (!s.mAsleep && !s.mPossessed && pnav.CameraOf(s.mX, s.mY - 5) == landCam && GoToTask::SligWatchesLanding(s.mZShoot, s.mY, land.mY, land.mHalf));
                }
                // (and one of the map's not seen yet, its screen not loaded: asleep or not by its TLV; not a spawner's, none there yet)
                for (const Entity& ent : mWorld.mEntities)
                {
                    watched = watched || (ent.mKind == EntityKind::eSlig && !ent.mGone && ent.mSwitch <= 1 && ent.mState != 1 && pnav.CameraOf(ent.CentreX(), ent.mY2 - 5) == landCam &&
                                          GoToTask::SligWatchesLanding(ent.mHalf && ent.mInputs[7] == 1, ent.mY2, land.mY, land.mHalf));
                }
                goal = GoToTask::PortalLandingGoal(pnav, step.mEdge, nextEdge, goal, watched);
                landing = true;
            }
            // (the way past the Sligs' beats ends where the crossing does: where the portal lets him out and the next crossing starts as well,
            // not back at the cell the portal is drawn to. The Stock Yards' path 1: out at 4436 and walked back to 4386, in line of Slig#8007,
            // shot six times, then left for the path's end.)
            // (AO, saving them: a hoist up that a greeting from its end follows: made as any crossing, and once he hangs at its start the greeting
            // takes over from there, GreetOffTask: it times the climb and the way down by the Sligs' beats, which no crossing's hold does)
            s32 errandHang = -1;
            std::unique_ptr<Task> greeting;
            mErrandHangNode = -1;
            mErrandAction.clear();
            mErrandHandedOver = false;
            if (!mIsAe && SavesMudokons() && step.mOther == 0 && step.mEdge >= 0 && mKeptPlan.size() >= 2 && mKeptPlan[0] == action.mName)
            {
                for (const Goap::Action& other : domain.mActions)
                {
                    if (other.mName == mKeptPlan[1])
                    {
                        const DomainStep& next = domain.mSteps[other.mTag];
                        errandHang = ErrandHangOf(mKnow->mNav, step.mEdge, &next);
                        if (errandHang >= 0)
                        {
                            greeting = std::make_unique<GreetOffTask>(next.mEntity, next.mEdge, next.mOther != 0 ? 1 : -1);
                            mErrandHangNode = errandHang;
                            mErrandAction = other.mName;
                        }
                        break;
                    }
                }
            }
            if (!mIsAe && step.mOther == 0 && BeatWayTask::Wanted(*this, to))
            {
                auto way = std::make_unique<BeatWayTask>(action.mName, to, std::move(greeting));
                if (landing)
                {
                    way->AlsoDoneWhere(goal);
                }
                way->ErrandHang(errandHang);
                return way;
            }
            auto go = std::make_unique<GoToTask>(action.mName, goal);
            if (errandHang >= 0)
            {
                go->ErrandHang(errandHang);
                return std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(greeting));
            }
            return go;
        }
        case StepKind::eUse:
        {
            const u32 entity = step.mEntity;
            const s32 value = action.mEffects[0].mValue;
            std::string note;
            const bool wary = ScrabWaryTask::Wanted(*this, -1, entity, &note);
            if (!note.empty())
            {
                Log(note + (wary ? "" : ": not enough, so by the old way"));
            }
            // (AO: more than one Scrab on the floor the way to it leads over: ScrabFightTask, as for a crossing)
            if (!mIsAe && mKnow)
            {
                const Entity* thing = mWorld.Find(entity);
                const s32 at = thing ? Domain::UseNode(mKnow->mNav, *thing, nullptr) : -1;
                ScrabFightTask::Fight fight;
                s32& fights = mScrabFights[{mAbe.mLevel, mAbe.mPath}];
                if (at >= 0 && fights < kScrabFights && ScrabFightTask::Find(*this, at, fight))
                {
                    fights++;
                    return std::make_unique<ScrabFightTask>(fight);
                }
            }
            // (AO: on the way to it past a Scrab that strikes at once, or one on a ledge over the way: a dash first,
            // ScrabWellLureTask, to where it can't get at him, and thought again from there. The nest's lever of 121.)
            {
                const Entity* thing = mWorld.Find(entity);
                const s32 at = thing && mKnow ? Domain::UseNode(mKnow->mNav, *thing, nullptr) : -1;
                ScrabWellLureTask::Lure lure;
                // (only from one that jumps gaps after him or strikes at once: one that waits is timed or lured off its
                // ledge, the Scrabanian Temple's path 7)
                if (!mIsAe && at >= 0 && ScrabWellLureTask::FindDash(*this, at, lure) && (lure.mJumper || (lure.mFast && !wary)))
                {
                    return std::make_unique<ScrabWellLureTask>(lure);
                }
            }
            if (wary)
            {
                return std::make_unique<ScrabWaryTask>(action.mName, -1, entity, value);
            }
            // (a lever used from the trap door on its right: Domain)
            const bool right = step.mOther == 1;
            // (AO: a lever that has a spawner on its screen make a Slig: pulled, and the Slig chanted at straight away, as it
            // comes. Zulag 3's path 7, the lever of 74 and the Slig the lift brings down to it: "OOPS! A Slig is on that
            // elevator! ... chant and possess the Slig". Left to come, it shot him by the lever.)
            const Entity* thing = mWorld.Find(entity);
            for (const Entity& spawner : !mIsAe && mKnow && thing && thing->mKind == EntityKind::eLever && value == 1 && thing->mSwitch > 1 ? mWorld.mEntities : NoneOf<Entity>())
            {
                if (spawner.mKind == EntityKind::eSlig && spawner.mSwitch == thing->mSwitch && !spawner.mLive && !spawner.mGone && spawner.mHalf == thing->mHalf &&
                    mKnow->mNav.CameraOf(spawner.CentreX(), spawner.mY2 - 5) == mKnow->mNav.CameraOf(thing->CentreX(), thing->mY2 - 5))
                {
                    Log("Lever#" + std::to_string(entity) + " makes Slig#" + std::to_string(spawner.mId) + " on its screen: chanting at it as soon as it is pulled");
                    std::unique_ptr<ClearSligTask> take = ClearSligTask::Ambush();
                    take->Taking(spawner.mId);
                    take->ShootFirst(step.mTarget);
                    for (const u32 next : step.mTargetsAfter)
                    {
                        take->ShootNext(next);
                    }
                    auto use = std::make_unique<UseTask>(entity, value);
                    use->NoLiftWait();
                    // (one that comes down onto a floor and walks it off the screen: from the lever's side towards a ledge of the screen
                    // it walks onto, run to at once, and chanted at from there as it comes by under him (Domain::SpawnWalkOffCell).
                    // The Rupture Farms return's path 7, "Run back to the right and jump to the ledge where you can chant".)
                    s32 offSide = 0;
                    const s32 ledge = Domain::SpawnWalkOffCell(mKnow->mNav, mWorld, *thing, spawner, &offSide);
                    if (ledge >= 0)
                    {
                        Log("it walks off its screen: pulled from the side towards the ledge of " + std::to_string(mKnow->mNav.Nodes()[ledge].mX) + "," +
                            std::to_string(mKnow->mNav.Nodes()[ledge].mY) + ", and chanted at from there as it comes");
                        use->FixSide(offSide);
                        take->ComesTo(true);
                        mWalkOffAction = action.mName;
                        auto go = std::make_unique<GoToTask>(action.mName, [ledge](s32 n) { return n == ledge; });
                        // (at once and at a run, as chased: over the gap of the lift it comes down on, not onto it. Waited for and
                        // walked onto, the lift brought it down facing him and he was shot at 365, a1.)
                        go->SetChased(true);
                        const NavGraph* nav = &mKnow->mNav;
                        go->SetRefuse([nav](s32 n) { return nav->Nodes()[n].mLiftStop >= 0; });
                        auto then = std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(take));
                        return std::make_unique<SequenceTask>(action.mName, std::move(use), std::move(then));
                    }
                    // (one that comes down onto him shooting the way it faces, a chasing one's start: from behind it, a cell
                    // along, Domain's SpawnedSligTakeOvers)
                    s32 side = 0;
                    s32 aside = -1;
                    if (Domain::SpawnLandsOn(mKnow->mNav, *thing, spawner, &side, &aside) >= 0)
                    {
                        Log("it comes down onto him: pulled from the side it lands on, then a cell along to " + std::to_string(mKnow->mNav.Nodes()[aside].mX) + " from under it");
                        use->FixSide(side);
                        auto then = std::make_unique<SequenceTask>(action.mName, std::make_unique<StepAsideTask>(mKnow->mNav.Nodes()[aside].mX), std::move(take));
                        return std::make_unique<SequenceTask>(action.mName, std::move(use), std::move(then));
                    }
                    return std::make_unique<SequenceTask>(action.mName, std::move(use), std::move(take));
                }
            }
            return std::make_unique<ClearSligTask>(entity, [entity, value, right]() -> std::unique_ptr<Task>
                                                   {
                                                       auto use = std::make_unique<UseTask>(entity, value);
                                                       if (right)
                                                       {
                                                           use->FixSide(1);
                                                       }
                                                       return use;
                                                   });
        }
        case StepKind::eRescue:
        {
            const u32 entity = step.mEntity;
            const u32 other = step.mOther;
            // (AE: chanted for from a cell of the portal's screen, on a floor he can't get to: Domain's MudokonThing)
            if (step.mEdge >= 0)
            {
                auto rescue = std::make_unique<RescueTask>(entity, other);
                rescue->ChantFrom(step.mEdge);
                return rescue;
            }
            // (AE, saving them: one of a secret's, on the portal's floor with nothing between it and the portal: chanted for
            // from the cell the portal is used from, and it goes by itself (Mudokon::FindBirdPortal: one on the portal's
            // floor within 368, waiting, following or scrubbing). The Mudanchee hub's Secret 13: led to 812,1240 to wait while the drills
            // ran, and the drills stopped by Lever#9005: "roll down to the floor and chant to save your friends".)
            if (const s32 from = SecretChantFrom(entity, other); from >= 0)
            {
                Log("Mudokon#" + std::to_string(entity) + " waits on the portal's floor with a clear way to it: chanted for from " + std::to_string(mKnow->mNav.Nodes()[from].mX) + "," +
                    std::to_string(mKnow->mNav.Nodes()[from].mY));
                auto rescue = std::make_unique<RescueTask>(entity, other);
                rescue->ChantFrom(from);
                return rescue;
            }
            return std::make_unique<ClearSligTask>(entity, [entity, other]() -> std::unique_ptr<Task>
                                                   { return std::make_unique<RescueTask>(entity, other); });
        }
        case StepKind::eSend:
            return std::make_unique<SendToWheelTask>(step.mEntity, step.mOther);
        case StepKind::eMudLever:
            return std::make_unique<MudLeverTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eBells:
        {
            // (to where they are rung from over a Scrab's floor timed against the Scrab, as a crossing is: the
            // Scrabanian Temple's door 8, the bells of 4001 past the floor at 797 the Scrab the lift took down is on)
            const s32 at = step.mEdge;
            std::string note;
            const bool wary = at >= 0 && ScrabWaryTask::Wanted(*this, at, 0, &note);
            if (!note.empty())
            {
                Log(note + (wary ? "" : ": not enough, so by the old way"));
            }
            if (wary)
            {
                return std::make_unique<SequenceTask>(action.mName, std::make_unique<ScrabWaryTask>(action.mName, at, 0, 0), std::make_unique<BellsTask>(step.mEntity, step.mEdge));
            }
            return std::make_unique<BellsTask>(step.mEntity, step.mEdge);
        }
        case StepKind::ePassword:
            return std::make_unique<PasswordTask>(step.mEntity, step.mEdge);
        case StepKind::eGreetOff:
            return std::make_unique<GreetOffTask>(step.mEntity, step.mEdge, step.mOther != 0 ? 1 : -1);
        case StepKind::eSlogMine:
            return std::make_unique<SlogMineTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eSlogPortalDash:
            return std::make_unique<SlogPortalDashTask>(action.mName, step.mEntity, step.mEdge, static_cast<s32>(step.mOther), static_cast<s32>(step.mTarget) - 1, step.mRunIn - 1, step.mRunFrom - 1);
        case StepKind::eTrapGrenade:
        {
            const s32 at = step.mEdge;
            const NavFeature& trap = mKnow->mNav.Input().mFeatures[static_cast<std::size_t>(step.mTarget / 16)];
            return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [at](s32 n)
                                                                                           { return n == at; }),
                                                  std::make_unique<TrapGrenadeTask>(step.mEntity, step.mOther, static_cast<s32>(step.mTarget % 16), trap.mX1, trap.mX2));
        }
        case StepKind::eLureSlig:
        {
            const s32 at = step.mEdge;
            auto lureTask = std::make_unique<LureSligTask>(step.mEntity, step.mOther == 1, static_cast<s32>(step.mTarget) - 1);
            lureTask->SetSmashLever(step.mLever2 > 0 ? step.mLever2 - 1 : 0);
            // (AO, saving them: where that cell is the end of a walk joining two screens, a cell beside it does:
            // LureSligTask::BesideAJoinsEnd)
            const NavGraph& lureNav = mKnow->mNav;
            s32 joinFromX = -1;
            if (!mIsAe && SavesMudokons() && at >= 0 && at < static_cast<s32>(lureNav.Nodes().size()))
            {
                const NavNode& seen = lureNav.Nodes()[at];
                for (s32 k = 0; k < seen.mEdgeCount && joinFromX < 0; k++)
                {
                    const NavEdge& out = lureNav.Edges()[seen.mFirstEdge + k];
                    if (out.mKind == EdgeKind::eWalk && std::abs(lureNav.Nodes()[out.mTo].mX - seen.mX) > 100)
                    {
                        joinFromX = lureNav.Nodes()[out.mTo].mX;
                    }
                }
            }
            // (AO, saving them: first the Mudokons under the thing and the ones in tow, to the lever's cell: ClearTheDropTask)
            std::unique_ptr<Task> clearDrop = step.mLever2 > 0 ? std::make_unique<ClearTheDropTask>(step.mLever2 - 1, static_cast<s32>(step.mTarget) - 1) : nullptr;
            if (clearDrop)
            {
                std::unique_ptr<Task> go = std::make_unique<GoToTask>(action.mName, [at, &lureNav, joinFromX](s32 n)
                                                                      {
                                                                          const NavNode& node = lureNav.Nodes()[n];
                                                                          const NavNode& seen = lureNav.Nodes()[at];
                                                                          return n == at || (joinFromX >= 0 && !node.mHazard && lureNav.CameraOf(node.mX, node.mY - 5) == lureNav.CameraOf(seen.mX, seen.mY - 5) &&
                                                                                             LureSligTask::BesideAJoinsEnd(seen.mX, seen.mY, joinFromX, node.mX, node.mY));
                                                                      });
                return std::make_unique<SequenceTask>(action.mName, std::move(clearDrop), std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(lureTask)));
            }
            if (joinFromX >= 0)
            {
                const s32 atX = lureNav.Nodes()[at].mX;
                const s32 atY = lureNav.Nodes()[at].mY;
                const s32 atCam = lureNav.CameraOf(atX, atY - 5);
                return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [at, atX, atY, atCam, joinFromX, &lureNav](s32 n)
                                                                                               {
                                                                                                   const NavNode& node = lureNav.Nodes()[n];
                                                                                                   return n == at || (!node.mHazard && lureNav.CameraOf(node.mX, node.mY - 5) == atCam && LureSligTask::BesideAJoinsEnd(atX, atY, joinFromX, node.mX, node.mY));
                                                                                               }),
                                                      std::move(lureTask));
            }
            return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [at](s32 n)
                                                                                           { return n == at; }),
                                                  std::move(lureTask));
        }
        case StepKind::eBurstSlig:
        {
            // (to the cell, then the chant there: ClearSligTask's ambush takes over the Slig of the screen,
            // shoots what else is on its floor and bursts it)
            const s32 at = step.mEdge;
            std::unique_ptr<ClearSligTask> take = ClearSligTask::Ambush();
            // (with a lever for it to pull first: Domain's take-over with a lever)
            take->PullFirst(step.mOther);
            take->PullNext(step.mLever2);
            take->ShootFirst(step.mTarget);
            // (and on to the ones after it, of other floors of its screen: whichever of a pair the chant takes is his, Domain's PairShootsOn)
            for (const u32 next : step.mTargetsAfter)
            {
                take->ShootNext(next);
            }
            Log("burst step: shoot first " + std::to_string(step.mTarget) + ", then " + std::to_string(step.mTargetsAfter.size()) + " more, pair " + std::to_string(step.mPair));
            take->SetSlog(step.mSetSlog);
            take->LockFirst(step.mLockFirst);
            take->WalkOnto(step.mOnto);
            take->Taking(step.mEntity);
            take->OwnFloor(step.mOwnFloor);
            take->AllOfFloor(step.mAllOfFloor);
            take->DropSligs(step.mDropSligs, step.mDropSligs ? step.mGroup : std::vector<u32>{});
            take->WalkInto(step.mZone, step.mKennels);
            std::unique_ptr<Task> go = std::make_unique<GoToTask>(action.mName, [at](s32 n)
                                                                  { return n == at; });
            // (AO: past Sligs whose beats go from screen to screen on the way to the cell, once one of them has been run from:
            // timed by their beats as a crossing's way is, BeatWayTask, given up on when they never leave a way. The Stock Yards'
            // path 2, Slig#8009 taken over from 5635,694 past Slig#9003's beat on the floor of 213: he stood at 5410 for 1700
            // frames and was shot, 39 deaths; the crossing there gives up after a beat cycle and takes over Slig#9003 instead.)
            if (!mIsAe && BeatWayTask::Wanted(*this, at))
            {
                go = std::make_unique<BeatWayTask>(action.mName, at);
            }
            // (AO, from a rim he hangs under: hung there for the window, GoToTask::SetWindow)
            if (!mIsAe && step.mWindow && at >= 0)
            {
                auto hung = std::make_unique<GoToTask>(action.mName, [at](s32 n)
                                                       { return n == at; });
                hung->SetWindow(step.mEntity, Domain::ChantLevelSligs(mKnow->mNav, mWorld, domain, at, step.mEntity, 0));
                go = std::move(hung);
            }
            // (AO: one asleep on another screen, taken over from a screen its beat comes onto: woken first, from the
            // nearest cell of its own screen and floor, walked to and back. Zulag 3's first path: "when you see the
            // sleeping Slig in the next room, turn and run to the right and jump to the ledge. Everyone is awake")
            const Entity* slig = mWorld.Find(step.mEntity);
            const NavGraph& nav = mKnow->mNav;
            std::unique_ptr<Task> hello;
            if (!nav.Input().mIsAe && slig && slig->mState == 1 && at >= 0 && SligAsleepNow(mWorld, step.mEntity))
            {
                const s32 sx = slig->mLive ? slig->mLiveX : slig->CentreX();
                const s32 sy = slig->mLive ? slig->mLiveY : slig->mY2;
                const s32 cam = nav.CameraOf(sx, sy - 5);
                const NavNode& from = nav.Nodes()[at];
                // (from as far off it on the take-over's side as still wakes it, then at a run to the cell: the run's noise
                // wakes it, and he is off its screen and up on the ledge before it gets a shot. A word from the nearest cell
                // of its screen, 217 off, did nothing; walked back for it again, he came onto its screen as it woke there and
                // was shot at 653, twelve times over. Measured by hand (rfr/h13c.txt): sneaked to 515 by the Slig of 378 (wake
                // range 6 cells, 150), then at a run to the ledge of 1514,694: it woke, came after him and was his from there.)
                s32 range = 6 * NavGraph::GridStep(slig->mHalf);
                for (const SligAt& seen : mWorld.mSligs)
                {
                    range = seen.mAsleep && seen.mWake > 0 && std::abs(seen.mX - sx) <= 30 && std::abs(seen.mY - sy) <= 30 ? seen.mWake : range;
                }
                const s32 side = from.mX < sx ? -1 : 1;
                s32 wake = -1;
                for (std::size_t n = 0; cam != nav.CameraOf(from.mX, from.mY - 5) && n < nav.Nodes().size(); n++)
                {
                    const NavNode& c = nav.Nodes()[n];
                    const s32 off = (c.mX - sx) * side;
                    if (!c.mRide && !c.mHazard && c.mHalf == slig->mHalf && std::abs(c.mY - sy) <= 30 && nav.CameraOf(c.mX, c.mY - 5) == cam && off > 0 && off <= range - 10 &&
                        (wake < 0 || off > (nav.Nodes()[wake].mX - sx) * side))
                    {
                        wake = static_cast<s32>(n);
                    }
                }
                if (wake >= 0)
                {
                    Log("waking the Slig asleep at " + std::to_string(sx) + " with a run from " + std::to_string(nav.Nodes()[wake].mX) + "," + std::to_string(nav.Nodes()[wake].mY) + " first");
                    std::unique_ptr<GoToTask> run = std::make_unique<GoToTask>(action.mName, [at](s32 n)
                                                                               { return n == at; });
                    run->SetChased(true);
                    // (and in a hurry: a run all the way, whatever sleeps on the way. Chased alone, he sneaked it for the
                    // Slog asleep at 1555 by the ledge, the Slig slept on, and he stood on the ledge and went back for ever.)
                    run->SetHurry(true);
                    go = std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [wake](s32 n)
                                                                                                 { return n == wake; }),
                                                        std::move(run));
                }
            }
            // (AO, a pair: the first taken over is shot by the other, however that goes, and the other taken over next)
            if (step.mPair != 0)
            {
                std::unique_ptr<ClearSligTask> second = ClearSligTask::Ambush();
                second->Taking(step.mPair - 1);
                // (the Slog set on another, Domain's take-over with a Slog to set: by whichever of them is his and lives. Measured
                // on Zulag 3's path 9, the Sligs of 365 and 415: one shot the other as the chant began, and the one left was the
                // first task's, burst at once with the lock still shut. The second has nothing left to take then.)
                if (step.mSetSlog != 0)
                {
                    second->ShootFirst(step.mTarget);
                    second->SetSlog(step.mSetSlog);
                    second->LockFirst(step.mLockFirst);
                    return std::make_unique<SequenceTask>(action.mName, std::move(go),
                                                          std::make_unique<SequenceTask>(action.mName, std::make_unique<AnywayTask>(std::move(take)), std::make_unique<AnywayTask>(std::move(second))));
                }
                // (AO, saving them: walked on to shoot a Slig of another screen, Domain's PairShootsOn: by whichever of them is his
                // and lives, as with the Slog. Measured on the Rupture Farms return's path 16, the Sligs of 2414 and 2438: the
                // chant took #2001, which shot #2000 where it stood; the second had nothing left to take.)
                if (step.mTarget != 0)
                {
                    second->ShootFirst(step.mTarget);
                    for (const u32 next : step.mTargetsAfter)
                    {
                        second->ShootNext(next);
                    }
                    second->AllOfFloor(step.mAllOfFloor);
                    return std::make_unique<SequenceTask>(action.mName, std::move(go),
                                                          std::make_unique<SequenceTask>(action.mName, std::make_unique<AnywayTask>(std::move(take)), std::make_unique<AnywayTask>(std::move(second))));
                }
                return std::make_unique<SequenceTask>(action.mName, std::move(go),
                                                      std::make_unique<SequenceTask>(action.mName, std::make_unique<AnywayTask>(std::move(take)), std::move(second)));
            }
            // (AO: a Slig a kennel's trigger zone makes: the zone walked into first and back up to the cell to chant from,
            // Domain's KennelLure)
            if (step.mLure > 0)
            {
                go = std::make_unique<SequenceTask>(action.mName, std::move(go), std::make_unique<LureKennelTask>(step.mLure - 1, at));
            }
            return std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(take));
        }
        case StepKind::eRingFetch:
            // (AO: out to the next path for its ring, and back: the errand is Bot's, PlanRingErrand)
            if (mRingErrand.mBack != mAbe.mPath || mRingErrand.mLevel != mAbe.mLevel)
            {
                mRingErrand = RingErrand{mAbe.mLevel, mAbe.mPath, static_cast<s32>(step.mOther), static_cast<s32>(mAbe.mFrame), false, WorldStateKey()};
                Log("out to path " + std::to_string(step.mOther) + " for the ring, and back to path " + std::to_string(mAbe.mPath));
            }
            [[fallthrough]];
        case StepKind::eGrenadeFetch:
            // (AO: out through the level to a boom machine, and back with grenades: the errand is Bot's, PlanGrenadeErrand)
            if (step.mKind == StepKind::eGrenadeFetch && (mGrenadeErrand.mBack != mAbe.mPath || mGrenadeErrand.mLevel != mAbe.mLevel))
            {
                mGrenadeErrand = GrenadeErrand{mAbe.mLevel, mAbe.mPath, static_cast<s32>(step.mOther), static_cast<s32>(mAbe.mFrame), false, WorldStateKey(), {}};
                Log("out by path " + std::to_string(step.mOther) + " for grenades, and back to path " + std::to_string(mAbe.mPath));
            }
            [[fallthrough]];
        case StepKind::eExit:
        {
            // To the exit over a Scrab's floor: timed against the Scrab as a crossing is, then out from there. (AO's
            // Stock Yards path 6: the way to the exit at 240 is down into the pit of 2367..2563 a Scrab walks and a
            // running jump out of it, which the way to the exit alone keeps off.)
            const s32 exitAt = step.mEdge >= 0 && step.mEdge < static_cast<s32>(mKnow->mNav.Exits().size()) ? mKnow->mNav.Exits()[step.mEdge].mNode : -1;
            if (exitAt >= 0 && AbeNode() != exitAt)
            {
                std::string note;
                const bool wary = ScrabWaryTask::Wanted(*this, exitAt, 0, &note);
                if (!note.empty())
                {
                    Log(note + (wary ? "" : ": not enough, so by the old way"));
                }
                if (wary)
                {
                    return std::make_unique<ScrabWaryTask>(action.mName, exitAt, 0, 0);
                }
                // (AO: past Sligs whose beats go from screen to screen, once one of them has been run from: BeatWayTask, then out)
                if (BeatWayTask::Wanted(*this, exitAt))
                {
                    return std::make_unique<BeatWayTask>(action.mName, exitAt, std::make_unique<ExitTask>(step.mEdge));
                }
            }
            return std::make_unique<ExitTask>(step.mEdge);
        }
        case StepKind::eTogether:
            return std::make_unique<WorkTogetherTask>(step.mEntity);
        case StepKind::eKill:
        {
            const u32 entity = step.mEntity;
            return std::make_unique<ClearSligTask>(entity, [entity]() -> std::unique_ptr<Task>
                                                   { return std::make_unique<KillTask>(entity); }, true);
        }
        case StepKind::eRocks:
            if (step.mOther == 1)
            {
                return std::make_unique<SackHopTask>(step.mEdge);
            }
            if (step.mOther == 2)
            {
                return std::make_unique<SackHopTask>(step.mEdge, true);
            }
            return std::make_unique<GetRocksTask>(step.mEntity);
        case StepKind::eBlow:
            return std::make_unique<BlowMineTask>(step.mEntity, step.mEdge, step.mOther > 0 ? static_cast<s32>(step.mOther) - 1 : -1, step.mAlso);
        case StepKind::eSmashSlig:
        {
            const u32 lever = step.mEntity;
            const u32 slig = step.mOther;
            // (got to as any lever is, past the Sligs that watch it: ClearSligTask. Scrabania's path 1: "Wait in the
            // shadows until he leaves the area before climbing the left ledge.")
            return std::make_unique<ClearSligTask>(lever, [lever, slig]() -> std::unique_ptr<Task>
                                                   {
                                                       auto use = std::make_unique<UseTask>(lever, 1);
                                                       use->SetWhen([lever, slig](const Bot& bot)
                                                                    { return UseTask::DropLandsOn(bot, lever, slig); });
                                                       use->SetWhenAhead([lever, slig](const Bot& bot, s32 ahead)
                                                                         { return UseTask::DropLandsOn(bot, lever, slig, ahead); });
                                                       return use;
                                                   });
        }
        case StepKind::eDisarm:
        {
            const Entity* uxb = mWorld.Find(step.mEntity);
            const NavNode& stand = mKnow->mNav.Nodes()[step.mEdge];
            auto task = std::make_unique<DisarmTask>(uxb ? uxb->CentreX() : stand.mX, stand.mY, stand.mHalf, step.mEdge);
            if (step.mOther == 1)
            {
                task->Arm();
            }
            else if (step.mOther == 2)
            {
                task->ArmStay();
            }
            return task;
        }
        case StepKind::eGreeterLure:
        {
            const Entity* uxb = mWorld.Find(step.mEntity);
            return std::make_unique<GreeterLureTask>(step.mOther, step.mEdge, uxb ? uxb->CentreX() : 0);
        }
        case StepKind::eFartBomb:
            return std::make_unique<FartBombTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eDrink:
            return std::make_unique<DrinkTask>(step.mEntity);
        case StepKind::eGrenade:
            return std::make_unique<GrenadeSligTask>(step.mEntity, step.mEdge);
        case StepKind::eZoneSlog:
            return std::make_unique<ZoneSlogTask>(step.mEntity, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eCrawlerButton:
            return std::make_unique<CrawlerButtonTask>(step.mEntity, step.mEdge);
        case StepKind::eVoiceLock:
            return std::make_unique<VoiceLockTask>(step.mEntity, step.mEdge);
        case StepKind::eSligLever:
            return std::make_unique<SligLeverTask>(step.mEntity, step.mEdge, step.mOther != 0 ? static_cast<s32>(step.mOther) - 1 : -1);
        case StepKind::eSligCall:
            return std::make_unique<SligCallTask>(step.mEntity, step.mOther, static_cast<u32>(step.mEdge), step.mKill, step.mTarget != 0);
        case StepKind::ePlateAmbush:
            return std::make_unique<PlateAmbushTask>(step.mEdge, static_cast<s32>(step.mOther & 0xFFFF), static_cast<s32>(step.mEntity), static_cast<s32>(step.mOther >> 16));
        case StepKind::ePlateLure:
            return std::make_unique<PlateLureTask>(step.mEntity, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eArmMine:
            return std::make_unique<ArmMineTask>(step.mEntity, step.mEdge, static_cast<s32>(step.mOther), step.mTarget != 0 ? step.mTarget - 1 : 0, step.mSetSlog != 0);
        case StepKind::eRunPast:
        {
            // (from a cell back, for the run to be under way at the edge: measured from 1614 for the edge at 1639)
            const NavGraph& nav = mKnow->mNav;
            const NavNode& edge = nav.Nodes()[step.mEdge];
            const NavNode& target = nav.Nodes()[step.mOther];
            const bool left = target.mX < edge.mX;
            const s32 back = nav.NodeAt(edge.mX + (left ? 1 : -1) * NavGraph::GridStep(edge.mHalf), edge.mY, edge.mHalf, 10);
            const s32 start = back >= 0 && nav.Nodes()[back].mLine == edge.mLine ? back : step.mEdge;
            if (step.mTarget != 0)
            {
                // (Domain's RunPastDoor: at a run to the door's cell, then in through it)
                const NavEdge& door = nav.Edges()[step.mTarget - 1];
                const NavNode& at = nav.Nodes()[door.mFrom];
                const s32 out = door.mTo;
                const bool toLeft = at.mX < edge.mX;
                return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [start](s32 n)
                                                                                               { return n == start; }),
                                                      std::make_unique<SequenceTask>(action.mName, std::make_unique<RunThroughTask>(toLeft, at.mX, at.mY, true),
                                                                                     std::make_unique<GoToTask>(action.mName, [out](s32 n)
                                                                                                                { return n == out; })));
            }
            return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [start](s32 n)
                                                                                           { return n == start; }),
                                                  std::make_unique<RunThroughTask>(left, target.mX, target.mY));
        }
        case StepKind::eDropPast:
        case StepKind::eRollPast:
        {
            // (to the top of the drop, or to the cell off the Slig's screen to roll in from, then past it: SligRollPastTask)
            const NavGraph& nav = mKnow->mNav;
            const bool out = step.mKind == StepKind::eRollPast;
            const s32 start = out ? static_cast<s32>(step.mOther) : nav.Edges()[step.mEdge].mFrom;
            const s32 to = out ? nav.Edges()[step.mEdge].mTo : static_cast<s32>(step.mOther);
            const s32 wait = out ? static_cast<s32>(step.mTarget) - 1 : -1;
            return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [start](s32 n)
                                                                                           { return n == start; }),
                                                  std::make_unique<SligRollPastTask>(action.mName, out, step.mEntity, step.mEdge, start, wait, to));
        }
        case StepKind::eDoorDraw:
        {
            // (to the door's near end, then DoorDrawTask)
            const s32 start = mKnow->mNav.Edges()[static_cast<std::size_t>(step.mEdge)].mFrom;
            std::vector<u32> sligs{step.mEntity};
            if (step.mOther != 0)
            {
                sligs.push_back(step.mOther - 1);
            }
            return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [start](s32 n)
                                                                                           { return n == start; }),
                                                  std::make_unique<DoorDrawTask>(action.mName, step.mEdge, sligs));
        }
        case StepKind::eLeadOff:
        {
            auto lead = std::make_unique<RescueTask>(step.mEntity, step.mOther);
            // (mEdge 0: no drill, down to the portal's floor only, Domain's BlindWheelCrews)
            // (mEdge below 0: to the cell -(mEdge + 1) only, Domain's BlindSlogEscorts)
            if (step.mEdge == 0)
            {
                lead->LeadDownOnly();
            }
            else if (step.mEdge < 0)
            {
                lead->LeadTo(-(step.mEdge + 1));
            }
            else
            {
                lead->LeadOffDrill(static_cast<u32>(step.mEdge));
            }
            return lead;
        }
        case StepKind::eBlindEscort:
            return std::make_unique<BlindEscortTask>(step.mEntity, step.mEdge, step.mGroup);
        case StepKind::eSickGather:
            return std::make_unique<SickGatherTask>(step.mGroup, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eSickGroup:
            return std::make_unique<SickGroupTask>(step.mGroup, step.mEntity, step.mOther);
        case StepKind::eTrapGather:
            return std::make_unique<TrapGatherTask>(step.mGroup, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eMudAside:
            return std::make_unique<MudAsideTask>(step.mEntity, step.mEdge);
        case StepKind::eZapPulse:
            return std::make_unique<ZapPulseTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eBlindLedge:
            return std::make_unique<BlindLedgeTask>(step.mGroup, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eSorry:
        {
            auto sorry = std::make_unique<RecruitTask>(step.mEntity);
            sorry->SetSorryOnly(true);
            return sorry;
        }
        case StepKind::ePantsSlig:
            return std::make_unique<PantsSligTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eDrillSlogs:
            return std::make_unique<DrillSlogsTask>(step.mEntity);
        case StepKind::eHangDrillSlig:
            return std::make_unique<HangDrillSligTask>(step.mEntity, step.mOther, step.mEdge, static_cast<s32>(step.mTarget));
        case StepKind::eTimedDoor:
            return std::make_unique<TimedDoorTask>(step.mEntity, static_cast<s32>(step.mOther), step.mEdge);
        case StepKind::eFeedSlogs:
            return std::make_unique<FeedSlogsTask>(step.mEntity, step.mEdge, step.mOther);
        case StepKind::eZapWait:
            return std::make_unique<ZapWaitTask>(step.mEntity);
        case StepKind::eWallFry:
            return std::make_unique<WallFryTask>(step.mEntity);
        case StepKind::eFleechDrop:
            return std::make_unique<FleechDropTask>(step.mEntity);
        case StepKind::eBaitSlog:
        {
            // (the Slogs' floor: the one under the falling thing)
            const s32 fx = static_cast<s32>(step.mOther >> 8);
            s32 floorY = mKnow->mNav.Nodes()[step.mEdge].mY + 100;
            for (const SlogAt& slog : mWorld.mSlogs)
            {
                if (slog.mChasing && !slog.mAsleep)
                {
                    floorY = slog.mY;
                }
            }
            return std::make_unique<BaitSlogTask>(step.mEdge, step.mOther & 255, fx, floorY);
        }
        case StepKind::eDrawSlogs:
            return std::make_unique<DrawSlogsTask>(step.mEntity, step.mEdge);
        case StepKind::eFeedAway:
        {
            // (anywhere on the floor of his screen: where it comes down was worked out when the throw was chosen)
            const Entity* slog = mWorld.Find(step.mEntity);
            const NavNode& at = mKnow->mNav.Nodes()[step.mEdge];
            const s32 camW = mKnow->mNav.Input().mCamW;
            const s32 left = camW > 0 ? (at.mX / camW) * camW : at.mX - 300;
            const s32 waitAt = static_cast<s32>(step.mOther >> 8);
            // (the Slogs' floor: the one he waits on, or the nearest one of theirs under where he waits)
            const auto FloorUnder = [&](s32 node)
            {
                const NavNode& n = mKnow->mNav.Nodes()[node];
                s32 y = n.mY;
                for (const World::SlogFloor& floor : mWorld.mSlogFloors)
                {
                    if (floor.mHalf == n.mHalf && n.mX >= floor.mX1 && n.mX <= floor.mX2 && floor.mFloorY >= n.mY - 10 && floor.mFloorY <= n.mY + 200)
                    {
                        y = floor.mFloorY;
                    }
                }
                return y;
            };
            return std::make_unique<FeedAwayTask>(left, left + (camW > 0 ? camW - 1 : 600), slog ? slog->mInputs[4] : FloorUnder(waitAt), step.mEdge, step.mOther & 255, waitAt);
        }
        case StepKind::eGrenadeOrb:
            return std::make_unique<GrenadeOrbTask>(step.mEntity, step.mEdge);
        case StepKind::eFlierBomb:
            return std::make_unique<FlierBombTask>(step.mEntity, step.mEdge);
        case StepKind::eFlierPull:
        {
            // (or a security orb, to be burst by: Domain::Builder::Fliers)
            const Entity* other = mWorld.Find(step.mOther);
            if (other && other->mKind == EntityKind::eSecurityOrb)
            {
                return std::make_unique<FlierBombTask>(step.mEntity, step.mEdge, 0, 0, step.mOther);
            }
            // (or the Slogs of a stretch of floor to burst it over: Domain::Builder::Fliers, the Brewery's path 3)
            if (step.mOther == 0 && step.mGroup.size() == 2)
            {
                auto burst = std::make_unique<FlierBombTask>(step.mEntity, step.mEdge);
                burst->SetSlogBurst(static_cast<s32>(step.mGroup[0]), static_cast<s32>(step.mGroup[1]));
                return burst;
            }
            return std::make_unique<FlierBombTask>(step.mEntity, step.mEdge, step.mOther);
        }
        case StepKind::eFlierLock:
            return std::make_unique<FlierBombTask>(step.mEntity, step.mEdge, 0, step.mOther);
        case StepKind::eSligLock:
        {
            auto task = step.mEdge < 0 ? std::make_unique<SligLockTask>(step.mEntity, step.mOther, 0u, -1 - step.mEdge) : std::make_unique<SligLockTask>(step.mEntity, step.mOther, static_cast<u32>(step.mEdge));
            task->Kill(step.mKill);
            return task;
        }
        case StepKind::eRide:
            return std::make_unique<RideCarTask>(step.mEntity, step.mEdge);
        case StepKind::eScrabRampage:
            return std::make_unique<ScrabRampageTask>(step.mEntity, step.mEdge);
        case StepKind::eScrabKill:
            return std::make_unique<ScrabKillTask>(step.mEntity, step.mOther, static_cast<u32>(step.mEdge));
        case StepKind::eScrabHunt:
            return std::make_unique<ScrabHuntTask>(step.mEntity, step.mEdge);
        case StepKind::eScrabLure:
            return std::make_unique<ScrabLureTask>(step.mEdge);
        case StepKind::eMeatUse:
            return std::make_unique<MeatLureTask>(step.mEntity, step.mOther, action.mEffects[0].mKey == Key::kInvis ? 1 : action.mEffects[0].mValue);
        case StepKind::eParamitePull:
            return std::make_unique<ParamitePullTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eFleechLure:
            return std::make_unique<FleechLureTask>(step.mEntity, 1);
        case StepKind::eParamiteTour:
            return std::make_unique<ParamiteTourTask>(step.mOther, step.mEdge);
        case StepKind::eParamiteOrders:
            return std::make_unique<ParamiteTourTask>(step.mOther, step.mEdge, false, true);
        case StepKind::eSligDrop:
            return std::make_unique<SligDropTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eSlogPen:
            return std::make_unique<SlogPenTask>(step.mEntity, step.mOther);
        case StepKind::eSlogRing:
            return std::make_unique<SlogRingTask>(step.mEntity, step.mEdge, step.mOther == 1);
        case StepKind::eStepOn:
        {
            auto stepOn = std::make_unique<StepOnTask>(step.mEntity, step.mEdge, step.mOther != 0 ? static_cast<s32>(step.mOther) - 1 : -1);
            // Out over a plate that opens gates with Paramites waiting outside them, two or more, one on the way
            // on: that one taken off to the far end of its floor first (ParamiteAsideTask), from in here where they
            // can't get at him, with the chant free for it
            const Entity* plate = mWorld.Find(step.mEntity);
            s32 dir = 0;
            for (std::size_t i = 1; plate && dir == 0 && i < mKeptPlan.size(); i++)
            {
                for (const Goap::Action& other : domain.mActions)
                {
                    const DomainStep& st = domain.mSteps[other.mTag];
                    if (other.mName == mKeptPlan[i] && st.mKind == StepKind::eCross && st.mEdge >= 0)
                    {
                        dir = mKnow->mNav.Edges()[st.mEdge].mLeft ? -1 : 1;
                        break;
                    }
                }
            }
            if (plate && dir != 0 && mIsAe && !mWorld.mInvisCharge && !mWorld.mInvisible && !mWorld.mShrykull && step.mEdge >= 0)
            {
                const NavGraph& nav = mKnow->mNav;
                const NavNode& on = nav.Nodes()[step.mEdge];
                s32 out = 0;
                bool ahead = false;
                // (only a step that opens them: the one in, that shuts them, is no matter)
                bool opens = false;
                for (const ParamiteAt& p : mWorld.mParamites)
                {
                    const s32 at = p.mPossessed || p.Hidden() || p.mHalf != on.mHalf ? -1 : nav.NodeAt(p.mX, p.mY, p.mHalf, 30);
                    if (at < 0 || nav.Nodes()[at].mLine != on.mLine || std::abs(p.mX - on.mX) > 10 * NavGraph::GridStep(on.mHalf))
                    {
                        continue;
                    }
                    bool gated = false;
                    for (const NavFeature& g : nav.Input().mFeatures)
                    {
                        const s32 gx = (g.mX1 + g.mX2) / 2;
                        gated = gated || (g.mKind == FeatureKind::eBarrier && g.mSolid && g.mSwitch == plate->mSwitch && gx > std::min(p.mX, on.mX) && gx < std::max(p.mX, on.mX));
                    }
                    if (gated)
                    {
                        out++;
                        ahead = ahead || (p.mX - on.mX) * dir > 0;
                    }
                }
                for (const NavFeature& g : nav.Input().mFeatures)
                {
                    opens = opens || (g.mKind == FeatureKind::eBarrier && g.mSolid && g.mSwitch == plate->mSwitch && step.mOther != 0 && static_cast<s32>(step.mOther) - 1 == (g.mStartClosed ? 1 : 0));
                }
                if (out >= 2 && ahead && opens)
                {
                    Log("Paramites wait at the gates the plate opens, one on the way on: that one off to the end of its floor first");
                    return std::make_unique<SequenceTask>(action.mName, std::make_unique<ParamiteAsideTask>(dir), std::move(stepOn));
                }
            }
            return stepOn;
        }
        case StepKind::eZone:
        {
            // (AO: first at a run through a Slog's zone to the ledge of this one and up, Domain's ZoneSlogRunIns)
            // (a refuge run, with no take-over after it: Domain's ZoneSlogRunIns, mEntity 0 and no mTarget)
            if (step.mRunIn > 0 && step.mTarget == 0)
            {
                mRunInTaken = {mAbe.mLevel * 1000 + mAbe.mPath, step.mRunIn};
                const s32 from = step.mRunFrom - 1;
                // (any cell of that floor from there on to the take-off will do to set off from: in by a portal onto the zone he is on it already,
                // and a walk back to where it begins is a walk toward the Slog. The Stock Yards' path 4, in at 340,1276 by portal 2006: sneaked
                // back to 315 and bitten as he ran.)
                const NavGraph* graph = &mKnow->mNav;
                const s32 jump = step.mRunIn - 1;
                auto go = std::make_unique<GoToTask>(action.mName, [from, jump, graph](s32 n) { return Bot::ZoneRunStartCell(*graph, from, jump, n); });
                return std::make_unique<SequenceTask>(action.mName, std::move(go), std::make_unique<RunJumpUpTask>(step.mRunIn - 1));
            }
            if (step.mRunIn > 0)
            {
                mRunInTaken = {mAbe.mLevel * 1000 + mAbe.mPath, step.mRunIn};
                DomainStep inner = step;
                inner.mRunIn = 0;
                const s32 from = step.mRunFrom - 1;
                auto go = std::make_unique<GoToTask>(action.mName, [from](s32 n) { return n == from; });
                auto run = std::make_unique<SequenceTask>(action.mName, std::make_unique<RunJumpUpTask>(step.mRunIn - 1), ZoneTask(action, inner));
                return std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(run));
            }
            return ZoneTask(action, step);
        }
        case StepKind::eParamiteClear:
            return std::make_unique<ParamiteTourTask>(step.mOther, step.mEdge, true);
        case StepKind::eMeatFeed:
            return std::make_unique<MeatFeedTask>(step.mEdge);
        case StepKind::eFleechPen:
            return std::make_unique<FleechPenTask>(step.mEntity);
        case StepKind::eFleechLead:
            return std::make_unique<FleechLeadTask>(step.mEntity);
        case StepKind::eLeadBelow:
            return std::make_unique<LeadBelowTask>(step.mEntity, static_cast<s32>(step.mOther));
        case StepKind::eLiftCall:
            return std::make_unique<LiftCallTask>(step.mEntity, step.mEdge);
        case StepKind::eShrykull:
            return std::make_unique<ShrykullTask>(step.mEdge);
        case StepKind::eRingBlast:
            return std::make_unique<ShrykullTask>(step.mEdge, true);
        case StepKind::eAlarmHang:
            return std::make_unique<AlarmHangTask>(step.mEdge, step.mEntity, static_cast<s32>(step.mOther));
        case StepKind::eRockBombs:
        {
            std::vector<u32> bombs;
            for (const Goap::Fact& f : action.mEffects)
            {
                for (const Entity& e : mWorld.mEntities)
                {
                    if (e.mKind == EntityKind::eMovingBomb && f.mKey == Key::Switch(e.mSwitch))
                    {
                        bombs.push_back(e.mId);
                    }
                }
            }
            return std::make_unique<RockBombsTask>(step.mEdge, bombs);
        }
        case StepKind::eRingMud:
            return std::make_unique<RingMudTask>(step.mEntity, step.mEdge);
        case StepKind::eHealRing:
            return std::make_unique<HealRingTask>(step.mEntity, step.mEdge);
        case StepKind::eLeadBees:
            return std::make_unique<LeadBeesTask>(step.mEntity, step.mEdge);
        case StepKind::eKnockSack:
            return std::make_unique<KnockSackTask>(step.mEntity, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eMeatCorner:
            return std::make_unique<MeatCornerTask>(step.mEntity, step.mEdge, step.mOther);
        case StepKind::eSmashParamite:
            return std::make_unique<SmashParamiteTask>(step.mEntity, step.mOther >> 8, step.mEdge, step.mOther & 0xFF);
        case StepKind::eMeatDash:
            return std::make_unique<MeatDashTask>(static_cast<s32>(step.mOther >> 8), step.mEdge, step.mOther & 0xFF);
        case StepKind::eRollBall:
            return std::make_unique<RollBallTask>(step.mEntity, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::ePickUp:
            return std::make_unique<PickUpTask>(step.mEdge);
        case StepKind::eBackPull:
            return std::make_unique<BackPullTask>(step.mEntity, action.mEffects[0].mValue, step.mOther, step.mEdge);
        case StepKind::eInvisAgain:
            return std::make_unique<InvisAgainTask>(step.mEdge);
        case StepKind::eScrabPen:
            return std::make_unique<ScrabPenTask>(step.mEntity, static_cast<s32>(step.mOther), step.mEdge != 0);
        case StepKind::eScrabLift:
            return std::make_unique<ScrabLiftTask>(step.mEntity, step.mEdge, step.mOther != 0);
        case StepKind::eLogic:
            break;
    }
    return nullptr;
}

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

// AO: of the failures forgiven, the ones that are to stay counted: an action given up with no death, for want of a moment
// (ScrabWaryTask::kNoMoment). Its count is what has the next try go anyway; cleared, it waits again, gives up again and
// is forgiven again. The Scrabanian Temple's path 6 waited at 6609,687 for its Scrab for 10,000 frames and its torch was
// given up; path 9 gave up the lever of 1007 at 1425,716 and was gone back into for nothing.
static std::map<std::string, s32> FailuresKept(const std::map<std::string, s32>& failedActions, const std::map<std::string, s32>& deaths, const std::map<std::string, s32>& total)
{
    std::map<std::string, s32> kept;
    for (const auto& failed : failedActions)
    {
        const auto died = deaths.find(failed.first);
        const auto all = total.find(failed.first);
        if (failed.second >= 2 && (died == deaths.end() || died->second == 0) && all != total.end())
        {
            kept[failed.first] = all->second;
        }
    }
    return kept;
}

u64 Bot::DoorsHash(const std::vector<s32>& switches) const
{
    u64 hash = 1469598103934665603ull;
    for (const s32 sw : switches)
    {
        hash = (hash ^ static_cast<u64>((sw << 8) | (mWorld.Switch(sw) & 0xff))) * 1099511628211ull;
    }
    return hash;
}

u64 Bot::WorldStateKey() const
{
    u64 hash = 1469598103934665603ull;
    for (const s8 sw : mWorld.mSwitches)
    {
        hash = (hash ^ static_cast<u64>(sw & 0xff)) * 1099511628211ull;
    }
    for (const Entity& e : mWorld.mEntities)
    {
        hash = (hash ^ ((static_cast<u64>(e.mId) << 1) | (e.mGone ? 1u : 0u))) * 1099511628211ull;
    }
    return hash;
}

bool Bot::ErrandOpenHere(const NavGraph& nav, const World& world, s32 errand, s32 level, const std::set<s32>& givenUp, bool saves)
{
    bool open = false;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        const s32 index = static_cast<s32>(&f - nav.Input().mFeatures.data());
        if (givenUp.count(index) != 0)
        {
            continue;
        }
        if (f.mKind == FeatureKind::eDoor && f.mDestPath == errand && (f.mDestLevel < 0 || f.mDestLevel == level))
        {
            open = open || f.mSwitch <= 1 || f.mSwitch >= 256 || world.Switch(f.mSwitch) == (f.mStartClosed ? 1 : 0);
        }
        else if (f.mDestPath == errand && (f.mDestLevel < 0 || f.mDestLevel == level))
        {
            bool leads = !saves;
            for (const NavExit& x : nav.Exits())
            {
                leads = leads || x.mFeature == index;
            }
            open = open || leads;
        }
    }
    return open;
}

bool Bot::ExitAllowed(BaseMap& map, const NavFeature& exit, bool* sideTrip)
{
    s32 destLevel = exit.mDestLevel;
    s32 destPath = exit.mDestPath;
    // AE, saving them: an express well that leads out of the path only with its switch on: to where it leads then. The
    // Mudomo vault's path 3, the well at 2537,1259 that the Paramite's ring (sw100) turns to path 14, Secret 16; read as a
    // well within the path it was a way out to nowhere, and path 14 was never gone to.
    const bool onWell = mIsAe && SavesMudokons() && exit.mKind == FeatureKind::eWellExpress && exit.mSwitch > 1 && exit.mDestPath < 0 && exit.mOnDestPath >= 0 && exit.mOnDestLevel == mAbe.mLevel;
    if (onWell)
    {
        destLevel = exit.mOnDestLevel;
        destPath = exit.mOnDestPath;
        // (not one whose path was given up after deaths in it: SecretFailed)
        if (mSecretPathsGivenUp.count(destLevel * 1000 + destPath) != 0)
        {
            return false;
        }
    }
    *sideTrip = false;
    if (destLevel != mAbe.mLevel)
    {
        return true;
    }
    // A door elsewhere wants a switch that is got at through one of the ways out of here (a hub and the paths
    // around it): that way, and no other while there is one
    std::set<s32> errands = mLevel.ErrandExits(mAbe.mPath, [this](s32 path, s32 sw)
                                               { return mWorld.Switch(sw) == 0 && mErrandsLeft.count({mAbe.mLevel * 1000 + path, sw}) == 0; });
    // (AO: with every errand given up, the ones still off are gone for again: the door that wants them is the only way on,
    // and in the path a way may show this time (AO's errands given up are planned for again there). The Scrabanian
    // Temple's hub, back from path 5 with the torches of paths 4, 6 and 9 given up: nowhere left to go, stuck for good.)
    // (only from a path with no errand of its own, the hub: from one of the paths around it, the door back to the hub was
    // shut to him by the errand of another path off it. The Scrabanian Temple's path 4, its bells rung, held there.)
    if (errands.empty() && !mIsAe && mLevel.Errands(mAbe.mPath).empty())
    {
        errands = mLevel.ErrandExits(mAbe.mPath, [this](s32, s32 sw)
                                     { return mWorld.Switch(sw) == 0; });
    }
    // (not by a door that is shut for good, one that a switch on has shut: Hub 2's doors to the Zulags it has done.
    // With none left, the errand is no bar to the other ways out.)
    // (nor by one given up as no way out at all: Brewery path 18, the door Abe falls in by. Only that way back to
    // the hub was allowed, it never leads out, and the way on to path 19 was never planned.)
    std::set<s32> givenUp;
    for (std::size_t i = 0; mKnow && i < mKnow->mNav.Exits().size(); i++)
    {
        const NavExit& x = mKnow->mNav.Exits()[i];
        const auto total = mFailedTotal.find(Domain::ExitName(mKnow->mNav, x));
        if (total != mFailedTotal.end() && total->second >= 6)
        {
            givenUp.insert(x.mFeature);
        }
    }
    for (auto it = errands.begin(); mKnow && it != errands.end();)
    {
        const bool open = ErrandOpenHere(mKnow->mNav, mWorld, *it, mAbe.mLevel, givenUp, mIsAe && SavesMudokons());
        it = open ? std::next(it) : errands.erase(it);
    }
    // AE, saving them, the Barracks: a door into a path he has been in and left Mudokons in, to a camera of it he has not
    // come into it by: before any errand. The Barracks' path 7 has a door into each of Block 3's suites in path 15. In by
    // Suite D's, the others were "can't be had from here"; with the wheels turned before, no switch of its doors was ever
    // not as it was, and the errand for the War Room's door (Block 4) took the run on with six of them left, smg27.
    if (mIsAe && SavesMudokons() && mWorld.mBarracks && exit.mKind == FeatureKind::eDoor && exit.mDestCamera >= 0 && mVisitedPaths.count({destLevel, destPath}) != 0 && destPath != mAbe.mPath &&
        mTripsGivenUp.count(destLevel * 1000 + destPath) == 0)
    {
        const s32 key = destLevel * 1000 + destPath;
        const auto was = mPathLeft.find(key);
        if (was != mPathLeft.end() && was->second.mMudokons > 0 && was->second.mArrivals < 6 && was->second.mCams.count(exit.mDestCamera) == 0)
        {
            if (mReturnSaid.insert({key, 0x100000000ull + static_cast<u64>(exit.mDestCamera)}).second)
            {
                Log("back into path " + std::to_string(destPath) + " for its " + std::to_string(was->second.mMudokons) + " Mudokons left: by the door into its camera " + std::to_string(exit.mDestCamera) + ", not come in by");
            }
            *sideTrip = true;
            return true;
        }
    }
    if (!errands.empty())
    {
        return errands.count(destPath) != 0;
    }
    const s32 here = mLevel.Distance(mAbe.mPath);
    const s32 there = mLevel.Distance(destPath);
    // (AE save_all, the Brewery's path 20: Secret 27's path 15 is weighed as a path off the way below, though its door out
    // to path 25 makes it one nearer the way on. Taken for the way on, it was not one of the paths off the way worth the
    // detour, and the run left by the wheel's door to path 25 without its three, s27 seed 1.)
    const bool ringThere = mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 20 && destLevel == mAbe.mLevel && destPath == 15;
    // (and not again once given up: put back to the save at its door, he went in again at once, s27 build 16)
    if (ringThere && mTripsGivenUp.count(destLevel * 1000 + destPath) != 0)
    {
        return false;
    }
    if (there >= 0 && (here < 0 || there < here) && !ringThere)
    {
        return true;
    }
    // AE, saving them: back into a path he has been in and left Mudokons in, once a switch of its doors, gates and walls
    // is not as it was when he left it, once for each way they are. The Barracks' Block 3: Suites C and D in path 15,
    // whose doors wheels C and D in path 7 open; turned after the first visit, and the run went on to Block 4.
    if (mIsAe && SavesMudokons() && mWorld.mBarracks && mVisitedPaths.count({destLevel, destPath}) != 0 && destPath != mAbe.mPath && mTripsGivenUp.count(destLevel * 1000 + destPath) == 0)
    {
        const s32 key = destLevel * 1000 + destPath;
        const auto was = mPathLeft.find(key);
        if (was != mPathLeft.end() && was->second.mMudokons > 0)
        {
            auto doors = mPathDoorSwitches.find(key);
            if (doors == mPathDoorSwitches.end())
            {
                std::vector<s32> sws;
                NavInput input;
                World world;
                if (GameView::ReadPath(map, destPath, input, world))
                {
                    for (const NavFeature& f : input.mFeatures)
                    {
                        if (f.mSwitch > 1 && f.mSwitch < 256 && (f.mKind == FeatureKind::eDoor || f.mKind == FeatureKind::eBarrier))
                        {
                            sws.push_back(f.mSwitch);
                        }
                    }
                }
                doors = mPathDoorSwitches.emplace(key, sws).first;
            }
            // (and the switch of the way in itself: the Barracks' path 7 has its own doors into Suites C and D of path 15,
            // on the switches of wheels C and D, 190 and 250)
            std::vector<s32> watched = doors->second;
            if (exit.mSwitch > 1 && exit.mSwitch < 256)
            {
                watched.push_back(exit.mSwitch);
            }
            // (as they were when he was last in it: the snapshot is taken again each think there, so once back in and out
            // with nothing changed there is no going back again)
            s32 changed = -1;
            for (const s32 sw : watched)
            {
                changed = changed < 0 && was->second.mSwitches[sw] != static_cast<u8>(mWorld.Switch(sw) & 0xff) ? sw : changed;
            }
            if (changed >= 0)
            {
                if (mReturnSaid.insert({key, DoorsHash(watched)}).second)
                {
                    Log("back into path " + std::to_string(destPath) + " for its " + std::to_string(was->second.mMudokons) + " Mudokons left: switch " + std::to_string(changed) + " of its doors is not as it was");
                }
                *sideTrip = true;
                return true;
            }
        }
    }
    // Off the way (a secret area, a dead end): only for an ending that wants Mudokons, only once, and only if
    // looking at that path says there's something there to be had and a way back from it
    // (AE save_all: sick ones count only once he can cure them)
    // (AE save_all, the Brewery's path 20: or Secret 27's three sick ones in path 15, whose ring giver #3006 is there with them.
    // With the ring used up on Zulag 13's, path 15 was no way off at all, and the run went on to path 25 without them, s27 seed 1.)
    if (mProfile.mEnding != Ending::eAny && mLevel.Mudokons(destPath, !(mIsAe && SavesMudokons()) || mWorld.mHealing || ringThere) > 0 && mVisitedPaths.count({destLevel, destPath}) == 0 &&
        mTripsGivenUp.count(destLevel * 1000 + destPath) == 0)
    {
        auto known = mSideTrips.find(destPath);
        if (known == mSideTrips.end())
        {
            SideTrip trip;
            NavInput input;
            World world;
            if (GameView::ReadPath(map, destPath, input, world))
            {
                world.mHealing = mWorld.mHealing;
                // (AE, saving them, the Brewery: the Brewery's own, for World::CantCure's ring giver in the path. Path 20's way
                // to Secret 27, path 15: its three sick Mudokons #2003 #2010 #2011 and the ring giver #3006 with them were
                // weighed as one Mudokon there and none in reach, "not worth going", and the run never went, c48.)
                world.mBrewery = mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && destLevel == mAbe.mLevel && mAbe.mPath == 20 && destPath == 15;
                NavGraph nav;
                input.mSaves = SavesMudokons();
                input.mFeeco = destLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) || destLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot_Ender);
                input.mBarracks = destLevel == static_cast<s32>(EReliveLevelIds::eBarracks) || destLevel == static_cast<s32>(EReliveLevelIds::eBarracks_Ender);
                input.mZulag7 = destLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && destPath == 6;
                input.mZulag2 = destLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && destPath == 2;
                nav.Build(input);
                // Where Abe comes in: the door or well this one is paired with, else anywhere on its camera
                s32 entry = -1;
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    const bool pair = (exit.mKind == FeatureKind::eDoor && f.mKind == FeatureKind::eDoor && f.mA == exit.mB) || (exit.mKind == FeatureKind::eWellExpress && (f.mKind == FeatureKind::eWellExpress || f.mKind == FeatureKind::eWellLocal) && f.mB == (onWell ? exit.mOnA : exit.mA));
                    if (pair && f.mCamera == (onWell ? exit.mOnDestCamera : exit.mDestCamera) && entry < 0)
                    {
                        entry = nav.NodeAt((f.mX1 + f.mX2) / 2, f.mY2, f.mHalf, 60);
                    }
                }
                for (std::size_t i = 0; entry < 0 && i < nav.Nodes().size(); i++)
                {
                    for (const NavFeature& f : nav.Input().mFeatures)
                    {
                        if (f.mCamera == (onWell ? exit.mOnDestCamera : exit.mDestCamera) && nav.CameraOf(f.mX1, f.mY1) == nav.CameraOf(nav.Nodes()[i].mX, nav.Nodes()[i].mY - 5))
                        {
                            entry = static_cast<s32>(i);
                            break;
                        }
                    }
                }
                const LevelGraph& level = mLevel;
                const s32 level_ = mAbe.mLevel;
                trip = Domain::WeighSideTrip(nav, world, entry, [&level, level_, there](const NavFeature& f)
                                             { return f.mDestLevel != level_ || (level.Distance(f.mDestPath) >= 0 && (there < 0 || level.Distance(f.mDestPath) < there)); });
            }
            known = mSideTrips.emplace(destPath, trip).first;
            const s32 worth = mProfile.mEnding == Ending::eKillAll ? trip.mMudokons : trip.mRescuable;
            Log("path " + std::to_string(destPath) + " is off the way: " + std::to_string(trip.mThere) + " Mudokons there, " + std::to_string(trip.mMudokons) + " of them in reach, " + std::to_string(trip.mRescuable) + " with a bird portal, " + (trip.mWayBack ? "a way back" : "no way back") + ": " + (worth > 0 && trip.mWayBack ? "worth the detour" : "not worth going"));
        }
        const SideTrip& trip = known->second;
        // A kill only needs Abe next to the Mudokon; a rescue needs a portal too
        const s32 worth = mProfile.mEnding == Ending::eKillAll ? trip.mMudokons : trip.mRescuable;
        if (worth > 0 && trip.mWayBack)
        {
            *sideTrip = true;
            // (gone into by such a well: no saves in it until its Mudokons are saved, given up after a few deaths, MaybeCheckpoint)
            if (onWell)
            {
                mSideTripWellPath = destLevel * 1000 + destPath;
            }
            return true;
        }
        return false;
    }
    if (mNewPathFor == mAbe.mPath && mVisitedPaths.count({destLevel, destPath}) == 0)
    {
        return true;
    }
    // (or one he has been in that leads on to one he has not: a path may be several places, each with its own
    // door from here, and the planner takes the door least gone for. FeeCo's hub back from Bonewerkz: the
    // Barracks are by way of its path 9, been in three times over by two other doors.)
    if (mNewPathFor == mAbe.mPath && mIsAe && mLevel.LeadsToNew(destPath, mAbe.mPath, [this, destLevel](s32 path)
                                                                 { return mVisitedPaths.count({destLevel, path}) != 0; }))
    {
        return true;
    }
    // A level with no way out known: anywhere new
    return here < 0 && there < 0 && mVisitedPaths.count({destLevel, destPath}) == 0;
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

bool Bot::MineNearSave() const
{
    const s32 node = AbeNode();
    return node >= 0 && GoToTask::MinesClearFor(mKnow->mNav, mBombCycle, node, 0, kMineSaveClear) <= kMineSaveClear;
}

s32 Bot::AbeNode() const
{
    if (!mKnow || !mAbe.mValid)
    {
        return -1;
    }
    s32 foot = mKnow->mNav.NodeAt(mAbe.mX, mAbe.mY, mAbe.mHalfScale, 8);
    // (AO: stood on the ground past the end cell of a floor, by the screen's edge, where a way into the path puts him: the
    // nearest cell of that floor on his screen, within two cells. Scrabania's path 6, come back in from path 7 riding at
    // 6809,796, 50 past the cell of 6759: "Abe isn't on a floor the nav graph knows", stuck.)
    if (foot < 0 && !mIsAe && mAbe.mOnGround && mAbe.mMove == Move::eIdle)
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 step = NavGraph::GridStep(mAbe.mHalfScale);
        for (s32 d = step; foot < 0 && d <= 2 * step; d += step)
        {
            for (const s32 x : {mAbe.mX - d, mAbe.mX + d})
            {
                const s32 n = foot < 0 ? nav.NodeAt(x, mAbe.mY, mAbe.mHalfScale, 8) : -1;
                foot = n >= 0 && nav.CameraOf(nav.Nodes()[n].mX, nav.Nodes()[n].mY - 5) == nav.CameraOf(mAbe.mX, mAbe.mY - 5) ? n : foot;
            }
        }
    }
    // (riding, he is in the riding twin of the cell)
    return mAbe.mRiding && foot >= 0 ? mKnow->mNav.Nodes()[foot].mTwin : foot;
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

// (AO: a Slog that is awake, after him or waking, on the floor of the cell `to` and within eight cells of it: a danger at a bird portal's landing)
bool Bot::DangerAtLanding(const NavGraph& nav, const std::vector<SlogAt>& slogs, s32 to)
{
    const NavNode& dest = nav.Nodes()[static_cast<std::size_t>(to)];
    for (const SlogAt& slog : slogs)
    {
        if ((!slog.mAsleep || slog.mWaking || slog.mChasing) && slog.mHalf == (dest.mHalf != 0) && std::abs(slog.mY - dest.mY) <= 40 && std::abs(slog.mX - dest.mX) <= 8 * NavGraph::GridStep(dest.mHalf != 0))
        {
            return true;
        }
    }
    return false;
}

// (AO: through a bird portal, any cell within two of where it is built to let him out on that floor (the cell `to`))
bool Bot::NearPortalLanding(const NavGraph& nav, s32 to, s32 n)
{
    const NavNode& dest = nav.Nodes()[static_cast<std::size_t>(to)];
    const NavNode& c = nav.Nodes()[static_cast<std::size_t>(n)];
    return c.mLine == dest.mLine && std::abs(c.mX - dest.mX) <= 2 * NavGraph::GridStep(dest.mHalf != 0);
}

// (AO: a refuge run through a zone: the cell `from`, or any cell of its floor from there on to the take-off of the running jump `jump`)
bool Bot::ZoneRunStartCell(const NavGraph& nav, s32 from, s32 jump, s32 n)
{
    const s32 nodes = static_cast<s32>(nav.Nodes().size());
    const bool ok = from >= 0 && jump >= 0 && jump < static_cast<s32>(nav.Edges().size()) && from < nodes && n >= 0 && n < nodes;
    if (n == from)
    {
        return true;
    }
    if (!ok)
    {
        return false;
    }
    const NavNode& c = nav.Nodes()[static_cast<std::size_t>(n)];
    const s32 line = nav.Nodes()[static_cast<std::size_t>(from)].mLine;
    const s32 x0 = nav.Nodes()[static_cast<std::size_t>(from)].mX;
    const s32 x1 = nav.Nodes()[static_cast<std::size_t>(nav.Edges()[static_cast<std::size_t>(jump)].mFrom)].mX;
    const s32 dir = x1 - x0 >= 0 ? 1 : -1;
    return c.mLine == line && (c.mX - x0) * dir >= 0 && (c.mX - x1) * dir <= 0;
}

std::vector<u32> Bot::AoFailedRescuesLeft(const World& world, const std::map<std::string, s32>& failed, const std::function<bool(u32)>& goable)
{
    std::vector<u32> left;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || e.mGone || e.mRingGiver)
        {
            continue;
        }
        if (goable(e.mId))
        {
            continue;
        }
        const std::string tag = "Rescue Mudokon#" + std::to_string(e.mId) + " ";
        for (const auto& f : failed)
        {
            if (f.first.rfind(tag, 0) == 0)
            {
                left.push_back(e.mId);
                break;
            }
        }
    }
    return left;
}

void Bot::GiveUpMudokon(u32 id, const std::string& why)
{
    if (mGoalsGivenUp.insert({mAbe.mLevel * 1000 + mAbe.mPath, "Save Mudokon#" + std::to_string(id)}).second)
    {
        Log("giving up on Save Mudokon#" + std::to_string(id) + ": " + why);
    }
}

void Bot::BanEdge(s32 edge)
{
    if (mKnow && edge >= 0)
    {
        const NavEdge& e = mKnow->mNav.Edges()[edge];
        Log("ban " + mKnow->mNav.EdgeName(e) + " edge " + std::to_string(mKnow->mNav.Nodes()[e.mFrom].mX) + "," + std::to_string(mKnow->mNav.Nodes()[e.mFrom].mY) + " -> " + std::to_string(mKnow->mNav.Nodes()[e.mTo].mX) + "," + std::to_string(mKnow->mNav.Nodes()[e.mTo].mY));
        mKnow->mBannedEdges.insert(edge);
    }
}

void Bot::UnbanEdge(s32 edge)
{
    if (mKnow && edge >= 0 && mKnow->mBannedEdges.erase(edge) != 0)
    {
        const NavEdge& e = mKnow->mNav.Edges()[edge];
        Log("unban " + mKnow->mNav.EdgeName(e) + " edge " + std::to_string(mKnow->mNav.Nodes()[e.mFrom].mX) + "," + std::to_string(mKnow->mNav.Nodes()[e.mFrom].mY) + " -> " + std::to_string(mKnow->mNav.Nodes()[e.mTo].mX) + "," + std::to_string(mKnow->mNav.Nodes()[e.mTo].mY));
    }
}

void Bot::BanZEdge(s32 edge, s32 at)
{
    BanEdge(edge);
    if (mKnow && edge >= 0 && at >= 0)
    {
        const NavNode& n = mKnow->mNav.Nodes()[at];
        mZBans[{mAbe.mLevel * 1000 + mAbe.mPath, mKnow->mNav.CameraOf(n.mX, n.mY - 5)}].insert(edge);
    }
}

bool Bot::ForgiveMineBlocks()
{
    if (mIsAe || !SavesMudokons() || !mKnow || mKnow->mMineBlocked.empty() || mLastChances[{mAbe.mLevel, mAbe.mPath}] >= 4)
    {
        return false;
    }
    Log("no plan at all: the " + std::to_string(mKnow->mMineBlocked.size()) + " ways the flying mines left no time for once more");
    mKnow->mMineBlocked.clear();
    mWorld.mMineBlocked.clear();
    return true;
}

bool Bot::MineBlockEdge(s32 edge)
{
    if (mIsAe || !mKnow || edge < 0)
    {
        BanEdge(edge);
        return false;
    }
    const NavGraph& nav = mKnow->mNav;
    const NavEdge& e = nav.Edges()[edge];
    const s32 camFrom = nav.CameraOf(nav.Nodes()[e.mFrom].mX, nav.Nodes()[e.mFrom].mY - 5);
    const s32 camTo = nav.CameraOf(nav.Nodes()[e.mTo].mX, nav.Nodes()[e.mTo].mY - 5);
    std::vector<u32> bombs;
    for (const Entity& bomb : mWorld.mEntities)
    {
        const s32 cam = nav.CameraOf(bomb.CentreX(), bomb.mY2 - 5);
        if (bomb.mKind == EntityKind::eMovingBomb && !bomb.mGone && mWorld.Switch(bomb.mSwitch) == 0 && bomb.mHalf == nav.Nodes()[e.mFrom].mHalf && (cam == camFrom || cam == camTo))
        {
            bombs.push_back(bomb.mId);
        }
    }
    if (bombs.empty())
    {
        BanEdge(edge);
        return false;
    }
    Log("the way " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + " -> " + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + " wants the " +
        std::to_string(bombs.size()) + " flying mines of its screen gone");
    mKnow->mMineBlocked[edge] = bombs;
    return true;
}

// AO: a fall down to within three cells (and one) of a bird portal of his that isn't open: landing there its doves fly off,
// and it is gone (AO BirdPortal::IsScaredAway, 75 off). A walk there is chanted open first (GoToTask); a fall can't be
// stopped. The Stock Yards' way back, path 2: off the floor's end at 1464,315 he landed at 1514,722, 74 off the portal of
// 1590, and it was gone; the hoist down at 1464 lands out of its reach. (Kept from both the plan (Bot's domain) and the
// ways (EdgeCostFn).)
bool Bot::FallScaresPortal(const NavGraph& nav, const World& world, const NavEdge& e, const std::set<s32>* let, bool* dear)
{
    // (AE, in a run that saves Mudokons: any way at all from out of the reach of the doves of a Mudokons' bird portal that wait
    // for the chant into it (World::mPortalsIdle, BirdPortal::IsScaredAway: under 75 off, within 30 of their floor). Necrum's
    // path 2, Secret 11: down from 1912,1640 to 1937,1780 by the portal of 1912 for the UXBs, its doves flew off, and the
    // Mudokons were chanted for in vain. The guide comes onto that floor from the right and chants from right of the drill.)
    // (only a way down, more than 30 lower, that he can't take back: along a floor or up, he goes on off the screen and
    // back, and the doves are there again. The Mines' path 4: the walk along 1500 past the portal of 1812 and the one
    // along 980 past the portal of 3437 are the only ways on, and refused they cut the path in two.)
    if (nav.Input().mIsAe && nav.Input().mSaves)
    {
        const NavNode& to = nav.Nodes()[e.mTo];
        const NavNode& from = nav.Nodes()[e.mFrom];
        const s32 scale = to.mHalf ? 2 : 1;
        // (and from a floor he was left on with no way on but such a one, PathKnowledge::mDovesLet: down there all the
        // same, and the doves are brought back later. The Mines' path 4: the ledge of 1837..2062,1400, whose fall and hoist
        // down by the portal of 1812,1500 are its ways off but back past the drills; he died there 175 times.)
        if ((to.mY - from.mY) * scale <= 30 || (let && let->count(from.mLine) != 0))
        {
            return false;
        }
        for (const RockAt& doves : world.mPortalsIdle)
        {
            const bool toIn = doves.mHalf == to.mHalf && std::abs(to.mX - doves.mX) * scale < 75 && std::abs(to.mY - doves.mY) * scale < 30;
            const bool fromIn = doves.mHalf == from.mHalf && std::abs(from.mX - doves.mX) * scale < 75 && std::abs(from.mY - doves.mY) * scale < 30;
            // (but a teleporter's to a floor with another teleporter on it that leads off it: a way he takes back, as a
            // walk. Bonewerkz' Secret 22: the lever's of 808,328 to 1062,460, by the portal of 1087, whose plate of 862 sends
            // him up to 1062,359; refused, the rescue waited on the raid's cell for 12,000 frames.)
            bool back = false;
            for (const NavEdge& o : toIn && !fromIn && e.mKind == EdgeKind::eTeleport ? nav.Edges() : NoneOf<NavEdge>())
            {
                back = back || (o.mKind == EdgeKind::eTeleport && nav.Nodes()[o.mFrom].mLine == to.mLine && nav.Nodes()[o.mTo].mLine != to.mLine);
            }
            // (dear then, for whoever asks: the doves fly off all the same, and the way back onto the screen for them is had
            // otherwise where there is one)
            if (toIn && !fromIn && back && dear)
            {
                *dear = true;
            }
            if (toIn && !fromIn && !back)
            {
                return true;
            }
        }
        return false;
    }
    // (AO: a hoist up or down that puts him within reach of the doves of a bird portal, AoDovesScared, when another hoist
    // between the same two floors doesn't. RuptureFarms' return path 15: back up from 7508,1175 to 7508,793, 37 off the
    // portal of 7471, after the two rescues below; its doves flew off and that portal was the only way out. The hoist at 7558
    // lands 87 off it. Open too: the way into it is from out of its doves' reach (NavGraph), and from 7508 back over the hole
    // to 7558 he turned back every time.)
    if (!nav.Input().mIsAe && (e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eHoistDown))
    {
        // (a Mudokons' bird portal too, World's: the same doves. The Rupture Farms return's path 16, the portal of 3624.)
        const auto scares = [&nav, &world](const NavEdge& h)
        {
            const NavNode& to = nav.Nodes()[h.mTo];
            const NavNode& from = nav.Nodes()[h.mFrom];
            for (const NavFeature& portal : nav.Input().mFeatures)
            {
                if (portal.mKind != FeatureKind::ePortal || portal.mHalf != to.mHalf || !Domain::AoDovesScared(to.mX, to.mY, portal.mX1, portal.mY2, to.mHalf) ||
                    Domain::AoDovesScared(from.mX, from.mY, portal.mX1, portal.mY2, from.mHalf))
                {
                    continue;
                }
                return true;
            }
            for (const Entity& portal : nav.Input().mSaves && Domain::MudokonLeft(world) ? world.mEntities : NoneOf<Entity>())
            {
                if (portal.mKind == EntityKind::eBirdPortal && !portal.mGone && portal.mHalf == to.mHalf && Domain::AoDovesScared(to.mX, to.mY, portal.mX1, portal.mY2, to.mHalf) &&
                    !Domain::AoDovesScared(from.mX, from.mY, portal.mX1, portal.mY2, from.mHalf))
                {
                    return true;
                }
            }
            return false;
        };
        if (!scares(e))
        {
            return false;
        }
        // (or from a floor level with it on its screen that a way goes straight onto from it: the Rupture Farms return's path
        // 16, down from 3562,1174 to 3562,1276, 62 off the portal of 3624: its doves flew off every time, and the way back down
        // landed there again. The guide jumps the gap to the left floor and comes down by the hoist of 3462 out of their reach.)
        const s32 fromLine = nav.Nodes()[e.mFrom].mLine;
        const NavNode& eFrom = nav.Nodes()[e.mFrom];
        std::set<s32> levelLines{fromLine};
        for (const NavEdge& j : nav.Edges())
        {
            const NavNode& jFrom = nav.Nodes()[j.mFrom];
            const NavNode& jTo = nav.Nodes()[j.mTo];
            if (jFrom.mLine == fromLine && jTo.mLine != fromLine && jTo.mHalf == eFrom.mHalf && std::abs(jTo.mY - eFrom.mY) <= 5 &&
                nav.CameraOf(jTo.mX, jTo.mY - 5) == nav.CameraOf(eFrom.mX, eFrom.mY - 5))
            {
                levelLines.insert(jTo.mLine);
            }
        }
        for (const NavEdge& o : nav.Edges())
        {
            // (the same floor he leaves, and up or down to the same height on the same screen: there 7508,793 and 7558,793 are
            // two floors either side of the hole, hopped between)
            const NavNode& oTo = nav.Nodes()[o.mTo];
            const NavNode& eTo = nav.Nodes()[e.mTo];
            if (&o != &e && o.mKind == e.mKind && levelLines.count(nav.Nodes()[o.mFrom].mLine) != 0 && oTo.mHalf == eTo.mHalf && std::abs(oTo.mY - eTo.mY) <= 5 &&
                nav.CameraOf(oTo.mX, oTo.mY - 5) == nav.CameraOf(eTo.mX, eTo.mY - 5) && !scares(o))
            {
                return true;
            }
        }
        return false;
    }
    if (nav.Input().mIsAe || e.mKind != EdgeKind::eFall)
    {
        return false;
    }
    const NavNode& to = nav.Nodes()[e.mTo];
    const NavNode& from = nav.Nodes()[e.mFrom];
    if (std::abs(from.mY - to.mY) <= 30)
    {
        return false;
    }
    for (const NavFeature& portal : nav.Input().mFeatures)
    {
        const s32 px = (portal.mX1 + portal.mX2) / 2;
        const s32 near = (to.mHalf ? 38 : 76) + NavGraph::GridStep(to.mHalf);
        if (portal.mKind != FeatureKind::ePortal || portal.mHalf != to.mHalf || std::abs(portal.mY2 - to.mY) > 30 || std::abs(px - to.mX) >= near)
        {
            continue;
        }
        bool open = false;
        for (const RockAt& at : world.mPortalsOpen)
        {
            open = open || (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 120);
        }
        if (!open)
        {
            return true;
        }
    }
    return false;
}

// The cells of a running jump's run-up (from where it starts to where it takes off, NavEdge::mX) that are out in the
// open on a screen where an awake Slig walks that floor (one that shoots at once at what it sees)
s32 Bot::OpenRunUnderSligs(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const s32 takeoff = e.mX != 0 ? e.mX : from.mX;
    const s32 lo = std::min(from.mX, takeoff);
    const s32 hi = std::max(from.mX, takeoff);
    s32 open = 0;
    for (const NavNode& n : nav.Nodes())
    {
        if (n.mLine != from.mLine || n.mX < lo || n.mX > hi || n.mHidden || n.mHiddenStill)
        {
            continue;
        }
        const s32 cam = nav.CameraOf(n.mX, n.mY - 5);
        for (const SligAt& slig : world.mSligs)
        {
            if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == n.mHalf && std::abs(slig.mY - n.mY) <= 30 && slig.mSightDelay < World::kOutrunDelay && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
            {
                open++;
                break;
            }
        }
    }
    return open;
}

// AE: a node on the screen of a bird portal (one of the map's: its doves are only there while that screen is shown)
bool Bot::OntoDovesScreen(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    const s32 cam = nav.CameraOf(n.mX, n.mY - 5);
    for (const Entity& portal : world.mEntities)
    {
        if (portal.mKind == EntityKind::eBirdPortal && !portal.mGone && nav.CameraOf(portal.CentreX(), portal.mY2 - 5) == cam)
        {
            return true;
        }
    }
    return false;
}

// AE: a node in a shadow on a floor an awake Slig walks on its screen, whose beat as watched ends within 40 of it
bool Bot::BeatEndsBy(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    if (!n.mHidden && !n.mHiddenStill)
    {
        return false;
    }
    const s32 cam = nav.CameraOf(n.mX, n.mY - 5);
    for (const SligAt& slig : world.mSligs)
    {
        if (slig.mAsleep || slig.mPossessed || slig.mHalf != n.mHalf || std::abs(slig.mY - n.mY) > 30 || nav.CameraOf(slig.mX, slig.mY - 5) != cam || slig.mBeatMax <= slig.mBeatMin)
        {
            continue;
        }
        if (std::abs(slig.mBeatMin - n.mX) <= 40 || std::abs(slig.mBeatMax - n.mX) <= 40 || (n.mX > slig.mBeatMin && n.mX < slig.mBeatMax))
        {
            return true;
        }
    }
    return false;
}

std::vector<s32> Bot::OpenSligKey(const World& world, const NavNode& to)
{
    std::vector<s32> key;
    const s32 scale = to.mHalf ? 2 : 1;
    for (std::size_t i = 0; i < world.mSligs.size(); i++)
    {
        const SligAt& s = world.mSligs[i];
        if (!s.mAsleep && !s.mPossessed && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) * scale <= 45)
        {
            key.push_back(s.mId != 0 ? static_cast<s32>(s.mId) : (1 << 20) + static_cast<s32>(i));
        }
    }
    std::sort(key.begin(), key.end());
    return key;
}

Bot::NoWindowStops Bot::NoWindowStopsNow(const NavGraph& nav, const World& world, const NavEdge& e, s32 x, s32 y)
{
    NoWindowStops s;
    s.mSligs = OpenSligKey(world, nav.Nodes()[static_cast<std::size_t>(e.mTo)]);
    s.mSwitches.assign(world.mSwitches, world.mSwitches + 256);
    s.mItems = world.mRocks + world.mAeThrowablesOut;
    s.mAbeX = x;
    s.mAbeY = y;
    return s;
}

bool Bot::NoWindowMarkHolds(const std::map<std::pair<s32, s32>, NoWindowStops>& marks, const NavGraph& nav, const World& world, const NavEdge& e, s32 x, s32 y)
{
    const auto it = marks.find({e.mFrom, e.mTo});
    return it != marks.end() && it->second.Holds(NoWindowStopsNow(nav, world, e, x, y));
}

void Bot::MarkNoWindow(const NavEdge& e)
{
    mNoWindow[{e.mFrom, e.mTo}] = NoWindowStopsNow(mKnow->mNav, mWorld, e, mAbe.mX, mAbe.mY);
}

NavGraph::EdgeCost Bot::EdgeCostFn(bool pastScrabs, bool inTheOpen, bool pastFacing) const
{
    const PathKnowledge* know = mKnow;
    const World* world = &mWorld;
    const std::set<s32>* only = &mOnlyEdges;
    const bool timedRun = TimedRunOn();
    const s32 abeX = mAbe.mX;
    const s32 dangerLet = mAbe.mFrame <= mDangerLetUntil && mDangerLetUntil <= mAbe.mFrame + 10 ? mDangerLet : 0;
    // (switches that keep turning over by themselves, or that an angry Mudokon at the lever turns over as he comes
    // near: what they shut is no bar, it is crossed just after they shut, GoToTask. Zulag 1's trap doors.)
    std::set<s32> cycling;
    // (a switch with no flips seen cycles only through a zone he is in)
    std::array<bool, 256> zoneHere{};
    if (SavesMudokons() && mKnow && IsAe())
    {
        zoneHere = ZonesOver(mKnow->mNav.Input(), mAbe.mX, mAbe.mY);
    }
    for (s32 i = 2; i < 256; i++)
    {
        if (mSwitchFlips[i].empty() && !zoneHere[static_cast<std::size_t>(i)])
        {
            continue;
        }
        if (SwitchCycles(i, nullptr))
        {
            cycling.insert(i);
        }
    }
    for (const Entity& lever : mWorld.mEntities)
    {
        for (const Entity& mud : lever.mKind == EntityKind::eLever ? mWorld.mEntities : NoneOf<Entity>())
        {
            if (mud.mKind == EntityKind::eMudokon && !mud.mGone && Domain::AngryWorker(mud) && std::abs((mud.mLive ? mud.mLiveX : mud.CentreX()) - lever.CentreX()) < 60 && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - lever.mY2) < 40)
            {
                cycling.insert(lever.mSwitch);
            }
        }
    }
    const s32 fleeEdge = mFleeEdge >= 0 && mAbe.mFrame - mFleeFrame < 300 && mFleeEdge < static_cast<s32>(know->mNav.Edges().size()) ? mFleeEdge : -1;
    // (the power to go unseen in hand makes a Scrab's floor a way like any other, unless it is kept for a step of
    // the plan that is not at hand yet)
    const bool charged = !(mInvisSaved && !mInvisChantNow);
    const bool chanted = mChargeFrame != 0 && mAbe.mFrame - mChargeFrame < 60;
    // (unseen for a crossing over a floor Sligs watch: the quick ways are the cheap ones)
    const bool unseenRun = mWorld.mInvisible && InvisRun();
    // A floor Sligs watch is kept off for the power to go unseen only where that power can be had first: a
    // lock that gives it, got to with no watched floor on the way. Where every such lock is past the Sligs
    // they are got by as anywhere else, behind their backs. The Barracks' path 9 (the trophy room): its three
    // ghost locks are at the far end, past the three Sligs by the door.
    bool powerFirst = mWorld.mInvisible || mWorld.mInvisCharge || mWorld.mInvisComing;
    if (!powerFirst && mOnlyEdges.empty())
    {
        const NavGraph& nav = know->mNav;
        std::vector<s32> locks;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eSlapLock && e.mInputs[0] > 0)
            {
                locks.push_back(Domain::UseNode(nav, e, nullptr));
            }
        }
        const s32 start = locks.empty() ? -1 : nav.NodeAt(mAbe.mX, mAbe.mY, mAbe.mHalfScale, 12);
        if (start >= 0)
        {
            std::vector<char> seen(nav.Nodes().size(), 0);
            std::vector<s32> open{start};
            seen[start] = 1;
            while (!open.empty() && !powerFirst)
            {
                const s32 at = open.back();
                open.pop_back();
                powerFirst = std::find(locks.begin(), locks.end(), at) != locks.end();
                const NavNode& from = nav.Nodes()[at];
                for (s32 k = 0; k < from.mEdgeCount; k++)
                {
                    const NavEdge& e = nav.Edges()[from.mFirstEdge + k];
                    const NavNode& to = nav.Nodes()[e.mTo];
                    s32 sw = 0;
                    s32 value = 0;
                    if (seen[e.mTo] || know->mBannedEdges.count(from.mFirstEdge + k) || (nav.Condition(e, &sw, &value) && mWorld.Switch(sw) != value) ||
                        (Domain::SligWatched(nav, mWorld, to.mX, to.mY, to.mHalf) && !Domain::SligWatched(nav, mWorld, from.mX, from.mY, from.mHalf)))
                    {
                        continue;
                    }
                    seen[e.mTo] = 1;
                    open.push_back(e.mTo);
                }
            }
        }
        else
        {
            powerFirst = !locks.empty();
        }
    }
    // Where flying Sligs that are about fly (the boxes of their tracks): a climb that ends hung from a ledge by
    // one is dear, he is still there for a second with it over him. The Barracks' path 14: up to the ledge at
    // 787,1420, at the end of the track of the one from the spawner at 775, he was bombed; the way under that
    // ledge is rolled.
    std::vector<std::array<s32, 5>> flierBoxes;
    for (const FlierAt& f : mWorld.mFliers)
    {
        s32 x1 = 0;
        s32 y1 = 0;
        s32 x2 = 0;
        s32 y2 = 0;
        if (Domain::FlierTrack(know->mNav.Input(), f.mX, f.mY - 15, x1, y1, x2, y2, nullptr, nullptr, 3))
        {
            flierBoxes.push_back({x1, y1, x2, y2, f.mHalf ? 1 : 0});
        }
    }
    // (and of the ones spawners that are on have let out, whose screens have not been seen yet: decided a screen
    // off, the jump to that ledge was under way before the flying Slig there was to be seen)
    for (const Entity& spawner : mWorld.mEntities)
    {
        s32 x1 = 0;
        s32 y1 = 0;
        s32 x2 = 0;
        s32 y2 = 0;
        if (spawner.mKind == EntityKind::eFlierSpawner && spawner.mSwitch > 1 && mWorld.Switch(spawner.mSwitch) != 0 && mWorld.mNoFlier.count(spawner.mId) == 0 &&
            Domain::FlierTrack(know->mNav.Input(), spawner.CentreX(), (spawner.mY1 + spawner.mY2) / 2, x1, y1, x2, y2, nullptr, nullptr, 3))
        {
            flierBoxes.push_back({x1, y1, x2, y2, spawner.mHalf ? 1 : 0});
        }
    }
    // (which of the reasons below ruled the last edge out, by its line here: for the log of a way not found)
    s32* refused = &mRefusedAt;
    // (the floors a lift is kept at for a summoned Glukkon whose errand is still to come: not ridden away from by Abe.
    // Zulag 1: brought down for the third one, he rode it back up as his way to where he takes it over.)
    std::vector<s32> keepLiftAt;
    for (const std::string& step : mWorld.mGlukkonSpawn.empty() ? NoneOf<std::string>() : mKeptPlan)
    {
        if (step.find("with the Glukkon") != std::string::npos || step.find("Slig under it") != std::string::npos)
        {
            for (const GlukkonSpawn& spawn : mWorld.mGlukkonSpawn)
            {
                keepLiftAt.push_back(spawn.mY);
            }
            break;
        }
    }
    // (and the lifts at a stop the plan needs them at: mPlanLiftStops, AO only)
    std::vector<s32> keepShafts;
    for (const s32 stop : mIsAe || !know ? std::vector<s32>{} : mPlanLiftStops)
    {
        if (stop < 0 || stop >= static_cast<s32>(know->mNav.Input().mFeatures.size()))
        {
            continue;
        }
        const NavFeature& f = know->mNav.Input().mFeatures[stop];
        for (const NavNode& n : know->mNav.Nodes())
        {
            if (n.mLiftStop == stop)
            {
                if (mWorld.LiftAtStop(f.mX1, f.mX2, n.mY, f.mA != 0))
                {
                    keepShafts.push_back(stop);
                }
                break;
            }
        }
    }
    // (the Sligs whose beat never leaves his screen, with its ends: Zulag 9's landings onto such a beat)
    std::vector<std::array<s32, 4>> stayers;
    for (const SligAt& slig : mWorld.mSligs)
    {
        s32 lo = 0;
        s32 hi = 0;
        if (!slig.mAsleep && !slig.mPossessed && mKnow && BeatStaysOnScreen(slig) && BeatOf(slig, lo, hi))
        {
            stayers.push_back({lo, hi, slig.mY, slig.mHalf ? 1 : 0});
        }
    }
    // (and by the map's bounds for them: a short beat is not told from watching. Zulag 9's first screen, 512..576.)
    for (const Entity& ent : mKnow ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (ent.mKind == EntityKind::eSlig && !ent.mGone && ent.mSwitch <= 1 && ent.mState != 1 && ent.mBeatMax > ent.mBeatMin &&
            mKnow->mNav.CameraOf(ent.mBeatMin, ent.mY2 - 5) == mKnow->mNav.CameraOf(ent.mBeatMax, ent.mY2 - 5))
        {
            stayers.push_back({ent.mBeatMin, ent.mBeatMax, ent.mY2, ent.mHalf ? 1 : 0});
        }
    }
    // The beast he rides (AO's Elum): got on where it is (Domain::MountFrom), called over to him at a walk's 9 frames a
    // cell (GoToTask::MountStep)
    const s32 mountX = mWorld.mMount.mX;
    // (on foot into the open in front of a still background Slig, too wide to run across before it shoots: Domain::ZSights)
    const std::vector<Domain::ZSight> sights = mKnow ? Domain::ZSights(mKnow->mNav, mWorld) : std::vector<Domain::ZSight>{};
    // (AO: the switches of the Sligs that walk a floor of one screen in pairs, GameView's MarkAoSligPairs: their stretch is
    // walked dearly with them alive, as Domain plans it (kSligPairWalkCost). The Stock Yards' path 1, the pair of
    // 1289..1639,796 on the only way to the exit: planned through, the way there was refused, "no route", and he stood on
    // the floor of the woken Slig at 4586,218 until it came back and shot him.)
    std::set<s32> sligPairs;
    for (const Entity& slig : !mIsAe && mKnow ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone)
        {
            continue;
        }
        for (const Entity& other : mWorld.mEntities)
        {
            if (&other != &slig && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf && std::abs(other.mY2 - slig.mY2) <= 10 &&
                other.CentreX() / mKnow->mNav.Input().mCamW == slig.CentreX() / mKnow->mNav.Input().mCamW && other.mY2 / mKnow->mNav.Input().mCamH == slig.mY2 / mKnow->mNav.Input().mCamH)
            {
                sligPairs.insert(World::HazardSwitch(slig.mId));
            }
        }
    }
    // AO: a Scrab that waits before it strikes (ScrabReaches leaves those out: they are timed or run from), after him
    // and stood still facing a wall or a ceiling too low for it on its floor: it was stopped there, and it stays so,
    // facing that way, while he is anywhere about. It has him at once by it, its wait spent, so the cells by it are not
    // gone to from elsewhere; a way round is. The Scrabanian Temple's path 2 (the guide's door #1): after the torch's
    // lever at 1589,798 the Scrab stood at 1489 by the low way of 1514..1564, and had him at the hoist of 1514 on the
    // way to the bells 54 times in a run. Round by the hoist at 340 and the ledges of 706 and 698 he got there with no
    // death: "climb where you see the falling debris. Hang from the ledge until the Scrab moves to the right then climb
    // up and run to the right jumping and grabbing the ledge". (Not by where he is: worked out from him, the cells
    // were left out near it and not far off, and he went to and fro between the two ways for good.)
    std::vector<std::array<s32, 3>> guards;
    for (const ScrabAt& scrab : mIsAe || !mKnow ? NoneOf<ScrabAt>() : mWorld.mScrabs)
    {
        const Entity* en = scrab.mId != 0 ? mWorld.Find(scrab.mId) : nullptr;
        const bool stood = scrab.mMotion == 0 || scrab.mMotion == 26 || scrab.mMotion == 122;
        if (!en || en->mInputs[0] < 30 || !scrab.mChasing || !stood || scrab.mPossessed || scrab.mFighting)
        {
            continue;
        }
        const NavGraph& nav = mKnow->mNav;
        const s32 step = NavGraph::GridStep(scrab.mHalf);
        const s32 dir = scrab.mFacesLeft ? -1 : 1;
        bool stopped = Domain::WallBetween(nav, scrab.mX, scrab.mX + dir * 4 * step, scrab.mY, scrab.mHalf);
        for (s32 k = 1; k <= 3 && !stopped; k++)
        {
            const s32 n = nav.NodeAt(scrab.mX + dir * k * step, scrab.mY, scrab.mHalf, 10);
            stopped = n >= 0 && nav.Nodes()[n].mLow;
        }
        if (stopped)
        {
            guards.push_back({scrab.mX, scrab.mY, scrab.mHalf ? 1 : 0});
        }
    }
    // (AE, with lifts called back with their levers here, World::mCallLifts: onto a stop of a lift's mover with the lift there is
    // open whichever way the mover's switch is, as Domain has it)
    const bool callLifts = mIsAe && know && know->mCallLifts;
    const bool savesAe = mIsAe && SavesMudokons();
    const auto firstBase = [savesAe, refused, know, world, only, pastScrabs, charged, chanted, unseenRun, powerFirst, pastFacing, flierBoxes, timedRun, fleeEdge, dangerLet, abeX, cycling, keepLiftAt, keepShafts, stayers, mountX, sights, sligPairs, guards, callLifts](const NavEdge& e) -> s32
    {
        const s32 idx = static_cast<s32>(&e - know->mNav.Edges().data());
        if (know->mBannedEdges.count(idx))
        {
            *refused = __LINE__;
            return -1;
        }
        // AO: a running jump that catches a rim only where the plain jump to that cell lands by a Slig, before the rules below that
        // make a way cheap or dear for what is after him (they overrode a price once and left c122 stuck)
        if (!GoToTask::CatchingRunJumpWanted(know->mNav, *world, e))
        {
            *refused = __LINE__;
            return -1;
        }
        // AE, saving Mudokons: a running jump up to a ledge whose run-up goes along a floor awake Sligs walk, out in
        // the open on their screen for two cells or more (one, up onto the screen of a bird portal): not taken. The run
        // is heard and seen; the way is from shadow to shadow behind their backs and up from the last one (GoToTask). FeeCo's path 1, Secret 18: from the shadow
        // at 2362,980 run along under the three Sligs to the ledge at 2737,920, shot every time; "sneak to the next
        // box when the way is clear ... sneak to the shadow under the ledge and climb up". From 2637, a cell of run-up
        // by the Slig at 2662: up, but it had shot, and a shot scares a portal's doves off (BirdPortal::VUpdate), so
        // the Mudokons were chanted for in vain. (The way back out is such a jump, from the middle box's shadow at
        // 2462: "quickly run, jump and hoist to safety while all of the Sligs' backs are turned".)
        // And up a hoist out of a shadow that a Slig's beat ends within a cell and a half of: dear. Waited for there, the
        // Slig comes up to him (the left box's shadow at 2362,980, the beat's end at 2387: 42 deaths). Dearer than the
        // jump from the middle box with the orb's 4000 on it.
        if (savesAe && e.mKind == EdgeKind::eHoistUp && !world->mInvisible && BeatEndsBy(know->mNav, *world, e.mFrom))
        {
            return e.mCost + 6000;
        }
        if (savesAe && e.mKind == EdgeKind::eRunJump && know->mNav.Nodes()[e.mTo].mY < know->mNav.Nodes()[e.mFrom].mY - 20 && !world->mInvisible && OpenRunUnderSligs(know->mNav, *world, e) >= (OntoDovesScreen(know->mNav, *world, e.mTo) ? 1 : 2))
        {
            *refused = __LINE__;
            return -1;
        }
        // (AO: no fall down to within three cells of a bird portal of his that isn't open, FallScaresPortal)
        if (FallScaresPortal(know->mNav, *world, e, &know->mDovesLet))
        {
            *refused = __LINE__;
            return -1;
        }
        // (AE, saving them: a hop over a scrap of floor, NavEdge::mOverScrap, only once the Mudokons of the floor it lands on are
        // saved: before, they are chanted for from above. The Barracks' path 5, Secret 19, off 3137,2180 to 3237,2300 by the
        // pair of 3237: taken to lead them, he waited on the flying mines for the hop, and the moving bomb of their floor's
        // track got one first, every try (bk/runs/b5/b5_v117). Chanted for from 3137, they were saved at once.)
        if (savesAe && e.mOverScrap)
        {
            const NavNode& to = know->mNav.Nodes()[e.mTo];
            for (const Entity& m : world->mEntities)
            {
                if (m.mKind == EntityKind::eMudokon && !m.mGone && m.mHalf == to.mHalf && std::abs((m.mLive ? m.mLiveY : m.mY2) - to.mY) <= 12 && std::abs((m.mLive ? m.mLiveX : m.CentreX()) - to.mX) < 300)
                {
                    *refused = __LINE__;
                    return -1;
                }
            }
        }
        // (AO: one the flying mines leave no time for, while they are about: Bot::MineBlockEdge)
        const auto mined = know->mMineBlocked.find(idx);
        if (mined != know->mMineBlocked.end())
        {
            for (const u32 id : mined->second)
            {
                const Entity* bomb = world->Find(id);
                if (bomb && world->Switch(bomb->mSwitch) == 0)
                {
                    *refused = __LINE__;
                    return -1;
                }
            }
        }
        if (e.mKind == EdgeKind::eMount)
        {
            if (Domain::MountFrom(know->mNav, *world, e.mFrom) != 0)
            {
                *refused = __LINE__;
                return -1;
            }
            return e.mCost + std::abs(know->mNav.Nodes()[e.mFrom].mX - mountX) * 9 / NavGraph::GridStep(false);
        }
        // (the jump at a hoist a run from a Slog was sent to, MakeSlogFlee: before all that follows, which is for
        // ways taken with time in hand)
        // (any running jump to where that one goes: he is cells on from where it was found by the time it is taken)
        if (fleeEdge >= 0 && e.mKind == EdgeKind::eRunJump && e.mTo == know->mNav.Edges()[fleeEdge].mTo)
        {
            return 20;
        }
        // At a run from Slogs: not down onto their floor right by one of them (he has just come up off it), where
        // there is a way down further from them. Bonewerkz' Executive Office: off the platform of 1637 by its far
        // end, "jump over him and keep going", and not back down the hoist he came up.
        if (world->mFleeing && know->mNav.Nodes()[e.mTo].mY > know->mNav.Nodes()[e.mFrom].mY + 20)
        {
            for (const SlogAt& slog : world->mSlogs)
            {
                if ((!slog.mAsleep || slog.mWaking) && std::abs(slog.mY - know->mNav.Nodes()[e.mTo].mY) <= 30 && std::abs(slog.mX - know->mNav.Nodes()[e.mTo].mX) < 150)
                {
                    return e.mCost + 5000;
                }
            }
        }
        // (and at a run from Slogs the running jump off a floor's end down past what is under it is the way down:
        // NavGraph::kRunDownCost)
        // (only off a floor a drill is on its way along: where nothing drives him on, the drop and the hop are the
        // ways down as ever. In Bonewerkz' first boiler he was off the ledge's far end by this jump with the Slogs
        // still alive under it, fifty-three deaths.)
        if (world->mFleeing && e.mKind == EdgeKind::eRunJump && e.mCost == NavGraph::kRunDownCost)
        {
            const NavNode& off = know->mNav.Nodes()[e.mFrom];
            for (const SweepAt& sweep : world->mSweeps)
            {
                if (sweep.mHalf == off.mHalf && sweep.Hits(0, 250, off.mX - 12, off.mY - (off.mHalf ? 30 : 60), off.mX + 12, off.mY))
                {
                    return 20;
                }
            }
        }
        if (!only->empty() && !only->count(idx))
        {
            *refused = __LINE__;
            return -1;
        }
        // A jump or a drop that ends on a screen where a Slig is awake under a security orb (it is not
        // to be taken over, and it turns to what it hears): dear, so that the quiet way down into a shadow is
        // the one gone. (FeeCo's Executive Offices: "lower yourself down when the bottom Slig is facing right".
        // Hopped off the ledge, he was shot from the one above as he landed.)
        // Through an open gate on a floor Sligs walk under a security orb, from their side to the side its lever is
        // on: dear (as the plan has it, Domain: the way to that lever is one that comes down beside it)
        if (know->mNav.Input().mIsAe && (e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll) && !world->mInvisible)
        {
            const NavGraph& graph = know->mNav;
            const NavNode& from = graph.Nodes()[e.mFrom];
            const NavNode& to = graph.Nodes()[e.mTo];
            for (const NavFeature& gate : graph.Input().mFeatures)
            {
                if (gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mBeam || gate.mStartClosed || gate.mSwitch <= 1 || gate.mA != 0 || gate.mHalf != from.mHalf || std::abs(gate.mY1 - from.mY) > 10 ||
                    std::abs(to.mY - from.mY) > 10 || world->Switch(gate.mSwitch) != 0)
                {
                    continue;
                }
                const s32 gx = (gate.mX1 + gate.mX2) / 2;
                if (std::abs(from.mX - gx) > 40)
                {
                    continue;
                }
                const s32 cam = graph.CameraOf(gx, from.mY - 5);
                bool orb = false;
                bool sligs = false;
                bool lever = false;
                s32 leverX = 0;
                for (const Entity& en : world->mEntities)
                {
                    orb = orb || (en.mKind == EntityKind::eSecurityOrb && !en.mGone && graph.CameraOf(en.mX1, en.mY1) == cam);
                    if (en.mKind == EntityKind::eLever && en.mSwitch == gate.mSwitch && std::abs(en.mY2 - from.mY) <= 30)
                    {
                        lever = true;
                        leverX = en.CentreX();
                    }
                }
                for (const SligAt& sl : world->mSligs)
                {
                    sligs = sligs || (!sl.mAsleep && !sl.mPossessed && sl.mHalf == from.mHalf && std::abs(sl.mY - from.mY) <= 30 && graph.CameraOf(sl.mX, sl.mY - 5) == cam);
                }
                if (orb && sligs && lever && (from.mX - gx) * (leverX - gx) <= 0 && (to.mX - gx) * (leverX - gx) > 0)
                {
                    return e.mCost + 3000;
                }
            }
        }
        // (AE's only: AO's Rupture Farms was four deaths the worse with it)
        if (know->mNav.Input().mIsAe && (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eRunJump))
        {
            const NavGraph& graph = know->mNav;
            const NavNode& to = graph.Nodes()[e.mTo];
            const s32 cam = graph.CameraOf(to.mX, to.mY - 5);
            bool orb = false;
            for (const Entity& o : world->mEntities)
            {
                orb = orb || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && graph.CameraOf(o.mX1, o.mY1) == cam);
            }
            bool slig = false;
            for (const SligAt& sl : world->mSligs)
            {
                slig = slig || (!sl.mAsleep && !sl.mPossessed && sl.mHalf == to.mHalf && graph.CameraOf(sl.mX, sl.mY - 5) == cam);
            }
            // (into a shadow too: he is seen in the air, and heard as he lands)
            // (where there is a quiet way down to that floor close by: a hoist to be let down by, within three cells
            // of where this leaves its floor. With none the jump is the way, as in Bonewerkz' rock sack room,
            // which was twelve deaths and no plan with this for every jump.)
            bool quiet = false;
            const NavNode& off = graph.Nodes()[e.mFrom];
            for (std::size_t n = 0; orb && slig && !quiet && n < graph.Nodes().size(); n++)
            {
                const NavNode& near = graph.Nodes()[n];
                if (near.mLine != off.mLine || std::abs(near.mX - off.mX) > 3 * NavGraph::GridStep(off.mHalf))
                {
                    continue;
                }
                for (s32 k = 0; k < near.mEdgeCount; k++)
                {
                    const NavEdge& down = graph.Edges()[near.mFirstEdge + k];
                    quiet = quiet || (down.mKind == EdgeKind::eHoistDown && std::abs(graph.Nodes()[down.mTo].mY - to.mY) <= 10);
                }
            }
            // (or a hoist that comes up or down onto the very floor this ends on: the running jump across to the
            // ledge at 1737,1400 there, which the hoist under it leads up to from the shadow)
            for (std::size_t k = 0; orb && slig && !quiet && k < graph.Edges().size(); k++)
            {
                const NavEdge& hoist = graph.Edges()[k];
                quiet = (hoist.mKind == EdgeKind::eHoistUp || hoist.mKind == EdgeKind::eHoistDown) && graph.Nodes()[hoist.mTo].mLine == to.mLine;
            }
            // (and only on a screen with shadows on the floor it ends on: there the way is from shadow to shadow.
            // Without this Bonewerkz' rock sack room was twelve deaths and no plan.)
            bool shadows = false;
            for (std::size_t n = 0; orb && slig && quiet && !shadows && n < graph.Nodes().size(); n++)
            {
                const NavNode& sh = graph.Nodes()[n];
                shadows = sh.mHidden && sh.mHalf == to.mHalf && graph.CameraOf(sh.mX, sh.mY - 5) == cam;
            }
            quiet = quiet && shadows;
            // (not the drop that comes down beside the lever of an open gate across that floor: that is the way to
            // shut the gate on them, timed by GoToTask)
            for (const NavFeature& gate : graph.Input().mFeatures)
            {
                if (!quiet || gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mBeam || gate.mStartClosed || gate.mSwitch <= 1 || gate.mHalf != to.mHalf || std::abs(gate.mY1 - to.mY) > 30 || world->Switch(gate.mSwitch) != 0)
                {
                    continue;
                }
                const s32 gx = (gate.mX1 + gate.mX2) / 2;
                for (const Entity& en : world->mEntities)
                {
                    if (en.mKind == EntityKind::eLever && en.mSwitch == gate.mSwitch && std::abs(en.mY2 - to.mY) <= 30 && (en.CentreX() - gx) * (to.mX - gx) > 0 && std::abs(to.mX - gx) <= 150)
                    {
                        quiet = false;
                    }
                }
            }
            if (orb && slig && quiet && !world->mInvisible)
            {
                return e.mCost + 4000;
            }
        }
        // Running jumps with no stop between: only with a flying Slig about, which gets him where he stops
        // (ridden ones are the only way across the floor between them: NavGraph's ride layer)
        if (e.mX2 != 0 && !know->mNav.Nodes()[e.mFrom].mRide)
        {
            bool flier = false;
            const NavNode& at = know->mNav.Nodes()[e.mFrom];
            for (const FlierAt& f : world->mFliers)
            {
                flier = flier || (f.mHalf == at.mHalf && std::abs(f.mY - at.mY) < 220 && std::abs(f.mX - at.mX) < 1000);
            }
            if (!flier)
            {
                *refused = __LINE__;
                return -1;
            }
        }
        // A running jump begun by a Fleech asleep, with none awake on that screen to get away from: no. The run
        // wakes it: a noise within six cells of it, on the screen shown (Fleech::IncreaseAnger). Measured from where
        // the jump starts, with its run-up: three cells more. (Necrum's path 6: the jumps up to the levers'
        // ledges, new with the stand jumps, woke the one that hangs at 912 in the second room, a cell from the
        // run-up, and had him bitten at the levers of the third: 9 deaths where there were 2. One awake behind a
        // shut door, on another screen, is nothing to run from. The Scrab trial's jump over the pit at 1562,840
        // starts 275 from the one asleep at 1837 and is left alone.)
        if (e.mKind == EdgeKind::eRunJump && !world->mFleechesAsleep.empty() && !world->mInvisible)
        {
            const NavNode& a = know->mNav.Nodes()[e.mFrom];
            const s32 cam = know->mNav.CameraOf(a.mX, a.mY - 5);
            const s32 near = NavGraph::GridStep(a.mHalf) * 9;
            bool asleep = false;
            bool awake = false;
            for (const RockAt& f : world->mFleechesAsleep)
            {
                asleep = asleep || (f.mHalf == a.mHalf && know->mNav.CameraOf(f.mX, f.mY - 5) == cam && std::abs(f.mX - a.mX) < near);
            }
            for (const RockAt& f : world->mFleechesAwake)
            {
                awake = awake || (f.mHalf == a.mHalf && know->mNav.CameraOf(f.mX, f.mY - 5) == cam);
            }
            if (asleep && !awake)
            {
                *refused = __LINE__;
                return -1;
            }
        }
        // Shut now
        s32 condSwitch = 0;
        s32 condValue = 0;
        const auto liftThere = [know, world, &e, &condSwitch]()
        {
            const NavNode& to = know->mNav.Nodes()[e.mTo];
            if (to.mLiftStop < 0 || know->mNav.Nodes()[e.mFrom].mLiftStop >= 0)
            {
                return false;
            }
            const NavFeature& stop = know->mNav.Input().mFeatures[to.mLiftStop];
            return stop.mSwitch == condSwitch && world->LiftAtStop(stop.mX1, stop.mX2, to.mY, stop.mA != 0);
        };
        // (AE, saving them: nor where the lift is at that stop now, whatever its mover's switch says: ridden there with the
        // switch as it was. Bonewerkz' path 3, lift 6 ridden down to 379 with sw5 off: the walk off it and back taken for
        // shut, and the runjump over its shaft for refused with it there, the way left cut off both ways.)
        if (know->mNav.Condition(e, &condSwitch, &condValue) && world->Switch(condSwitch) != condValue && !(condSwitch == dangerLet && dangerLet != 0) && cycling.count(condSwitch) == 0 &&
            !world->RingClears(condSwitch, condValue) && !(condValue == 1 && world->GoingFrom(condSwitch) > 1 && world->Switch(world->GoingFrom(condSwitch), true) != 0) && !((callLifts || savesAe) && liftThere()) &&
            !Domain::PackCornerLifts(know->mNav, *world, e, condSwitch))
        {
            if (condValue == 1 && sligPairs.count(condSwitch) != 0)
            {
                return e.mCost + Domain::kSligPairWalkCost;
            }
            *refused = __LINE__;
            return -1;
        }
        // (AO: nor into a mine that is still there where the condition is an electric wall's beam that reaches its cell
        // too, as Domain has it: the Boardroom's camera 4, the mine of 1527..1551 by the wall at 1552)
        if (!know->mNav.Input().mIsAe && e.mFence >= 0 && e.mClear >= 0)
        {
            const NavFeature& mine = know->mNav.Input().mFeatures[e.mClear];
            // (not a moving bomb set going off its place for good, as above for one that is the condition itself: Zulag 3's
            // Door #2, path 5, #1006 off the far ledge by the wall at 580 once the lever of 329 is pulled)
            if (mine.mKind == FeatureKind::eHazard && mine.mSwitch != condSwitch && world->Switch(mine.mSwitch) == 0 &&
                !(world->GoingFrom(mine.mSwitch) > 1 && world->Switch(world->GoingFrom(mine.mSwitch), true) != 0))
            {
                *refused = __LINE__;
                return -1;
            }
        }
        // (AO: nor a running jump over several mines of different switches while any of the others is still there: NavEdge::mMoreClear)
        for (const s32 more : e.mMoreClear)
        {
            const s32 sw = know->mNav.Input().mFeatures[static_cast<std::size_t>(more)].mSwitch;
            if (sw > 0 && sw != condSwitch && world->Switch(sw) == 0 && !(world->GoingFrom(sw) > 1 && world->Switch(world->GoingFrom(sw), true) != 0))
            {
                *refused = __LINE__;
                return -1;
            }
        }
        // Off a trap door that keeps opening: rolled off to hang from the ledge beyond, out of sight, rather than a
        // hop out onto a floor (Zulag 1's second door: hopping off it onto the Slig's floor he waited for the Slig
        // on the door, and it opened under him)
        {
            const NavNode& on = know->mNav.Nodes()[e.mFrom];
            if (on.mTrapDoor >= 0 && cycling.count(know->mNav.Input().mFeatures[on.mTrapDoor].mSwitch) != 0)
            {
                if (e.mKind == EdgeKind::eFall && e.mHung)
                {
                    return 5;
                }
                if (e.mKind == EdgeKind::eHop)
                {
                    return e.mCost + 400;
                }
            }
        }
        // Onto a lift's platform, or riding it: only where the lift is now
        const NavNode& from = know->mNav.Nodes()[e.mFrom];
        const NavNode& to = know->mNav.Nodes()[e.mTo];
        // Onto a floor a loose Scrab can get at him on
        // (not on a stretch that was timed against where the Scrab is, nor when such a stretch is looked for)
        if (!pastScrabs && only->empty() && Domain::ScrabReaches(know->mNav, *world, to.mX, to.mY, to.mHalf, charged) && !Domain::ScrabReaches(know->mNav, *world, from.mX, from.mY, from.mHalf, charged))
        {
            *refused = __LINE__;
            return -1;
        }
        // (nor to by a Scrab after him that was stopped, see guards: the low cells by it too, where he is had crouched;
        // past Scrabs too, the way a timed crossing is looked for, ScrabWaryTask: through the low way by it, one was
        // waited 5,000 frames for there and gone anyway, where the way round wants no waiting)
        if (only->empty() && !guards.empty())
        {
            const auto guarded = [&guards, know](const NavNode& at)
            {
                for (const std::array<s32, 3>& g : guards)
                {
                    const s32 scale = g[2] != 0 ? 2 : 1;
                    if ((g[2] != 0) == at.mHalf && std::abs(g[1] - at.mY) * scale <= 30 && std::abs(g[0] - at.mX) * scale <= 75 && !Domain::WallBetween(know->mNav, g[0], at.mX, at.mY, at.mHalf))
                    {
                        return true;
                    }
                }
                return false;
            };
            if (guarded(to) && !guarded(from))
            {
                *refused = __LINE__;
                return -1;
            }
        }
        // Onto a floor Sligs watch with no shadow to go by (Domain::SligWatched): only unseen
        // (with the power in hand too, whatever step it is kept for: the chant comes before he is on it,
        // GoToTask. The Mudanchee trial's last room, where it is kept for the locks on the Sligs' level.)
        const bool unseenNow = world->mInvisible || world->mInvisCharge || world->mInvisComing || chanted;
        if (only->empty() && !unseenNow && powerFirst && Domain::SligWatched(know->mNav, *world, to.mX, to.mY, to.mHalf) && !Domain::SligWatched(know->mNav, *world, from.mX, from.mY, from.mHalf))
        {
            *refused = __LINE__;
            return -1;
        }
        // AO: not over a gap to land stood by a Slig awake on that floor's screen (or one the landing wakes), where a jump from the
        // same floor catches the ledge there instead: hung from it he waits for the Slig to go (GoToTask). The Stock Yards' path 2:
        // "jump to the right to hang from the ledge"; the running jump onto 2563 by the Slig it woke was shot every time.
        if (!unseenNow && GoToTask::LandsBySligWithCatch(know->mNav, *world, e))
        {
            return e.mCost + 400;
        }
        // (a climb by a flying Slig's track, see flierBoxes: before the ways a jump up a hoist is the quick one)
        if ((e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop) && to.mY < from.mY - 20 && !to.mHidden && !world->mInvisible)
        {
            for (const std::array<s32, 5>& box : flierBoxes)
            {
                if ((box[4] != 0) == to.mHalf && to.mX >= box[0] - 60 && to.mX <= box[2] + 60 && to.mY >= box[1] - 60 && to.mY <= box[3] + 120)
                {
                    // (dearer than what the way round may cost: by a bird portal is 3000 a cell, six cells of it)
                    return e.mCost + 30000;
                }
            }
        }
        // (AO: a running jump whose run-up starts on the first or last cell of a screen's floor where the walk goes on onto
        // another screen: dear. No stop is made there: come onto it from the other screen he is a cell or two past it before he
        // stands, and a walk back onto it takes him over the edge again. The Rupture Farms return's path 3, the jump over the
        // mines of 1477..1526 from 1264, the first cell of the second screen: from 1314 back to 1264, out at 615, and in again at
        // 1289, for ever. From 1314 he runs and is off at 1439, over them onto 1589.)
        if (!know->mNav.Input().mIsAe && e.mKind == EdgeKind::eRunJump && e.mCost < NavGraph::kRunBackCost && know->mNav.AtScreenEdge(e.mFrom))
        {
            return e.mCost + 100;
        }
        // Under a thing that falls again before he is through: dear, so that the hop over where it comes down is
        // what is taken (Bonewerkz' path 3, the crates of 1618 and 1671 every 18 frames: "hop over the impact
        // point of the right-most falling crate, then hop again from where you land"). Domain::FallersBar.
        if (know->mNav.Input().mIsAe && Domain::FallersBar(know->mNav, *world, e))
        {
            return e.mCost + 2000;
        }
        // (AO: the jump up to a ledge off a lift's platform, cheaper than stepping off it (NavGraph::AddLedgeCatches), only from
        // on that lift: from elsewhere it is no quick way off it, and walked to it is a run-up from far back. The Scrabanian
        // Temple's path 5, under the hoist at 4586,1279 with the lift at its bottom stop of 4424..4499 on his floor: he walked
        // back onto it for the jump at the Scrab come down at 4528, where the hoist was the way up, six times.)
        if (!know->mNav.Input().mIsAe && e.mKind == EdgeKind::eRunJump && e.mFeature >= 0 && from.mLiftStop >= 0 && e.mCost < 20)
        {
            const NavFeature& lift = know->mNav.Input().mFeatures[from.mLiftStop];
            if (abeX < lift.mX1 - 5 || abeX > lift.mX2 + 5)
            {
                return 70;
            }
        }
        // A running jump up a hoist: the way to go with a Scrab on his floor after him, and not otherwise
        // (not the one from a stand, NavGraph::kStandJumpCost: that is for getting off a Slig's floor, MakeFlee,
        // and stays dear here. Made cheap with a Scrab about it had him up the ledge of the Scrab trial's last
        // screen a different way, and the wait for the Scrab that follows was worked out for the old one.)
        // (AO's from a stand too with a Scrab after him or over his floor: with run held he runs at once and is up, where
        // the stop under the hoist and the climb is what the Scrab catches him in. The Scrabanian Temple's door 8, up to
        // the lever of 6002: run past the jump from 6434 to the hoist at 6509, caught as he climbed.)
        bool aoScrabAbout = false;
        for (const ScrabAt& scrab : e.mKind == EdgeKind::eRunJump && e.mCost == NavGraph::kStandJumpCost && !know->mNav.Input().mIsAe ? world->mScrabs : NoneOf<ScrabAt>())
        {
            aoScrabAbout = aoScrabAbout || (!scrab.mPossessed && scrab.mHalf == from.mHalf && scrab.mY - from.mY <= 30 && from.mY - scrab.mY <= 150 && std::abs(scrab.mX - from.mX) < 2500);
        }
        if (aoScrabAbout && e.mFeature >= 0 && know->mNav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist)
        {
            return 20;
        }
        if (e.mKind == EdgeKind::eRunJump && e.mCost != NavGraph::kStandJumpCost && e.mFeature >= 0 && know->mNav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist)
        {
            // (AO: up a hoist where bats fly, without the stop under it: they come at whoever is in their way, and the
            // stop and the climb are twice the jump. The Scrabanian Temple's path 5, the hoist at 2613.)
            // (from its own run-up, not from far back along the floor: from the first cell of a screen he can't be
            // stood to set off, Scrabania's temple path 5 at 2313)
            if (!know->mNav.Input().mIsAe && know->mNav.InBats(to.mX, to.mY) && e.mCost <= 402)
            {
                return 20;
            }
            // (and through something that shuts by itself: the jump and the pull up are some 40 frames, the
            // stop under the hoist and the climb twice that)
            if (timedRun)
            {
                return 20;
            }
            // (unseen on a floor Sligs watch: the power runs out, and the jump is quicker than the stop and the
            // climb. Feeco's path 3, up the block at 1312,2020.)
            if (unseenRun && Domain::SligWatched(know->mNav, *world, from.mX, from.mY, from.mHalf))
            {
                return 20;
            }
            // (or over a pit with Slogs awake in it, to the ledge of its far side: the other way is down among
            // them. The brewery's fourth Zulag: "You can jump across the gap by running for the one step you
            // have, and hoist up without touching the floor". He hopped down to the hoist's foot, twelve times.)
            if (std::abs(to.mY - from.mY) <= 10)
            {
                for (const SlogAt& slog : world->mSlogs)
                {
                    if (!slog.mAsleep && slog.mY > from.mY + 20 && slog.mY < from.mY + 250 && std::abs(slog.mX - from.mX) < 700)
                    {
                        return 20;
                    }
                }
            }
            for (const ScrabAt& scrab : world->mScrabs)
            {
                // (AO: or on a ledge over it, which it comes down off after him: the Scrabanian Temple's door 8, up to the
                // lever of 6002 by the hoist at 6509, caught as he climbed by the one that had jumped down behind him)
                const bool overHead = !know->mNav.Input().mIsAe && scrab.mY < from.mY - 30 && from.mY - scrab.mY <= 150;
                // (AO: not a run-up that starts back at or past the Scrab, from where he is: that runs him into it. The
                // Scrabanian Temple's path 5, the Scrabs lured down off the ledge at 4586,1181: from under its hoist he ran back
                // to the jump from 4511 as one came down there, where the hoist was the way up, six times.)
                const bool atScrab = !know->mNav.Input().mIsAe && from.mX != abeX && scrab.mY - from.mY <= 30 && from.mY - scrab.mY <= 150 && (scrab.mX - abeX) * (scrab.mX - from.mX) <= 0;
                // (that one follows him along its ledge from far off: it was 2000 off as the way was worked out)
                if (!atScrab && !scrab.mPossessed && scrab.mHalf == from.mHalf && (std::abs(scrab.mY - from.mY) <= 30 || overHead) && std::abs(scrab.mX - from.mX) < (overHead ? 2500 : 700))
                {
                    return 20;
                }
            }
            // (or with a Slig that shoots along his floor, or drops onto it from a spawner to do that: the walk to
            // the hoist and the climb are what its first shot catches him at. The Barracks' war room, the lever at
            // 912,1240: "Pull the lever from the right side, then run, jump and hoist to the upper level".)
            for (const SligAt& slig : world->mSligs)
            {
                // (not with that Slig between him and where the jump starts: Phleg's office, the one woken at 237
                // with him at 287 under the hoist, and the jump's run-up at 212)
                const bool between = std::abs(slig.mY - from.mY) <= 30 && (slig.mX - abeX) * (slig.mX - from.mX) <= 0;
                if (!between && slig.mShootsNow && !slig.mPossessed && !world->mInvisible && slig.mHalf == from.mHalf && slig.mY <= from.mY + 30 && slig.mY >= from.mY - 260 && std::abs(slig.mX - from.mX) < 450)
                {
                    return 20;
                }
            }
            // (or with Fleeches awake and after him: the climb they would catch him on is the slow way. Unseen
            // nothing is after him.)
            for (const RockAt& f : world->mFleechesAwake)
            {
                if (!world->mInvisible && f.mHalf == from.mHalf && std::abs(f.mX - from.mX) <= 750 && std::abs(f.mY - from.mY) <= 260)
                {
                    return 20;
                }
            }
            // (or with Paramites on his floor: two together run him down, faster than he runs, and the stop to
            // climb is where they get him. Measured in the Mudomo hub at 2137,460.)
            for (const ParamiteAt& para : world->mParamites)
            {
                // (unseen as well: the power runs out, and the climb is what there is no time for. The Mudomo
                // vaults' path 10.)
                // (AO: two together only, Domain::ParamitePack. One on its own backs off from him and is no matter to a
                // climb: with that rule the Paramonian Temple's path 4 went to and fro under the hoist of 2438,1760 for the
                // run-up to a jump, the one Paramite of that floor eating at 2263.)
                if (!para.mPossessed && !para.Hidden() && para.mHalf == from.mHalf && std::abs(para.mY - from.mY) <= 40 && std::abs(para.mX - from.mX) < 700 &&
                    (know->mNav.Input().mIsAe || Domain::ParamitePack(know->mNav, *world, from.mX, from.mY, from.mHalf)))
                {
                    return 20;
                }
            }
        }
        if (e.mKind == EdgeKind::eLift && from.mLiftStop >= 0)
        {
            for (const s32 y : keepLiftAt)
            {
                if (std::abs(from.mY - y) <= 30)
                {
                    *refused = __LINE__;
                    return -1;
                }
            }
            for (const s32 stop : keepShafts)
            {
                if (NavGraph::SameShaft(know->mNav.Input().mFeatures[from.mLiftStop], know->mNav.Input().mFeatures[stop]))
                {
                    *refused = __LINE__;
                    return -1;
                }
            }
        }
        // (a ride needs no such check: he is only ever on the platform where the lift is, and a way that rides
        // it twice has it somewhere else by the second time)
        // (or from another lift's platform: the final Zulag's of 2075..2151, beside the stop at 1120 of the lift
        // that waits at 1240)
        const bool otherColumn = from.mLiftStop < 0 || (to.mLiftStop >= 0 && !NavGraph::SameShaft(know->mNav.Input().mFeatures[from.mLiftStop], know->mNav.Input().mFeatures[to.mLiftStop]));
        const NavNode* stop = to.mLiftStop >= 0 && otherColumn ? &to : nullptr;
        if (stop)
        {
            const NavFeature& at = know->mNav.Input().mFeatures[stop->mLiftStop];
            // (not one a mover sends to and fro by itself, from another lift: it comes back, and the walk onto it is
            // timed for that, GoToTask::WalkStep. The final Zulag's two between 1962 and 2187 at 1120.)
            bool comesBack = false;
            for (const NavFeature& other : from.mLiftStop >= 0 ? know->mNav.Input().mFeatures : NoneOf<NavFeature>())
            {
                comesBack = comesBack || (other.mKind == at.mKind && std::abs(other.mX1 - at.mX1) <= 2 && other.mSwitch > 1);
            }
            // (a hop or a fall onto a stop it is not at, with the lift waiting a little lower in its shaft: he comes down
            // on it there. The Barracks' path 5 (Workers' Campus), the lift at 3900 at its middle stop 900, hopped
            // onto from the ledge at 840: "stand and jump to the lift once the Mine passes over you again".)
            bool below = false;
            for (const LiftAt& lift : e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eRunJump ? world->mLifts : NoneOf<LiftAt>())
            {
                below = below || (stop->mX >= lift.mX1 && stop->mX <= lift.mX2 && lift.mY > stop->mY + 10 && lift.mY <= stop->mY + 80);
            }
            if (!comesBack && !below && !world->LiftAtStop(at.mX1, at.mX2, stop->mY, at.mA != 0))
            {
                *refused = kRefusedLiftAway;
                return -1;
            }
        }
        // A jump over the shaft of a lift: only while the lift is away
        if (e.mShaft >= 0)
        {
            const NavFeature& shaft = know->mNav.Input().mFeatures[e.mShaft];
            // (AE, saving them, the Barracks: not one off the platform of that same lift where it stands at that stop: he is on
            // it, it is not a shaft under him. Block 2 (path 5): from 3887,1240 on the lift of 121 up to the ledge at 3937,1160,
            // the only way back up to #5017 once lift 122 was left at 1158 by the rescue of #8000.)
            const bool onIt = know->mNav.Input().mIsAe && know->mNav.Input().mSaves && world->mBarracks && from.mLiftStop >= 0 &&
                              NavGraph::SameShaft(know->mNav.Input().mFeatures[from.mLiftStop], shaft) && from.mY == shaft.mY1;
            if (!onIt && world->LiftAtStop(shaft.mX1, shaft.mX2, shaft.mY1, shaft.mA != 0))
            {
                *refused = __LINE__;
                return -1;
            }
        }
        // A hop or a running jump along a floor with a drill at work over a cell of it on the way: no (it can only
        // be timed a cell at a time, which is what walking and rolling are for)
        // (a jump up to a ledge has its run-up on the floor it starts from)
        // (nor a running jump whose flight goes through where a drill travels: in the gap it jumps, the drill
        // that goes up and down there is not under him but in his way. The Mines' path 4, from 2562,1400 over
        // the gap at 2487: drilled in the air.)
        bool timedDrill = false;
        if (e.mKind == EdgeKind::eRunJump && from.mHalf == to.mHalf)
        {
            const s32 cell = NavGraph::GridStep(from.mHalf);
            const s32 scale = from.mHalf ? 2 : 1;
            for (const NavFeature& f : know->mNav.Input().mFeatures)
            {
                // (one that goes along over the floor the jump leaves, and no lower, is that floor's: off its end
                // down to a floor under it he is clear of it. NavGraph: the running jump off 1762,100.)
                const bool overFloor = to.mY > from.mY + 40 / scale && f.mX2 - f.mX1 > f.mY2 - f.mY1 && f.mY2 < from.mY;
                // (nor is one that stands still as the switches are: the drills over the ledge of 2412,100 in the
                // Executive Office of Bonewerkz are set going by his coming up onto it, "jump over the mines and pull
                // up immediately", and were in the way of the jump up to it while they stood)
                if (f.mKind == FeatureKind::eSweep)
                {
                    const Entity* drill = world->Find(f.mId);
                    if (drill && drill->mKind == EntityKind::eDrill && !world->SweepLive(*drill))
                    {
                        continue;
                    }
                }
                if (!overFloor && f.mKind == FeatureKind::eSweep && f.mHalf == from.mHalf && f.mX2 > std::min(from.mX, to.mX) + cell / 2 && f.mX1 < std::max(from.mX, to.mX) - cell / 2 &&
                    f.mY2 >= std::min(from.mY, to.mY) - 60 / scale && f.mY1 <= std::max(from.mY, to.mY))
                {
                    // (one that comes down in the gap between two floors at one height is jumped while it is
                    // down: GoToTask waits for that. The brewery's third Zulag, "continue left across the top,
                    // jumping across each gap": every gap of its top has such a drill, its tip at the floors'
                    // height at the top of its stroke.)
                    // (AE, in a run that saves Mudokons: and one that comes down past the end of a floor, jumped off
                    // that end down onto a floor beyond it, 60 to 110 lower. Necrum's path 2, Secret 11: "the bone drill
                    // starts dropping. Stand and hop across to the center raised platform, then jump to the right past
                    // the well", the drill of 2087..2110 going up and down between 2062,1640 and the well.)
                    const bool downPast = know->mNav.Input().mIsAe && know->mNav.Input().mSaves && to.mY > from.mY && (to.mY - from.mY) * scale >= 60 && (to.mY - from.mY) * scale <= 110;
                    if (know->mNav.Input().mIsAe && f.mY2 - f.mY1 > f.mX2 - f.mX1 && (std::abs(from.mY - to.mY) * scale <= 20 || downPast))
                    {
                        timedDrill = true;
                        (void) timedDrill;
                        continue;
                    }
                    *refused = __LINE__;
                    return -1;
                }
            }
        }
        // (AO, saving them: but a hop over the cells a meat saw comes down on, or a trap door of ones that take turns opens under, is
        // timed as a whole, GoToTask::HopStep: in the air over them while the saw is up. The Rupture Farms' path 20, "When the
        // first grinder is going up, jump to get past it", where the door of 1353 under it is open all but 4 frames in 42.)
        if ((e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop) && from.mHalf == to.mHalf && !GoToTask::AoHopOverSweep(know->mNav, e))
        {
            const s32 cell = NavGraph::GridStep(from.mHalf);
            for (s32 x = std::min(from.mX, to.mX) + cell; x < std::max(from.mX, to.mX); x += cell)
            {
                // (a cell of floor he runs or lands on: a drill down in a gap he jumps is under him)
                if (know->mNav.NodeAt(x, from.mY, from.mHalf, 10) >= 0 && world->SweepOver(x, from.mY, from.mHalf))
                {
                    *refused = __LINE__;
                    return -1;
                }
            }
        }
        // A walk off a ledge down into a shadow on a floor Sligs are awake on: the landing is heard and they turn
        // to it (Feeco's path 9, off 1037,340: both turned and shot). Let down from his hands at a hoist he lands
        // softly, so that is the way where there is one. (AE's only, as measured.)
        // (unseen it is no matter, and the drop is the quicker of the two)
        if (know->mNav.Input().mIsAe && !unseenRun && e.mKind == EdgeKind::eFall && to.mY > from.mY + 30)
        {
            bool hoist = false;
            for (s32 i = from.mFirstEdge; i < from.mFirstEdge + from.mEdgeCount; i++)
            {
                const NavEdge& other = know->mNav.Edges()[i];
                hoist = hoist || (other.mKind == EdgeKind::eHoistDown && know->mNav.Nodes()[other.mTo].mLine == to.mLine);
            }
            for (const SligAt& s : world->mSligs)
            {
                // (AE, saving them, in the Brewery: not one off that screen walking away, which does not hear it, nor one
                // off it standing: a Slig hears a noise on its own screen only. Zulag 9's third executive office, off the
                // ledge of 1187,880 to the Brew machine at 1212,980 as the Slig of 1412..1562 walked off the screen: by the
                // hop to 1287 instead and the walk back, too late back up, s22/brew/z9o59; and still +300 for the Slig of
                // level 5 standing at 537,980 in the shaft, 675 off on another screen, nec/smg24 f=785590.)
                const bool offScreen = know->mNav.CameraOf(s.mX, s.mY - 5) != know->mNav.CameraOf(to.mX, to.mY - 5);
                const bool offAway = savesAe && world->mBrewery && offScreen &&
                                     ((s.mMotion == 2 && s.mFacingLeft == (s.mX < to.mX)) || s.mMotion == 0 || s.mMotion == 5);
                if (hoist && !offAway && !s.mAsleep && !s.mPossessed && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) <= 30 && std::abs(s.mX - to.mX) <= 700)
                {
                    return e.mCost + 300;
                }
            }
        }
        // A standing hop along a floor with a flying Slig about: the stop before it and after is what the Slig
        // gets him in, so a running jump is the way where there is one (it cruises at his run's pace and comes
        // after him at about half that. Feeco's path 7: walked and hopped along its corridor he was blown up at
        // 937,980.)
        if (e.mKind == EdgeKind::eHop && to.mY == from.mY)
        {
            for (const FlierAt& f : world->mFliers)
            {
                if (f.mHalf == from.mHalf && std::abs(f.mY - from.mY) < 220 && std::abs(f.mX - from.mX) < 1000)
                {
                    return e.mCost + 30;
                }
            }
        }
        // A hop off the end of a floor, unseen where Sligs watch: the stop to hop is time the power does not give,
        // so the run off the end is the way where there is one
        if (e.mKind == EdgeKind::eHop && to.mY > from.mY + 20 && unseenRun && Domain::SligWatched(know->mNav, *world, to.mX, to.mY, to.mHalf))
        {
            return e.mCost + 60;
        }
        // (AO: and so in a timed run, through a trap door that shuts by itself: the hop's crouch and spring are some 10 frames
        // before he is off, the run off the end none. RuptureFarms' path 16, from the lever of 3002 at 3387,213 to its door at
        // 3512..3562,313: the walk and the hop off 3462 came down on it as it shut, the door open 39 frames from the pull.)
        if (AoTimedHopSlow(know->mNav.Input().mIsAe, timedRun, e, from, to))
        {
            return e.mCost + 60;
        }
        // A hop down onto a floor a pack of Paramites hunts him on, within 150 px of one of them: he lands
        // standing, and they have him before he is off again. Measured in the Mudomo vaults' path 7, from
        // 1212,1400 onto 1312,1520 with one at 1212: dead 12 frames after landing. (At 150 he gets away: the
        // way in's hop from 1687,360.)
        if (e.mKind == EdgeKind::eHop && to.mY > from.mY + 30 && !world->mInvisible && Domain::ParamitePack(know->mNav, *world, to.mX, to.mY, to.mHalf))
        {
            for (const ParamiteAt& para : world->mParamites)
            {
                if (!para.mPossessed && !para.Hidden() && para.mHalf == to.mHalf && std::abs(para.mY - to.mY) <= 40 && std::abs(para.mX - to.mX) < 150)
                {
                    return e.mCost + 400;
                }
            }
        }
        // Past a drill takes waiting for it, and nerve
        if (to.mSweep >= 0 && GoToTask::SweepOver(know->mNav, *world, e.mTo))
        {
            return e.mCost + 150;
        }
        // Down onto a floor in front of a Slig that is awake and faces where he lands: it shoots before he is off
        // its floor again. Measured in the Mines' path 2 at 837,880, two cells in front of one: shot 37 frames
        // after he lands, at the hoist one cell on. (One asleep that the landing wakes is another matter: it takes
        // 96 frames in the Mines' path 10, where the way on is such a landing and a run to a well: Bot::MakeFlee.)
        // (unseen it is no matter)
        // (hung from the end of its floor he is not seen: GoToTask::Sentry)
        // (hidden stood still where he lands is enough: he stands. Zulag 9, out of the well at 412,460.)
        if (!pastFacing && !unseenNow && Domain::LandsBySlig(know->mNav, *world, e))
        {
            *refused = __LINE__;
            return -1;
        }
        // Down right by a Slig awake on that floor, out of the shadows, where there are Brews to fart it with: no,
        // as Domain has it (that Slig dead first). It turns to the landing and shoots. Zulag 9: let down at
        // 487,1239 by the Slig of level 4 at 512 on the way down the shaft to path 21's door.
        if (know->mNav.Input().mIsAe && !unseenNow && !to.mHidden && !to.mHiddenStill && to.mY > from.mY + 30 &&
            (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eWell || e.mKind == EdgeKind::eRunJump))
        {
            bool brews = false;
            for (const Entity& b : world->mEntities)
            {
                brews = brews || (b.mKind == EntityKind::eBrew && !b.mGone);
            }
            // (not beside a shadow, as Domain has it: that drop is timed and stepped on from into the shadow)
            for (const NavNode& h : brews ? know->mNav.Nodes() : NoneOf<NavNode>())
            {
                brews = brews && !((h.mHidden || h.mHiddenStill) && h.mLine == to.mLine && std::abs(h.mX - to.mX) <= 2 * NavGraph::GridStep(to.mHalf));
            }
            for (const SligAt& slig : brews ? world->mSligs : NoneOf<SligAt>())
            {
                if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == to.mHalf && std::abs(slig.mY - to.mY) <= 30 && std::abs(slig.mX - to.mX) <= 75)
                {
                    *refused = __LINE__;
                    return -1;
                }
            }
        }
        // A fall or a hop down is heard by every Slig on the screen it lands on, which turns to it (AE: a noise is
        // heard on its screen, Events.cpp); letting go of a ledge is not (Abe::Motion_16_LandSoft). Dear onto the
        // floor of one awake there, where a hoist down is to be had. (Zulag 9's sixth level: "Lower yourself over
        // the edge when the Slig is facing right"; walked off the ledge behind its back, it turned at the thud.)
        // (only where a hoist down from the same cell comes onto that floor: the quiet way is there to be had)
        bool quiet = false;
        for (s32 k = 0; k < from.mEdgeCount; k++)
        {
            const NavEdge& h = know->mNav.Edges()[from.mFirstEdge + k];
            quiet = quiet || (h.mKind == EdgeKind::eHoistDown && know->mNav.Nodes()[h.mTo].mLine == to.mLine);
        }
        if (quiet && know->mNav.Input().mIsAe && !unseenNow && !e.mHung && (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop) && to.mY > from.mY + 30)
        {
            for (const SligAt& slig : world->mSligs)
            {
                if (!slig.mPossessed && !slig.mAsleep && slig.mHalf == to.mHalf && std::abs(slig.mY - to.mY) <= 30 && know->mNav.CameraOf(slig.mX, slig.mY - 5) == know->mNav.CameraOf(to.mX, to.mY - 5))
                {
                    return e.mCost + 400;
                }
            }
        }
        // Down onto the beat of a Slig awake that never leaves his screen, in the open, whichever way it looks
        // now: it turns at the end of its beat and he is on it (or two cells past it: shot at 587 by one whose beat ends at 576). Dear, where a hidden cell of that floor is to be had.
        // (Zulag 9's first screen: "hop off the edge of your platform to land in the shadows while the Slig's back
        // is turned"; climbed down onto its beat behind it, he was shot as it turned.)
        // (let down beside a shadow it is not: GoToTask::HoistDownStep times that, and he steps into it)
        bool besideShade = false;
        for (s32 k = 0; e.mKind == EdgeKind::eHoistDown && k < to.mEdgeCount; k++)
        {
            const NavEdge& on = know->mNav.Edges()[to.mFirstEdge + k];
            besideShade = besideShade || (on.mKind == EdgeKind::eWalk && (know->mNav.Nodes()[on.mTo].mHidden || know->mNav.Nodes()[on.mTo].mHiddenStill));
        }
        if (!unseenNow && !to.mHidden && !besideShade && std::abs(to.mY - from.mY) * (to.mHalf ? 2 : 1) > 30 && (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eHoistDown))
        {
            // (and where the same cell has another way down onto that floor that lands hidden: dear against that
            // one only. FeeCo's path 7, the one way down at 637 made dear, he went back and forth above.)
            bool hiddenWay = false;
            for (s32 k = 0; k < from.mEdgeCount; k++)
            {
                const NavEdge& o = know->mNav.Edges()[from.mFirstEdge + k];
                const NavNode& t = know->mNav.Nodes()[o.mTo];
                // (or a hoist down beside a shadow, which HoistDownStep steps him into: Zulag 9's sixth level, 512)
                bool beside = false;
                for (s32 j = 0; o.mKind == EdgeKind::eHoistDown && j < t.mEdgeCount; j++)
                {
                    const NavEdge& w = know->mNav.Edges()[t.mFirstEdge + j];
                    beside = beside || (w.mKind == EdgeKind::eWalk && (know->mNav.Nodes()[w.mTo].mHidden || know->mNav.Nodes()[w.mTo].mHiddenStill));
                }
                hiddenWay = hiddenWay || (&o != &e && t.mLine == to.mLine && (t.mHidden || t.mHiddenStill || beside) && (o.mKind == EdgeKind::eFall || o.mKind == EdgeKind::eHop || o.mKind == EdgeKind::eHoistDown));
            }
            // (under a security orb only: elsewhere the Slig can be chanted over, or got by in other ways)
            bool orbOver = false;
            for (const Entity& o : world->mEntities)
            {
                orbOver = orbOver || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && know->mNav.CameraOf(o.mX1, o.mY1) == know->mNav.CameraOf(to.mX, to.mY - 5));
            }
            for (const std::array<s32, 4>& beat : orbOver && hiddenWay ? stayers : std::vector<std::array<s32, 4>>{})
            {
                if ((beat[3] != 0) == to.mHalf && std::abs(beat[2] - to.mY) * (to.mHalf ? 2 : 1) <= 30 && to.mX >= beat[0] - 50 && to.mX <= beat[1] + 50)
                {
                    // (dearer than a far hop into the shadow, NavGraph::kFarHop)
                    return e.mCost + NavGraph::kFarHop + 2000;
                }
            }
        }
        // Up a hoist with a Fleech awake on the screen: it is up after him in 25 frames and has him as he hangs.
        // A well or a door on the same screen is the way to be rid of it. (A running jump up a hoist is a climb
        // like the other: with only the one made dear, Necrum's path 1 turned back from the hoist to its well.)
        if (!world->mInvisible && (e.mKind == EdgeKind::eHoistUp || (e.mKind == EdgeKind::eRunJump && e.mFeature >= 0 && know->mNav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist)))
        {
            for (const RockAt& f : world->mFleechesAwake)
            {
                if (f.mHalf == from.mHalf && know->mNav.CameraOf(f.mX, f.mY - 5) == know->mNav.CameraOf(from.mX, from.mY - 5))
                {
                    return e.mCost + 2000;
                }
            }
        }
        // (a far hop down, NavGraph::kFarHop, never onto a floor a Slig walks: unless into the shadow, where it does
        // not see him. Zulag 9's first screen, "hop off the edge of your platform to land in the shadows".)
        if (e.mKind == EdgeKind::eHop && e.mCost >= NavGraph::kFarHop && !to.mHidden && Domain::SligBeat(know->mNav, *world, e.mTo) >= 0)
        {
            *refused = __LINE__;
            return -1;
        }
        // Down onto a floor with Slogs up on it: dear (see Domain's crossings: the pit of the brewery's fourth
        // Zulag, gone down into by the hoist at its side with five Slogs awake in it)
        if (know->mNav.Input().mIsAe && !world->mFleeing && (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eHop) && to.mY > from.mY + 20)
        {
            for (const SlogAt& slog : world->mSlogs)
            {
                if (!slog.mAsleep && slog.mChasing && !world->SlogFed(slog) && std::abs(slog.mY - to.mY) <= 30 && std::abs(slog.mX - to.mX) < 700 && !Domain::WallBetween(know->mNav, slog.mX, to.mX, to.mY, to.mHalf) && !Domain::GateBetween(know->mNav, *world, slog.mX, to.mX, to.mY, to.mHalf))
                {
                    return e.mCost + 3000;
                }
            }
        }
        // Walked or run onto a plate that turns on a barrier ahead (an electric wall that is off): dear, so that it is
        // hopped over. Zulag 13: the plate at 1175..1199,1140 turns on the electric wall at 1250 (both switch 117),
        // run into three times.
        if (know->mNav.Input().mIsAe && e.mKind == EdgeKind::eWalk && to.mHalf == from.mHalf && std::abs(to.mY - from.mY) <= 2)
        {
            const s32 cell = NavGraph::GridStep(to.mHalf);
            for (const NavFeature& plate : know->mNav.Input().mFeatures)
            {
                const s32 px = (plate.mX1 + plate.mX2) / 2;
                if (plate.mKind != FeatureKind::ePlate || plate.mHalf != to.mHalf || std::abs(plate.mY2 - to.mY) > 30 || std::abs(px - to.mX) > cell / 2 || plate.mSwitch <= 1)
                {
                    continue;
                }
                const bool onNow = world->Switch(plate.mSwitch) != 0;
                const bool onAfter = plate.mA == 0 ? true : plate.mA == 1 ? false : !onNow;
                for (const NavFeature& wall : know->mNav.Input().mFeatures)
                {
                    const s32 wx = (wall.mX1 + wall.mX2) / 2;
                    if (wall.mKind != FeatureKind::eBarrier || wall.mSwitch != plate.mSwitch || wall.mHalf != to.mHalf || std::abs(wall.mY2 - to.mY) > 40 || std::abs(wx - px) > 10 * cell)
                    {
                        continue;
                    }
                    // (on means shut for one that starts open, open for one that starts shut)
                    const bool shutAfter = wall.mStartClosed ? !onAfter : onAfter;
                    const bool shutNow = wall.mStartClosed ? !onNow : onNow;
                    if (shutAfter && !shutNow && (wx - px) * (to.mX - from.mX) > 0)
                    {
                        return e.mCost + 3000;
                    }
                }
            }
        }
        // Coming down from a fall is heard (Abe::Motion_16_LandSoft: not after letting go of a ledge), and a Fleech
        // asleep close by wakes at it
        if (!world->mInvisible && (e.mKind == EdgeKind::eFall || (e.mKind == EdgeKind::eHop && to.mY > from.mY + 20)))
        {
            for (const RockAt& f : world->mFleechesAsleep)
            {
                if (f.mHalf == to.mHalf && std::abs(f.mY - to.mY) <= 90 && std::abs(f.mX - to.mX) < 150)
                {
                    return e.mCost + 3000;
                }
            }
        }
        // Close by a bird portal its birds fly off, and that is the end of it until the screen comes round again
        // (however he gets there: a well that throws him out beside it does the same)
        {
            for (const Entity& p : world->mEntities)
            {
                if (p.mKind == EntityKind::eBirdPortal && p.mRescuePortal && p.mHalf == to.mHalf && std::abs(p.mY2 - to.mY) < 30 && std::abs(p.CentreX() - to.mX) < (to.mHalf ? 37 : 75))
                {
                    return e.mCost + 3000;
                }
            }
        }
        // On foot into the open floor in front of a still background Slig too wide to run across before it shoots: dear
        if (Domain::IntoZSight(know->mNav, sights, e))
        {
            return e.mCost + 3000;
        }
        // (not off the beast by a screen's edge: it doesn't stop there, and it takes him back over; nor is he got off. Scrabania's
        // path 6, off at 2288,1756 "no reaction", then on foot by it at the edge with it in his way.)
        if (e.mKind == EdgeKind::eDismount && know->mNav.AtScreenEdge(e.mTo))
        {
            *refused = __LINE__;
            return -1;
        }
        // (off the beast on the screen of a Slig asleep at its level: dear, Domain::DismountBySleeper)
        if (e.mKind == EdgeKind::eDismount)
        {
            const s32 bySleeper = Domain::DismountBySleeper(know->mNav, *world, e);
            if (bySleeper > 0)
            {
                return e.mCost + bySleeper;
            }
            // (AO: nor on the screen of a Slig in the background that shoots into the foreground, as the plan has it
            // (Domain's crossings): the way there is ridden on to a dismount off that screen. Scrabania's path 6, the
            // plan's "Cross dismount 2313": its region takes the floor of 1539..1639 too, so he got off at 1614 under the
            // Slig of 1321 and was shot off the beast, 12 deaths. Hand checked (build-bot/full3/hp3.txt): ridden on at a
            // run over the screen's edge, let go at 2326, stopped at 2388 and off there unhurt.)
            if (Domain::ZShotScreen(know->mNav, *world, e.mTo))
            {
                return e.mCost + 3000;
            }
        }
        // Along a floor past an awake Slig that stands on it, or walks his way: dear. Past it he is in front of it,
        // and it hears him come up behind it (an awake Slig turns to a footstep, Slig::Brain_*). One that walks away
        // is followed, not passed: the plan is made again as it goes. Zulag 9's third executive office: to the
        // lever at 1662,879 along the floor past the one that stands at 1562 rather than up the ledge at 1412
        // ("Run and climb to the right upper ledge, jump the gap on the right").
        if (know->mNav.Input().mIsAe && !world->mInvisible && e.mKind == EdgeKind::eWalk)
        {
            const NavNode& from = know->mNav.Nodes()[e.mFrom];
            const NavNode& to = know->mNav.Nodes()[e.mTo];
            for (const SligAt& slig : world->mSligs)
            {
                // (and not to the end of its beat close ahead of where this goes, where it stands and turns: the one
                // walking off to 1562 there)
                const bool beat = slig.mBeatMax > slig.mBeatMin;
                const bool farEnd = !beat || (slig.mFacingLeft ? slig.mBeatMin < std::min(from.mX, to.mX) - 150 : slig.mBeatMax > std::max(from.mX, to.mX) + 150);
                const bool away = slig.mMotion == 2 && slig.mFacingLeft == (to.mX < from.mX) && farEnd;
                if (!slig.mAsleep && !slig.mPossessed && !slig.mZShoot && !away && slig.mHalf == from.mHalf && std::abs(slig.mY - from.mY) <= 30 && (slig.mX - from.mX) * (slig.mX - to.mX) < 0)
                {
                    return e.mCost + 3000;
                }
            }
        }
        return e.mCost;
    };
    // AE, with lifts away called back with their levers in this path (World::mCallLifts, the last resort): a cell he has died
    // at six times or more is dear to go to, so that the way to the lever is not the one that kept killing him. Zulag 10
    // (Brewery path 10): from 2437,1400 down to the floor of the lever at 1500, the hop down was dear by the bird portal there,
    // and the way round went up over the drills of 2287..2437,1240 he had died under forty times.
    std::set<std::pair<s32, s32>> deathCells;
    if (mIsAe && know && know->mCallLifts)
    {
        for (const auto& cell : mDeathCells)
        {
            if (cell.second >= 6)
            {
                deathCells.insert(cell.first);
            }
        }
    }
    const NavGraph::EdgeCost base00 = deathCells.empty() ? NavGraph::EdgeCost(firstBase) : NavGraph::EdgeCost([know, firstBase, deathCells](const NavEdge& e) -> s32
                                                                                                             {
                                                                                                                 const s32 cost = firstBase(e);
                                                                                                                 const NavNode& to = know->mNav.Nodes()[e.mTo];
                                                                                                                 return cost >= 0 && deathCells.count({to.mX / 25, to.mY / 20}) != 0 ? cost + 5000 : cost;
                                                                                                             });
    // AE, saving them, in the Brewery: down onto a floor an awake Slig walks on that screen by the hoist off that edge where
    // there is one, not by the fall (the crossing of such a fall is gone by the hoist, Bot's eCross step). Dearer, not
    // refused, and only where it is not refused already.
    // (and not down at all beside an awake Slig that stands and turns where it stands, there, on that floor and screen, into
    // the open: the landing is heard, it turns to it and shoots before he is a cell away. Zulag 9, the Slig of level 3 at
    // 537,980 under the ledge of 462..512,880: the way down the left tunnel by the fall off 512 to 537 or the hoist to 512,
    // shot there again and again, s22/brew/z9_57. The guide comes there by the door of 487,980 and the roll.)
    // (AO, saving them: a way that lands him within reach of the doves of a Mudokons' bird portal from out of it, not along a
    // floor, dear: they fly off, and the way back for them may land him there again (LandsByDoves))
    const NavGraph::EdgeCost base00d = !(!mIsAe && SavesMudokons() && know) ? base00 : NavGraph::EdgeCost([know, world, base00](const NavEdge& e) -> s32
                                                                                                         {
                                                                                                             const s32 cost = base00(e);
                                                                                                             return cost >= 0 && Domain::LandsByDoves(know->mNav, *world, e) ? cost + Domain::kLandsByDovesCost : cost;
                                                                                                         });
    const Bot* self = this;
    const NavGraph::EdgeCost base0 = !(savesAe && mWorld.mBrewery && know) ? base00d : NavGraph::EdgeCost([know, world, base00d, self](const NavEdge& e) -> s32
                                                                                                         {
                                                                                                             const s32 cost = base00d(e);
                                                                                                             if (cost < 0 || (e.mKind != EdgeKind::eFall && e.mKind != EdgeKind::eHoistDown))
                                                                                                             {
                                                                                                                 return cost;
                                                                                                             }
                                                                                                             const NavGraph& nav = know->mNav;
                                                                                                             const NavNode& from = nav.Nodes()[e.mFrom];
                                                                                                             const NavNode& to = nav.Nodes()[e.mTo];
                                                                                                             for (const SligAt& s : (!to.mHidden && !to.mHiddenStill && to.mY > from.mY + 30) ? world->mSligs : std::vector<SligAt>{})
                                                                                                             {
                                                                                                                 s32 lo = 0;
                                                                                                                 s32 hi = 0;
                                                                                                                 if (!s.mAsleep && !s.mPossessed && s.mSeen && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) <= 30 && std::abs(s.mX - to.mX) <= 50 &&
                                                                                                                     (s.mMotion == 0 || s.mMotion == 5) && !self->BeatOf(s, lo, hi) && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(to.mX, to.mY - 5))
                                                                                                                 {
                                                                                                                     return -1;
                                                                                                                 }
                                                                                                             }
                                                                                                             if (e.mKind != EdgeKind::eFall)
                                                                                                             {
                                                                                                                 return cost;
                                                                                                             }
                                                                                                             bool hoist = false;
                                                                                                             for (s32 k = 0; k < from.mEdgeCount; k++)
                                                                                                             {
                                                                                                                 const NavEdge& h = nav.Edges()[from.mFirstEdge + k];
                                                                                                                 hoist = hoist || (h.mKind == EdgeKind::eHoistDown && nav.Nodes()[h.mTo].mLine == to.mLine);
                                                                                                             }
                                                                                                             for (const SligAt& s : hoist ? world->mSligs : std::vector<SligAt>{})
                                                                                                             {
                                                                                                                 // (not one walking away from it off that screen: the fall is the quick way down behind its back.
                                                                                                                 // Zulag 9's third executive office, off the ledge of 1187,880 to the Brew machine as the Slig of
                                                                                                                 // 1412..1562 walked off the screen: by the hop to 1287 instead, and the walk back, s22/brew/z9o58.)
                                                                                                                 const bool leaving = s.mMotion == 2 && s.mFacingLeft == (s.mX < to.mX) && std::abs(s.mX - to.mX) >= 250;
                                                                                                                 if (!s.mAsleep && !s.mPossessed && !leaving && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) <= 30 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(to.mX, to.mY - 5))
                                                                                                                 {
                                                                                                                     return cost + 1000;
                                                                                                                 }
                                                                                                             }
                                                                                                             return cost;
                                                                                                         });
    // AE, saving them, FeeCo Depot's path 10 (the 3rd time): down onto a floor Greeters patrol by the hoist off that edge where
    // there is one, not by the fall. The walk off the edge and the fall are seen by a beam that sweeps under the ledge, and the
    // Greeter comes and zaps him as he lands; hung and dropped, he lands still, and is kept still for the beams (GoToTask's
    // motion detector rule). The drop 1337,340 -> 1362,460 onto the beat of Greeters #4000 and #4001 (both 1209..1413, out of
    // step): no time when both are off the landing, so the wait for them ran out and he fell, 4 deaths a visit; at the 6th
    // the way out (Exit 437,380 to path 5) was given up and the way back round to the blind pair of the ledge of path 5 with
    // it (c48). The hoist was taken after 3 deaths in c45 and lo2, and lived.
    const NavGraph::EdgeCost baseF = !(savesAe && mWorld.mFeeco && know && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) && know->mNav.Input().mPath == 10)
                                         ? base0
                                         : NavGraph::EdgeCost([know, world, base0](const NavEdge& e) -> s32
                                                              {
                                                                  const s32 cost = base0(e);
                                                                  return cost >= 0 && e.mKind == EdgeKind::eFall && Domain::FallOntoGreeters(know->mNav, *world, e) ? cost + 1000 : cost;
                                                              });
    // AE, saving them, FeeCo's lobby (path 2, Secret 26's way to Lever#22021): over the gap off the shadow of 1837,360 by the hop
    // to hang from the far ledge and the drop to the floor under it, not by the hop that lands stood on that ledge. Stood there at
    // 1737,360, waiting for the Slig of 1562..1712,460 under it to turn its back before the hoist down, he was in the open as the
    // Slig of 1587..1712,360 turned at its end, and shot, or ran off the edge in front of the one under it: 6 deaths a visit and
    // Mudokons #23007 #23008 #23018 given up (c48, fe/d3). ("When the bottom Slig is facing left, hop to hang from the far ledge.
    // Drop down when he isn't looking again.")
    const NavGraph::EdgeCost baseL = !(savesAe && mWorld.mFeecoLobby && know)
                                         ? baseF
                                         : NavGraph::EdgeCost([know, world, baseF](const NavEdge& e) -> s32
                                                              {
                                                                  const s32 cost = baseF(e);
                                                                  return cost >= 0 && Domain::HopOntoSligsLedge(know->mNav, *world, e) ? cost + 1000 : cost;
                                                              });
    // (AE, saving them: the plate of a teleporter is not walked on from, nor run over to a running jump, on the way to anywhere
    // else: it sends him off. Walked onto, it is the way to its teleporter: a cost there and the raid's way by the plate of
    // 962,359 was given up. Bonewerkz' Secret 22: from 1062,460 to the hoist of 787 by the walk and the running jump over
    // the plate of 862, sent up to 1062,359 each time, and round by the plate of 962 and the lever of 808 for 10,000 frames.
    // Hopped over, it is not stepped on.)
    struct PlateAt
    {
        s32 mX1;
        s32 mX2;
        s32 mY;
        bool mHalf;
    };
    std::vector<PlateAt> telePlates;
    for (const NavFeature& plate : mIsAe && SavesMudokons() && know ? know->mNav.Input().mFeatures : NoneOf<NavFeature>())
    {
        for (const NavFeature& tele : plate.mKind == FeatureKind::ePlate ? know->mNav.Input().mFeatures : NoneOf<NavFeature>())
        {
            const s32 px = (plate.mX1 + plate.mX2) / 2;
            if (tele.mKind == FeatureKind::eTeleporter && tele.mSwitch == plate.mSwitch && tele.mHalf == plate.mHalf && px >= tele.mX1 && px <= tele.mX2)
            {
                telePlates.push_back({plate.mX1, plate.mX2, plate.mY2, plate.mHalf});
                break;
            }
        }
    }
    const World* teleWorld = &mWorld;
    const NavGraph::EdgeCost baseT = telePlates.empty() ? baseL : NavGraph::EdgeCost([know, baseL, telePlates, teleWorld](const NavEdge& e) -> s32
                                                                                    {
                                                                                        const s32 cost = baseL(e);
                                                                                        // (a teleporter's down by a portal's doves, with one back off that floor:
                                                                                        // dear, FallScaresPortal)
                                                                                        bool scares = false;
                                                                                        if (cost >= 0 && e.mKind == EdgeKind::eTeleport && !FallScaresPortal(know->mNav, *teleWorld, e, &know->mDovesLet, &scares) && scares)
                                                                                        {
                                                                                            return cost + 3000;
                                                                                        }
                                                                                        if (cost < 0 || (e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRunJump))
                                                                                        {
                                                                                            return cost;
                                                                                        }
                                                                                        const NavNode& from = know->mNav.Nodes()[e.mFrom];
                                                                                        const NavNode& to = know->mNav.Nodes()[e.mTo];
                                                                                        // (onto it is the way to its teleporter; a walk on from it is not had)
                                                                                        const s32 lo = e.mKind == EdgeKind::eWalk ? from.mX : std::min(from.mX, e.mX);
                                                                                        const s32 hi = e.mKind == EdgeKind::eWalk ? from.mX : std::max(from.mX, e.mX);
                                                                                        for (const PlateAt& p : telePlates)
                                                                                        {
                                                                                            if (p.mHalf == from.mHalf && std::abs(p.mY - from.mY) <= 30 && hi >= p.mX1 - 2 && lo <= p.mX2 + 2)
                                                                                            {
                                                                                                return cost + 2000;
                                                                                            }
                                                                                        }
                                                                                        return cost;
                                                                                    });
    // (AE, saving them, the Brewery's path 20, Zulag 13: a hop that comes down by an electric wall whose switch the Mudokons
    // under him turn over on their plates is dear: walked, the way stops two cells short of such a wall and waits for them
    // (WalkStep's othersSet). Hopped from 1287 to 1362, by the wall of 118 at 1375, he was killed as they went over a plate,
    // on every seed, and the rewinds after it split them up: #1014/#1017, or #1012/#1015, never saved, nor Secret 27.)
    std::vector<std::array<s32, 3>> plateWalls;
    for (const NavFeature& f : savesAe && mWorld.mBrewery && know && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && know->mNav.Input().mPath == 20 ? know->mNav.Input().mFeatures : NoneOf<NavFeature>())
    {
        bool others = false;
        for (const Entity& plate : f.mKind == FeatureKind::eBarrier && f.mBeam ? mWorld.mEntities : NoneOf<Entity>())
        {
            others = others || (plate.mKind == EntityKind::eFootSwitch && !plate.mGone && plate.mInputs[0] == 1 && plate.mSwitch == f.mSwitch);
        }
        if (others)
        {
            plateWalls.push_back({f.mX1, f.mY1, f.mY2});
        }
    }
    const NavGraph::EdgeCost base = plateWalls.empty() ? baseT : NavGraph::EdgeCost([know, baseT, plateWalls](const NavEdge& e) -> s32
                                                                                     {
                                                                                         const s32 cost = baseT(e);
                                                                                         if (cost < 0 || e.mKind != EdgeKind::eHop)
                                                                                         {
                                                                                             return cost;
                                                                                         }
                                                                                         const NavNode& to = know->mNav.Nodes()[e.mTo];
                                                                                         for (const std::array<s32, 3>& w : plateWalls)
                                                                                         {
                                                                                             if (std::abs(to.mX - w[0]) <= 25 && w[1] <= to.mY && w[2] >= to.mY - 40)
                                                                                             {
                                                                                                 return cost + 1000;
                                                                                             }
                                                                                         }
                                                                                         return cost;
                                                                                     });
    // Sligs that shoot from the background: a cell they see him on costs more than one in cover, and one on
    // their beat (seen whichever way they face) more again, so that of two ways the one with less of the open in
    // it is gone
    bool zSligs = false;
    for (const SligAt& slig : mWorld.mSligs)
    {
        zSligs = zSligs || (slig.mZShoot && !slig.mPossessed);
    }
    // (AO, saving them: a step onto another floor with an awake Slig on it, on that floor's screen, is dear: AoSligFloorCost. The Stock Yards'
    // path 3: from the landing at 340,313, the leap up the hoist of 440 and along the floor of 213 under the Slig of 565 to the next screen was
    // the shortest way to the stand at 1614,214; the way is the floor he is on, rolled out.)
    NavGraph::EdgeCost wrapped = base;
    if (!mIsAe && SavesMudokons() && know && !mWorld.mSligs.empty())
    {
        wrapped = [know, world, base](const NavEdge& e) -> s32
        {
            const s32 cost = base(e);
            return cost >= 0 ? cost + AoSligFloorCost(know->mNav, e, world->mSligs) : cost;
        };
    }
    // (AE, saving them: an edge an open piece found no window for, a way known closed for now: dear, so that another is taken if there is one)
    if (mIsAe && SavesMudokons() && know && !mNoWindow.empty())
    {
        NavGraph::EdgeCost inner = wrapped;
        const std::map<std::pair<s32, s32>, NoWindowStops>* marks = &mNoWindow;
        const s32 ax = mAbe.mX;
        const s32 ay = mAbe.mY;
        wrapped = [know, world, marks, ax, ay, inner](const NavEdge& e) -> s32
        {
            const s32 cost = inner(e);
            return cost >= 0 && NoWindowMarkHolds(*marks, know->mNav, *world, e, ax, ay) ? cost + kNoWindowCost : cost;
        };
    }
    // (AE, saving them: the way down onto a Slig's floor with the fewest open frames to the next safe place, AeOpenWayCost: by what fits, not by
    // the cost of the walk. The Mines' path 5: the hop off the ledge at 2312 is 100 frames in the open to the car, the let-down beside it 80.)
    if (mIsAe && SavesMudokons() && know && !mWorld.mSligs.empty() && !mWorld.mInvisible)
    {
        NavGraph::EdgeCost inner = wrapped;
        const std::vector<SligBeat>* beats = &mBeats;
        wrapped = [know, world, beats, inner](const NavEdge& e) -> s32
        {
            const s32 cost = inner(e);
            if (cost < 0)
            {
                return cost;
            }
            const s32 extra = AeOpenWayCost(know->mNav, *world, *beats, e);
            return extra < 0 ? -1 : cost + extra;
        };
    }
    if (!inTheOpen || !zSligs || mWorld.mInvisible)
    {
        return wrapped;
    }
    return [know, world, base = wrapped](const NavEdge& e) -> s32
    {
        s32 cost = base(e);
        const NavNode& to = know->mNav.Nodes()[e.mTo];
        if (cost < 0 || to.mHalf)
        {
            return cost;
        }
        const auto seen = [&](s32 x, s32 y)
        {
            s32 sum = 0;
            const s32 cam = know->mNav.CameraOf(x, y - 5);
            for (const SligAt& slig : world->mSligs)
            {
                if (slig.mZShoot && !slig.mPossessed && know->mNav.CameraOf(slig.mX, slig.mY - 5) == cam)
                {
                    sum += x >= slig.mBeatMin && x <= slig.mBeatMax ? 90 : 30;
                }
            }
            return sum;
        };
        // (a running jump or a hop is as much of the open as the cells it goes over: the rifle range's fourth
        // screen, where one long running jump past two covers looked cheaper than the rolls between them)
        if (e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop)
        {
            const NavNode& from = know->mNav.Nodes()[e.mFrom];
            const s32 cell = NavGraph::GridStep(from.mHalf);
            const s32 cells = std::abs(to.mX - from.mX) / cell;
            for (s32 k = 1; k < cells; k++)
            {
                cost += seen(from.mX + (to.mX < from.mX ? -k : k) * cell, from.mY);
            }
        }
        if (to.mZLow || to.mZCover)
        {
            return cost;
        }
        // (AE, saving them: a fall that lands in the open is that open twice over, he lands and gets up in it. FeeCo's
        // path 4, the way back from Secret 21: off the ledge at 1387,620 to 1362,720 rather than the hoist down into the
        // cover of 1387, shot as he got up.)
        if (e.mKind == EdgeKind::eFall && know->mNav.Input().mIsAe && know->mNav.Input().mSaves)
        {
            cost += seen(to.mX, to.mY);
        }
        return cost + seen(to.mX, to.mY);
    };
}

NavGraph::EdgeCost Bot::MemoEdgeCost(NavGraph::EdgeCost inner) const
{
    struct Memo final
    {
        std::vector<s32> mCost;
        // 0: not asked yet, 1: asked and no line written, 2: asked and mWrote written to RefusedAt
        std::vector<u8> mState;
        std::vector<s32> mWrote;
    };
    if (!mKnow)
    {
        return inner;
    }
    const NavEdge* first = mKnow->mNav.Edges().data();
    const std::size_t count = mKnow->mNav.Edges().size();
    const std::shared_ptr<Memo> memo = std::make_shared<Memo>();
    memo->mCost.assign(count, 0);
    memo->mState.assign(count, 0);
    memo->mWrote.assign(count, 0);
    s32* refused = &mRefusedAt;
    return [inner = std::move(inner), memo, first, count, refused](const NavEdge& e) -> s32
    {
        if (std::less<const NavEdge*>()(&e, first) || !std::less<const NavEdge*>()(&e, first + count))
        {
            return inner(e);
        }
        const std::size_t i = static_cast<std::size_t>(&e - first);
        if (memo->mState[i] != 0)
        {
            if (memo->mState[i] == 2)
            {
                *refused = memo->mWrote[i];
            }
            return memo->mCost[i];
        }
        const s32 kept = *refused;
        const s32 kNone = -987654321;
        *refused = kNone;
        const s32 cost = inner(e);
        memo->mCost[i] = cost;
        if (*refused == kNone)
        {
            *refused = kept;
            memo->mState[i] = 1;
        }
        else
        {
            memo->mWrote[i] = *refused;
            memo->mState[i] = 2;
        }
        return cost;
    };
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

s32 Bot::QuietForWord(s32 y, bool half) const
{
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
    return World::QuietForWord(mWorld.mSligs, mBeats, y, half, x1 - 25, x2 + 25);
}

bool Bot::SaveWaitsForCover(bool ae, bool watched, bool doorSave, bool hidden, s32 abeY, bool half, const std::vector<const SligAt*>& awake)
{
    return ae && watched && !doorSave && !SaveInCover(hidden, abeY, half, awake);
}

bool Bot::SaveInCover(bool hidden, s32 abeY, bool half, const std::vector<const SligAt*>& awake)
{
    if (hidden)
    {
        return true;
    }
    // (off the height of every one of his scale: it sees what is on its own floor; a floor 100 over it is not)
    for (const SligAt* slig : awake)
    {
        if (slig->mHalf == half && std::abs(slig->mY - abeY) * (half ? 2 : 1) <= 60)
        {
            return false;
        }
    }
    return true;
}

bool Bot::BeatIn(const std::vector<SligBeat>& beats, const SligAt& slig, s32& lo, s32& hi)
{
    lo = slig.mBeatMin;
    hi = slig.mBeatMax;
    if (hi <= lo)
    {
        for (const SligBeat& beat : beats)
        {
            if (beat.mHalf == slig.mHalf && std::abs(beat.mY - slig.mY) <= 45 && slig.mX >= beat.mMinX - 30 && slig.mX <= beat.mMaxX + 30 && beat.mMaxX - beat.mMinX >= 150)
            {
                lo = beat.mMinX;
                hi = beat.mMaxX;
            }
        }
    }
    return hi > lo;
}

bool Bot::BeatOf(const SligAt& slig, s32& lo, s32& hi) const
{
    return BeatIn(mBeats, slig, lo, hi);
}

bool Bot::BeatStaysOnScreen(const SligAt& slig) const
{
    const NavGraph& nav = mKnow->mNav;
    const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
    s32 lo = 0;
    s32 hi = 0;
    BeatOf(slig, lo, hi);
    return hi > lo && nav.CameraOf(lo, slig.mY - 5) == cam && nav.CameraOf(hi, slig.mY - 5) == cam && nav.CameraOf(slig.mX, slig.mY - 5) == cam;
}

Gait Bot::GaitFor(s32 cells)
{
    // Runs when it's worth it; a person isn't as exact about when that is
    // With a Slog up and about there is no time to stroll
    for (const SlogAt& slog : mWorld.mSlogs)
    {
        if (!slog.mAsleep && std::abs(slog.mX - mAbe.mX) < 2500 && std::abs(slog.mY - mAbe.mY) < 600)
        {
            return cells >= 2 ? Gait::eRun : Gait::eWalk;
        }
    }
    // (nor with an AO Scrab on his floor, which comes after him as soon as it sees him: the Scrabanian Temple's door 8,
    // "start running right with the Scrab in hot pursuit", walked to the lever of 6002 it had him from behind)
    for (const ScrabAt& scrab : mWorld.mScrabs)
    {
        // (or on a ledge over it, which it comes down off to him: there it followed him along its ledge and jumped down)
        if (!mIsAe && !scrab.mPossessed && std::abs(scrab.mX - mAbe.mX) < 1000 && scrab.mY - mAbe.mY <= 30 && mAbe.mY - scrab.mY <= 150)
        {
            return cells >= 2 ? Gait::eRun : Gait::eWalk;
        }
    }
    // (AE, saving them all: nor on a run of crossings unseen for a while only, gone in one go. FeeCo's path 3: walked the four cells from 1112,2020 to the fence's
    // gap with the lock's power running out)
    if (mIsAe && SavesMudokons() && mWorld.mInvisible && mUnseenMerged)
    {
        return cells >= 2 ? Gait::eRun : Gait::eWalk;
    }
    const s32 runFrom = mProfile.mHuman ? 5 + static_cast<s32>(mRng.Below(5)) : 6;
    return cells >= runFrom ? Gait::eRun : Gait::eWalk;
}

void Bot::EnsureKnowledge(BaseMap& map)
{
    if (mLevel.Level() != mAbe.mLevel)
    {
        const std::vector<PathSummary> paths = GameView::ReadLevel(map, mIsAe && SavesMudokons());
        for (const PathSummary& p : paths)
        {
            for (const auto& exit : p.mExits)
            {
                if (std::find(mProfile.mBeen.begin(), mProfile.mBeen.end(), GameView::LevelName(exit.first)) != mProfile.mBeen.end())
                {
                    mLevelsBeen.insert(exit.first);
                }
            }
        }
        mLevel.Build(mAbe.mLevel, paths, mLevelsBeen);
        if (mLevelsBeen.insert(mAbe.mLevel).second)
        {
            mLevelBeenAt[mAbe.mLevel] = static_cast<u32>(mAbe.mFrame);
        }
        Log("level graph:\n" + mLevel.Text());
        // What a path of this level may still be allowed is per visit: FeeCo Depot is come to three times, and by
        // the third its path 9 had no backing out left in it, and that was the end
        for (auto* counts : {&mBackOuts, &mLastChances, &mNoPlanWaits, &mScrabFights})
        {
            for (auto it = counts->begin(); it != counts->end();)
            {
                it = it->first.first == mAbe.mLevel ? counts->erase(it) : std::next(it);
            }
        }
        // (and so is which switches were tried: the third time, the lever that lets him on from where the door from
        // path 2 puts him in path 9 was taken for tried, and never pulled)
        for (auto it = mExplored.begin(); it != mExplored.end();)
        {
            it = it->first / 1000 == mAbe.mLevel ? mExplored.erase(it) : std::next(it);
        }
        for (auto it = mExploreTries.begin(); it != mExploreTries.end();)
        {
            it = it->first.first / 1000 == mAbe.mLevel ? mExploreTries.erase(it) : std::next(it);
        }
    }
    if (mErrandPath != mAbe.mPath || mErrandLevel != mAbe.mLevel)
    {
        // What the path he has left could have set for a door elsewhere and has not: given up
        // (a path of this level: the level graph is this level's now)
        for (const s32 sw : mErrandPath >= 0 && mErrandLevel == mAbe.mLevel ? mLevel.Errands(mErrandPath) : std::vector<s32>())
        {
            if (mWorld.Switch(sw) == 0 && mErrandsLeft.insert({mAbe.mLevel * 1000 + mErrandPath, sw}).second)
            {
                Log("left path " + std::to_string(mErrandPath) + " with switch " + std::to_string(sw) + " not set");
            }
        }
        // (an edge of the path before is none of this one's: the jump a run from Slogs was sent to in the Executive
        // Office's path 14 made a jump of Phleg's office, 150 frames on, the way off a woken Slig's floor)
        mFleeEdge = -1;
        // (nor are the edges a task had him keep to: left in force by one that ended with the path, they are
        // numbers of the path before, and next to nothing of this one is among them. FeeCo's path 3 in the run
        // from the Mines: no way to its first door, by a walk and a hop nothing else speaks against.)
        if (!mOnlyEdges.empty())
        {
            Log("the " + std::to_string(mOnlyEdges.size()) + " edges kept to in the path before are let go");
            mOnlyEdges.clear();
        }
        // (AO, saving them: and back in from another path, a rescue given up here for killing him three times is tried once more:
        // what killed him, a Slig walking the floor the lead goes down onto, is elsewhere by now. The Rupture Farms return's path
        // 4 on seed 1: the lead of #5006 down off 2588,675 shot three times by the Slig of 2363..2538 turning back, given up,
        // and on the next visit "can't be had from here", c105t3_s1; on seed 2 the next visit's lead went through.)
        if (!mIsAe && SavesMudokons() && mErrandPath >= 0)
        {
            RetryGiveUpsHere();
        }
        mErrandPath = mAbe.mPath;
        mErrandLevel = mAbe.mLevel;
        // (a way out of the level planned is of the visit it was planned on, ShutGoesBack: let go in another path. Not here again:
        // a death's rewind puts back a blank memory, mErrandPath with it, and the Rupture Farms return's path 11 lost it so after
        // the Slig was got, its plan out kept from before, and was not gone back for.)
        if (mWayOutPlanned != mAbe.mLevel * 1000 + mAbe.mPath)
        {
            mWayOutPlanned = -1;
        }
        // Into a path again with nothing changed since he last came into it, a sixth time and with no death between (a
        // death puts him back and he comes in again as he did): back and forth between paths is all there is, and that is
        // the end, not more of it till the time runs out. Paramonia's path 2 with the beast at the honey and no plan: back
        // out to path 1, whose way out is into path 2, and so on 298 times.
        // (any death between starts the count over: put back to before he came in, he comes in again as he did, and that is
        // a try, not a going back and forth. Zulag 9, path 12 come into again after five deaths there, was taken for it.)
        if (mRestores != mPathEntryRestores)
        {
            mPathEntries.clear();
        }
        else
        {
            // (AE, saving them: a path come into anew starts with the budgets of the visit fresh, ForgetVisit. Zulag 11 (path 9)
            // entered a second time with its errand's budgets as the first visit left them: given up at the first pull, STUCK.)
            if (mIsAe && SavesMudokons())
            {
                ForgetVisit(mAbe.mLevel, mAbe.mPath);
            }
            const u64 seen = PathEntrySeen();
            const s32 times = ++mPathEntries[std::make_tuple(mAbe.mLevel, mAbe.mPath, seen)];
            // (AO: from the third time, what was given up and ruled out in it is tried again first: it was so in a path that
            // has been put back as it was on coming in. Zulag 3's Door #2, path 5: the lever's floor ruled out by the flying
            // mines in a few frames, switch 138 given up, and back and forth into path 13 till that was the end, with the
            // mines back at their start each time he came in.)
            if (!mIsAe && times >= 3 && times < 6 && mAuto && mState == BotState::eRunning)
            {
                const auto here = mKnowledge.find({mAbe.mLevel, mAbe.mPath});
                const std::size_t banned = here != mKnowledge.end() ? here->second.mBannedEdges.size() : 0;
                bool left = false;
                for (const s32 sw : mLevel.Errands(mAbe.mPath))
                {
                    left = mErrandsLeft.erase({mAbe.mLevel * 1000 + mAbe.mPath, sw}) != 0 || left;
                }
                // (AO, saving them: and the ways its flying mines left no time for. Those are only let go where there is no plan at all, and
                // a path with a way back out always has one: the Rupture Farms return's path 5 on seed 2, its running jumps past the mines
                // of 415..565,693 kept out, "Save Mudokon#2010: can't be had from here" 50 frames after each entry, back to path 13, and the
                // end at the 4th, a26s2. The run before came through on the rewinds of its deaths there.)
                bool mines = false;
                if (ReentryForgivesMineBlocks(mIsAe, SavesMudokons(), times) && here != mKnowledge.end() && !here->second.mMineBlocked.empty())
                {
                    mines = true;
                    Log("into path " + std::to_string(mAbe.mPath) + " again with nothing changed: the " + std::to_string(here->second.mMineBlocked.size()) + " ways its flying mines left no time for are tried again");
                    here->second.mMineBlocked.clear();
                    if (mKnow == &here->second)
                    {
                        mWorld.mMineBlocked.clear();
                    }
                }
                // (and what was "left until something does" there: that is only let go where there is no plan at all, four times a path,
                // and a path with a way back out always has a plan. The Rupture Farms return's path 5: "Cross runjump 415,693->565,694:
                // failed 4 times from here with nothing changed: left until something does", and from then on "Save Mudokon#2010: can't be
                // had from here" 50 frames after each entry, with 0 ways ruled out and 0 things given up, a30 and a30s2.)
                if (ReentryForgivesMineBlocks(mIsAe, SavesMudokons(), times))
                {
                    const s32 spots = ForgetSpotFailsOf(mSpotFails, mAbe.mLevel * 1000 + mAbe.mPath);
                    if (spots > 0)
                    {
                        mines = true;
                        Log("into path " + std::to_string(mAbe.mPath) + " again with nothing changed: the " + std::to_string(spots) + " things left until something changes are tried again");
                    }
                }
                // (and what was ruled out there for good: ForgetRuledOut)
                const s32 ruled = ForgetRuledOut(mRuledOut, mAbe.mLevel * 1000 + mAbe.mPath);
                if (ruled > 0)
                {
                    Log("into path " + std::to_string(mAbe.mPath) + " again with nothing changed: the " + std::to_string(ruled) + " things ruled out in it for good are tried again");
                }
                if (banned > 0 || left || !mFailedActions.empty() || mines || ruled > 0)
                {
                    Log("into path " + std::to_string(mAbe.mPath) + " again with nothing changed: its " + std::to_string(banned) + " ways ruled out, " + std::to_string(mFailedActions.size()) +
                        " things given up" + (left ? " and its errand" : "") + " are tried again");
                    if (here != mKnowledge.end())
                    {
                        here->second.mBannedEdges.clear();
                    }
                    const std::map<std::string, s32> kept = FailuresKept(mFailedActions, mActionDeaths, mFailedTotal);
                    mFailedActions.clear();
                    mActionDeaths.clear();
                    mFailedTotal = kept;
                }
            }
            if (times >= PathEntryLimit(mIsAe, SavesMudokons()) && mAuto && mState == BotState::eRunning)
            {
                Stuck(StuckWhy::eOther, "back and forth between paths: into path " + std::to_string(mAbe.mPath) + " a " + std::to_string(times) + "th time with nothing changed");
            }
        }
        mPathEntryRestores = mRestores;
        // (a path he looks ahead in, or the first that he does not: the saves so far were made the other way
        // and are not gone back to)
        // (not where looking ahead was given up: those saves are what the play without it goes back to)
        if (LookNow() != mLooked && mAuto && mLookGivenUp.count(mAbe.mLevel * 1000 + mAbe.mPath) == 0)
        {
            Log(std::string(LookNow() ? "looking ahead" : "no more looking ahead") + " from here: the " + std::to_string(mCheckpoints.size()) + " saves so far are let go");
            mCheckpoints.clear();
        }
        mLooked = LookNow();
    }
    const std::pair<s32, s32> key{mAbe.mLevel, mAbe.mPath};
    auto it = mKnowledge.find(key);
    if (it == mKnowledge.end())
    {
        PathKnowledge know;
        NavInput input = GameView::BuildNavInput(map, SavesMudokons());
        input.mSaves = SavesMudokons();
        input.mFeeco = key.first == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) || key.first == static_cast<s32>(EReliveLevelIds::eFeeCoDepot_Ender);
        input.mBarracks = key.first == static_cast<s32>(EReliveLevelIds::eBarracks) || key.first == static_cast<s32>(EReliveLevelIds::eBarracks_Ender);
        input.mZulag7 = key.first == static_cast<s32>(EReliveLevelIds::eBrewery) && key.second == 6;
        input.mZulag2 = key.first == static_cast<s32>(EReliveLevelIds::eBrewery) && key.second == 2;
        know.mNav.Build(input);
        it = mKnowledge.emplace(key, std::move(know)).first;
        mVisitedPaths.insert(key);
        Log("nav graph for " + GameView::LevelName(mAbe.mLevel) + " " + std::to_string(mAbe.mPath) + ": " + std::to_string(it->second.mNav.Nodes().size()) + " cells, " + std::to_string(it->second.mNav.Edges().size()) + " edges");
    }
    if (mKnow && mKnow != &it->second && mPilotActive && mAuto)
    {
        // In another path: whatever was held to get here (the way on through an exit) is let go of
        mPilot.Start(Prim::Wait(1), mAbe);
    }
    if (mKnow && mKnow != &it->second)
    {
        mKnow->mNav.DropGrenades();
    }
    // (every entry into a path, the first one too, is a line of its own: the logs' readers take the path from it, as "nav graph for" is
    // only written when the path is built the first time)
    if (mKnow != &it->second)
    {
        Log("in path " + GameView::LevelName(mAbe.mLevel) + " " + std::to_string(mAbe.mPath));
    }
    mKnow = &it->second;
}

// (AO and AE, saving them: every Mudokon who is saved is named in the log, the led ones and those who go into an open bird portal by themselves: the count
// alone made the rescue of a group read as one. The Mudokons of this path gone since the last pass, with none killed, are the ones saved when the
// count rises; the count and the leaving may come in either order, so each waits for the other for a few hundred frames.)
void Bot::NameRescued()
{
    const s32 path = mAbe.mLevel * 1000 + mAbe.mPath;
    if (mMudsAlivePath != path)
    {
        mMudsLeft.clear();
        mRescuePending = 0;
    }
    if (mWorld.mKilled == mLastKilled && mMudsAlivePath == path)
    {
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && e.mGone && mMudsAlive.count(e.mId) != 0)
            {
                mMudsLeft.push_back({e.mId, mAbe.mFrame});
            }
        }
    }
    // (not the count a save or a path comes in with: nothing of the path is known before the first pass has seen it)
    if (mWorld.mRescued > mLastRescued && mMudsAlivePath == path)
    {
        mRescuePending += mWorld.mRescued - mLastRescued;
        mRescuePendingSince = mAbe.mFrame;
    }
    while (mRescuePending > 0 && !mMudsLeft.empty())
    {
        Log("rescued: Mudokon#" + std::to_string(mMudsLeft.front().first));
        mMudsLeft.erase(mMudsLeft.begin());
        mRescuePending--;
    }
    // (one that left and was not counted, or counted and not seen leaving, is let go of after a while)
    mMudsLeft.erase(std::remove_if(mMudsLeft.begin(), mMudsLeft.end(), [this](const std::pair<u32, s32>& m)
                                   { return m.second > mAbe.mFrame || mAbe.mFrame - m.second > 400; }),
                    mMudsLeft.end());
    if (mRescuePending > 0 && (mRescuePendingSince > mAbe.mFrame || mAbe.mFrame - mRescuePendingSince > 400))
    {
        Log("rescued: " + std::to_string(mRescuePending) + " Mudokons not seen leaving");
        mRescuePending = 0;
    }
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

// AE, saving them: an awake Slog that can't get to him: nothing it walks (or hops, at its own height) along from where it is
// comes within a leap of where he stands. The Mudanchee trial's path 10: the Slogs left on the ledge at 598,359 and the
// floor under it, awake for good, kept every save off the whole of the path, and the deaths at its ghost locks went back
// to path 9, its Scrab and Fleeches crossed again each time (152 deaths in one run).
static bool SlogCantReach(const NavGraph& nav, const World& world, const SlogAt& slog, s32 x, s32 y, bool half)
{
    const s32 from = nav.NodeAt(slog.mX, slog.mY, half, 30);
    const s32 at = nav.NodeAt(x, y, half, 20);
    if (from < 0 || at < 0)
    {
        return false;
    }
    const std::vector<NavNode>& nodes = nav.Nodes();
    std::vector<std::vector<s32>> out(nodes.size());
    for (const NavEdge& e : nav.Edges())
    {
        const bool level = std::abs(nodes[e.mFrom].mY - nodes[e.mTo].mY) <= 30;
        if (!(e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll || (level && (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump))))
        {
            continue;
        }
        s32 sw = 0;
        s32 open = 0;
        if (nav.Condition(e, &sw, &open) && world.Switch(sw) != open)
        {
            continue;
        }
        out[e.mFrom].push_back(e.mTo);
    }
    std::vector<char> seen(nodes.size(), 0);
    std::vector<s32> todo{from};
    seen[from] = 1;
    while (!todo.empty())
    {
        const s32 n = todo.back();
        todo.pop_back();
        if (n == at || (std::abs(nodes[n].mX - x) < 150 && std::abs(nodes[n].mY - y) < 200))
        {
            return false;
        }
        for (const s32 to : out[n])
        {
            if (!seen[to])
            {
                seen[to] = 1;
                todo.push_back(to);
            }
        }
    }
    return true;
}

bool Bot::SlogHoldsSaveOff(const SlogAt& slog, s32 x, s32 y)
{
    return !slog.mAsleep && std::abs(slog.mX - x) < 400 && std::abs(slog.mY - y) < 200;
}

bool Bot::NoWaitForFirstSave(const NavGraph& nav, const std::vector<SligAt>& sligs, const std::vector<SlogAt>& slogs, s32 x, s32 y, bool half)
{
    for (const SlogAt& slog : slogs)
    {
        if (SlogHoldsSaveOff(slog, x, y))
        {
            return true;
        }
    }
    const s32 cam = nav.CameraOf(x, y - 5);
    for (const SligAt& slig : sligs)
    {
        if (!slig.mAsleep && !slig.mPossessed && slig.mSeen && slig.mHalf == half && cam >= 0 && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
        {
            return true;
        }
    }
    return false;
}

bool Bot::NoWaitForFirstSaveForWhatMoves(bool riding, const std::vector<BombCycle::Seen>& bombs, s32 x, s32 y, bool half)
{
    if (riding)
    {
        return true;
    }
    for (const BombCycle::Seen& bomb : bombs)
    {
        // (on his screen: within a screen's width and a floor's height of him, at his scale)
        if (bomb.mHalf == half && std::abs(bomb.mX / 256 - x) < 640 && std::abs(bomb.mY / 256 - y) < 260)
        {
            return true;
        }
    }
    return false;
}

void Bot::MaybeCheckpoint(BaseMap& map)
{
    // (AE, saving them: in a path off the way gone into by an express well that a switch turns to it (ExitAllowed): a secret
    // as one gone into by a bird portal is (mSecretPortal), with its deaths counted over every time it is gone into. The
    // Mudomo vault's path 14, Secret 16: Abe lands in a pit that rocks fall into 420 frames on, and only the Paramite's ring
    // lets him out; a save in it, or after the plate of camera 9 that drops rocks on the Mudokons 300 frames on, was one he
    // could die from for good.)
    if (mIsAe && SavesMudokons() && mSecretPortal < 0 && mSideTripWellPath >= 0 && mAbe.mLevel * 1000 + mAbe.mPath == mSideTripWellPath)
    {
        const s32 path = mSideTripWellPath;
        mSideTripWellPath = -1;
        std::set<u32> muds;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone && mSecretsGivenUp.count({path, e.mId}) == 0)
            {
                muds.insert(e.mId);
            }
        }
        if (!muds.empty())
        {
            mSecretMuds = muds;
            mSecretPortal = kSecretByWell;
            mSecretPath = path;
            mSecretDeaths = mSecretPathDeaths[path];
            Log("into a path off the way by a well: no saves until its " + std::to_string(muds.size()) + " Mudokons are saved; given up on after 3 deaths in it (" + std::to_string(mSecretDeaths) + " so far)");
        }
    }
    // (AE, saving them: one at the door of a secret gone into by the wells, mSecretDoorSave, while he is still there)
    const bool doorSave = mSecretDoorSave && mSecretPortal >= 0 && mSecretByWells && mIsAe && SavesMudokons() && mAbe.mLevel * 1000 + mAbe.mPath == mSecretPath &&
                          std::abs(mAbe.mX - mSecretDoorX) <= 30 && std::abs(mAbe.mY - mSecretDoorY) <= 30 && mAbe.mFrame - mSecretDoorFrame < 60;
    if (!doorSave)
    {
        mSecretDoorSave = false;
    }
    // (AE, saving them: none in a secret gone into by a bird portal past a Scrab, mSecretPortal)
    if (mSecretPortal >= 0 && !doorSave)
    {
        bool left = false;
        for (const Entity& e : mWorld.mEntities)
        {
            left = left || (e.mKind == EntityKind::eMudokon && !e.mGone && mSecretMuds.count(e.mId) != 0);
        }
        // (AE, saving them: nor, its Mudokons saved, until he is out of it too, off its screens' column, when it was gone
        // into past a Scrab: a save on the way out was one he died from for good when Fleeches let out in it sat on that
        // way, the Mudanchee hub's Secret 13 (h4: two of them at 837,1240, the foot of the climb out; 22 deaths, then no
        // way out known). Died on the way out, it is gone back to before the secret, and given up after 3 such deaths.)
        const bool inArea = mIsAe && SavesMudokons() && mSecretDashPath == mSecretPath && mAbe.mX / 375 == mSecretOutX / 375 && mAbe.mY > mSecretOutY - 260;
        if ((left || inArea) && mAbe.mLevel * 1000 + mAbe.mPath == mSecretPath)
        {
            return;
        }
        Log("out of the secret, or its Mudokons saved: saves again");
        mSecretPortal = -1;
    }
    // Standing or crouched only: a save taken hanging from a ledge or holding a lift's rope didn't come back right
    // (looking ahead it is taken hanging too, and with Sligs about: a save nothing gets on from is found out by
    // the tries from it, and the one before it gone back to)
    // (AE, saving them: looking ahead given up in this path comes back, at a save somewhere new)
    if (mAuto && mIsAe && SavesMudokons() && TakeLookBack(mAbe.mLevel * 1000 + mAbe.mPath, mAbe.mX, mAbe.mY))
    {
        Log("a save somewhere new in this path: looking ahead again");
    }
    const bool look = mAuto && LookNow();
    const bool hung = look && mAbe.mMove == Move::eHang;
    // In a Glukkon it is the Glukkon that has to stand, with no Slog awake near it and no drill going over its
    // floor: those are clocks that run out on it. (The Executive Office of Bonewerkz: four levers, each with its
    // Slogs and drills, and Director Phleg lost at any of them is the whole office over again.)
    const GlukkonAt* in = nullptr;
    for (const GlukkonAt& g : mWorld.mGlukkons)
    {
        in = g.mPossessed ? &g : in;
    }
    // (AE, saving them, the Brewery's path 15, Secret 27: not in the open with an awake Slig of his floor within 450, on his screen
    // or not: gone back to from a death, the tries from 862 and 812 out of the shadows were shot again and again, 47 deaths in
    // 25,000 frames, b20 p15d)
    if (!in && mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 15 && mKnow)
    {
        const s32 node = AbeNode();
        bool near = false;
        for (const SligAt& slig : mWorld.mSligs)
        {
            near = near || (!slig.mAsleep && !slig.mPossessed && slig.mHalf == mAbe.mHalfScale && std::abs(slig.mY - mAbe.mY) <= 10 && std::abs(slig.mX - mAbe.mX) <= 450);
        }
        if (near && (node < 0 || !mKnow->mNav.Nodes()[node].mHidden || mAbe.mMove != Move::eIdle))
        {
            return;
        }
    }
    if (in)
    {
        if (in->mMotion != 0)
        {
            return;
        }
        for (const SlogAt& slog : mWorld.mSlogs)
        {
            if (!slog.mAsleep && std::abs(slog.mX - in->mX) < 400 && std::abs(slog.mY - in->mY) < 200)
            {
                return;
            }
        }
        for (const SweepAt& sweep : mWorld.mSweeps)
        {
            if (sweep.mPhase != 0 && sweep.mY2 <= in->mY && sweep.mY2 >= in->mY - 180 && (!sweep.mVertical || std::abs((sweep.mX1 + sweep.mX2) / 2 - in->mX) <= 40))
            {
                return;
            }
        }
        // (nor with a Slig at a lever for it, or Slogs still to come out at it)
        for (const SligAt& slig : mWorld.mSligs)
        {
            if (slig.mMotion == 45 && std::abs(slig.mY - in->mY) <= 30 && std::abs(slig.mX - in->mX) < 400)
            {
                return;
            }
        }
        for (std::size_t i = 0; i < mWorld.mSlogSpawners.size(); i++)
        {
            if (mWorld.Switch(mWorld.mSlogSpawners[i][2]) != 0 && !(i < mWorld.mSlogSpawnersSpent.size() && mWorld.mSlogSpawnersSpent[i]) && std::abs(mWorld.mSlogSpawners[i][1] - in->mY) <= 30)
            {
                return;
            }
        }
    }
    else if (!hung && ((mAbe.mMove != Move::eIdle && mAbe.mMove != Move::eCrouch) || !mAbe.mOnGround))
    {
        return;
    }
    if (mAbe.mTransition || mHold > 0 || !Checkpoint::CanSave(map))
    {
        return;
    }
    // (AO: nor where a moving bomb may come onto him before he can get out of its way: every try from such a save dies
    // there, and six deaths from it go back to the save before. Scrabania's path 9, the ring Mudokon's room, a save 47
    // frames before the mine came: five deaths from it, back to the path's first save, and the code to give all over again.)
    if (!mIsAe && mKnow && mBombCycle.Any() && MineNearSave())
    {
        return;
    }
    // (AE, saving them: nor while a task holds them: a death after a save made with Mudokons in tow, or as he stands for a Mudokon
    // with a Slig of the floor awake on his screen, goes back to where it is past mending. Brewery 6's blind lead, 15's ring, nec/f_m10, f_m11)
    if (mIsAe && SavesMudokons())
    {
        if (CheckpointsHeld(mAbe.mFrame, mHoldCheckpointsUntil))
        {
            return;
        }
        if (mGoalStandFrames > 0 && mKnow)
        {
            const s32 camW = mKnow->mNav.Input().mCamW;
            for (const SligAt& slig : mWorld.mSligs)
            {
                if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == mAbe.mHalfScale && std::abs(slig.mY - mAbe.mY) <= 10 && std::abs(slig.mX / camW - mAbe.mX / camW) <= 1)
                {
                    return;
                }
            }
        }
    }
    // (AO: nor on the floor of a loose Scrab near him: the tries from such a save are all lost the same way. The
    // Scrabanian Temple's path 6, saved standing on the floor at 797 on the way to the bells, the Scrab of 4436
    // coming: five tries from it, each dead at the ledge he jumped for.)
    // (one out of its reach is no matter: the Scrabanian Temple's door 8, saved in the alcove behind the stone wall
    // with the Scrab on the lift by it, gone back to when the first way from there failed)
    if (!IsAe() && mKnow)
    {
        for (const ScrabAt& scrab : mWorld.mScrabs)
        {
            if (!scrab.mPossessed && !scrab.mFighting && scrab.mHalf == mAbe.mHalfScale && std::abs(scrab.mY - mAbe.mY) <= 30 && std::abs(scrab.mX - mAbe.mX) < 640 &&
                Domain::ScrabReaches(mKnow->mNav, mWorld, mAbe.mX, mAbe.mY, mAbe.mHalfScale, true, nullptr, nullptr, nullptr, true))
            {
                return;
            }
            // (nor one on a ledge just over him, that comes down on him: the Scrabs' nest, saved at 1389 under the one of
            // 1316,2138, and every try from there went the same way, twelve deaths to the end of the run)
            const s32 over = (mAbe.mY - scrab.mY) * (mAbe.mHalfScale ? 2 : 1);
            if (!scrab.mPossessed && !scrab.mFighting && scrab.mHalf == mAbe.mHalfScale && over > 30 && over <= 150 && std::abs(scrab.mX - mAbe.mX) * (mAbe.mHalfScale ? 2 : 1) < 200)
            {
                return;
            }
        }
    }
    bool watched = false;
    std::vector<const SligAt*> awake;
    for (const SligAt& slig : mWorld.mSligs)
    {
        const bool on = look && !slig.mPossessed && !slig.mAsleep && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5);
        watched = watched || on;
        if (on)
        {
            awake.push_back(&slig);
        }
    }
    // (AE: with a Slig awake on his screen a save is made only in cover: the tries from one made in the open are all lost the same
    // way, and 8 of them kept 240 frames of it. The Barracks' path 1, the boom machine's room: every save in reach was taken 2 to
    // 107 frames before the same death. The newest save is then the shadow he left, and the tries from it move the moment he
    // leaves it.)
    {
        const s32 at = AbeNode();
        if (SaveWaitsForCover(IsAe(), watched, doorSave, at >= 0 && mKnow->mNav.Nodes()[at].mHidden, mAbe.mY, mAbe.mHalfScale, awake))
        {
            return;
        }
    }
    if (!mCheckpoints.empty() && mAbe.mFrame - mLastCheckpointFrame < (watched ? kCheckpointEveryFramesWatched : kCheckpointEveryFrames) && !doorSave)
    {
        return;
    }
    // (but not hurt, nor just after: what hurt him may not be done)
    if (look && !mTolerant && !mProfile.mHurtOk && (mAbe.mHealthFp < 0x10000 || (mLastHurtFrame != 0 && mAbe.mFrame - mLastHurtFrame < 60)))
    {
        return;
    }
    // (AE, every Mudokon to save: nor with a Fleech after him. A Fleech does not give him up within 750 px and
    // 260 px of it, so a save made with one after him is made in the middle of the race it is running: the Mudanchee
    // vault's path 2, saved on the way back to its second lock 9 frames before the last place to turn back, died,
    // and from there no way to lead them off was left, then or ever after: stuck.)
    if (IsAe() && SavesMudokons())
    {
        // (not those still shut in under a wall that flashes, Domain::WallFleeches, with him off their floor: neither its
        // foot switch's clocks nor the gate beyond them set going yet. Secret 14: the three behind its gates at 1240 had
        // no save made from the bird portal's landing at 862,1140 on, so every death went back to before the portal, and
        // after one such rewind he walked to and fro by it for good, never crossing)
        std::vector<Domain::WallFry> penned;
        for (const Entity& lever : mKnow ? mWorld.mEntities : NoneOf<Entity>())
        {
            Domain::WallFry fry;
            if (lever.mKind == EntityKind::eLever && lever.mOp == 2 && Domain::WallFleeches(mKnow->mNav, mWorld, lever, &fry) && !(fry.mPlate > 1 && mWorld.Switch(fry.mPlate, true) != 0) &&
                !(fry.mFarLever != 0 && mWorld.Switch(fry.mFarSwitch, true) != 0) && std::abs(mAbe.mY - fry.mFloorY) > 30)
            {
                penned.push_back(fry);
            }
        }
        for (const RockAt& f : mWorld.mFleechesAwake)
        {
            const s32 scale = f.mHalf ? 2 : 1;
            bool shutIn = false;
            for (const Domain::WallFry& fry : penned)
            {
                shutIn = shutIn || (std::abs(f.mY - fry.mFloorY) <= 30 && std::abs(f.mX - (fry.mBeamX1 + fry.mBeamX2) / 2) <= 500);
            }
            if (f.mChasing && !shutIn && f.mHalf == mAbe.mHalfScale && std::abs(f.mX - mAbe.mX) * scale < 750 && std::abs(f.mY - mAbe.mY) * scale < 260)
            {
                return;
            }
        }
    }
    // Nor with a Slog awake and near: it would be saved with its teeth in him
    // (unless a task asked for one now, Bot::SaveSoon, with it shut in under him)
    const bool saveSoon = mIsAe && SavesMudokons() && mAbe.mFrame <= mSaveSoonUntil;
    for (const SlogAt& slog : mWorld.mSlogs)
    {
        if (!saveSoon && SlogHoldsSaveOff(slog, mAbe.mX, mAbe.mY) &&
            !(mIsAe && SavesMudokons() && mKnow && SlogCantReach(mKnow->mNav, mWorld, slog, mAbe.mX, mAbe.mY, mAbe.mHalfScale)))
        {
            return;
        }
    }
    // Not with a Slig awake on the screen: the next moment may be Abe's last, and a checkpoint is a promise that
    // there's a way on from it
    // Nor with one asleep there (what wakes it may already be on its way), nor with a laughing Mudokon in tow
    for (const SligAt& slig : mWorld.mSligs)
    {
        // (in a Glukkon he is in his trance where the bot chose to be for it)
        // (nor where he stands hidden from one that walks its beat and has not seen him: a path of shadows under
        // an orb has no screen without a Slig, and a death at its end was all of it over again)
        const s32 at = AbeNode();
        const bool unseen = at >= 0 && mAbe.mMove == Move::eIdle && mKnow->mNav.Nodes()[at].mHidden && (slig.mMotion == 0 || slig.mMotion == 2 || slig.mMotion == 5);
        if (!saveSoon && !look && !in && !unseen && !slig.mPossessed && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5))
        {
            return;
        }
    }
    // (only where there are Sligs for the laughing to wake: Zulag 13's corridor has none, and with wired Mudokons
    // in tow the whole of it, no saves in it made every death all of it over again)
    bool sligs = false;
    for (const SligAt& slig : mWorld.mSligs)
    {
        sligs = sligs || !slig.mPossessed;
    }
    for (const Entity& e : mWorld.mEntities)
    {
        if (sligs && e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && e.mMood == MudMood::eWired)
        {
            return;
        }
    }
    // AE, saving them: nor while he crouches in a corner under a drill for Fleeches (DrillShelterTask): the Fleeches come down at the
    // drills' phase of the moment they were set loose, so a save made inside the corner replays the same death every try. The Mudomo vault's
    // path 15: eight deaths at f=238515 from saves of 238225..238317. Deaths there go back to before they were set loose, and the retries
    // set them loose later each time (RetryDelay): another phase.
    if (NoSaveInShelter(IsAe(), SavesMudokons(), dynamic_cast<const DrillShelterTask*>(mTask.get()) != nullptr || dynamic_cast<const DrillShelterTask*>(mReflex.get()) != nullptr))
    {
        return;
    }
    // AE, saving them: nor with the Fleeches under a wall that flashes let loose (Domain::WallFleeches: its foot
    // switch's clocks going, or the gate beyond them open) and alive. The gates by the Mudokons open on their clocks,
    // and a save from then on was one a Mudokon always died from, gone back to for good (Secret 14, the fourth
    // Mudanchee vault). Deaths there go back to before them.
    if (IsAe() && SavesMudokons() && mKnow && !mCheckpoints.empty())
    {
        for (const Entity& lever : mWorld.mEntities)
        {
            Domain::WallFry fry;
            if (lever.mKind == EntityKind::eLever && lever.mOp == 2 && Domain::WallFleeches(mKnow->mNav, mWorld, lever, &fry) &&
                ((fry.mPlate > 1 && mWorld.Switch(fry.mPlate, true) != 0) || (fry.mFarLever != 0 && mWorld.Switch(fry.mFarSwitch, true) != 0)))
            {
                return;
            }
        }
    }
    if (static_cast<s32>(mCheckpoints.size()) >= kMaxCheckpoints)
    {
        // Thin them out rather than forget the oldest: the one whose neighbours are closest together goes, so
        // there's always something from well before whatever went wrong
        // (but not the first of a path: that is where a try of the path all over again goes back to, RewindStuck.
        // The brewery's path 3: thinned out, the first left was 15,000 frames in, with the Slog of the lever out.)
        const auto firstOfPath = [&](std::size_t i)
        {
            return mCheckpoints[i].mPathKey != mCheckpoints[i - 1].mPathKey;
        };
        // (nor, AE, saving them, Brewery path 20, Zulag 13: the first after a rescue there, which a stuck one goes back to,
        // RewindStuck. Thinned out, 3 saved were lost, p20/runs/base_sw.)
        // (and so on in path 15, Secret 27, gone into from there: with the last save of path 20 before it, which giving the
        // secret up goes back to. Thinned out while he waited in its shadows, the secret given up went back to the middle of
        // Zulag 13's portal rescues, and Mudokons died at the portal and the run was stuck in path 20, s27 builds 5 to 12.)
        const bool secret27 = mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 15;
        const bool z13 = mIsAe && SavesMudokons() && mWorld.mBrewery && (mAbe.mPath == 20 || secret27);
        const s32 z13Key = mAbe.mLevel * 1000 + 20;
        const auto rescueSave = [&](std::size_t i)
        {
            return mCheckpoints[i].mFloor || (z13 && mCheckpoints[i].mPathKey == z13Key &&
                   (mCheckpoints[i].mRescued > mCheckpoints[i - 1].mRescued || (secret27 && mCheckpoints[i + 1].mPathKey != z13Key)));
        };
        std::size_t drop = 0;
        for (std::size_t i = 1; i + 1 < mCheckpoints.size(); i++)
        {
            if (!firstOfPath(i) && !rescueSave(i) && (drop == 0 || mCheckpoints[i + 1].mCheckpoint.mFrame - mCheckpoints[i - 1].mCheckpoint.mFrame < mCheckpoints[drop + 1].mCheckpoint.mFrame - mCheckpoints[drop - 1].mCheckpoint.mFrame))
            {
                drop = i;
            }
        }
        mCheckpoints.erase(mCheckpoints.begin() + static_cast<std::ptrdiff_t>(drop == 0 ? 1 : drop));
    }
    Saved saved;
    saved.mCheckpoint.Save(map);
    if (mSaveSoonUntil != 0 && mAbe.mFrame <= mSaveSoonUntil)
    {
        Log("saved as asked, at " + std::to_string(mAbe.mX) + "," + std::to_string(mAbe.mY));
    }
    mSaveSoonUntil = 0;
    saved.mInputCount = mInputs.size();
    saved.mRng = mRng.State();
    saved.mGatesGone = mWorld.mGatesGone;
    saved.mLiftsSeen = mWorld.mLiftsSeen;
    // (the count of runs from a Slig that woke is of one stretch: kept for the whole run, the eight were used up
    // in the Barracks' first screens and there was none left for the Slig that stands at 1962,1400)
    mAmbushes = 0;
    // (and so is the count of runs from Slogs: kept for the whole run, the twelve were spent before the brewery's
    // path 3, where the Slog its lever lets out was not run from and had him every time)
    mSlogFlees = 0;
    mScrabFlees = 0;
    saved.mLocksSlapped = mWorld.mLocksSlapped;
    saved.mPathKey = mAbe.mLevel * 1000 + mAbe.mPath;
    saved.mScreenKey = ScreenKey();
    saved.mRescued = mWorld.mRescued;
    saved.mKilled = mWorld.mKilled;
    saved.mFloor = !mCheckpoints.empty() && RescueFloor(SavesMudokons(), mCheckpoints.back().mRescued, saved.mRescued);
    saved.mX = mAbe.mX;
    saved.mY = mAbe.mY;
    if (look)
    {
        saved.mMemory = *this;
        saved.mHasMemory = true;
        for (const auto& know : mKnowledge)
        {
            saved.mBanned[know.first] = know.second.mBannedEdges;
            saved.mLearnt[know.first] = know.second.mNav.Learnt();
        }
    }
    mCheckpoints.push_back(std::move(saved));
    mLastCheckpointFrame = mAbe.mFrame;
    if (doorSave)
    {
        mSecretDoorSave = false;
        Log("a save at the door of the secret, the last one being in another path");
    }
    mAttempt = 0;
    // (a save made on the screen swept for, later than this try's death would have come: he got there and lived, the
    // race is behind him. One made on it before then may be mid-race, with the thing after him already: the Scrabs'
    // nest, a save at 7558,798 with the Scrab at 7383 coming. Saves on the way in are dropped again at the next death,
    // SweepInstead.)
    if (mResort > 0 && ScreenKey() == mResortScreen &&
        mAbe.mFrame > mResortFrame + 2 * static_cast<u32>(mResort - 1) + mResortDeath + 30)
    {
        Log("past the race swept for (" + std::to_string(mResort) + " tries)");
        mResort = 0;
    }
    if (look)
    {
        // Somewhere no save of this run was taken yet: the tries have got him on. (Every place is kept: with only
        // the last few, ground gone over again from a save further back looked new, and the tries never ran out.
        // Nor is a long while with no try failed getting on: a tactic that waits out a Slig's beat before each
        // go at it waited 1,700 frames each time, and went at the Barracks' second screen for 50,000 frames.)
        const std::tuple<s32, s32, s32, s32> place(mAbe.mLevel * 1000 + mAbe.mPath, mAbe.mX / 25, mAbe.mY / 20, static_cast<s32>(mAbe.mMove));
        if (mSavePlaces.insert(place).second)
        {
            mTriesSince = 0;
            mTryFrames = 0;
            mTryBeganFrame = mAbe.mFrame;
            mPopFloor = 0;
            if (mTryingAgain && ++mVarySaves >= 2)
            {
                Log("that try got on" + std::string(mVary == Lookahead::Way::eAgain ? " (planned anew)" : mVary == Lookahead::Way::eQuiet ? " (sneaking)" : mVary == Lookahead::Way::eFast ? " (running)" : ""));
                mTryingAgain = false;
                mVary = Lookahead::Way::eSame;
            }
            if (mTolerant && ++mTolerantSaves >= 2)
            {
                mTolerant = false;
                Log("got on: being hurt is a failed try again");
            }
        }
    }
}

// The shift a timing past a drill takes after each death under drills on that screen
static const s32 kSweepLate[] = {0, 6, -6, 12, -12, 18, 24, -18};

std::pair<s32, s32> Bot::SweepScreen() const
{
    return {mAbe.mLevel * 1000 + mAbe.mPath, mKnow ? mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5) : -1};
}

s32 Bot::SweepLate() const
{
    const auto it = mSweepDeaths.find(SweepScreen());
    return it == mSweepDeaths.end() ? 0 : kSweepLate[it->second % 8];
}

bool Bot::BeamRoll()
{
    const Prim& prim = mPilot.Current();
    const bool crouched = mAbe.mMove == Move::eCrouch;
    // (crouched for the roll, what the task does next is stand him up again: the roll goes where the move that
    // was held up was going)
    const bool standsUp = prim.mKind == Prim::Kind::ePress && (prim.mBits & Btn::eUp) && mBeamRolling && crouched;
    const bool moves = prim.mKind == Prim::Kind::eMoveTo && prim.mGait != Gait::eRoll;
    if (!mKnow || !(moves || standsUp) || (mAbe.mMove != Move::eIdle && !crouched) || !(mBeamHeld > 150 || (mBeamRolling && crouched)))
    {
        return false;
    }
    // A roll and a hop are heard (so is a walk: only sneaking isn't), and a Slig asleep on the screen wakes
    for (const SligAt& slig : mWorld.mSligs)
    {
        if (slig.mAsleep && slig.mHalf == mAbe.mHalfScale && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5))
        {
            mBeamRolling = false;
            return false;
        }
    }
    if (mBeamRolling && mBeamHeld > 500)
    {
        // No roll fits either: as it was
        mBeamRolling = false;
        return false;
    }
    const NavGraph& nav = mKnow->mNav;
    const s32 cell = NavGraph::GridStep(mAbe.mHalfScale);
    const s32 toX = moves ? prim.mX : mBeamToX;
    const s32 dir = toX > mAbe.mX ? 1 : -1;
    const s32 here = AbeNode();
    // As far as the floor is plain and the move wants to go, three cells at most
    s32 cells = 0;
    for (s32 k = 1; k <= 3 && here >= 0; k++)
    {
        const s32 n = nav.NodeAt(mAbe.mX + dir * k * cell, mAbe.mY, mAbe.mHalfScale, 8);
        if (n < 0 || nav.Nodes()[n].mHazard || nav.Nodes()[n].mLine != nav.Nodes()[here].mLine || (toX - nav.Nodes()[n].mX) * dir < 0)
        {
            break;
        }
        cells = k;
    }
    if (!crouched)
    {
        // Standing: a hop of three cells if that fits (over whatever lies between, onto plain floor), else down
        // into a crouch to roll from
        const s32 land = here >= 0 ? nav.NodeAt(mAbe.mX + dir * 3 * cell, mAbe.mY, mAbe.mHalfScale, 8) : -1;
        const bool onward = land >= 0 && !nav.Nodes()[land].mHazard && nav.Nodes()[land].mLine == nav.Nodes()[here].mLine && (toX - nav.Nodes()[land].mX) * dir >= 0;
        if (onward && mAbe.mFacingLeft == (dir < 0) && mWorld.BeamClear(mAbe.mX, mAbe.mY, mAbe.mHalfScale, dir, 3 * cell, 24))
        {
            Log("hopping on behind the motion detector's beam");
            mPilot.Start(Prim::Press(Btn::eHop), mAbe);
            return true;
        }
        if (cells >= 1 && mWorld.BeamClear(mAbe.mX, mAbe.mY, mAbe.mHalfScale, 0, 0, 9))
        {
            Log("crouching to roll on behind the motion detector's beam");
            mBeamRolling = true;
            mBeamToX = toX;
            mPilot.Start(Prim::Press(Btn::eDown), mAbe);
            return true;
        }
        return false;
    }
    for (; cells >= 1; cells--)
    {
        if (mWorld.BeamClear(mAbe.mX, mAbe.mY, mAbe.mHalfScale, dir, cells * cell, 4 * cells + (crouched ? 4 : 12)))
        {
            Log("rolling " + std::to_string(cells) + " cells behind the motion detector's beam");
            mBeamRolling = true;
            mBeamToX = toX;
            mPilot.Start(Prim::MoveTo(mAbe.mX + dir * cells * cell, Gait::eRoll), mAbe);
            return true;
        }
    }
    return false;
}

bool Bot::PennedGreeterBeams() const
{
    const NavGraph& nav = mKnow->mNav;
    std::vector<s32> penned;
    for (const Entity& greeter : mWorld.mEntities)
    {
        if (greeter.mKind != EntityKind::eGreeter || greeter.mGone || greeter.mHalf != mAbe.mHalfScale || std::abs(greeter.mY2 - mAbe.mY) > 150 || std::abs(greeter.CentreX() - mAbe.mX) > 400)
        {
            continue;
        }
        bool shut = false;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            shut = shut || (f.mKind == FeatureKind::eBarrier && f.mSolid && !f.mBeam && f.mSwitch > 1 && f.mHalf == greeter.mHalf && f.mY1 <= greeter.mY2 + 10 && f.mY2 >= greeter.mY2 - 40 &&
                            f.mX2 >= std::min(greeter.CentreX(), mAbe.mX) && f.mX1 <= std::max(greeter.CentreX(), mAbe.mX) && mWorld.Switch(f.mSwitch) == (f.mStartClosed ? 0 : 1));
        }
        if (!shut)
        {
            return false;
        }
        penned.push_back(greeter.CentreX());
    }
    if (penned.empty())
    {
        return false;
    }
    // (and every beam about him is one of theirs)
    for (const BeamAt& beam : mWorld.mBeams)
    {
        if (beam.mHalf != mAbe.mHalfScale || std::abs((beam.mX1 + beam.mX2) / 2 - mAbe.mX) > 400)
        {
            continue;
        }
        bool theirs = false;
        for (const s32 x : penned)
        {
            theirs = theirs || std::abs((beam.mX1 + beam.mX2) / 2 - x) <= 300;
        }
        if (!theirs)
        {
            return false;
        }
    }
    return true;
}

bool Bot::BeamHolds() const
{
    if (mWorld.mBeams.empty() || !mAbe.mValid)
    {
        return false;
    }
    // (AO: not with a flying mine about him: the detectors' alarm sets them going, and one going already has done its
    // worst there. The Stock Yards' way back, the screen of lever 22: kept still for the beam under the loop of the mine
    // it had set off, it came round onto him.)
    if (!mIsAe)
    {
        for (const BombCycle::Seen& bomb : mWorld.mBombs)
        {
            if (std::abs(bomb.mX / 256 - mAbe.mX) <= 200 && std::abs(bomb.mY / 256 - mAbe.mY) <= 150)
            {
                return false;
            }
        }
    }
    // (AO: nor while a Slog is lured onto a mine (SlogMineTask): it is on its way, and kept still for a beam in the pit he
    // was stood at 415 for 33 frames as it came, short of the cell out of the blast. The Stock Yards' way back, path 2.)
    if (!mIsAe && dynamic_cast<const SlogMineTask*>(mTask.get()) != nullptr)
    {
        return false;
    }
    // (AE, saving them: nor for the beam of a Greeter shut away from him by a slam door on its floor: it comes after him
    // only as far as the door, and zaps no further than 60 from itself. Necrum's path 5, secret 12: the Greeter of 2375
    // behind the slam door of 2450, its beam over the door onto 2562 where he runs to jump for the ledge.)
    if (mIsAe && SavesMudokons() && mKnow && PennedGreeterBeams())
    {
        return false;
    }
    // Only where holding still is a thing he can do: standing, crouched, or walking (he stops at the next cell)
    const bool still = mAbe.mMove == Move::eIdle || mAbe.mMove == Move::eCrouch;
    if (!still && mAbe.mMove != Move::eWalk && mAbe.mMove != Move::eSneak)
    {
        return false;
    }
    const Prim& prim = mPilot.Current();
    // (AE: a button act, a held Wait or a Press, that has begun is let play out. Held back in its last frames by the beam and let go 26 frames
    // later, the Pilot played its owed frame: a second slap on the UXB, in the beam, that turned it on again. The Mines' path 5, 2887.)
    if (mIsAe && mPilot.Begun() && ((prim.mKind == Prim::Kind::eWait && prim.mBits != 0) || prim.mKind == Prim::Kind::ePress))
    {
        return false;
    }
    const s32 facing = mAbe.mFacingLeft ? -1 : 1;
    s32 dir = 0;
    s32 travel = 0;
    s32 frames = 12;
    switch (prim.mKind)
    {
        case Prim::Kind::eWait:
            if (prim.mBits == 0)
            {
                return false;
            }
            frames = std::max(12, prim.mFrames);
            break;
        case Prim::Kind::eMoveTo:
            dir = prim.mX > mAbe.mX ? 1 : -1;
            // (a cell at a time: 25 on and about 13 frames to be standing again)
            travel = prim.mGait == Gait::eRun ? 120 : 25;
            frames = prim.mGait == Gait::eRun ? 24 : 13;
            // (AE: a walk in its loop is let go of only at a footfall, 18 frames on at most, and the stop is 4 more: held for a beam
            // due in 13 frames, he walked on 11 frames and 45 px into it. The Mines' path 5, back from the UXB of 2437 with the beam
            // of 2300..2527 coming up behind him at 4 px a frame to his 2.8: it woke the Slig of 2762 at 2323.)
            if (mIsAe && !still && prim.mGait != Gait::eRun && prim.mGait != Gait::eRoll)
            {
                travel = 60;
                frames = 22;
            }
            if (prim.mGait == Gait::eRoll)
            {
                // (begun by BeamRoll when it fitted: it is let run)
                return false;
            }
            break;
        case Prim::Kind::eFace:
            break;
        case Prim::Kind::ePress:
            if (mBeamRolling && mAbe.mMove == Move::eCrouch && (prim.mBits & Btn::eUp))
            {
                // Crouched to roll on: not stood up again while that may still be done
                return true;
            }
            if (mBeamRolling || mBeamHeld == 0)
            {
                // (begun by BeamRoll when it fitted, or already under way)
                if (!still)
                {
                    return false;
                }
            }
            if (prim.mBits & Btn::eHop)
            {
                dir = facing;
                travel = 75;
                frames = 24;
            }
            else
            {
                frames = 9;
            }
            break;
        case Prim::Kind::eWalkOff:
            dir = prim.mFaceLeft ? -1 : 1;
            travel = 60;
            frames = 32;
            break;
        case Prim::Kind::eRunJump:
            dir = prim.mFaceLeft ? -1 : 1;
            travel = 220;
            frames = 50;
            break;
        case Prim::Kind::eRunWell:
            dir = prim.mFaceLeft ? -1 : 1;
            travel = std::abs(prim.mX - mAbe.mX) + 25;
            frames = 30;
            break;
        case Prim::Kind::eLift:
            return false;
    }
    if (mAbe.mHalfScale)
    {
        travel /= 2;
    }
    return !mWorld.BeamClear(mAbe.mX, mAbe.mY, mAbe.mHalfScale, dir, travel, frames);
}

void Bot::ThrowBegun(u32 mine, const ThrowSpot& spot)
{
    mThrowPending = true;
    mThrowFrame = mAbe.mFrame;
    mThrowMine = mine;
    mThrowSpot = spot;
    mThrowSeen.clear();
}

void Bot::ThrowMissed()
{
    if (mThrowPending && mKnow)
    {
        // What the table said and what the rock did: the first frame they part is where the table is wrong
        const Entity* mine = mWorld.Find(mThrowMine);
        if (mine && mThrowSpot.mNode >= 0 && mThrowSpot.mNode < static_cast<s32>(mKnow->mNav.Nodes().size()))
        {
            const NavNode& from = mKnow->mNav.Nodes()[mThrowSpot.mNode];
            const s32 mineNode = mKnow->mNav.NodeAt(mine->CentreX(), mine->mY2, mine->mHalf, 12);
            const ThrowArc::Point target{mineNode >= 0 ? mKnow->mNav.Nodes()[mineNode].mX : mine->CentreX(), mineNode >= 0 ? mKnow->mNav.Nodes()[mineNode].mY : mine->mY2};
            const ThrowArc::Flight flight = ThrowArc::Throw(mKnow->mNav, from.mX, from.mY, from.mHalf, target.mX < from.mX, mThrowSpot.mKind, &target);
            std::string text = "missed throw " + std::to_string(static_cast<s32>(mThrowSpot.mKind)) + " from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " at " + std::to_string(target.mX) + "," + std::to_string(target.mY) + ": to hit on frame " + std::to_string(flight.mHit) + (flight.mSure ? "" : " (not sure)") + "; table";
            for (std::size_t i = 0; i < flight.mPoints.size() && i < 45; i++)
            {
                text += " " + std::to_string(flight.mPoints[i].mX) + "," + std::to_string(flight.mPoints[i].mY);
            }
            text += "; game";
            for (const ThrowArc::Point& p : mThrowSeen)
            {
                text += " " + std::to_string(p.mX) + "," + std::to_string(p.mY);
            }
            Log(text);
        }
        mKnow->mBadThrows.insert(std::make_tuple(mThrowMine, mThrowSpot.mNode, static_cast<s32>(mThrowSpot.mKind)));
    }
    mThrowPending = false;
}

void Bot::ThrowHit()
{
    mThrowPending = false;
}

bool Bot::ThrowIsBad(u32 mine, const ThrowSpot& spot) const
{
    return mKnow && mKnow->mBadThrows.count(std::make_tuple(mine, spot.mNode, static_cast<s32>(spot.mKind))) != 0;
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

// AE, saving them: in a secret gone into past a Scrab (mSecretPortal), after a few deaths or failed tries in it, its
// Mudokons are given up on
void Bot::SecretFailed()
{
    // (gone back to before it: called and led again, SecretMudsStep)
    if (mSecretPortal >= 0)
    {
        mSecretCalled = false;
        mSecretLed = false;
        mSecretFetched = false;
    }
    mSecretDrawn = 0;
    // (a path gone into by a well: its count kept for the next time it is gone into, and the path itself given up)
    if (mSecretPortal == kSecretByWell)
    {
        mSecretPathDeaths[mSecretPath] = mSecretDeaths + 1;
        if (mSecretDeaths + 1 >= 3)
        {
            mSecretPathsGivenUp.insert(mSecretPath);
        }
    }
    if (mSecretPortal >= 0 && ++mSecretDeaths >= 3)
    {
        for (u32 id : mSecretMuds)
        {
            mSecretsGivenUp.insert({mSecretPath, id});
        }
        Log("giving up on the secret past the Scrab: " + std::to_string(mSecretDeaths) + " deaths in it");
        mSecretPortal = -1;
    }
}

bool Bot::IntoSecret(s32 through, bool notHere)
{
    const NavGraph& nav = mKnow->mNav;
    const NavNode& out = nav.Nodes()[nav.Edges()[through].mTo];
    const s32 outCam = nav.CameraOf(out.mX, out.mY - 5);
    const s32 abeCam = notHere ? nav.CameraOf(mAbe.mX, mAbe.mY - 5) : -2;
    const s32 path = mAbe.mLevel * 1000 + mAbe.mPath;
    std::set<u32> muds;
    for (const Entity& e : mWorld.mEntities)
    {
        const s32 cam = nav.CameraOf(e.CentreX(), e.mY2 - 5);
        if (e.mKind == EntityKind::eMudokon && !e.mGone && mSecretsGivenUp.count({path, e.mId}) == 0 && cam != abeCam && e.CentreX() / 375 == out.mX / 375 && e.mY2 > out.mY - 260 &&
            (cam == outCam || e.mY2 > out.mY))
        {
            muds.insert(e.mId);
        }
    }
    if (muds.empty())
    {
        return false;
    }
    mSecretMuds = muds;
    mSecretPortal = through;
    mSecretPath = path;
    mSecretByWells = false;
    const auto outDeaths = mSecretOutDeaths.find(path);
    mSecretDeaths = mIsAe && SavesMudokons() && outDeaths != mSecretOutDeaths.end() ? outDeaths->second : 0;
    mSecretDashPath = path;
    mSecretDashMuds = muds;
    mSecretOutX = out.mX;
    mSecretOutY = out.mY;
    mSecretCalled = false;
    mSecretLed = false;
    mSecretFetched = false;
    mSecretDrawn = 0;
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mId == *muds.begin())
        {
            mSecretMudX = e.CentreX();
            mSecretMudY = e.mY2;
        }
    }
    std::string ids;
    for (u32 id : mSecretMuds)
    {
        ids += " #" + std::to_string(id);
    }
    Log("into a secret: no saves until its Mudokons (" + ids + " ) are saved; given up on after 3 deaths in it");
    return true;
}

// (a Mudokon's way on foot from one cell to another, as Domain's led one has it: walks, falls and lifts; whether a drill at
// work is on it)
static bool SecretMudWay(const NavGraph& nav, const World& world, s32 from, s32 to, std::vector<s32>& way, bool& drills, bool* mayRun = nullptr)
{
    const NavGraph::EdgeCost mudWalk = [](const NavEdge& e)
    {
        return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? e.mCost : -1;
    };
    way.clear();
    drills = false;
    if (mayRun)
    {
        *mayRun = false;
    }
    if (from < 0 || to < 0 || (from != to && !nav.FindPath(from, to, mudWalk, way)))
    {
        return false;
    }
    for (const s32 idx : way)
    {
        for (s32 high = 0; high < 2; high++)
        {
            const Entity* drill = Domain::DrillAt(nav, world, nav.Edges()[idx].mTo, high != 0);
            drills = drills || (drill && world.SweepRuns(*drill));
            // (one a switch turns on and off: at work when that is as it is wanted, as a lever he is to pull turns it)
            if (mayRun && drill && drill->mInputs[0] == 1)
            {
                *mayRun = true;
            }
        }
    }
    return true;
}

// (one listening to him: following or told to wait, Brain_4_ListeningToAbe, not lost attention)
static bool SecretMudListens(const Entity& mud)
{
    return mud.mFollowing || (mud.mState / 100 == 4 && mud.mState % 100 != 22);
}

s32 Bot::SecretChantFrom(u32 mudId, u32 portalId) const
{
    if (!mIsAe || !SavesMudokons() || !mKnow || mSecretPortal < 0 || mSecretDashMuds.count(mudId) == 0)
    {
        return -1;
    }
    const NavGraph& nav = mKnow->mNav;
    const Entity* mud = mWorld.Find(mudId);
    const Entity* portal = mWorld.Find(portalId);
    // (listening or not: one scrubbing goes for an open portal too, Brain_2_CrouchScrub's FindBirdPortal)
    if (!mud || !portal || mud->mGone)
    {
        return -1;
    }
    const s32 mx = mud->mLive ? mud->mLiveX : mud->CentreX();
    const s32 my = mud->mLive ? mud->mLiveY : mud->mY2;
    if (std::abs(my - portal->mY2) > 12 || std::abs(portal->CentreX() - mx) >= 368)
    {
        return -1;
    }
    const s32 pnode = Domain::UseNode(nav, *portal, nullptr);
    std::vector<s32> way;
    bool drills = false;
    if (!SecretMudWay(nav, mWorld, nav.NodeAt(mx, my, mud->mHalf, 30), pnode, way, drills) || drills || Domain::GateBetween(nav, mWorld, mx, portal->CentreX(), my, mud->mHalf))
    {
        return -1;
    }
    return pnode;
}

std::unique_ptr<Task> Bot::SecretMudsStep(bool waitOnly, bool fetchOnly)
{
    const s32 path = mAbe.mLevel * 1000 + mAbe.mPath;
    if (waitOnly)
    {
        mSecretWordPending = false;
    }
    if (!mIsAe || !SavesMudokons() || !mKnow || mSecretDashPath != path || (!waitOnly && !mAbe.Settled()))
    {
        return nullptr;
    }
    const NavGraph& nav = mKnow->mNav;
    const s32 abeNode = AbeNode();
    if (abeNode < 0)
    {
        return nullptr;
    }
    std::vector<const Entity*> muds;
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && !e.mGone && mSecretDashMuds.count(e.mId) != 0)
        {
            muds.push_back(&e);
        }
    }
    const s32 abeCam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
    if (!muds.empty() && mSecretPortal >= 0)
    {
        std::vector<u32> ids;
        bool callable = !mSecretCalled && !waitOnly && !fetchOnly;
        s32 mudNode = -1;
        bool oneLine = true;
        for (const Entity* m : muds)
        {
            ids.push_back(m->mId);
            const s32 mx = m->mLive ? m->mLiveX : m->CentreX();
            const s32 my = m->mLive ? m->mLiveY : m->mY2;
            // Called down: from a floor over theirs on their screen, before he goes on (the guide: before the lever that
            // drops him in after them, and lets the Fleeches out)
            callable = callable && !SecretMudListens(*m) && m->mHalf == nav.Nodes()[abeNode].mHalf && nav.CameraOf(mx, my - 5) == abeCam && my > mAbe.mY + 40;
            const s32 node = nav.NodeAt(mx, my, m->mHalf, 30);
            oneLine = oneLine && node >= 0 && (mudNode < 0 || nav.Nodes()[node].mLine == nav.Nodes()[mudNode].mLine);
            mudNode = mudNode < 0 ? node : mudNode;
        }
        if (callable)
        {
            mSecretCalled = true;
            Log("the secret's Mudokons are on a floor under his, on his screen: called down after him first");
            return std::make_unique<SecretMudsTask>(SecretMudsTask::Mode::eCallDown, ids, -1, 0, 0);
        }
        // Led to wait: on his floor, with a drill at work on their way to the portal. Where their way comes onto the
        // portal's floor is where they wait; he goes a cell on past it, away from the portal, and they stop there.
        const Entity* portal = nullptr;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eBirdPortal && !e.mGone && mudNode >= 0 &&
                (!portal || std::abs(e.CentreX() - nav.Nodes()[mudNode].mX) + std::abs(e.mY2 - nav.Nodes()[mudNode].mY) <
                                std::abs(portal->CentreX() - nav.Nodes()[mudNode].mX) + std::abs(portal->mY2 - nav.Nodes()[mudNode].mY)))
            {
                portal = &e;
            }
        }
        if (!mSecretLed && oneLine && portal && nav.Nodes()[mudNode].mLine == nav.Nodes()[abeNode].mLine)
        {
            const s32 pnode = Domain::UseNode(nav, *portal, nullptr);
            std::vector<s32> way;
            bool drills = false;
            bool mayRun = false;
            if (pnode >= 0 && SecretMudWay(nav, mWorld, mudNode, pnode, way, drills, &mayRun) && (drills || (waitOnly && mayRun)))
            {
                // (followers on his screen are told to wait where they stand: the word alone, no led walk first. Before the lever that
                // turns the drills on, as well: the Mudanchee hub's Secret 13, "wait" said where they stand beside the lever)
                bool followers = true;
                bool onScreen = true;
                bool waiting = true;
                for (const Entity* m : muds)
                {
                    followers = followers && m->mFollowing;
                    waiting = waiting && m->mState / 100 == 4 && !m->mFollowing;
                    onScreen = onScreen && nav.CameraOf(m->mLive ? m->mLiveX : m->CentreX(), (m->mLive ? m->mLiveY : m->mY2) - 5) == abeCam;
                }
                if (!waiting && SecretMudsTask::WordsFor(followers, onScreen, true, true) == SecretMudsTask::Words::eWait)
                {
                    // (said once he is at rest among them: till then the caller stands by, SecretWordPending)
                    if (!mAbe.Settled() || mAbe.mMove != Move::eIdle)
                    {
                        mSecretWordPending = true;
                        return nullptr;
                    }
                    mSecretLed = true;
                    return std::make_unique<SecretMudsTask>(SecretMudsTask::Mode::eWaitWhereTheyStand, ids, -1, 0, 0);
                }
                if (waitOnly)
                {
                    return nullptr;
                }
                s32 wait = -1;
                for (const s32 idx : way)
                {
                    const s32 to = nav.Edges()[idx].mTo;
                    if (wait < 0 && nav.Nodes()[to].mLine == nav.Nodes()[pnode].mLine)
                    {
                        wait = to;
                    }
                }
                if (wait >= 0)
                {
                    const NavNode& w = nav.Nodes()[wait];
                    const s32 dir = portal->CentreX() > w.mX ? 1 : -1;
                    s32 stand = nav.NodeAt(w.mX - dir * NavGraph::GridStep(w.mHalf), w.mY, w.mHalf, 10);
                    stand = stand >= 0 && nav.Nodes()[stand].mLine == w.mLine ? stand : wait;
                    mSecretLed = true;
                    Log("a drill at work on the way of the secret's Mudokons to the portal: led to " + std::to_string(w.mX) + "," + std::to_string(w.mY) + " to wait there, from " +
                        std::to_string(nav.Nodes()[stand].mX));
                    return std::make_unique<SecretMudsTask>(SecretMudsTask::Mode::eLeadToWait, ids, stand, w.mX, w.mY);
                }
            }
        }
        if (waitOnly)
        {
            return nullptr;
        }
        // Fetched: they wait on a floor over his on his screen, their way to the portal clear (the drills stopped): all o' ya and follow
        // me from here, and he goes on along his floor to a cell 36 or more past the end they walk off, where they come down after him
        // (they step off only when he is that far on). The hand run of Secret 13: "all o' ya", "follow me" from 962,1240, run left to 787.
        if (portal && mSecretLed && !mSecretFetched && !waitOnly && mudNode >= 0)
        {
            bool fetch = true;
            for (const Entity* m : muds)
            {
                const s32 my = m->mLive ? m->mLiveY : m->mY2;
                fetch = fetch && !m->mFollowing && m->mHalf == nav.Nodes()[abeNode].mHalf && nav.CameraOf(m->mLive ? m->mLiveX : m->CentreX(), my - 5) == abeCam && my < mAbe.mY - 40;
            }
            const s32 pnode = Domain::UseNode(nav, *portal, nullptr);
            std::vector<s32> way;
            bool drills = false;
            if (fetch && pnode >= 0 && SecretMudWay(nav, mWorld, mudNode, pnode, way, drills) && !drills)
            {
                s32 stand = -1;
                for (const s32 idx : way)
                {
                    if (nav.Edges()[idx].mKind == EdgeKind::eFall)
                    {
                        stand = GoToTask::FetchStand(nav, nav.Edges()[idx], nav.Nodes()[abeNode].mLine, nav.Nodes()[abeNode].mHalf);
                        break;
                    }
                }
                if (stand >= 0)
                {
                    mSecretFetched = true;
                    Log("the secret's Mudokons wait on a floor over his and their way to the portal is clear: called, and he goes on to " + std::to_string(nav.Nodes()[stand].mX) + "," +
                        std::to_string(nav.Nodes()[stand].mY) + ", where they come down after him");
                    return std::make_unique<SecretMudsTask>(SecretMudsTask::Mode::eFetch, ids, stand, 0, 0);
                }
            }
        }
        if (fetchOnly)
        {
            return nullptr;
        }
        // Chanted for as soon as their way to the portal is clear (the drills stopped), all at once, from where the portal
        // is used: not by the plan's way, which went back to them first. (e5: walked back to 837,1240 for the rescue
        // step, he was on the left as the Fleeches were let out, they came down through the gap, and one Mudokon was
        // killed.)
        if (portal && (mSecretCalled || mSecretLed))
        {
            bool all = true;
            for (const Entity* m : muds)
            {
                all = all && SecretChantFrom(m->mId, portal->mId) >= 0;
            }
            const s32 from = all ? SecretChantFrom(muds[0]->mId, portal->mId) : -1;
            if (from >= 0)
            {
                Log("the secret's Mudokons have a clear way to the portal: chanted for from " + std::to_string(nav.Nodes()[from].mX) + "," + std::to_string(nav.Nodes()[from].mY) + " at once");
                auto rescue = std::make_unique<RescueTask>(muds[0]->mId, portal->mId);
                rescue->ChantFrom(from);
                return rescue;
            }
        }
        return nullptr;
    }
    if (!muds.empty() || waitOnly || fetchOnly)
    {
        return nullptr;
    }
    // All saved: the way out, a well by where they were, not gone for while Fleeches are let out over it or crawl by it.
    // They crawl to under where he is: he waits at the end of his floor away from it. (The Mudanchee hub's Secret 13: let
    // out 790 frames after he dropped in, onto the well's floor; with him at 1062 they crawled to 1079..1087 and he got
    // into the well at 1037 by them, x10.)
    s32 wellX = 0;
    s32 wellY = 0;
    s32 best = -1;
    for (const NavEdge& e : nav.Edges())
    {
        const NavNode& n = nav.Nodes()[e.mFrom];
        const s32 d = std::abs(n.mX - mSecretMudX) + std::abs(n.mY - mSecretMudY);
        if (e.mKind == EdgeKind::eWell && (best < 0 || d < best))
        {
            best = d;
            wellX = n.mX;
            wellY = n.mY;
        }
    }
    if (best < 0 || best > 400 || mSecretDrawn >= 60)
    {
        return nullptr;
    }
    bool near = false;
    for (const RockAt& f : mWorld.mFleechesAwake)
    {
        near = near || (std::abs(f.mX - wellX) < 120 && f.mY < wellY - 20 && f.mY > wellY - 160) || (std::abs(f.mY - wellY) <= 15 && std::abs(f.mX - wellX) < 40);
    }
    if (!near)
    {
        return nullptr;
    }
    // (only from the well's far side from where the way out goes, as he is after the chant: drawn further off it there.
    // Gone on past it already, there is no cell that draws them off his way: h4 spun on a draw-off to 762.)
    if (mAbe.mX < wellX)
    {
        return nullptr;
    }
    const s32 side = 1;
    s32 stand = abeNode;
    for (s32 k = 0; k < static_cast<s32>(nav.Nodes().size()); k++)
    {
        const NavNode& n = nav.Nodes()[k];
        if (n.mLine == nav.Nodes()[abeNode].mLine && nav.CameraOf(n.mX, n.mY - 5) == abeCam && (n.mX - nav.Nodes()[stand].mX) * side > 0)
        {
            stand = k;
        }
    }
    if (mSecretDrawn++ == 0)
    {
        Log("the secret's Mudokons saved; Fleeches let out over its way out (the well at " + std::to_string(wellX) + "," + std::to_string(wellY) + ") or by it: drawn off to " +
            std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY) + " and waited for");
    }
    return std::make_unique<SecretMudsTask>(SecretMudsTask::Mode::eDrawOff, std::vector<u32>{}, stand, 0, 0);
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

s32 Bot::ScreenKey() const
{
    // (by where he is on the nav graph's screens, not the map's camera: that changes some frames after he has crossed
    // into the next screen, and a save made in between was taken for one before the race)
    const s32 cam = mKnow ? mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5) : mAbe.mCamera;
    return (mAbe.mLevel * 1000 + mAbe.mPath) * 1000 + cam;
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

// Whether the goal has a plan with one of the actions left out
bool Bot::PlanWithout(const Goap::State& start, const std::vector<Goap::Fact>& goal, const std::vector<Goap::Action>& actions, std::size_t skip)
{
    std::vector<Goap::Action> rest;
    rest.reserve(actions.size());
    for (std::size_t i = 0; i < actions.size(); i++)
    {
        if (i != skip)
        {
            rest.push_back(actions[i]);
        }
    }
    return Goap::Planner::Find(start, goal, rest, 1500).mFound;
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

// The plan in hand, if it still holds from here: what is left of it, or a way that is much cheaper by now
// (openGoals: how many Mudokons can be got at now)
Goap::Plan Bot::KeptPlan(const Domain& domain, const std::vector<Goap::Action>& actions, std::size_t openGoals)
{
    // The plan in hand still holds from here (what is left of it can be done as things are and gets its goal):
    // on with it, without thinking it all out again
    // (not when a Mudokon can be got at that couldn't be when it was made, and the plan is for something else)
    // (nor a plan that only tries what a switch does, once there is a way out: FeeCo's path 4, where the bones
    // he had gone for made the way on, and he went back past the Sligs to try a mine with one)
    bool keep = mKeptForMudokon || openGoals <= mKeptOpen;
    if (keep && !mKeptPlan.empty() && mKeptGoalId.Is(GoalKind::eTrySwitch) && Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, actions).mFound)
    {
        Log("there is a way out now: no more of " + mKeptGoalName);
        keep = false;
    }
    // (AO: nor a plan out of the path with no rocks in hand, where a sack of rocks is hopped into: the stock-up before
    // leaving is looked at first (PlanAndAct). The Stock Yards' way back, path 4: the plan out kept on past the last of the
    // flying mines, and he left for path 3 with none.)
    // (nor with fewer than that sack gives, while a round of throwing one down for it is left: the Stock Yards' way back,
    // path 4, the last flying mine took one of two and he left for path 3 with one)
    if (keep && !mIsAe && (mWorld.mRocks == 0 || mStockRounds < kStockRounds) && std::find(mKeptGoal.begin(), mKeptGoal.end(), Goap::Fact{Key::kExited, 1}) != mKeptGoal.end())
    {
        for (const Goap::Action& a : actions)
        {
            const DomainStep& st = domain.mSteps[a.mTag];
            s32 gives = 1;
            for (const Goap::Fact& f : a.mEffects)
            {
                gives = f.mKey == Key::kRocks ? f.mValue : gives;
            }
            if (st.mKind == StepKind::eRocks && st.mOther == 1 && mWorld.mRocks < gives)
            {
                keep = false;
                break;
            }
        }
        // (nor, with none in hand, where a plain sack of rocks is or a rock lies about: the stock-up looks at those. The
        // Stock Yards' way back, path 3: the plan out kept on past the last rock, spent on Mine#2004, and he left for path
        // 2 with none, back past RockSack#6010.)
        bool plain = false;
        for (const Goap::Action& a : mWorld.mRocks == 0 ? actions : NoneOf<Goap::Action>())
        {
            const DomainStep& st = domain.mSteps[a.mTag];
            plain = plain || (st.mKind == StepKind::eRocks && st.mOther == 0 && std::find_if(a.mEffects.begin(), a.mEffects.end(), [](const Goap::Fact& f) { return f.mKey == Key::kRocks; }) != a.mEffects.end());
        }
        if (keep && mWorld.mRocks == 0 && (plain || !mWorld.mLooseRocks.empty()) && RockSackHere(mWorld))
        {
            keep = false;
        }
        // (nor, with none in hand, where a boom machine of the path gives one: the stock-up looks at it. The Rupture Farms
        // return's path 4: the plan out [Throw a grenade at Slig#6004, Exit to path 8] was made with the grenade for 6004 in
        // hand, which the stock-up took for its stock; kept on past the throw, he went into path 8 with none for the Slog its
        // door's zone wakes.)
        for (std::size_t i = 0; keep && mWorld.mRocks == 0 && i < actions.size(); i++)
        {
            const DomainStep& st = domain.mSteps[actions[i].mTag];
            if (st.mKind != StepKind::eRocks || st.mOther != 0)
            {
                continue;
            }
            for (std::size_t k = 0; k < mWorld.mEntities.size() && k < mWorld.mTlvs.size(); k++)
            {
                // (one on his screen or the next only: not the hub's behind lever 140 among its Sligs, which the stock-up then
                // went for over and over, "Leave it alone and keep going")
                const Entity& machine = mWorld.mEntities[k];
                if (machine.mId == st.mEntity && static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType == ReliveTypes::eBoomMachine &&
                    std::abs(machine.CentreX() - mAbe.mX) <= 1024 && std::abs(machine.mY2 - mAbe.mY) <= 240)
                {
                    keep = false;
                }
            }
        }
    }
    Goap::Plan best;
    for (std::size_t skip = 0; keep && skip < mKeptPlan.size() && !best.mFound; skip++)
    {
        Goap::Plan kept;
        Goap::State state = domain.mStart;
        // (a step had only to spare a Slig, Key::kSparing, was planned that way and holds as one)
        state.Set(Key::kSparing, 1);
        bool holds = true;
        for (std::size_t i = skip; i < mKeptPlan.size() && holds; i++)
        {
            holds = false;
            for (std::size_t a = 0; a < actions.size(); a++)
            {
                if (actions[a].mName == mKeptPlan[i] && Goap::Planner::Can(state, actions[a]))
                {
                    const Goap::State before = state;
                    Goap::Planner::Do(state, actions[a]);
                    // (a step that gives nothing it does not have already is one that is done: a bone thrown to
                    // Slogs, with the bone lying there, still spends a bone)
                    holds = !(state == before) && !before.HasAll(actions[a].mEffects);
                    kept.mSteps.push_back(static_cast<s32>(a));
                    kept.mCost += std::max(1, actions[a].mCost);
                    break;
                }
            }
        }
        if (holds && !domain.mStart.HasAll(mKeptGoal) && state.HasAll(mKeptGoal))
        {
            kept.mFound = true;
            best = kept;
            // (a plan with something dear left in it, made when there was no other way: looked at again, and
            // the way that is 400 cheaper by now is taken. The Barracks' path 14: planned at its door, where no
            // flying Slig is to be had, the lever under one was his to pull; kept, he went for it when the
            // flying Slig the lever before it lets out could have.)
            if (kept.mCost >= 1500)
            {
                Goap::Plan fresh = Goap::Planner::Find(domain.mStart, mKeptGoal, actions);
                // (AO, saving them: with the Sligs another goal needs as they are spared here too, as when the goal was planned,
                // K4: the grenade's cheaper plan of a few frames later undid the lure and take-over. The Rupture Farms return's path 10.)
                if (!mIsAe && SavesMudokons() && fresh.mFound)
                {
                    std::vector<std::vector<Goap::Fact>> others;
                    std::set<u32> sligKeys;
                    for (const s32 sw : mLevel.Wanted(mAbe.mPath))
                    {
                        if (mWorld.Switch(sw) == 0)
                        {
                            others.push_back({{Key::Switch(sw), 1}});
                        }
                    }
                    for (const Entity& e : mWorld.mEntities)
                    {
                        if (e.mKind == EntityKind::eSlig && !e.mGone)
                        {
                            sligKeys.insert(Key::Mud(e.mId));
                        }
                    }
                    fresh = PlanSparingWantedSligs(domain.mStart, mKeptGoal, actions, fresh, others, sligKeys, nullptr);
                }
                // (AE, saving them: not from a path off the way worth the detour (mSideTripExits) to another way out. Bonewerkz'
                // path 2: the plan for path 3's ten by the mine car became the door back to path 1 at 924 for 2463 once out of
                // the car, the side trip was dropped, and the car ride back left him stuck in its shaft three times.)
                const bool keepTrip = mIsAe && SavesMudokons() && !kept.mSteps.empty() && !fresh.mSteps.empty() &&
                                      mSideTripExits.count(actions[static_cast<std::size_t>(kept.mSteps.back())].mName) != 0 &&
                                      mSideTripExits.count(actions[static_cast<std::size_t>(fresh.mSteps.back())].mName) == 0;
                // (AO, saving them: nor one with no way out after it where the plan in hand has one: a rescue planned with its way
                // out, Rupture Farms' path 15's #15016 with the kill of Slig#2002 for the hoist back up, was replaced after its
                // first step by the plain cheaper one, the kill left out, which has none)
                const bool losesWayOut = !mIsAe && SavesMudokons() && fresh.mFound && Goap::Planner::Find(state, {{Key::kExited, 1}}, actions).mFound &&
                                         !Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, fresh, actions), {{Key::kExited, 1}}, actions).mFound;
                if (fresh.mFound && !fresh.mSteps.empty() && fresh.mCost + 400 < kept.mCost && !keepTrip && !losesWayOut)
                {
                    Log("the plan in hand has a cheaper way by now (" + std::to_string(fresh.mCost) + " for " + std::to_string(kept.mCost) + "): that one");
                    best = fresh;
                }
            }
        }
    }
    return best;
}

// What Sligs the grenades to be had in this path are for (World::mNoGrenadeFor), for the planning to come
void Bot::NoteGrenadeTargets(const PathKnowledge* know, s32 abeNode)
{
    // A Slig a grenade is to be thrown at, and no grenade to be had yet: none on him, none had in this path so
    // far, and no way to its machine as things are. Its floor is then a floor like any other, got by as
    // such Sligs are elsewhere. (The Barracks' path 1 from its first screen: the machine is twelve screens on,
    // behind the Slig that stands guard at 2137,1739, and with that Slig's floor shut until it was blown up
    // there was no plan at all. The walkthrough: "roll off the edge to land hanging below the Slig. Once he
    // turns away from you again, hoist up and quickly run and jump up to the next ledge above him".)
    if (mIsAe && know)
    {
        mWorld.mNoGrenadeFor.clear();
        const Entity* machine = nullptr;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eRockSack && e.mInputs[1] == 2 && !e.mGone && (!machine || std::abs(e.CentreX() - mAbe.mX) + std::abs(e.mY2 - mAbe.mY) < std::abs(machine->CentreX() - mAbe.mX) + std::abs(machine->mY2 - mAbe.mY)))
            {
                machine = &e;
            }
        }
        mWorld.mBoomReached = mWorld.mBoomReached || (machine && mWorld.mRocks > 0);
        if (machine && !mWorld.mBoomReached)
        {
            std::set<u32> flown;
            for (const Entity& spawner : mWorld.mEntities)
            {
                if (spawner.mKind == EntityKind::eFlierSpawner)
                {
                    for (const Domain::FlierTarget& target : Domain::FlierTargets(know->mNav.Input(), mWorld, spawner))
                    {
                        flown.insert(target.mSlig);
                    }
                }
            }
            // (a machine there is a way to as things are, with those floors kept off, is one to go to first: the
            // boom machine's rooms of that path, where the machine is a screen further off than the Sligs the
            // grenades are for)
            bool reached = false;
            {
                const NavGraph& nav = know->mNav;
                std::set<s32> machines;
                for (const Entity& e : mWorld.mEntities)
                {
                    if (e.mKind == EntityKind::eRockSack && e.mInputs[1] == 2 && !e.mGone)
                    {
                        machines.insert(Domain::UseNode(nav, e, nullptr));
                    }
                }
                std::vector<char> seen(nav.Nodes().size(), 0);
                std::vector<s32> open;
                if (abeNode >= 0)
                {
                    open.push_back(abeNode);
                    seen[abeNode] = 1;
                }
                while (!open.empty() && !reached)
                {
                    const s32 cur = open.back();
                    open.pop_back();
                    reached = machines.count(cur) != 0;
                    for (s32 k = 0; k < nav.Nodes()[cur].mEdgeCount; k++)
                    {
                        const NavEdge& e = nav.Edges()[nav.Nodes()[cur].mFirstEdge + k];
                        s32 switchId = 0;
                        s32 openValue = 0;
                        if (seen[e.mTo] || (nav.Condition(e, &switchId, &openValue) && mWorld.Switch(switchId) != openValue) ||
                            (e.mClear >= 0 && nav.Input().mFeatures[e.mClear].mKind == FeatureKind::eDanger && nav.Input().mFeatures[e.mClear].mSwitch > 1 && mWorld.Switch(nav.Input().mFeatures[e.mClear].mSwitch) == 0))
                        {
                            continue;
                        }
                        seen[e.mTo] = 1;
                        open.push_back(e.mTo);
                    }
                }
            }
            for (const Domain::GrenadeTarget& target : Domain::GrenadeTargets(know->mNav.Input(), mWorld, &know->mNav))
            {
                const Entity* slig = mWorld.Find(target.mSlig);
                if (!reached && slig && slig->mKind == EntityKind::eSlig && flown.count(target.mSlig) == 0)
                {
                    mWorld.mNoGrenadeFor.insert(World::HazardSwitch(target.mSlig));
                }
            }
        }
    }
}

// The planning problem of the path as it is now
Domain Bot::BuildDomain(const PathKnowledge* know, s32 abeNode)
{
    const auto allowed = [know, this](s32 edge)
    {
        if (know->mBannedEdges.count(edge) != 0)
        {
            return false;
        }
        // (not through a door shut for good: the final Zulag's at 1386,830, which shut as he came out of it, was
        // planned through over and over, the ban on it lifted each time nothing else was found)
        const NavEdge& e = know->mNav.Edges()[edge];
        // (nor off the beast by a screen's edge, EdgeCostFn)
        if (e.mKind == EdgeKind::eDismount && know->mNav.AtScreenEdge(e.mTo))
        {
            return false;
        }
        // (nor down near a bird portal not open yet, FallScaresPortal)
        if (FallScaresPortal(know->mNav, mWorld, e, &know->mDovesLet))
        {
            return false;
        }
        if (e.mKind == EdgeKind::eDoor && e.mFeature >= 0)
        {
            const NavFeature& door = know->mNav.Input().mFeatures[e.mFeature];
            for (const std::pair<s32, s32>& shut : mWorld.mShutDoors)
            {
                if (door.mKind == FeatureKind::eDoor && door.mX1 == shut.first && door.mY2 == shut.second)
                {
                    return false;
                }
            }
        }
        // (running jumps taken together are for the way there, with a flying Slig about: to the plan they are
        // the same crossings as the jumps one by one)
        if (know->mNav.Edges()[edge].mX2 != 0 && !know->mNav.Nodes()[know->mNav.Edges()[edge].mFrom].mRide)
        {
            return false;
        }
        // (onto the beast he rides only where it is, or comes: Domain::MountFrom)
        if (e.mKind == EdgeKind::eMount && Domain::MountFrom(know->mNav, mWorld, e.mFrom) < 0)
        {
            return false;
        }
        // (onto a floor a loose Scrab can get at him on: Domain::Build wants him unseen for it)
        return true;
    };
    mWorld.mExitUses = mKnow->mExitUses;
    mWorld.mMineBlocked = mKnow->mMineBlocked;
    mWorld.mGroupThrowsSeen = mKnow->mGroupThrowsSeen;
    mWorld.mTakeOverAcross = mKnow->mAcrossScales;
    mWorld.mCallLifts = mKnow->mCallLifts;
    mWorld.mZapFailed = mKnow->mZapFailed;
    mWorld.mSligNeverTurns = mKnow->mSligNeverTurns;
    mWorld.mBarracks = mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBarracks) || mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBarracks_Ender);
    mWorld.mBrewery = mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) || mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery_Ender);
    mWorld.mFeeco = mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) || mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot_Ender);
    mWorld.mFeecoLobby = mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) && mAbe.mPath == 2;
    // (AO: the paths this one leads into that have a ring giver, for Domain's ring fetches)
    mWorld.mRingPaths.clear();
    mWorld.mRingLevel = mAbe.mLevel;
    for (const NavExit& exit : !mIsAe && mLevel.Level() == mAbe.mLevel ? mKnow->mNav.Exits() : NoneOf<NavExit>())
    {
        const PathSummary* next = mLevel.Summary(mKnow->mNav.Input().mFeatures[exit.mFeature].mDestPath);
        // (and only one whose giver is by the way in, so that the ring and the way back are known before he sets out: Scrabania's
        // path 4, the giver of path 6 two wells and a hop from its way in, "no way to the ring and back to path 4", in and out of
        // path 6 to STUCK, batch 14)
        if (next && next->mRingGivers > 0 && next->mPath != mAbe.mPath && next->RingByTheWayIn(mAbe.mPath))
        {
            mWorld.mRingPaths.insert(next->mPath);
        }
    }
    mWorld.mLevelWants = mLevel.AllWants();
    // (AO, saving them, with no grenade: the paths this one leads into from which a boom machine is had, for Domain's grenade
    // fetches. Not on an errand already, nor with one given up from here with nothing changed: RingErrandSpent.)
    mWorld.mGrenadePaths.clear();
    if (!mIsAe)
    {
        mGrenadeBeen.insert(mAbe.mLevel * 1000 + mAbe.mPath);
    }
    mWorld.mGrenadeBackCameras.clear();
    if (!mIsAe && SavesMudokons() && mWorld.mRocks == 0 && mGrenadeErrand.mBack < 0 && mRingErrand.mBack < 0 && mLevel.Level() == mAbe.mLevel)
    {
        std::vector<s32> exitPaths;
        for (const NavExit& exit : mKnow->mNav.Exits())
        {
            const NavFeature& f = mKnow->mNav.Input().mFeatures[exit.mFeature];
            if (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel)
            {
                exitPaths.push_back(f.mDestPath);
            }
        }
        const u64 stateKey = WorldStateKey();
        for (const auto& via : GrenadePaths(mLevel, mAbe.mPath, exitPaths, GrenadeDry()))
        {
            if (!RingErrandSpent(mGrenadeErrandsGivenUp, RingErrandKey(mAbe.mLevel, mAbe.mPath, via.first), stateKey))
            {
                mWorld.mGrenadePaths.insert(via);
                mWorld.mGrenadeBackCameras[via.first] = mLevel.GrenadeBackCameras(mAbe.mPath, via.first, GrenadeDry());
            }
        }
    }
    mWorld.mPackBusy = static_cast<s32>(mAbe.mFrame) - mPackFedFrame >= 0 && static_cast<s32>(mAbe.mFrame) - mPackFedFrame < 400;
    Domain domain = Domain::Build(mKnow->mNav, mWorld, abeNode, allowed, mProfile.mEnding == Ending::eKillAll, SavesMudokons());
    // A flying Slig that was to be got rid of before its stretch is gone into (FeatureKind::eDanger), with no fart
    // that can be got flown at it: got by as it is after all. The Mines' path 2 has a Brew machine and a flying
    // Slig, and the machine is past the Slig.
    bool passed = false;
    for (Entity& e : mWorld.mEntities)
    {
        if (e.mKind != EntityKind::eFlier || e.mInputs[0] != 1 || mWorld.Switch(e.mSwitch))
        {
            continue;
        }
        // (no way to get one flown at it from where he is, that is: the plan for just that)
        bool fart = false;
        for (const DomainStep& s : domain.mSteps)
        {
            fart = fart || (s.mKind == StepKind::eFartBomb && s.mEntity == e.mId);
        }
        // (or it is to be taken over and burst: Terminal 5's, under the Chant Protector a fart is for)
        for (const Goap::Action& a : domain.mActions)
        {
            const StepKind kind = domain.mSteps[a.mTag].mKind;
            fart = fart || ((kind == StepKind::eFlierBomb || kind == StepKind::eFlierPull) && std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(e.mSwitch), 1}) != a.mEffects.end());
        }
        fart = fart && Goap::Planner::Find(domain.mStart, {{Key::Switch(e.mSwitch), 1}}, domain.mActions).mFound;
        // (nor is one under a security orb, with a Brew to be had: the Brew is for the orb and the flying Slig is
        // taken over then, from a place that may not be in reach yet)
        bool underOrb = false;
        bool brew = false;
        for (const Entity& o : mWorld.mEntities)
        {
            underOrb = underOrb || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && o.mCamera == e.mCamera);
            brew = brew || (o.mKind == EntityKind::eBrew && !o.mGone);
        }
        fart = fart || (underOrb && brew);
        if (!fart)
        {
            Log("no fart can be flown at FlyingSlig#" + std::to_string(e.mId) + ": got by as it is");
            e.mInputs[0] = 0;
            passed = true;
        }
    }
    if (passed)
    {
        domain = Domain::Build(mKnow->mNav, mWorld, abeNode, allowed, mProfile.mEnding == Ending::eKillAll, SavesMudokons());
    }
    // (AE, saving them, the Brewery's Zulag 7: a blind Mudokon whose lead to the lift down to the Slogs' floors has failed
    // twice (not gone back to, ActionsToPlan) is no part of the escort of the others: wanted led down still, the escort of
    // #1000 and #3003 was had by no plan, and all three were given up, p6/r10.)
    if (mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 6)
    {
        Domain::DropFailedFromEscorts(domain, mFailedTotal);
    }
    return domain;
}

// The actions of the domain that are to be planned with: not ones that keep failing, nor ways out that lead back
std::vector<Goap::Action> Bot::UsableActions(BaseMap& map, const Domain& domain)
{
    // Actions that keep failing are left out, and so are ways out that lead back to where the run has been
    std::vector<Goap::Action> actions;
    mSideTripExits.clear();
    if (mArrivedKey != std::pair<s32, s32>{mAbe.mLevel, mAbe.mPath})
    {
        // Back out of a path there was no way on in: the way out of this one that led there is a dead end, and
        // is not taken again while another leads to that path. (Feeco's lobby has three ways up into path 9,
        // which is three places with nothing between them: two open, the third behind a Slig, and that is the
        // one to the Bonewerkz.)
        if (mBackFor == mArrivedKey.second && mArrivedKey.first == mAbe.mLevel && mKnow)
        {
            for (const NavExit& x : mKnow->mNav.Exits())
            {
                const NavFeature& f = mKnow->mNav.Input().mFeatures[x.mFeature];
                if (std::abs((f.mX1 + f.mX2) / 2 - mAbe.mX) <= 40 && std::abs(f.mY2 - mAbe.mY) <= 40 && mDeadExits.insert({mAbe.mLevel, mAbe.mPath, x.mFeature}).second)
                {
                    Log("the way out at " + std::to_string((f.mX1 + f.mX2) / 2) + "," + std::to_string(f.mY2) + " led nowhere: another one to path " + std::to_string(f.mDestPath) + " first");
                }
            }
        }
        mArrivedKey = {mAbe.mLevel, mAbe.mPath};
        mArrivedX = mAbe.mX;
        mArrivedY = mAbe.mY;
        // (out of the path he backed out of: it may be come into again, by another way, and backed out of again)
        if (mBackFor != mAbe.mPath)
        {
            mBackFor = -1;
        }
    }
    const u64 stateNow = WorldStateKey();
    for (const Goap::Action& a : domain.mActions)
    {
        // (AO: a ring errand given up from here, with nothing changed since: GiveUpRingErrand)
        if (RingFetchGivenUp(domain, a, mRingErrandsGivenUp, mAbe.mLevel, mAbe.mPath, stateNow))
        {
            continue;
        }
        // (AO: and a grenade fetch while one is under way, which an errand's own planning leaves to its ways out)
        if (mGrenadeErrand.mBack >= 0 && domain.mSteps[a.mTag].mKind == StepKind::eGrenadeFetch)
        {
            continue;
        }
        // (AE, saving them: left out after a flying Slig kept the way on after it shut, FlierStuck: until another use
        // is done, for 6000 frames at the most)
        const auto held = mFlierHeld.find(a.mName);
        if (held != mFlierHeld.end() && static_cast<s32>(mAbe.mFrame) - held->second >= 0 && static_cast<s32>(mAbe.mFrame) - held->second < 6000)
        {
            continue;
        }
        // (AE, saving them, in the brewery: one given up for the deaths at it stays given up, past the rewinds that
        // forget what failed. Zulag 9's third executive office: "Have the Slig under it pull Lever#9006" given up at
        // eight deaths, taken up again after each rewind, eleven deaths and on.)
        // (where another action gives what it gives: given up for good, the only way to a switch leaves no plan. Brewery
        // path 1, nec/smg26: "Answer VoiceLock#1006" and "Use Lever#6010 sw153 on", each the one way to its switch, out
        // for good at eight deaths each, and STUCK at 2012,460. Zulag 9's has "Use Lever#9006" for the same switch.)
        const auto died = mIsAe && SavesMudokons() && mWorld.mBrewery ? mBreweryActionDeaths.find(a.mName) : mBreweryActionDeaths.end();
        if (died != mBreweryActionDeaths.end() && died->second >= 8)
        {
            bool other = false;
            for (const Goap::Action& b : domain.mActions)
            {
                const auto bDied = mBreweryActionDeaths.find(b.mName);
                if (b.mName == a.mName || (bDied != mBreweryActionDeaths.end() && bDied->second >= 8))
                {
                    continue;
                }
                bool all = true;
                for (const Goap::Fact& f : a.mEffects)
                {
                    all = all && (f.mKey == Key::kRegion || std::find(b.mEffects.begin(), b.mEffects.end(), f) != b.mEffects.end());
                }
                other = other || all;
            }
            if (other)
            {
                continue;
            }
        }
        // (AE, saving them, the Brewery's Zulag 7: a blind Mudokon's lead failed twice is not gone back to in the path, nor
        // allowed again with the rounds before leaving. #11000, left at 887,720 past Drill#11002, was "no way" from 1337,460 as
        // well, and its third failure gave up the goal it led, Save Mudokon#1000, which then went to the escort of #1000 and
        // #3003 short of their rescue: 222 for the 224 without it, p6/r8; under Drill#11003 "no time found" for good, p6/r9.)
        if (mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 6 && a.mName.rfind("Lead Mudokon#", 0) == 0)
        {
            const auto total = mFailedTotal.find(a.mName);
            if (total != mFailedTotal.end() && total->second >= 2)
            {
                continue;
            }
        }
        if (!mIsAe && SavesMudokons())
        {
            const auto spot = mSpotFails.find({mAbe.mLevel * 1000 + mAbe.mPath, Domain::FailKey(a.mName)});
            if (spot != mSpotFails.end() && SpotBanned(spot->second, stateNow))
            {
                // (the only action that gives what it gives is gone for once more, twice at most: left alone, the errand's switch was
                // "given up" and the way out of the level with it, where the run of `any` gets through on its luck of fail counts)
                const bool other = GivenByAnother(domain.mActions, a);
                s32& allowed = mSpotAllowed[{mAbe.mLevel * 1000 + mAbe.mPath, Domain::FailKey(a.mName)}];
                if (other || allowed >= 2)
                {
                    continue;
                }
                if (allowed++ == 0)
                {
                    Log(a.mName + " is the only way to what it gives: gone for once more");
                }
            }
        }
        if (!mIsAe && SavesMudokons() && mRuledOut.count({mAbe.mLevel * 1000 + mAbe.mPath, a.mName}) != 0)
        {
            continue;
        }
        if (!mIsAe && SavesMudokons() && domain.mSteps[a.mTag].mRunIn > 0 && mRunInDeadEnds.count({mAbe.mLevel * 1000 + mAbe.mPath, domain.mSteps[a.mTag].mRunIn}) != 0)
        {
            continue;
        }
        // (AO, saving them: nor a pull and through at once of a thing whose door was shut again each time he got to it, TimedPullMissed)
        bool timedOut = false;
        for (const auto& missed : !mIsAe && SavesMudokons() ? mTimedMissed : std::map<std::pair<s32, std::string>, s32>())
        {
            timedOut = timedOut || (missed.first.first == mAbe.mLevel * 1000 + mAbe.mPath && missed.second >= kTimedMissesMax && TimedPullOf(a.mName, missed.first.second));
        }
        for (const auto& dead : !mIsAe && SavesMudokons() ? mTimedDeadEnds : std::set<std::pair<s32, std::string>>())
        {
            timedOut = timedOut || (dead.first == mAbe.mLevel * 1000 + mAbe.mPath && TimedPullOf(a.mName, dead.second));
        }
        if (timedOut)
        {
            continue;
        }
        // (AO, saving them: a take-over that has killed him kTakeOverDeaths times, by any of its names)
        const u64 takeOver = !mIsAe && SavesMudokons() ? TakeOverKey(domain, a) : 0;
        const auto takeOverDeaths = takeOver != 0 ? mTakeOverDeaths.find({mAbe.mLevel * 1000 + mAbe.mPath, takeOver}) : mTakeOverDeaths.end();
        if (takeOverDeaths != mTakeOverDeaths.end() && takeOverDeaths->second >= kTakeOverDeaths)
        {
            continue;
        }
        const auto failed = mFailedActions.find(a.mName);
        if (failed != mFailedActions.end() && failed->second >= 2)
        {
            // For good if it killed Abe; else until he is somewhere else (no route from one place says
            // nothing about another)
            const auto deaths = mActionDeaths.find(a.mName);
            const auto where = mFailedWhere.find(a.mName);
            const bool moved = where != mFailedWhere.end() && (std::abs(where->second.first - mAbe.mX) > 400 || std::abs(where->second.second - mAbe.mY) > 150);
            const auto liftHeld = mLiftAwayFails.find(a.mName);
            if (liftHeld != mLiftAwayFails.end() && liftHeld->second == LiftsKey())
            {
                continue;
            }
            // (and not for ever: what has failed six times over is left alone)
            const auto total = mFailedTotal.find(a.mName);
            if ((deaths != mActionDeaths.end() && deaths->second >= 3) || !moved || (total != mFailedTotal.end() && total->second >= 6))
            {
                continue;
            }
            mFailedActions.erase(failed);
        }
        const DomainStep& step = domain.mSteps[a.mTag];
        if (step.mKind == StepKind::eExit)
        {
            const NavFeature& f = mKnow->mNav.Input().mFeatures[mKnow->mNav.Exits()[step.mEdge].mFeature];
            if (mExitsNowhere.count({mAbe.mLevel, mAbe.mPath, mKnow->mNav.Exits()[step.mEdge].mFeature}) != 0)
            {
                continue;
            }
            // The way he came in, with another way out to the same place: that other one is the one meant
            if (mBackFor != mAbe.mPath && mKnow->mNav.Exits()[step.mEdge].mNode >= 0 && std::abs((f.mX1 + f.mX2) / 2 - mArrivedX) <= 40 && std::abs(f.mY2 - mArrivedY) <= 40)
            {
                bool twin = false;
                for (const NavExit& other : mKnow->mNav.Exits())
                {
                    const NavFeature& g = mKnow->mNav.Input().mFeatures[other.mFeature];
                    twin = twin || (other.mFeature != mKnow->mNav.Exits()[step.mEdge].mFeature && g.mDestLevel == f.mDestLevel && g.mDestPath == f.mDestPath);
                }
                if (twin)
                {
                    continue;
                }
            }
            // (backing out: the way he came in, wherever in the level it leads)
            if (mBackFor == mAbe.mPath && mKnow->mNav.Exits()[step.mEdge].mNode >= 0 && std::abs((f.mX1 + f.mX2) / 2 - mArrivedX) <= 40 && std::abs(f.mY2 - mArrivedY) <= 40)
            {
                actions.push_back(a);
                continue;
            }
            // (AO, saving them: not into a path whose way in from here was found a pocket with no way on, DeadEndGoesBack)
            if (mPocketExits.count({mAbe.mLevel, mAbe.mPath, f.mDestPath}) != 0 && (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel))
            {
                continue;
            }
            if (mDeadExits.count({mAbe.mLevel, mAbe.mPath, mKnow->mNav.Exits()[step.mEdge].mFeature}) != 0)
            {
                bool other = false;
                for (const NavExit& x : mKnow->mNav.Exits())
                {
                    const NavFeature& g = mKnow->mNav.Input().mFeatures[x.mFeature];
                    // (one not gone for yet: once each of the others has been tried the dead one is a way again. What
                    // shut the place it leads to may have been opened from one of the others: FeeCo's hub, the
                    // door to the floor of its path 9 whose electric wall is worked from the ledge another of
                    // its doors leads to.)
                    const s32 idx = static_cast<s32>(&x - mKnow->mNav.Exits().data());
                    const bool tried = mKnow->mExitUses.count(idx) != 0 && mKnow->mExitUses.at(idx) > 0;
                    other = other || (g.mDestLevel == f.mDestLevel && g.mDestPath == f.mDestPath && mDeadExits.count({mAbe.mLevel, mAbe.mPath, x.mFeature}) == 0 && !tried);
                }
                if (other)
                {
                    continue;
                }
            }
            // (AO: out on a ring errand, the way back into the path it is for, whatever the level's map makes of going back: Domain's
            // eRingFetch. The Rupture Farms return's path 18, the ring got by the way in from path 16 and back out by it.)
            if (mRingErrand.mBack >= 0 && mRingErrand.mLevel == mAbe.mLevel && mRingErrand.mBack != mAbe.mPath && f.mDestPath == mRingErrand.mBack &&
                (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel))
            {
                actions.push_back(a);
                continue;
            }
            // (AO: out on a grenade errand, the way on towards the boom machine, or back towards the path it is for: GrenadeErrandHop.
            // The Rupture Farms return's path 19, the way into path 20, a dead end with no Mudokon, for its boom machine.)
            if (mGrenadeErrand.mBack >= 0 && mGrenadeErrand.mLevel == mAbe.mLevel && (mGrenadeErrand.mBack != mAbe.mPath || mGrenadeErrand.mLeft) && (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel) &&
                (f.mDestPath == GrenadeErrandHop(mLevel, mAbe.mPath, mGrenadeErrand.mBack, mWorld.mRocks > 0, false, GrenadeDry()) || f.mDestPath == mLevel.NextHop(mAbe.mPath, mGrenadeErrand.mBack)))
            {
                actions.push_back(a);
                continue;
            }
            bool sideTrip = false;
            if (!ExitAllowed(map, f, &sideTrip))
            {
                continue;
            }
            if (sideTrip)
            {
                // Before the way on, which may not lead back
                actions.push_back(a);
                actions.back().mCost = 1;
                mSideTripExits.insert(a.mName);
                continue;
            }
        }
        actions.push_back(a);
    }

    return actions;
}

bool Bot::RockReserve(const Domain& domain, std::vector<Goap::Action>& actions)
{
    // (AO: a rock kept for the path the way out leads into, where it has mines and nothing to be had there to throw at them:
    // the plan out made with that way out wanting one, and the way to more put in where the plan would spend the last. The
    // Stock Yards' way back, path 3: the throw at the mines by its bird portal sets off only some of them as the game has
    // them in its list, the second rock went on Mine#2004, and he came into path 2 with none for its Mine#4010, stuck.
    // "make sure to go back and reload your rock supply. You'll want 2 rocks before you continue")
    // (not where stocking up has killed him over and over: done without, as the stock-up before leaving is)
    const s32 pathKey = mAbe.mLevel * 1000 + mAbe.mPath;
    if (mIsAe || !mKnow || mWorld.ThrowablesAreMeat() || mLevel.Level() != mAbe.mLevel || mStockDeaths[pathKey] >= kStockDeaths)
    {
        return false;
    }
    // (and only where this path has a sack of rocks and no boom machine: what is thrown is rocks, not grenades, and there is a
    // way to more. AO's boom machines are rock sacks to the bot, told apart by the TLV: the Rupture Farms return's path 8,
    // a grenade kept for path 11 sent him back past the Sligs to its boom machine, 13 more deaths there.)
    bool sack = false;
    bool machine = false;
    for (std::size_t k = 0; k < mWorld.mEntities.size() && k < mWorld.mTlvs.size(); k++)
    {
        const Entity& e = mWorld.mEntities[k];
        const ReliveTypes type = static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType;
        sack = sack || (e.mKind == EntityKind::eRockSack && type == ReliveTypes::eRockSack && !e.mGone);
        machine = machine || type == ReliveTypes::eBoomMachine;
    }
    if (!sack || machine)
    {
        return false;
    }
    const NavGraph& nav = mKnow->mNav;
    std::vector<Goap::Action> kept = actions;
    std::set<s32> into;
    for (Goap::Action& a : kept)
    {
        const DomainStep& st = domain.mSteps[a.mTag];
        if (st.mKind != StepKind::eExit || st.mEdge < 0 || st.mEdge >= static_cast<s32>(nav.Exits().size()) || a.mSpend.mKey != 0)
        {
            continue;
        }
        const NavFeature& f = nav.Input().mFeatures[nav.Exits()[st.mEdge].mFeature];
        if (f.mDestPath < 0 || f.mDestPath == mAbe.mPath || (f.mDestLevel >= 0 && f.mDestLevel != mAbe.mLevel) || mVisitedPaths.count({mAbe.mLevel, f.mDestPath}) != 0)
        {
            continue;
        }
        const PathSummary* next = mLevel.Summary(f.mDestPath);
        if (!next || next->mMines == 0 || next->mRockSacks > 0)
        {
            continue;
        }
        a.mSpend = {Key::kRocks, 1};
        into.insert(f.mDestPath);
    }
    if (into.empty())
    {
        return false;
    }
    // (only where the plan out as things are would leave him none, by one of those ways: what he would keep anyway sends
    // him nowhere he would not go)
    const Goap::Plan plain = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, actions);
    if (!plain.mFound || plain.mSteps.empty() || Goap::Planner::Apply(domain.mStart, plain, actions).Get(Key::kRocks) > 0)
    {
        return false;
    }
    const DomainStep& last = domain.mSteps[actions[static_cast<std::size_t>(plain.mSteps.back())].mTag];
    if (last.mKind != StepKind::eExit || last.mEdge < 0 || last.mEdge >= static_cast<s32>(nav.Exits().size()) ||
        into.count(nav.Input().mFeatures[nav.Exits()[last.mEdge].mFeature].mDestPath) == 0)
    {
        return false;
    }
    const s32 dest = nav.Input().mFeatures[nav.Exits()[last.mEdge].mFeature].mDestPath;
    const Goap::Plan keep = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, kept);
    if (!keep.mFound)
    {
        // (a rock still out of his hands keeps a sack from giving, and its way is not offered until it is gone: waited for
        // a while before he leaves with none. The rock that set off the last mine by the bird portal was still falling as
        // he walked into it.)
        if (mWorld.mThrowablesOut > 0 && mWorld.mRocks == 0 && mRockReserveWaits[pathKey] < 30)
        {
            if (mRockReserveWaits[pathKey]++ == 0)
            {
                Log("a rock is out of his hands: waiting for it before leaving for path " + std::to_string(dest) + " with none");
            }
            return true;
        }
        return false;
    }
    mRockReserveWaits[pathKey] = 0;
    if (mRockReserveLogged.insert(pathKey).second)
    {
        Log("a rock kept for path " + std::to_string(dest) + ", which has mines and nothing to throw at them");
    }
    actions = std::move(kept);
    mRockReserveOn = true;
    return false;
}

void Bot::LetDovesDownTo(s32 node)
{
    if (!mIsAe || !SavesMudokons() || !mKnow || node < 0 || node >= static_cast<s32>(mKnow->mNav.Nodes().size()))
    {
        return;
    }
    const NavGraph& nav = mKnow->mNav;
    const s32 line = nav.Nodes()[node].mLine;
    for (const NavEdge& e : nav.Edges())
    {
        // (every way down onto it, not only those refused now: the portal and its doves are only there once its screen is,
        // World::mPortalsIdle, and he sets off from the screen before. Secret 14: from 862,1140 for the lever at 1439,1240.)
        const s32 from = nav.Nodes()[e.mFrom].mLine;
        const s32 scale = nav.Nodes()[e.mTo].mHalf ? 2 : 1;
        if (nav.Nodes()[e.mTo].mLine == line && from != line && (nav.Nodes()[e.mTo].mY - nav.Nodes()[e.mFrom].mY) * scale > 30 && mKnow->mDovesLet.insert(from).second)
        {
            Log("down to " + std::to_string(nav.Nodes()[node].mX) + "," + std::to_string(nav.Nodes()[node].mY) + " from the floor of " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + " by a bird portal, which scares its doves off: let, they are back once he is off its screen");
        }
    }
}

// AE, saving Mudokons: the ways down from the floor he is on (or one walked on to from it at about its height) that are
// refused for a bird portal's doves they scare off (FallScaresPortal), let for the rest of the visit. True if any were new.
bool Bot::LetDovesFromHere()
{
    if (mIsAe && SavesMudokons() && mKnow && !mWorld.mPortalsIdle.empty() && AbeNode() >= 0)
    {
        const NavGraph& nav = mKnow->mNav;
        // (from his floor or one walked on to from it at about its height: the stop of a lift and the floor beside it are
        // two floors. The Barracks' Block 2, path 5: off lift 122 at 4037,1158 onto 3937..3987,1160, whose hop down to
        // 3837,1240 lands by the portal of 3787; refused there, the plan made from the top of the lift (the portal's
        // screen not yet seen) took it again, up and down the lift for good)
        std::set<s32> lines{nav.Nodes()[AbeNode()].mLine};
        for (bool grew = true; grew;)
        {
            grew = false;
            for (const NavEdge& e : nav.Edges())
            {
                if (e.mKind == EdgeKind::eWalk && lines.count(nav.Nodes()[e.mFrom].mLine) != 0 && std::abs(nav.Nodes()[e.mTo].mY - nav.Nodes()[e.mFrom].mY) <= 5 &&
                    lines.insert(nav.Nodes()[e.mTo].mLine).second)
                {
                    grew = true;
                }
            }
        }
        std::set<s32> refusedFrom;
        for (const NavEdge& e : nav.Edges())
        {
            if (lines.count(nav.Nodes()[e.mFrom].mLine) != 0 && FallScaresPortal(nav, mWorld, e, &mKnow->mDovesLet))
            {
                refusedFrom.insert(nav.Nodes()[e.mFrom].mLine);
            }
        }
        bool let = false;
        for (const s32 line : refusedFrom)
        {
            let = mKnow->mDovesLet.insert(line).second || let;
        }
        return let;
    }
    return false;
}

// No way out of the path is known: a switch to try, a path of the level not been in, somewhere new in this one,
// and when none of that has a plan, NoPlanAtAll. 1 or 0 for Replan to return, or -1 with best (bestGoal,
// bestFacts) the plan to follow. plan: the one for the way out, for its miss.
s32 Bot::NoWayOut(const Domain& domain, const std::vector<Goap::Action>& actions, const Goap::Plan& plan, bool errandOpen, s32& plansFound, Goap::Plan& best, std::string& bestGoal, GoalId& bestGoalId,
                  std::vector<Goap::Fact>& bestFacts, std::string& misses, bool& missedSave)
{
    // (AE, killing them: nothing else to do here but the kills held back for sad hands: let after all, KillWaitsForHand)
    if (mGriefWaited && KillsLed() && mGriefLet != mAbe.mLevel * 1000 + mAbe.mPath)
    {
        mGriefLet = mAbe.mLevel * 1000 + mAbe.mPath;
        mGriefWaited = false;
        Log("nothing else to do here: the kills held back for the sad hands are let");
        return ThinkAgain() ? 1 : 0;
    }
    // (AE, saving Mudokons: with a way down from the floor he is on refused for a bird portal's doves it scares off
    // (FallScaresPortal): that way let first, from this floor, for the rest of the visit)
    if (LetDovesFromHere())
    {
        Log("no way on from here but down by a bird portal, which scares its doves off: down that way after all");
        return ThinkAgain() ? 1 : 0;
    }
    // A shut door of this path into one of the level not yet been in, with every switch it wants on now: that
    // path before anything is tried here (Zulag 9: the tasks door to path 21 opened by the three executive
    // offices, and the security orbs farted at instead). With an errand open too: the wheel of 131 that path 24's
    // door wants is beyond path 21.
    if (mNewPathFor != mAbe.mPath && mKnow)
    {
        for (const NavExit& x : mKnow->mNav.Exits())
        {
            const NavFeature& f = mKnow->mNav.Input().mFeatures[x.mFeature];
            if (f.mDestPath >= 0 && (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel) && mVisitedPaths.count({mAbe.mLevel, f.mDestPath}) == 0 && mLevel.Distance(f.mDestPath) >= 0 &&
                mLevel.WantsMet(mAbe.mPath, f.mDestPath, [this](s32 sw) { return mWorld.Switch(sw) != 0; }))
            {
                mNewPathFor = mAbe.mPath;
                mNewPathWanted = mAbe.mPath;
                Log("the door to path " + std::to_string(f.mDestPath) + " has all it wants: on into it");
                return ThinkAgain() ? 1 : 0;
            }
        }
    }
    // No way out is known yet: change what can be changed, a door it opens may show one. Switches the
    // run has already set once are left alone, so it can't go round in circles.
    // (the nearest looking first, and the first two that can be done are enough to choose from)
    s32 others = 0;
    for (const Goap::Action& a : actions)
    {
        others += a.mName.rfind("Cross ", 0) == 0 ? 0 : 1;
    }
    // (AO, saving them: a pocket where he came in, IsPocket, DeadEndGoesBack. What else the path has to do is all out of reach:
    // Scrabania's path 7 from path 8's left end, its levers, lifts and Sligs listed and none of them in the 6 cells.)
    {
        const std::vector<s32> reach = domain.ReachableRegions();
        s32 cells = 0;
        for (s32 region : domain.mRegions)
        {
            cells += std::find(reach.begin(), reach.end(), region + 1) != reach.end() ? 1 : 0;
        }
        mPocketKey = !mIsAe && IsPocket(static_cast<s32>(reach.size()), cells, static_cast<s32>(domain.mRegions.size()), mAbe.mX, mAbe.mY, mArrivedX, mArrivedY) ? mAbe.mLevel * 1000 + mAbe.mPath : -1;
    }
    if (mWhyNoWayOut != mAbe.mPath || mWhyCount != others)
    {
        mWhyNoWayOut = mAbe.mPath;
        mWhyCount = others;
        // (with what can be done here other than cross, to see which need nothing gives)
        std::string can;
        for (const Goap::Action& a : actions)
        {
            if (a.mName.rfind("Cross ", 0) == 0)
            {
                continue;
            }
            can += "\n  " + a.mName + " needs";
            for (const Goap::Fact& f : a.mPre)
            {
                can += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
            }
            can += " gives";
            for (const Goap::Fact& f : a.mEffects)
            {
                can += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
            }
        }
        Log("no way out known: " + plan.mMiss + ". " + domain.Frontier() + can);
    }
    std::vector<std::pair<s32, Goap::Fact>> tries;
    // (and a switch that brings a Glukkon in, which nothing known waits for: what it can be made to do is found once
    // it is there. Zulag 1's lever at 2400.)
    std::vector<Goap::Fact> worth = domain.Reachable();
    for (const GlukkonSpawn& spawn : mWorld.mGlukkonSpawn)
    {
        if (mWorld.Switch(spawn.mSwitch) == 0)
        {
            worth.push_back({Key::Switch(spawn.mSwitch), 1});
        }
    }
    // (and a Slig got rid of that something else waits on: a lever it guards, a floor not to be come onto while it
    // is about. Zulag 9: "fly your farts up the shaft to destroy all of the Sligs".)
    std::vector<Goap::Fact> deaths;
    std::set<s32> wayDeaths;
    // (AE, saving them, in the brewery: a switch that has a Slig made, tried after the rest: the Slig walks the floor
    // he may have to cross again for what is still to be done. Zulag 9's third executive office: Lever#9015 pulled
    // first, the orb's fart from Brew#13005 after, and the way back up to the Glukkon past the Slig it made went
    // into that Slig's beat at 1612..1762,980, eleven deaths and on. The guide: "When the Slig leaves, go down and
    // drink a Brew ... blow up the Chant Protector. Run and climb to the right upper ledge, jump the gap on the right
    // and pull the upper lever.")
    constexpr s32 kSpawnLast = 3000;
    const auto BrewerySpawnFact = [&](const Goap::Fact& f)
    {
        bool spawns = false;
        for (const Entity& e : mIsAe && SavesMudokons() && mWorld.mBrewery && f.mValue == 1 ? mWorld.mEntities : NoneOf<Entity>())
        {
            spawns = spawns || (e.mKind == EntityKind::eSlig && !e.mGone && e.mSwitch > 1 && Key::Switch(e.mSwitch) == f.mKey);
        }
        return spawns;
    };
    // (where there are Brews to spend on them: elsewhere a Slig is got by on the way, and the level's other paths are
    // looked to first. FeeCo's lobby, its way out shut: it went for a Slig of its own instead, and stayed.)
    bool brews = false;
    for (const Entity& e : mWorld.mEntities)
    {
        brews = brews || (e.mKind == EntityKind::eBrew && !e.mGone);
    }
    // (not one on the floor and screen of a lever a Glukkon's errand waits on, whatever wants it gone: the Slig is
    // what pulls that lever for the Glukkon, which can't. The lever of 196 had it wanted gone for the fall onto its
    // floor. Zulag 9: "destroy all of the Sligs EXCEPT THE ONE ON LEVEL 3", whose lever of 196 opens the way down
    // for the Glukkon of the third executive office.)
    const auto forGlukkon = [&](const Entity& slig)
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
        const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
        for (const Entity& lever : mWorld.mEntities)
        {
            if (lever.mKind != EntityKind::eLever || lever.mSwitch <= 1 || lever.mHalf != slig.mHalf || std::abs(lever.mY2 - sy) > 40 ||
                nav.CameraOf(lever.CentreX(), lever.mY2 - 5) != nav.CameraOf(sx, sy - 5))
            {
                continue;
            }
            for (const Goap::Action& other : actions)
            {
                if (domain.mSteps[other.mTag].mKind != StepKind::eVoiceLock)
                {
                    continue;
                }
                for (const Goap::Fact& f : other.mPre)
                {
                    if (f.mKey == Key::Switch(lever.mSwitch))
                    {
                        return true;
                    }
                }
            }
        }
        return false;
    };
    // (and not while there is a path of the level not yet been in that it goes on from: that first, as below.
    // Zulag 9: the tasks door open with the three executive offices done, and the Sligs gone for instead.)
    if (brews && mNewPathFor != mAbe.mPath && mKnow)
    {
        for (const NavExit& x : mKnow->mNav.Exits())
        {
            const NavFeature& f = mKnow->mNav.Input().mFeatures[x.mFeature];
            // (one whose door wants nothing still off: a door that is open by the switches that it waits on)
            brews = brews && !(f.mDestPath >= 0 && (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel) && mVisitedPaths.count({mAbe.mLevel, f.mDestPath}) == 0 && mLevel.Distance(f.mDestPath) >= 0 &&
                               mLevel.WantsMet(mAbe.mPath, f.mDestPath, [this](s32 sw) { return mWorld.Switch(sw) != 0; }));
        }
    }
    for (const Goap::Action& a : brews ? actions : NoneOf<Goap::Action>())
    {
        // (not for a lever whose switch is on already: that one is done with. Zulag 9's second executive office, the
        // Slig that pulled the lever of 191 for the Glukkon, gone for next instead of the first office.)
        const DomainStep& use = domain.mSteps[a.mTag];
        const Entity* lever = use.mKind == StepKind::eUse ? mWorld.Find(use.mEntity) : nullptr;
        if (lever && lever->mKind == EntityKind::eLever && lever->mSwitch > 1 && mWorld.Switch(lever->mSwitch) != 0)
        {
            continue;
        }
        for (const Goap::Fact& f : a.mPre)
        {
            const Entity* slig = f.mKey >= Key::Mud(0) && f.mKey < Key::Mud(0) + 1000000 && f.mValue == 2 ? mWorld.Find(static_cast<u32>(f.mKey - Key::Mud(0))) : nullptr;
            if (slig && slig->mKind == EntityKind::eSlig && !domain.mStart.Has(f) && std::find(deaths.begin(), deaths.end(), f) == deaths.end() && !forGlukkon(*slig) &&
                mExplored.count({mAbe.mLevel * 1000 + mAbe.mPath, f.mKey}) == 0)
            {
                deaths.push_back(f);
            }
            // (one a way across needs gone, not a thing to use: that before anything, while the Brews are to hand.
            // Zulag 9: level 4's Slig by the tunnel down the left side, not to be got at with a fart from above)
            if (slig && slig->mKind == EntityKind::eSlig && domain.mSteps[a.mTag].mKind == StepKind::eCross)
            {
                wayDeaths.insert(f.mKey);
            }
        }
    }
    for (const Goap::Fact& f : deaths)
    {
        const s32 est = Goap::Planner::Short(domain.mStart, {f}, actions);
        if (est >= 0)
        {
            // (before the switches of the same cost: a Slig gone is what a Brew's farts are for first, the orbs
            // after. Zulag 9: two farts on an orb out of reach, and the Slig of the floor below the top left.)
            tries.push_back({wayDeaths.count(f.mKey) ? est / 4 : est / 2, f});
        }
    }
    for (const Goap::Fact& fact : worth)
    {
        if (fact.mKey < 1000 || fact.mKey >= 1000000 || mExplored.count({mAbe.mLevel * 1000 + mAbe.mPath, fact.mKey}))
        {
            continue;
        }
        // (AO: nor a Paramite's corner, World::ParamiteCornerSwitch: it is not a switch of the game, meat draws it off for a
        // while and that is all, and it is never done with. The Paramonian Temple's path 4: its corners tried in turn for
        // 13,000 frames, and the bells of 203, the way out, not gone for.)
        if (fact.mKey >= Key::Switch(World::ParamiteCornerSwitch(0, 0)) && fact.mKey < Key::Switch(800000))
        {
            continue;
        }
        // (a UXB is turned off where the way goes through it, not to see what that does: it does nothing else)
        bool uxb = false;
        for (const Entity& e : mWorld.mEntities)
        {
            uxb = uxb || (e.mKind == EntityKind::eUxb && Key::Switch(e.mSwitch) == fact.mKey);
            // (nor is a mine blown up to see what that does: it is a noise, and it wakes what sleeps. Bonewerkz'
            // path 2: the two Sligs of the background slept until a mine went off.)
            uxb = uxb || (mIsAe && e.mKind == EntityKind::eMine && Key::Switch(e.mSwitch) == fact.mKey);
            // (nor is a bone thrown to Slogs to see what that does: it is eaten, and there are four)
            uxb = uxb || (e.mKind == EntityKind::eSlog && Key::Switch(e.mSwitch) == fact.mKey);
        }
        // (nor is a gate opened to see what that does, with Sligs awake on its floor on the far side of it
        // from him: FeeCo's Executive Offices, where the gate shut on its two Sligs was opened again for want
        // of anything else to try, and he was shot through it)
        for (const NavFeature& f : mKnow->mNav.Input().mFeatures)
        {
            if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mBeam || f.mSwitch <= 1 || Key::Switch(f.mSwitch) != fact.mKey || fact.mValue != (f.mStartClosed ? 1 : 0) ||
                mWorld.Switch(f.mSwitch) == fact.mValue || std::abs(mAbe.mY - f.mY2) > 60)
            {
                continue;
            }
            const s32 gateX = (f.mX1 + f.mX2) / 2;
            for (const SligAt& slig : mWorld.mSligs)
            {
                uxb = uxb || (!slig.mAsleep && !slig.mPossessed && slig.mHalf == f.mHalf && std::abs(slig.mY - f.mY2) <= 30 && std::abs(slig.mX - gateX) < 400 && (slig.mX - gateX) * (mAbe.mX - gateX) < 0);
            }
        }
        // (nor is a Slig called to see what that does when it is called for a Slig lock or a lever: called on its
        // own it is out on its floor by the time that is done, not where it is taken over from. Brewery path 19:
        // Lever#2002 pulled to see, its Slig walked the floor under the lock's ledge, and shot him there.)
        for (const Goap::Action& a : actions)
        {
            const DomainStep& st = domain.mSteps[a.mTag];
            const Entity* lever = st.mKind == StepKind::eSligLock ? mWorld.Find(static_cast<u32>(st.mEdge)) : nullptr;
            uxb = uxb || (lever && lever->mSwitch > 1 && Key::Switch(lever->mSwitch) == fact.mKey);
        }
        if (uxb)
        {
            continue;
        }
        const s32 est = Goap::Planner::Short(domain.mStart, {fact}, actions);
        // (an orb blown up is for chanting under it only: after the Sligs got rid of, which come first)
        bool orbFact = false;
        for (const Entity& e : mWorld.mEntities)
        {
            orbFact = orbFact || (e.mKind == EntityKind::eSecurityOrb && Key::Switch(World::HazardSwitch(e.mId)) == fact.mKey);
        }
        if (est >= 0)
        {
            tries.push_back({est + (orbFact ? 1000 : 0) + (BrewerySpawnFact(fact) ? kSpawnLast : 0), fact});
        }
    }
    std::stable_sort(tries.begin(), tries.end(), [](const std::pair<s32, Goap::Fact>& a, const std::pair<s32, Goap::Fact>& b)
                     { return a.first < b.first; });
    s32 bestWeighed = best.mFound ? best.mCost : 0;
    for (const auto& entry : tries)
    {
        // (one more looked at while the best so far goes by Slogs that sleep)
        if (plansFound >= (best.mFound && best.mCost >= 100000 ? 4 : 2))
        {
            break;
        }
        const Goap::Fact fact = entry.second;
        Goap::Plan sub = Goap::Planner::Find(domain.mStart, {fact}, actions);
        // (a way that goes by Slogs that sleep is the last to be tried: what it wakes is there for all that
        // comes after. Bonewerkz' boilers 3 and 4: the fourth's wheel, past the two Slogs on the
        // platforms, was turned before the third's, and the door out of its room wants both; the way
        // back to the third was the floor the Slogs were then loose on.)
        if (sub.mFound && mIsAe)
        {
            bool wakes = false;
            // (AE, saving them: and a lever or ring pulled along the floor of Slogs asleep from where he comes into its region:
            // the walk to it goes by them. Bonewerkz' path 4, Try switch 131: in by the door to 1612,1660 and down onto the
            // floor of the three asleep at 1551..1625,1760 on the way to PullRing#10002; they woke, 15 deaths a run. Not
            // wanted for the way on: the guide never pulls it.)
            s32 fromX = mAbe.mX;
            s32 fromY = mAbe.mY;
            for (s32 step : sub.mSteps)
            {
                const DomainStep& st = domain.mSteps[actions[step].mTag];
                if (SavesMudokons() && st.mKind == StepKind::eUse)
                {
                    const Entity* used = mWorld.Find(st.mEntity);
                    for (const RockAt& slog : used ? mWorld.mSlogsAsleepAt : NoneOf<RockAt>())
                    {
                        wakes = wakes || (slog.mHalf == mAbe.mHalfScale && std::abs(slog.mY - fromY) <= 120 && slog.mX >= std::min(fromX, used->CentreX()) - 150 &&
                                          slog.mX <= std::max(fromX, used->CentreX()) + 150);
                    }
                }
                if (st.mKind != StepKind::eCross || st.mEdge < 0 || st.mEdge >= static_cast<s32>(mKnow->mNav.Edges().size()))
                {
                    continue;
                }
                fromX = mKnow->mNav.Nodes()[mKnow->mNav.Edges()[st.mEdge].mTo].mX;
                fromY = mKnow->mNav.Nodes()[mKnow->mNav.Edges()[st.mEdge].mTo].mY;
                const NavNode& to = mKnow->mNav.Nodes()[mKnow->mNav.Edges()[st.mEdge].mTo];
                for (const RockAt& slog : mWorld.mSlogsAsleepAt)
                {
                    wakes = wakes || (slog.mHalf == to.mHalf && std::abs(slog.mX - to.mX) <= 150 && std::abs(slog.mY - to.mY) <= 60);
                }
            }
            if (wakes)
            {
                sub.mCost += 100000;
            }
        }
        // (by the same weighing as the order they are looked at in: a Slig got rid of before an orb, see above)
        const bool deathFact = fact.mKey >= Key::Mud(0);
        bool orbFact = false;
        for (const Entity& e : deathFact ? NoneOf<Entity>() : mWorld.mEntities)
        {
            orbFact = orbFact || (e.mKind == EntityKind::eSecurityOrb && Key::Switch(World::HazardSwitch(e.mId)) == fact.mKey);
        }
        s32 weighed = deathFact ? sub.mCost / (wayDeaths.count(fact.mKey) ? 4 : 2) : sub.mCost + (orbFact ? 1000 : 0) + (BrewerySpawnFact(fact) ? kSpawnLast : 0);
        // (one that leaves him where nothing known takes him back to where he is now comes after all that do: what
        // is still to be done here may be behind him. Zulag 9: the invisible switch at 1512,880 walked into through
        // the door of the third office, whose way back wants its voice lock, and that the lever of the second.)
        const bool noWayBack = sub.mFound && Goap::Planner::Short(Goap::Planner::Apply(domain.mStart, sub, actions), {{Key::kRegion, domain.mStart.Get(Key::kRegion)}}, actions) < 0;
        if (noWayBack)
        {
            weighed += kNoWayBackCost;
        }
        // (and one that leaves him with no way back and no way out of the path either is not tried at all: what is
        // still to be done is all behind him then, and nothing known gets him to it. The Mines' path 4, killing them:
        // the lever of 210 in the pocket of 3687..3737,2520, jumped into while a rock was in the air and no sack
        // was to be had; its ways out want two mines blown that are thrown at from outside. ka/k3.)
        std::vector<Goap::Fact> others;
        for (const auto& other : tries)
        {
            if (other.second.mKey != fact.mKey)
            {
                others.push_back(other.second);
            }
        }
        // (only for the profiles that keep Mudokons alive: under `any` the old no-way-back cost stands, rf/plan_any.md)
        if (SavesMudokons() && Domain::Strands(domain.mStart, sub, actions, others))
        {
            misses += (fact.mKey >= Key::Mud(0) ? "Slig " + std::to_string(fact.mKey - Key::Mud(0)) : "switch " + std::to_string(fact.mKey - 1000)) +
                      ": leaves him with no way back; ";
            continue;
        }
        if (sub.mFound && !sub.mSteps.empty() && (!best.mFound || weighed < bestWeighed))
        {
            bestWeighed = weighed;
            best = sub;
            bestGoal = fact.mKey >= Key::Mud(0) ? "Get rid of Slig#" + std::to_string(fact.mKey - Key::Mud(0)) : "Try switch " + std::to_string(fact.mKey - 1000) + "=" + std::to_string(fact.mValue);
            bestGoalId = fact.mKey >= Key::Mud(0) ? GoalId{} : GoalId{GoalKind::eTrySwitch, static_cast<u32>(fact.mKey - 1000)};
            bestFacts = {fact};
            mExploring = fact.mKey;
            // (and the looking goes on past it for one that does)
            plansFound += noWayBack ? 0 : 1;
            // (planned for forty times over and still not so: it does not come of what is done for it. No
            // more of that one here. Bonewerkz' first annex with its Mudokon gone: two levers that count
            // only pulled together, pulled in turn by him alone for a million frames.)
            if (++mExploreTries[{mAbe.mLevel * 1000 + mAbe.mPath, fact.mKey}] >= 40)
            {
                Log("switch " + std::to_string(fact.mKey - 1000) + " does not come of what is done for it: no more of it in this path");
                mExplored.insert({mAbe.mLevel * 1000 + mAbe.mPath, fact.mKey});
            }
        }
        else if (!sub.mFound)
        {
            misses += "switch " + std::to_string(fact.mKey - 1000) + ": " + sub.mMiss + "; ";
        }
    }
    // Nothing left to switch, and the way out of the level this path has is not to be had: the level
    // goes on through its other paths (Feeco's lobby, whose own way out is behind gates that the ends
    // of two other paths open)
    // (AO, saving them: but shut on a visit that had planned it, by what was done here since: back to the visit's first save
    // instead, ShutGoesBack. The Rupture Farms return's path 11 on seed 3: the Slig taken over to pull the kennel levers of 114
    // and 113 was got by a Slog of 114's, and with both levers pulled and the Slogs loose there was no way to the level's end;
    // on through path 14, whose only other ways were shut, it was STUCK there for good, aosa/bn3.)
    const s32 shutKey = mAbe.mLevel * 1000 + mAbe.mPath;
    std::vector<s32> saveKeys;
    for (const Saved& s : mCheckpoints)
    {
        saveKeys.push_back(s.mPathKey);
    }
    if (!best.mFound && !errandOpen && mAuto && mStuckRewinds[shutKey] < 12 &&
        ShutGoesBack(mIsAe, SavesMudokons(), mLevel, mAbe.mPath, mWayOutPlanned == shutKey, saveKeys, shutKey, mShutRewinds[shutKey]))
    {
        mShutRewinds[shutKey]++;
        Log("the way out of the level from this path, planned on coming in, is shut now: back to before this visit");
        Stuck(StuckWhy::eLevelShut, "level shut: the way out of the level from path " + std::to_string(mAbe.mPath) + " shut on this visit");
        return 0;
    }
    if (!best.mFound && !errandOpen && mLevel.Shut(mAbe.mPath))
    {
        Log("the way out of the level from this path is shut: on through the level's other paths (" + std::to_string(mLevel.Distance(mAbe.mPath)) + " away)");
        return ThinkAgain() ? 1 : 0;
    }
    // Nothing left to switch, and a way out of this path into one of the level he has not been in, from
    // which the level goes on: that before any wandering here (the Mudomo vaults' path 7: its way on, a
    // bird portal, is only got to by coming back into it through path 10)
    if (!best.mFound && !errandOpen && mNewPathFor != mAbe.mPath && mKnow)
    {
        bool onward = false;
        for (const NavExit& x : mKnow->mNav.Exits())
        {
            const NavFeature& f = mKnow->mNav.Input().mFeatures[x.mFeature];
            onward = onward || (mExitsNowhere.count({mAbe.mLevel, mAbe.mPath, x.mFeature}) == 0 && f.mDestPath >= 0 && (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel) && mVisitedPaths.count({mAbe.mLevel, f.mDestPath}) == 0 && mLevel.Distance(f.mDestPath) >= 0);
        }
        if (onward)
        {
            mNewPathFor = mAbe.mPath;
            Log("no way on from here: any path of this level not yet been in will do (" + plan.mMiss + ". " + domain.Frontier() + ")");
            return ThinkAgain() ? 1 : 0;
        }
    }
    // Nothing left to switch: somewhere he has not been yet (through a door that is open now, say). The
    // way out may show from there.
    // (by level and path: by the path alone, the regions of the Barracks' war room, barracks_ender 11, were
    // taken for been in at FeeCo's Executive Offices, feeco_depot_ender 11, and Aslik never gone for)
    const s32 pathKey = mAbe.mLevel * 1000 + mAbe.mPath;
    mRegionsBeen.insert({pathKey, domain.mStart.Get(Key::kRegion)});
    for (auto it = mCellsBeen.lower_bound({mAbe.mLevel * 1000 + mAbe.mPath, 0}); it != mCellsBeen.end() && it->first == mAbe.mLevel * 1000 + mAbe.mPath; ++it)
    {
        if (it->second < static_cast<s32>(domain.mRegions.size()))
        {
            mRegionsBeen.insert({pathKey, domain.mRegions[it->second] + 1});
        }
    }
    // (not with a gas countdown running: there is no time to look about, and any way out of the path will
    // do. Bonewerkz' Executive Office: with 400 frames of the gas left he set off back through the door
    // he had come out of, to the floor he began on.)
    if (!best.mFound && !mWorld.mGasClock)
    {
        for (s32 pass = 0; pass < 2 && !best.mFound; pass++)
        {
        const bool doorPass = pass == 0;
        for (s32 region : domain.ReachableRegions())
        {
            const std::pair<s32, s32> key{pathKey, region};
            if (mRegionsBeen.count(key) || mRegionTries[key] >= 3 || plansFound >= 2)
            {
                continue;
            }
            // (a cell or two with nothing leading on is no place to look for a way out: the cell a lock
            // stands in, beyond the trap door it is slapped from)
            {
                s32 cells = 0;
                for (s32 r : domain.mRegions)
                {
                    cells += r + 1 == region ? 1 : 0;
                }
                // (unless something is done there besides crossing it: Zulag 9's sixth level, the two cells by the
                // Brew machine beyond the trap door)
                bool something = false;
                for (const Goap::Action& a : domain.mActions)
                {
                    const DomainStep& st = domain.mSteps[a.mTag];
                    something = something || (st.mKind != StepKind::eCross && std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kRegion, region}) != a.mPre.end());
                }
                if (cells <= 2 && !something)
                {
                    continue;
                }
                // (AO: nor a pocket, with nothing done there and every way out of it back into where he has been: there
                // is nothing to find there, and getting back out may be the hard part. The Scrabs' nest, camera 11: the
                // ledge of 7697..7758 over the Scrab's floor, gone to as somewhere new once the race up to the lever
                // ledge had been given up on. Its one way on is back past that Scrab, and 400 deaths came of that walk
                // back instead of the race, which a sweep can find the moment for, SweepInstead.)
                if (!mIsAe && !something)
                {
                    bool out = false;
                    bool onward = false;
                    for (const Goap::Action& a : domain.mActions)
                    {
                        if (domain.mSteps[a.mTag].mKind != StepKind::eCross || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kRegion, region}) == a.mPre.end())
                        {
                            continue;
                        }
                        for (const Goap::Fact& e : a.mEffects)
                        {
                            if (e.mKey == Key::kRegion && e.mValue != region)
                            {
                                out = true;
                                onward = onward || mRegionsBeen.count({pathKey, e.mValue}) == 0;
                            }
                        }
                    }
                    if (out && !onward)
                    {
                        continue;
                    }
                }
                // (AO: nor a trap, a region no known way leads out of, by a crossing or an exit: there he can only be stuck.
                // The Scrabanian Temple's path 6: the bird portal at 3437,308 into its secret area, whose way out is timed
                // by a mine the graph knows nothing of. Gone to as somewhere new while the door under the bells waited
                // for its Scrab, he stood at 1339,213 until the bot went back past the newest save to the path's start.)
                if (!mIsAe)
                {
                    bool leaves = false;
                    for (const Goap::Action& a : domain.mActions)
                    {
                        const StepKind kind = domain.mSteps[a.mTag].mKind;
                        if ((kind != StepKind::eCross && kind != StepKind::eExit) || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kRegion, region}) == a.mPre.end())
                        {
                            continue;
                        }
                        for (const Goap::Fact& e : a.mEffects)
                        {
                            leaves = leaves || kind == StepKind::eExit || (e.mKey == Key::kRegion && e.mValue != region);
                        }
                    }
                    if (!leaves)
                    {
                        continue;
                    }
                }
            }
            const Goap::Fact fact{Key::kRegion, region};
            const Goap::Plan sub = Goap::Planner::Find(domain.mStart, {fact}, actions);
            // Through a door or a well first: along a floor nothing has led him onto is where what the
            // doors were shut against lives (Fleeches, in the Mudanchee vault)
            bool byDoor = false;
            for (s32 stepIdx : sub.mSteps)
            {
                const DomainStep& st = domain.mSteps[actions[stepIdx].mTag];
                const EdgeKind kind = st.mKind == StepKind::eCross ? mKnow->mNav.Edges()[st.mEdge].mKind : EdgeKind::eWalk;
                byDoor = byDoor || kind == EdgeKind::eDoor || kind == EdgeKind::eWell || kind == EdgeKind::ePortal;
            }
            if (sub.mFound && !sub.mSteps.empty() && byDoor != doorPass)
            {
                continue;
            }
            // (AE, saving them, in the brewery: nor one that leaves him where nothing known takes him back to where he is:
            // looked about in, it is a trap. Zulag 3's path 9, the falls of 1337,1140 and 1287,1240 into the pocket of
            // 1262,1440, whose way out wants the Sligs bombed first: gone to as somewhere new after each rewind to the path's
            // start, stuck there twelve times, STUCK, nec/smg29 f=860665.)
            // (one with a known way out of the path from there is not a trap)
            if (sub.mFound && !sub.mSteps.empty() && mIsAe && SavesMudokons() && mWorld.mBrewery)
            {
                const Goap::State there = Goap::Planner::Apply(domain.mStart, sub, actions);
                if (Goap::Planner::Short(there, {{Key::kRegion, domain.mStart.Get(Key::kRegion)}}, actions) < 0 && Goap::Planner::Short(there, {{Key::kExited, 1}}, actions) < 0)
                {
                    continue;
                }
            }
            if (sub.mFound && !sub.mSteps.empty() && (!best.mFound || sub.mCost < best.mCost))
            {
                best = sub;
                bestGoal = "Go somewhere new (region " + std::to_string(region) + ")";
                bestGoalId = GoalId{GoalKind::eSomewhereNew, static_cast<u32>(region)};
                bestFacts = {fact};
                mRegionGoal = key;
                plansFound++;
            }
        }
        }
        if (best.mFound)
        {
            mRegionTries[mRegionGoal]++;
        }
    }
    // (AO: the ways ruled out here allowed again first: what killed him may be gone. Zulag 2's path 2: the ledge of
    // the lever 2513 ruled out with the deaths to the Slig of the lift, and that Slig dead, switch 11's lever by the lift
    // was given up on.)
    // (and what killed him given up on, the step onto that lift with it: that Slig is dead)
    if (!best.mFound && errandOpen && !mIsAe && mKnow && (!mKnow->mBannedEdges.empty() || !mFailedActions.empty()) && mAbe.mFrame - mForgaveFrame > 900)
    {
        mForgaveFrame = mAbe.mFrame;
        Log("no way to the errand: " + std::to_string(mKnow->mBannedEdges.size()) + " ways ruled out and " + std::to_string(mFailedActions.size()) + " things given up here are allowed again");
        const std::map<std::string, s32> kept = FailuresKept(mFailedActions, mActionDeaths, mFailedTotal);
        mKnow->mBannedEdges.clear();
        mFailedActions.clear();
        mActionDeaths.clear();
        mFailedTotal = kept;
        // (and the plan in hand let go: it was made for somewhere new for want of a way to the errand, and with what was
        // given up allowed again the errand is planned for first. Zulag 4's path 8: kept on for region 14 by the cheaper way
        // the allowed roll at Slog#4002 made, it took over Slig#4003 and burst it, the one Slig that can pull lever 46's
        // lever, and the errand was gone for good.)
        mKeptPlan.clear();
        return ThinkAgain() ? 1 : 0;
    }
    // (AO: not for an action given up once only for want of a moment, with no death (ScrabWaryTask::kNoMoment): that was
    // to try what else there is first, and there is nothing else. Allowed again with its count kept, it is gone for
    // anyway. The Scrabanian Temple's path 9, the lever of 1007 past the Scrab at 1425,716: given up at once and left.)
    if (!best.mFound && errandOpen && !mIsAe)
    {
        bool again = false;
        for (const auto& kept : FailuresKept(mFailedActions, mActionDeaths, mFailedTotal))
        {
            if (kept.second == 1 && mFailedActions.erase(kept.first) != 0)
            {
                again = true;
                Log("no way to the errand but " + kept.first + ", given up for want of a moment: that anyway");
            }
        }
        if (again)
        {
            return ThinkAgain() ? 1 : 0;
        }
    }
    if (!best.mFound && errandOpen)
    {
        // No way to what the door elsewhere wants: that is given up, and the path is left like any other
        for (const s32 sw : mLevel.Errands(mAbe.mPath))
        {
            if (mWorld.Switch(sw) == 0 && mErrandsLeft.insert({mAbe.mLevel * 1000 + mAbe.mPath, sw}).second)
            {
                Log("no way to set switch " + std::to_string(sw) + " for the door of another path: given up (" + misses + ")");
            }
        }
        return ThinkAgain() ? 1 : 0;
    }
    if (!best.mFound)
    {
        return NoPlanAtAll(domain, plan, misses) ? 1 : 0;
    }
    return -1;
}

s32 Bot::ErrandHangOf(const NavGraph& nav, s32 crossEdge, const DomainStep* next)
{
    if (crossEdge < 0 || crossEdge >= static_cast<s32>(nav.Edges().size()) || !next || next->mKind != StepKind::eGreetOff || next->mEdge < 0)
    {
        return -1;
    }
    const NavEdge& up = nav.Edges()[crossEdge];
    if (up.mKind != EdgeKind::eHoistUp || next->mEdge != up.mTo)
    {
        return -1;
    }
    // (the greeting's home is where the hoist down from its cell ends: it must be where this one starts)
    s32 home = -1;
    for (const NavEdge& e : nav.Edges())
    {
        if (e.mFrom == next->mEdge && e.mKind == EdgeKind::eHoistDown)
        {
            home = e.mTo;
        }
    }
    return home == up.mFrom ? up.mFrom : -1;
}

bool Bot::SligAsleepNow(const World& world, u32 id)
{
    const Entity* e = world.Find(id);
    if (!e || e->mState != 1)
    {
        return false;
    }
    for (const SligAt& s : world.mSligs)
    {
        if (s.mId == id && !s.mAsleep && !s.mPossessed)
        {
            return false;
        }
    }
    return true;
}

s32 Bot::ZoneTakeOverAfterWalks(const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const Domain& domain, const NavGraph& nav)
{
    bool walked = false;
    for (const s32 k : plan.mFound ? plan.mSteps : NoneOf<s32>())
    {
        const DomainStep& st = domain.mSteps[actions[static_cast<std::size_t>(k)].mTag];
        if (st.mKind == StepKind::eLogic)
        {
            continue;
        }
        if (st.mKind == StepKind::eCross && st.mOther == 0 && st.mEdge >= 0 && nav.Edges()[st.mEdge].mKind == EdgeKind::eWalk)
        {
            walked = true;
            continue;
        }
        return walked && st.mKind == StepKind::eZone && st.mTarget != 0 ? k : -1;
    }
    return -1;
}

bool Bot::PlanRingErrand(const Domain& domain, const std::vector<Goap::Action>& actions, Goap::Plan& best)
{
    if (mRingErrand.mBack < 0 || !mKnow)
    {
        return false;
    }
    if (mRingErrand.mLevel != mAbe.mLevel || static_cast<s32>(mAbe.mFrame) - mRingErrand.mSince > kRingErrandFrames || static_cast<s32>(mAbe.mFrame) < mRingErrand.mSince)
    {
        Log("the ring errand for path " + std::to_string(mRingErrand.mBack) + " given up");
        GiveUpRingErrand();
        return false;
    }
    if (mAbe.mPath == mRingErrand.mBack)
    {
        if (mRingErrand.mLeft)
        {
            Log(std::string("back in path ") + std::to_string(mAbe.mPath) + (mWorld.mRing ? " with the ring" : " without the ring"));
            // (without it: given up, as one with no way to it)
            if (mWorld.mRing)
            {
                mRingErrand = RingErrand{};
            }
            else
            {
                GiveUpRingErrand();
            }
        }
        return false;
    }
    mRingErrand.mLeft = true;
    // (only the ways out back into that path: the others can't be taken)
    std::vector<Goap::Action> back = actions;
    for (Goap::Action& a : back)
    {
        const DomainStep& st = domain.mSteps[a.mTag];
        if ((st.mKind == StepKind::eExit || st.mKind == StepKind::eRingFetch) && !RingErrandExit(mKnow->mNav, st.mEdge, mRingErrand.mBack, st.mKind))
        {
            a.mPre.push_back({Key::kGameEnded, 7});
        }
    }
    const std::vector<Goap::Fact> facts = mWorld.mRing ? std::vector<Goap::Fact>{{Key::kExited, 1}} : std::vector<Goap::Fact>{{Key::kRing, 1}, {Key::kExited, 1}};
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, facts, back);
    if (!plan.mFound || plan.mSteps.empty())
    {
        Log("no way to the ring and back to path " + std::to_string(mRingErrand.mBack) + ": the errand given up (" + plan.mMiss + ")");
        GiveUpRingErrand();
        return false;
    }
    best = plan;
    return true;
}

// (AO: given up, it is not set out on again from that path with nothing changed there: Scrabania's path 4, "Fetch the ring from
// path 6 by the exit at 4711,1280", and on path 6 "no way to the ring and back to path 4: the errand given up", six times and
// STUCK "back and forth between paths", batch 14)
void Bot::GiveUpRingErrand()
{
    if (mRingErrand.mBack >= 0 && mRingErrand.mVia >= 0)
    {
        mRingErrandsGivenUp[RingErrandKey(mRingErrand.mLevel, mRingErrand.mBack, mRingErrand.mVia)] = mRingErrand.mKey;
    }
    mRingErrand = RingErrand{};
}

std::map<s32, s32> Bot::GrenadePaths(const LevelGraph& level, s32 path, const std::vector<s32>& exitPaths, const std::set<s32>& dry)
{
    std::map<s32, s32> out;
    for (const s32 via : exitPaths)
    {
        const s32 hops = via >= 0 && via != path ? level.GrenadeHops(path, via, dry) : -1;
        if (hops > 0 && (out.count(via) == 0 || hops < out[via]))
        {
            out[via] = hops;
        }
    }
    return out;
}

s32 Bot::GrenadeErrandHop(const LevelGraph& level, s32 path, s32 back, bool have, bool machineHere, const std::set<s32>& dry)
{
    if (back < 0)
    {
        return -1;
    }
    if (have)
    {
        return level.NextHop(path, back);
    }
    if (machineHere && dry.count(path) == 0)
    {
        return -1;
    }
    std::set<s32> skip = dry;
    skip.insert(path);
    // (and not the path it is for, though it is gone through: its own machine was left out of the errand's plan, GrenadePaths. The Rupture
    // Farms return's path 16, out by its east exit into path 18 for path 20's, seed 2: from 18 back into 16 for its own, below the ledge of
    // 695, which there was no way to, then given up with none)
    const s32 to = level.NearestGrenades(path, skip, {back});
    return to >= 0 ? level.NextHop(path, to) : -1;
}

bool Bot::PlanGrenadeErrand(const Domain& domain, const std::vector<Goap::Action>& actions, Goap::Plan& best, std::vector<Goap::Fact>& facts)
{
    if (mGrenadeErrand.mBack < 0 || !mKnow)
    {
        return false;
    }
    if (mGrenadeErrand.mLevel != mAbe.mLevel || static_cast<s32>(mAbe.mFrame) - mGrenadeErrand.mSince > kGrenadeErrandFrames || static_cast<s32>(mAbe.mFrame) < mGrenadeErrand.mSince)
    {
        Log("the grenade errand for path " + std::to_string(mGrenadeErrand.mBack) + " given up");
        GiveUpGrenadeErrand();
        return false;
    }
    // (back without any, by way of a path whose boom machine was no use, with another left: on through here to that one. The Rupture
    // Farms return's path 16: path 15's two are past its Slig spawners, path 20's three paths off the other way.)
    const bool onThrough = mAbe.mPath == mGrenadeErrand.mBack && mGrenadeErrand.mLeft && mWorld.mRocks == 0 &&
                           GrenadeErrandHop(mLevel, mAbe.mPath, mGrenadeErrand.mBack, false, false, GrenadeDry()) >= 0;
    if (mAbe.mPath == mGrenadeErrand.mBack && !onThrough)
    {
        if (mGrenadeErrand.mLeft)
        {
            Log(std::string("back in path ") + std::to_string(mAbe.mPath) + (mWorld.mRocks > 0 ? " with grenades" : " without grenades"));
            if (mWorld.mRocks > 0)
            {
                mGrenadeErrand = GrenadeErrand{};
            }
            else
            {
                GiveUpGrenadeErrand();
            }
        }
        return false;
    }
    mGrenadeErrand.mLeft = true;
    const bool have = mWorld.mRocks > 0;
    // Only the ways out into `hop`: the others can't be taken
    const auto onlyInto = [&](s32 hop)
    {
        std::vector<Goap::Action> way = actions;
        for (Goap::Action& a : way)
        {
            const DomainStep& st = domain.mSteps[a.mTag];
            const bool out = st.mKind == StepKind::eExit || st.mKind == StepKind::eRingFetch || st.mKind == StepKind::eGrenadeFetch;
            if (out && !(st.mKind == StepKind::eExit && RingErrandExit(mKnow->mNav, st.mEdge, hop, st.mKind)))
            {
                a.mPre.push_back({Key::kGameEnded, 7});
            }
        }
        return way;
    };
    // (with none, a boom machine here: stocked up from it and out on the way back, with as many as are left by then, the most
    // first: the way back from it may spend some. Rupture Farms return's path 20: one on the flying mine and one on the Slig on
    // the ledge, "Now you can head back to the right and take the elevator back up". One with no way back from it is no use.)
    s32 gives = 0;
    for (const Goap::Action& a : have || GrenadeDry().count(mAbe.mPath) != 0 ? NoneOf<Goap::Action>() : actions)
    {
        const DomainStep& st = domain.mSteps[a.mTag];
        const Entity* machine = st.mKind == StepKind::eRocks && st.mOther != 2 ? mWorld.Find(st.mEntity) : nullptr;
        bool boom = false;
        for (std::size_t k = 0; machine && k < mWorld.mEntities.size() && k < mWorld.mTlvs.size(); k++)
        {
            boom = boom || (&mWorld.mEntities[k] == machine && mWorld.mTlvs[k] && static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType == ReliveTypes::eBoomMachine);
        }
        for (const Goap::Fact& f : boom ? a.mEffects : NoneOf<Goap::Fact>())
        {
            gives = f.mKey == Key::kRocks ? std::max(gives, f.mValue) : gives;
        }
    }
    if (gives > 0)
    {
        const s32 backHop = mLevel.NextHop(mAbe.mPath, mGrenadeErrand.mBack);
        const std::vector<Goap::Action> way = onlyInto(backHop);
        // (the stock-up alone, with a way out from where it leaves him: planned together, the exit, which leaves no place behind, came
        // first and he went out with none)
        const std::vector<Goap::Fact> want{{Key::kRocks, gives}};
        const Goap::Plan got = backHop >= 0 ? Goap::Planner::Find(domain.mStart, want, way) : Goap::Plan{};
        if (got.mFound && !got.mSteps.empty())
        {
            const Goap::State after = Goap::Planner::Apply(domain.mStart, got, way);
            bool back = false;
            for (s32 v = gives; v >= 1 && !back; v--)
            {
                back = Goap::Planner::Find(after, {{Key::kRocks, v}, {Key::kExited, 1}}, way).mFound;
            }
            if (back)
            {
                best = got;
                facts = want;
                return true;
            }
        }
        // (none to be had here and brought back: on to the next one)
        Log("no way to the boom machine of path " + std::to_string(mAbe.mPath) + " and back for the grenade errand: on to the next");
        mGrenadeErrand.mDry.insert(mAbe.mPath);
        mGrenadeDryPaths.insert(mAbe.mLevel * 1000 + mAbe.mPath);
    }
    const s32 hop = GrenadeErrandHop(mLevel, mAbe.mPath, mGrenadeErrand.mBack, have, false, GrenadeDry());
    if (hop < 0)
    {
        Log("no boom machine left for the grenade errand for path " + std::to_string(mGrenadeErrand.mBack) + ": given up");
        GiveUpGrenadeErrand();
        return false;
    }
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, onlyInto(hop));
    if (!plan.mFound || plan.mSteps.empty())
    {
        Log("no way on to path " + std::to_string(hop) + " on the grenade errand for path " + std::to_string(mGrenadeErrand.mBack) + ": given up (" + plan.mMiss + ")");
        GiveUpGrenadeErrand();
        return false;
    }
    best = plan;
    facts = {{Key::kExited, 1}};
    return true;
}

std::set<s32> Bot::GrenadeDry() const
{
    std::set<s32> dry = mGrenadeErrand.mDry;
    std::set<s32> been;
    for (const s32 key : mGrenadeDryPaths)
    {
        if (key / 1000 == mAbe.mLevel)
        {
            dry.insert(key % 1000);
        }
    }
    for (const s32 key : mGrenadeBeen)
    {
        if (key / 1000 == mAbe.mLevel)
        {
            been.insert(key % 1000);
        }
    }
    // (the profile's been=<level>/<path>: paths of this level the run had been in before it was started here, as a path test's save is)
    for (const s32 path : BeenPaths(mProfile, GameView::LevelName(mAbe.mLevel)))
    {
        been.insert(path);
    }
    for (const s32 path : GrenadeNoStock(mLevel.WithMudokons(), been, mAbe.mPath, mGrenadeErrand.mBack))
    {
        dry.insert(path);
    }
    return dry;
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

bool Bot::OnErrandBackTo(s32 level, s32 path) const
{
    return (mGrenadeErrand.mLevel == level && mGrenadeErrand.mBack == path) || (mRingErrand.mLevel == level && mRingErrand.mBack == path);
}

std::set<s32> Bot::GrenadeNoStock(const std::set<s32>& withMudokons, const std::set<s32>& been, s32 here, s32 back)
{
    std::set<s32> out;
    for (const s32 path : withMudokons)
    {
        if (been.count(path) == 0 && path != here && path != back)
        {
            out.insert(path);
        }
    }
    return out;
}

void Bot::GiveUpGrenadeErrand()
{
    if (mGrenadeErrand.mBack >= 0 && mGrenadeErrand.mVia >= 0)
    {
        mGrenadeErrandsGivenUp[RingErrandKey(mGrenadeErrand.mLevel, mGrenadeErrand.mBack, mGrenadeErrand.mVia)] = mGrenadeErrand.mKey;
    }
    mGrenadeErrand = GrenadeErrand{};
}

bool BotMemory::RingErrandSpent(const std::map<s32, u64>& givenUp, s32 key, u64 stateNow)
{
    const auto it = givenUp.find(key);
    return it != givenUp.end() && it->second == stateNow;
}

bool BotMemory::RingFetchGivenUp(const Domain& domain, const Goap::Action& a, const std::map<s32, u64>& givenUp, s32 level, s32 back, u64 stateNow)
{
    return a.mTag >= 0 && a.mTag < static_cast<s32>(domain.mSteps.size()) && domain.mSteps[a.mTag].mKind == StepKind::eRingFetch &&
           RingErrandSpent(givenUp, RingErrandKey(level, back, static_cast<s32>(domain.mSteps[a.mTag].mOther)), stateNow);
}

bool Bot::RingErrandExit(const NavGraph& nav, s32 exit, s32 backPath, StepKind kind)
{
    return kind == StepKind::eExit && exit >= 0 && exit < static_cast<s32>(nav.Exits().size()) && nav.Input().mFeatures[nav.Exits()[exit].mFeature].mDestPath == backPath;
}

std::vector<s32> Bot::PlanLiftStops(const std::vector<s32>& steps, const std::vector<Goap::Action>& actions, const Domain& domain, const NavGraph* nav, bool isAe, bool saves)
{
    std::vector<s32> stops;
    for (const s32 stepIdx : steps)
    {
        // (AO, saving them: not what a rescue wants of a lift for the Mudokon's way (Domain's Key::LiftAt for it): the lead rides it.
        // Kept, the lift was never ridden by the lead, "no way the ones following him can come by", the Rupture Farms return's path
        // 7, #8007 led from 1539,1172 to the portal of 10001 by the lift's bottom stop.)
        const bool rescueLift = !isAe && saves && domain.mSteps[actions[stepIdx].mTag].mKind == StepKind::eRescue;
        for (const Goap::Fact& need : rescueLift ? NoneOf<Goap::Fact>() : actions[stepIdx].mPre)
        {
            if (need.mKey >= Key::LiftAt(0) && need.mKey < Key::LiftAt(0) + 1000000 && need.mValue == 1)
            {
                stops.push_back(static_cast<s32>(need.mKey - Key::LiftAt(0)));
            }
        }
        // (and a crossing onto a lift's stop from off it: it needs no Key::LiftAt once the lift is there, which is when
        // it gets ridden away. Scrabania's path 6, the beast's fall onto the lift of 4576 at 1281.)
        const DomainStep& planned = domain.mSteps[actions[stepIdx].mTag];
        if (nav && planned.mKind == StepKind::eCross && planned.mEdge >= 0 && planned.mEdge < static_cast<s32>(nav->Edges().size()))
        {
            const NavEdge& onto = nav->Edges()[planned.mEdge];
            const s32 stop = nav->Nodes()[onto.mTo].mLiftStop;
            if (onto.mKind != EdgeKind::eLift && stop >= 0 && nav->Nodes()[onto.mFrom].mLiftStop < 0)
            {
                stops.push_back(stop);
            }
        }
    }
    return stops;
}

bool Bot::PlanGainsShrykull(const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const Domain& domain)
{
    if (!plan.mFound || domain.mStart.Get(Key::kShrykull) == 1)
    {
        return false;
    }
    for (const s32 k : plan.mSteps)
    {
        const Goap::Action& a = actions[static_cast<std::size_t>(k)];
        if (std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::kShrykull, 1}) != a.mEffects.end())
        {
            return true;
        }
    }
    return false;
}

bool Bot::PlanWastesRing(const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const Domain& domain)
{
    if (!plan.mFound || domain.mStart.Get(Key::kRing) != 1)
    {
        return false;
    }
    for (const s32 k : plan.mSteps)
    {
        const Goap::Action& a = actions[static_cast<std::size_t>(k)];
        if (a.mTag >= 0 && a.mTag < static_cast<s32>(domain.mSteps.size()) && domain.mSteps[a.mTag].mKind == StepKind::eRingBlast)
        {
            return false;
        }
    }
    return Goap::Planner::Apply(domain.mStart, plan, actions).Get(Key::kRing) == 0;
}

bool Bot::SaveGoalBefore(const SaveGoalTiers& a, const SaveGoalTiers& b)
{
    if (a.mStrandsSaves != b.mStrandsSaves)
    {
        return !a.mStrandsSaves;
    }
    if (a.mLeavesAtHand != b.mLeavesAtHand)
    {
        return !a.mLeavesAtHand;
    }
    if (a.mWastesRing != b.mWastesRing)
    {
        return !a.mWastesRing;
    }
    if (a.mGainsShrykull != b.mGainsShrykull)
    {
        return a.mGainsShrykull;
    }
    if (a.mLetsOut != b.mLetsOut)
    {
        return !a.mLetsOut;
    }
    if (a.mFreed != b.mFreed)
    {
        return a.mFreed;
    }
    return a.mCost < b.mCost;
}

bool Bot::PlanLetsOutSligs(const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const World& world)
{
    for (const s32 step : plan.mSteps)
    {
        for (const Goap::Fact& fact : actions[step].mEffects)
        {
            for (const Entity& e : world.mEntities)
            {
                // (not one the same step takes over and is rid of: the Slig a lever or zone lets out, taken over as it comes,
                // SpawnedSligTakeOvers. The Rupture Farms return's path 15: the zone of 181's Slig#5008 for the two of 317, put
                // last, after the way down past those two that killed him 169 times on the way back up to the zone.)
                const std::vector<Goap::Fact>& effects = actions[step].mEffects;
                const bool rid = std::find(effects.begin(), effects.end(), Goap::Fact{Key::Mud(e.mId), 2}) != effects.end();
                if (e.mKind == EntityKind::eSlig && !e.mGone && e.mSwitch > 1 && fact.mKey == Key::Switch(e.mSwitch) && fact.mValue != 0 && world.Switch(e.mSwitch) == 0 && !rid)
                {
                    return true;
                }
            }
        }
    }
    return false;
}

// No plan for anything at all: what is left to try before it is the end, one rung a time (each sets a task, or
// is passed over for the next), and then the end
bool Bot::NoPlanAtAll(const Domain& domain, const Goap::Plan& plan, const std::string& misses)
{
    // What failed from somewhere else may work from here: once in a while everything but what
    // killed Abe gets another go
    // (AO, saving them: not for ever from one spot with nothing changed. The Rupture Farms return's path 18, a7: the way
    // out under the saw of 6471 failed after its 900 frames' wait, which is this rung's own interval: forgiven and gone
    // for again 1,872 times, and what comes after this rung never did.)
    const bool forgiveDue = !mFailedActions.empty() && mAbe.mFrame - mForgaveFrame > 900;
    const bool forgiveSpent = forgiveDue && !mIsAe && SavesMudokons() && !ForgiveAgain(mForgaveSpot, mAbe.mX, mAbe.mY, WorldStateKey());
    if (forgiveSpent && mForgaveSpot.mCount == kSpotFails + 1)
    {
        Log("no plan: what failed here was tried again " + std::to_string(kSpotFails) + " times with nothing changed: no more of that");
    }
    if (forgiveDue && !forgiveSpent)
    {
        mForgaveFrame = mAbe.mFrame;
        for (auto it = mFailedActions.begin(); it != mFailedActions.end();)
        {
            const auto deaths = mActionDeaths.find(it->first);
            const auto total = mFailedTotal.find(it->first);
            // (a way out of the path is never ruled out for good: there is no going on without one. What
            // ends that is the same cell killing him twenty times. The second Mudomo vault in the run
            // from the Mines: both its exits given up on with its Paramites after him, and he stood
            // at one of them with no plan.)
            const bool forGood = it->first.rfind("Exit ", 0) != 0 && ((deaths != mActionDeaths.end() && deaths->second >= 3) || (total != mFailedTotal.end() && total->second >= 6));
            it = forGood ? std::next(it) : mFailedActions.erase(it);
        }
        // (and the ways ruled out in this path: one of them may be the only way there is. Bonewerkz' path
        // 2 in the run from the Mines: a hop over its mines ruled out after two deaths by the flying
        // Slig's grenades, with another way known then that was no way a moment later.)
        if (mKnow && !mKnow->mBannedEdges.empty())
        {
            Log("no plan: " + std::to_string(mKnow->mBannedEdges.size()) + " ways ruled out here are allowed again");
            mKnow->mBannedEdges.clear();
        KeepDeadly();
        }
        Log("no plan: trying again what failed before");
        return ThinkAgain();
    }
    // The way on shut by switches nothing here sets (a hub whose door wants its side paths done): into
    // a path of this level he has not been in yet
    if (mNewPathFor != mAbe.mPath)
    {
        mNewPathFor = mAbe.mPath;
        Log("no way on from here: any path of this level not yet been in will do");
        return ThinkAgain();
    }
    // Nothing at all, with the beast left out of the ways out: they are let be ways again (Replan's lookFirst)
    if (mKnow && mWorld.mMount.mLive && (mWorld.mMount.mRidden || mWorld.mMount.mPath == mKnow->mNav.Input().mPath) && mLookedForMount.insert(mAbe.mLevel * 1000 + mAbe.mPath).second)
    {
        Log("nothing more to look into here: the ways out without the beast too");
        return ThinkAgain();
    }
    // Nothing at all: back out the way he came in
    // (three times at most from one path: he can come into it again by another door)
    if (mBackFor != mAbe.mPath && mBackOuts[{mAbe.mLevel, mAbe.mPath}] < 3)
    {
        mBackOuts[{mAbe.mLevel, mAbe.mPath}]++;
        mBackFor = mAbe.mPath;
        Log("no way on from here: back out the way he came in");
        return ThinkAgain();
    }
    // Before that is the end: all that failed here and every way ruled out here once more, four times
    // at most in a path. What failed did so in a state that is gone: a Slig that watched then, a way
    // that was blocked then. (Bonewerkz' path 2 come into from the annex: a walk ruled out while a
    // Slig stood in it, the lever beyond it given up on, and the end at a door that does nothing.)
    // (AO, saving them: and the ways the flying mines left no time for: their laps are not alike, and what was seen of them then is not
    // all there is to see. The Stock Yards' path 6 come into 4,000 frames later than the run before: "the flying mines never leave the
    // time for that" at 4486,236 on the only way out, no rocks to be had for them, and that was the end, a19; the run before walked it.)
    const bool minesForgiven = ForgiveMineBlocks();
    if (mKnow && mLastChances[{mAbe.mLevel, mAbe.mPath}] < 4 && (!mFailedActions.empty() || !mKnow->mBannedEdges.empty() || minesForgiven))
    {
        mLastChances[{mAbe.mLevel, mAbe.mPath}]++;
        Log("no plan at all: the " + std::to_string(mFailedActions.size()) + " things that failed and the " + std::to_string(mKnow->mBannedEdges.size()) + " ways ruled out here once more");
        mFailedActions.clear();
        const s32 spotPath = mAbe.mLevel * 1000 + mAbe.mPath;
        for (auto it = mSpotFails.begin(); it != mSpotFails.end();)
        {
            it = it->first.first == spotPath ? mSpotFails.erase(it) : std::next(it);
        }
        mKnow->mBannedEdges.clear();
        mBackFor = -1;
        KeepDeadly();
        mForgaveFrame = mAbe.mFrame;
        return ThinkAgain();
    }
    // (with Slogs awake on his floor it is theirs to move: a run from them is what comes next, MakeFlee,
    // as soon as nothing is between them and him. Bonewerkz' Executive Office: through the sensor
    // that lets three out behind him there is no plan, the floors ahead being theirs, and that was
    // the end, before the slam door they were behind was up.)
    if (mIsAe && (mSlogStuckWaits == 0 || mAbe.mFrame - mSlogStuckFrame < 200))
    {
        for (const SlogAt& slog : mWorld.mSlogs)
        {
            if ((!slog.mAsleep || slog.mWaking) && std::abs(slog.mY - mAbe.mY) <= 30 && std::abs(slog.mX - mAbe.mX) < 800)
            {
                if (mSlogStuckWaits++ == 0)
                {
                    mSlogStuckFrame = mAbe.mFrame;
                    Log("no plan, and Slogs awake on this floor: theirs to move");
                }
                if (std::unique_ptr<Task> flee = MakeSlogFlee())
                {
                    mTask = std::move(flee);
                    mTaskAction.clear();
                    return true;
                }
                return ThinkAgain();
            }
        }
    }
    // And a while longer where he stands, a dozen times in a path: what was just done may not have
    // done all it does yet. (Bonewerkz' fourth boiler come to from the annex: its wheel sets a clock
    // of 55 frames going that lets the Slogs out, the run from them by the well is what follows, and
    // it was the end a frame before they were after him.)
    // (thirty of them, a minute in all: Sligs that watch the only way on walk their beats. FeeCo's path 3
    // in the run from the Mines: no way to its first door as he came in, and the end 900 frames on.)
    if (mNoPlanWaits[{mAbe.mLevel, mAbe.mPath}] < 30)
    {
        if (mNoPlanWaits[{mAbe.mLevel, mAbe.mPath}]++ == 0)
        {
            Log("no plan at all: a while here before that is the end");
        }
        mHold = 60;
        return ThinkAgain();
    }
    // Sligs that can only be taken over from a floor of the other scale: that is a way as well (Scrabania's path 1,
    // "you are now in the background and can possess the Slig in the foreground"). The last thing tried: the plans of the paths
    // that have one without it stand as they are.
    if (mKnow && !mKnow->mAcrossScales)
    {
        mKnow->mAcrossScales = true;
        Log("no plan: Sligs taken over from the other scale too");
        return ThinkAgain();
    }
    // (what there was to plan with, for whoever reads the log)
    Log("the actions there were:\n" + domain.Text());
    if (!mIsAe && SavesMudokons())
    {
        NoteStuckOpeners(mStuckOpeners[mAbe.mLevel * 1000 + mAbe.mPath], domain);
    }
    Stuck(StuckWhy::eNoPlan, "no_plan: Leave the path: " + plan.mMiss + ". " + domain.Frontier() + (misses.empty() ? "" : " Also no plan for: " + misses));
    return false;
}

std::string Bot::LiftsKey() const
{
    std::string key;
    for (const LiftAt& lift : mWorld.mLifts)
    {
        key += std::to_string(lift.mX1) + "," + std::to_string(lift.mY) + ";";
    }
    return key;
}

bool Bot::ThinkAgain()
{
    mTask = std::make_unique<GoToTask>("think again", [](s32)
                                       { return true; });
    mTaskAction.clear();
    return true;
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

// (AO, saving them: stuck with no plan and back at the path's first save: the Mudokons of the path not saved by then are given
// up for the tries after, and the path is done again for the ones that were and for its way out. What was planned for them led
// to where there is no plan. The Stock Yards' path 2: #9006 and #10007 behind the bird portal of 3661 that never opened, the
// floor before it with no other way out; ten rewinds, the same plan each time, a11.)
// (AE, saving them: not one given up on for setting out on it over and over with nothing saved)
// (nor a sick one while he has no power to cure it: Domain::SickForNow. Necrum's path 3, till after the trials.)
// (nor one in a secret area given up on: Bot::SecretFailed)
// (AO, saving them: only the one given up on. Stock Yards 2's #9006/#10007 were goals again 11 times after "given up on this path")
Goap::Plan Bot::PlanWithWayOut(const Goap::State& start, const std::vector<Goap::Fact>& facts, const std::vector<Goap::Action>& actions, bool outAfterGoal)
{
    std::vector<Goap::Fact> withOut = facts;
    withOut.push_back({Key::kExited, 1});
    // (the way out after the rescue, not before it: what leaves the path needs the goal had. Left first, "exited" stayed so in the
    // plan and the rest of it was for a path he was no longer in. The Rupture Farms return's path 7, #7002: "Exit 315,314 to path
    // 13" as the first of 7 steps, out by it, back by paths 5 and 13, the same plan again: "back and forth between paths", a22.)
    // (AO only: in AE an exit that leaves before the goal can still be the plan's last step for another path of the level, and
    // tying every exit to the goal lost FeeCo's #2008/#2009, whose way out is Lever#2016 pulled by the flying Slig first)
    std::vector<Goap::Action> after = actions;
    for (Goap::Action& a : after)
    {
        if (!outAfterGoal)
        {
            break;
        }
        if (std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::kExited, 1}) != a.mEffects.end())
        {
            for (const Goap::Fact& f : facts)
            {
                if (std::find(a.mPre.begin(), a.mPre.end(), f) == a.mPre.end() && std::find(a.mEffects.begin(), a.mEffects.end(), f) == a.mEffects.end())
                {
                    a.mPre.push_back(f);
                }
            }
        }
    }
    const Goap::Plan both = Goap::Planner::Find(start, withOut, after);
    // (the steps up to the rescue only: the way out itself is planned once it is done)
    Goap::Plan upTo = both;
    upTo.mSteps.clear();
    for (const s32 a : both.mFound ? both.mSteps : std::vector<s32>{})
    {
        upTo.mSteps.push_back(a);
        if (Goap::Planner::Apply(start, upTo, actions).HasAll(facts))
        {
            break;
        }
    }
    upTo.mFound = both.mFound && !upTo.mSteps.empty() && Goap::Planner::Find(Goap::Planner::Apply(start, upTo, actions), {{Key::kExited, 1}}, actions).mFound;
    return upTo;
}

// The facts (not where he is) that actions out of the places he can be in from s lack, to get him to some place he can't otherwise be
std::vector<Goap::Fact> Bot::FrontierLacks(const Goap::State& s, const std::vector<Goap::Action>& actions)
{
    std::set<std::pair<u32, s32>> got;
    for (const Goap::Fact& f : s.Facts())
    {
        got.insert({f.mKey, f.mValue});
    }
    const auto has = [&got, &s](const Goap::Fact& f)
    {
        return got.count({f.mKey, f.mValue}) != 0 || (f.mValue == 0 && s.Get(f.mKey) == 0);
    };
    for (bool more = true; more;)
    {
        more = false;
        for (const Goap::Action& a : actions)
        {
            bool can = true;
            for (const Goap::Fact& f : a.mPre)
            {
                can = can && has(f);
            }
            for (const Goap::Fact& f : a.mEffects)
            {
                if (can && !has(f))
                {
                    got.insert({f.mKey, f.mValue});
                    more = true;
                }
            }
        }
    }
    std::vector<Goap::Fact> lacks;
    for (const Goap::Action& a : actions)
    {
        bool there = true;
        for (const Goap::Fact& f : a.mPre)
        {
            there = there && (f.mKey != Key::kRegion || has(f));
        }
        bool into = false;
        for (const Goap::Fact& e : a.mEffects)
        {
            into = into || (e.mKey == Key::kRegion && !has(e));
        }
        if (!there || !into)
        {
            continue;
        }
        for (const Goap::Fact& f : a.mPre)
        {
            if (f.mKey != Key::kRegion && f.mKey != Key::kExited && !has(f) && std::find(lacks.begin(), lacks.end(), f) == lacks.end())
            {
                lacks.push_back(f);
            }
        }
    }
    return lacks;
}

// A plan for the facts that leaves no way out: for each fact the places beyond lack that can be had alone, a plan for it first, then
// for the facts, kept if there is a way out after both (not found otherwise)
Goap::Plan Bot::PlanLackedFirst(const Goap::State& start, const std::vector<Goap::Fact>& facts, const Goap::Plan& plain, const std::vector<Goap::Action>& actions)
{
    Goap::Plan none;
    if (!plain.mFound)
    {
        return none;
    }
    for (const Goap::Fact& lack : FrontierLacks(Goap::Planner::Apply(start, plain, actions), actions))
    {
        if (start.Has(lack))
        {
            continue;
        }
        const Goap::Plan first = Goap::Planner::Find(start, {lack}, actions);
        none.mMiss += " [" + std::to_string(lack.mKey) + "=" + std::to_string(lack.mValue) + " alone: " + (first.mFound ? "found" : first.mMiss) + "]";
        if (!first.mFound || first.mSteps.empty())
        {
            continue;
        }
        const Goap::State mid = Goap::Planner::Apply(start, first, actions);
        const Goap::Plan then = Goap::Planner::Find(mid, facts, actions);
        if (!then.mFound || then.mSteps.empty() || !Goap::Planner::Find(Goap::Planner::Apply(mid, then, actions), {{Key::kExited, 1}}, actions).mFound)
        {
            none.mMiss += " [then: " + (then.mFound ? std::string("no way out, after:") + FrontierDiag(Goap::Planner::Apply(mid, then, actions), actions) : then.mMiss) + "]";
            continue;
        }
        Goap::Plan both = first;
        both.mSteps.insert(both.mSteps.end(), then.mSteps.begin(), then.mSteps.end());
        both.mCost = first.mCost + then.mCost;
        both.mExpanded = first.mExpanded + then.mExpanded;
        return both;
    }
    return none;
}

// Whether some other action gives all of what `a` gives (but where it is: the regions)
bool Bot::GivenByAnother(const std::vector<Goap::Action>& actions, const Goap::Action& a)
{
    for (const Goap::Action& b : actions)
    {
        bool all = b.mName != a.mName && !a.mEffects.empty();
        for (const Goap::Fact& f : a.mEffects)
        {
            all = all && (f.mKey == Key::kRegion || std::find(b.mEffects.begin(), b.mEffects.end(), f) != b.mEffects.end());
        }
        if (all)
        {
            return true;
        }
    }
    return false;
}

// How many entries into a path with nothing changed are the end: AO saving them has had "what was given up is tried again" at the 3rd, so
// a 4th with it no different is all there is to try (the Rupture Farms return's paths 1 and 10: six entries, 150 frames each)
// The last six goals set out on are two by turns, each from its own cell, with the path's state the same throughout
bool Bot::GoalsPingPong(const std::vector<GoalStart>& starts)
{
    const std::size_t n = starts.size();
    if (n < 6)
    {
        return false;
    }
    const GoalStart& a = starts[n - 1];
    const GoalStart& b = starts[n - 2];
    if (a.mGoal == b.mGoal || a.mNode < 0 || b.mNode < 0)
    {
        return false;
    }
    for (std::size_t k = 1; k <= 6; k++)
    {
        const GoalStart& s = starts[n - k];
        const GoalStart& like = k % 2 == 1 ? a : b;
        if (s.mGoal != like.mGoal || s.mNode != like.mNode || s.mSeen != a.mSeen)
        {
            return false;
        }
    }
    return true;
}

// Of two goals that undo each other, the one to hold back: a Mudokon's, the other one before the one set out on now. None if
// neither is a Mudokon's.
std::string Bot::GoalToHold(const std::string& other, GoalId otherId, const std::string& current, GoalId currentId)
{
    if (otherId.Is(GoalKind::eSaveMud))
    {
        return other;
    }
    return currentId.Is(GoalKind::eSaveMud) ? current : std::string();
}

// A task "Use #6000 and through at once" failed with "no route from ...": the thing pulled ("#6000"), else nothing
std::string Bot::TimedPullMissed(const std::string& task, const std::string& why, FailWhy fail)
{
    return (fail == FailWhy::eNoRoute) ? TimedPullThing(task) : std::string();
}

std::string Bot::TimedPullThing(const std::string& task)
{
    const std::string head = "Use ";
    const std::string tail = " and through at once";
    if (task.rfind(head, 0) != 0 || task.size() <= head.size() + tail.size() || task.compare(task.size() - tail.size(), tail.size(), tail) != 0)
    {
        return std::string();
    }
    return task.substr(head.size(), task.size() - head.size() - tail.size());
}

// (AO, saving them: RuptureFarms' path 15, through the door of ring #6000 onto the ledge of 694 by the Slig asleep at 8757,793:
// the landing woke it, no grenade from the ledge got it, it turned him back from every hoist down, and stuck with no plan he was
// sent back to the path's start and went in again, 12 times over. A way back out is there in the graph (the bird portal under the
// claw), so the pocket ban (BanTheWayIn) never saw it as one way.)
bool Bot::RunInDeadEnd(bool ae, bool saves, s32 key, const std::pair<s32, s32>& runIn, StuckWhy why)
{
    return !ae && saves && why == StuckWhy::eNoPlan && runIn.first == key && runIn.second > 0;
}

bool Bot::TimedThroughDeadEnd(bool ae, bool saves, s32 key, const std::tuple<s32, std::string, s32>& through, s32 abeY, StuckWhy why, s32 leftAt, s32 now)
{
    // (seen out of there since: the Rupture Farms return's path 15, down through ring #6000's door to 8757,694, #14000 rescued under
    // it, up and out to 7758,312 and through the door of 4686 to the far end of the path; stuck there at 1564,797 some 13,000 frames
    // on, lower than the ledge of 694, the ring's door was taken for the dead end and #14000 could not be had again)
    const bool left = leftAt >= 0 && leftAt <= now;
    return !ae && saves && why == StuckWhy::eNoPlan && std::get<0>(through) == key && !std::get<1>(through).empty() && abeY >= std::get<2>(through) - 10 && !left;
}

s32 Bot::TimedThroughLeftAt(s32 key, const std::tuple<s32, std::string, s32>& through, s32 abeY, s32 now, s32 leftAt)
{
    if (std::get<0>(through) != key || std::get<1>(through).empty() || abeY >= std::get<2>(through) - 10)
    {
        return leftAt;
    }
    return leftAt < 0 || now < leftAt ? now : leftAt;
}

// An action that pulls that thing and goes through at once ("Use PullRing#6000 sw5 on and at once Cross fall ...")
bool Bot::TimedPullOf(const std::string& action, const std::string& thing)
{
    return !thing.empty() && action.rfind("Use ", 0) == 0 && action.find(" and at once ") != std::string::npos && action.find(thing + " ") != std::string::npos &&
           action.find(thing + " ") < action.find(" and at once ");
}

bool Bot::KeepsPathsBeenOverABlankSave(bool saves, bool hasMemory)
{
    return saves && !hasMemory;
}

bool Bot::MovingBombsFirstFor(bool ae, const std::string& goal, GoalId id)
{
    return !ae && (id.Is(GoalKind::eSetSwitch) || id.Is(GoalKind::eSaveMud));
}

bool Bot::ReentryForgivesMineBlocks(bool ae, bool saves, s32 times)
{
    return !ae && saves && times >= 3;
}

s32 Bot::PathEntryLimit(bool ae, bool saves)
{
    return !ae && saves ? 4 : 6;
}

// AO, saving them: a Slig that another goal's plan needs as it is (taken over for a lever or a kennel) is not killed by this goal's plan: the
// plan again with the actions that kill it left out, or none. The Rupture Farms return's path 10: "Set switch 13" threw a grenade at
// Slig#5004, which the rescue of #5002 and #5019 needs taken over for the kennel's floor; the kennel stayed shut for good.
Goap::Plan Bot::PlanSparingWantedSligs(const Goap::State& start, const std::vector<Goap::Fact>& facts, const std::vector<Goap::Action>& actions, const Goap::Plan& plan,
                                       const std::vector<std::vector<Goap::Fact>>& others, const std::set<u32>& sligKeys, std::string* spared)
{
    std::vector<Goap::Fact> kills;
    for (const s32 k : plan.mFound ? plan.mSteps : std::vector<s32>{})
    {
        for (const Goap::Fact& f : actions[static_cast<std::size_t>(k)].mEffects)
        {
            if (f.mValue == 2 && sligKeys.count(f.mKey) != 0 && !start.Has(f) && std::find(kills.begin(), kills.end(), f) == kills.end())
            {
                kills.push_back(f);
            }
        }
    }
    if (kills.empty())
    {
        return plan;
    }
    const Goap::State after = Goap::Planner::Apply(start, plan, actions);
    std::vector<Goap::Fact> wanted;
    std::vector<Goap::Fact> wantedFor;
    bool ordered = false;
    // (the actions with those that kill what the plan kills left out, a take-over's burst aside: it is what the other goal wants)
    const auto withoutKills = [&actions](const std::vector<Goap::Fact>& gone)
    {
        std::vector<Goap::Action> blocked = actions;
        for (Goap::Action& a : blocked)
        {
            if (a.mName.find("ake over") != std::string::npos || a.mName.find("ake it over") != std::string::npos)
            {
                continue;
            }
            for (const Goap::Fact& f : a.mEffects)
            {
                if (std::find(gone.begin(), gone.end(), f) != gone.end())
                {
                    a.mPre.push_back({Key::kRegion, -1});
                    break;
                }
            }
        }
        return blocked;
    };
    for (const std::vector<Goap::Fact>& other : others)
    {
        if (other == facts || after.HasAll(other))
        {
            continue;
        }
        if (Goap::Planner::Find(start, other, actions).mFound && !Goap::Planner::Find(after, other, actions).mFound)
        {
            // (a kill is blamed only when it is the cause: the other goal has its plan back with the plan's kills put back. If it has none
            // either way something else of the plan took it, the way back along a floor it is one way along, say: the two are ordered, the
            // goal's plan kept and the other goal's after it. The Rupture Farms return's path 16: #1003's plan west takes Slig#3005 over,
            // which only that plan can do, and "not without killing a Slig another goal needs" refused it, and all three of the path's goals.)
            Goap::State restored = after;
            for (const Goap::Fact& k : kills)
            {
                restored.Set(k.mKey, start.Get(k.mKey));
            }
            const bool cause = restored.HasAll(other) || Goap::Planner::Find(restored, other, actions).mFound;
            if (cause)
            {
                wanted = kills;
                wantedFor = other;
                break;
            }
            ordered = true;
        }
    }
    if (wanted.empty())
    {
        if (ordered && spared)
        {
            *spared = "its plan kills a Slig and leaves another goal no plan, which giving the kill back would not give: ordered, not refused";
        }
        return plan;
    }
    const std::vector<Goap::Action> blocked = withoutKills(wanted);
    Goap::Plan again = Goap::Planner::Find(start, facts, blocked);
    // (nor by a take-over that ends with it dead and gives nothing of what the other goal wants, when the plan without the other kills
    // is one of those: the take-over that does give it stays. The Rupture Farms return's path 10: Slig#5004 lured off its screen, the
    // rescue of #5002 went by "Take over Slig#5004 and burst it", and Lever#5001 of 12, past the kennel, which only that Slig pulls,
    // was never pulled: "no way to set switch 12 for the door of another path", r9a10.)
    if (again.mFound && !Goap::Planner::Find(Goap::Planner::Apply(start, again, blocked), wantedFor, blocked).mFound &&
        !Goap::Planner::Apply(start, again, blocked).HasAll(wantedFor))
    {
        // (and the actions had only for this, Key::kSparing, with that need taken away: AO's take-over that pulls the lever
        // the other goal wants as well as this one's. The Rupture Farms return's path 8: Slig#4003 pulled Lever#2007 (85) for
        // Mudokon#2006's rescue, and Lever#3003 (46, path 14's door), which only it gets to, was out of reach for good, b91.)
        std::vector<Goap::Action> useful = blocked;
        for (Goap::Action& a : useful)
        {
            a.mPre.erase(std::remove(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kSparing, 1}), a.mPre.end());
        }
        for (Goap::Action& a : useful)
        {
            bool killsIt = false;
            bool gives = false;
            for (const Goap::Fact& f : a.mEffects)
            {
                killsIt = killsIt || std::find(wanted.begin(), wanted.end(), f) != wanted.end();
                gives = gives || std::find(wantedFor.begin(), wantedFor.end(), f) != wantedFor.end();
            }
            if (killsIt && !gives && (a.mPre.empty() || !(a.mPre.back() == Goap::Fact{Key::kRegion, -1})))
            {
                a.mPre.push_back({Key::kRegion, -1});
            }
        }
        const Goap::Plan both = Goap::Planner::Find(start, facts, useful);
        if (both.mFound)
        {
            again = both;
        }
    }
    if (spared)
    {
        std::string which;
        for (const Goap::Fact& f : wanted)
        {
            which += " " + std::to_string(f.mKey);
        }
        which += " for";
        for (const Goap::Fact& f : wantedFor)
        {
            which += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
        }
        *spared = (again.mFound ? "planned again without killing a Slig another goal needs as it is (" : "not without killing a Slig another goal needs as it is (") + which + ")";
    }
    return again;
}

bool Bot::KeptWayOutStale(bool ae, bool saves, bool leftSaves, u32 madeAt, u32 backTo)
{
    return !ae && saves && leftSaves && madeAt > backTo;
}

bool Bot::SaveGoalSkipped(const Entity& e) const
{
    const bool givenUp = mGoalsGivenUp.count({mAbe.mLevel * 1000 + mAbe.mPath, "Save Mudokon#" + std::to_string(e.mId)}) != 0 ||
                         mGoalsHeld.count({mAbe.mLevel * 1000 + mAbe.mPath, "Save Mudokon#" + std::to_string(e.mId)}) != 0;
    if (!SavesMudokons())
    {
        return false;
    }
    if (!mIsAe)
    {
        return givenUp;
    }
    return e.mRingGiver || mWorld.CantCure(e) || givenUp || mSecretsGivenUp.count({mAbe.mLevel * 1000 + mAbe.mPath, e.mId}) != 0;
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

// (diag: from s, ignoring what actions undo, the actions that would take him somewhere he can't otherwise be, and what they lack)
std::string Bot::FrontierDiag(const Goap::State& s, const std::vector<Goap::Action>& actions)
{
    std::set<std::pair<u32, s32>> got;
    for (const Goap::Fact& f : s.Facts())
    {
        got.insert({f.mKey, f.mValue});
    }
    const auto has = [&got, &s](const Goap::Fact& f)
    {
        return got.count({f.mKey, f.mValue}) != 0 || (f.mValue == 0 && s.Get(f.mKey) == 0);
    };
    for (bool more = true; more;)
    {
        more = false;
        for (const Goap::Action& a : actions)
        {
            bool can = true;
            for (const Goap::Fact& f : a.mPre)
            {
                can = can && has(f);
            }
            for (const Goap::Fact& f : a.mEffects)
            {
                if (can && !has(f))
                {
                    got.insert({f.mKey, f.mValue});
                    more = true;
                }
            }
        }
    }
    std::string front;
    s32 listed = 0;
    for (const Goap::Action& a : actions)
    {
        bool there = true;
        std::string lack;
        for (const Goap::Fact& f : a.mPre)
        {
            there = there && (f.mKey != 1 || has(f));
            lack += has(f) ? "" : " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
        }
        bool into = false;
        for (const Goap::Fact& e : a.mEffects)
        {
            into = into || (e.mKey == 1 && !has(e));
        }
        if (there && into && listed++ < 16)
        {
            front += " [" + a.mName + " lacks" + lack + "]";
            // (and what gives each of those, and what that lacks)
            for (const Goap::Fact& f : a.mPre)
            {
                s32 givers = 0;
                for (const Goap::Action& g : actions)
                {
                    if (has(f) || std::find(g.mEffects.begin(), g.mEffects.end(), f) == g.mEffects.end() || givers++ >= 6)
                    {
                        continue;
                    }
                    front += " {" + std::to_string(f.mKey) + " by " + g.mName + " lacks";
                    for (const Goap::Fact& p : g.mPre)
                    {
                        front += has(p) ? "" : " " + std::to_string(p.mKey) + "=" + std::to_string(p.mValue);
                    }
                    front += "}";
                }
                if (!has(f) && givers == 0)
                {
                    front += " {" + std::to_string(f.mKey) + " by nothing}";
                }
            }
        }
    }
    return front;
}

// (diag, saving them, AE's Barracks and AO: what its rescue actions need, and how that stands now, once a path)
void Bot::CantBeHadDiag(const std::string& goal, GoalId goalId, const std::vector<Goap::Action>& actions, const Domain& domain)
{
    if (!SavesMudokons() || (mIsAe && !mWorld.mBarracks) || !goalId.Is(GoalKind::eSaveMud) ||
        !mCantBeHadSaid.insert({mAbe.mLevel * 1000 + mAbe.mPath, goal + " from " + std::to_string(domain.mStart.Get(1))}).second)
    {
        return;
    }
    // What can be had at all from here, ignoring what actions undo (rocks not counted): to say which of a rescue's needs
    // nothing gets, and what the actions that would give them lack
    std::set<std::pair<u32, s32>> got;
    for (const Goap::Fact& f : domain.mStart.Facts())
    {
        got.insert({f.mKey, f.mValue});
    }
    const auto has = [&got, &domain](const Goap::Fact& f)
    {
        return got.count({f.mKey, f.mValue}) != 0 || (f.mValue == 0 && domain.mStart.Get(f.mKey) == 0);
    };
    for (bool more = true; more;)
    {
        more = false;
        for (const Goap::Action& a : actions)
        {
            bool can = true;
            for (const Goap::Fact& f : a.mPre)
            {
                can = can && has(f);
            }
            for (const Goap::Fact& f : a.mEffects)
            {
                if (can && !has(f))
                {
                    got.insert({f.mKey, f.mValue});
                    more = true;
                }
            }
        }
    }
    const auto lacks = [&has, &actions](const Goap::Fact& need)
    {
        std::string d;
        s32 givers = 0;
        s32 listed = 0;
        // (those he can be where they start first: what else they lack is the cause)
        for (s32 pass = 0; pass < 2; pass++)
        {
            for (const Goap::Action& a : actions)
            {
                bool gives = false;
                bool there = true;
                for (const Goap::Fact& e : a.mEffects)
                {
                    gives = gives || e == need;
                }
                for (const Goap::Fact& f : a.mPre)
                {
                    there = there && (f.mKey != 1 || has(f));
                }
                if (!gives || there != (pass == 0))
                {
                    continue;
                }
                givers += pass == 0 ? 1 : 0;
                if (listed++ >= 8)
                {
                    continue;
                }
                d += " [" + a.mName + " lacks";
                for (const Goap::Fact& f : a.mPre)
                {
                    d += has(f) ? "" : " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
                }
                d += "]";
            }
        }
        return " " + std::to_string(need.mKey) + "=" + std::to_string(need.mValue) + " (" + std::to_string(givers) + " from where he can be)" + d;
    };
    const std::string id = goal.substr(5);
    s32 had = 0;
    for (const Goap::Action& a : actions)
    {
        if (a.mName.rfind("Rescue " + id + " ", 0) != 0)
        {
            continue;
        }
        had++;
        std::string d = "(diag) " + a.mName + " needs";
        std::string why;
        for (const Goap::Fact& f : a.mPre)
        {
            d += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue) + "(now " + std::to_string(domain.mStart.Get(f.mKey)) + ")";
            why += has(f) ? "" : ";" + lacks(f);
        }
        Log(d + (why.empty() ? "" : " | unreachable:" + why));
    }
    // (the frontier: what he can be where it starts, and into a place he can't otherwise be, lacks)
    if (had != 0)
    {
        std::string front;
        s32 listed = 0;
        for (const Goap::Action& a : actions)
        {
            bool there = true;
            std::string lack;
            for (const Goap::Fact& f : a.mPre)
            {
                there = there && (f.mKey != 1 || has(f));
                lack += has(f) ? "" : " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
            }
            bool into = false;
            for (const Goap::Fact& e : a.mEffects)
            {
                into = into || (e.mKey == 1 && !has(e));
            }
            if (there && into && listed++ < 16)
            {
                front += " [" + a.mName + " lacks" + lack + "]";
            }
        }
        Log("(diag) frontier for " + id + ":" + front);
    }
    if (had == 0)
    {
        Log("(diag) no usable action rescues " + id + " (of " + std::to_string(domain.mActions.size()) + " in the domain)");
    }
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
bool Bot::AoSlogStandsOff(bool ae, const SlogAt& slog, s32 abeX, bool otherScreen)
{
    if (ae || !slog.mChasing || !otherScreen || std::abs(slog.mX - abeX) < 500)
    {
        return false;
    }
    // (Slog.cpp's motions it stands in: idle, head up and down, scratch, growl, the barks)
    switch (slog.mMotion)
    {
        case 0:
        case 6:
        case 13:
        case 14:
        case 15:
        case 17:
        case 23:
        case 24:
            return true;
        default:
            return false;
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

bool Bot::UndoFloorRule(StuckWhy why)
{
    const s32 key = mAbe.mLevel * 1000 + mAbe.mPath;
    if (!mFloorRule.mSet || mFloorRule.mKey != key || why != StuckWhy::eNoPlan || mIsAe || !SavesMudokons())
    {
        return false;
    }
    std::size_t floor = mCheckpoints.size();
    for (std::size_t i = 0; i < mCheckpoints.size(); i++)
    {
        if (mCheckpoints[i].mCheckpoint.mFrame == mFloorRule.mFrame && mCheckpoints[i].mPathKey == key)
        {
            floor = i;
        }
    }
    mFloorRule.mSet = false;
    if (floor == mCheckpoints.size() || floor == 0)
    {
        return false;
    }
    mRuledOut.erase({key, mFloorRule.mAction});
    mFailedActions.erase(mFloorRule.mAction);
    mActionDeaths.erase(mFloorRule.mAction);
    mFloorUndone[key]++;
    mCheckpoints.resize(floor);
    mCheckpoints.back().mAttempts = 0;
    Log("no way out with " + mFloorRule.mAction + " ruled out from the save after the rescue: taken back, and back to f=" + std::to_string(mCheckpoints.back().mCheckpoint.mFrame) + ", the one before it (" +
        std::to_string(mFloorUndone[key]) + " of " + std::to_string(kFloorUndoneMax) + ")");
    return true;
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

// How far along a flying Slig's track (its track lines, end to end in the order they are in the path) the place
// nearest to (x, y) is, and how long the track is. False with no track.
static bool TrackAt(const NavInput& in, s32 x, s32 y, s32& along, s32& total, s32* off = nullptr)
{
    static const s32 kTrackLine = 8;
    total = 0;
    s64 best = -1;
    for (const NavLine& line : in.mLines)
    {
        if (line.mType != kTrackLine)
        {
            continue;
        }
        const s32 lx = line.mX2 - line.mX1;
        const s32 ly = line.mY2 - line.mY1;
        const s32 len = std::max(1, std::abs(lx) + std::abs(ly));
        const s64 sq = static_cast<s64>(lx) * lx + static_cast<s64>(ly) * ly;
        s64 t1000 = sq == 0 ? 0 : (static_cast<s64>(x - line.mX1) * lx + static_cast<s64>(y - line.mY1) * ly) * 1000 / sq;
        t1000 = std::max<s64>(0, std::min<s64>(1000, t1000));
        const s64 px = line.mX1 + lx * t1000 / 1000;
        const s64 py = line.mY1 + ly * t1000 / 1000;
        const s64 d = (px - x) * (px - x) + (py - y) * (py - y);
        if (best < 0 || d < best)
        {
            best = d;
            along = total + static_cast<s32>(len * t1000 / 1000);
        }
        total += len;
    }
    if (off && best >= 0)
    {
        // (how far from the track the place is, as the larger of across and up)
        s32 far = 0;
        while (static_cast<s64>(far) * far < best)
        {
            far += 25;
        }
        *off = far;
    }
    return best >= 0;
}

bool Bot::ShadowNear(s32 node, s32 maxEdges, std::vector<s32>* way, s32* cost) const
{
    const NavGraph& nav = mKnow->mNav;
    const NavGraph* graph = &nav;
    const auto shadow = [graph](s32 n)
    {
        return graph->Nodes()[n].mHidden;
    };
    std::vector<s32> path;
    s32 total = 0;
    bool near = node >= 0 && nav.FindPath(node, shadow, EdgeCostFn(), path, &total) && static_cast<s32>(path.size()) <= maxEdges;
    for (s32 edge : path)
    {
        const EdgeKind kind = nav.Edges()[edge].mKind;
        near = near && (kind == EdgeKind::eWalk || kind == EdgeKind::eHoistDown || kind == EdgeKind::eHoistUp || kind == EdgeKind::eFall);
    }
    if (near && way)
    {
        *way = path;
    }
    if (near && cost)
    {
        *cost = total;
    }
    return near;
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

bool Bot::FlierThreat() const
{
    const NavGraph& nav = mKnow->mNav;
    const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
    const s32 abeNode = AbeNode();
    for (const FlierAt& flier : mWorld.mFliers)
    {
        if (flier.mHalf != mAbe.mHalfScale)
        {
            continue;
        }
        if (Domain::FlierFar(nav.Input(), flier, mAbe.mX, mAbe.mY, !mPlanNodes.empty() && mPlanNodes[0] >= 0 ? &nav.Nodes()[mPlanNodes[0]] : nullptr))
        {
            continue;
        }
        // Not one he only runs by: the next thing to do is on a screen its track does not come onto, and all of
        // the way there that is on its screens is run along a floor (after no more than a hoist up onto it).
        // Seen, it is some 30 frames to its first grenade, which comes down 17 later where he was, 90 behind him
        // by then. The Barracks' path 14: from the shaft at 1437 west along the long floor, under the one of
        // 1186 to 1551 (run with nothing kept off: no grenade thrown).
        if (abeNode >= 0 && !mPlanNodes.empty() && mPlanNodes[0] >= 0)
        {
            s32 x1 = 0;
            s32 y1 = 0;
            s32 x2 = 0;
            s32 y2 = 0;
            std::vector<NavLine> lines;
            std::set<s32> cams;
            if (Domain::FlierTrack(nav.Input(), flier.mX, flier.mY - 15, x1, y1, x2, y2, nullptr, &lines, 3))
            {
                for (const NavLine& line : lines)
                {
                    cams.insert(nav.CameraOf(line.mX1, line.mY1));
                    cams.insert(nav.CameraOf(line.mX2, line.mY2));
                }
                // (a screen its track only just comes onto, 60 of it or less, is none of its: Domain has the
                // same for a lever there)
                const s32 camW = nav.Input().mCamW;
                for (auto it = cams.begin(); it != cams.end();)
                {
                    const s32 lo = (*it % 256) * camW;
                    it = std::min(x2, lo + camW - 1) - std::max(x1, lo) <= 60 ? cams.erase(it) : std::next(it);
                }
            }
            const NavNode& thing = nav.Nodes()[mPlanNodes[0]];
            std::vector<s32> route;
            // (nor one whose track comes onto no screen he is on or goes over on his way: it sees what is on its
            // screen. Bonewerkz' path 2: hidden eighteen thousand frames at 1687,440 from the one that flies the
            // mines' floor at 3400,1190.)
            if (!cams.empty() && cams.count(cam) == 0 && nav.FindPath(abeNode, mPlanNodes[0], EdgeCostFn(), route))
            {
                bool touches = false;
                for (const s32 edge : route)
                {
                    const NavNode& to = nav.Nodes()[nav.Edges()[edge].mTo];
                    touches = touches || cams.count(nav.CameraOf(to.mX, to.mY - 5)) != 0;
                }
                if (!touches)
                {
                    continue;
                }
                route.clear();
            }
            if (!cams.empty() && cams.count(nav.CameraOf(thing.mX, thing.mY - 5)) == 0 && nav.FindPath(abeNode, mPlanNodes[0], EdgeCostFn(), route))
            {
                bool runs = true;
                bool begun = false;
                for (s32 edge : route)
                {
                    const NavEdge& e = nav.Edges()[edge];
                    const NavNode& to = nav.Nodes()[e.mTo];
                    if (cams.count(nav.CameraOf(to.mX, to.mY - 5)) == 0)
                    {
                        continue;
                    }
                    runs = runs && (e.mKind == EdgeKind::eWalk || (e.mKind == EdgeKind::eHoistUp && !begun));
                    begun = true;
                }
                if (runs)
                {
                    continue;
                }
            }
        }
        // On his screen it sees him as soon as it faces him
        if (nav.CameraOf(flier.mX, flier.mY) == cam)
        {
            mFlierWhy = "it is on his screen";
            mFlierWayOn = false;
            return true;
        }
        s32 total = 0;
        s32 at = 0;
        s32 abeAt = 0;
        if (abeNode < 0 || !TrackAt(nav.Input(), flier.mX, flier.mY, at, total) || !TrackAt(nav.Input(), mAbe.mX, mAbe.mY - 40, abeAt, total))
        {
            continue;
        }
        // The frames until it can be at a place on its track: straight there if it is coming, by way of the
        // end it is making for if not.
        const s32 dir = mFlierDir;
        const auto arrives = [at, total, dir](s32 place)
        {
            // (measured: 624 pixels of track in 100 frames at its fastest, 30 to 60 frames at an end)
            const s32 gap = std::abs(place - at);
            const bool coming = dir == 0 || (place - at) * dir > 0;
            return coming ? gap / 6 : ((dir > 0 ? total - at : at) * 2 + gap) / 6 + 30;
        };
        const auto along = [&nav, &total](s32 node)
        {
            s32 place = 0;
            TrackAt(nav.Input(), nav.Nodes()[node].mX, nav.Nodes()[node].mY - 40, place, total);
            return place;
        };
        // What he is out in the open for next: from here (or the zone he is at) to the next invisible zone on
        // his way, or to the thing to do and from it to a zone, or, with none after it, on to the thing after
        // that. It mustn't be anywhere on that stretch before he is through with it.
        s32 frames = 250;
        s32 endAt = abeAt;
        if (!mPlanNodes.empty() && mPlanNodes[0] >= 0)
        {
            std::vector<s32> home;
            const s32 homeLine = ShadowNear(abeNode, 16, &home, nullptr) ? (home.empty() ? nav.Nodes()[abeNode].mLine : nav.Nodes()[nav.Edges()[home.back()].mTo].mLine) : -1;
            std::vector<s32> route;
            if (nav.FindPath(abeNode, mPlanNodes[0], EdgeCostFn(), route))
            {
                bool found = false;
                s32 gone = 0;
                for (std::size_t i = 0; i < route.size() && !found; i++)
                {
                    const NavEdge& e = nav.Edges()[route[i]];
                    // Out of reach of its track from here on (the run to the way out): that far is all
                    s32 place = 0;
                    s32 off = 0;
                    TrackAt(nav.Input(), nav.Nodes()[e.mTo].mX, nav.Nodes()[e.mTo].mY - 40, place, total, &off);
                    if (off > 300)
                    {
                        frames = gone;
                        found = true;
                        break;
                    }
                    endAt = place;
                    gone += e.mCost;
                    std::vector<s32> way;
                    s32 wayCost = 0;
                    if (ShadowNear(e.mTo, 16, &way, &wayCost))
                    {
                        const s32 line = way.empty() ? nav.Nodes()[e.mTo].mLine : nav.Nodes()[nav.Edges()[way.back()].mTo].mLine;
                        if (line != homeLine)
                        {
                            frames = gone + wayCost;
                            endAt = along(e.mTo);
                            found = true;
                        }
                    }
                }
                if (!found)
                {
                    // (60: the thing itself. The frames the way takes, not what the path search paid for it: by a
                    // bird portal is 3000 a cell, and the Barracks' path 14 waited out a flier for ever on the
                    // 15343 frames that came to on the floor of 1500.)
                    frames = gone + 60;
                    endAt = along(mPlanNodes[0]);
                    // Then either back to a zone, or on to the next thing for as long as that is within
                    // reach of its track: whichever it leaves time for
                    s32 backCost = 0;
                    // (AE, saving them, the Barracks: the frames the way back takes, not what the path search paid for it, as
                    // for the way there: path 14's Lever#4002 at 2511, "15162 back" to the zone of 1662,1500, never clear,
                    // nec/smg30)
                    std::vector<s32> backWay;
                    const bool backNear = ShadowNear(mPlanNodes[0], 40, &backWay, &backCost);
                    if (backNear && mIsAe && SavesMudokons() && mWorld.mBarracks)
                    {
                        backCost = 0;
                        for (s32 edge : backWay)
                        {
                            backCost += nav.Edges()[edge].mCost;
                        }
                    }
                    const bool back = backNear && arrives(endAt) >= frames + backCost + 60;
                    bool onward = false;
                    std::vector<s32> on;
                    std::string onWhy;
                    // (as the map is, whatever is shut now: the thing to do may be what opens the way on)
                    const NavGraph::EdgeCost plain = [](const NavEdge& e) -> s32
                    {
                        return e.mCost;
                    };
                    if (!back && mPlanNodes.size() > 1 && mPlanNodes[1] >= 0 && nav.FindPath(mPlanNodes[0], mPlanNodes[1], plain, on))
                    {
                        s32 onCost = 0;
                        s32 onAt = endAt;
                        // (AE, saving them: only as far as the first invisible zone on the way on, not off the thing's
                        // floor, as for the way to it. The Mines' path 6: WorkWheel#6006 at 1812,880 with the way on
                        // to WorkWheel#2006 at 1062,360 all along the flier's track, 40 cells: it never left that much
                        // time, and he hid at 1287,880 for 280,000 frames.)
                        const bool toZone = mIsAe && SavesMudokons();
                        const s32 thingLine = nav.Nodes()[mPlanNodes[0]].mLine;
                        for (s32 edge : on)
                        {
                            const NavNode& n = nav.Nodes()[nav.Edges()[edge].mTo];
                            s32 place = 0;
                            s32 off = 0;
                            TrackAt(nav.Input(), n.mX, n.mY - 40, place, total, &off);
                            if (off > 300)
                            {
                                break;
                            }
                            onCost += nav.Edges()[edge].mCost;
                            onAt = place;
                            std::vector<s32> zoneWay;
                            s32 zoneCost = 0;
                            if (toZone && ShadowNear(nav.Edges()[edge].mTo, 16, &zoneWay, &zoneCost) &&
                                (zoneWay.empty() ? n.mLine : nav.Nodes()[nav.Edges()[zoneWay.back()].mTo].mLine) != thingLine)
                            {
                                onCost += zoneCost;
                                break;
                            }
                        }
                        onward = arrives(endAt) >= frames + 60 && arrives(onAt) >= frames + onCost + 60 && (at - abeAt) * (at - onAt) >= 0;
                        onWhy = " (" + std::to_string(onCost) + " frames of it to " + std::to_string(onAt) + ", there in " + std::to_string(arrives(onAt)) + ")";
                    }
                    // (AE, saving them: hidden for a long while with only the way on after it never clear (FlierLoose),
                    // the thing itself is done whenever it is clear, and the way on is minded step by step after it)
                    const bool loose = !back && !onward && mIsAe && SavesMudokons() && mFlierLooseNode == mPlanNodes[0];
                    if (loose && arrives(endAt) >= frames + 60 && (at - abeAt) * (at - endAt) >= 0)
                    {
                        onward = true;
                    }
                    if (!back && !onward)
                    {
                        mFlierWhy = "at " + std::to_string(at) + " going " + std::to_string(dir) + ", he at " + std::to_string(abeAt) + ": the next thing at " + std::to_string(endAt) + " takes " + std::to_string(frames) + " frames and " + std::to_string(backCost) + " back, it is there in " + std::to_string(arrives(endAt)) + (on.empty() ? ", no way on" : ", way on of " + std::to_string(on.size()) + (mIsAe && SavesMudokons() ? onWhy : std::string())) + (loose ? ", the thing alone not clear either" : "");
                        mFlierWayOn = !on.empty();
                        return true;
                    }
                }
            }
        }
        // (where he sets out from he has left at once: only where he ends up counts, which it gets to later
        // than where he is if it comes from behind him)
        // On the stretch already (within a few cells of it), it meets him on it
        if (arrives(endAt) < frames + 60 || (at >= std::min(abeAt, endAt) - 75 && at <= std::max(abeAt, endAt) + 75))
        {
            mFlierWhy = "at " + std::to_string(at) + " going " + std::to_string(dir) + ", he at " + std::to_string(abeAt) + ": the stretch to " + std::to_string(endAt) + " takes " + std::to_string(frames) + " frames, it is there in " + std::to_string(arrives(endAt));
            mFlierWayOn = false;
            return true;
        }
    }
    return false;
}

// AO: a floor a Slig that is awake walks, near the cell: up onto it from a Slog, it shoots him, and off it again he is back
// down with the Slog. By what is seen and by the map (it is a screen or two off when he sets off, and seen only as he comes
// onto it; 150 past the ends of its beat). The Stock Yards' way back, path 3: the Slig of 2588 on the ledge of 2513..2663,697
// over the tunnel, which is the way on: "roll through the tunnel below the Slig". (Its beat ends at 3425: the ledge of 3587
// past the gap, up out of the Slog's reach, is gone on from at once: "Run to the right before the Slig arrives".)
static bool AoSligFloor(const NavGraph& nav, const World& world, const NavNode& node)
{
    if (nav.Input().mIsAe)
    {
        return false;
    }
    for (const SligAt& slig : world.mSligs)
    {
        if (!slig.mAsleep && !slig.mPossessed && std::abs(slig.mY - node.mY) <= 30 && std::abs(slig.mX - node.mX) < 400)
        {
            return true;
        }
    }
    for (const Entity& slig : world.mEntities)
    {
        const s32 lo = slig.mBeatMax > slig.mBeatMin ? slig.mBeatMin : slig.CentreX();
        const s32 hi = slig.mBeatMax > slig.mBeatMin ? slig.mBeatMax : slig.CentreX();
        if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mState != 1 && slig.mSwitch <= 1 && slig.mHalf == node.mHalf && std::abs(slig.mY2 - node.mY) <= 30 && node.mX >= lo - 150 &&
            node.mX <= hi + 150)
        {
            return true;
        }
    }
    return false;
}

bool Bot::SlogRefuge(const SlogAt& slog, s32 from, s32& refuge, bool& left, bool& inTime, s32& fromX, s32* lastEdge) const
{
    const NavGraph& nav = mKnow->mNav;
    const NavNode& at = nav.Nodes()[from];
    const s32 side = slog.mX >= at.mX ? 1 : -1;
    const s32 floorY = at.mY;
    const NavGraph::EdgeCost all = EdgeCostFn(true);
    const NavGraph* graph = &nav;
    const World* worldNow = &mWorld;
    const s32 startX = at.mX;
    const NavGraph::EdgeCost awayOnly = [this, &all, graph, side, floorY, worldNow, startX](const NavEdge& e) -> s32
    {
        const NavNode& a = graph->Nodes()[e.mFrom];
        const NavNode& b = graph->Nodes()[e.mTo];
        // (AO: nor by way of a floor a Slig that is awake walks, AoSligFloor: the run up onto the ledge of 2513 was the way
        // to the refuge past the tunnel at 3637)
        if (AoSligFloor(*graph, *worldNow, b))
        {
            return -1;
        }
        // (not towards it along its floor, and only by what is quick)
        if (std::abs(b.mY - floorY) <= 45 && (b.mX - a.mX) * side > 0)
        {
            return -1;
        }
        // (a running jump that catches the ledge over a hoist, away from it: no stop under the hoist, which is what
        // the Slog catches him in. Bonewerkz' first annex: "Two screens later, jump and pull up to the ledge".)
        if (e.mKind == EdgeKind::eRunJump && e.mFeature >= 0 && graph->Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist)
        {
            if ((b.mX - a.mX) * side > 0)
            {
                return -1;
            }
            // (up onto a ledge a drill comes by on, where the drill is away while he gets there and pulls himself
            // up, as far as it is known: he does not stand there, the way goes on along the ledge. Bonewerkz' first
            // boiler, with three Slogs after him: "jump up to the ledge at the right of the next screen and run
            // ahead of the drill". The only other way off their floor is past a drill that comes down on it.)
            const Entity* drill = b.mSweep >= 0 ? GoToTask::SweepOver(*graph, *worldNow, e.mTo) : nullptr;
            if (drill)
            {
                const SweepAt* sweep = worldNow->SweepOf(drill->mId);
                const s32 reach = std::abs(e.mX - startX) * 10 / 62 + 14;
                return sweep && sweep->Hits(reach, reach + 50, b.mX - 20, b.mY - 60, b.mX + 20, b.mY) ? -1 : 20;
            }
            // (not by what the pilot's costs say of it otherwise: those are for ways taken with time in hand, and
            // one of them is that no jump goes where a drill may go by, running or not. Only one he was stopped
            // on is kept off.)
            return Banned(static_cast<s32>(&e - graph->Edges().data())) ? -1 : 20;
        }
        // (a floor that is the Slogs' while they are after him is no bar to the run from them: it is where he
        // runs. Bonewerkz' Executive Office: three let out behind him, and four screens of floor to the first
        // way up.)
        if ((e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll) && all(e) < 0)
        {
            s32 sw = 0;
            s32 value = 0;
            if (graph->Condition(e, &sw, &value))
            {
                for (const World::SlogFloor& floor : worldNow->mSlogFloors)
                {
                    if (floor.mSwitch == sw)
                    {
                        return e.mCost;
                    }
                }
            }
        }
        return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll || e.mKind == EdgeKind::eWell || e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eTeleport || e.mKind == EdgeKind::eFall ? all(e) : -1;
    };
    std::vector<s32> way;
    // (a floor with Slogs up on it is no way off: nor is one at this height that a pit is not between. Over a pit
    // it does not come: it falls in. The brewery's fourth Zulag: "pull the lever to release the Sloggies, then
    // roll back left and jump across the gap", and the pit under that gap has two Slogs awake in it: he went
    // down to them.)
    const s32 fromX0 = at.mX;
    const bool half = at.mHalf;
    // (in AO the other side of a well on its floor, back on it: one after him loses him while he is in it and goes idle
    // where it was. Measured in Scrabania's path 9, "the Slog is hot on your heels so jump into the well and pop back out
    // on the right of him": into the well at 3412 with it 100 off, it leapt on past and stood at 3423, he out at 3462.)
    // (gone to its near side, away from it, and into it there: SlogFleeTask::SetWell. One that throws him out on the
    // far side, towards it, past where it is by then.)
    std::map<s32, s32> wellIns;
    for (std::size_t k = 0; !nav.Input().mIsAe && k < nav.Edges().size(); k++)
    {
        const NavEdge& w = nav.Edges()[k];
        const NavNode& in = nav.Nodes()[w.mFrom];
        if (w.mKind == EdgeKind::eWell && std::abs(in.mY - floorY) <= 45 && in.mHalf == half && std::abs(nav.Nodes()[w.mTo].mY - floorY) <= 45 &&
            (nav.Nodes()[w.mTo].mX - in.mX) * side > 0 && (in.mX - at.mX) * side < 0)
        {
            wellIns.insert({w.mFrom, static_cast<s32>(k)});
        }
    }
    if (!nav.FindPath(from, [graph, floorY, worldNow, fromX0, half, &wellIns](s32 n)
                      {
                          const NavNode& node = graph->Nodes()[n];
                          if (node.mHalf != half)
                          {
                              return false;
                          }
                          if (std::abs(node.mY - floorY) <= 45)
                          {
                              if (!graph->Input().mIsAe)
                              {
                                  return wellIns.count(n) != 0;
                              }
                              const s32 cell = NavGraph::GridStep(half);
                              s32 missing = 0;
                              for (s32 x = std::min(node.mX, fromX0) + cell; x < std::max(node.mX, fromX0); x += cell)
                              {
                                  missing += graph->NodeAt(x, floorY, half, 45) < 0 ? 1 : 0;
                              }
                              return missing >= 3;
                          }
                          for (const SlogAt& other : worldNow->mSlogs)
                          {
                              if (graph->Input().mIsAe && !other.mAsleep && std::abs(other.mY - node.mY) <= 30 && std::abs(other.mX - node.mX) < 600)
                              {
                                  return false;
                              }
                          }
                          // (AO: nor up onto the floor of a Slig that is awake there: AoSligFloor)
                          if (AoSligFloor(*graph, *worldNow, node))
                          {
                              return false;
                          }
                          return true;
                      }, awayOnly, way) || way.empty())
    {
        return false;
    }
    const NavEdge& last = nav.Edges()[way.back()];
    refuge = last.mTo;
    fromX = nav.Nodes()[last.mFrom].mX;
    if (lastEdge)
    {
        *lastEdge = way.back();
    }
    // (a way with a roll in it is the pilot's from the start: where the run ends is at the first of those)
    for (s32 edge : way)
    {
        if (nav.Edges()[edge].mKind == EdgeKind::eRoll)
        {
            fromX = at.mX;
            break;
        }
    }
    const s32 dist = std::abs(nav.Nodes()[last.mFrom].mX - at.mX);
    left = dist > 0 ? nav.Nodes()[last.mFrom].mX < at.mX : side > 0;
    // He runs 6.2 pixels a frame, and is 14 frames getting off the ground at a hoist, 12 on a teleporter's plate.
    // The Slog runs some 7, leaps at him from 60 off, and is 24 frames turning when he is behind it (measured in
    // the Mudanchee trial: 27 to 30 after he came down behind it, then from 118 to 346 in 36 frames).
    const s32 gap = std::abs(slog.mX - at.mX);
    const s32 abeFrames = dist * 10 / 62 + (last.mKind == EdgeKind::eHoistUp ? 14 : last.mKind == EdgeKind::eTeleport ? 12 : 4);
    const bool facesAway = slog.mFacesLeft != (side > 0);
    const s32 slogFrames = std::max(0, gap + dist - 60) * 10 / 70 + (facesAway ? 24 : 0);
    inTime = abeFrames + 4 < slogFrames;
    return true;
}

std::unique_ptr<Task> Bot::MakeSlogFlee()
{
    if (mSlogFlees >= 12)
    {
        return nullptr;
    }
    // (hung from a ledge he is on no floor of theirs: GoToTask::HungBySlog says when to go up)
    if (mAbe.mMove == Move::eHang)
    {
        return nullptr;
    }
    // (nor on his run from one to a ledge, RunJumpUpTask: the run is the way off)
    if (!mIsAe && mAbe.mFrame <= mSlogRunUntil && mPilotActive && mPilot.Current().mKind == Prim::Kind::eRunJump)
    {
        return nullptr;
    }
    // (on his way down to a ring that drops them, or at it: SlogRingTask has their floor let to him)
    if (mTask && mTask->Name().rfind("Drop the Slogs under", 0) == 0 && mAbe.mFrame <= mDangerLetUntil)
    {
        return nullptr;
    }
    const NavGraph& nav = mKnow->mNav;
    for (const SlogAt& slog : mWorld.mSlogs)
    {
        s32 node = -1;
        // (one with a bone to go for is not after him, nor one eating one: Zulag 5's pen, he went down to lever 140
        // as the Slog ate the bone at 895, took it for one after him and was back up at once. 20: AE's
        // Motion_20_Eating)
        // (or one a bone lies by on its floor, that it is on its way to: it stops at it)
        bool byBone = false;
        for (const RockAt& bone : mWorld.mBones)
        {
            byBone = byBone || (std::abs(bone.mY - slog.mY) <= 20 && std::abs(bone.mX - slog.mX) <= 80 && (bone.mX - slog.mX) * (mAbe.mX - slog.mX) <= 0);
        }
        if (mWorld.SlogFed(slog) || (mIsAe && slog.mMotion == 20) || byBone)
        {
            continue;
        }
        // (and while the mine is still there at all, the Slog on it or just past it: stood up from his crouch as it went up,
        // the blast knocked him onto the mine of 367. The same path, sy47.)
        // (AO: nor one lured onto a mine that lies between it and him (SlogMineTask): it is to run onto it. The Stock Yards'
        // way back, path 2: woken from 1414,218 and down in the pit past Mine#4013, he ran from it up to 315,218 instead of
        // crouching out of the blast, and the blast took him on the way.)
        // (nor while a grenade is rolled at one asleep and he rolls away from it, ZoneSlogTask: the roll is the way off)
        if (!mIsAe && dynamic_cast<const ZoneSlogTask*>(mTask.get()))
        {
            continue;
        }
        // (nor while a kennel's trigger zone is walked into to be back up on the ledge at once, Domain's KennelLure: its task
        // has the way off. The Rupture Farms return's path 11, camera 3: stood at 3437 as the Slog came out, this turned him to it
        // and stepped him back to 3462 for a run-up, into it, before the task's own jump; dead each time, rf/exp/br_k11.)
        if (!mIsAe && mTask && mTask->Name().rfind("Set off the kennel of switch", 0) == 0)
        {
            continue;
        }
        // (nor while he dashes into a portal past one that keeps to its floor, SlogPortalDashTask: the dash is the way off)
        if (!mIsAe && dynamic_cast<const SlogPortalDashTask*>(mTask.get()))
        {
            continue;
        }
        const SlogMineTask* lure = !mIsAe ? dynamic_cast<const SlogMineTask*>(mTask.get()) : nullptr;
        const Entity* lureMine = lure ? mWorld.Find(lure->Mine()) : nullptr;
        if (lureMine && !lureMine->mGone && std::abs(lureMine->mY2 - slog.mY) <= 20)
        {
            continue;
        }
        if (mAbe.mOnGround)
        {
            // One that is up, or about to be, on his floor
            // (AO: one after him from further off too, a screen back: it follows him onto his. Zulag 2's path 10, the Slog
            // off the ledge over the door: run from onto the next screen, he ran on along the floor into its Slig's sight
            // instead of up to the hidden ledge of 1464,216.)
            const s32 reach = !mIsAe && slog.mChasing ? 1100 : 500;
            if ((slog.mAsleep && !slog.mWaking) || std::abs(slog.mY - mAbe.mY) > 30 || std::abs(slog.mX - mAbe.mX) >= reach)
            {
                continue;
            }
            // (in AO one that is awake only growls where it is until it is angered (AO Slog::Brain_1_Idle: by him within
            // 100 of it, a while): Scrabania's path 9, the Slog by the bird portal at 4650, "chant to open it then turn and
            // run". Fled from as he came onto its screen, he ran into the other one at 2544. The plan keeps him from
            // going by one, Domain's loose Slogs.)
            if (!mIsAe && !slog.mChasing)
            {
                continue;
            }
            node = AbeNode();
        }
        else
        {
            // Coming down next to one, asleep or not: what brings him there may well be what wakes it
            // (judged where he will come down, a few frames before he does)
            if (slog.mY <= mAbe.mY || slog.mY - mAbe.mY > 60 || mAbe.mVelYFp <= 0)
            {
                continue;
            }
            const s32 landX = mAbe.mX + static_cast<s32>(static_cast<s64>(mAbe.mVelXFp) * (slog.mY - mAbe.mY) / mAbe.mVelYFp);
            if (std::abs(slog.mX - landX) >= 60)
            {
                continue;
            }
            node = nav.NodeAt(landX, slog.mY, mAbe.mHalfScale, 30);
        }
        if (node < 0 || Domain::WallBetween(nav, slog.mX, nav.Nodes()[node].mX, nav.Nodes()[node].mY, mAbe.mHalfScale) ||
            Domain::GateBetween(nav, mWorld, slog.mX, nav.Nodes()[node].mX, nav.Nodes()[node].mY, mAbe.mHalfScale))
        {
            continue;
        }
        // (on a floor of its own, a pit between: it does not come over)
        const s32 slogNode = nav.NodeAt(slog.mX, slog.mY, mAbe.mHalfScale, 30);
        // (AO: one after him from the screen before is on his floor all the same, wherever the floor's line ends: it
        // follows him over)
        const bool overScreens = !mIsAe && slog.mChasing && nav.CameraOf(slog.mX, slog.mY - 5) != nav.CameraOf(mAbe.mX, mAbe.mY - 5);
        // (AO: nor yet from one stood still on another screen, half a screen off or more, AoSlogStandsOff)
        if (mAbe.mOnGround && AoSlogStandsOff(mIsAe, slog, mAbe.mX, overScreens))
        {
            continue;
        }
        if (slogNode >= 0 && nav.Nodes()[slogNode].mLine != nav.Nodes()[node].mLine && !overScreens)
        {
            continue;
        }
        s32 refuge = -1;
        bool left = false;
        bool inTime = false;
        s32 fromX = 0;
        s32 lastEdge = -1;
        // (and from that one, up out of its reach is better than a run on into what else is ahead: Zulag 2's path 10, run
        // on along the floor into the Slig of 1539)
        if (!SlogRefuge(slog, node, refuge, left, inTime, fromX, &lastEdge) || (mAbe.mOnGround && inTime && (mAbe.mMove == Move::eRun || mAbe.mMove == Move::eRoll) && mAbe.mFacingLeft == left && !(overScreens && lastEdge >= 0 && (nav.Edges()[lastEdge].mKind == EdgeKind::eRunJump || nav.Edges()[lastEdge].mKind == EdgeKind::eHoistUp))))
        {
            // (at a run away from it with time in hand, or a roll, which is as quick: what he is at is as good)
            continue;
        }
        mSlogFlees++;
        Log(std::string(mAbe.mOnGround ? "a Slog after him" : "coming down next to a Slog") + " at " + std::to_string(slog.mX) + "," + std::to_string(slog.mY) + ": off its floor to " + std::to_string(nav.Nodes()[refuge].mX) + "," + std::to_string(nav.Nodes()[refuge].mY));
        // (the jump at a hoist that was found as the way off is the way the run there takes: what the pilot's own
        // costs make of it otherwise is the long way round by the floor. Bonewerkz' first boiler: on along the
        // floor to the far end of the ledge, into the drill that comes down there.)
        mFleeEdge = lastEdge >= 0 && nav.Edges()[lastEdge].mKind == EdgeKind::eRunJump ? lastEdge : -1;
        mFleeFrame = mAbe.mFrame;
        mWorld.mFleeing = true;
        auto flee = std::make_unique<SlogFleeTask>(refuge, left, fromX, mFleeEdge);
        // (to a well on its floor, in AO: into it there, SlogRefuge's wells)
        for (std::size_t k = 0; !mIsAe && k < nav.Edges().size(); k++)
        {
            const NavEdge& w = nav.Edges()[k];
            if (w.mKind == EdgeKind::eWell && w.mFrom == refuge && std::abs(nav.Nodes()[w.mTo].mY - nav.Nodes()[refuge].mY) <= 45)
            {
                Log("into the well at " + std::to_string(nav.Nodes()[refuge].mX) + " and out at " + std::to_string(nav.Nodes()[w.mTo].mX) + ": the Slog loses him in it");
                flee->SetWell(static_cast<s32>(k));
                break;
            }
        }
        return flee;
    }
    return nullptr;
}

std::unique_ptr<Task> Bot::MakeScrabFlee()
{
    // AO: a Scrab after him on his floor, near: off to the nearest place it can't get at him (Domain::ScrabReaches), by
    // what is quick, not towards it. (The Scrabanian Temple's door 8: the Scrab the lift of 32 brings up as he walks into
    // the zone of 31, "turn and run back to the right and roll under the stone wall as another Scrab chases you".)
    // (not from the Scrab being led away: that is the running from it, ScrabWellLureTask)
    if (mIsAe || !mKnow || !mAbe.mOnGround || mScrabFlees >= 12 || dynamic_cast<const ScrabWellLureTask*>(mTask.get()) || dynamic_cast<const ScrabFightTask*>(mTask.get()))
    {
        return nullptr;
    }
    const NavGraph& nav = mKnow->mNav;
    const s32 here = AbeNode();
    if (here < 0)
    {
        return nullptr;
    }
    const bool reached = Domain::ScrabReaches(nav, mWorld, nav.Nodes()[here].mX, nav.Nodes()[here].mY, nav.Nodes()[here].mHalf);
    for (const ScrabAt& scrab : mWorld.mScrabs)
    {
        const s32 scale = scrab.mHalf ? 2 : 1;
        // (or one on a lift below him on its way up to him: "When the elevator in this room starts to rise, turn and run
        // back to the right". Run from as it came off the lift, 100 off, it had him in 40 frames.)
        bool riding = false;
        for (const LiftAt& lift : mWorld.mLifts)
        {
            riding = riding || (scrab.mX >= lift.mX1 - 10 && scrab.mX <= lift.mX2 + 10 && std::abs(lift.mY - scrab.mY) <= 30 && scrab.mY > mAbe.mY && (scrab.mY - mAbe.mY) * scale <= 500);
        }
        if (scrab.mPossessed || scrab.mFighting || scrab.mHalf != mAbe.mHalfScale || (std::abs(scrab.mY - mAbe.mY) * scale > 30 && !riding) || std::abs(scrab.mX - mAbe.mX) * scale > 400 || (!riding && !reached))
        {
            continue;
        }
        const s32 side = scrab.mX >= mAbe.mX ? 1 : -1;
        // (nor in the timed crossing of its floor, ScrabWaryTask, facing away from it: the stint's next step is off its floor
        // the way he faces. The Stock Yards' path 6: down at 2463,339 from the ledge of 2563 with the Scrab at 2538 turned to
        // him, the reflex's way to the same ledge of 2363 turned him to face it first and it had him; the stint's running
        // jump straight on had him hung from 2363 in 18 frames.)
        if (dynamic_cast<const ScrabWaryTask*>(mTask.get()) && mAbe.mFacingLeft == (side > 0))
        {
            continue;
        }
        // (at a run away from it already, or a roll: what he is at is as good. Door 8's first floor, run from the one at
        // his back to the jump up to the lever: stopped for a run of his own, it had him.)
        if ((mAbe.mMove == Move::eRun || mAbe.mMove == Move::eRoll || !mAbe.Settled()) && mAbe.mFacingLeft == (side > 0))
        {
            continue;
        }
        const NavGraph::EdgeCost all = EdgeCostFn(true);
        const NavGraph* graph = &nav;
        const s32 floorY = mAbe.mY;
        const NavGraph::EdgeCost away = [graph, &all, side, floorY](const NavEdge& e) -> s32
        {
            const NavNode& a = graph->Nodes()[e.mFrom];
            const NavNode& b = graph->Nodes()[e.mTo];
            if (std::abs(b.mY - floorY) <= 45 && (b.mX - a.mX) * side > 0)
            {
                return -1;
            }
            const bool quick = e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistUp ||
                               e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eWell || e.mKind == EdgeKind::eRunJump;
            return quick ? all(e) : -1;
        };
        std::vector<s32> way;
        // (where it can go: along its floors and down off them, from where it comes out onto his floor; not under what is
        // too low to stand under, which he rolls under: "roll under the stone wall as another Scrab chases you")
        std::set<s32> its;
        {
            const s32 start = riding ? here : nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
            std::vector<s32> open{start >= 0 ? start : here};
            its.insert(open.back());
            while (!open.empty())
            {
                const s32 n = open.back();
                open.pop_back();
                for (const NavEdge& e : nav.Edges())
                {
                    // (and over a gap to a floor at its height: chasing one not below it, it jumps off the end of
                    // its floor, Scrab::Brain_ChasingEnemy's ToJump. The Scrabanian Temple's path 5: fled to 3512
                    // over the gap at 3525..3600, it came over after him.)
                    const bool level = (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump) && std::abs(nav.Nodes()[e.mTo].mY - nav.Nodes()[e.mFrom].mY) <= 10;
                    const bool goes = (e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || level) && !nav.Nodes()[e.mTo].mLow && !nav.Nodes()[e.mFrom].mLow;
                    if (e.mFrom == n && goes && its.insert(e.mTo).second)
                    {
                        open.push_back(e.mTo);
                    }
                }
            }
        }
        const std::set<s32>* reach = &its;
        if (!nav.FindPath(here, [graph, reach](s32 n)
                          { return reach->count(n) == 0 && !graph->Nodes()[n].mLow; },
                          away, way) ||
            way.empty() || way.size() > 16)
        {
            continue;
        }
        const s32 refuge = nav.Edges()[way.back()].mTo;
        // (only a refuge the run there can be made to: the way above may lead down onto a Scrab's floor, which the run
        // (GoToTask, not past Scrabs) won't take. The Scrabanian Temple's path 5, on the ledge of 4586,1181 with the
        // Scrab coming up below on its lift: off to 3412,1178 by a drop onto its floor, refused, and fled to again and
        // again in the same frame until the bot stopped there.)
        std::vector<s32> run;
        if (!nav.FindPath(here, refuge, EdgeCostFn(), run))
        {
            continue;
        }
        mScrabFlees++;
        Log("a Scrab after him at " + std::to_string(scrab.mX) + "," + std::to_string(scrab.mY) + ": off to " + std::to_string(nav.Nodes()[refuge].mX) + "," + std::to_string(nav.Nodes()[refuge].mY) + ", where it can't get at him");
        mWorld.mFleeing = true;
        auto go = std::make_unique<GoToTask>("out of the Scrab's reach", [refuge](s32 n)
                                             { return n == refuge; });
        go->SetHurry(true);
        return go;
    }
    return nullptr;
}

u64 Bot::TakeOverKey(const Domain& domain, const Goap::Action& action)
{
    if (action.mTag < 0 || action.mTag >= static_cast<s32>(domain.mSteps.size()))
    {
        return 0;
    }
    const DomainStep& step = domain.mSteps[static_cast<std::size_t>(action.mTag)];
    if (step.mKind != StepKind::eBurstSlig || step.mEntity == 0 || step.mEdge < 0)
    {
        return 0;
    }
    return (static_cast<u64>(step.mEntity) << 32) | static_cast<u64>(static_cast<u32>(step.mEdge));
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

// The frames in the open from the key press of a way down to the nearest safe place of the floor it lands on (a shadow, or a mine car:
// boarding it is kBoardCar more), the walk between at OpenPiece's pace; -1 when the floor has none
static s32 AeOpenFramesToSafe(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& to = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
    s32 best = -1;
    for (const NavNode& n : nav.Nodes())
    {
        if ((n.mHidden || n.mHiddenStill) && n.mLine == to.mLine && n.mHalf == to.mHalf)
        {
            const s32 f = OpenPiece::WalkFrames(n.mX - to.mX);
            best = best < 0 ? f : std::min(best, f);
        }
    }
    for (const Entity& car : world.mEntities)
    {
        const s32 carX1 = car.mLive ? car.mLiveX - 25 : car.mX1;
        const s32 carX2 = car.mLive ? car.mLiveX + 25 : car.mX2;
        if (car.mKind == EntityKind::eMineCar && !car.mGone && std::abs((car.mLive ? car.mLiveY : car.mY2) - to.mY) <= 70)
        {
            const s32 gap = to.mX < carX1 ? carX1 - to.mX : to.mX > carX2 ? to.mX - carX2 : 0;
            const s32 f = OpenPiece::WalkFrames(gap) + OpenPiece::kBoardCar;
            best = best < 0 ? f : std::min(best, f);
        }
    }
    return best < 0 ? -1 : GoToTask::OpenEdgeFrames(nav, e) + best;
}

s32 Bot::AeOpenWayCost(const NavGraph& nav, const World& world, const std::vector<SligBeat>& beats, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[static_cast<std::size_t>(e.mFrom)];
    const NavNode& to = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
    const s32 scale = to.mHalf ? 2 : 1;
    if (!(e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistDown) || to.mY <= from.mY + 30 || to.mHidden || to.mHiddenStill)
    {
        return 0;
    }
    bool slig = false;
    for (const SligAt& s : world.mSligs)
    {
        slig = slig || (!s.mAsleep && !s.mPossessed && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) * scale <= 45 && std::abs(s.mX - to.mX) <= 900);
    }
    const s32 mine = slig ? AeOpenFramesToSafe(nav, world, e) : -1;
    if (mine < 0)
    {
        return 0;
    }
    // (another way down from this cell onto the same floor with fewer frames in the open)
    for (s32 k = 0; k < from.mEdgeCount; k++)
    {
        const NavEdge& o = nav.Edges()[static_cast<std::size_t>(from.mFirstEdge + k)];
        const NavNode& t = nav.Nodes()[static_cast<std::size_t>(o.mTo)];
        if (&o != &e && t.mLine == to.mLine && t.mY > from.mY + 30 && (o.mKind == EdgeKind::eHop || o.mKind == EdgeKind::eFall || o.mKind == EdgeKind::eHoistDown))
        {
            const s32 other = AeOpenFramesToSafe(nav, world, o);
            if (other >= 0 && mine > other + kOpenWayGap)
            {
                // (a way whose piece can never fit, more open frames than the longest the Sligs of that floor are all away, is not offered)
                const OpenPiece::Screen screen = {nav.Nodes()[static_cast<std::size_t>(e.mFrom)].mX / nav.Input().mCamW * nav.Input().mCamW, nav.Nodes()[static_cast<std::size_t>(e.mFrom)].mX / nav.Input().mCamW * nav.Input().mCamW + nav.Input().mCamW};
                s32 most = OpenPiece::kForever;
                for (const SligAt& s : world.mSligs)
                {
                    if (!s.mAsleep && !s.mPossessed && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) * scale <= 45 && std::abs(s.mX - to.mX) <= 900)
                    {
                        s32 lo = 0;
                        s32 hi = 0;
                        BeatIn(beats, s, lo, hi);
                        most = std::min(most, OpenPiece::MostCertain(OpenPiece::From(s, lo, hi), screen));
                    }
                }
                return mine + OpenPiece::kMargin > most ? -1 : kOpenWayCost;
            }
        }
    }
    return 0;
}

s32 Bot::AoSligFloorCost(const NavGraph& nav, const NavEdge& e, const std::vector<SligAt>& sligs)
{
    const NavNode& from = nav.Nodes()[static_cast<std::size_t>(e.mFrom)];
    const NavNode& node = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
    if (from.mLine == node.mLine)
    {
        return 0;
    }
    const s32 cam = nav.CameraOf(node.mX, node.mY - 5);
    for (const SligAt& slig : sligs)
    {
        if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == node.mHalf && std::abs(slig.mY - node.mY) <= (node.mHalf ? 25 : 45) && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
        {
            return kSligFloorCost;
        }
    }
    return 0;
}

std::unique_ptr<Task> Bot::MakeFlee()
{
    if (std::unique_ptr<Task> slog = MakeSlogFlee())
    {
        return slog;
    }
    if (std::unique_ptr<Task> scrab = MakeScrabFlee())
    {
        return scrab;
    }
    // (AO: out in a window timed against the Slig's beat: its facing is read by the task, which goes back by it)
    if (InWindow())
    {
        return nullptr;
    }
    // A Slig awake right next to him on his floor, out in the open (he came down beside one that slept, and the
    // landing woke it): it takes a while to come round and shoot, enough to get off its floor if a way is at
    // hand (a well, a hoist). Chanting there is too slow: measured, he is shot 50 frames before it takes.
    // (One that waits before it shoots is run from too: the sneak he was at when it woke is not gone on with.)
    // (hung from the end of its floor he is not seen, and is not on it)
    // (not in a try that sneaks every step: that try is to get by the Slig unheard, and a run from it is heard)
    // (not at a boom machine: its noise turns the Slig, and the run off its screen that the task is at then is
    // the way out)
    // (nor with a grenade thrown from a shadow: the Slig it is for turns to its noise, and out of the shadow is
    // into its sight. The Barracks' path 7: shot as he left the shadow at 562 for this.)
    if (mAmbushes < 8 && !(mIsAe && mAbe.mFrame < mKeepOnUntil) && !mWorld.mInvisible && mAbe.mMove != Move::eHang && !(LookNow() && mVary == Lookahead::Way::eQuiet) && !dynamic_cast<const GetRocksTask*>(mTask.get()) && !dynamic_cast<const GrenadeSligTask*>(mTask.get()) && !dynamic_cast<const GrenadeOrbTask*>(mTask.get()) &&
        !dynamic_cast<const SligCallTask*>(mTask.get()) && !(dynamic_cast<const SligLockTask*>(mTask.get()) && static_cast<const SligLockTask*>(mTask.get())->Luring()) &&
        // (arming a bomb for the Slig: up on its floor behind its back, timed to it, DisarmTask)
        !(dynamic_cast<const DisarmTask*>(mTask.get()) && static_cast<const DisarmTask*>(mTask.get())->Arming()) &&
        // (AO: on an errand to greet a Slig off its floor, timed by the Sligs' tracks: GreetOffTask::Exposed)
        !(dynamic_cast<const GreetOffTask*>(mTask.get()) && static_cast<const GreetOffTask*>(mTask.get())->Exposed()) &&
        !(dynamic_cast<const RideCarTask*>(mTask.get()) && static_cast<const RideCarTask*>(mTask.get())->Luring()) &&
        // (AE, saving them: up behind a Slig on its own floor to pull the lever that drops its drill on it, timed to its back)
        !(dynamic_cast<const HangDrillSligTask*>(mTask.get()) && static_cast<const HangDrillSligTask*>(mTask.get())->Exposed()))
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
        const s32 node = AbeNode();
        // (or stood still in a cell that hides one who does: to run from there is to come out into its sight)
        const bool hidden = node >= 0 && (nav.Nodes()[node].mHidden || (nav.Nodes()[node].mHiddenStill && mAbe.mMove == Move::eIdle));
        // (AO: not while he is drawing one off its screen: on away from it at a run is the way. Turned back to the hoist by
        // it, he was shot: Zulag 2's path 10.)
        const bool luring = mTask && mTask->Name().rfind("Lure Slig#", 0) == 0;
        // (AO: nor while he takes over the Slig a lever has let out onto him, from behind it: its first shots go the other
        // way, and run from, it turned and shot him. Domain's SpawnedSligTakeOvers, the Rupture Farms return's path 4.)
        // (nor while he runs to the ledge a lever's spawner Slig walks under, to take it over from there as it comes: run off
        // its floor by the reflex, he stood at 465 watching the lift it came down on, and it shot him. The Rupture Farms
        // return's path 7, Domain::SpawnWalkOffCell.)
        const bool spawnTake = !mIsAe && (mTaskAction.find(" it lets out and shoot ") != std::string::npos || (!mWalkOffAction.empty() && mTaskAction == mWalkOffAction));
        for (const SligAt& slig : luring || spawnTake ? NoneOf<SligAt>() : mWorld.mSligs)
        {
            // (AO: or one level with him across a gap on his screen, facing him: it shoots across, and the way is off its
            // screen. The Stock Yards' way back, path 3: up on the ledge of 3587..3687,697 out of the Slog's reach, the Slig
            // of the ledge over the tunnel walks to the end of its beat at 3425 and shoots him from there: "Run to the right
            // before the Slig arrives to kill you". Walked to the screen's edge at 3687, he was shot at 3625 each time.)
            const s32 sligNode = !mIsAe && node >= 0 ? nav.NodeAt(slig.mX, slig.mY, slig.mHalf, 30) : -1;
            const bool across = sligNode >= 0 && nav.Nodes()[sligNode].mLine != nav.Nodes()[node].mLine && std::abs(slig.mY - mAbe.mY) <= 10 && slig.mFacingLeft == (mAbe.mX < slig.mX) &&
                                !Domain::WallBetween(nav, slig.mX, mAbe.mX, mAbe.mY, mAbe.mHalfScale);
            const s32 near = (mAbe.mHalfScale ? 100 : 200) * (across ? 2 : 1);
            // (AO: or one coming down onto his floor from just over it, falling in or on a lift: Zulag 2's path 2, the Slig
            // the lever of 2513 lets fall onto the lift beside him, shot him as it stopped. Motions 7, 41 and 48.)
            const bool coming = !mIsAe && slig.mY < mAbe.mY && mAbe.mY - slig.mY <= 150 && (slig.mMotion == 7 || slig.mMotion == 41 || slig.mMotion == 48);
            // (and he already off at a run from it: let be. Stopped for the hoist down beside him, he was shot.)
            if (coming && mAbe.mMove == Move::eRun)
            {
                continue;
            }
            // (AO: nor while he goes out by the exit a few cells along his floor the other way from it, Domain::ExitAway: out
            // is the way off. Rupture Farms' path 20: run from at 290 back to the hoist of 340, by the Slig of 590 that his
            // landing woke, with the exit at 240, he was shot.)
            const ExitTask* exiting = dynamic_cast<const ExitTask*>(mTask.get());
            if (!mIsAe && exiting && Domain::ExitAway(nav, node, slig.mX) == exiting->ExitIndex())
            {
                continue;
            }
            if (node < 0 || hidden || slig.mAsleep || slig.mPossessed || slig.mHalf != mAbe.mHalfScale || (std::abs(slig.mY - mAbe.mY) > (mAbe.mHalfScale ? 25 : 45) && !coming) || std::abs(slig.mX - mAbe.mX) >= near || nav.CameraOf(slig.mX, slig.mY - 5) != cam)
            {
                continue;
            }
            // (AO, saving them: nor one across a gap, farther off than one of his own floor is run from, while he is on his way
            // to swap floors with a Slig, SwapFloorsTask: that way goes down off its level a few cells on, and run from, the
            // way there waits on this one dead for the rest of the visit, Domain's crossings onto the floor of a Slig he has
            // run from. The Rupture Farms return's path 15, the Slig of 4354,212 across the gap from 4661,213 on the way down
            // to Slig#11006's ledge: gone on past it for the grenade (a task this is not for), 16 times of 16, it never shot.)
            // (nor the Slig he swaps floors with: it is to come after him, off its ledge. Come down onto the ledge beside it at
            // 4636,693, he was sent back up to 315 by this, and the way was shut for the visit.)
            const SequenceTask* sequence = dynamic_cast<const SequenceTask*>(mTask.get());
            const SwapFloorsTask* swapping = sequence ? dynamic_cast<const SwapFloorsTask*>(sequence->First()) : nullptr;
            if (!mIsAe && swapping && ((across && std::abs(slig.mX - mAbe.mX) >= near / 2) || (slig.mId != 0 && slig.mId == swapping->Slig())))
            {
                continue;
            }
            // (AE, saving them, the Brewery: nor, while he opens a Slig lock, the Slig it calls as it falls in past the end of
            // his floor, onto the floor under it. Zulag 4's path 19: the Slig of 938,544 seen at 937,600 next to him at
            // 887,640; run from, he went down onto its floor at 720 and was shot.)
            if (mIsAe && SavesMudokons() && mWorld.mBrewery && dynamic_cast<const SligLockTask*>(mTask.get()))
            {
                s32 x1 = 1 << 30;
                s32 x2 = -(1 << 30);
                for (const NavNode& n : nav.Nodes())
                {
                    if (n.mLine == nav.Nodes()[node].mLine)
                    {
                        x1 = std::min(x1, n.mX);
                        x2 = std::max(x2, n.mX);
                    }
                }
                const s32 margin = NavGraph::GridStep(mAbe.mHalfScale) / 2;
                if (slig.mX < x1 - margin || slig.mX > x2 + margin)
                {
                    continue;
                }
            }
            // (AE, saving them: nor where a teleporter has just let him out with the way on off that screen along its floor:
            // the run off its end that the step in hand makes is the way off. Secret 22's top floor: run from the Slig of 587
            // to an end of the fall from 787, the plates there took him round and round between it and 808,328.)
            // (nor for a while after that run began: off the end of that floor the plates under it take him on. Secret 22: down
            // on the plate of 862,460 by the Slig of 1012 he ran from it instead, round to 808,328 and the lever there.)
            if (mIsAe && SavesMudokons() && (TeleRunning() || (mTeleOffDoneAt != 0 && mAbe.mFrame >= mTeleOffDoneAt && mAbe.mFrame - mTeleOffDoneAt < 150)))
            {
                continue;
            }
            // (level with him: on the background a floor 41 under a Slig's is another floor, as 82 is in front. The
            // brewery's fourth Zulag: the lever's floor at 380 under the Sligs of 339 and 309.)
            // (not one that stands with its back to him: he has come up behind it on purpose, and a run from
            // there is what turns it round. The Barracks' path 7: at the boom machine, 150 behind the Slig that
            // stands at 462 for 120 frames each way.)
            // (unless he is in the next cell to it: that is not behind it for long, and his way is on past it. The
            // Barracks' path 1, the Slig that stands at 1962,1400 between the ledge he comes up at and the well:
            // sneaked up to from behind and on past its face, he was shot each time; at a run past it and into
            // the well he is not.)
            // (and the step of the plan in hand goes to where it stands or beyond, on its floor: one he has come
            // up behind to go the other way is left be. The Barracks' bombing range: up behind the Slig on the
            // ledge at 1162,399 and on into the tunnel over it, he ran from it instead and never got there.)
            bool past = false;
            {
                const std::size_t arrow = mTaskAction.rfind("->");
                const std::size_t comma = arrow == std::string::npos ? std::string::npos : mTaskAction.find(',', arrow);
                if (std::abs(slig.mX - mAbe.mX) <= 40 && mTaskAction.rfind("Cross ", 0) == 0 && comma != std::string::npos)
                {
                    const s32 toX = std::atoi(mTaskAction.substr(arrow + 2, comma - arrow - 2).c_str());
                    const s32 toY = std::atoi(mTaskAction.substr(comma + 1).c_str());
                    past = std::abs(toY - slig.mY) <= 45 && (toX - slig.mX) * (mAbe.mX - slig.mX) <= 0;
                }
            }
            // (one turning round, Motion_5_TurnAroundStanding, faces the way it turns to: the turn is how it goes off the
            // end of its beat, with its back to him. The Barracks' path 1: out of the shadow at 1587 as the Slig at 1662
            // turned to go, he ran from it past it and was shot.)
            const bool turning = mIsAe && slig.mMotion == 5;
            const bool facingLeft = turning ? !slig.mFacingLeft : slig.mFacingLeft;
            if (mIsAe && (slig.mMotion == 0 || turning) && facingLeft == (mAbe.mX > slig.mX) && !past)
            {
                continue;
            }
            // (AO: nor one the map has stand and listen, Slig::Brain_Idle, that stands with its back to him while he does not
            // run: it walks no beat and turns only to a noise. Paramonia's path 2, the Slig of 1464 by the mine of 1491:
            // "Sneak toward the Slig and crouch and roll a rock into the bomb"; sneaked up to 1364 behind it he was let be
            // (measured), run from, it chased him to the lift and shot him there over and over.)
            if (!mIsAe && slig.mMotion == 0 && slig.mFacingLeft == (mAbe.mX > slig.mX) && !past && mAbe.mMove != Move::eRun)
            {
                const Entity* standing = mWorld.Find(slig.mId);
                if (standing && standing->mKind == EntityKind::eSlig && standing->mInputs[6] == 1)
                {
                    continue;
                }
            }
            // (nor one beyond an open gate whose lever is by him on his side: the lever is what he is there for, and
            // it shuts the gate on it. FeeCo's Executive Offices: landed beside the lever with both Sligs at the
            // left side, he ran from them and never pulled it.)
            if (mIsAe)
            {
                bool gateBetween = false;
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mBeam || f.mStartClosed || f.mSwitch <= 1 || f.mHalf != mAbe.mHalfScale || std::abs(f.mY1 - mAbe.mY) > 30 || mWorld.Switch(f.mSwitch) != 0)
                    {
                        continue;
                    }
                    const s32 gateX = (f.mX1 + f.mX2) / 2;
                    if ((slig.mX - gateX) * (mAbe.mX - gateX) >= 0)
                    {
                        continue;
                    }
                    for (const Entity& lever : mWorld.mEntities)
                    {
                        gateBetween = gateBetween || (lever.mKind == EntityKind::eLever && lever.mSwitch == f.mSwitch && std::abs(lever.mY2 - mAbe.mY) <= 30 && (lever.CentreX() - gateX) * (mAbe.mX - gateX) > 0 && std::abs(lever.CentreX() - mAbe.mX) <= 150);
                    }
                }
                if (gateBetween)
                {
                    continue;
                }
            }
            // (nor one that walks away from him on a screen with shadows, while he sneaks after it: that is the way
            // from one shadow to the next. FeeCo's Executive Offices: "Sneak behind the Slig to the shadow on the
            // right of the Glukkon transporter". Turned back from it at 1687, he was in its sight when it turned.)
            if (mIsAe && slig.mMotion == 2 && slig.mFacingLeft == (mAbe.mX > slig.mX) && mAbe.mMove != Move::eRun)
            {
                bool shadows = false;
                const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
                for (const NavNode& n : nav.Nodes())
                {
                    shadows = shadows || (n.mHidden && n.mHalf == mAbe.mHalfScale && std::abs(n.mY - mAbe.mY) <= 30 && nav.CameraOf(n.mX, n.mY - 5) == cam);
                }
                if (shadows)
                {
                    continue;
                }
            }
            // (AE, saving them: nor one well behind him as he is about to go off its screen away from it, his floor going on
            // onto the next: on and off the screen, out of its sight. Necrum's path 5, secret 12: the lower Slig of 2762 woke as
            // he rolled out at 2637, and sent back into the shadow at 2687 he was shot there five times. "Wait until he goes
            // right again and sneak off the screen to the left.")
            if (mIsAe && SavesMudokons() && std::abs(slig.mX - mAbe.mX) >= 100)
            {
                const s32 away = mAbe.mX > slig.mX ? 1 : -1;
                const s32 camW = nav.Input().mCamW;
                const s32 edge = camW > 0 ? (mAbe.mX / camW + (away > 0 ? 1 : 0)) * camW : 0;
                if (camW > 0 && std::abs(edge - mAbe.mX) <= 50 && nav.NodeAt(edge + away * 37, mAbe.mY, mAbe.mHalfScale, 12) >= 0)
                {
                    continue;
                }
            }
            // (a shadow a cell or two from him on his floor, short of the Slig: into it, and he stands still there.
            // Zulag 9's sixth level: "drop and immediately sneak one step forward to the shadow"; sent back up the
            // hoist instead, in its sight, he was shot.)
            // (under a security orb, and one whose beat never leaves the screen, close by: no chanting it over, no
            // waiting it out, and no getting off its floor before it is on him. FeeCo's path 7, 187 off: his plan's
            // way down was the better.)
            bool orbHere = false;
            for (const Entity& o : mWorld.mEntities)
            {
                orbHere = orbHere || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == nav.CameraOf(mAbe.mX, mAbe.mY - 5));
            }
            // (and stood still in one already: he stays. Run for the hoist from the shadow by the Brew machine, Zulag
            // 9's sixth level, he went past the Slig and was shot.)
            if (mIsAe && orbHere && BeatStaysOnScreen(slig) && (nav.Nodes()[node].mHidden || nav.Nodes()[node].mHiddenStill) && mAbe.mMove == Move::eIdle)
            {
                continue;
            }
            if (mIsAe && orbHere && std::abs(slig.mX - mAbe.mX) <= 125 && BeatStaysOnScreen(slig) && !nav.Nodes()[node].mHidden && !nav.Nodes()[node].mHiddenStill)
            {
                const s32 cellW = NavGraph::GridStep(mAbe.mHalfScale);
                s32 shade = -1;
                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                {
                    const NavNode& h = nav.Nodes()[n];
                    if ((h.mHidden || h.mHiddenStill) && h.mLine == nav.Nodes()[node].mLine && std::abs(h.mX - mAbe.mX) <= 2 * cellW && std::abs(h.mX - slig.mX) >= 50 &&
                        (shade < 0 || std::abs(h.mX - mAbe.mX) < std::abs(nav.Nodes()[shade].mX - mAbe.mX)))
                    {
                        shade = static_cast<s32>(n);
                    }
                }
                if (shade >= 0)
                {
                    mAmbushes++;
                    Log("a Slig is awake next to Abe at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + ": into the shadow at " + std::to_string(nav.Nodes()[shade].mX) + " and still");
                    return std::make_unique<GoToTask>("into the shadow by the Slig", [shade](s32 n)
                                                      { return n == shade; });
                }
            }
            const NavGraph* graph = &nav;
            const s32 floorY = mAbe.mY;
            const auto away = [graph, floorY, across, cam](s32 n)
            {
                // (across a gap: off its screen only. Down off the ledge was onto the Slog's floor under it, and back over the
                // gap onto the Slig's own: the Stock Yards' way back, path 3.)
                return across ? graph->CameraOf(graph->Nodes()[n].mX, graph->Nodes()[n].mY - 5) != cam : std::abs(graph->Nodes()[n].mY - floorY) > 45;
            };
            std::vector<s32> way;
            // (as far as he runs in the time it takes to shoot: measured on the Mines' path 10, shot 96 frames
            // after it woke with the well ten cells on, which is 40 frames at a run)
            // (by the quick ways only: the nearest other floor may be down a hoist, which is no escape)
            const NavGraph::EdgeCost all = EdgeCostFn();
            // (looking ahead a door is one too: he is gone through it sooner than he is up a hoist, and the
            // tries find the moment. The Barracks' path 1: the door at 2037,380, a cell on from where he ran
            // back from the Slig at 2187 every time.)
            const bool doors = LookNow();
            // (a step off the end of the floor is the quickest of all: 6 frames and he is falling. Not one that
            // ends hung from a ledge or in a well. The Barracks' path 7: the Slig the lever at 400,860 calls
            // comes down a cell from him, and the walkthrough's "immediately run right to fall to the lower
            // level".)
            // (nor from the cell behind one that stands with its back to him: he has just come up there to get by
            // it, and a step back off the floor is where he came from. The Barracks' path 1: up behind the Slig
            // at 1962,1400 and off the ledge again five times over, with the well three cells on past it.)
            const bool behind = mIsAe && past && slig.mMotion == 0 && slig.mFacingLeft == (mAbe.mX > slig.mX);
            const bool aoSaves = !mIsAe && SavesMudokons();
            const World& worldNow = mWorld;
            const auto drop = [behind, aoSaves, &nav, &worldNow](const NavEdge& e)
            {
                // (AO, saving them: nor one that lands level with another awake Slig, which shoots him as he comes down. The Stock Yards' path 1,
                // Secret B: off the top floor at 5640 from the Slig that woke by him, and down in the line of the one on the floor below, shot at
                // 5692.)
                if (aoSaves && GoToTask::FallLandsInLine(nav, worldNow, e))
                {
                    return false;
                }
                // (nor one down a lift's shaft onto the lift below: that is past the Slig as often as not)
                return e.mKind == EdgeKind::eFall && !e.mHung && e.mWell < 0 && e.mShaft < 0 && !behind;
            };
            // (and a running jump up a hoist, which is quicker than the hoist: twenty frames from a stand three cells
            // from it. Bonewerkz' path 1: the Slig his landing wakes, and "run and jump to the middle platform".)
            const auto leap = [&nav](const NavEdge& e)
            {
                return e.mKind == EdgeKind::eRunJump && e.mFeature >= 0 && nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist;
            };
            // (AO: down a hoist from where he stands, the first thing: Zulag 2's path 2, at the hoist of 2488 by the lever)
            const bool ao = !mIsAe;
            const auto hoistDown = [ao, node, across](const NavEdge& e)
            {
                return ao && !across && e.mKind == EdgeKind::eHoistDown && e.mFrom == node;
            };
            const NavGraph::EdgeCost quickOnly = [&all, doors, &drop, &leap, &hoistDown, coming](const NavEdge& e) -> s32
            {
                // (before any walk off: no turn first. The walk off the other way took a turn, and he was shot as it ended.)
                if (hoistDown(e))
                {
                    return all(e) < 0 ? -1 : 1;
                }
                // (nor the lift that Slig rides down on: waited for, he was shot. Zulag 2's path 2.)
                if (coming && e.mKind == EdgeKind::eLift)
                {
                    return -1;
                }
                if (leap(e))
                {
                    return all(e) < 0 ? -1 : 20;
                }
                // (a lift he stands on is the quickest of all: it takes him off the floor as he stands)
                if (e.mKind == EdgeKind::eLift)
                {
                    return all(e) < 0 ? -1 : 10;
                }
                // (and a lift he stands on: it takes him off the floor as he stands. "Hop ... to the middle of the lift when
                // the Slig faces left, and immediately go down.")
                return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eWell || e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eLift || drop(e) || (doors && e.mKind == EdgeKind::eDoor) ? all(e) : -1;
            };
            // (cells are half as long at half scale)
            const std::size_t most = mAbe.mHalfScale ? 24 : 12;
            bool found = nav.FindPath(node, away, quickOnly, way);
            // (not one along its floor past it, under an orb: that is into its arms. Zulag 9's sixth level, from the
            // Brew machine at 687 to the hoist at 512 with the Slig at 542 between.)
            for (s32 idx : found && mIsAe && orbHere ? way : std::vector<s32>{})
            {
                const NavNode& a = nav.Nodes()[nav.Edges()[idx].mFrom];
                const NavNode& b = nav.Nodes()[nav.Edges()[idx].mTo];
                if (std::abs(a.mY - slig.mY) <= 45 && std::abs(b.mY - slig.mY) <= 45 && (a.mX - slig.mX) * (b.mX - slig.mX) <= 0)
                {
                    found = false;
                }
            }
            if (!found || way.size() > most)
            {
                if (mFleeWhy++ == 0)
                {
                    Log("a Slig is awake next to Abe at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + " and there is no quick way off its floor (" + (found ? std::to_string(way.size()) + " steps" : std::string("none")) + ")");
                }
            }
            if (found && way.size() <= most)
            {
                bool quick = true;
                for (s32 edge : way)
                {
                    const EdgeKind kind = nav.Edges()[edge].mKind;
                    quick = quick && (kind == EdgeKind::eWalk || kind == EdgeKind::eWell || kind == EdgeKind::eHoistUp || kind == EdgeKind::eLift || drop(nav.Edges()[edge]) || leap(nav.Edges()[edge]) || hoistDown(nav.Edges()[edge]) || (doors && kind == EdgeKind::eDoor));
                }
                if (quick)
                {
                    mAmbushes++;
                    if (!mIsAe && slig.mId != 0)
                    {
                        mWorld.mSligsFled[slig.mId]++;
                    }
                    Log("a Slig is awake next to Abe at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + ": off its floor before it shoots");
                    // (AO, one coming down onto his floor: walked straight on off its end the way he faces, at a run held
                    // all the way, which a GoTo aimed at the near cell made a walk. Zulag 2's path 2.)
                    bool straightOff = coming && !way.empty() && nav.Edges()[way.back()].mKind == EdgeKind::eFall;
                    for (s32 edge : way)
                    {
                        const NavEdge& e = nav.Edges()[edge];
                        straightOff = straightOff && (e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall) && e.mLeft == mAbe.mFacingLeft;
                    }
                    if (straightOff)
                    {
                        return std::make_unique<RunOffTask>(mAbe.mFacingLeft);
                    }
                    // (to where that quick way ends: left to find any way off the floor, it took the hoist down
                    // behind him in the Barracks' first path, with the well three cells on past the guard)
                    const s32 end = nav.Edges()[way.back()].mTo;
                    // (or, where that is a cell by a screen's edge, a cell or two on along its floor: a stop there slides him
                    // over the edge and back, and he went to and fro over it for 24,000 frames. The Rupture Farms return's hub,
                    // from the Slig of 1364,316 to 2288 past the edge of 1639.)
                    const NavGraph* graph = &nav;
                    const bool edgeEnd = nav.AtScreenEdge(end);
                    auto go = std::make_unique<GoToTask>("off the floor of the Slig that woke", [end, edgeEnd, graph](s32 n)
                                                         {
                                                             // (the cell itself only where it is not by the edge: the way there is planned to the
                                                             // nearest goal, and a goal the walk only passes is never stopped at. Walked to 2288,
                                                             // he went on to 2313 and back, and over the edge again.)
                                                             if (!edgeEnd)
                                                             {
                                                                 return n == end;
                                                             }
                                                             const NavNode& a = graph->Nodes()[n];
                                                             const NavNode& b = graph->Nodes()[end];
                                                             return n != end && !graph->AtScreenEdge(n) && a.mLine == b.mLine && a.mHalf == b.mHalf && std::abs(a.mX - b.mX) <= 2 * NavGraph::GridStep(b.mHalf);
                                                         });
                    // (no creeping: it is awake already, and has him in a second or two)
                    go->SetHurry(true);
                    return go;
                }
            }
        }
    }
    return nullptr;
}

// AE, saving them all, the Brewery: "Stop it!" to Mudokons slapping each other on his screen, again every 30 frames while any
// of them still does (one said as he came out of a well was not said at all: Zulag 6, Abe still in Well_Idle at 437,884 as it
// was pressed, and they slapped on), up to eight times; then "Sorry", which all of them on his screen hear. Stood where he is
// for all of it.
class StopItTask final : public Task
{
public:
    StopItTask() = default;
    // (for a Mudokon its switch has made angry, or is about to: waited for on its screen till it is, then as below)
    explicit StopItTask(u32 waitFor)
        : mPhase(-1)
        , mWaitFor(waitFor)
    {
    }
    std::string Name() const override
    {
        return "Stop it, then sorry";
    }
    // AE, the Brewery: a Mudokon on his screen and at his scale whose angry switch is on (Mudokon.cpp: angry 20 frames
    // after, once only), that he has not said it for since. Zulag 6: lever #1008 of switch 30 works the well and showers
    // #1001. In candidate 32's full run he came out of the well onto their screen 400 frames after the lever, before the
    // others were upset (StopItTask::Angry wants two), walked on to the lift, and two died off his screen in the fight.
    static const Entity* Showered(const Bot& bot, const std::map<std::pair<s32, u32>, u32>& calmed)
    {
        const AbeState& abe = bot.Abe();
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mLive && !e.mFollowing && e.mInputs[5] > 1 && bot.GetWorld().Switch(e.mInputs[5], true) != 0 &&
                e.mHalf == abe.mHalfScale && e.mLiveX / 375 == abe.mX / 375 && (e.mLiveY - 5) / 260 == (abe.mY - 5) / 260 && calmed.count({abe.mLevel * 1000 + abe.mPath, e.mId}) == 0)
            {
                return &e;
            }
        }
        return nullptr;
    }
    static bool Fighting(const Bot& bot)
    {
        const AbeState& abe = bot.Abe();
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mLive && (e.mState == 417 || e.mState == 418) && e.mHalf == abe.mHalfScale && e.mLiveX / 375 == abe.mX / 375 &&
                (e.mLiveY - 5) / 260 == (abe.mY - 5) / 260)
            {
                return true;
            }
        }
        return false;
    }
    // Mudokons angry at each other on his screen, at his scale, between slaps: two or more listening to him (brain 4) and
    // upset, not following. Zulag 6's shower: as he came out of the well at 437,880 all four were angry in
    // ListeningToAbe 12 and 7 (brs6/r D1..D5), slapping only now and then; looked for in the slap states alone, the one
    // check as he came out found them between slaps (smg25), he walked on to the lift and #1002 died off his screen.
    static const Entity* Angry(const Bot& bot)
    {
        const AbeState& abe = bot.Abe();
        const Entity* first = nullptr;
        s32 count = 0;
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mLive && !e.mFollowing && e.mMood == MudMood::eUpset && e.mState / 100 == 4 && e.mHalf == abe.mHalfScale &&
                e.mLiveX / 375 == abe.mX / 375 && (e.mLiveY - 5) / 260 == (abe.mY - 5) / 260)
            {
                first = first ? first : &e;
                count++;
            }
        }
        return count >= 2 ? first : nullptr;
    }
    TaskStep Next(Bot& bot, const std::string&) override
    {
        switch (mPhase)
        {
            case -1:
            {
                // (till it is upset, or they slap: "Stop it" before that is heard by none, and its anger comes after)
                const Entity* mud = bot.GetWorld().Find(mWaitFor);
                if (mud && !mud->mGone && mud->mLive && mud->mMood != MudMood::eUpset && !Fighting(bot) && mWaited < 240)
                {
                    mWaited += 5;
                    return TaskStep::Do(Prim::Wait(5));
                }
                mPhase = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            case 0:
                // (only from his idle stance: Motion_0_Idle. Pressed in the well's way out (Well_Idle, which the bot takes for
                // stood still), it was not said, and the next try found them between slaps and said "Sorry" to a fight.)
                if (bot.Abe().mMotion != 0 && mStanding < 90)
                {
                    mStanding++;
                    return TaskStep::Do(Prim::Wait(1));
                }
                // (three times at least, 30 frames apart: they are in their slap states (17, 18) only part of the time)
                if (mTries < 8 && (mTries < 3 || Fighting(bot)))
                {
                    mTries++;
                    mPhase = 1;
                    return TaskStep::Do(Prim::Wait(6, Btn::eSpeak8));
                }
                mPhase = 2;
                return TaskStep::Do(Prim::Wait(10));
            case 1:
                mPhase = 0;
                return TaskStep::Do(Prim::Wait(30));
            // (then "All o' ya" and sorry, twice: all five on the screen hear it, where a sorry on its own is for the one
            // he faces. Raw tests from Zulag 6's shower: after Stop it, all five stood still with the two said, and stayed
            // calm while he stood on their screen.)
            case 2:
                mPhase = 3;
                return TaskStep::Do(Prim::Wait(6, Btn::eSpeak6));
            case 3:
                mPhase = 4;
                return TaskStep::Do(Prim::Wait(25));
            case 4:
                mPhase = 5;
                return TaskStep::Do(Prim::Wait(6, Btn::eSpeak7));
            case 5:
                mPhase = ++mSorries < 2 ? 2 : 6;
                return TaskStep::Do(Prim::Wait(60));
            // (then a sorry of his own to each one still upset, from the cell next to it, facing it: Abe's Motion_63_Sorry
            // is a touch, heard by the Mudokon one cell ahead and no other, and it is that which calms one for good. Raw tests
            // from Zulag 6's shower: after the "All o' ya" sorries #1004 stayed angry (and #1005, the angry worker at lever
            // #1011, heard nothing but a sorry of his own); once he was off their screen they went back to work and the
            // angry ones slapped the rest again, two dead. Walked down the line with a sorry to each, all five went back to
            // work calm and stayed so, 1,500 frames off their screen and back. "walk down the line saying "Sorry" to each in
            // turn".)
            case 6:
            {
                if (Fighting(bot) && mRestarts < 2)
                {
                    mRestarts++;
                    mTries = 0;
                    mPhase = 0;
                    return TaskStep::Do(Prim::Wait(1));
                }
                const Entity* mud = Upset(bot);
                if (!mud || mLineSteps >= 24)
                {
                    return TaskStep::Done();
                }
                mLineSteps++;
                const AbeState& abe = bot.Abe();
                const s32 cell = NavGraph::GridStep(mud->mHalf);
                bool fromRight = abe.mX > mud->mLiveX;
                s32 standX = mud->mLiveX + (fromRight ? cell : -cell);
                mTarget = mud->mId;
                // (not into the sight of a Slig that shoots from the background, for the walk there and the sorry (a touch, its
                // answer and the wait for it, 80 frames): the other side of the Mudokon if that is out of it, or a wait until
                // one is. The Barracks' path 10, #5016 at 937 with Sligs walking 860..1055 under it: up to 912 in the open, shot.)
                if (std::abs(abe.mX - standX) > 3)
                {
                    const NavGraph& nav = bot.Nav();
                    const auto watched = [&](s32 x)
                    {
                        const s32 node = nav.NodeAt(x, mud->mLiveY, mud->mHalf);
                        if (node < 0 || nav.Nodes()[node].mZCover || !GoToTask::ZShooterAbout(nav, bot.GetWorld(), x, mud->mLiveY))
                        {
                            return false;
                        }
                        const SligCycle& cycle = bot.GetSligCycle();
                        return cycle.Key() != abe.mPath * 65536 + nav.CameraOf(x, mud->mLiveY - 5) || cycle.WatchedFor(x, std::abs(abe.mX - x) / 2 + 80);
                    };
                    const s32 otherX = mud->mLiveX + (fromRight ? -cell : cell);
                    if (watched(standX) && nav.NodeAt(otherX, mud->mLiveY, mud->mHalf) >= 0 && !watched(otherX))
                    {
                        standX = otherX;
                        fromRight = !fromRight;
                    }
                    else if (watched(standX) && mSightWaits < 900)
                    {
                        mSightWaits += 3;
                        return TaskStep::Do(Prim::Wait(3));
                    }
                }
                if (std::abs(abe.mX - standX) > 3 && mWalks[mTarget]++ < 3)
                {
                    bot.Log("Mudokon#" + std::to_string(mud->mId) + " still upset at " + std::to_string(mud->mLiveX) + " (state " + std::to_string(mud->mState) + "): up to " + std::to_string(standX) + " for a sorry of its own");
                    return TaskStep::Do(Prim::MoveTo(standX, Gait::eWalk));
                }
                mPhase = 7;
                return TaskStep::Do(Prim::Face(fromRight));
            }
            case 7:
                mPhase = 8;
                mSaid[mTarget]++;
                return TaskStep::Do(Prim::Press(bot.SpeakSorry(), 6));
            case 8:
                // (its answer comes 20 frames and its response delay after the touch)
                mPhase = 6;
                return TaskStep::Do(Prim::Wait(45));
            default:
                return TaskStep::Done();
        }
    }

private:
    // A Mudokon on his screen and floor, at his scale, still upset (or at an angry worker's lever), and not told sorry three
    // times yet: the nearest
    const Entity* Upset(const Bot& bot)
    {
        const AbeState& abe = bot.Abe();
        const Entity* best = nullptr;
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind != EntityKind::eMudokon || e.mGone || !e.mLive || e.mHalf != abe.mHalfScale || e.mLiveX / 375 != abe.mX / 375 || std::abs(e.mLiveY - abe.mY) > 10 ||
                (e.mMood != MudMood::eUpset && e.mState / 100 != 8) || mSaid[e.mId] >= 3)
            {
                continue;
            }
            if (!best || std::abs(e.mLiveX - abe.mX) < std::abs(best->mLiveX - abe.mX))
            {
                best = &e;
            }
        }
        return best;
    }

    s32 mPhase = 0;
    u32 mWaitFor = 0;
    s32 mWaited = 0;
    s32 mTries = 0;
    s32 mStanding = 0;
    s32 mSorries = 0;
    s32 mRestarts = 0;
    s32 mLineSteps = 0;
    u32 mTarget = 0;
    std::map<u32, s32> mSaid;
    std::map<u32, s32> mWalks;
    s32 mSightWaits = 0;
};

std::unique_ptr<Task> Bot::MakeReflex()
{
    // (AO: none while he runs past a Slig at a run held all the way, Domain's RunPasts: the run is the way from it. Stopped
    // by the reflex off its floor as he came onto its screen, the Rupture Farms return's path 4 at 2313, he was shot at
    // 2374 each time.)
    if (!mIsAe && (mTaskAction.rfind("Run past Slig#", 0) == 0 || mTaskAction.rfind("Arm TimedMine#", 0) == 0))
    {
        return nullptr;
    }
    // (AE: nor while he rolls past a Slig just made, Domain's SligRollPasts: the roll is the way past it. A run off its floor
    // from in front of it, as the reflex has it, is into its shots.)
    if (mIsAe && (mTaskAction.rfind("Drop past Slig#", 0) == 0 || mTaskAction.rfind("Roll past Slig#", 0) == 0))
    {
        return nullptr;
    }
    // (AE, saving them: nor while he drops Fleeches through a trap door, FleechDropTask: the wired Mudokons tag along to the
    // gate unslapped ("Don't slap them yet"), and at the lever he chants and pulls it with the Fleeches coming, which is the
    // way: Zulag 9's second part)
    if (mIsAe && SavesMudokons() && dynamic_cast<const FleechDropTask*>(mTask.get()))
    {
        return nullptr;
    }
    // (AE, saving Mudokons: nor while he draws Sligs to a door to take them over, Domain's DoorDraws: he goes onto their floor
    // to be seen, and back through the door, and that is the way)
    if (mIsAe && SavesMudokons() && mTaskAction.rfind("Draw Slig#", 0) == 0)
    {
        return nullptr;
    }
    // (nor while he goes from shadow to shadow timed by the Sligs' beats, BeatWayTask: the timing is the way past them, and
    // stood in the open waiting for one to walk off, he is where the task wants him)
    if (!mIsAe && mTask && mTask->Name().rfind(BeatWayTask::Prefix(), 0) == 0)
    {
        return nullptr;
    }
    if (mAuto && !mAbe.mOnGround && !mAbe.mTransition)
    {
        return MakeSlogFlee();
    }
    if (!mAuto || !mAbe.mOnGround || mAbe.mTransition)
    {
        return nullptr;
    }
    // (AE, saving them: in a secret gone into past a Scrab, its Mudokons that follow him told to wait where they stand, before the
    // leg that has drills on their way, where they hear it: not after leading them down it, SecretMudsStep)
    if (mIsAe && SavesMudokons() && mSecretPortal >= 0 && mSecretPortal != kSecretByWell && !mSecretLed && mAbe.Settled())
    {
        if (std::unique_ptr<Task> wait = SecretMudsStep(true))
        {
            return wait;
        }
    }
    // (and called from where he is, once the lever that stopped the drills is pulled: the fetch, SecretMudsStep)
    if (mIsAe && SavesMudokons() && mSecretPortal >= 0 && mSecretPortal != kSecretByWell && mSecretLed && !mSecretFetched && mAbe.Settled())
    {
        if (std::unique_ptr<Task> fetch = SecretMudsStep(false, true))
        {
            return fetch;
        }
    }
    // (AO, saving them: with the Shrykull's power, a Slig awake on his floor on his screen that faces him: zapped there and then,
    // the chant takes every one on the screen. The Rupture Farms return's path 16: the three Sligs switch 171 lets out come
    // running along the floor of 313 as he goes west from #8005's portal, "Three Sligs come running in from nowhere so quickly
    // chant to kill them all"; gone on, he was shot at 5648 every time.)
    // (and while a chant as the Shrykull planned from a cell further on is on its way there: the same three, facing him at
    // 5732 as he went on to chant from 5648 for the Zap of the screen of 4524, shot him six times; ShrykullTask::ZapCutsIn)
    if (!mIsAe && SavesMudokons() && mWorld.mShrykull && AbeNode() >= 0 && mKnow && ShrykullTask::ZapCutsIn(mTask.get(), AbeNode()))
    {
        const NavGraph& nav = mKnow->mNav;
        for (const SligAt& slig : mWorld.mSligs)
        {
            if (slig.mPossessed || slig.mAsleep || slig.mHalf != mAbe.mHalfScale || std::abs(slig.mY - mAbe.mY) > 40 || nav.CameraOf(slig.mX, slig.mY - 5) != nav.CameraOf(mAbe.mX, mAbe.mY - 5) ||
                slig.mFacingLeft != (mAbe.mX < slig.mX))
            {
                continue;
            }
            Log("a Slig at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + " faces him on his floor, and he has the Shrykull's power: zapped from here");
            return std::make_unique<ShrykullTask>(AbeNode());
        }
    }
    // (AE, saving Mudokons: Mudokons under a drill at work on his screen that it will come down on before they can be got out
    // the usual way: told to step out from under it first, DrillOffTask. Necrum's path 2, Secret 11: the three UXBs by them
    // are off by then, some 280 frames in, and the drill is on them some 500 frames in.)
    // (not while a Scrab is penned, ScrabPenTask, nor in a secret gone into past a Scrab, mSecretPortal: the pen sees to
    // the drills itself, by a lift ride off the screen and back (ResetDrills), and the rescue there by its own calls and
    // rides (RescueTask::DrillRide). Called out under them, at the Mudanchee vault's path 2, Secret 15, one died.)
    // (nor while he drops a drill on a Slig from its own floor, HangDrillSligTask: hung there, he is timed to its back.
    // Secret 24: called away to the Mudokon on the lift the zone had sent down, he fell back down and began again.)
    if (mIsAe && SavesMudokons() && mAbe.Settled() && AbeNode() >= 0 && !dynamic_cast<const ScrabPenTask*>(mTask.get()) && !dynamic_cast<const HangDrillSligTask*>(mTask.get()) &&
        (mSecretPortal < 0 || mSecretPortal == kSecretByWell))
    {
        const u32 drill = DrillOffTask::Wanted(*this, 300);
        if (drill != 0 && mDrillOffs.insert(drill).second)
        {
            return std::make_unique<DrillOffTask>(drill);
        }
    }
    // AE, saving them all: Fleeches after him, and a corner under a drill they have to come down through to get at him:
    // crouched there until it has had them (DrillShelterTask, the Mudomo vault's path 15). Stood where he was, under a
    // low ceiling at 1262,620, he was eaten there over and over.
    // (not in a secret gone into past a Scrab, mSecretPortal: its Mudokons are led to the portal under the drills, and
    // crouched in the corner there as they came, the Mudanchee hub's Secret 13, one of them died)
    if (mIsAe && SavesMudokons() && mDrillShelters < 6 && mAbe.Settled() && !dynamic_cast<const DrillShelterTask*>(mTask.get()) && !dynamic_cast<const TimedDoorTask*>(mTask.get()) &&
        (mSecretPortal < 0 || mSecretPortal == kSecretByWell))
    {
        const s32 shelter = DrillShelterTask::Find(*this);
        if (shelter >= 0)
        {
            mDrillShelters++;
            Log("Fleeches after him and a corner under a drill at " + std::to_string(mKnow->mNav.Nodes()[shelter].mX) + "," + std::to_string(mKnow->mNav.Nodes()[shelter].mY) + ": crouched there till they are drilled");
            return std::make_unique<DrillShelterTask>(shelter);
        }
    }
    // (AE, saving them all, the Brewery: Mudokons slapping each other in anger on his screen (Mudokon brain 4, sub-states 17
    // and 18, RageSlap): "Stop it!", or they slap one another dead (TakeASlap: 0.077 a slap). They hear it only on his
    // screen (Mudokon::LastGameSpeak). Zulag 6: lever #1008 of switch 30 works the well and showers #1001 (its angry
    // switch), and the five there fight: "Say "Stop it!" once you're up top so that they'll stop slapping each other".
    // Gone on to the lift for #9000, one of them died at f=766702, every try from the oldest checkpoint: STUCK.)
    // (and after a death's rewind to before the last one: mAbe.mFrame < mStopItAt)
    // (not where the arm of a word would show beyond the cover to a Slig in the background: Barracks' path 10, "stop it" said at
    // 912,340 beside the cover's edge, the Slig of 860 and the one of 1055 shot him dead in 120 frames, f=528740 of the s3 r176 state.
    // It is said from where the whole of him, arm out, is in cover, or he goes on to where it is.)
    const bool speechShows = mKnow && GoToTask::ZShooterAbout(mKnow->mNav, mWorld, mAbe.mX, mAbe.mY) && GoToTask::SpeechShows(mKnow->mNav, mAbe.mX, mAbe.mY, mAbe.mFacingLeft);
    if (mIsAe && SavesMudokons() && !speechShows && mAbe.Settled() && mAbe.mMove == Move::eIdle && (mAbe.mFrame >= mStopItAt + 40 || mAbe.mFrame < mStopItAt))
    {
        // (they hear him only at their own scale (Mudokon::LastGameSpeak: Abe's words need the same sprite scale): Zulag 6's
        // floor of 960 under them, where he pulls lever #1008 and walks to the well, is half scale. Said from there, every
        // "Stop it!" and "Sorry" went unheard and they slapped on: two dead by the time he was on the lift.)
        // (and "Sorry" 40 frames after it, stood where he is, which all of them on his screen hear: stopped by "Stop it!" alone
        // they slapped again 600 frames on, measured from brewery/5/1 with switch 30 set; with "Sorry" 40 frames after it they
        // went back to work and stayed there 2,800 frames. Left to a reflex of its own, the "Sorry" was said off their
        // screen, at 812,880, once he had walked on, and two died.)
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mLive && (e.mState == 417 || e.mState == 418) && e.mHalf == mAbe.mHalfScale && e.mLiveX / 375 == mAbe.mX / 375 && (e.mLiveY - 5) / 260 == (mAbe.mY - 5) / 260)
            {
                mStopItAt = mAbe.mFrame;
                Log("Mudokons slapping each other on his screen (" + std::to_string(e.mId) + " at " + std::to_string(e.mLiveX) + "," + std::to_string(e.mLiveY) + "): stop it");
                for (const Entity* s = StopItTask::Showered(*this, mShowerCalmed); s; s = StopItTask::Showered(*this, mShowerCalmed))
                {
                    mShowerCalmed[{mAbe.mLevel * 1000 + mAbe.mPath, s->mId}] = mAbe.mFrame;
                }
                return std::make_unique<StopItTask>();
            }
        }
        // (or angry at each other between slaps, StopItTask::Angry: the slap states are only part of the time, and he may
        // be on their screen for one check only, as he comes out of Zulag 6's well. Again at most every 1,500 frames, so
        // that ones a sorry did not calm don't hold him there.)
        if (AngerBetweenSlapsIsAFight(mProfile.mEnding) && (mAbe.mFrame >= mStopItAngryAt + 1500 || mAbe.mFrame < mStopItAngryAt))
        {
            if (const Entity* e = StopItTask::Angry(*this))
            {
                mStopItAt = mAbe.mFrame;
                mStopItAngryAt = mAbe.mFrame;
                Log("Mudokons angry at each other on his screen (" + std::to_string(e->mId) + " at " + std::to_string(e->mLiveX) + "," + std::to_string(e->mLiveY) + " state " + std::to_string(e->mState) + "): stop it");
                for (const Entity* s = StopItTask::Showered(*this, mShowerCalmed); s; s = StopItTask::Showered(*this, mShowerCalmed))
                {
                    mShowerCalmed[{mAbe.mLevel * 1000 + mAbe.mPath, s->mId}] = mAbe.mFrame;
                }
                return std::make_unique<StopItTask>();
            }
        }
        // (or one its switch has made angry, or is about to, before the rest are: waited for and stopped all the same, before
        // he walks off their screen. Not again for it, unless a death's rewind took him back to before.)
        for (auto it = mShowerCalmed.begin(); it != mShowerCalmed.end();)
        {
            it = mAbe.mFrame < it->second ? mShowerCalmed.erase(it) : std::next(it);
        }
        if (const Entity* e = StopItTask::Showered(*this, mShowerCalmed))
        {
            const u32 id = e->mId;
            Log("Mudokon#" + std::to_string(id) + " on his screen with its angry switch " + std::to_string(e->mInputs[5]) + " on (state " + std::to_string(e->mState) + "): waited for, then stop it");
            for (const Entity* s = StopItTask::Showered(*this, mShowerCalmed); s; s = StopItTask::Showered(*this, mShowerCalmed))
            {
                mShowerCalmed[{mAbe.mLevel * 1000 + mAbe.mPath, s->mId}] = mAbe.mFrame;
            }
            mStopItAt = mAbe.mFrame;
            mStopItAngryAt = mAbe.mFrame;
            return std::make_unique<StopItTask>(id);
        }
    }
    // (AE, saving them, the Brewery's Zulag 13: Mudokons under him left behind a pair of slam doors of their floor, he up top
    // on its far side: he waits there and lets them through, GateShepherdTask. Not again and again for a pair that won't
    // come: three goes each, until a Mudokon is saved.)
    if (mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mPath == 20 && mAbe.Settled() && mAbe.mMove == Move::eIdle && !dynamic_cast<const GateShepherdTask*>(mTask.get()))
    {
        if (mShepherdRescued != mWorld.mRescued)
        {
            mShepherdRescued = mWorld.mRescued;
            mShepherdRuns.clear();
        }
        const std::vector<GateShepherdTask::Gate>& gates = GateShepherdTask::Zulag13();
        for (std::size_t i = 0; i < gates.size(); i++)
        {
            const GateShepherdTask::Gate& g = gates[i];
            const bool top = std::abs(mAbe.mY - g.mTopY) <= 10 && mAbe.mX >= g.mZoneX1 && mAbe.mX <= g.mZoneX2;
            const bool low = g.mHold2X != 0 && std::abs(mAbe.mY - g.mLowY) <= 10 && mAbe.mX >= g.mHold2X - 25 && mAbe.mX <= g.mZoneX2;
            const std::vector<s32> muds = GateShepherdTask::MudsOf(g, mWorld);
            if ((top || low) && !muds.empty() && mShepherdRuns[static_cast<s32>(i)] < 3 &&
                GateShepherdTask::Decide(g, muds, mWorld.Switch(g.mSw1), mWorld.Switch(g.mSw2)) != GateShepherdTask::Act::eDone)
            {
                mShepherdRuns[static_cast<s32>(i)]++;
                Log(std::to_string(muds.size()) + " Mudokons under him left behind the slam doors of " + std::to_string(g.mDoor1X) + "/" + std::to_string(g.mDoor2X) + ": he lets them through (" +
                    std::to_string(mShepherdRuns[static_cast<s32>(i)]) + " of 3)");
                return std::make_unique<GateShepherdTask>(static_cast<s32>(i));
            }
        }
    }
    // On the Slogs' own floor, with one bone or none lying there: another, so that they go from one to the next
    // and not for him between ("Walk down, throw down another bone for good measure"). Not the bones the plan
    // has throws for later.
    // (not while the blind ones are led over it: BlindEscortTask feeds them itself, and is lost if put aside. z7b10:
    // put aside on the floor of 980, the two blind Mudokons were split)
    if (mIsAe && mAbe.Settled() && mAbe.mMove == Move::eIdle && mRefeeds < 8 && AbeNode() >= 0 && !dynamic_cast<const FeedSlogsTask*>(mTask.get()) &&
        !dynamic_cast<const BlindEscortTask*>(mTask.get()))
    {
        s32 later = 0;
        for (std::size_t i = 1; i < mKeptPlan.size(); i++)
        {
            // (and the one a Slog's drop through a ring's trap doors is tossed over the far one with: SlogRingTask)
            later += mKeptPlan[i].rfind("Throw a bone away", 0) == 0 ? 2 : mKeptPlan[i].rfind("Throw a bone", 0) == 0 || mKeptPlan[i].rfind("Drop Slog ", 0) == 0 ? 1 : 0;
            // (past a sack on the way there are as many again)
            if (mKeptPlan[i].rfind("Get bones", 0) == 0)
            {
                break;
            }
        }
        const NavNode& at = mKnow->mNav.Nodes()[AbeNode()];
        for (const Entity& e : mWorld.mEntities)
        {
            // (AE, saving them: or on a ledge over it, about to drop down onto it: the second bone before he goes, as in
            // the guide's Terminal 4 ("throw a bone down and drop to the ground. Throw another bone so that you'll have
            // time to pull the lever and get back up"). With the one bone the four Slogs were back on him at the lever of
            // 15004, at 62, before he was.)
            const bool dropping = SavesMudokons() && !mKeptPlan.empty() && mKeptPlan[0].rfind("Cross fall ", 0) == 0 && at.mY < e.mInputs[4] - 10 && at.mY >= e.mInputs[4] - 150;
            // (and from just past the end of their stretch: the lever of 15004 at 37, past the door of 100, pulled with the
            // last bone kept, and the Slogs back on him at 45..70 as he walked back to the ledge, five times in the full run)
            const s32 beyond = SavesMudokons() ? 100 : 0;
            if (e.mKind != EntityKind::eSlog || e.mGone || e.mInputs[3] <= e.mInputs[2] || e.mHalf != at.mHalf || at.mX < e.mInputs[2] - beyond || at.mX > e.mInputs[3] + beyond ||
                (std::abs(at.mY - e.mInputs[4]) > 10 && !dropping) ||
                mWorld.mRocks <= later)
            {
                continue;
            }
            s32 lying = 0;
            for (const RockAt& bone : mWorld.mBones)
            {
                lying += bone.mX >= e.mInputs[2] && bone.mX <= e.mInputs[3] && bone.mY <= e.mInputs[4] + 10 && bone.mY >= e.mInputs[4] - 140 ? 1 : 0;
            }
            bool slogs = false;
            for (const SlogAt& slog : mWorld.mSlogs)
            {
                slogs = slogs || (slog.mX >= e.mInputs[2] - 5 && slog.mX <= e.mInputs[3] + 5 && std::abs(slog.mY - e.mInputs[4]) <= 30);
            }
            u32 aim = 0;
            s32 frames = 0;
            // (not stood in the open for it under Sligs in the background that shoot)
            bool shot = false;
            for (const SligAt& slig : mWorld.mSligs)
            {
                shot = shot || (slig.mZShoot && !slig.mPossessed && !at.mZCover && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == mKnow->mNav.CameraOf(at.mX, at.mY - 5));
            }
            // (only for the profiles that keep Mudokons alive: `any` throws it as before, its run must not change)
            const bool spareWaits = SavesMudokons() && SpareBoneWaits(lying, std::abs(at.mY - e.mInputs[4]) <= 10, PlanNode() >= 0 && mKnow->mNav.Nodes()[PlanNode()].mLine == at.mLine, PlanNode() == AbeNode());
            if (slogs && !shot && lying <= 1 && !spareWaits && Domain::BoneThrow(mKnow->mNav, AbeNode(), e.mInputs[2], e.mInputs[3], e.mInputs[4], aim, frames, nullptr, nullptr, false, &mWorld))
            {
                mRefeeds++;
                Log("on the Slogs' floor with " + std::to_string(lying) + " bone lying and " + std::to_string(mWorld.mRocks) + " in hand (" + std::to_string(later) + " for later): another");
                return std::make_unique<FeedSlogsTask>(e.mId, AbeNode(), aim);
            }
            break;
        }
    }
    // Slogs on the floor below the ledge he is on, or on his own, coming for him (loose: the stretch they were
    // fed on is behind them): another bone for them where they are. ("Throw another bone", at the Sloggie that
    // chases him back to the previous screen: the guide's Terminal 4.)
    // (nor while the blind ones are led over a Slogs' floor: BlindEscortTask feeds them itself, and is lost if put aside)
    if (mIsAe && mAbe.Settled() && mAbe.mMove == Move::eIdle && mLooseFeeds < 6 && AbeNode() >= 0 && mWorld.mRocks > 0 && !dynamic_cast<const FeedSlogsTask*>(mTask.get()) &&
        !dynamic_cast<const BlindEscortTask*>(mTask.get()))
    {
        s32 x1 = 0;
        s32 x2 = 0;
        s32 fy = 0;
        s32 count = 0;
        s32 nearest = 100000;
        for (const SlogAt& slog : mWorld.mSlogs)
        {
            const s32 under = slog.mY - mAbe.mY;
            // (AE, saving them, the Brewery: not one shut off from him by a slam door. Zulag 7's fourth Slog screen: with
            // ring #8003 pulled, the Slog behind its door at 1387 had his last bone thrown at it, and there were none
            // for the Slogs at the bottom.)
            if (mIsAe && SavesMudokons() && Domain::ShutBetween(mKnow->mNav, mWorld, slog.mX, mAbe.mX, slog.mY, mAbe.mHalfScale))
            {
                continue;
            }
            if (!slog.mAsleep && !slog.mWaking && under >= -10 && under <= 40 && std::abs(slog.mX - mAbe.mX) <= 350 && !mWorld.SlogFed(slog))
            {
                x1 = count == 0 ? slog.mX : std::min(x1, slog.mX);
                x2 = count == 0 ? slog.mX : std::max(x2, slog.mX);
                fy = slog.mY;
                count++;
                nearest = std::min(nearest, std::abs(slog.mX - mAbe.mX));
            }
        }
        bool lying = false;
        for (const RockAt& bone : mWorld.mBones)
        {
            lying = lying || (bone.mX >= x1 - 60 && bone.mX <= x2 + 60 && bone.mY <= fy + 10 && bone.mY >= fy - 140);
        }
        u32 aim = 0;
        s32 frames = 0;
        const NavNode& at = mKnow->mNav.Nodes()[AbeNode()];
        if (count > 0 && nearest <= 220 && !lying && Domain::BoneThrow(mKnow->mNav, AbeNode(), x1 - 150, x2 + 150, fy, aim, frames) && at.mY < fy + 10)
        {
            mLooseFeeds++;
            Log("Slogs loose and coming at " + std::to_string(x1) + ".." + std::to_string(x2) + " with " + std::to_string(mWorld.mRocks) + " bones in hand: another for them");
            return std::make_unique<FeedSlogsTask>(x1 - 150, x2 + 150, fy, AbeNode(), aim);
        }
    }
    if (!mAbe.Settled())
    {
        // In mid step only what can't wait: a Slig that has just woken beside him
        const bool stepping = mAbe.mMove == Move::eWalk || mAbe.mMove == Move::eSneak || mAbe.mMove == Move::eRun;
        return stepping ? MakeFlee() : nullptr;
    }
    // Slogs after him, and walls on this floor to fry them with
    if (SlogTrapTask::AnyAwake(mWorld) && mSlogTraps < 6)
    {
        SlogTrapTask::Setup setup;
        if (SlogTrapTask::Find(mKnow->mNav, mWorld, mAbe.mY, mAbe.mHalfScale, setup) && mWorld.Switch(setup.mSwitch) == 0)
        {
            mSlogTraps++;
            Log("Slogs about and electric walls on switch " + std::to_string(setup.mSwitch) + " at " + std::to_string(setup.mX1) + ".." + std::to_string(setup.mX2) + ": luring them into those");
            return std::make_unique<SlogTrapTask>(setup);
        }
    }
    // Slogs gathering behind a gate on his floor, and a Slig that can be brought to it: that shoots them
    if (mSlogGuards < 3)
    {
        SlogGuardTask::Setup setup;
        if (SlogGuardTask::Find(*this, setup))
        {
            mSlogGuards++;
            Log("Slogs behind a gate on this floor, and a Slig at " + std::to_string(setup.mSligX) + "," + std::to_string(setup.mSligY) + " that a teleporter at " + std::to_string(setup.mPlateX) + " brings here: taking it over to shoot them");
            return std::make_unique<SlogGuardTask>(setup);
        }
    }
    // A flying Slig that is coming, or is where he has to go: into an invisible zone, if one is near on this
    // floor, and there until it has gone by and is behind him. (It only sees what is on its screen, in front of
    // it and not in such a zone: FlyingSlig::CanChase.)
    if (mFlierDash)
    {
        bool here = false;
        for (const FlierAt& flier : mWorld.mFliers)
        {
            here = here || mKnow->mNav.CameraOf(flier.mX, flier.mY) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5);
        }
        mFlierDash = here;
    }
    // (AE: not for Mudokons worked from under their floor, which keeps out of their sight itself, by what each one sees
    // from where it is: the Mines' path 7, where the two of camera 12 never leave and the way to the next thing is
    // under their track all along, so this held him in the shadow at 1812,640 for good)
    const WorkTogetherTask* together = dynamic_cast<const WorkTogetherTask*>(mTask.get());
    // (AE, saving them, Zulag 2: not from the flying Sligs a spawner let out, which chase him left to where he takes one over:
    // "pull the lever and run left from the flying Sligs, jumping over the mines". A hide in the shadows by the mines held him
    // at 2712 and 2737, their grenades set the mines off under them, and both were lost, or he was. On at a run instead.)
    const bool zulag2Run = Zulag2Chase();
    if (zulag2Run)
    {
        RunFor(20);
    }
    if (!zulag2Run && !mWorld.mFliers.empty() && !mFlierDash && AbeNode() != mFlierTimedNode && !(mIsAe && together && together->MindsFliers()) && FlierThreat() && mFlierHides < 40)
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 node = AbeNode();
        // (AE, saving them: not where hides have ended three times with it never gone by: the plan is gone on with, and
        // what that comes to is dealt with as deaths are. The Barracks' path 14: in the zone at 1662,1500 with Lever#4002
        // to pull, a hide begun every 4000 frames for 3.2 million frames, never STUCK, nec/smg30.)
        const bool hideSpent = mIsAe && SavesMudokons() && node >= 0 && mHideFails[{mAbe.mLevel * 1000 + mAbe.mPath, node}] >= 3;
        if (node >= 0 && nav.Nodes()[node].mHidden && !hideSpent)
        {
            return std::make_unique<HideTask>();
        }
        const NavGraph* graph = &nav;
        const auto shadow = [graph](s32 n)
        {
            return graph->Nodes()[n].mHidden;
        };
        std::vector<s32> way;
        if (ShadowNear(node, 40, &way, nullptr))
        {
            mFlierHides++;
            Log("a flying Slig is about at " + std::to_string(mWorld.mFliers[0].mX) + "," + std::to_string(mWorld.mFliers[0].mY) + " (" + mFlierWhy + "): into the invisible zone " + std::to_string(way.size()) + " cells off until it has gone by");
            return std::make_unique<GoToTask>("into an invisible zone", shadow);
        }
    }
    if (std::unique_ptr<Task> flee = MakeFlee())
    {
        // (AO: a stock-up turned back by a Slig awake on the way counts as one that killed him: after kStockDeaths it is
        // given up. The Rupture Farms return's hub: the way to lever 140's boom machine went past the Slig of 1364, the
        // reflex took him off its floor, and the stock-up sent him back, every 132 frames with no death to end it.)
        if (!mIsAe && mStockGoal)
        {
            mStockDeaths[mAbe.mLevel * 1000 + mAbe.mPath]++;
        }
        // (AO: and any step of a plan the reflex has turned him back from kFleeTurns times in this path is given up, so
        // that the plan changes. The hub's "Cross walk 1264,316->615,319" was taken again after each run off the floor of
        // the Slig of 1364, with no death to end it.)
        NoteFleeTurn();
        return flee;
    }
    // Sligs awake on his screen, all of them on another level than his (they can't see him there), and no
    // security orb: one is taken over from where he stands, shoots the rest and bursts. Left alone they shoot
    // out of the screen at him as soon as he is in front of them at full size.
    // (not a Slig he has called for a lock: that one is the task's to take over and keep)
    const bool perPath = mIsAe && SavesMudokons();
    s32& perchKills = perPath ? mPerchKillsIn[mAbe.mLevel * 1000 + mAbe.mPath] : mPerchKills;
    if (perchKills < 6 && !dynamic_cast<const SligLockTask*>(mTask.get()) && !dynamic_cast<const SligCallTask*>(mTask.get()))
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
        // (not with the power to go unseen in hand or on its way: the chant would spend that and take no Slig. Nor
        // unseen: that time is for what the plan has him do unseen.)
        // (AE only: in AO's Rupture Farms the chant took no Slig and he stood in it for 800 frames)
        bool can = mIsAe && mAbe.mMove == Move::eIdle && !mWorld.mInvisCharge && !mWorld.mInvisComing && !mWorld.mInvisible;
        // (AE, saving Mudokons: nor where the plan takes a Slig over to walk it onto a mine, Domain's take-over onto a mine:
        // burst from here, the mine stays, and what is behind it with it. The Mines' path 2, Secret 4, the Slig of 3637,1680.)
        can = can && !(SavesMudokons() && mPlanText.find("and walk it onto Mine#") != std::string::npos);
        // (AE, saving them, in FeeCo: nor at one lured into a drill, on its way to it: FeeCo's lobby, Secret 26, Slig#23005
        // came after him onto the screen of the drill of 1762 and stood under him at 1812; the chant turned it back off the
        // screen, not taken over, and the lure began again, for ever)
        can = can && !(SavesMudokons() && mWorld.mFeeco && mPlanText.find("into the drill") != std::string::npos);
        for (const Entity& e : mWorld.mEntities)
        {
            can = can && !(e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
        }
        s32 below = 0;
        for (const SligAt& slig : mWorld.mSligs)
        {
            if (slig.mPossessed || nav.CameraOf(slig.mX, slig.mY - 5) != cam)
            {
                continue;
            }
            if (slig.mHalf != mAbe.mHalfScale)
            {
                continue;
            }
            // (a chant wakes one that sleeps, and one on his own level sees him)
            can = can && !slig.mAsleep && std::abs(slig.mY - mAbe.mY) > (mAbe.mHalfScale ? 35 : 45);
            // (nor one on a beat that goes on off the screen, that panics: at the chant it runs, off the screen
            // and back, and is never on it long enough to be taken. The Barracks' path 7: three chants under the
            // Slig of 1012 to 1262, 200 frames each, and it ran its beat at 6 a frame for as long after. One
            // that has come after him off its beat is taken: the Mines' path 10, at 2683,599.)
            if (slig.mPanics && slig.mBeatMax > slig.mBeatMin && slig.mX >= slig.mBeatMin && slig.mX <= slig.mBeatMax)
            {
                const s32 cell = NavGraph::GridStep(slig.mHalf);
                can = can && nav.CameraOf(slig.mBeatMin + 2 * cell, slig.mY - 5) == cam && nav.CameraOf(slig.mBeatMax - 2 * cell, slig.mY - 5) == cam;
            }
            below++;
        }
        // (not with a Glukkon about: the chant takes that, and the Sligs are its to order. The Executive Office of
        // Bonewerkz: four hundred frames of chant for a Slig, in Director Phleg all the while.)
        if (can && below > 0 && mWorld.mGlukkons.empty())
        {
            perchKills++;
            Log(std::to_string(below) + " Slig(s) awake on this screen and none on Abe's level: taking one over from here");
            return ClearSligTask::Ambush();
        }
    }
    // Wired Mudokons follow on their own and laugh, which wakes Sligs: a slap sorts them out, where the gas that
    // did it isn't on the screen (it would wire them again) and no sleeping Slig is there to hear it
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind == EntityKind::eLaughingGas && e.mCamera == mAbe.mCamera && mWorld.Switch(e.mSwitch))
        {
            return nullptr;
        }
    }
    for (const SligAt& slig : mWorld.Threats())
    {
        if (slig.mAsleep && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5))
        {
            return nullptr;
        }
    }
    // (nor with a flying Slig about within two screens: the slaps are a second each stood still under it. The
    // Barracks' path 14: bombed at 1487,1500 sorting out the two the slam door at 1589 let through.)
    for (const FlierAt& f : mWorld.mFliers)
    {
        if (f.mHalf == mAbe.mHalfScale && std::abs(f.mX - mAbe.mX) < 750 && std::abs(f.mY - mAbe.mY) < 300)
        {
            return nullptr;
        }
    }
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && e.mMood == MudMood::eWired && e.mHalf == mAbe.mHalfScale && std::abs(e.mLiveY - mAbe.mY) < 20 && mReflexTries[e.mId] < 3)
        {
            // (the slap lands on the first of those stood together in the cell ahead (Abe::Motion_62_Punch), the same one every time:
            // RecruitTask steps on and lets them settle apart first, wherever it is: Zulag 13's five, Mines 1's two followers)
            // (AE, saving them: nor one he has no way to. The Barracks' path 14: #3006 on its ledge at 512,1380 behind the
            // trap door of 212, he at 487,1380: "no route" nine times in a frame, and the flying Slig's burst at orb #5001 was
            // never done; the four of portal #5002 were lost. nec/f_m3)
            if (SavesMudokons() && !WiredInReach(mKnow->mNav, AbeNode(), e.mLiveX, e.mLiveY, e.mHalf, EdgeCostFn()))
            {
                continue;
            }
            mReflexTries[e.mId]++;
            Log("a wired Mudokon is tagging along: Mudokon#" + std::to_string(e.mId));
            return std::make_unique<RecruitTask>(e.mId, true);
        }
    }
    return nullptr;
}

bool Bot::WiredInReach(const NavGraph& nav, s32 from, s32 mudX, s32 mudY, bool half, const NavGraph::EdgeCost& cost)
{
    if (from < 0)
    {
        return false;
    }
    // (its own cell: RecruitTask's goal cell is the Mudokon's, and the cell beside it with no edge to it is no way there)
    const s32 at = nav.NodeAt(mudX, mudY, half, 10);
    std::vector<s32> way;
    return at >= 0 && (at == from || nav.FindPath(from, at, cost, way));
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

} // namespace Bot
