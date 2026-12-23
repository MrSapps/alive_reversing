#pragma once

#include "Pilot.hpp"
#include "Domain.hpp"
#include "FollowBelow.hpp"
#include "OpenPiece.hpp"
#include "World.hpp"
#include "ZCrossing.hpp"
#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string>

namespace Bot {

class Bot;

struct TaskStep final
{
    enum class Kind : u8
    {
        ePrim,
        eDone,
        eFailed,
    };
    Kind mKind = Kind::eDone;
    Prim mPrim;
    std::string mWhy;
    // What mWhy is, by its beginning (kept when a step is passed on as it is), and what it says anywhere in it (FailFlag: kept
    // by a failure that wraps another's)
    FailWhy mFail = FailWhy::eOther;
    u32 mFlags = 0;

    static TaskStep Do(const Prim& prim)
    {
        TaskStep s;
        s.mKind = Kind::ePrim;
        s.mPrim = prim;
        return s;
    }
    static TaskStep Done()
    {
        return {};
    }
    static TaskStep Failed(const std::string& why, FailWhy fail = FailWhy::eOther, u32 flags = 0)
    {
        TaskStep s;
        s.mKind = Kind::eFailed;
        s.mWhy = why;
        s.mFail = fail;
        s.mFlags = flags;
        return s;
    }
    // A failure whose text has another's in it: it says what that one did
    static TaskStep Failed(const std::string& why, const TaskStep& inner)
    {
        return Failed(why, FailWhy::eOther, inner.mFlags);
    }
    // The same failure, as it is
    static TaskStep Failed(const TaskStep& inner)
    {
        TaskStep s = inner;
        s.mKind = Kind::eFailed;
        return s;
    }
};

// What a way not found says when a lift away from a stop on the frontier is in the way (Bot: held until the lifts move)
static const char kLiftAway[] = " (a lift is away)";

// One action of a plan, carried out a Prim at a time. Next is asked whenever Abe has finished the last Prim: it
// looks at the world as it is then, so a task can be started again from anywhere after a rewind.
class Task
{
public:
    virtual ~Task() = default;
    virtual std::string Name() const = 0;
    // lastFailed: why the Prim it gave last failed, or empty
    virtual TaskStep Next(Bot& bot, const std::string& lastFailed) = 0;
    // Asked every frame while a Prim of its is under way: true stops that Prim there and then, so that Next is asked
    // again at once (something that won't wait for the walk to end)
    virtual bool CutsIn(Bot& /*bot*/)
    {
        return false;
    }

    // The frame it was first asked for a step (Bot::kTaskFrames), once it has been
    bool mTimed = false;
    u32 mBegan = 0;
};

class GoToTask;

// A flying Slig that goes round and round its track: where it was each frame, and from that where it will be.
// (It turns corners and waits at ends, so where it is going now says little about where it is half a second on;
// but left alone it does the same round again, to the pixel.)
class FlierWatch final
{
public:
    // Every frame, with the one watched (nullptr: not to be seen, and what was seen is forgotten)
    void See(s32 frame, const FlierAt* flier);
    // Where it is and faces `ahead` frames on. False while it has not been seen to do a round twice.
    bool Ahead(s32 ahead, s32& x, s32& y, bool& left) const;

private:
    struct Seen final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mLeft = false;
    };
    std::vector<Seen> mSeen;
    s32 mFrame = -1;
};

// The map's flying Sligs that go round a track, each on its own (FlierAt::mEntity): what was seen of each, with frames
// missed or not, gives where it is so many frames on: where it went on from last time it went as it goes now (Period),
// and the length of its usual round. Seen further off than it flies in the time, what was seen of it before is let go;
// back to an earlier frame (a rewind), what was seen after it. The Mines' path 7: the one of camera 12 goes round in
// 302 or 303 frames, or some 460 when it stops on the way.
class FlierClock final
{
public:
    // Whenever it can, with the flying Sligs there are now (a frame earlier than the last: the game went back)
    void See(s32 frame, const std::vector<FlierAt>& fliers);
    // All of it let go (another path)
    void Clear()
    {
        mSeen.clear();
        mRound.clear();
        mPeriod.clear();
        mLast = -1;
    }
    // Where that one is at frame (now or later): false while its round isn't known
    bool At(u32 entity, s32 frame, s32& x, s32& y, bool& left) const;
    // The length of its round as now seen, or 0
    s32 Round(u32 entity) const;

    struct Seen final
    {
        s32 mFrame = 0;
        s32 mX = 0;
        s32 mY = 0;
        bool mLeft = false;
    };
    // The round of what was seen (in frame order), from the last 200 frames of it: 0 if none fits
    static s32 RoundOf(const std::vector<Seen>& seen);

    // Where it was matched to where it was before, a round or more back: the frames from then to now (0: no match)
    s32 Period(u32 entity) const;

private:
    static const Seen* Find(const std::vector<Seen>& seen, s32 frame);
    static bool Sample(const std::vector<Seen>& all, s32 frame, Seen& out);
    mutable std::map<u32, std::pair<s32, s32>> mPeriod;
    std::map<u32, std::vector<Seen>> mSeen;
    // (each one's round, and the frame it was found at)
    mutable std::map<u32, std::pair<s32, s32>> mRound;
    s32 mLast = -1;
};

// Turn a UXB off: crouch a cell from it, facing it, and slap it as its light turns green
class DisarmTask final : public Task
{
public:
    // stand: the cell to do it from (-1: either side of it)
    DisarmTask(s32 x, s32 y, bool half, s32 stand = -1)
        : mX(x)
        , mY(y)
        , mHalf(half)
        , mStand(stand)
    {
    }
    ~DisarmTask() override;
    std::string Name() const override
    {
        return std::string(mArm ? "Arm" : "Disarm") + " the UXB at " + std::to_string(mX);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The UXB (still on) that a hop from fromX to toX goes over, or null
    static const UxbAt* Under(const World& world, s32 fromX, s32 toX, s32 y, bool half);
    // The first UXB (still on) that a hop or running jump among the first 40 edges of a way goes over, or null
    static const UxbAt* OnWay(const World& world, const NavGraph& nav, const std::vector<s32>& path);
    // Turn on one that is off instead (a trap for a Slig that walks over it)
    void Arm()
    {
        mArm = true;
    }
    // (armed for a Greeter: stayed by, not rolled off the floor as for a Slig)
    void ArmStay()
    {
        mArm = true;
        mArmStay = true;
    }
    bool Arming() const
    {
        return mArm;
    }

private:
    s32 mX;
    s32 mY;
    bool mHalf;
    s32 mStand;
    bool mArm = false;
    bool mArmStay = false;
    s32 mArmWaits = 0;
    s32 mRollOffs = 0;
    std::unique_ptr<GoToTask> mGo;
    bool mWasGreen = true;
    // AO: the frame its light was last seen to go green (0: not seen), looked at on every turn
    u32 mGreenAt = 0;
    s32 mFrames = 0;
    s32 mSlaps = 0;
    s32 mBeamWaits = 0;
    // AE, saving them: done from a trap door beside it that a zone opens by turns (Domain::ZoneCycled): rolled onto it from
    // the cell before it as it shuts, slapped, and rolled on over the UXB before it opens again. DoorNext: its step, or
    // none (mKind eFailed with no text) when this isn't such a door.
    bool DoorNext(Bot& bot, const UxbAt& uxb, TaskStep& out);
    // AO: a UXB in sight of an awake Slig's beat (BeatWayTask::Guarded): done from the shadow nearest it, out of it only in the
    // frames the Slig's back is turned for the whole job there and back (BeatWayTask::SlapPoses, Unshot), and back in it after.
    // True when it gave the step. The Scrabanian Temple's path 1, UXB#7005 on Slig#7000's beat: "Wait for the Slig to go to the
    // left then lower down into the shadows ... disarm it and quickly roll right".
    bool GuardNext(Bot& bot, const UxbAt& uxb, TaskStep& out);
    // 1: guarded, 0: not (or given up), -1: not looked at yet
    s32 mGuard = -1;
    // The shadow cell he waits in, and whether he is out of it for the job
    s32 mWait = -1;
    bool mOut = false;
    s32 mGuardWaits = 0;
    s32 mWayTries = 0;
    s32 mBackFrames = 0;
    s32 mAborts = 0;
    std::unique_ptr<Task> mWay;
    // (the frame its light was last seen to go green, AE, for the door's window; the frame the roll onto it began; the
    // windows waited out)
    u32 mDoorGreenAt = 0;
    bool mDoorWasGreen = false;
    u32 mDoorRollAt = 0;
    s32 mDoorWaits = 0;
    bool mDoorOn = false;
    bool mDoorBack = false;
};

// AE: a Greeter blown up on a UXB it is kept from by nothing (Domain::GreeterUxb): hung from the ledge over the UXB till
// the Greeter's beam is on him, and up: it comes after him, onto the bomb
class GreeterLureTask final : public Task
{
public:
    GreeterLureTask(u32 greeter, s32 ledge, s32 uxbX)
        : mGreeter(greeter)
        , mLedge(ledge)
        , mUxbX(uxbX)
    {
    }
    ~GreeterLureTask() override;
    std::string Name() const override
    {
        return "Lure Greeter#" + std::to_string(mGreeter) + " onto the UXB at " + std::to_string(mUxbX);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mGreeter;
    s32 mLedge;
    s32 mUxbX;
    std::unique_ptr<GoToTask> mGo;
    s32 mWaits = 0;
    s32 mHangs = 0;
    s32 mAfter = 0;
    bool mHung = false;
};

// AO, saving them: floors swapped with a Slig that comes after him (Domain::SwapSpotOf). To a run's length short of the
// take-off of the running jump mEdge, the jump, which catches the hoist under the end of the Slig's ledge, and hung there for
// as long as the Slig is seen on its ledge. Seen lower than the ledge (falling off its end, or down), up at once: it turns to
// him where it lands and shoots him hung over its floor some 44 frames on (measured). Done stood on the ledge with the Slig
// down. What it is told by is where the Slig is, each frame; nothing is counted but the wait it gives up after.
class SwapFloorsTask final : public Task
{
public:
    // way: the task that takes him to StartOf first, if not the plain way there
    SwapFloorsTask(u32 slig, s32 edge, std::unique_ptr<Task> way = nullptr)
        : mSlig(slig)
        , mEdge(edge)
        , mWay(std::move(way))
    {
    }
    u32 Slig() const
    {
        return mSlig;
    }
    // The cell the run at the hoist starts from: a full run short of the jump's take-off, or as far back as its floor goes
    static s32 StartOf(const NavGraph& nav, s32 edge);
    ~SwapFloorsTask() override;
    std::string Name() const override
    {
        return "Swap floors with Slig#" + std::to_string(mSlig);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The longest he hangs with the Slig still up on its ledge
    static constexpr s32 kHangFrames = 1200;

private:
    u32 mSlig;
    s32 mEdge;
    std::unique_ptr<Task> mWay;
    std::unique_ptr<GoToTask> mGo;
    s32 mWaits = 0;
    s32 mJumps = 0;
    s32 mUps = 0;
    bool mHung = false;
};

// Ring the bells (Domain::ChimeLocks): at the cell mAt on their screen, chant until he is in them, ring the notes of
// their code one by one, and wait for their switch
class BellsTask final : public Task
{
public:
    BellsTask(u32 lock, s32 at)
        : mLock(lock)
        , mAt(at)
    {
    }
    ~BellsTask() override;
    std::string Name() const override
    {
        return "Ring the bells of ChimeLock #" + std::to_string(mLock);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLock;
    s32 mAt;
    std::unique_ptr<GoToTask> mGo;
    bool mThere = false;
    s32 mChants = 0;
    // The notes still to ring, and whether they have been started on
    std::vector<u32> mRing;
    bool mRung = false;
    s32 mWaits = 0;
};

// Say a sentry's password back to it (Domain::Sentries): at the cell mAt out of its reach, wait for it to listen,
// say it word by word, and wait for it to be gone
// To the cell `at`, on a rock lying there, and down: he has it (Domain: ePickUp)
class PickUpTask final : public Task
{
public:
    explicit PickUpTask(s32 at)
        : mAt(at)
    {
    }
    ~PickUpTask() override;
    std::string Name() const override
    {
        return "Pick up the rock at cell " + std::to_string(mAt);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mAt;
    std::unique_ptr<GoToTask> mGo;
    s32 mRocksBefore = -1;
    s32 mTries = 0;
    // AO: the cell beside a rock under a low ceiling it is picked up from (-2: not looked for yet)
    s32 mBeside = -2;
};

// AO: with bees after him, to the cell `at` past the beast eating honey `honey`, at a run: they set upon it, and it gives
// the honey up (Domain: eLeadBees)
class LeadBeesTask final : public Task
{
public:
    LeadBeesTask(u32 honey, s32 at)
        : mHoney(honey)
        , mAt(at)
    {
    }
    ~LeadBeesTask() override;
    std::string Name() const override
    {
        return "Lead the bees past the beast at Honey#" + std::to_string(mHoney);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mHoney;
    s32 mAt;
    std::unique_ptr<GoToTask> mGo;
    s32 mWaits = 0;
};

// AO: a rock thrown from a cell at a honey sack hung over honey the beast eats, and off that screen at a run from the bees
// that come out of it: they set upon the beast on their way, and it gives the honey up (Domain: eKnockSack). Paramonia's
// path 2: "Toss a rock into the bee hive then run to the right".
class KnockSackTask final : public Task
{
public:
    // throw: ThrowSpot::Kind * 2, + 1 facing left
    KnockSackTask(u32 sack, s32 at, s32 throwKind)
        : mSack(sack)
        , mAt(at)
        , mThrow(throwKind)
    {
    }
    ~KnockSackTask() override;
    std::string Name() const override
    {
        return "Knock down HoneySack#" + std::to_string(mSack);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSack;
    s32 mAt;
    s32 mThrow;
    std::unique_ptr<GoToTask> mGo;
    // 0 getting there, 1 the rock in hand, 2 thrown, 3 off at a run, 4 waiting the bees out
    s32 mPhase = 0;
    s32 mWaits = 0;
};

// AO: meat thrown from the cell at to draw a Paramite off the corner of its floor, and until it is after it
// (Domain: eMeatCorner, World::ParamiteCornerSwitch)
class MeatCornerTask final : public Task
{
public:
    // throw: ThrowSpot::Kind * 2, + 1 facing left; from bit 8 up the side of the corner
    MeatCornerTask(u32 paramite, s32 at, u32 throwKind)
        : mParamite(paramite)
        , mAt(at)
        , mThrow(throwKind)
    {
    }
    ~MeatCornerTask() override;
    std::string Name() const override
    {
        return "Meat to draw Paramite#" + std::to_string(mParamite) + " off its corner";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mParamite;
    s32 mAt;
    u32 mThrow;
    std::unique_ptr<GoToTask> mGo;
    // 0 getting there, 1 the meat in hand, 2 thrown, 3 until it is after it
    s32 mPhase = 0;
    s32 mWaits = 0;
};

// AO: onto the plate that lets a rolling ball go, from the cell before it, and at a run ahead of the ball to the hoist up of
// the edge up, let go to slide to a stop at its foot and up it (Domain: eRollBall)
class RollBallTask final : public Task
{
public:
    RollBallTask(u32 ball, s32 up, s32 before)
        : mBall(ball)
        , mUp(up)
        , mBefore(before)
    {
    }
    ~RollBallTask() override;
    std::string Name() const override
    {
        return "Set off RollingBall#" + std::to_string(mBall);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mBall;
    s32 mUp;
    s32 mBefore;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the cell before the plate, 1 onto the plate, 2 away, 3 up
    s32 mPhase = 0;
    s32 mWaits = 0;
};

// AO: from the cell at, meat thrown over the screen's edge onto the floor of the Paramites by the hoist up of edge up, and
// at a run past them as they eat to that hoist, and up it (Domain: eMeatDash)
class MeatDashTask final : public Task
{
public:
    // throw: ThrowSpot::Kind * 2, + 1 facing left
    MeatDashTask(s32 at, s32 up, u32 throwKind)
        : mAt(at)
        , mUp(up)
        , mThrow(throwKind)
    {
    }
    ~MeatDashTask() override;
    std::string Name() const override
    {
        return "Meat over to the Paramites and up the hoist";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mAt;
    s32 mUp;
    u32 mThrow;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the cell, 1 the throw, 2 till it is gone, 3 the run and up
    s32 mPhase = 0;
    s32 mWaits = 0;
};

class UseTask;

// AO: from the cell at by a lever, meat thrown under the thing it drops, and the lever pulled as a Paramite eats there
// (Domain: eSmashParamite)
class SmashParamiteTask final : public Task
{
public:
    // throw: ThrowSpot::Kind * 2, + 1 facing left
    SmashParamiteTask(u32 lever, u32 paramite, s32 at, u32 throwKind)
        : mLever(lever)
        , mParamite(paramite)
        , mAt(at)
        , mThrow(throwKind)
    {
    }
    ~SmashParamiteTask() override;
    std::string Name() const override
    {
        return "Flatten Paramite#" + std::to_string(mParamite) + " with Lever#" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    u32 mParamite;
    s32 mAt;
    u32 mThrow;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
    // 0 getting there, 1 the meat in hand, 2 thrown, 3 until it eats under the dropper, 4 the lever
    s32 mPhase = 0;
    s32 mWaits = 0;
};

// AO's ring Mudokon (EntityKind::eRingMud): from the cell at beside it, hello, and its code said back as it sings it (or
// as it wants it): it gives him the ring, or pulls its lever (Domain: eRingMud)
// AE, the Brewery: to the cell mAt on the screen of ring giver Mudokon mMud, hello, and wait for the healing ring
// (Mudokon.cpp's Brain_0_GiveRings: on its screen, Abe with no ring, a hello: "Say "Hi" to get a chant ring")
class HealRingTask final : public Task
{
public:
    HealRingTask(u32 mud, s32 at)
        : mMud(mud)
        , mAt(at)
    {
    }
    ~HealRingTask() override;
    std::string Name() const override
    {
        return "Get the healing ring from Mudokon#" + std::to_string(mMud);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mMud;
    s32 mAt;
    std::unique_ptr<GoToTask> mGo;
    s32 mHellos = 0;
    s32 mWaits = 0;
};

class RingMudTask final : public Task
{
public:
    RingMudTask(u32 mud, s32 at)
        : mMud(mud)
        , mAt(at)
    {
    }
    ~RingMudTask() override;
    std::string Name() const override
    {
        return "Give the code to RingMud #" + std::to_string(mMud);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // With a mine going round: the code is begun only once the time the mine leaves him has been enough for all of it
    // (need) kSteadyCalls times running, counted in clearRun. Its stops' waits make that jump about: Scrabania's path 9 on
    // seed 2, 63 frames, then 199 for one frame as it was seen to stop, then 66: the code begun on the 199, the mine had him
    // after it, six times over, aosa/br2.
    static bool BeginsCode(s32& clearRun, s32 clear, s32 need);
    static constexpr s32 kSteadyCalls = 3;

private:
    u32 mMud;
    s32 mAt;
    std::unique_ptr<GoToTask> mGo;
    std::vector<u32> mSay;
    s32 mClearRun = 0;
    bool mSaid = false;
    // The first word of the code said: the rest go on at once
    bool mSaying = false;
    s32 mWaits = 0;
    s32 mHellos = 0;
    s32 mHelloAt = -1000;
    s32 mAfter = 0;
    // Where he keeps out of the way of a mine that comes by (-1: none)
    s32 mRefuge = -1;
    // (and rolled to, under the mine)
    bool mRefugeRolled = false;
};

class PasswordTask final : public Task
{
public:
    PasswordTask(u32 sentry, s32 at)
        : mSentry(sentry)
        , mAt(at)
    {
    }
    ~PasswordTask() override;
    std::string Name() const override
    {
        return "Say the password to Sentry #" + std::to_string(mSentry);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSentry;
    s32 mAt;
    std::unique_ptr<GoToTask> mGo;
    bool mThere = false;
    // The words still to say, and whether it has stopped listening since they were said (then it gives the password
    // again, and it is said again)
    std::vector<u32> mSay;
    bool mSaid = false;
    bool mHeard = false;
    s32 mWaits = 0;
    s32 mTries = 0;
};

// Lure a Slog onto a mine (Domain::SlogMines): from the cell mBait on its screen a word that sets it after him, then a
// running jump over the mine and away (Domain::MineJump), and wait for the blast
class SlogMineTask final : public Task
{
public:
    SlogMineTask(u32 slog, u32 mine, s32 bait)
        : mSlog(slog)
        , mMine(mine)
        , mBait(bait)
    {
    }
    ~SlogMineTask() override;
    std::string Name() const override
    {
        return "Lure Slog #" + std::to_string(mSlog) + " onto Mine #" + std::to_string(mMine);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The mine it is lured onto: a Slog after him with that mine between it and him is the lure working
    u32 Mine() const
    {
        return mMine;
    }

private:
    u32 mSlog;
    u32 mMine;
    s32 mBait;
    std::unique_ptr<GoToTask> mGo;
    // 0 on the way to the cell, 1 the word said, 2 the jump made; AO, called from a floor over its own: 3 the chant made,
    // on the way down past the mine to the cell out of its blast
    s32 mPhase = 0;
    s32 mWaits = 0;
    // AO: frames stayed crouched since the mine went up (phase 3)
    s32 mAfterBlast = 0;
    // AO, run past by a ledge (Domain::SlogMineLedge), phases 10 on: the Slog's motion the step before, to see a leap of
    // its begin
    s32 mSlogMotion = -1;
    Domain::SlogLedge mLedge;
    s32 mLedgeDir = 0;
    TaskStep NextLedge(Bot& bot, const Domain::SlogLedge& ledge, const Entity& mine, s32 dir, const std::string& lastFailed);
};

// AO: "hello" to a Slig that walks toward a drop past its beat's end (Domain::Builder::GreetOffs), from the cell mCell on another floor
// of that end's screen: pressed as it walks, 55..75 px short of where it stops, with no other Slig awake on the screen; it answers and
// walks on off its floor's end. A word it doesn't answer (it stops as always) waits for the next pass; three fail the task.
class GreetOffTask final : public Task
{
public:
    GreetOffTask(u32 slig, s32 cell, s32 dir)
        : mSlig(slig)
        , mCell(cell)
        , mDir(dir)
    {
    }
    ~GreetOffTask() override;
    std::string Name() const override
    {
        return "Greet Slig #" + std::to_string(mSlig) + " off its floor's end";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Whether the word is said now: the Slig walks toward the drop (dir), faces it, on the screen cam, 55..75 px short of the end of
    // its beat, and no other Slig of the list is awake on that screen
    static bool PressNow(const NavGraph& nav, const SligAt& slig, bool moving, s32 dir, s32 end, s32 cam, const std::vector<SligAt>& all);
    static constexpr s32 kShortMin = 55;
    static constexpr s32 kShortMax = 75;
    static constexpr s32 kMaxWords = 3;
    // (AO) The frames he is on the cell's screen with no other Slig level with it there: up to it from a hang (hoist up, 83 and a few), from
    // the word to the Slig gone (43, measured), and down to the hang again (hoist down, 45 and a few). The word is said only with the
    // frames after it to leave in, and the climb begun only when the Sligs level with the cell are off its screen from the climb to the
    // word (it is said as the greeted Slig walks by 65 short of its stop) and the frames after it, and those level with the hang are off
    // theirs for the climb.
    static constexpr s32 kUpFrames = 95;
    static constexpr s32 kAnswerFrames = 50;
    static constexpr s32 kLeaveFrames = 55;
    static constexpr s32 kMaxWaits = 6000;
    // Whether the others level with the cell, by their tracks, leave him enough frames: the Sligs of the list but `except`, awake, on the
    // cell's floor (the same scale, within 30 up or down), are none of them on its screen for `need` frames
    static bool Room(const NavGraph& nav, const std::vector<SligAt>& sligs, u32 except, s32 cell, s32 need);
    // Whether he is out of the hang on the errand (from the climb to the way down, till he hangs again): timed by the tracks, and not to be
    // run from by the ambush flee, which turns the Slig and drops him off the platform. The Stock Yards' path 1: up at 5635 with Slig#8006
    // walking off 173 px away, the run from it ended the plan.
    static bool ExposedWhen(bool climbing, bool there, bool descending)
    {
        return climbing || there || descending;
    }
    bool Exposed() const
    {
        return ExposedWhen(mClimbing, mThere, mDescend);
    }

private:
    bool mClimbing = false;
    u32 mSlig;
    s32 mCell;
    s32 mDir;
    // Where the hoist down from the cell ends, hung under the floor it comes up from
    s32 mHome = -1;
    bool mDescend = false;
    s32 mWaits = 0;
    // Where each Slig was last seen and the frame it came there, for how long it has stood
    std::map<u32, std::pair<s32, s32>> mStoodAt;
    std::unique_ptr<GoToTask> mGo;
    bool mThere = false;
    s32 mLastX = -100000;
    s32 mWords = 0;
    // 0 watching for the pass, else the frame the word was said at
    u32 mSaidAt = 0;
    s32 mStartY = 0;
};

// Jump into a rock sack and pick up the rocks that fall out
// AO: a rock sack that hangs past the end of a floor, over a drop (Domain's RockSackThing): to the cell the hop (or running
// jump) mEdge sets off from, and that jump through it. The rock that comes out falls to the floor below, to be picked up.
class SackHopTask final : public Task
{
public:
    // throwAway: no hop, a rock in hand thrown down off the end the hop sets off from instead, so that the sack gives again
    explicit SackHopTask(s32 edge, bool throwAway = false)
        : mEdge(edge)
        , mThrowAway(throwAway)
    {
    }
    ~SackHopTask() override;
    std::string Name() const override
    {
        return "Hop into the rock sack by edge " + std::to_string(mEdge);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mEdge = -1;
    bool mThrowAway = false;
    s32 mRocksBefore = -1;
    std::unique_ptr<GoToTask> mGo;
    s32 mGoes = 0;
    bool mHopped = false;
    s32 mFrames = 0;
    s32 mBombWaits = 0;
    // AO, with flying mines about: a cell back along the floor no mine comes to (-2: not looked for), the walks from it to
    // where the hop sets off and the hop, and whether he has set off from it
    s32 mSafe = -2;
    std::vector<s32> mWay;
    bool mCommitted = false;
};

class GetRocksTask final : public Task
{
public:
    explicit GetRocksTask(u32 sack)
        : mSack(sack)
    {
    }
    ~GetRocksTask() override;
    std::string Name() const override
    {
        return "Get rocks #" + std::to_string(mSack);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // AE, saving them: a sack gives nothing while a rock or bone of his is out of his hands (RockSack::VUpdate:
    // gThrowableArray's count), for 600 frames at most (one out can stay out for good, World::mAeOutFor). Waited out
    // at the sack. Not a boom machine.
    // AO: the bird portal (index in the nav's features) to chant open before the sack is had, or -1: one on his screen
    // whose doves still wait, not open, which a claw there would zap the chant for once he holds what the sack gives
    // (GoToTask::ClawScattersThrowables), and which the plan crosses later (portalLater). He holds none yet and stands out
    // of its doves' reach. Rupture Farms' path 15: the boom machine on the ledge of 8757,694 over the portal of 8761, the
    // way back through it next.
    // (notOpen: any not open, its doves seen or not: just come onto its screen, they are not seen yet)
    static s32 PortalBeforeSack(const World& world, const NavGraph& nav, const AbeState& abe, bool portalLater, bool notOpen = false);
    static bool WaitsForWhatIsOut(bool isAe, bool saves, const World& world, const Entity& sack);
    // (AE, saving them) A bone or rock r lies on a floor a Slog is awake on (within 30 in y, 400 in x) that no slam door
    // shuts off from it: it is what he threw, which the Slog eats
    static bool SlogBy(const NavGraph& nav, const World& world, s32 x, s32 y, bool half);

private:
    // A boom machine's button has been pressed with a Slig about: off its screen first
    bool mRetreat = false;
    // At a boom machine a Slig guards: in the shadow by it until the Slig turns its back, then out
    bool mPrimed = false;
    bool mHid = false;
    bool mGuardSeen = false;
    bool mGuardAway = false;
    s32 mHidFrames = 0;
    // Where that shadow is, to go back into once the button is pressed
    s32 mHideX = 0;
    // Out of it again for the grenade: whether he has left, and the watch on the Slig's back until he does
    bool mOut = false;
    bool mOutSeen = false;
    bool mOutAway = false;
    s32 mOutFrames = 0;
    s32 mRetreatX = 0;
    // The grenade is in hand and he has been sent into the nearest shadow
    bool mShade = false;
    u32 mSack;
    std::unique_ptr<GoToTask> mGo;
    s32 mJumps = 0;
    // (AO: frames waited at a meat sack for the meat out of his hands to be gone)
    s32 mOutWaits = 0;
    s32 mWaits = 0;
    s32 mPicks = 0;
    // Lying rocks that would not be picked up (where they lie): left be, and the sack jumped at instead
    std::vector<std::pair<s32, s32>> mUnpicked;
    // The way the jump through the sack went, and on and off a Slog's floor after it
    bool mJumpLeft = false;
    bool mEscape = false;
    s32 mSlogWaits = 0;
    // (AO) the chants at a bird portal before the sack (PortalBeforeSack)
    s32 mPortalChants = 0;
    s32 mPortalStandWaits = 0;
    // Meat with a Paramite on the sack's level: what the first sack drops is left for it, and the meat to keep
    // is had from another sack of that level while it eats (mBaitX: the first sack)
    bool mBaited = false;
    s32 mBaitX = 0;
    // AO: a boom machine on the screen of a Slig awake that sees him anywhere there (AoGuard): the cell off that screen
    // he goes in from at a sneak and back out to (-1: none)
    s32 AoGuard(const Bot& bot, const Entity& sack, s32 under) const;
    s32 mAoOut = 0;
};

// Get into a mine car, drive it to a cell and get out. A direction held carries the car on round corners, up
// walls and along ceilings, so it is driven by holding the way that moves it nearer and, where that does
// nothing, trying the others in turn.
class RideCarTask final : public Task
{
public:
    RideCarTask(u32 car, s32 dest)
        : mCar(car)
        , mDest(dest)
    {
    }
    ~RideCarTask() override;
    std::string Name() const override
    {
        return "Ride mine car #" + std::to_string(mCar);
    }
    // Walking out to get a Slig to come after him, or back to the car from it: it is meant to see him
    bool Luring() const
    {
        return mLurePhase == 1 || mLurePhase == 2 || mLurePhase >= 4;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mCar;
    s32 mDest;
    std::unique_ptr<GoToTask> mGo;
    s32 mSteps = 0;
    s32 mEnters = 0;
    // The key held, and how many steps it has moved nothing
    u32 mKey = 0;
    s32 mStill = 0;
    s32 mLastX = 0;
    s32 mLastY = 0;
    // The keys that did nothing where the car now stands
    std::vector<u32> mDud;
    // The way the car last went: not straight back that way while anything else moves it
    u32 mWent = 0;
    s32 mExits = 0;
    // With Mudokons to save, one on the car's floor ahead is not run over: stopped short of it (and of a UXB by it),
    // out, the UXB turned off, the Mudokon led back behind the car, and in again
    u32 mAhead = 0;
    std::vector<u32> mAheadGroup;
    u32 mAheadUxb = 0;
    s32 mAheadDir = 0;
    s32 mAsideExits = 0;
    s32 mUxbHeld = 0;
    // With Mudokons to save, a Slig that never leaves their screen is got to come after him and run over (the
    // walkthrough: "get the Slig's attention and run back out ... jump into the mine car and crush him when he
    // appears"): 1 out to where it sees him, 2 back into the car, 3 waiting in it and running it over
    s32 mLurePhase = 0;
    s32 mLureDir = 0;
    s32 mLureY = 0;
    s32 mLureFrames = 0;
    s32 mLureTries = 0;
    s32 mLureCam = -1;
    std::unique_ptr<Task> mLureDisarm;
    std::unique_ptr<Task> mAside;
    std::vector<u32> mLed;
    // AE, saving them: the floor it is to get to is under the ceiling it hangs from: dropped onto it, onto the Slig there
    bool DropStep(Bot& bot, const Entity& car, s32 x, s32 y, bool moved, s32 goingX, TaskStep& step);
    std::vector<s32> mDropCells;
    bool mDropped = false;
    s32 mDropWaits = 0;
    // The frames waited in it for an alarm to stop before getting out by a Mudokon ahead
    s32 mAlarmHeld = 0;
    s32 mDropSligX = 1 << 30;
    // ... stuck on a wall over it, dropped from there and ridden on; done with
    bool mDropFixed = false;
    bool mDropDone = false;
    s32 mDropPush = 0;
    // The frames waited in it, stopped short of a Mudokon, for a Slig between them to come near enough to run over
    s32 mSquishWaits = 0;
    // AE, saving them: a ride that begins with Sligs of its track alive is not ended till they are seen gone (research/ae_mines5_plan.md
    // 15.1): one pass over their beat to the last safe cell short of what lies behind it, first onto the first screen, in it, out of
    // the alarm. Phases: 0 none, 1 stopped on the first screen, the alarm waited out, 2 the pass (key held), 3 rolling to a stop at the end of
    // it, 4 back over the beat to where it began
public:
    enum class PassPhase
    {
        eNone,
        eAlarm,
        ePass,
        eRoll,
        eBack,
    };
    PassPhase PassPhaseNow() const
    {
        return mPass;
    }
    s32 PassHoldTo() const
    {
        return mPassHoldTo;
    }

private:
    // Whether a Slig of the track [lo, hi] along the car's floor lives
    static bool SligOfTrack(const Bot& bot, const Entity& car, s32 y, s32 lo, s32 hi);
    // The place to let go of the key to stop on the last safe cell short of what lies behind the Sligs ahead (a Mudokon, a UXB, a beam),
    // given the car at x going dir; false when no Slig of the track lives or the cell is not on
    bool PassBegin(const Bot& bot, const Entity& car, s32 x, s32 y, s32 dir);
    // The key to hold along the pass, the step of it, or none
    TaskStep PassStep(Bot& bot, s32 x, s32 y, bool moved);
    PassPhase mPass = PassPhase::eNone;
    bool mPassSpent = false;
    s32 mPassDir = 0;
    s32 mPassFrom = 0;
    s32 mPassHoldTo = 0;
    s32 mPassTries = 0;
    s32 mPassAlarmHeld = 0;
    s32 mPassStill = 0;
};

// Throw rocks at a mine until it goes off: from one place after another, keeping what missed and what killed
class BlowMineTask final : public Task
{
public:
    // from: a cell of the stretch of floor the plan throws from (its region), or -1 for where Abe is
    // kind: AO, the throw from that very cell (from) that sets off others of its group with it (Domain's MineGroupThrows),
    // or -1
    // also: with kind, the switches of the other mines of the group the plan has it take (DomainStep::mAlso)
    explicit BlowMineTask(u32 mine, s32 from = -1, s32 kind = -1, std::vector<s32> also = {})
        : mMine(mine)
        , mFrom(from)
        , mKind(kind)
        , mAlso(std::move(also))
    {
    }
    ~BlowMineTask() override;
    std::string Name() const override
    {
        return "Blow up mine #" + std::to_string(mMine);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // What to hold with the throw button for a kind of throw, facing left or right
    static u32 AimBits(ThrowSpot::Kind kind, bool facingLeft);

    // Mines still there
    static s32 LiveMines(const World& world);

private:
    s32 mLost = 0;
    s32 mLiveBefore = 0;
    u32 mMine;
    s32 mFrom = -1;
    s32 mKind = -1;
    std::vector<s32> mAlso;
    // AO, the throw at a group: taken back for taking only some of it, and his rocks as it left his hand (to tell whether
    // it was taken back)
    bool mGroupTakenBack = false;
    s32 mRocksAtThrow = 0;
    // (and the switches of the mines there as it left his hand)
    std::vector<s32> mLiveAtThrow;
    // AO: the Slogs about as it left his hand
    s32 mSlogsAtThrow = 0;
    std::unique_ptr<GoToTask> mGo;
    // Cells that couldn't be got to
    std::vector<s32> mNoWay;
    s32 mGoNode = -1;
    // 0 getting set, 1 the rock is in his hand, 2 thrown
    s32 mPhase = 0;
    s32 mWait = 0;
    s32 mSettle = 0;
    s32 mThrows = 0;
    // AO: chants at a bird portal by the mine, opened before the blast scares its doves off
    s32 mPortalChants = 0;
};

// A grenade from a boom machine thrown at a Slig he can't take over (Domain::GrenadeTargets): to a cell to throw
// from, there until the Slig is where the grenade will go off, thrown, and down on his knees until it has (who
// stands by a blast is thrown over, and that is heard).
class GoToTask;
// AO: from the cell mFrom, crouched facing the Slog asleep mSlog (World::mAoSlogsAsleep), a grenade held mCook frames and rolled
// at it, then a roll away the other way, and until it is dead (Domain's ZoneSlogs)
class ZoneSlogTask final : public Task
{
public:
    ZoneSlogTask(u32 slog, s32 from, s32 cook)
        : mSlog(slog)
        , mFrom(from)
        , mCook(cook)
    {
    }
    ~ZoneSlogTask() override;
    std::string Name() const override
    {
        return "Roll a grenade at Slog#" + std::to_string(mSlog);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSlog;
    s32 mFrom;
    s32 mCook;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the cell and down, 1 held, 2 thrown, 3 rolled away
    s32 mPhase = 0;
    s32 mWait = 0;
};

class GrenadeSligTask final : public Task
{
public:
    // from: a cell of the stretch of floor the plan throws from
    GrenadeSligTask(u32 slig, s32 from)
        : mSlig(slig)
        , mFrom(from)
    {
    }
    ~GrenadeSligTask() override;
    std::string Name() const override
    {
        return "Throw a grenade at Slig#" + std::to_string(mSlig);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

    // Where a Slig that walks its beat (from x, that way, between those ends) is so many frames on
    static s32 SligIn(s32 x, bool left, s32 beatMin, s32 beatMax, s32 frames);
    // The floor its Slig is looked for on: where the map has it, or, a spawner's let out (Domain::SpawnerOut), the one it drops onto
    static s32 LiveFloorY(const NavInput& in, const World& world, const Entity& slig);
    static bool HoistTop(const NavGraph& nav, s32 node);
    // A throw from one cell at a Slig: how, where it goes off, and where the Slig is to be then
    struct ShotChoice
    {
        ThrowSpot::Kind mKind;
        s32 mLandX;
        s32 mAt;
    };
    // The index of the throw to take (nearest landing, a kind that missed this Slig from here left out while another is to be had), or -1
    // A miss from a cell the task stood in (the node is known) is kept in the bot's memory
    static bool NotesMiss(s32 shotNode);
    static s32 PickShot(const std::vector<ShotChoice>& choices, const std::vector<ThrowSpot::Kind>& bad);
    // AO: a Slig that walks (from x, that way) and stops by a Mudokon it comes up to, by a roll each frame, with one (at mudX) on
    // its way in the walk of so many frames: where it is when the grenade goes off is left to that roll
    static bool MayStopByMudokon(s32 x, bool left, s32 mudX, s32 frames, bool half);
    // AO: the grenade for a Slig is held so that it goes off as it lands: asleep it wakes at the landing; awake and still so far off
    // where it lands as it lands, on its way there (offAtLanding; 0 when it walks away from it then), that the blast would not get it,
    // it turns to the noise and walks off. Not for a
    // locker's Sligs.
    static bool HeldToGoOffAsItLands(bool ae, bool locker, bool asleep, s32 offAtLanding);
    // AO: one stood or turning about past the ends of its own beat (where a chase after him left it) stays there for a time no one
    // knows, then walks back into its beat: the throw waits until it walks. Not for a locker's, nor one asleep.
    static bool StandsAboutPastItsBeat(bool ae, bool locker, const SligAt& slig);
    // AO: whether a Slig awake on its beat of beatMin..beatMax may turn at the end it faces within `frames`: where it turns and how
    // long it stands there first are not known (Brain_Walking stops it two cells short of the bound, its walk ends up to a stride on,
    // and PauseALittle), so the throw waits until its way to the blast is all walk. Not for a beat too short to walk without a turn,
    // nor AE, a locker's, one asleep.
    static bool MayTurnBeforeTheBlast(bool ae, bool locker, const SligAt& slig, s32 beatMin, s32 beatMax, s32 frames);
    // AO: the frames the grenade is held for (Wait(cook, eThrow)) so that it lands just as a Slig walking at sligX (the way `left`
    // says) on to where it lands (landX) comes there, or -1 if none will do. Its landing is a noise that stops the Slig where it is
    // (Slig::Brain_Walking, kEventSuspiciousNoise: GetAlertedTurn or GetAlerted, stood listening), and the fuse runs from the press
    // (90 frames less up to 15), so it must land by the earliest blast: it leaves the hand 6 frames after the second press and lands
    // landFrames later. Walked at a grid cell in 9 frames (Slig.cpp: ScaleToGridSize / 9).
    static s32 CookToMeet(s32 sligX, bool left, s32 landX, s32 landFrames, bool half);
    // AO: a Slig's walk, a grid cell in 9 frames, in so many hundredths a frame
    static s32 AoWalkPace(bool half) { return (half ? 1250 : 2500) / 9; }
    // AO: whether, stood at abeX facing the way `left` says, he is to turn his back on a grenade that goes off at landX. Its blast's box
    // grows to 60 either side (AirExplosion) and his reaches 28 the way he faces and 17 behind (measured): in from the screen before,
    // two cells past the edge's cell, he stood at 3362 facing the blast of 3450 and it killed him (RuptureFarms' return path 7, Slig#6008).
    static bool TurnsFromBlast(s32 abeX, bool left, s32 landX, bool half)
    {
        const s32 scale = half ? 2 : 1;
        const bool facing = left ? landX < abeX : landX > abeX;
        return facing && std::abs(landX - abeX) * scale <= 60 + 28 + 9 && std::abs(landX - abeX) * scale > 60 + 17;
    }
    // AO, saving them: the grenade thrown at one of the Sligs a zone let out that stay on their floor (Domain::GrenadeTarget::mStays)
    // has done its work when one fewer of them is about than as it was thrown: which spawner's each is can't be told from above
    static bool GotOneLetOut(bool stays, bool thrown, s32 about, s32 aboutThrown)
    {
        return stays && thrown && about < aboutThrown;
    }
    // Whether to wait at a place for the Slig to come to where a grenade from there goes off: not for AO's asleep, which never
    // walks there (nor is it thrown at from there)
    static bool WaitsForItToCome(bool ae, bool asleep) { return ae || !asleep; }
    // A Slig walks this far in a hundred frames
    static constexpr s32 kPace = 220;
    // The frames from the throw begun until the Slig is to be where the grenade goes off
    static constexpr s32 kAhead = 86;
    // AO: a Slig awake that has stood at one place this many frames is taken to stay there (woken, it can stand about
    // instead of walking its beat: Rupture Farms' path 20, Slig#3003 woken by the lift stood at 615 for 3000 frames and
    // more, waited for at 688 where its beat would have it)
    static constexpr s32 kStaysAfter = 150;
    // (and longer than it may stand at an end of its beat: up to 600 in AO's data)
    static bool StaysPut(s32 stoodFrames, s32 pauseMax)
    {
        return stoodFrames >= std::max(kStaysAfter, pauseMax + 30);
    }

private:
    u32 mSlig;
    // Where it was last seen standing and for how many frames (StaysPut)
    s32 mStoodX = -1;
    s32 mStood = 0;
    u32 mStoodFrame = 0;
    // (Domain::GrenadeTarget::mStays as it was thrown, and the Sligs about then: one fewer after is the grenade's work)
    bool mStays = false;
    s32 mAboutThrown = 0;
    s32 mFrom;
    std::unique_ptr<GoToTask> mGo;
    s32 mGoNode = -1;
    std::vector<s32> mNoWay;
    // The cell the grenade was thrown from
    s32 mShotNode = -1;
    // 0 to the place and until the moment, 1 the grenade is in his hand, 2 thrown
    s32 mPhase = 0;
    s32 mWait = 0;
    s32 mHeld = 0;
    s32 mTurnHeld = 0;
    s32 mSettle = 0;
    s32 mLost = 0;
    // For a locker: the Sligs about by it when this began
    s32 mAbout = -1;
    // Where the grenade thrown was last seen on its way
    s32 mSeenX = 0;
    s32 mSeenY = 0;
    // The throw chosen: how, and where it goes off
    ThrowSpot::Kind mKind = ThrowSpot::eUp;
    s32 mLandX = 0;
    // AO: thrown from the screen before the Slig's (Domain::GrenadeShot::mOffScreen): in onto its screen after the throw
    bool mOffScreen = false;
    // AO: waited for the Slig as it walked up to a Mudokon it may stop by to beat (then until it walks on from it)
    bool mMudWait = false;
    // (the frame it was thrown on)
    u32 mThrownAt = 0;
    // (from the screen over it: the frames waited before the way down, so that he is in only a little before it goes off)
    s32 mDownWait = 0;
};

// AO: run off the end of the floor he faces, the run held from a stand until he is off it, and done once he has landed:
// the quickest way off a floor a Slig is about to shoot along (a run aimed at a cell that near slows to a walk). Zulag
// 2's path 2, the Slig that rides the lift down beside the lever of 2513.
class RunOffTask final : public Task
{
public:
    explicit RunOffTask(bool left)
        : mLeft(left)
    {
    }
    std::string Name() const override
    {
        return std::string("run off the floor to the ") + (mLeft ? "left" : "right");
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    bool mLeft;
    s32 mFromY = -1;
    s32 mFrames = 0;
    bool mOff = false;
};

// AE: past a Slig of the map whose screen is not loaded, by a roll (Domain's SligRollPasts). From the top of the fall mEdge
// (he is there): at full health, off the ledge onto its floor in front of it, crouched, turned and rolled past it without
// a stop to the cell mTo off its screen. Or (out) from the cell mFrom off its screen behind it: rolled in to the cell mWait,
// stopped there a few frames, rolled on past it without a stop to the foot of the hoist mEdge, and up it.
class SligRollPastTask final : public Task
{
public:
    SligRollPastTask(std::string name, bool out, u32 slig, s32 edge, s32 from, s32 wait, s32 to)
        : mName(std::move(name))
        , mOut(out)
        , mSlig(slig)
        , mEdge(edge)
        , mFrom(from)
        , mWait(wait)
        , mTo(to)
    {
    }
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    std::string mName;
    bool mOut;
    u32 mSlig;
    s32 mEdge;
    s32 mFrom;
    s32 mWait;
    s32 mTo;
    s32 mPhase = 0;
    s32 mSteps = 0;
    s32 mRest = 0;
};

// AO: a Slig on the floor under a trap door, a grenade thrown onto the door from by its lever, and the door opened with
// the lever so that it drops onto the Slig's floor as the Slig walks in under it. Zulag 2's path 3: "crouch down and wait
// for the Slig to pass beneath the trap door. Throw the grenade onto the trap door then pull the lever to drop the grenade
// on his head."
class TrapGrenadeTask final : public Task
{
public:
    TrapGrenadeTask(u32 slig, u32 lever, s32 kind, s32 trapX1, s32 trapX2)
        : mSlig(slig)
        , mLever(lever)
        , mKind(kind)
        , mTrapX1(trapX1)
        , mTrapX2(trapX2)
    {
    }
    std::string Name() const override
    {
        return "drop a grenade on Slig#" + std::to_string(mSlig) + " through the trap door";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSlig;
    u32 mLever;
    s32 mKind;
    s32 mTrapX1;
    s32 mTrapX2;
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
};

// AO: a Slig drawn off a screen it can't be taken over on (a claw there): at a cell over its floor, a word to wake it if it
// sleeps, then with its back to him off the end of his floor at a run, and on onto the next screen: it comes after him
// there. Zulag 2's path 10: "Wait for the Slig to turn his back (facing right) then run off the ledge and back into the
// other room".
class LureSligTask final : public Task
{
public:
    // hide >= 0: seen on its own floor, and waited for in the cell hide (Domain's lure from its own floor)
    LureSligTask(u32 slig, bool left, s32 hide = -1)
        : mSlig(slig)
        , mLeft(left)
        , mHide(hide)
    {
    }
    std::string Name() const override
    {
        return "lure Slig#" + std::to_string(mSlig) + " off its screen";
    }
    // Whether the Slig is far enough along its beat, with its back to the way he runs, to run off now
    // (seenMin..seenMax: where it has been seen to walk; stood: the frames it has stood so far with its back to the way he runs)
    static bool ClearToRunOff(bool saves, bool left, s32 sligX, s32 beatMin, s32 beatMax, s32 seenMin = 0, s32 seenMax = 0, s32 stood = 0);
    // Whether a Slig seen on the screen sligCam has come off the screen fromCam after him, on his floor, behind him as he runs
    static bool BackTurnedToHim(s32 sligX, bool sligFacesLeft, s32 sligMotion, s32 abeX);
    static bool HailedOrToHail(s32 hailedFor, bool backTurned);
    static bool BesideAJoinsEnd(s32 atX, s32 atY, s32 joinFromX, s32 x, s32 y);
    static bool CameAfter(bool left, s32 fromCam, s32 sligCam, s32 sligX, s32 sligY, s32 abeX, s32 abeY);
    // AO: where a Slig sliding to a stand at x, dx a frame, comes to rest (Slig::Motion_9_SlidingToStand slows it 2.125 a frame)
    static s32 SlideStopX(s32 x, s32 dxPerFrame);
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // (AO, saving them: the lever of what drops on the Slig as it comes after him, pulled from the cell he waits in)
    void SetSmashLever(u32 lever)
    {
        mSmashLever = lever;
    }

private:
    u32 mSlig;
    bool mLeft;
    u32 mSmashLever = 0;
    s32 mSmashPhase = 0;
    s32 mSmashWaits = 0;
    // (where the Slig was seen the time before, two frames back: how fast it slides)
    s32 mSmashLastX = -1;
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mFromCam = -1;
    s32 mAwake = 0;
    s32 mEnterX = -1;
    s32 mFollowed = 0;
    std::unique_ptr<RunOffTask> mRun;
    s32 mHide = -1;
    s32 mWaited = 0;
    // (AO, saving them: where the Slig has been seen to walk, and how long it has stood with its back to the way he runs)
    s32 mSeenMin = 0;
    s32 mSeenMax = 0;
    s32 mStood = 0;
    // (AE: where the run off ends, at the foot of the hoist up to the cell to wait in; -1 not worked out, 0 none)
    s32 mRunTo = -1;
    std::unique_ptr<Task> mGo;
    TaskStep Seen(Bot& bot, const std::string& lastFailed);
};

// Take over a naked Slig, crawl it to the button for its kind and press it. Then, with a locker for guns on that
// floor: to the locker, where it comes by a gun and is still his, the other naked ones of the floor shot with it
// before they come by theirs; and burst.
class CrawlerButtonTask final : public Task
{
public:
    CrawlerButtonTask(u32 button, s32 from)
        : mButton(button)
        , mFrom(from)
    {
    }
    ~CrawlerButtonTask() override;
    std::string Name() const override
    {
        return "Press SligButton#" + std::to_string(mButton) + " with a naked Slig";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mButton;
    s32 mFrom;
    std::unique_ptr<GoToTask> mGo;
    s32 mChanted = 0;
    s32 mCrawled = 0;
    s32 mPresses = 0;
    s32 mPressWait = 0;
    bool mMoved = true;
    s32 mShot = 0;
    s32 mQuiet = 0;
    bool mWas = false;
    bool mSaid = false;
};

// Take over a Glukkon (from the cell mFrom, unless he is in one already), walk it into a voice lock's box and say
// what the lock wants said: "Hey" to its "Hey", "Do it" to its "What?" (GlukkonSwitch). He stays in the Glukkon.
// What the Glukkon he is in has told the Sligs of its floor, for the orders that take several: a lift worked for
// it, a Slog shot for it
struct GlukkonOrders final
{
    // Frames nothing more is said for
    s32 mQuiet = 0;
    // "Hey" has been said to the Slig that is to do it
    bool mHey = false;
    s32 mSaid = 0;
    bool mLogged = false;
    // A Slig has been told to come along ("Come here" once it listens: it follows from then on)
    bool mFollow = false;
    s32 mWaited = 0;
    // The frame the Slig's shots last began, whether the order for after them has been given, and the frame of
    // the last order to shoot
    // Frames the Slig has stood still more than two cells behind
    s32 mBehind = 0;
    s32 mFireFrame = -1000;
    bool mFireOrdered = false;
    s32 mOrderFrame = -1000;
    // (AE, saving them, the Brewery's path 15, Secret 27: where the Slig it has along is, -1 for none known. Only that one is
    // called again and told to shoot: "Hey" is heard by the Slig nearest it alone (Slig::HeardGlukkonToListenTo), and
    // called again when the nearest was another, the Slig of 1205..1420 came along instead of Slig#3008, which it then
    // shot, and was left walking its beat in his way back for the ring, s27 builds 20 to 22)
    s32 mFollowX = -1;
    // (and frames waited for the Slig to be shot to have its back to the one that shoots)
    s32 mFaceWaits = 0;
};

class VoiceLockTask final : public Task
{
public:
    VoiceLockTask(u32 lock, s32 from)
        : mLock(lock)
        , mFrom(from)
    {
    }
    ~VoiceLockTask() override;
    std::string Name() const override
    {
        return "Answer VoiceLock#" + std::to_string(mLock) + " with a Glukkon";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

    // The Slig of the Glukkon's floor and screen its Slig (with) is to shoot, nothing shut between: the last such one,
    // or with only, that one alone (null: none). (Zulag 14 (the Brewery's path 4): one chosen with no Mudokon ahead
    // of it, and another of the floor shot in its place, with Mudokon#15003 behind that, nec/c56_full f=898,487)
    static const SligAt* SligToShoot(const NavGraph& nav, const World& world, const GlukkonAt& me, const SligAt* with, const SligAt* only);
    // The Slig the Glukkon has along, by orders.mFollowX where that is known: the Slig within 60 of it if it is also the
    // nearest of the Glukkon's floor and screen ("Hey" is heard by that one alone), else null; the nearest otherwise
    static const SligAt* OrderedSlig(const NavGraph& nav, const World& world, const GlukkonAt& me, const GlukkonOrders& orders);
    // Zulag 14's floor 1400: the Glukkon, its Slig at hand (with), on its way (way) to the lock, stands for the floor's Sligs
    // to walk in behind its Slig: a Mudokon ahead of it on its screen, none behind its Slig there, and room there
    static bool Zulag14Stands(const NavGraph& nav, const World& world, const GlukkonAt& me, const SligAt& with, s32 way);
    // ... and short of that, on its way there, no Slig is shot: from there its Slig would be left behind
    static bool Zulag14HoldsFire(const NavGraph& nav, const World& world, const GlukkonAt& me, const SligAt& with, s32 way);
    // ... nor while one of the floor's Sligs on its screen is within kZulag14SligByMud of a Mudokon
    static bool Zulag14SligByMudokon(const NavGraph& nav, const World& world, const GlukkonAt& me, const SligAt& with);
    static constexpr s32 kZulag14SligByMud = 40;
    static constexpr s32 kZulag14Room = 90;
    // (its floor: the scrubbing Mudokons' and the two Sligs', down the lift from the Glukkon's floor 980)
    static constexpr s32 kZulag14FloorY = 1400;
    static constexpr s32 kZulag14SligWait = 4000;

private:
    u32 mLock;
    s32 mFrom;
    std::unique_ptr<GoToTask> mGo;
    s32 mChanted = 0;
    bool mChantHere = false;
    // "Hey" and "Come here" said to a Slig behind it before a jump
    s32 mGapCalls = 0;
    // On its way to the screen of the spawner of the Slig its help calls
    bool mToHelp = false;
    // Frames waited for a Mudokon to be out of the line of its Slig's shots
    s32 mClearWaits = 0;
    // (Zulag 14: frames stood for the Sligs of floor 1400, Zulag14Stands)
    s32 mSligWaits = 0;
    // (Zulag 14: where it went on from, its Slig stood too near the screen's edge to shoot: -1 none)
    s32 mZ14StepFrom = -1;
    // Frames stood past the Mudokons of its screen for Sligs to walk in front of its Slig (AE, saving them, the Brewery)
    s32 mStood = 0;
    s32 mWalked = 0;
    // The fewest cells it has had left to the lock
    s32 mNearest = -1;
    // Frames in the lock's box since it was come into (or since the last try), and the tries
    s32 mInBox = 0;
    s32 mTries = 0;
    bool mWasKnown = false;
    bool mWas = false;
    bool mSaid = false;
    // Frames waited for a teleporter to take the Glukkon away
    s32 mLeft = 0;
    // Frames with no way for it from where it is
    s32 mLost = 0;
    // Frames spent having other Sligs shot on the way
    s32 mKills = 0;
    s32 mLure = 0;
    GlukkonOrders mOrdersGiven;
    // (AE, saving them, the Brewery's path 15, Secret 27: the floor of 460 cleared before the lock: 0 a Slig to have along
    // called, 1 the others shot with it, 2 it run into the gap at the floor's left end, 3 done; the Slig, the frames, the calls)
    s32 mFloorPhase = 0;
    u32 mFloorSlig = 0;
    s32 mFloorSligX = 0;
    s32 mFloorFrames = 0;
    s32 mFloorCalls = 0;
    bool mFloorHey = false;
};

class UseTask;

// A lever pulled to set its drills on the Slogs the map has put to sleep under them, and pulled again once those
// are dead (Domain: eDrillSlogs)
class DrillSlogsTask final : public Task
{
public:
    explicit DrillSlogsTask(u32 lever)
        : mLever(lever)
    {
    }
    ~DrillSlogsTask() override;
    std::string Name() const override
    {
        return "Drill the Slogs with #" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    // 0: the lever on, 1: until the Slogs are dead, 2: the lever off
    s32 mPhase = 0;
    s32 mWaited = 0;
    std::unique_ptr<UseTask> mUse;
};

// A Slig on a floor only a lift goes to, got rid of with the Slig a Glukkon calls for: he says hello to the
// Glukkon from mHello (its alarm sends a naked Slig for pants and after him), goes to the lever of the gate the
// Slig comes through, shuts it behind it, takes it over from there, rides it up the lift and shoots (Domain:
// ePantsSlig). The brewery's first hub.
class PantsSligTask final : public Task
{
public:
    PantsSligTask(u32 target, u32 lever, s32 hello)
        : mTarget(target)
        , mLever(lever)
        , mHello(hello)
    {
    }
    ~PantsSligTask() override;
    std::string Name() const override
    {
        return "Kill Slig #" + std::to_string(mTarget) + " with the Slig a Glukkon calls";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mTarget;
    u32 mLever;
    s32 mHello;
    // 0 to the hello, 1 to the lever, 2 the wait for the Slig and the pull, 3 the chant, 4 to the lift, 5 up it,
    // 6 the shooting, 7 back down, 8 the burst, 9 himself again
    s32 mPhase = 0;
    s32 mWaits = 0;
    s32 mShots = 0;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
};

// In a Glukkon: go to the cell mStand by a lever, call for help, have the Slig that comes come to it and say "Do
// it", which has a Slig that listens pull the lever a cell from it
class SligLeverTask final : public Task
{
public:
    SligLeverTask(u32 lever, s32 stand, s32 from = -1)
        : mLever(lever)
        , mStand(stand)
        , mFrom(from)
    {
    }
    std::string Name() const override
    {
        return "Have a Slig pull Lever#" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    bool SligIntoHole(Bot& bot, const Entity& lever, const GlukkonAt& me, TaskStep& step);

    u32 mLever;
    s32 mStand;
    // The cell he takes the Glukkon over from (-1: where he is)
    s32 mFrom;
    bool mWasKnown = false;
    bool mWas = false;
    s32 mLost = 0;
    // Frames with no Slog about since the lever, and how many of them say the lever's Slogs are all dead
    s32 mClear = 0;
    static constexpr s32 kSlogsGone = 200;
    // The frames an order to shoot takes to run out: 33 until the Slig shoots at the latest, and 15 of that
    static constexpr s32 kLastShots = 50;
    std::unique_ptr<GoToTask> mGo;
    bool mPerched = false;
    // The gate its lever opens on Sligs that are then shot as they come through (0: none)
    s32 mGateX = 0;
    bool mStandSet = false;
    GlukkonOrders mOrdersGiven;
    s32 mChanted = 0;
    s32 mFrames = 0;
    // Frames until the next thing is said, and what was said last (0 nothing, 1 help, 2 hey, 3 come here, 4 do it)
    s32 mQuiet = 0;
    // (AE, saving them: the x of the Slig last said to be shut off from the lever)
    s32 mShutSaid = -1;
    // the frame the Slig it waits on was last said (log only)
    s32 mWaitSaidFrame = -1;
    s32 mSaid = 0;
    s32 mOrders = 0;
    // (AE, saving them, the Brewery: the Slig a trap door of the lever drops onto the Glukkon's floor, called after it
    // over an open trap door with a death drop under it, SligLeverTask: where it stands for that (0: none), and how far)
    bool mHoleSet = false;
    s32 mHoleX = 0;
    s32 mHoleY = 0;
    s32 mHolePhase = 0;
    s32 mHoleFrames = 0;
    s32 mHoleSaidAt = -1000;
    // (and where it stands to call it down through the lever's trap door first, past it on its floor, and that door's y)
    s32 mDropX = 0;
    s32 mDropY = 0;
};

// A lever, and at once through what the trap door it opens lets through before that shuts by itself
// (StepKind::eTimedDoor): the lever, then the way to the far end of that edge at a run, with what is quick taken
// for cheap (Bot::TimedRun)
class TimedDoorTask final : public Task
{
public:
    TimedDoorTask(u32 lever, s32 want, s32 edge)
        : mLever(lever)
        , mWant(want)
        , mEdge(edge)
    {
    }
    ~TimedDoorTask() override;
    std::string Name() const override
    {
        return "Use #" + std::to_string(mLever) + " and through at once";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // AO: the way (-1 left, 1 right) a ring pulled from useNode is to be faced and run as he lands, for edge, the crossing
    // of the trap door it opens: where that starts along the same floor a cell or more off; 0 otherwise. The door is open
    // some 38 frames from the grab (TrapDoor: opening, 20 open, closing), and the fall, landing and a turn eat 30 of them.
    static s32 LandRunWay(const NavGraph& nav, s32 useNode, s32 edge);
    // AO: node is through the trap door that edge crosses: under that door's floor, no lower than the crossing lands, and
    // not far off along. Run through it, he comes down further out than the walk off the edge is drawn to, maybe on a ledge.
    static bool ThroughDoor(const NavGraph& nav, s32 edge, s32 node);

private:
    u32 mLever;
    s32 mWant;
    s32 mEdge;
    std::unique_ptr<Task> mUse;
    std::unique_ptr<GoToTask> mGo;
    bool mPulled = false;
    // Frames waited for a drill to be clear of where he lands
    s32 mDrillWaits = 0;
    // AE save_all: where his way off a drill's floor he is dropped onto ends (-1: none): gone on to with no stop
    s32 mOut = -1;
    // The frames from the press under a ring to his feet on the floor its trap door drops him to (measured, 100 down)
    static const s32 kRingDropFrames = 30;
    // And from his feet there to rolling on (turned and crouched), about
    static const s32 kRingTurnFrames = 35;
};

// AE, saving them all: Fleeches after him, and a corner at the end of a floor that a drill sweeps at the height of a
// standing Abe and over a crouched one: there he crouches. They come down to him through the drill's sweep and are
// drilled as they fall (on the floor, under it, they are not), the walkthrough's Secret 17 in the Mudomo vault's path
// 15: "Crouch in the left corner and wait for the Fleeches to come. They should all get chewed up as they try to come
// down to you." Whether they are is the drill's stroke as they fall: see TimedDoorTask's way out. Until none is after him.
class DrillShelterTask final : public Task
{
public:
    explicit DrillShelterTask(s32 node)
        : mNode(node)
    {
    }
    ~DrillShelterTask() override;
    std::string Name() const override
    {
        return "Crouch under the drill at node " + std::to_string(mNode) + " for the Fleeches";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The cell to crouch in (-1: none): in his reach, at an end of its floor, under a running drill that clears him
    // crouched, with Fleeches after him within range
    static s32 Find(Bot& bot);

private:
    s32 mNode;
    std::unique_ptr<GoToTask> mGo;
    bool mThere = false;
    s32 mWaits = 0;
};

// An electric wall has come on across the floor a Slig walks (Domain, StepKind::eZapWait): where he is, until it
// has walked into it
class ZapWaitTask final : public Task
{
public:
    explicit ZapWaitTask(u32 slig)
        : mSlig(slig)
    {
    }
    std::string Name() const override
    {
        return "Wait for the wall to get Slig#" + std::to_string(mSlig);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSlig;
    s32 mWaits = 0;
    s32 mOrders = 0;
};

// The Slogs of a stretch of floor got to come after him (Domain, StepKind::eDrawSlogs): to a cell over their
// screen that they can't get at him in, and there until they are all on their way
class DrawSlogsTask final : public Task
{
public:
    DrawSlogsTask(u32 slog, s32 stand)
        : mSlog(slog)
        , mStand(stand)
    {
    }
    ~DrawSlogsTask() override;
    std::string Name() const override
    {
        return "Draw out Slog#" + std::to_string(mSlog);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mSlog;
    s32 mStand;
    std::unique_ptr<GoToTask> mGo;
    s32 mWaits = 0;
};

// A bone thrown to Slogs from over their floor (Domain, StepKind::eFeedSlogs): to the cell, the throw, and until
// the bone is down among them, or a Slog has gone over the plate it was thrown past
class FeedSlogsTask final : public Task
{
public:
    FeedSlogsTask(u32 slog, s32 stand, u32 aim)
        : mSlog(slog)
        , mStand(stand)
        , mKind(static_cast<ThrowSpot::Kind>((aim & 255) / 2))
        , mLeft(aim % 2 == 1)
        , mPlate(static_cast<s32>(aim >> 8))
    {
    }
    // Slogs that are loose, on the stretch x1..x2 of the floor at floorY
    FeedSlogsTask(s32 x1, s32 x2, s32 floorY, s32 stand, u32 aim)
        : FeedSlogsTask(0, stand, aim)
    {
        mDyn = true;
        mPen = {x1, x2, floorY};
    }
    // (how long he is in a hurry once the bone is down)
    void SetRun(s32 frames)
    {
        mRun = frames;
    }
    // The frames of hurry (Bot::RunFor) a bone thrown to Slogs buys: their eating time for each bone that lies on their
    // floor, this one counted (one is eaten after the other); 200 with them out of their stretch after him.
    static s32 RunFrames(s32 eatTime, s32 lying, bool out);
    ~FeedSlogsTask() override;
    std::string Name() const override
    {
        return mDyn ? "Throw a bone to the Slogs that are loose" : "Throw a bone to Slog#" + std::to_string(mSlog);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    // (a step along the floor it is thrown from has failed: the way there is gone by as ever)
    bool mStepFailed = false;
    s32 mNoThrows = 0;
    u32 mSlog;
    bool mDyn = false;
    std::array<s32, 3> mPen = {};
    s32 mRun = 55;
    s32 mStand;
    ThrowSpot::Kind mKind;
    bool mLeft;
    // The switch of a plate the bone is thrown past, for a Slog to step on (0: none)
    s32 mPlate;
    std::unique_ptr<GoToTask> mGo;
    bool mInHand = false;
    // The cell on the Slogs' floor he goes down to from where he throws (-1: none, or not asked yet), and the
    // way there as it is asked when it would go
    bool mAsked = false;
    s32 mDown = -1;
    std::unique_ptr<GoToTask> mLeap;
    s32 mLeapWaits = 0;
    // The bones he had before the throw (-1: not thrown yet), and the frames since
    s32 mHad = -1;
    s32 mFrames = 0;
};

// Bones thrown away from a stretch of floor whose Slogs are out after him (Domain, StepKind::eFeedAway): two, if
// he has them, from a cell they can't get at him in; then down to the cell by the way onto the stretch, while they
// are at the first; and there until the first is gone and they turn to the second. A Slog finds a bone on the screen
// shown only (Slog::FindBone), and the way on leaves this screen: what he has for it is the bone they are at as he
// goes, so he goes as they start on the last one.
class FeedAwayTask final : public Task
{
public:
    FeedAwayTask(s32 x1, s32 x2, s32 floorY, s32 stand, u32 aim, s32 waitAt)
        : mX1(x1)
        , mX2(x2)
        , mFloorY(floorY)
        , mStand(stand)
        , mAim(aim)
        , mWaitAt(waitAt)
    {
    }
    ~FeedAwayTask() override;
    std::string Name() const override
    {
        return "Throw bones away from the Slogs";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 Lying(const Bot& bot) const;
    s32 mX1;
    s32 mX2;
    s32 mFloorY;
    s32 mStand;
    u32 mAim;
    s32 mWaitAt;
    std::unique_ptr<FeedSlogsTask> mThrow;
    std::unique_ptr<GoToTask> mGo;
    s32 mThrown = 0;
    s32 mWanted = 0;
    s32 mWaits = 0;
};

// A bone thrown to lie under a thing that falls over and over, for the Slog that is after him (Domain,
// StepKind::eBaitSlog): the throw, and then until the thing has come down on the Slog, or the bone is gone
class BaitSlogTask final : public Task
{
public:
    BaitSlogTask(s32 stand, u32 aim, s32 fallerX, s32 floorY)
        : mStand(stand)
        , mAim(aim)
        , mFallerX(fallerX)
        , mFloorY(floorY)
    {
    }
    ~BaitSlogTask() override;
    std::string Name() const override
    {
        return "Bait the Slog under the falling thing at " + std::to_string(mFallerX);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mStand;
    u32 mAim;
    s32 mFallerX;
    s32 mFloorY;
    std::unique_ptr<FeedSlogsTask> mThrow;
    bool mThrown = false;
    s32 mWaits = 0;
};

// Hold a grenade and throw it late, so that it goes off in the air by a security orb (Domain::OrbTargets)
class GrenadeOrbTask final : public Task
{
public:
    // from: a cell of the stretch of floor the plan throws from
    GrenadeOrbTask(u32 orb, s32 from)
        : mOrb(orb)
        , mFrom(from)
    {
    }
    ~GrenadeOrbTask() override;
    std::string Name() const override
    {
        return "Burst a grenade by SecurityOrb#" + std::to_string(mOrb);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mOrb;
    s32 mFrom;
    std::unique_ptr<GoToTask> mGo;
    s32 mGoNode = -1;
    std::vector<s32> mNoWay;
    // 0 to the place, 1 the grenade is in his hand, 2 thrown
    s32 mPhase = 0;
    s32 mWait = 0;
    s32 mSettle = 0;
    s32 mLost = 0;
    ThrowSpot::Kind mKind = ThrowSpot::eUp;
    // (AO, a moving bomb: where it was last seen by its stopper, and the frames waited for it to stop there)
    s32 mBombLastX = -1;
    s32 mBombLastY = -1;
    s32 mBombWaits = 0;
};

// Walk, hop, climb... to a cell the goal accepts, by the nav graph
class GoToTask final : public Task
{
public:
    // (AO, saving them) The bird portal's doves are gone: Abe is on its screen and it is neither open nor waiting nor opening there
    // (World::mAoPortalsIdle), so BirdPortal::IdlePortal_1 scared them off and it is dead until its screen is come back to
    static bool DovesGone(const World& world, const NavGraph& nav, const NavFeature& portal, const AbeState& abe);
    // (AO, saving them) The nearest cell off the portal's screen he can get to without a bird portal (a portal edge's own
    // portal may be the one gone), from cur: leaving its screen and coming back brings its doves back (its TLV is reset when
    // it dies, BirdPortal's destructor, and loaded again with the screen). -1: none.
    static s32 DovesOffCell(const NavGraph& nav, const NavGraph::EdgeCost& cost, s32 cur, const NavFeature& portal);
    // (AO) Two Paramites or more about (down from their webs, not taken over) on Abe's level of his screen at x,y: they team up on him
    static bool PackAwakeAt(const World& world, const NavGraph& nav, s32 x, s32 y, bool half);
    // The cell two off an open bird portal (px its middle, side the side it is entered from) he is sent to before he hops into it,
    // -1 where there is none (a hole): hopped into from three off then, over the hole. The Rupture Farms return's path 15, the portal
    // of 7471 at the end of the floor of 7408..7508, the hole of 7533 before the floor of 7558 he chants from: sent to 7533, he
    // turned back over the hole for good.
    static s32 PortalHopX(const NavGraph& nav, s32 px, s32 side, s32 y, bool half);
    // (AE) A fall off the end of a floor (full size) that is made at a run, over the well under it: a well between the end
    // and where it comes down, and a fall short enough to be lived through without the well (one longer kills him once the
    // run has carried him past it: the Barracks' path 7, off 887,720 down to 962,980, 260)
    static bool RunPastWell(const NavGraph& nav, const NavNode& from, const NavNode& to);
    // (AE, saving them, the Brewery) Whether a Mudokon has no walk, drop or lift to Abe's node with the switches as they
    // are (over: as some are to be)
    static bool ShutAway(const NavGraph& nav, const World& world, const Entity& mud, s32 abeNode, const std::map<s32, s32>* over = nullptr);
    // (AE, saving them, leading) Whether "follow me" is due again in a wait: now - last of 250 frames, with last restarted
    // when unset or over 260 old; last is set to now when true (only when canSay)
    static bool LeadTalkDue(s32 now, s32& last, bool canSay = true);
    // (AE, saving them, leading) The first of followers that has stopped following within 200 in x and 30 in y of Abe, on
    // his scale (half), else 0
    static u32 StoppedFollowerBy(const World& world, const std::vector<u32>& followers, s32 abeX, s32 abeY, bool half);
    // (AE, saving them) Whether a Mudokon that follows him is by him (100 in x, 30 in y), on a lift
    static bool LedOnLift(const World& world, s32 abeX, s32 abeY);
    // (AE save_all, the Brewery's path 15, Secret 27) A Slig of the floor he goes along, with where it may stop at each end
    // of its beat to pause and turn: from mLeftSoon/mRightSoon on, and mLeftEnd/mRightEnd at the furthest (its bounds 50
    // in, Slig::Brain_21_Walking, and on to where its walk can stop); its pauses there at least. One not yet seen (its
    // screen not loaded) is where the map starts it, and may stand there for a time before it walks on the way it faces.
    struct FloorSlig final
    {
        SligAt mSlig;
        s32 mLeftEnd = 0;
        s32 mLeftSoon = 0;
        s32 mRightSoon = 0;
        s32 mRightEnd = 0;
        bool mUnseen = false;
    };
    // (how far past its bounds less 50 its walk goes on before it stands: measured on path 15, it turned at 537 and 887 in
    // bounds of 528..900)
    static const s32 kSligStopMin = 25;
    static const s32 kSligStopMax = 45;
    // ... and his way along it: from x to x at that many hundredths of a pixel a frame (a sneak 250, a run 625), after
    // mStart frames, then on where he gets to for mAfter (0 for a shadow, where he is not seen)
    struct FloorLeg final
    {
        s32 mFromX = 0;
        s32 mToX = 0;
        s32 mSpeed100 = 250;
        s32 mStart = 4;
        s32 mAfter = 0;
        // A run: heard by every Slig on his screen as he goes (Abe::Motion_33_RunLoop's kEventSuspiciousNoise, which
        // Slig::Brain_21_Walking turns to). A sneak is heard by none.
        bool mNoisy = false;
    };
    // The frames a floor leg must stay unseen after he gets there: what the task stands there for, when that is longer
    static s32 FloorLegAfter(s32 after, s32 standFrames)
    {
        return std::max(after, standFrames);
    }
    // (a Slig walks 25/9 of a pixel a frame; its turn takes some frames, and it faces the other way from early in it:
    // Slig::VIsFacingMe, from the turn's sixth frame on)
    static const s32 kSligWalk9 = 25;
    static const s32 kSligTurnMin = 6;
    static const s32 kSligTurnMax = 20;
    static const s32 kSligTurnFlip = 4;
    // The first frame from now that one of them may see him on that way, -1 for none: each Slig as the game moves it,
    // every length of each pause from its least up (and of its turn) tried. It sees him when it is on his screen (the
    // camera he is in) facing him (Slig::VIsFacingMe, Brain_15_Idle, Brain_21_Walking).
    static s32 FloorLegSeen(const std::vector<FloorSlig>& sligs, const FloorLeg& leg, const std::function<s32(s32 x)>& camOf);
    // His way from node from onto the foot switch target at node plate and back, by walks and hops, onto no other foot
    // switch, every door open as he comes to it. steps: {x, 0 walk to x / 1 hop from x / 2 on the plate, left}.
    // state: the switches he changes, as they are when he is back.
    static bool PlateTrip(const NavGraph& nav, const World& world, s32 from, s32 plate, const Entity& target, std::map<s32, s32>& state, std::vector<std::array<s32, 3>>& steps);
    // Whether the first `count` edges of a way can be gone now without a drill reaching Abe on any of them: each
    // edge has him in the cell it leaves and the one it leads to for as long as it may take
    // late: frames he is later (or, negative, sooner) than worked out
    // The drill that goes over Abe's head at a cell and is moving or will be, or null
    static const Entity* SweepHigh(const NavGraph& nav, const World& world, s32 node);
    // Where he is a frame of a way: his feet, how tall he is then, and whether he is off the floor
    struct Body final
    {
        s32 mX = 0;
        s32 mY = 0;
        s32 mTall = 0;
        bool mHalf = false;
        // His box about his feet at full scale: how far up, and to the back and the front of the way he goes
        // (and how far down past them: hung from a ledge)
        s32 mUp = 53;
        s32 mDown = 0;
        s32 mBack = 14;
        s32 mFront = 14;
        bool mLeft = false;
        // Off the floor, in the air over it (a hop, a running jump)
        bool mAir = false;
    };
    // Where he is each frame of `count` edges of a way from the edge `first` on (rest: and for a moment where it
    // ends), added to out
    // (ran: the walks run, about 4 frames a cell)
    // (dwell: the frames of that moment where the way ends, if more than the 12 it is otherwise)
    static void Bodies(const NavGraph& nav, const std::vector<s32>& path, std::size_t first, std::size_t count, bool rolled, bool rest, std::vector<Body>& out, bool ran = false, s32 dwell = 0, bool sneaks = false, std::size_t upright = 0);
    // His box as the flying mines are kept clear of
    static BombCycle::Box BombBody(const Body& body);
    // A body on a riding cell made the beast's and his together
    static void Ridden(const NavNode& n, Body& body);
    // A cell no flying mine ever reaches him at: standing, or (duck) only crouched
    static bool BombStop(const NavGraph& nav, const BombCycle& bombs, s32 node, bool& duck);
    // At a run along the first `count` edges of the way, walks (on along the next screen's floor if they end over a
    // screen's edge, and on into a running jump there): true with the jump to make, else the walks to run in roll
    bool RunOn(Bot& bot, const std::vector<s32>& path, std::size_t count, s32 screen, std::size_t& roll, TaskStep& step);
    // A flying mine's track goes over that cell, clear of him only while he is crouched there
    static bool MinesOverhead(Bot& bot, s32 node);
    // Whether the first `count` edges of a way can be gone now without a flying mine meeting him
    // delay: frames he stands where he is first; later: as it will be that many frames from now
    // (ran: the walks of it at a run)
    // (hang: run off into the gap of the first jump of it and hung from its far edge that many frames, then up: HangGap)
    // A mine that a zone of the way sets going (BombCycle::Sleepers) is gone along with from the frame it is.
    // (AE) How long he stands at a lever's pull that the mines must stay clear for (see BombsClear dwell)
    // Whether an edge that led to the cell cur instead of where it goes is learnt as going there (NavGraph::LearnEdge): not a
    // hoist that left him on the floor it starts from, which is a hoist not made (he walked or turned there), not a hoist that
    // goes elsewhere. The Rupture Farms return's path 2: the hoist of 2488,794 up to the lever's ledge, learnt as going to
    // 2538,794 after a press that walked him on; then the Slig lock's swap found no hoist up to the ledge, and he chanted from
    // under it as the called Slig came down onto him, shot 20 times.
    static bool LearnsWhereLed(const NavGraph& nav, const NavEdge& e, s32 cur)
    {
        // (nor a well that left him on the floor he went in from: he did not go through it, a way cut short. The Scrabanian Temple's path 9: the well of 390,1277 to the bells at 290,684,
        // re-pointed to 490,1277 after a go cut short beside it, and then there was no way out known)
        const bool hoist = e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eWell;
        return !(hoist && cur >= 0 && nav.Nodes()[cur].mLine == nav.Nodes()[e.mFrom].mLine);
    }
    static s32 LeverDwell(bool isAe, bool saves, s32 stand, bool downTurns)
    {
        return isAe ? (saves ? std::min(stand, 33) : 0) : std::min(stand, 22) + (downTurns ? 12 : 0);
    }
    // How wide a grow of the mine's box (0..12 px) leaves the pull-up from the ledge node and the climb after it by the hoist-up edge clear (AO, up held through,
    // measured poses), the key pressed `later` frames from the last seen; -1: hit as it is.
    static s32 ChainGap(const NavGraph& nav, const BombCycle& bombs, s32 ledge, s32 edge, bool facingLeft, s32 later);
    // The same for the way down from the ledge node by the hoist-down edge, the landing and the walk off its end (the second edge's from)
    static s32 DescentGap(const NavGraph& nav, const BombCycle& bombs, s32 upper, s32 edge, bool facingLeft, s32 later);
    // AO: whether the way down off a floor may be timed against the mines now: every mine in sight has been watched round its lap (BombCycle::Ready),
    // else its gaps are guesses and the general code that watches them first is the way. Scrabania's path 7 (any): down the hoist at 1414,1758 on a guess, shot on
    // the way back up, the same try 39 times
    static bool DescentTimable(const BombCycle& bombs);
    static bool BombsClear(const NavGraph& nav, const BombCycle& bombs, const std::vector<s32>& path, std::size_t count, bool rolled, s32 delay, s32 later = 0, bool ran = false, s32 hang = -1, s32 dwell = 0, bool crouched = false);
    static bool CrouchedWaits(bool crouched, bool rolled);
    // Of the first `count` edges of a way: a hop or running jump over a gap at his own height with an edge to catch
    // hold of on its far side, after nothing but walks that way (-1: none). He runs off the end of the floor into it
    // and is caught there (as AO's Abe catches an edge he falls past: Scrabania's path 7, "a mine will start coming
    // at you. Start running and jump the gap"; the mine goes over him as he hangs).
    // (hangX: where he hangs, the middle of that edge, as Abe is put there)
    static s32 HangGap(const NavGraph& nav, const std::vector<s32>& path, std::size_t count, s32* hangX = nullptr);
    // The running jump of path[at] taken on into those after it, where a mine is about to come after him: the last
    // edge of them (at, if none)
    static std::size_t ChainJumps(Bot& bot, const std::vector<s32>& path, std::size_t at, Prim& jump, bool hurry = false);
    // rolled: as it goes if the walking of it is rolled, from a crouch
    // dwell: the frames he then stays where the way ends (Bodies)
    // AO, saving them: a hop along a floor over cells of it that a meat saw comes down on or a trap door of ones that take turns
    // opens under, and no other: timed as a drill in a gap is (Bot's EdgeCostFn lets it be)
    static bool AoHopOverSweep(const NavGraph& nav, const NavEdge& hop);
    // Doors of that switch take turns as TrapCycle works out (NavFeature::mCycles): crossed as timed sweeps
    static bool TimedTrapSwitch(const NavGraph& nav, s32 sw);
    // Whether a drill comes up and down in the gap the hop crosses (hungAcross: the hop ends hung from the far ledge)
    static bool DrillInHopGap(const NavGraph& nav, const NavEdge& hop, bool hungAcross);
    // AO, saving them: whether to roll under the drill alone (the first `lead` edges of `count` timed through drills) and stop:
    // the whole stretch is not clear (a hop on by another drill never out of the way at the same time) and the roll alone is
    static bool RollAloneClear(std::size_t count, std::size_t lead, bool wholeClear, bool rollClear);
    // The first `lead` edges of the way, and on along the floor the same way by walks (a roll) until out from under any drill
    // (SweepOver): empty if there is no getting out that way within four cells
    static std::vector<s32> RollOutPast(const NavGraph& nav, const World& world, const std::vector<s32>& path, std::size_t lead);
    // AE, a timed leg: what is held as he lands from a fall so that he walks out of the landing, for the edge the path goes on with
    // (null: it ends with the fall): the way of a walk, else nothing
    static u32 LandWalkBits(const NavEdge* next);
    // (AE, saving them) whether the walk out of a landing at x,y (half scale) goes towards an awake Slog of its floor within ten cells ahead
    // (or stays level with one right at it): there he stands the landing as before. The walk out was made for the trap door over the Fleeches
    // of Secret 13 where what comes after him is behind him; Brewery 14's drop under PullRing#3008: landed at 1287,460, the Slog at 1320.
    static bool SlogAheadOfLandWalk(const std::vector<SlogAt>& slogs, s32 x, s32 y, bool half, bool left);
    // AE: the cell a run into a roll is to have begun by, for a roll that ends at endX going `way` (-1 left, 1 right): 3.5 cells before it
    // (the roll goes five cells and is pressed 1.5 cells before this one)
    static s32 RollBy(s32 endX, s32 way, s32 cell)
    {
        return endX - way * (7 * cell / 2);
    }
    // AE: walked in off the top of a hoist under a drill that goes over his head: the drill reaches the top cell (here) while he walks
    // off it, frames 0 to 9, or the next cell while he stands in it before he is down, frames 9 to 18 (the drill kills within 3 of him,
    // 6 with the frame's slack)
    static bool WalkInGot(const SweepAt& sweep, s32 hereX, s32 nextX, s32 y, s32 tall);
    // AE: the cell of his floor to go on to so that Mudokons waiting on a floor over it, who walk off the end `fall` leaves from, come
    // down after him: the nearest one 36 or more past that end the way they walk (-1: none)
    static s32 FetchStand(const NavGraph& nav, const NavEdge& fall, s32 line, bool half);
    static bool SweepsClear(const NavGraph& nav, const World& world, const std::vector<s32>& path, std::size_t count, s32 late = 0, bool rolled = false, bool ran = false, s32 dwell = 0, std::size_t upright = 0, s32 slack = 9);
    // (AE, saving them: where the way on out of a cover to `far` goes into a roll, the cell it is to begin by; 0: none)
    static s32 ZRollBy(const Bot& bot, const NavGraph& nav, const std::vector<s32>& path, std::size_t far);
    // The same for a roll from a crouch where he is, frame by frame as it was measured: for a row of drills that
    // SweepsClear's margins never find a moment under
    // Whether he can stand up where he crouches at x, y and stay stood for that many frames, clear of drills
    // A thing that falls over and over comes down on him stood at x, y (AE's FallingItem)
    static bool UnderFaller(const World& world, s32 x, s32 y, bool half);
    // One that comes down between x1 and x2 on the floor at y, or none
    static const RockAt* FallerBetween(const World& world, s32 x1, s32 x2, s32 y, bool half);
    // The frames until it lands on the floor at floorY, from where it waits at topY
    static s32 FramesToSmash(const RockAt& r, s32 topY, s32 floorY);
    // A follow me now gets the Mudokon at mudX past the things that fall between it and toX unhurt, if it sets off that many
    // frames after
    static bool FollowMeClear(const World& world, s32 mudX, s32 floorY, s32 toX, bool half, s32 topY, s32 setOffMin, s32 setOffMax);
    // A Mudokon that follows him and has stopped off the lift he waits on, near enough to come on to it: the end of the lift to
    // step to, for it to come on after him (0: none). walksOnCounts: (the Barracks' path 10) one still on the move is not stopped
    static bool StepsToTheLiftsFarEnd(bool isAe, bool saves, bool barracksOrBrewery);
    static s32 OffLiftFarEnd(const Entity& e, const LiftAt& lift, bool walksOnCounts);
    // (AO) A Slig asleep and not taken over on the screen of x,y: a word there wakes it (AO Slig::Brain_Sleeping:
    // kEventSpeaking, anywhere on its screen), and so does a walk near it (kEventNoise): sneak, and say nothing
    static bool AoSleeperOnScreen(const NavGraph& nav, const World& world, s32 x, s32 y);
    static bool StandClear(const World& world, s32 x, s32 y, bool half, s32 frames);
    // (AO, leading them) A fall off a lift's stop: the one following him stays on the lift, which has no floor's end for it to be
    // called down off (the call down), and the lift is left at that stop. The Rupture Farms return's path 7: #3006 led down from the
    // top by the fall off the stop of 694 to the portal's floor of 814: it stood on the lift at 440,694 for good.
    static bool AoLeadFallOffLift(const NavGraph& nav, const NavEdge& e)
    {
        return e.mKind == EdgeKind::eFall && nav.Nodes()[e.mFrom].mLiftStop >= 0 && nav.Nodes()[e.mTo].mLiftStop < 0;
    }
    // The screen to talk to a Mudokon from (at mudNode), minHalfCells..maxHalfCells off on its floor (and altLine) on the given side
    // (0: either): its own if there is a place for it there, else -1 (any screen)
    static s32 TalkCamera(const NavGraph& nav, s32 mudNode, s32 minHalfCells, s32 maxHalfCells, s32 side, s32 altLine);
    // Whether there is a cell to talk from, minHalfCells..maxHalfCells off mudX on its floor (line) on the given side, that
    // he can stand up in (not under a low ceiling), safe, and on the Mudokon's screen (mudCam; < 0: any)
    // (AE, saving them) A cell of the portal's screen (cam) off the portal at `left`,`py` by minOff (scaled) if on its floor, any floor
    static bool DovesSpotAny(const NavGraph& g, const World& w, s32 n, s32 cam, s32 left, s32 py, s32 scale, s32 minOff);
    // (AE, saving them) Crouched at cell `cur` under flying mines at the end of a ledge, whether the edge `off` is a fall from it
    // to a cell no further than a grid step off that a roll over the edge can take, in the time between the mines
    static bool RollsOffUnderMines(const NavGraph& nav, const BombCycle& bombs, s32 cur, const NavEdge& off);
    static bool StandCellBy(const NavGraph& nav, s32 line, s32 mudX, s32 minHalfCells, s32 maxHalfCells, s32 half, s32 side, s32 mudCam);
    // The frames he can stand at the cell from `from` on before a mine meets him, up to `within` (within + 1: none does;
    // 0: one whose way isn't known yet can)
    // (up: how tall he is there, standing or as low as a roll leaves him)
    static s32 MinesClearFor(const NavGraph& nav, const BombCycle& bombs, s32 node, s32 from, s32 within, s32 up = kStandUp);
    // How tall he is to the mines standing, and at most along a roll (crouched as it starts and ends: RollClear)
    static const s32 kStandUp = 53;
    static const s32 kRollUp = 34;
    // The cell run to along the floor from `from`, by cells each clear as he goes by, where he can stand longest once
    // there before a mine meets him, if that is at least `frames` (else -1), and how long (clear)
    // (rolled: that it is rolled to, under where the mines go by too high for that and not for a run)
    // AO: the index in `path` of a hoist up that walks along plain floor its way lead to, grabbed facing that way, its foot
    // four cells or more ahead of abeX (then the walk and a running jump that catches its ledge are one run, no stop under
    // it), else -1
    static s32 RunIntoJump(const NavGraph& nav, const std::vector<s32>& path, s32 abeX, bool half);
    // AO: whether a running jump taken off at `takeoff` on the floor at `y` the way `left` says would go into an open bird
    // portal there (Abe::Motion_34_RunJumpLand and the run's hop: VIntoBirdPortal(3), three cells ahead of the takeoff, and
    // he takes off a cell on from where the hop is pressed at a run)
    // AO: whether Abe stood at x,y is too near a bird portal to chant it open: its doves fly from him there
    // (BirdPortal::IsScaredAway: within 75 of it and 30 of its floor). From the ledge over it he is not: Rupture Farms'
    // path 15, the rock sack's ledge of 8757,694 over the portal of 8761,794 (GetRocksTask::PortalBeforeSack).
    static bool ChantScaresPortal(const NavFeature& portal, s32 x, s32 y);
    // AO: whether a chant now would have a claw (SecurityClaw, World's eSecurityOrb) on his screen zap him while he holds
    // throwables: the zap drops each of them live (Abe::VTakeDamage, eSecurityClaw: thrown about with VTimeToExplodeRandom),
    // and the grenades go off round him. Rupture Farms' path 15: back on the ledge of 8757,694 with grenades from its boom
    // machine, the portal of 8761 below chanted open under the claw of 8544, dead each time.
    static bool ClawScattersThrowables(const World& world, const NavGraph& nav, const AbeState& abe);
    // A flying mine within 100 px of the leg and 150 above or below it: a leg ZCrossing sends direct is cut at its stop and timed step by step then (Scrabanian 6, f=171895)
    static bool MineOnLeg(const std::vector<BombCycle::Seen>& bombs, s32 fromX, s32 toX, s32 y);
    static bool JumpIntoOpenPortal(const World& world, const NavGraph& nav, s32 takeoff, s32 y, bool left, bool half);
    static bool PortalJump(const World& world, const NavGraph& nav, const NavEdge& portalEdge, s32 abeX, bool left, bool half, s32* takeoff);
    static bool OpenPortalWithin(const World& world, const NavGraph& nav, s32 x, s32 y, bool left, bool half, s32 cells);
    static s32 MineRefuge(const NavGraph& nav, const BombCycle& bombs, s32 from, s32 frames, s32* clear = nullptr, bool* rolled = nullptr);
    // The frames a walk (or run) from one cell to another along its floor takes, about
    static s32 WalkFrames(const NavGraph& nav, s32 from, s32 to, bool run = false);
    // Whether the cells along the floor from one to another are each clear of mines as he goes by, walking or running
    static bool WayClearOfMines(const NavGraph& nav, const BombCycle& bombs, s32 from, s32 to, bool run, s32 up = kStandUp);
    static bool RollClear(const NavGraph& nav, const World& world, const std::vector<s32>& path, std::size_t count);
    // The drill that reaches a cell and runs as things are, or null
    static const Entity* SweepOver(const NavGraph& nav, const World& world, s32 node);
    // A lift ride (a lift edge) whose way goes through where a drill goes along across the shaft between its stops
    static bool LiftThroughSweep(const NavGraph& nav, const NavEdge& ride);
    // The drill that goes across a lift ride's shaft (LiftThroughSweep), or null
    static const NavFeature* LiftSweep(const NavGraph& nav, const NavEdge& ride);
    // Whether a ride from y0 to y1 on the lift at x, begun `late` frames from now (the platform moving 4 a frame two frames
    // after the pull), keeps him and one beside him (within 30) clear of every drill as the world has them
    // A fall from x0,y0 down to x1,y1 (walked off: 3 frames to the edge, then the drop, about 1.8 a frame faster each frame) that
    // goes by no drill on its way down: his box at each frame of it, give or take 6 frames, met by none, late frames on. The
    // Rupture Farms' path 16: the fall 3637,795 -> 3562,1174 goes past the drill of 3571..3595,1084..1107 near its end; leading
    // #9008 down it, he fell into the drill twice.
    static bool FallClear(const World& world, s32 x0, s32 y0, s32 x1, s32 y1, bool half, s32 late);
    static bool RideClear(const World& world, s32 x, s32 y0, s32 y1, bool half, s32 late);
    // The lever or ring that stops a drill for good and can be got to from a cell without passing any drill
    static const Entity* StopFor(Bot& bot, const Entity& drill, s32 from);
    GoToTask(std::string name, std::function<bool(s32 node)> isGoal);
    // The cell at a world position
    static std::unique_ptr<GoToTask> To(Bot& bot, s32 x, s32 y, bool half);
    // Got to the cell, or to the one beside it on its screen for a cell by a screen's edge (NavGraph::AtScreenEdge).
    // regions: the plan's (Domain::mRegions), when the cell is a crossing's end: the one beside it only in the same one
    // from: where he sets off from, if known (AO: whether the cell over a screen's edge is the side he goes to)
    static std::function<bool(s32 node)> CellGoal(const NavGraph& nav, s32 target, const std::vector<s32>* regions = nullptr, s32 from = -1);

    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // AE: the Slig that stands guard (awake, not on a beat) on the floor at y within ten cells of x, or null. It
    // turns where it stands, by a wait the game draws, and shoots what it sees in front of it on its floor; what
    // hangs from the end of its floor it does not see (measured in the Barracks' first path, the guard at 2137,1739:
    // hung at 2087 for 150 frames with it turned his way).
    static const SligAt* Sentry(const World& world, s32 x, s32 y, bool half);
    // It has begun to turn its back to x: from now it looks away for as long as it ever does (there, 9 frames
    // of the turn and 30 at least stood, against the 24 it takes him to pull himself up)
    static bool TurnsFrom(const SligAt& slig, s32 x);
    // (AO, saving them: the side a meat thrown as he is let out comes down on, towards the pack that is up and about on his floor, and the throw: false when there is no
    // pack of two or more or no throw puts meat down that way)
    static bool ArrivalTowardPack(const NavGraph& nav, const World& world, const NavNode& here, bool& left, s32& kind);
    // (AO, saving them: the decisions of a fall off a ledge, of the arrival's throw and of a landing out of a portal on a pack's floor, each one a function of what it
    // was told, for the tests)
    static bool RunsOffTheFall(bool onAlong, bool wallBy, bool pack);
    static bool ArrivalDone(s32 frames, s32 seen, bool after, bool packNear);
    static bool DoneOnLanding(const NavGraph& nav, const World& world, EdgeKind kind, s32 cur, s32 builtTo, bool ae, bool saves);
    // AE, saving them: a wired follower is not taken onto the screen of a sleeping Slig (it runs, and a run is a noise that wakes it)
    static bool WiredFollowerPastASleeper(const World& world, bool saves, s32 camFrom, s32 camTo, const NavGraph& nav);
    static bool StopSlidesIntoWall(const NavGraph& nav, const NavNode& stopAt, bool left);
    // Hung from the ledge at that cell with such a guard on its floor: now is when to pull himself up. The guard
    // has begun to turn its back, and no other Slig comes to where it sees that floor in the frames it takes him
    // to be up and off it (there, the one whose beat on the floor below ends at 1912: it shot him at 2087,1738 as
    // he came up). why: the Slig waited for.
    static bool UpBehind(const NavGraph& nav, const World& world, s32 ledge, const SligAt** why);
    // AE: a Slig that waits for a noise (Brain_33_Paused: no timer, it never turns by itself) stands at motion 0 with its face to the
    // ledge he hangs from: the moment it turns its back never comes, and the hang fails at once (it is not waited for either way: its
    // back turned it is the other Sligs' part, UpBehind's last loop)
    // AE: it has turned away from x and walks to the other end of its beat (not one that comes, nor one still turning)
    static bool WalksAwayFrom(const SligAt& slig, s32 x);
    static bool NeverTurns(const SligAt& guard, s32 ledgeX);
    // What a hang does this frame: wait (the moment is not here, within the frames given it), up (it is), or give up (the wait ran
    // out). Never up in the face of what was waited for: a wait that runs out is a failure, for another moment or another way.
    enum class HangMove : u8
    {
        eWait,
        eUp,
        eGiveUp,
    };
    static HangMove HangMoveFor(bool wait, s32 waits, s32 limit);
    // The frames a hang waits under a Slig that waits for a noise before it is given up (two rounds of a walker's beat), and under any other
    static constexpr s32 kNoiseHangWaitsMax = 600;
    // The frames after a run jump past a Slig that waits for a noise in which its one certain hit is expected
    static constexpr s32 kHitExpectedFrames = 90;
    static constexpr s32 kHangWaitsMax = 3000;
    // Whether a run jump past a Slig that waits for a noise (one hit is certain, it hears the run) may be begun at this health: only a whole one
    static bool WholeForTheHit(s32 healthFp);
    // AE, saving them: a Slig that walks the ledge's floor and has not its back to the ledge for the pull up (UpBehind
    // does not see the ones that walk). why: that Slig.
    static bool PullUpSeen(const NavGraph& nav, const World& world, s32 ledge, const SligAt** why);
    // AO: an edge that ends hung from the ledge of a floor across a gap, caught in a hop or a running jump (its feature an
    // edge's), and pulled up from
    static bool CatchesLedge(const NavGraph& nav, const NavEdge& e);
    // AO: whether a way (edges of nav) has a hop on it that catches the far ledge of a gap: he hangs there, where the retry's delay can be spent out
    // of the Sligs' line (the delay is kept for the cell he stands on where none follows)
    static bool WayHangs(const NavGraph& nav, const std::vector<s32>& path);
    // AO: whether, hung at abeX,abeY from a ledge that a running jump e caught on its way, he lets go: the jump was for the floor under
    // him (a cell of e's landing's floor right under where he hangs). RuptureFarms' return path 7, the way back west from 4361 over the
    // mines to 3612,1275: it caught the ledge's end of 3587,1178 on its way down, he climbed up, and the moving bomb's place shut him in.
    static bool LetsGoAfterJump(const NavGraph& nav, const NavEdge& e, s32 abeX, s32 abeY);
    // AO: a Slig awake on that cell's floor (at its height) and screen: one that sees him come up from hanging there, as a
    // hanging Abe it does not (Slig::VOnSameYLevel). why: that Slig.
    static bool SligOnLedgeScreen(const NavGraph& nav, const World& world, s32 ledge, const SligAt** why);
    // Whether he stays hung from the ledge `top` caught by lastEdge for that Slig (SligOnLedgeScreen): not on a way he runs
    // as chased (SetChased): the Slig a lever makes that he runs ahead of to chant at as it comes
    static bool HangsForLedgeSlig(const NavGraph& nav, const World& world, s32 top, s32 lastEdge, bool chased, const SligAt** why);
    // AO, saving them: hung after a hop or a running jump, stays hung until the pull up and the run on are out of every Slig's line
    // (BeatWayTask::PullUpWindowOpen), not on a way he runs as chased: the Slig a lever makes comes to him to be chanted at
    static bool HangsForPullUpWindow(const NavGraph& nav, const World& world, s32 top, s32 lastEdge, bool chased);
    // AO: a hop or a running jump over a gap that lands him stood on the floor of a Slig awake that faces the landing, or asleep near
    // enough to wake at it (its mWake), where a jump from the same floor catches the ledge of that cell instead
    static bool LandsBySligWithCatch(const NavGraph& nav, const World& world, const NavEdge& e);
    // AO: whether a running jump that catches a rim is worth taking: only where the plain jump to the same cell lands by a Slig
    // (LandsBySligWithCatch); with none watching the landing the way is the plain one. True for any other edge.
    static bool CatchingRunJumpWanted(const NavGraph& nav, const World& world, const NavEdge& e);
    // Whether one of these Sligs, awake on the screen of `at` and at its level, sees him chant there
    static bool ChantSeenBy(const NavGraph& nav, const std::vector<SligAt>& sligs, const NavNode& at);
    // (AO) Whether a Slig awake and not taken over, of the level of `at` and on its screen, listens to a noise (SligAt::mListening)
    static bool ListeningSligOnLevel(const NavGraph& nav, const std::vector<SligAt>& sligs, const NavNode& at);
    static constexpr s32 kListenWaitMax = 600;
    // A crossing through the bird portal `edge`: done at a cell of `goal`, or, where the plan's next crossing `next` starts on the floor
    // the portal's landing is on, at a cell of that floor it starts from or from which another edge goes where it goes. The portal lets
    // him out where it does, not at a cell, and the walk to the landing cell and on is time stood in the open: the Stock Yards' path 1,
    // Secret B, out at 4436,1278 for 4386 (the next crossing the running jump from 4386 to 4536, the hop from 4436 there too) with the
    // Slig of 4711 facing him, shot as he walked back. (Not any cell of that floor: done where it let him out, the plans from there
    // went other ways, and the Stock Yards' path 2 lost #9006.)
    // Whether an awake Slig of his scale is level with him on his screen: it shoots him where he stands
    static bool SligHasHimInLine(const NavGraph& nav, const World& world, s32 x, s32 y, bool half);
    // Whether the fall `e` lands in the line of an awake Slig (SligHasHimInLine at its landing)
    static bool FallLandsInLine(const NavGraph& nav, const World& world, const NavEdge& e);
    // watched: an awake Slig is on the landing's screen (the Stock Yards' path 3, three, chasers a zone of the landing lets out among
    // them): done at once, at any cell within three of the landing on its floor, whatever the next step is, as he walks back from where it
    // let him out to the landing cell and the chasers drop onto his floor.
    // Whether an awake Slig of the landing's screen is one that looks at the landing: a shooter of the background, or one on the landing's floor (its y
    // within 30 px, 15 in the half-size scale's own px) of the landing's
    static bool SligWatchesLanding(bool zShoot, s32 sligY, s32 landY, bool landHalf)
    {
        return zShoot || std::abs(sligY - landY) * (landHalf ? 2 : 1) <= 30;
    }
    static std::function<bool(s32 node)> PortalLandingGoal(const NavGraph& nav, s32 edge, s32 next, std::function<bool(s32 node)> goal, bool watched = false);
    // AE, saving them, FeeCo: wait before the step out of a shadow to a hoist because of this Slig (topSlig: of the floor it comes up on)
    static bool HoistSortieWaits(const SligAt& slig, bool topSlig, bool hoistTopHidden, s32 hoistTopX, s32 hereX);
    // AE, saving them: out of cover at hereX to the next cover at coverX behind a Slig's back, by its own timer (see Tasks.cpp)
    static bool OutBehindItsBack(const SligAt& slig, s32 hereX, s32 coverX, s32 need, bool heard = false);
    static bool ComesBackBefore(const SligAt& slig, s32 x, s32 camX1, s32 camX2, s32 need);
    // (AO) whether to wait under a hoist for the back of a Slig of the floor he stands on (topSlig false) or of the one above, at x
    static bool ClimbSortieWaits(const SligAt& slig, bool topSlig, s32 x);
    // A Slig's beat goes over x: it turns 14 short of each end (ZCrossing::kTurnShort), so it walks by there and is seen to be at x on its way
    static bool BeatCrossesFoot(s32 beatMin, s32 beatMax, s32 x)
    {
        return beatMax > beatMin && x > beatMin + 14 && x < beatMax - 14;
    }
    static constexpr s32 kClimbHereBack = 20;
    static constexpr s32 kClimbTopBack = 60;
    static constexpr s32 kClimbSligWaitMax = 600;
    // AE, saving them: the frames a leap out of a cover to a landing in the open takes on from the landing to the next cover: the
    // turn if the way on faces the other way and the walk over the open edges to that cover (0 for a landing in a cover)
    // (AE, saving them) whether a lead out of a cover waits instead of going at the best frame, where some of the Sligs would still see it: with one following, up to 1,500 waits
    static bool LeadWaitsAtBest(bool follower, s32 spotters, s32 waited)
    {
        return follower && spotters > 0 && waited < 1500;
    }
    // (AE, saving them) the arm of a word or a slap reaches 26 px on the side he faces (13 the other way), more than his box at rest: whether that box is not wholly in one cover at x,y
    static bool LeadHoldKeeps(bool owned, s32 holdSince, bool settled);
    static bool LeadWordDue(s32 now, s32 holdSince, s32 wordAt);
    static bool StepStaysInCover(const NavGraph& nav, s32 toX, s32 toY, s32 fromX, s32 fromY);
    static bool LeadRunStop(const NavGraph& nav, s32 x, s32 y, s32 dist);
    static bool SpeechShows(const NavGraph& nav, s32 x, s32 y, bool facingLeft);
    // (AE, the Barracks, leading) the frames of a walk and of the short run over dist px to the next cover, and which of them a window of that
    // many certain frames lets go: 0 none, 1 the walk, 2 the run (-1 for a gait that cannot be had)
    static s32 LeadWalkFrames(s32 dist);
    static s32 LeadRunFrames(s32 dist);
    static s32 LeadChoose(s32 certain, s32 runFrames, s32 walkFrames);
    // (the frames a leg is shorter than the window by: the window is certain already (least stands seen, 1.5 px a frame at the most); measured windows are 12 wide, aimed 6 in)
    static constexpr s32 kLeadMargin = 5;
    static constexpr s32 kLeadLaps = 4;
    static s32 OpenChainAfterLeap(const NavGraph& nav, const std::vector<s32>& path, std::size_t lead);
    // The wait for the Sligs of a ledge to turn away goes on for 1500 frames at most, then he goes up
    static bool LedgeWaitOn(s32 waits, bool go, s32 comes)
    {
        return waits < 1500 && (!go || comes < 60);
    }
    // AE, saving them all: whether every Slig that turns where it stands by its timer has its back to him for as long as each
    // step of the way from cur sees him (what the long comment at its definition says). why: the Slig that does not
    static bool TimedSligsClear(const World& world, const NavGraph& nav, s32 cur, const std::vector<s32>& path, std::string& why);
    // (AO) The step of path (edges from the cell cur) that goes onto the screen of Slig spawners a claw's alarm lets out with
    // that alarm on now (Domain::AlarmLetsOut), along a floor from cur; -1 when none. frames: the alarm's length, when given.
    // What the Scrab's run covers while he stands in a landing: its 14 run frames are 100 px (Scrab.cpp's table), the landing is stood in 18 frames
    // (measured), and it has him within a box's reach (37) of where it is
    static constexpr s32 kScrabRunPx = 100;
    static constexpr s32 kScrabRunFrames = 14;
    static constexpr s32 kLandStandFrames = 18;
    static constexpr s32 kScrabBoxReach = 37;
    static constexpr s32 kLandRunReach = kLandStandFrames * kScrabRunPx / kScrabRunFrames + kScrabBoxReach;
    static bool HoldsRunThroughLanding(EdgeKind kind, s32 gap);
    static u32 LandRunAfter(const NavGraph& nav, const World& world, const std::vector<s32>& path);
    static s32 AlarmEntry(const NavGraph& nav, const World& world, s32 cur, const std::vector<s32>& path, s32* frames = nullptr);
    // AE, saving them: the frames from the cell path[first] starts at that he is in the open: up to the first shadow or well, or
    // (oneFloor) the first step that takes him off that floor, counted as TimedSligsClear counts the steps. windows, when given,
    // gets the floor and the frames of each stretch of them seen from.
    struct SeenWindow
    {
        s32 mY;
        s32 mFrom;
        s32 mTo;
    };
    static s32 FramesSeenFrom(const NavGraph& nav, const std::vector<s32>& path, std::size_t first, bool half, bool oneFloor, std::vector<SeenWindow>* windows = nullptr);
    // AE, saving them: the drop onto a Slig's floor is made when it is behind his way on from the landing, walking away from him
    static bool SligBehindWayOn(const SligAt& slig, s32 landX, bool goesLeft);
    // The quiet a drop onto a Slig's floor asks for, for a way on that is seen for that many frames: the way's own, and 10, 120 at most
    static s32 HopQuietAsked(s32 seen)
    {
        return std::min(120, seen + 10);
    }
    // The waits for a drop onto a Slig's floor are 600 frames at most: then it is made blind, but not with Mudokons to save: the step fails
    // (with Mudokons to save it goes on for 600 more, for the moment HopLateGo gives, and only then does the step fail)
    static bool HopWaitFails(bool saves, bool waits, s32 waited)
    {
        return saves && waits && waited >= 1200;
    }
    // After the first 600 waits, with Mudokons to save: the drop is made when every Slig of the landing's floor is clear of it (off its
    // screen and facing away, or behind his way on) and that has just begun, or has held for 600 steps. Never part way through a stand.
    static bool HopLateGo(bool clear, s32 clearFor)
    {
        return clear && (clearFor <= 1 || clearFor >= 600);
    }
    // Whether a Slig of the landing's floor is clear of the landing: off its screen and facing away from it, or behind his way on
    static bool SligClearOfLanding(const SligAt& slig, bool onLandingScreen, s32 landX, bool goesLeft)
    {
        return onLandingScreen ? SligBehindWayOn(slig, landX, goesLeft) : slig.mFacingLeft != (slig.mX > landX);
    }
    // AE, saving them: the OWNER of an errand across floor a Slig walks (OpenPiece.hpp, research/ae_mines5_plan.md section 7). From the key
    // press of the first edge of path to the next safe place (a shadow, a well, the floor changing, or the car he boards: kBoardCar more)
    // he is in the open; the piece may begin only when no Slig of that floor can be on its screen in that many frames and 10, and no moving
    // beam is on him in any of them. mFrames: the open frames; mCertain: the least frames before a Slig can; mBeam: the beam clears it.
    struct OpenVerdict
    {
        bool mGo = true;
        s32 mFrames = 0;
        s32 mCertain = 0;
        bool mBeam = true;
        // The piece ends in a mine car he boards (he is safe in it)
        bool mCar = false;
        // The most frames a Slig of that floor can ever be certain away for (OpenPiece::MostCertain, least over them: kForever for none)
        s32 mMost = OpenPiece::kForever;
        // No certain window can ever come: a Slig of the floor is always back on the screen sooner than the piece is long (MostCertain), or a unit
        // of it is longer than the beam is ever away from its place (mBeamNever). The piece is then not owned by OpenPiece (see OpenOwns).
        bool mNever = false;
        bool mBeamNever = false;
    };
    static OpenVerdict OpenPieceGo(const Bot& bot, const std::vector<s32>& path);
    // Whether OpenPiece owns the piece of path (the three callers): not when no certain window can ever come (v.mNever), nor when the first edge is
    // marked (Bot::MarkNoWindow): then the older rule of the step decides, logged once. A unit that the beam never lets go (v.mBeamNever) on an
    // edge not marked yet fails the step with kNoWindow and marks it (fail is set, and false returned).
    bool OpenOwns(Bot& bot, const std::vector<s32>& path, const OpenVerdict& v, const char* what, TaskStep& fail);
    // The frames of one edge of an open piece
    static s32 OpenEdgeFrames(const NavGraph& nav, const NavEdge& e);
    // AE, saving them: whether a Slig on the floor of the next hoist up lets him come up to its ledge at x (it walks away for long
    // enough). A Slig that turns where it stands by its timer has no beat to walk, and is TimedSligsClear's, not this one's: true.
    static bool NextHoistSligClear(const SligAt& slig, s32 x);
    // From that cell, with such a guard between him and a hoist three cells on that faces him: where the running
    // jump that catches the hoist takes off (0: no such jump). Measured in the Barracks' first path, from a stand
    // at 2087,1739 behind the guard at 2137: the run is one he can jump from two cells on (off at 2137, the hop
    // held from the start), and the jump catches the hoist in the very next cell: hung from 2162,1660 eleven
    // frames after the run began, where walking there and jumping up at it takes some forty with it a cell off.
    // The walkthrough's "hoist up and quickly run and jump up to the next ledge above him".
    // hurry: off the floor of a Slig that has woken, where one further on than the hoist counts too
    static s32 JumpUpPastGuard(const NavGraph& nav, const World& world, s32 cell, const NavEdge& hoistUp, bool hurry = false);
    // The frames from hung to up (24) and to off its floor by a running jump (12), and some over
    static const s32 kUpAndOff = 60;
    // Never faster than this (Mudokons in tow don't stop at wheels when they have to run to keep up)
    // Crouched on purpose for a drill that goes over his head, till the way under it is clear
    bool Ducked() const
    {
        return mSweepDuck;
    }
    // (AE, saving them: crouched in a cover on purpose, timing the Sligs of the background, ZStance: whoever runs this
    // walk leaves Abe down. Bonewerkz' Secret 22: crouched at 637,360 for the walk to the Mudokon of 562, stood up by the
    // rescue and down again for 9,000 frames.)
    bool ZDown() const
    {
        return mZStanceEdge >= 0 && !mZStanceUp;
    }
    // Crouched by a UXB on the way: whoever runs this walk leaves Abe down
    bool Disarming() const
    {
        return mDisarm != nullptr;
    }
    void SetTopGait(Gait gait)
    {
        mTopGait = gait;
    }
    // Run whatever is about: for getting away from what has already seen or heard him
    // Seen, every step of it is sneaked: for a wait with Fleeches about that have taken no notice of him
    void SetQuiet(bool quiet)
    {
        mQuiet = quiet;
    }
    // (AO, saving them) Settled at that cell now: whether that is the sixth return to the cell he was at before the last one, over
    // and over (A, B, A, B, A, B, A). The Stock Yards' path 6 and Rupture Farms' path 18 went back and forth for 12,000 frames
    // a time with no word in the log, until the 400 steps were up.
    bool TurnedBack(s32 node);
    s32 TurnBacks() const
    {
        return mTurnBacks;
    }
    s32 TurnCell() const
    {
        return mTurnCell;
    }
    s32 TurnPrev() const
    {
        return mTurnPrev;
    }
    static const s32 kTurnBacksMax = 6;
    // (AO, saving them) Leading, at the cell of a lift's stop with the lift to be ridden: whether to wait first, for a Mudokon seen
    // following within 200 px on his level that is not on the platform yet (the lift is ridden from the middle of it: only
    // with them on it). Rupture Farms' path 15, #5004 and #4002 stopped at 9656, off the platform of 9670..9744, as he rode.
    static bool LeadLiftWaits(const NavGraph& nav, const World& world, const AbeState& abe, s32 cur);
    // (calls, each two frames)
    static const s32 kLeadLiftWaitMax = 150;
    // Frames he spends where he is before the leap out of a cover that is timed by the Sligs in the background
    void SetZHold(s32 frames)
    {
        mZHold = frames;
    }
    // A gate on the way shut by a lever he can get to: the lever is pulled (Work together's ways, which go through a
    // pen whose lever opens one gate as it shuts the other)
    void SetPullGates(bool pull)
    {
        mPullGates = pull;
    }
    // Leading: the ones following told to wait while he goes past a thing that falls over and over on his own, to be told
    // to follow again from there (AE saving them)
    bool FallerLeading() const
    {
        return mFallerLead != 0 || mBgSplit != 0;
    }
    // Leading: the ones following told to wait under Sligs in the background while he crosses alone (the Brewery)
    bool BgSplitting() const
    {
        return mBgSplit != 0;
    }
    // (AE, saving them, the Barracks: 2 while he is off bringing a lift for the ones he leads, see mLiftStage)
    s32 LiftStage() const
    {
        return mLiftStage;
    }
    // Leading: the ones following split up at a fast drill, to be led under it one at a time (AE saving them, FeeCo):
    // whoever of them follows from there is led on
    bool DrillSplitting() const
    {
        return mDrillSplit != 0;
    }
    // The frames he stays at the goal once there, kept clear of drills with the way (DisarmTask: crouched by a UXB
    // and up again)
    void SetDwell(s32 frames)
    {
        mDwell = frames;
    }
    // The frames he stands at the goal once there, doing what he came for (a lever's pull), that an AO Slig walking off
    // ahead of him has to leave him before it turns (WalkStep's "behind its back")
    void SetStand(s32 frames)
    {
        mStand = frames;
    }
    // Crouched where the way ends (a roll's end), he stays down: what comes next is done crouched
    void SetStayDown()
    {
        mStayDown = true;
    }
    // AO, saving them: hung at this node he is done, whatever the holds for a hang (a greeting follows that times the climb itself)
    void ErrandHang(s32 node)
    {
        mErrandHang = node;
    }
    void SetHurry(bool hurry)
    {
        mHurry = hurry;
    }
    // AO: a take-over from a rim he hangs under (DomainStep::mWindow): hung there until the Slig `target` is on the screen and none of
    // `level` is, for the whole chant (BeatWayTask::WindowOpen), up only then
    void SetWindow(u32 target, std::vector<u32> level)
    {
        mWindowTarget = target;
        mWindowLevel = std::move(level);
    }
    // The plan's first thing is what this task is the end of (a lever pulled, gone through at once): the walk out of a landing is
    // for the one after it
    void SetPlanSecond()
    {
        mPlanSecond = true;
    }
    // As if chased all the way: at a run, and into the running jumps, rolls and drops from the run with no stop
    void SetChased(bool chased)
    {
        mChased = chased;
    }
    // AE: in a hurry, a roll that ends at the edge of a drop goes on off it with no stop, as AO's does (TimedDoorTask: the
    // way off a drill's floor after a ring's trap door, timed against what waits below)
    void SetRollOff()
    {
        mRollOff = true;
    }
    // Over the floors of Scrabs too, the way being by them or none (Bot::EdgeCostFn's pastScrabs)
    void SetPastScrabs(bool past)
    {
        mPastScrabs = past;
    }
    // The way down onto a floor Sligs walk is timed by whoever runs this walk, by their beats: none of its own waits
    // for them (SligLockTask, down behind the Slig it is to be seen by)
    void SetDropTimed()
    {
        mDropTimed = true;
    }
    // With Mudokons in tow: by a way they can come along (they walk and drop off ledges, nothing else), never
    // far ahead of them, never faster than a walk
    // Cells his way keeps out of, whatever the costs say
    void SetRefuse(std::function<bool(s32)> refuse)
    {
        mRefuse = std::move(refuse);
    }
    void SetLeading(bool leading)
    {
        mLeading = leading;
        if (leading)
        {
            mTopGait = Gait::eWalk;
        }
    }

private:
    // AE, saving them: crouched at the start of a row of drills along the floor (the cells of `path` on, at a roll),
    // the next roll to make, a cell or more on to one where he can stay crouched till the next, or a frame's wait.
    // False when the drills leave no way through in the frames looked at and where he is won't stay clear.
    bool LaneHop(Bot& bot, const std::vector<s32>& path, TaskStep& step);

    // What GoToTask::Next has found by the time it comes to the step along the edge in hand
    struct Way final
    {
        const AbeState& mAbe;
        NavGraph& mNav;
        s32 mCur;
        std::vector<s32>& mPath;
        bool mAtGoal;
        bool mLed;
        bool mZOther;
        std::size_t mSweepStop;
        bool mSweepWalk;
        std::size_t mSweepRoll;
        bool mWasDucked;
        const NavEdge& mFirst;
        bool mOverGap;
    };
    // The step along each kind of edge
    TaskStep RollStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep RunJumpStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep WalkStep(Bot& bot, const std::string& lastFailed, const Way& way);
    // (the running jump told of last by WalkStep's run into it)
    s32 mRunIntoJumpTold = -1;
    // (AO, saving them: the walk was cut short by the run on into the portal's jump, and the step is done: the portal is the next step's)
    bool mRanOnThrough = false;
    TaskStep FallStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep HopStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep ClimbStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep HoistDownStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep PortalStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep TeleportStep(Bot& bot, const std::string& lastFailed, const Way& way);
    TaskStep MountStep(Bot& bot, const Way& way);
    TaskStep RideLiftStep(Bot& bot, const Way& way);
    // Whether to wait before a lift ride from fromY on to toY for a Slig of a floor in between to turn its back to the shaft
    bool ShaftSligHold(Bot& bot, s32 fromY, s32 toY);
    // (AO) Held off the screen AlarmEntry finds till the alarm ends: true with the step to take
    bool AlarmHold(Bot& bot, const NavGraph& nav, s32 cur, const std::vector<s32>& path, TaskStep& step);
    TaskStep DismountStep(Bot& bot, const Way& way);
    std::string mName;
    std::function<bool(s32)> mIsGoal;
    Gait mTopGait = Gait::eRun;
    bool mQuiet = false;
    s32 mLastEdge = -1;
    // A lift ridden with the beast (RideLiftStep) that he has got off on to work: its edge, kept to until he is on again
    s32 mRideLiftEdge = -1;
    s32 mRideLiftSteps = 0;
    // (and the cell off its platform he gets on again from, where it stops at a floor: on the platform up works the lift)
    s32 mRideLiftOff = -1;
    // The last walk begun, from and to which cell and when, and how often one has gone straight back on it: see
    // GoToTask::Next, to and fro
    s32 mWalkedFrom = -1;
    s32 mWalkedTo = -1;
    s32 mWalkedAt = 0;
    // Presses to get on the beast that left him where he was (GoToTask::Next)
    s32 mMountPresses = 0;
    // When Elum was last called over to be got on
    s32 mCalledMount = -100000;
    s32 mToAndFro = 0;
    s32 mToAndFroWaits = 0;
    s32 mReflexes = -1;
    bool mPastScrabs = false;
    bool mHurry = false;
    bool mPlanSecond = false;
    bool mChased = false;
    bool mRollOff = false;
    bool mDropTimed = false;
    // Turned away from a running jump with a one-cell run-up, so that its run starts out of the turn
    bool mJumpTurned = false;
    // AO: stepped back a cell for a run up to a running jump whose takeoff is where he stood (RunJumpStep)
    bool mJumpBackedUp = false;
    // (AE, saving Mudokons: the running jump last told of in the log, with its run in the open under Sligs)
    s32 mJumpTold = -1;
    // AO: chants at a bird portal not open yet, before the way goes within three cells of it
    s32 mNearPortalChants = 0;
    // (AO, saving them: off the screen of a bird portal on the way whose doves are gone, and back, DovesOffStep)
    std::unique_ptr<GoToTask> mDovesOff;
    s32 mDovesOffs = 0;
    bool DovesOffStep(Bot& bot, const NavFeature& portal, TaskStep& out);
    // (AO: let out by a bird portal onto the level of Paramites that team up there, with meat: a piece thrown down on his screen at
    // once, for them to go after, before he goes on. 0 none, 1 to face and take it in hand, 2 to throw, 3 until they are after it.)
    s32 mArrivalFeed = 0;
    s32 mArrivalFrames = 0;
    bool mArrivalLeft = false;
    s32 mArrivalKind = 0;
    bool ArrivalFeedStep(Bot& bot, TaskStep& out);
    // (AO, saving them: the frames the chant for a bird portal waited for the Slig on the screen to go)
    s32 mPortalSligWaits = 0;
    // The frames waited at the top of a hoist for the Sligs below to walk away
    s32 mDropWait = 0;
    s32 mLastFrom = -1;
    s32 mSameSpot = 0;
    s32 mOffGraph = 0;
    s32 mSteps = 0;
    bool mWaited = false;
    // Frames spent waiting for a Slig to look the other way
    s32 mHiding = 0;
    // (frames waited for a Scrab on the ledge over him to be behind him, AO)
    s32 mLedgeScrabWaits = 0;
    // How long the nearest Slig of his floor has stood with its face to him (the way out of a shadow)
    s32 mNearStood = 0;
    // A Slig that stands (where, and the way it faces): the frame it was first seen to, and the last it was
    struct Stood final
    {
        s32 mX = 0;
        bool mLeft = false;
        u32 mSince = 0;
        u32 mLast = 0;
    };
    std::vector<Stood> mStood;
    // AE, a screen with Sligs that shoot from its background: the next move between its covers, if there is one
    // to make now
    bool ZWatched(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, TaskStep& step);
    bool ZMove(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, std::size_t far, TaskStep& step);
    // The same walked, from a cover he can't crouch in (on a lift, at the top of a hoist: down is something else there)
    bool ZWalk(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, std::size_t far, TaskStep& step);
    // The way out of a cover is a hop, a drop or a hoist: it waits there for the frame to make it on
    // (`lead`: the cells of floor before it, rolled if he is crouched and walked if he stands)
    bool ZLeap(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, std::size_t lead, TaskStep& step);
    // AE, saving Mudokons: down or up in a cover, for the way's first edge (logged as it changes); stood up and crouched
    // again and again in one cell, the way's first edge differing with the stance: the one he stood up for is left out
    // (mZAvoid), and the crouched one kept
    void ZStance(Bot& bot, const NavGraph& nav, s32 cur, bool up, s32 edge, const char* why);
    s32 mZStanceAt = -1;
    // AE, saving them, the Barracks: steps back into a cover for a leap that would start in the open
    s32 mZStepBacks = 0;
    bool mZStanceUp = false;
    s32 mZStanceEdge = -1;
    s32 mZStanceUpEdge = -1;
    s32 mZStanceFlips = 0;
    std::string mZStanceSaid;
    // Such a way was made and the cover it was for is not reached yet
    bool mZLeapt = false;
    // Frames such a way has been held back for flying mines over it
    s32 mZBombWait = 0;
    // (AE, saving them, the Barracks: how often a leap out of a cover was decided at once from the same cell for the same
    // edge, with him still there: ZLeap)
    s32 mZGoCell = -1;
    s32 mZGoEdge = -1;
    s32 mZGoCount = 0;
    // Where such a way lands with another to make from there, and the cover a step or two aside of it to go to
    // first (0: none)
    s32 mZSideAt = -1;
    // The cover he is in and the frame he came into it on
    s32 mZCoverCur = -1;
    // AO: the one owner of the way over a screen with Sligs in the background (ZCrossing.hpp)
    ZCrossing mZCross;
    s32 mZArrived = 0;
    // Leaps out of the cover he is in that would get him shot, left out of the way while another is looked for,
    // and none other found: the best of them is made
    std::set<s32> mZAvoid;
    bool mZSettle = false;
    s32 mZBest = -1;
    s32 mZBestBursts = 0;
    // The frame the leap was last timed on
    s32 mZPlanned = 0;
    s32 mZSideX = 0;
    // The frames waited in cover for them with no period known, and what was last said of it
    s32 mZWaits = 0;
    s32 mZSaid = -1;
    // (AE, saving them, the Brewery: the frame the ones he leads were last told to follow while he waits in a cover, ZLeap)
    s32 mZLeadTalk = -1;
    // (AO: the cell where the ride past a flying mine before a screen of Sligs in the background was last said to be timed)
    s32 mMinesFirstSaid = -1;
    // (AO: where to run on to from the landing of a ridden jump over a screen of Sligs in the background, 0: none)
    s32 mRunOnTo = 0;
    std::string mZWhat;
    // The next roll as last worked out: for which cell, cover and periods, the frame to make it on and where to
    s32 mZFrom = -1;
    s32 mZPeriods = 0;
    s32 mZFar = 0;
    s32 mZGo = 0;
    s32 mZHold = 0;
    // The cell a leap ends at under a cover that only hides him crouched (as worked out, and as gone for)
    s32 mZLowLand = -1;
    s32 mZCrouchAt = -1;
    // With no beat known: the frames waited for each Slig of the background to walk away
    s32 mZAwayWaits = 0;
    s32 mZTo = 0;
    // Chants at a bird portal that has not opened yet
    s32 mPortalChants = 0;
    // (AE, saving them, the Barracks' path 14, Secret 20: frames waited, before going down onto its bird portal's screen, for
    // the flying Slig over it to be elsewhere)
    s32 mSecretWait = 0;
    s32 mSecretChants = 0;
    // Times he was sent to two cells before an open portal
    s32 mPortalBacks = 0;
    // Times he was sent off to chant at a portal not open yet
    s32 mPortalOffs = 0;
    // Tries at a teleporter that goes off when its plate is stood on
    s32 mPlateSteps = 0;
    // Steps spent waiting for a Slurg to get out of the way
    s32 mSlurgWaits = 0;
    s32 mHopWaits = 0;
    // (AO) the frames waited for a Slig that listens to a noise of his to be done (ListeningSligOnLevel)
    s32 mListenWaits = 0;
    // (AO) the frames waited under a hoist for the Sligs of both floors to have their backs turned (ClimbSortieWaits)
    s32 mClimbSligWaits = 0;
    // (AO: frames held off the screen of Slig spawners while a claw's alarm that lets them out is on, AlarmHold)
    s32 mAlarmWaits = 0;
    // (AE save_all: the steps an open piece was held for, OpenPieceGo)
    s32 mOpenWaits = 0;
    // (AE save_all: the steps in a row the Sligs of the landing's floor have been clear of it, HopLateGo)
    s32 mHopClearFor = 0;
    // (the older rule of the step is in use, logged once, OpenOwns)
    bool mOpenNeverLogged = false;
    s32 mFallSligWaits = 0;
    s32 mFallSweepWaits = 0;
    // Frames waited before an electric wall for the Mudokons following to be clear of the plates that work it
    s32 mWallWaits = 0;
    // Frames waited in a shadow for the Sligs of its floor to walk away
    s32 mShadowWaits = 0;
    // (AE save_all, the Brewery's path 15: frames waited in a shadow for a way to the next that no Slig sees, FloorLegSeen)
    // (AE save_all, the Brewery: frames stood below a hoist for Sligs that turn where they stand, TimedSligsClear)
    s32 mTimedWaits = 0;
    // Over what a switch that keeps turning over shuts (see Next): waits for it, and whether he is on it now
    s32 mHangSeenWaits = 0;
    s32 mCycleWaits = 0;
    // (AE, saving them, Zulag 1: frames waited on a switch only seen turning over before, for it to turn over now)
    s32 mCycledBeforeWaits = 0;
    s32 mCycleSwitch = -1;
    bool mCycleOn = false;
    // The dash over it: where to, which way, and where the step in hand was to end
    s32 mCycleDashTo = -1;
    s32 mCycleDashDir = 0;
    s32 mCycleGoalX = 0;
    // Frames a move through Sligs' sight was put off for a Greeter's beam
    s32 mGreeterWaits = 0;
    // For each Slig about (as World::mSligs has them): the frame it last did anything but stand
    std::vector<s32> mSligMoved;
    s32 mHopFaced = -1;
    s32 mFallerWaits = 0;
    s32 mFallerLeft = -1;
    s32 mDrillWaits = 0;
    // (the hoist timed with 3 either side of him, not 12: no time for it in a whole stroke the wider way)
    bool mHoistNarrow = false;
    s32 mHoistCommit = -1;
    s32 mSlogHangs = 0;
    // (AO: the frames hung from a ledge caught across a gap while a Slig awake is on the screen of its floor)
    s32 mSligScreenHangs = 0;
    // AO: the frames hung waiting for the pull up and the run on to be out of the Sligs' line
    s32 mRunHangs = 0;
    s32 mErrandHang = -1;
    // The retry's delay, kept for the hang that follows the first hop (a try after a death in the line of an awake Slig)
    s32 mHangDelay = 0;
    u32 mWindowTarget = 0;
    std::vector<u32> mWindowLevel;
    s32 mWindowHolds = 0;
    bool mWindowOpened = false;
    std::map<u32, std::pair<s32, s32>> mWindowStood;
    s32 mHopOverAt = -1;
    bool mFallerUnder = false;
    bool mFleechAwakeHere = false;
    s32 mLandWaits = 0;
    // Frames held back for AO's swinging balls and bats (AoSwingHold)
    s32 mSwingWaits = 0;
    // (down on purpose for them: not stood up again by the way on, AoSwingHold says when)
    bool mSwingDuck = false;
    // (AO: stopped on a foot switch whose rock comes down on the way on: where, and when the stop was asked for, WalkStep)
    s32 mPlateStopX = 0;
    u32 mPlateStopFrame = 0;
    // Steps spent at a door waiting for a lock's ghost to open it
    s32 mGhostWaits = 0;
    // Steps spent under a hoist until the Slig that walks the floor over it has its back to him
    s32 mSligWaits = 0;
    // (AE, saving Mudokons: the waits under a hoist up out of a shadow on a floor awake Sligs walk)
    s32 mShadeHoistWaits = 0;
    // AO: frames spent under a hoist for a Scrab running at him to start its slide to a stop (ClimbStep)
    s32 mScrabHoistWaits = 0;
    // The frames until a Slig that walks the level of this cell can be on its screen with its face to it (9999:
    // none does), from where it is, the way it goes and the ends of its beat
    // (withStand: a Slig that walks away is taken to stand at the end it walks to as long as its beat says at least)
    static s32 SligComes(const Bot& bot, const NavGraph& nav, const NavNode& at, bool withStand = false);
    // AE, saving them: a teleporter onto a floor a Slig walks, where it is never long enough off his screen (SligComes):
    // 1 when each Slig of that floor will have its back to the stretch he lands on and walks along to his way off it
    // (the plan's next edges, else the nearest teleporter with a lever on that floor) and can't turn round before he is
    // off it; 0 to wait; -1 when that can't be told (then SligComes decides). why: what it went by.
    // (or 1 at once when a Slig of the floor he waits on has its face to him: there is no waiting there)
    s32 TeleBehind(const Bot& bot, const NavGraph& nav, s32 cur, const std::vector<s32>& path, std::string& why);
    std::string mTeleWhy;
    // (where each Slig was seen to turn round: [0] its left end, [1] its right end, 0 while not seen; and the way it last faced)
    // (the frame a Slig of his own floor was first seen to face him as he waited, -1: none does)
    s32 mUrgentSince = -1;
    // (the way on from where the teleporter lets him out leaves its screen along that floor: run, not sneaked)
    bool mTeleOff = false;
    s32 mTeleOffDir = 0;
    // (the run off was begun at the goal of this GoTo: done when it is over, not back to the goal)
    bool mTeleRunOffAtGoal = false;
    TaskStep TeleRunOffStep(Bot& bot, const std::string& lastFailed);
    // (that run, held off the end of the floor: Next)
    std::unique_ptr<RunOffTask> mTeleRunOff;
    // Under a ledge a Slig stands on: whether it has been seen with its face to him, has its back to him now and
    // since which frame, the waits for it to turn, and the times he went back to a shadow from there
    bool mLedgeToward = false;
    bool mLedgeAway = false;
    u32 mLedgeSince = 0;
    s32 mLedgeWaits = 0;
    // (AE, saving them: the height of the floor last said to have a Slig over the next hoist up)
    s32 mTopSligSaid = -1;
    s32 mLedgeRetreats = 0;
    // The last cell he was in that is in a shadow, and the way back to it
    s32 mSafeNode = -1;
    std::unique_ptr<GoToTask> mBack;
    // Waits at a teleporter for the Slig of the floor it goes to to leave
    s32 mTeleWaits = 0;
    // Waits for a Slig that faces where a drop on his way lands to turn or go
    s32 mFacingWaits = 0;
    // AO, saving them: waits in a shadow for a Slig walking its beat on that floor to be far enough off, BeatRoom
    s32 mBeatWaits = 0;
    // AE, saving them, the Barracks: the way's first walk, its way (-1 left, 1 right) and the cell it set out from, and
    // how often it has turned back from another cell (a way that changes as he walks it, back and forth)
    s32 mFlipDir = 0;
    s32 mFlipCur = -1;
    s32 mFlips = 0;
    // Waits for a Scrab loose under a ledge he is about to hang from to be gone from under it
    s32 mScrabUnderWaits = 0;
    // Waits over a floor a Slig walks for it to leave before he drops onto it
    s32 mFallWaits = 0;
    // The flying Slig of the screen he is about to drop onto out of a tunnel, and the frames waited for it to
    // have gone by under the tunnel's end
    FlierWatch mFlierWatch;
    s32 mFlierWaits = 0;
    // (AE, saving them: waited at the top of a hoist under a drill over his head for the walk on, RollStep)
    s32 mWalkInWaits = 0;
    static bool FlierUnderFall(const Bot& bot, const NavGraph& nav, s32 edge);
public:
    // AO, saving them: whether Slig s, awake on the floor of a shadow he is in, gives him `need` frames on x1..x2 of that floor
    // (the walk along it out of the shadow to the way off it): it walks away from all of it, and its walk to the end of its beat
    // that way, its stand there and its wait to shoot after its turn are as long. Facing any of it, it sees him there at once.
    static bool BeatRoom(const SligAt& s, s32 x1, s32 x2, s32 need);
    // No flying mine got rid of by a Slig on the way (the way to where that is done from, ClearSligTask::IntoMine)
    void NoBombSlig()
    {
        mBombSligTried = true;
    }
    // AE: what a thing that falls over and over (FallingItem) says of the way ahead from the cell cur: go, wait
    // where he is, or walk to the cell beside where it comes down and wait there. His box's sides, whether he
    // stands settled, the frames it had left when last asked (-1: not asked) and how long he has waited.
    struct FallerCall final
    {
        enum Kind
        {
            eGo,
            eWait,
            eBeside
        };
        Kind mKind = eGo;
        // He stands under one: nothing is waited for, and he is to be out from under it at a run
        bool mUnder = false;
        // Go, because it is down before his box is in under it / because it has just smashed
        bool mAllButDown = false;
        bool mSmashed = false;
        s32 mBeside = 0;
        s32 mLeft = 0;
        s32 mNeed = 0;
        s32 mEnters = 0;
        s32 mFar = 0;
        const RockAt* mWhat = nullptr;
    };
    static FallerCall Faller(const NavGraph& nav, const World& world, const std::vector<s32>& path, s32 cur, s32 boxX1, s32 boxX2, bool settled, s32& lastLeft, s32 waits);
    // A Slig in the background of the screen of (x, y) that shoots: awake, not his
    // The way ahead is a walk in under such a thing and out again within a hop's length (three cells) to a cell
    // clear of it: it is hopped over from here ("hop over the impact point of the right-most falling crate")
    static bool HopsOver(const NavGraph& nav, const World& world, const std::vector<s32>& path);
    // The walk ahead goes in under such a thing some cells on: the cell to stop at before it (the last one clear of
    // it), where what to do about it is decided. -1: no such thing on the walk, or he is at that cell.
    static s32 StopBefore(const NavGraph& nav, const World& world, const std::vector<s32>& path);
    // A hoist up at x from the floor at footY to the ledge at ledgeY: some drill is in what he goes through within
    // the frames that takes. unknownHits: with no drill to be seen at all, yes (there is one, by the map)
    // frames: within so many, where it is not the hoist's time
    static bool PastDrills(const World& world, s32 x, s32 footY, s32 ledgeY, bool half, bool unknownHits, s32 frames = 0);
    // Hung from the ledge at (x, y) for so many frames: to stay hung, for a Slog that is on that floor or asleep by it
    static bool HungBySlog(const World& world, s32 x, s32 y, bool half, s32 hung);
    // At a run from Slogs with a drill on its way to the cell he is in: no waiting there
    static bool DrivenOn(const Bot& bot, s32 node);
    // A drill that a switch turns reaches that cell and stands still as things are
    static bool DormantDrillOver(const World& world, s32 x, s32 y, bool half);
    static bool ZShooterAbout(const NavGraph& nav, const World& world, s32 x, s32 y);
    // The hop down to a Slig's level: now, on a back it has just turned (it faced him no more than 8 frames ago).
    // faced: the frame it last faced where he lands, -1 for never seen to
    static bool HopOnBack(bool faces, s32 frame, s32& faced);
    // The hurry of Bot::RunFor: the frame it lasts to when asked for at a frame (no longer than a few seconds: a
    // Slog's eating time is what its map says), and whether it is on (only in the path it was asked in: with three
    // hundred of it he was still at a run in the next path, off a ledge under falling crates)
    static s32 HurryUntil(s32 frame, s32 frames)
    {
        return frame + std::min(frames, 200);
    }
    static bool HurryOn(s32 frame, s32 until, s32 askedPath, s32 path)
    {
        return frame < until && askedPath == path;
    }


private:
    // The Slig on his level and screen that would hear him where he is hidden: the way it faced when last looked
    // at (-1: none there), the frame it turned that way, and whether that turn was seen (not just found so)
    s32 mHushFacing = -1;
    u32 mHushSince = 0;
    bool mHushKnown = false;
    bool mHushLogged = false;
    bool mChaseLogged = false;
    s32 mLureWaits = 0;
    // Frames waited for a Slog under the ledge to leap up, and whether it was in the air the frame before
    s32 mSlogWaits = 0;
    bool mSlogUp = false;
    // For each Slog of the world's list: how many frames it has been in its leap up (-1: not leaping)
    std::vector<s32> mLeapAge;
    // Frames waited at an electric wall that an angry Mudokon's lever turns on and off
    s32 mFenceWaits = 0;
    // The shadow cell to step into once let down beside it (HoistDownStep), where he lands, and steps so far
    s32 mShadeAfterDrop = -1;
    s32 mShadeFrom = -1;
    s32 mShadeSteps = 0;
    // Frames waited for a lift that is on its way to the stop he would walk onto, and where it was last
    // Pulling the lever that sends a lift to the stop the way goes onto
    // (also a lever pulled for a gate on the way, leading: mGateCalls)
    std::unique_ptr<Task> mLiftCall;
    s32 mLiftCalls = 0;
    s32 mGateCalls = 0;
    bool mPullGates = false;
    s32 mLiftComeWaits = 0;
    s32 mLiftComeY = -100000;
    s32 mUnseenWaits = 0;
    // Chants made to go invisible
    s32 mInvisChants = 0;
    s32 mInvisWaits = 0;
    // Frames spent waiting for a drill to be out of the way
    s32 mSweepWait = 0;
    // (AO, saving them) The drill being waited for has been logged
    bool mSweepSaid = false;
    // (AO, saving them, leading) Frame of the last hello to the ones following, said to keep them by him through the wait
    s32 mSweepHelloAt = -1;
    // (AE, saving them: under a row of drills too long to roll under in one, a cell or more at a time, crouched between
    // (LaneHop); and the frames waited so with no way through in sight)
    bool mLaneHop = false;
    s32 mLaneWait = 0;
    // Walking the stretch a drill sweeps is never clear in the frames ahead, as worked out when the wait began
    bool mWalkHopeless = false;
    s32 mDwell = 0;
    // Frames waited for a Slog to leave the landing of a fall, and the most waited
    s32 mLandingWait = 0;
    static const s32 kLandingWaitMax = 600;
    s32 mStand = 0;
    bool mStayDown = false;
    // Frames waited for a drill in a gap to be clear of a running jump over it
    s32 mJumpDrillWaits = 0;
    // (AE, saving them, the Brewery: frames waited to ride a lift through where a drill goes across its shaft)
    s32 mLiftDrillWaits = 0;
    // (and a ride down held short of it while its screen isn't on yet: 1 riding to mShaftHoldY, 2 held there, 0 none; the
    // ride's edge)
    s32 mShaftHold = 0;
    s32 mShaftHoldY = 0;
    s32 mShaftHoldEdge = -1;
    s32 mShaftHoldStill = 0;
    s32 mShaftHoldLastY = 0;
    // The step of a held ride, if one is on (true with it in out)
    bool ShaftHoldStep(Bot& bot, TaskStep& out);
    // Frames waited for a door he is on his way through before it is judged
    s32 mDoorWaits = 0;
    // Frames a hop or a drop that comes down under a thing that falls was put off for it
    s32 mHopFallerWaits = 0;
    // Pulling the lever that stops the drill in the way
    std::unique_ptr<Task> mStop;
    s32 mStops = 0;
    bool mTrapTried = false;
    s32 mRetreats = 0;
    bool mLeading = false;
    // (AE, saving them: frames waited up there for a Greeter by where a leap lands)
    s32 mGreeterLandWaits = 0;
    // (and for a Greeter by a roll along its floor, ZWatched)
    s32 mGreeterRollSince = -1;
    // (AE, saving them, the Barracks: the frame he began waiting in a cover for the Sligs to let the Mudokons he leads
    // through the open, -1 when not)
    s32 mLeadZSince = -1;
    // (the Barracks owner: the frames of a run leg begun and its buttons; of a walk leg begun, nothing holds or times him till then)
    s32 mLeadBest = 0;
    s32 mLeadRunStopX = 0;
    s32 mLeadRunHeldNow = 6;
    s32 mLeadRunFrom = -1;
    s32 mLeadRunUntil = -1;
    u32 mLeadRunBits = 0;
    s32 mLeadGoUntil = -1;
    s32 mLeadGoFrom = -1;
    s32 mLeadWordAt = -1000000;
    // Leading: the ones seen following him, and how often one was told to again
    std::vector<u32> mFollowers;
    // Leading past a thing that falls over and over (AE saving them): 1 the ones following told to wait, he on his way past
    // it; 2 told to follow again, timed for it (RecruitTask). Its box, and the ones got past already.
    s32 mFallerLead = 0;
    // Leading (AE saving them, the Brewery): one of them shut away by a slam door, the foot switch on his side stepped on:
    // >0 the ones following told to wait, then the steps of his trip there and back (PlateTrip; counts them); how many times
    s32 mPlateStage = 0;
    s32 mPlateStep = 0;
    std::vector<std::array<s32, 3>> mPlateTrip;
    s32 mPlateOpens = 0;
    s32 mFallerLeadX1 = 0;
    s32 mFallerLeadX2 = 0;
    s32 mFallerLeadFrames = 0;
    // (AE, saving them, the Brewery: out of a cover under Sligs in the background, the ones following told to wait, he
    // over alone, then they are called: 1 told to wait, 2 called. Where from, when, and who.)
    s32 mBgSplit = 0;
    s32 mBgSplitFrom = -1;
    s32 mBgSplitX = 0;
    s32 mBgSplitSince = 0;
    std::vector<u32> mBgWaiters;
    // (the cover past the open he goes to alone and calls them from, and whether he was sent there)
    s32 mBgSplitCover = -1;
    s32 mBgSplitGos = 0;
    std::vector<s32> mFallersPast;
    s32 mRegains = 0;
    // Crouched before a drill, to roll through under it
    bool mSweepDuck = false;
    // A roll timed through drills that goes on past a drop: the cell it goes on to, and how many steps it has
    s32 mRollTo = -1;
    s32 mRollOn = 0;
    bool mHoistRun = false;
    // Frames waited, leading, for a way the ones following can come by
    s32 mLeadNoWay = 0;
    // (AO, saving them) the cell he was settled at, the one before, and the returns to the one before (TurnedBack); what the
    // last step of the walk was by, for the log of the second return
    s32 mTurnCell = -1;
    s32 mTurnPrev = -1;
    s32 mTurnBacks = 0;
    std::string mWalkFlags;
    // (AO, saving them) frames waited, leading, for the ones following to be on the lift's platform
    s32 mLeadLiftWaits = 0;
    // (AE, saving them, the Barracks: a lift on the way of the ones he leads, away from the stop they walk onto. 1 leading
    // them to the cell before it (mLiftBoard, the goal for now), 2 bringing the lift to its stop (mLiftStopAt), 3 done)
    // (AE, saving them, the Barracks: all o' ya said to the ones he leads, follow me next, and when; see the ones that stop)
    s32 mAllYaAt = -1;
    s32 mLiftStage = 0;
    s32 mLiftBoard = -1;
    s32 mLiftStopAt = -1;
    s32 mLiftBoardWaits = 0;
    // (and the words to them about it: 1 all o' ya said, at mLiftTalkAt)
    s32 mLiftTalk = 0;
    s32 mLiftTalkAt = 0;
    std::function<bool(s32)> mGoalAfterLift;
    // Lift stops seen without their lift while he was at this, when each lift last came to its stop, and the frames
    // waited for them all to have just come (WalkStep)
    std::set<s32> mLiftAway;
    std::map<s32, s32> mLiftCame;
    s32 mLiftWaits = 0;
    // (the frame watching them began, -1 not yet)
    s32 mLiftWatchFrom = -1;
    // That, from standing: at a run
    bool mRunOn = false;
    // Flying mines that only leave the time for the way on at a run (BombStep)
    bool mRunOnly = false;
    // Flying mines: frames spent watching them and waiting for them, and crouched where one goes over his head
    s32 mBombWatch = 0;
    s32 mBombWait = 0;
    // Up two hoists in one go (Next): frames since the press, the node he hangs from at the end, the waits for the mines hung
    s32 mChain = 0;
    s32 mChainTo = -1;
    s32 mChainWaits = 0;
    // Down a hoist and off the floor under it in one go (Next): frames since the press, the y of that floor, the way off its end, the waits for the mines
    s32 mDescend = 0;
    s32 mDescendFloor = 0;
    bool mDescendLeft = false;
    s32 mDescendWaits = 0;
    // (AE, saving them: a roll and the floor after it only leave the time rolled through (BombStep)
    bool mRollAlong = false;
    // (and that roll on under way: he stays down for it, see GoToTask::Next)
    bool mRollAlongOn = false;
    // (AO: and waiting for their laps to be known before a way they leave no time for is given up)
    s32 mBombUnknownWaits = 0;
    bool mBombDuck = false;
    // Hung from a far edge for the flying mines to go over (HangGap): up when they leave the time
    bool mMineHang = false;
    s32 mMineHangWaits = 0;
    // (hung from a ledge, the frames waited to let go onto a floor a Slig is on)
    s32 mHungDropWaits = 0;
    // (AE, saving them, FeeCo: the ones following split up at a fast drill: 1 told to wait, 2 one of them told to follow again)
    s32 mDrillSplit = 0;
    s32 mDrillSplitWaits = 0;
    s32 mDrillSplitTries = 0;
    bool DrillSplitStep(Bot& bot, const char* where, TaskStep& step);
    // A Slig taken over and walked into a flying mine that is in the way (once a walk)
    std::unique_ptr<Task> mBombSlig;
    bool mBombSligTried = false;
    // The cell he is set to go on from when the mines were out of the way, and until when
    s32 mBombUp = -1;
    u32 mBombUpAt = 0;
    bool BombStep(Bot& bot, s32 cur, const std::vector<s32>& path, std::size_t& stop, std::size_t& roll, TaskStep& step);
    s32 mHangFails = 0;
    // Hung under a Slig that stands guard: the frames waited for it to turn its back, and whether that was said
    s32 mHangWaits = 0;
    bool mHangSaid = false;
    // (AE save_all: the way on from the ledge he hangs under, for the Sligs that turn where they stand, TimedSligsClear)
    s32 mHangRestTop = -1;
    std::vector<s32> mHangRest;
    s32 mLiftGlide = 0;
    // AE, saving Mudokons: the screen of a lift's stop last turned back from for its Sligs in the background, and when
    std::map<s32, s32> mLiftFaced;
    // Where the lift was a step ago, and the steps it has stood there between two stops
    s32 mLiftGlideY = -100000;
    s32 mLiftStood = 0;
    s32 mLiftHold = 0;
    // AE, saving them, the Brewery's path 9: the caged Slig whose floor a lift ride passes, timed (ShaftSligHold): seen facing
    // the shaft, the frame it was first seen with its back to it after that, frames waited
    bool mShaftSawFace = false;
    s32 mShaftBackSince = -1;
    s32 mShaftWaits = 0;
    s32 mLeadWaits = 0;
    std::function<bool(s32)> mRefuse;
    // (AO, saving them: one that follows called down off the end of its floor from the floor below: which, the calls so far, when the
    // last was, the wait for it to stand at the end, and where it was last)
    u32 mCallMud = 0;
    u32 mCallNone = 0;
    s32 mCallDowns = 0;
    s32 mCallAt = -1000;
    s32 mCallWaits = 0;
    s32 mCallMudX = 0;
    std::unique_ptr<DisarmTask> mDisarm;
    s32 mDisarms = 0;
    // After a drop with Mudokons in tow: the cell a few on from the ledge to wait in. They only walk off it after
    // Abe when he is more than two cells away, and lose interest if he stands under them for long.
    s32 mAwayNode = -1;
    s32 mAwayTries = 0;
};

// Pull a lever or a ring, or turn a wheel, until its switch is what was wanted
class UseTask final : public Task
{
public:
    // AO: whether a sweep comes down on him stood at this cell within the frames of a pull (Abe's box, by its middle or
    // with the margin GoTo uses)
    static bool SweptUseCell(const NavGraph& nav, const std::vector<SweepAt>& sweeps, s32 node, s32 frames);
    // AO: the side of a lever to pull it from (-1 left, 1 right): the one asked for, or the other where a sweep comes down on
    // the cell of the one asked for and not on the other's
    static s32 SweepFreeSide(const NavGraph& nav, const std::vector<SweepAt>& sweeps, const Entity& lever, s32 side);
    UseTask(u32 entityId, s32 wantValue)
        : mEntity(entityId)
        , mWant(wantValue)
    {
    }
    std::string Name() const override
    {
        return "Use #" + std::to_string(mEntity);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The switch he has just set is the input of a clock (TimerTrigger) whose output has not followed yet: how
    // many frames it takes at most, 0 when nothing is owed. Such a clock runs only while its screen is shown: the
    // boilers of Bonewerkz, "turn the wheel ... then wait until the door opens".
    // a switch logic with a clock hangs on the switch: what the lever sets is timed
    static bool SetsAClock(const World& world, s32 sw);
    static s32 ClockOwed(const World& world, s32 sw, s32 want);
    // A lever: the side to stand on, if there is room there (-1 left of it, 1 right)
    void SetSide(s32 side)
    {
        mSide = side;
        mSideAsked = true;
    }
    // AE: which side of a lever to pull it from, by the frames from where he is. Each side's way ends in some cells walked (3 frames
    // to set off and 9 a cell), arriving facing a way, and a turn (10) if the pull needs the other: a lever is pulled from the
    // side he arrives on. The side asked for (-1 or 1) wins a tie.
    struct SideWay final
    {
        s32 mCells = 0;
        // (the walk goes the other way from the one he faces as it begins: a turn first, as after a drop run off the end the wrong way)
        bool mTurnFirst = false;
        bool mArrivesFacingLeft = false;
        bool mPullFacingLeft = false;
    };
    static s32 SideByFrames(const SideWay& left, const SideWay& right, s32 asked);
    // The walk a way ends in: the cells walked after its last edge that is not a walk, and the way he faces then (the last edge's, or
    // as he is when the way is no edge long)
    static SideWay EndOfWay(const NavGraph& nav, const std::vector<s32>& path, bool facingLeftNow, bool pullFacingLeft);
    // The side to use it from, whatever side he comes from
    void FixSide(s32 side)
    {
        mSide = side;
        mSideChosen = true;
    }
    // Not waiting for the lift it sends for to be there (AO: it brings a Slig, chanted at as it comes)
    void NoLiftWait()
    {
        mNoLiftWait = true;
    }
    // What to hold as he lands, where using it drops him (a lock that opens the trap door he stands on)
    void SetAfter(u32 bits)
    {
        mAfter = bits;
    }
    // A ring: pulled facing this way (-1 left, 1 right), with that way and run held as he comes down, so that he lands into
    // a run (TimedDoorTask: through a trap door it opens that shuts by itself)
    void SetLandRun(s32 way)
    {
        mLandRun = way;
    }
    // A lever he falls through a door it opens after: these buttons held as he lands (the walk out of the landing, no stand)
    void SetLandBits(u32 bits)
    {
        mLandBits = bits;
    }
    // A lever pulled only once this says now, stood at it and facing it (a thing it drops timed to land on a Slig)
    // (and when it is to be used that many frames from now, for a way to it timed to that: SetWhenAhead)
    void SetWhenAhead(std::function<bool(const Bot& bot, s32 ahead)> when)
    {
        mWhenAhead = when;
    }
    void SetWhen(std::function<bool(const Bot& bot)> when)
    {
        mWhen = std::move(when);
    }
    // Whether the thing lever drops lands on Slig sligId if the lever is pulled now (Domain's eSmashSlig)
    // (ahead: as it will be if pulled that many frames from now)
    static bool DropLandsOn(const Bot& bot, u32 lever, u32 sligId, s32 ahead = 0);

private:
    bool mMissLogged = false;
    s32 mScrabWaits = 0;
    u32 mEntity;
    s32 mWant;
    s32 mSide = -1;
    bool mSideAsked = false;
    // AE: a word to the secret's Mudokons being said before the pull
    std::unique_ptr<Task> mWord;
    bool mSideRuled = false;
    bool mSideByFrames = false;
    bool mSideChosen = false;
    // (AO: a lever that lets a chasing Slig out beside it: off at a run that way at once after the pull, -1 left, 1 right)
    s32 mRunOff = 0;
    bool mPulled = false;
    // (AO: a lever that sets a flying mine going round its floor, pulled from under a hoist: the hoists to climb at once
    // after the pull, and whether the pull is done)
    s32 mClimbs = 0;
    bool mClimbing = false;
    s32 mClimbFrames = 0;
    std::unique_ptr<RunOffTask> mRunning;
    u32 mAfter = 0;
    s32 mLandRun = 0;
    u32 mLandBits = 0;
    std::unique_ptr<GoToTask> mGo;
    bool mArrived = false;
    s32 mTries = 0;
    bool mLooking = false;
    s32 mLookTaps = 0;
    s32 mDucks = 0;
    // AO, saving them: the times he stepped out from under a sweep before the pull, to come back timed (UseTask::SweptUseCell)
    s32 mSawSteps = 0;
    s32 mClockWaits = 0;
    bool mNoLiftWait = false;
    s32 mLiftWaits = 0;
    std::function<bool(const Bot& bot)> mWhen;
    std::function<bool(const Bot& bot, s32 ahead)> mWhenAhead;
    // (gone to the lever from a cover by it, timed, at a sneak: pulled at once there, and back into that cover after)
    bool mTimedIn = false;
    s32 mCoverNode = -1;
    s32 mCoverBack = 0;
    bool mBackToCover = false;
    s32 mWhenWaits = 0;
    // (frames waited for the Sligs in the background to look away for the pull, and times back into cover from it)
    s32 mZPullWaits = 0;
    // (frames crouched for a flying mine to go by before the pull, the Barracks)
    s32 mMineWaits = 0;
    s32 mZHides = 0;
};

// Get a Mudokon to follow: go to it, hello, sorry or a slap if its mood needs it, follow me
class RecruitTask final : public Task
{
public:
    enum class SlapWhat : u8
    {
        eSlap,
        eStepApart,
        eSettle,
        eGiveUpShared,
        eGiveUpWired,
    };
    // AE: a sleeping Slig of the map or the game, on that floor, whose noise wake-up distance (and extraCells more: the way a follower stops in) takes in x:
    // where it is (sligX). The sleepers the map has count whether seen yet or not.
    static bool SleeperBy(const World& world, s32 x, s32 y, bool half, s32 extraCells, s32& sligX);
    // The cell to walk to when he or the Mudokon is inside the zone of a sleeping Slig (wake distance and the stopping way): the first cell outside it, on the
    // side he is on; -1 when neither is
    static s32 BackFromSleeper(const World& world, s32 abeX, s32 abeY, s32 mudX, bool half);
    static constexpr s32 kStoppingCells = 2;
    // The next of the slaps for a wired Mudokon (see RecruitTask::SlapChoice)
    static SlapWhat SlapChoice(bool shared, bool& pressed, s32& slaps, s32& shareSteps);
    // Whether he stands up from a crouch by the Mudokon to talk to it (crouched there, a drill by him, the Mudokon within reach,
    // down in a cover on purpose, under a low ceiling, down on purpose to roll under a drill on the way)
    static bool StandsUpByMud(bool crouched, bool drillBy, bool byIt, bool zDown, bool low, bool ducked);
    // calm: also out of its laughing gas daze, which it follows Abe in but won't work in
    explicit RecruitTask(u32 mudId, bool calm = false)
        : mMud(mudId)
        , mCalm(calm)
    {
    }
    std::string Name() const override
    {
        return "Recruit Mudokon#" + std::to_string(mMud);
    }
    // (its way to the Mudokon pulls the levers of gates on it: GoToTask::SetPullGates)
    void SetPullGates(bool pull)
    {
        mPullGates = pull;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // (AE, saving them) The id of a blind Mudokon that listens (state 4xx) on Abe's screen, not the one talked to (mud) and
    // not level with him (> 10 in y), whose floor is not the one under Abe's x: it would walk off to the follow me. 0 for none.
    static u32 BlindListenerOffFloor(const NavGraph& nav, const World& world, u32 mud, s32 abeX, s32 abeY);
    // (AO) What keeps Mudokon mudId from answering a hello said by Abe at x,y: another Mudokon that is alerted (*alerted
    // set), or one as near to him or nearer (Mudokon::IAmNearestToAbe, by AoDistance; ring and lift Mudokons count).
    // Its id, kAoListener for a ring or lift Mudokon, 0 for none.
    static constexpr u32 kAoListener = 0xFFFFFFFFu;
    // The trap doors (with the switch of the lever by the Mudokon that is worked, through a timer) an angry worker at
    // mudX,mudY pulls a lever of: the lever (a switch above 1) within 60 in x and 40 in y of it, the doors of another switch
    // above 1 with their centre within 300 of the lever. Pairs of the lever's switch and the door's feature.
    static std::vector<std::pair<s32, const NavFeature*>> WorkerTrapDoors(const NavGraph& nav, const World& world, s32 mudX, s32 mudY);
    // Whether he can't speak at the nav node: it is under a ceiling too low to stand under (-1: none)
    static bool CantSpeakAt(const NavGraph& nav, s32 node)
    {
        return node >= 0 && nav.Nodes()[node].mLow;
    }
    // (got: the cells he can get to from where he is; one of the others is no cell to talk from)
    static s32 AoHelloCell(const NavGraph& nav, const World& world, s32 mudNode, u32 mudId, s32 mudX, s32 mudY, s32 mudHalf, s32 side, s32 halfCells, const std::vector<char>* got = nullptr);
    // AO, saving them: the same from a cell of another floor of its screen (the hello is heard wherever he stands, and only the nearest by
    // x and y answers): the one nearest it in x, or -1. The Scrabanian Temple's path 1, #8003 at 340 and #8007 at 390 on the ledge of 86..404
    // beside the bird portal whose doves a hello there scares: told from the floor under it.
    static bool AoScrabOnFloor(const World& world, s32 y, bool half);
    static s32 AoHelloCellOff(const NavGraph& nav, const World& world, s32 mudNode, u32 mudId, s32 mudX, s32 mudY, s32 mudHalf, const std::vector<char>* got = nullptr);
    // (AO) Whether a cell is in the gap past its screen's edge (outside 256..624 of its camera's 1024, Bot::PastScreenGap): he
    // can't stop there. Walked to from the screen before he comes out past it, and walked back to it he goes over the edge again.
    // Whether a wall down to the floor stands between the Slig and x on the floor at y: it can neither come at nor see what is
    // past it, and is no Slig to hide from there (HoldForSlig, SligSeesIn). The Rupture Farms return's path 15: the Slig at
    // 4393,315 past the wall of 5449, 1300 from #4005 at 5686,317; he went off its floor and back 12 times and gave the rescue up.
    static bool SligWalledOff(const NavGraph& nav, const SligAt& slig, s32 x, s32 y);
    static bool AoPastScreenEdge(const NavNode& node)
    {
        const s32 local = node.mX - (node.mX >= 0 ? node.mX / 1024 : (node.mX - 1023) / 1024) * 1024;
        return local < 256 || local > 624;
    }
    // Whether he scares a bird portal's doves off standing at the cell to talk: AE's that wait for the chant (World::mPortalsIdle),
    // AO's by the map (Domain::AoDovesScared), whether its doves are there yet or not (GoNearMud)
    static bool TalkScaresDoves(const NavInput& in, const World& world, const NavNode& node);
    // A mine or a UXB on a cell next to it that is still there (not blown up, not turned off): no cell to stand in and talk (GoNearMud)
    static bool BesideLiveHazard(const NavGraph& nav, const World& world, const NavNode& node);
    static u32 AoHelloBlocker(const World& world, s32 x, s32 y, u32 mudId, bool* alerted = nullptr);
    // AO's Math_Distance
    static s32 AoDistance(s32 x1, s32 y1, s32 x2, s32 y2);
    // The side of it to talk from (-1 left, 1 right, 0 either): a blind one walks that way
    void SetSide(s32 side)
    {
        mSide = side;
    }
    // Talked to from where Abe is, whatever floor that is: it hears him anywhere on its screen
    // Hello is said to all of them at once ("all o' ya")
    void SetAll(bool all)
    {
        mAll = all;
    }
    void SetRemote(bool remote)
    {
        mRemote = remote;
    }
    // Done once it listens: the follow me is said from elsewhere
    void SetHelloOnly(bool only)
    {
        mHelloOnly = only;
    }
    // Done once one that works a lever in anger has left it: no follow me
    void SetSorryOnly(bool only)
    {
        mSorryOnly = only;
    }
    // Its way to the Mudokon has him crouched (under a drill, in a tunnel): he stays down
    bool Ducked() const
    {
        return mGo && (mGo->Ducked() || mGo->Disarming() || mGo->ZDown());
    }
    // Turning off a UXB right by the Mudokon: crouched for it, he stays down
    bool Disarming() const
    {
        return mDisarm != nullptr;
    }

private:
    u32 mMud;
    bool mCalm;
    // (AE, saving them: presses in a row that came to nothing)
    s32 mPrimFails = 0;
    s32 mSide = 0;
    s32 mAoSide = 0;
    s32 mAoHalf = 0;
    s32 mAoNode = -1;
    s32 mAoReleaseWaits = 0;
    s32 mAoMoves = 0;
    bool mRemote = false;
    bool mSorryOnly = false;
    bool mHelloOnly = false;
    bool mAll = false;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<DisarmTask> mDisarm;
    s32 mDisarms = 0;
    bool mSaidHello = false;
    // "Sorry"s said to an upset one
    s32 mSorries = 0;
    s32 mSorryWalks = 0;
    bool mSaidFollow = false;
    s32 mSinceLine = 0;
    s32 mSlaps = 0;
    // (a slap pressed, to be counted as landed only by the target's own state; the steps made to let Mudokons stood in one cell settle apart)
    bool mSlapPressed = false;
    s32 mShareSteps = 0;
    s32 mBackSteps = 0;
    s32 mTalks = 0;
    s32 mHeld = 0;
    // (AE, saving them: talked to out in the open under Sligs in the background that shoot into the foreground, ZHoldForTalk:
    // the frames from and to which he is out with their backs turned, and how long he has waited in cover for that)
    u32 mZTalkFrom = 0;
    u32 mZTalkUntil = 0;
    s32 mZTalkHeld = 0;
    // (the frame of the last line said, with the Sligs of the background timed: the answer is waited for in the cover)
    u32 mZLineAt = 0;
    // (AE, saving them, Zulag 1: frames waited to talk to an angry worker until the trap doors its lever works are shut)
    s32 mDoorsShutWaits = 0;
    s32 mCloseIns = 0;
    // (the follow me timed for a thing that falls between it and him, AE saving them)
    s32 mFallerTop = -1;
    s32 mFallerTalkWaits = 0;
    s32 mFallerLearnWaits = 0;
    // (steps out from under a thing that falls, AE saving them)
    s32 mFallerSteps = 0;
    // (moves out from under a drill at work, AE saving them)
    s32 mSweepMoves = 0;
    // (frames waited for a drill to be out of the way of the Mudokon's walk to him, AE saving them)
    s32 mSweepHeld = 0;
    // (AO: frames waited for it to come onto a floor out of the gap between screens)
    s32 mOffFloor = 0;
    s32 mWaits = 0;
    bool mPullGates = false;
};

// Talk a Mudokon into following, lead it to a bird portal and chant it through
class KillTask;
class RescueTask final : public Task
{
public:
    static s32 SafeLedge(const Bot& bot, bool half, s32 cam, s32 underX, s32 liveY);
    RescueTask(u32 mudId, u32 portalId)
        : mMud(mudId)
        , mPortal(portalId)
    {
    }
    std::string Name() const override
    {
        if (mOffDrill)
        {
            return "Lead Mudokon#" + std::to_string(mMud) + " from under Drill#" + std::to_string(mOffDrill);
        }
        if (mDownOnly)
        {
            return "Lead Mudokon#" + std::to_string(mMud) + " down to the floor of BirdPortal#" + std::to_string(mPortal);
        }
        return "Rescue Mudokon#" + std::to_string(mMud) + " via BirdPortal#" + std::to_string(mPortal);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // AE, killing them: a blind Mudokon does not follow, so it is killed where it stands before any chant for it, once
    // (and chanted for if there is no way to it)
    // (AO, saving them: what he does by a sack over a pack, each decision of the steps as a function of what he sees, for the tests: whether all the pack of his
    // floor is at the meat, when the wait for it is over, whether he waits for the meal before walking out to the sack, and whether the Mudokon led by x
    // counts as stood where it is)
    static bool PackAfterTheMeat(const World& world, const NavNode& to);
    static bool PackSackLeaves(bool after, s32 frames);
    static bool SackMealWaits(bool ae, s32 rocks, s32 phase, s32 waited, bool meal);
    static bool MudokonStood(bool there, bool packFed, s32 liveX, s32 byX);
    static bool KillBeforeChant(bool killsLed, s32 sw, bool blind, bool live, bool tried)
    {
        return killsLed && sw <= 1 && blind && live && !tried;
    }
    // AO, saving them: the bird portal of a Mudokon chanted for from a floor it can't be led from has lost its doves (a blast
    // or a shot on its screen as it waited: BirdPortal::IdlePortal_1, kEventShooting), so no chant opens it till its screen is
    // come back to (as GoToTask::DovesGone)
    static bool ChantPortalGone(const World& world, const NavGraph& nav, const Entity& portal, const AbeState& abe);
    // AO, saving them: whether a sweep may be over a Mudokon's way off the end of its floor at endX,endY down to landX,landY,
    // some 30 to 200 frames from now (its "follow me" said then): by its middle only for a meat saw (SweepAt::mByMiddle)
    static bool DropSwept(const SweepAt& sweep, s32 endX, s32 endY, s32 landX, s32 landY, bool half);
    // AO, saving them: whether a Mudokon following him, at mudX on the floor of floorY, may be under a sweep on its walk to toX
    // as he goes off from abeX, turning first or not (it sets off once he is more than two cells from it, a few frames
    // after, and walks at 2.9 a frame: FollowerSetOff)
    static bool FollowerSwept(const std::vector<SweepAt>& sweeps, s32 mudX, s32 toX, s32 floorY, bool half, s32 abeX, bool turns);
    // AO: a meat saw over a follower's walk from mudX to toX on the floor of floorY that rests not at all between its strokes as
    // its switch is now and some 30 frames or more the other way (MeatSaw's two ways): it never leaves a gap for it to walk
    // under, and the other way does. nullptr if none.
    bool SawFlipLever(Bot& bot, const SweepAt& saw);
    // AO, saving them: whether pulling a lever of leverSwitch, whose timer trigger turns flipSwitch, also turns a door or wall of
    // the floor between the Mudokon (mudX) and aheadX, open now, shut on it
    static bool TimedFlipShuts(const NavGraph& nav, const World& world, s32 leverSwitch, s32 flipSwitch, s32 mudX, s32 aheadX, s32 floorY, bool half);
    static const SweepAt* GaplessSaw(const std::vector<SweepAt>& sweeps, s32 mudX, s32 toX, s32 floorY, bool half);
    // AO, saving them: a saw over a follower's way that never rests as its switch is (GaplessSaw), behind another of that switch,
    // nearer the Mudokon, that rests as it is and would not once it is turned: the cell between the two he leads it from (abeCell,
    // next to the far saw) and the one it stops at, a cell back (mudCell), and the first cell past the far saw (pastCell); false if none such
    static bool PocketBeforeSaw(const NavGraph& nav, const std::vector<SweepAt>& sweeps, s32 mudX, s32 toX, s32 floorY, bool half, s32& abeCell, s32& mudCell, const SweepAt** far, s32* pastCell = nullptr);
    bool PocketStep(Bot& bot, const Entity& mud, const Entity& portal, const std::string& lastFailed, TaskStep& out);
    // As FollowerSwept, for a set off from earliest to latest frames after the press
    static bool FollowerSweptSetOff(const std::vector<SweepAt>& sweeps, s32 mudX, s32 toX, s32 floorY, bool half, s32 earliest, s32 latest);
    // (frames from "follow me" to its first step, said from more than two cells off to one listening: PocketStep)
    static const s32 kFarSetOff = 42;
    // The first frame from his first press that a Mudokon following him, two cells or less from him, sets off on (it may be
    // up to 6 later)
    static s32 FollowerSetOff(s32 mudX, s32 abeX, bool turns, bool half);
    // AO, saving them: where on his floor to wait for a sweep to be clear of a Mudokon's way, so that it is clear of him as
    // well over the next frames: his cell where that is out of the sweeps' way, else the nearest cell of his line that is
    // (the nearer to towardX of two as near), or -1 with none
    static s32 SweepFreeWait(const NavGraph& nav, const std::vector<SweepAt>& sweeps, s32 abeNode, s32 towardX, s32 frames);
    // (AO) Back on a bird portal's screen from a trip off it to bring its doves back, at the cell from: whether he chants from there
    // rather than going on to the cell he chants from (chantFrom), because his way there (the cheapest, by cost) goes through a cell
    // within its doves' reach (Domain::AoDovesScared), which scares them off again; from itself is out of that reach
    static bool ChantFromWhereBack(const NavGraph& nav, const NavGraph::EdgeCost& cost, s32 from, s32 chantFrom, s32 portalX1, s32 portalY2, bool half);
    // AO, saving them: off a bird portal's screen and back by a hoist up that takes him over the screens' edge, let go of as soon as
    // the screen has changed, so he never sets foot on the floor up there (an AO long hoist: the screen changes as he goes up past
    // its edge, some 10 frames before he hangs from the ledge). The cell at the foot of the nearest such hoist he gets to without
    // leaving the screen, or -1; only where that is nearer than any cell off the screen (the Stock Yards' path 2: from 5610,795
    // the way off the screen by the portal of 2338 is shorter than the way up to the hoist of 5660,694). RuptureFarms' return path 16: the doves of the portal of 3636,1276 scared off by the Slig asleep
    // 48 from it, and the only way off that screen up to the floor of 795, where the Slig of 3462 shot him as he came up, 3 times.
    static s32 HangTripFoot(const NavGraph& nav, s32 from, s32 cam, const NavGraph::EdgeCost& cost, s32* footCost = nullptr);
    // Only as far along its way to the portal as takes it out from under the drill, and left there
    void LeadOffDrill(u32 drillId)
    {
        mOffDrill = drillId;
    }
    // The way the car is to go (-1 left, 1 right): the Mudokon is led to the other side of it, behind it, from wherever it stands (one beside it
    // on the side it came from is led further back, not past it)
    void LeadBehindFor(s32 pushDir)
    {
        mBehindDir = pushDir;
    }
    // Whether a Mudokon at x is led off far enough behind the car
    bool LedBehind(const Entity& car, const Entity& mud, s32 x)
    {
        return OffDone(car, mud, x, 0, true);
    }
    // (AE save_all) Only as far as the portal's floor, and left there, not chanted through: one of a team of wheels there
    // (Domain's BlindWheelCrews, Key::LedDown)
    void LeadDownOnly()
    {
        mDownOnly = true;
    }
    // (AE save_all, the Brewery) Only as far as the cell node on its way, and left there: gathered there with others to be
    // led on together (Domain's BlindSlogEscorts)
    void LeadTo(s32 node)
    {
        mLeadTo = node;
        mDownOnly = true;
    }
    // (AE save_all, the Brewery) Every blind one of its screen hears him: hello is "all o' ya" (BlindEscortTask)
    void LeadAll()
    {
        mAllHear = true;
    }
    // (AE save_all, the Brewery) The blind Mudokons stood or walking on its floor within reach of it, it too
    static std::vector<const Entity*> BlindGroupBy(const World& world, const Entity& mud, s32 reach);
    // (AE save_all, FeeCo) Another blind Mudokon following him, on the floor of y and further on the way dir than mud (the
    // furthest on), or null
    static const Entity* BlindAheadOf(const World& world, const Entity& mud, s32 y, s32 dir);
    // (AE save_all, the Brewery's Zulag 7) Whether a blind Mudokon listening at mudX on the floor of mudY, told follow me
    // now and told wait so that it stops at stopX on that floor, walks under the drill (as it will be, sweep) without being
    // touched: off some 54 frames from now (48..62), at 2.4 to 3 a frame, hit only with its middle within 3 of the drill's
    // rectangle and the drill's bottom down to its head (Drill::DamageTouchingObjects)
    static bool BlindWalkClearOfSweep(const SweepAt& sweep, s32 mudX, s32 mudY, s32 stopX);
    // (AE save_all, the Brewery) Another Mudokon on the floor of y within reach of x, not following him (nor a ring giver,
    // nor gone), the nearest: one of a group that is to go into the portal with the others, or null
    static const Entity* StragglerBy(const World& world, const Entity& mud, s32 x, s32 y, s32 reach);
    // (AO save_all) Once mud has stepped off the end of its floor (endNode) on its way to the portal of backFrom: another Mudokon
    // left on that floor (walked to from endNode by walks alone, where it was last seen), at its ease, not blind, not following,
    // when he has no near way back up from backFrom (abeCost, NearWay): the one to send off that end too before he goes down, or
    // null. Each trip back up is another crossing.
    // (AO save_all) The cells of mudNode's screen, within 150 of it, off its floor, that it comes down to by walks and falls
    // (Domain::AoMudReach), from which the way back onto its floor is far (AoFarOnto)
    static constexpr s32 kNoX = -100000;
    static std::set<s32> AoFarTellCells(const NavGraph& nav, s32 mudNode, bool half, s32 portalX = kNoX, const World* world = nullptr);
    // (AO) Another Mudokon is the one led (its follower state of the one before cleared) / the cells he is told from are known
    void SwapMud(u32 id);
    void NoteFarTell(const std::set<s32>& farTell);
    // For the tests: the follower state, set and read
    void SetFollowerStateForTest(bool wasFollowing, s32 offWaits, bool underFar)
    {
        mWasFollowing = wasFollowing;
        mOffWaits = offWaits;
        mUnderFar = underFar;
    }
    bool FollowerStateClear() const
    {
        return !mWasFollowing && mOffWaits == 0 && !mUnderFar && !mUnderGo;
    }
    bool UnderFar() const
    {
        return mUnderFar;
    }
    static const Entity* AoLeftOnFloor(const World& world, const NavGraph& nav, const Entity& mud, s32 endNode, s32 backFrom, const NavGraph::EdgeCost& abeCost);
    // (AE save_all) Whether a portal is a Shrykull's, wanting more than one Mudokon at one chant: its group goes in together
    static bool ShrykullGroup(const World&, const Entity* portal)
    {
        return portal && portal->mShrykullCount > 1;
    }
    // Others standing with it go too ("all o' ya"): the place behind the car is that many cells further back
    void LeadGroup(s32 others)
    {
        mGroup = others;
    }
    // AE: it is on a floor he can't get to, on the portal's screen: chanted for from the cell node, and it goes by
    // itself (Domain's MudokonThing)
    void ChantFrom(s32 node)
    {
        mChantFrom = node;
    }

private:
    // A blind Mudokon is walked to the portal's floor a straight stretch at a time: talked to from the side it
    // is to walk to, told to wait where the stretch ends, and dropped through the trap door it stops on.
    // True once it is there, else step is what to do.
    bool LeadBlind(Bot& bot, const Entity& mud, const Entity& portal, const std::string& lastFailed, TaskStep& step);
    // (AE save_all, the Brewery's Zulag 7: the blind ones led all together onto a lift to be ridden, see LeadBlind)
    bool ZulagSevenGroupRide(const Bot& bot) const;

    // Led off far enough: out from under the drill, or behind the mine car (a cell past it, away from where it was; AE,
    // saving them: two, the car set off kills one a cell from it. The Mines' path 5: #9000 stood at 2212 behind the car of
    // 2237, and the car's first move right ran it over.)
    bool OffDone(const Entity& off, const Entity& mud, s32 x, s32 y, bool twoCells = false)
    {
        if (off.mKind == EntityKind::eMineCar)
        {
            const s32 carX = off.mLive ? off.mLiveX : off.CentreX();
            return mBehindDir != 0 && (x - carX) * mBehindDir <= -(twoCells ? 2 : 1) * NavGraph::GridStep(mud.mHalf);
        }
        return !Domain::UnderDrill(off, mud, x, y);
    }

    u32 mMud;
    u32 mPortal;
    // (AO, saving them) Called off the end of its floor down onto another screen from a cell of its own screen past that end
    // (Domain::AoScreenDropEdge): the edge, the cell he calls from, how often he has gone there and said it, when he last did, and
    // where it stood then
    std::unique_ptr<GoToTask> mDropGo;
    s32 mDropEdge = -1;
    s32 mDropCall = -1;
    s32 mDropGoes = 0;
    s32 mDropCalls = 0;
    s32 mDropAt = -1000;
    s32 mDropMudX = -1;
    s32 mDropWaits = 0;
    s32 mDropSweepWaits = 0;
    // (it is down: he goes down after it, his own way, before leading on)
    bool mDropAfter = false;
    // (down after it: the cell he goes down to, and the times another way was taken, a fall of it given up)
    s32 mDropLand = -1;
    s32 mDropAgain = 0;
    s32 mChantFrom = -1;
    s32 mChants = 0;
    s32 mChantGoes = 0;
    // (AO: times gone off the portal's screen and back to bring its doves back, ChantPortalGone)
    s32 mChantOffs = 0;
    // (and back on its screen from such a trip, not yet chanted from there: ChantFromWhereBack)
    bool mChantBack = false;
    // (AO, saving them: off the portal's screen and back by a hoist, HangTripFoot: 1 to its foot, 2 up it till the screen changes, 3 let
    // go and back down; the foot, the portal's screen, frames in the stage, and how many trips)
    s32 mHangStage = 0;
    s32 mHangFoot = -1;
    s32 mHangCam = -1;
    s32 mHangFrames = 0;
    s32 mHangTrips = 0;
    bool StartHangTrip(Bot& bot, s32 cam, bool sayWait);
    bool HangTripStep(Bot& bot, const std::string& lastFailed, TaskStep& out);
    // (AE, saving them: frames Abe has stood in a trance at the spot it is chanted for from, a Slig of his still taken over)
    s32 mTranceWaits = 0;
    u32 mOffDrill = 0;
    bool mDownOnly = false;
    // (AO, LeadDownOnly) Frames since "wait" was said to it by the portal, and how many times
    s32 mWaitSince = 0;
    s32 mWaitSaid = 0;
    s32 mLeadTo = -1;
    bool mAllHear = false;
    s32 mGroup = 0;
    s32 mBehindDir = 0;
    s32 mCarHeld = 0;
    std::unique_ptr<GoToTask> mLedgeGo;
    bool mLedgeGone = false;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<RecruitTask> mRecruit;
    // (AE, killing them: once it follows him on his floor, killed there, not led on to the portal: KillsLed)
    std::unique_ptr<KillTask> mKillLed;
    bool mKillBlind = false;
    bool mKillBlindTried = false;
    bool mKillWhyLogged = false;
    std::unique_ptr<UseTask> mUse;
    // (AE save_all: one that stays up on its floor, farted off it from beside it)
    std::unique_ptr<GoToTask> mPushGo;
    s32 mPushes = 0;
    s32 mPushGoes = 0;
    s32 mPushWait = 0;
    s32 mPushLastX = -1;
    s32 mPushLastY = -1;
    s32 mPushSince = 0;
    s32 mPushLine = -1;
    // (AE, saving them, the Barracks: onto the screen of one on a ledge he has no way onto, to tell it from there)
    std::unique_ptr<GoToTask> mUnderGo;
    s32 mUnderGoes = 0;
    s32 mRecruits = 0;
    // (AE, saving them, the Barracks: its GoTo was off bringing a lift for them (GoToTask::LiftStage): the talks so far not
    // counted once that is over)
    bool mLiftBringing = false;
    s32 mPhase = 0;
    s32 mWaits = 0;
    s32 mPortalLogs = 0;
    // (AE save_all, the Brewery's path 20: times the Mudokon led has been changed for one of the group not following)
    s32 mGroupSwaps = 0;
    s32 mLeftSwaps = 0;
    bool mUnderFar = false;
    // AE, saving them: the frames waited for a flying Slig over the way a Mudokon is led to go by
    s32 mFlierWaits = 0;
public:
    // A flying Slig over the stretch a Mudokon is led along (x1 to x2 at about y), its sight a screen either side
    static bool FlierOverLead(const std::vector<FlierAt>& fliers, s32 x1, s32 x2, s32 y);
    // (ae2) The frames to wait before a crossing from x1 to x2 along y is out of sight of every flying Slig on its round (their places a lap ahead,
    // from their tracks: FlierFlight::FoeRound): 0 go now, -1 no gap in the round long enough, -2 not known (one is not on a closed round)
    static s32 RoundGap(Bot& bot, s32 x1, s32 x2, s32 y);
    // Whether to wait this step for a flying Slig before a crossing, counting the frames waited (mFlierWaits); logs once
    bool WaitForFliers(Bot& bot, s32 x1, s32 x2, s32 y, const char* what);
    bool mGapSaid = false;
private:
    bool mDovesWait = false;
    bool mDovesWaitSaid = false;
    // AE, saving them, the Barracks: no cell level with the portal to come back to out of the doves' reach: one on another
    // floor of its screen will do (DovesSpotAny)
    bool mDovesAnyFloor = false;
    s32 mDovesRetries = 0;
    s32 mDovesSettle = 0;
    std::unique_ptr<Task> mShut;
    bool mShutTried = false;
    s32 mRespawns = 0;
    s32 mStandUps = 0; // presses up to stand from a crouch to chant
    bool mBlindThere = false;
    bool mNoStand = false;
    // Pulling the lever of a drill that is between a blind Mudokon and its portal
    std::unique_ptr<UseTask> mDrillStop;
    // (AO, saving them: a meat saw over the follower's way that leaves it no gap, turned the way that does by its lever: GaplessSaw)
    std::unique_ptr<UseTask> mSawFlip;
    s32 mSawFlips = 0;
    // (told to wait first: it would walk after him under the saw on his way to the lever)
    bool mSawFlipWait = false;
    // (PocketStep: 0 not looked at, 1 on the way to his cell, 2 there, 3 timing "follow me", 4 until it stands, 5 done, 6/7 on past the far saw once it is turned, 8/9 hello and a timed "follow me" from there, 11 done; -1 none)
    s32 mPocketStage = 0;
    s32 mPocketAbe = -1;
    s32 mPocketMud = -1;
    s32 mPocketPast = -1;
    s32 mPocketTarget = -1;
    s32 mPocketWaits = 0;
    s32 mPocketLastX = -1;
    std::unique_ptr<GoToTask> mPocketGo;
    s32 mBlindPhase = 0;
    s32 mBlindStop = -1;
    s32 mBlindDir = 0;
    s32 mBlindTrap = -1;
    s32 mBlindRide = -1;
    s32 mBlindTries = 0;
    s32 mBlindWaits = 0;
    s32 mBlindLastX = 0;
    // (AO: it was following, and is off his screen now: waited for a while to come on)
    bool mWasFollowing = false;
    // (AO, saving them: the Mudokon is brought onto its portal's floor by following his x along its own, him on his way to a cell of the
    // portal's screen its doves don't mind; where it last was)
    bool mLeadByX = false;
    // (AO: the way to chant from over a Scrab's floor, timed as a stint: ScrabWaryTask)
    std::unique_ptr<Task> mWary;
    // (AO: meat for Paramites that team up on the level he chants from, put down on his screen away from his way there before
    // he goes: 0 not wanted or done, 1 to face and take it in hand, 2 to throw, 3 until they are after it. PackMeatStep.)
    s32 mPackPhase = 0;
    s32 mPackFrames = 0;
    bool mPackLeft = false;
    bool mPackFed = false;
    bool mPackNoted = false;
    s32 mPackKind = 0;
    s32 mPackBy = -1;
    s32 mPackRescuedAt = -1;
    TaskStep PackMeatStep(Bot& bot, s32 by);
    // (AO: with no meat in hand, the sack over the pack's floor knocked down for them from its ledge: 0 not begun or done, 1 to the cell under it
    // and the jump up, 2 until they are after the meat. PackSackStep, Domain::KnockSack.)
    s32 mSackPhase = 0;
    s32 mSackFrames = 0;
    s32 mSackWaited = 0;
    TaskStep PackSackStep(Bot& bot, s32 by);
    s32 mByXMudX = -1;
    // (AO, saving them: chanted for with no hello, on its portal's floor in its reach already: how many times)
    s32 mAloneChants = 0;
    s32 mOffWaits = 0;
    s32 mBlindStill = 0;
    bool mBlindAhead = false;
    // (AE, saving them, FeeCo's path 5: the one led before the one ahead of it was taken on, while it may still follow, else 0)
    u32 mBlindBehind = 0;
    // (and whether that one has been gone back to: once, not back and forth between the two)
    bool mBlindBackTo = false;
    // (AE, saving them: a lift on its way brought to its stop first, and the times that was done)
    s32 mLiftFetches = 0;
    // (AE save_all, the Brewery) waits for the other blind ones of the group to come onto the lift it is to ride
    s32 mBlindLiftWaits = 0;
    // (AE save_all, the Brewery's Zulag 7) a group led onto a lift together: hellos said and frames waited for all of
    // them to listen and face the way they go before the follow me, see LeadBlind
    s32 mBlindFaceHellos = 0;
    s32 mBlindFaceWaits = 0;
    bool mBlindFaceHelloing = false;
    // (AE, saving them, the Brewery: the drill its stretch goes under, the follow me timed for it as it rises, and the
    // frames waited for that, see LeadBlind)
    u32 mBlindDrill = 0;
    s32 mBlindDrillWaits = 0;
    // (hellos said to it from the talk cell before a timed follow me, as it stopped listening)
    s32 mBlindDrillHellos = 0;
    // (AE, saving them: where it is talked to from when its floor has no cell for it ahead of it, see LeadBlind)
    s32 mBlindTalk = -1;
    // (AE, saving them: and told with "all o' ya" from there, the others behind the car with it, see LeadBlind)
    bool mBlindTalkAll = false;
    // (AE, saving them: where its hello is said from, when from mBlindTalk another Mudokon would answer it, see LeadBlind;
    // and that hello is being said)
    s32 mBlindHello = -1;
    bool mBlindHelloing = false;
    // (true but where it is to be seen to, see LeadBlind)
    bool mBlindHelloChecked = true;
    // (AE, saving them: a switch that shuts its way flipped with its lever between two stretches, and the times)
    std::unique_ptr<UseTask> mBlindFlip;
    s32 mFlips = 0;
    // (AE, saving them: a drill that nothing stops about to reach a Mudokon on his screen, and a lift near him that goes
    // off it: away by the lift and back, which puts the drills of the screen back up (Drill::VScreenChanged). 0 not
    // riding, 1 off the screen, 2 back. See DrillRide.)
    bool DrillRide(Bot& bot, TaskStep& out);
    s32 mRide = 0;
    s32 mRideFrom = -1;
    s32 mRideTo = -1;
    s32 mRides = 0;
    std::unique_ptr<GoToTask> mRideGo;
    // (and first, that Mudokon not with him: all o' ya and follow me from where he is, then down to the lift's lowest stop
    // on the screen for them to come onto: 3 calling, 4 on the way down)
    std::unique_ptr<RecruitTask> mRideCall;
    s32 mCalls = 0;
    // (and then 6, waiting at that stop for them to come onto the lift; and whether he has just come back by it, the
    // drills put back up)
    s32 mRideWait = 0;
    bool mFresh = false;
    // (the Mudokons with him on the lift left off it at its stop off the screen, once: 8 to there, 9 told to wait, 10 back
    // onto the lift)
    bool mParked = false;
    // (the ride off the screen and back is the one before a call)
    bool mCallNext = false;
    // (where they are left; 11 telling them to follow first)
    s32 mRidePark = -1;
};

// AE, saving them (Domain's eHangDrillSlig): from the foot of a ledge up the hoist mHoist to hang from it; up as Slig
// mSlig is about to turn its back, turned, and the hop mHop over to hang from the end of its floor; hung there until it
// is about to turn its back again, up, and lever mLever pulled: the drill it drops comes down on the Slig before it has
// turned round. Measured (Bonewerkz' path 3, Secret 24): it stands 55 frames facing him, turns in 9, stands 30 with its
// back to him; up from hanging takes 23 frames, the pull 15 more and the drill 5: up 2 frames before it turns, it died
// as it turned back. Up from the first ledge 10 frames before it turns, he hung from its floor's end as it turned back.
class HangDrillSligTask final : public Task
{
public:
    HangDrillSligTask(u32 lever, u32 slig, s32 hop, s32 hoist)
        : mLever(lever)
        , mSlig(slig)
        , mHop(hop)
        , mHoist(hoist)
    {
    }
    ~HangDrillSligTask() override;
    std::string Name() const override
    {
        return "Drop the drill of Lever#" + std::to_string(mLever) + " on Slig#" + std::to_string(mSlig);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Up on the Slig's floor or about to be (the flee from a Slig next to him is not for then)
    bool Exposed() const
    {
        return mPhase >= 3;
    }

private:
    u32 mLever;
    u32 mSlig;
    s32 mHop;
    s32 mHoist;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the foot of the ledge, 1 up to hang, 2 hung there, 3 up and turned, 4 the hop, 5 hung from its floor, 6 up,
    // 7 the lever pulled
    s32 mPhase = 0;
    s32 mWaits = 0;
};

// A Slig walks a floor under a drill that comes down once when its ring is pulled: the ring is pulled as the Slig
// walks in under it
class TrapSligTask final : public Task
{
public:
    TrapSligTask(u32 ringId, u32 drillId)
        : mRing(ringId)
        , mDrill(drillId)
    {
    }
    std::string Name() const override
    {
        return "Drop Drill#" + std::to_string(mDrill) + " on the Slig";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The ring and the drill to do it with for a Slig, where the ring is pulled from a floor the Slig isn't on
    static bool Find(const NavGraph& nav, const World& world, const SligAt& slig, u32& ring, u32& drill);

private:
    // With Mudokons to save, a blind one under the drill is called out from under it first: from the ring, while
    // the Slig is off past the drills, and told to wait once it is clear. True while that is going on.
    bool CallMudOff(Bot& bot, s32 x1, s32 x2, const SligAt* slig, TaskStep& step);

    u32 mRing;
    u32 mDrill;
    std::unique_ptr<GoToTask> mGo;
    s32 mPhase = 0;
    s32 mWaits = 0;
    s32 mPulls = 0;
    s32 mLastX = 0;
    s32 mCallWaits = 0;
    s32 mSinceLine = 1000;
    bool mSaidHello = false;
    // The one called, until it has been told to wait
    u32 mCalled = 0;
};

// A blind Mudokon is called from the wheel's side of it, walks until the wheel stops it, and is told to work
// One task and then another: the first to its end, then the second (a failure of either is the whole's)
// Buttons held a while once, then done (a word said: AO's hello that wakes a Slig asleep on the screen)
// AO: into a Slog kennel's trigger zone as far as the cell mTrigger, and back up at once by the running jump from there to the
// ledge cell mLedge, pulled up (Domain's KennelLure): the Slog it lets out is under the ledge when he is up
class LureKennelTask final : public Task
{
public:
    LureKennelTask(s32 trigger, s32 ledge)
        : mTrigger(trigger)
        , mLedge(ledge)
    {
    }
    std::string Name() const override
    {
        return "Set off the kennel and back up";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mTrigger;
    s32 mLedge;
    // 0 to the trigger cell, 1 the jump, 2 up onto the ledge
    s32 mPhase = 0;
    std::unique_ptr<GoToTask> mGo;
};

// AO: at a run from where he stands to the take-off of the running jump mEdge, off it and up onto its ledge, pulled up, with no
// stop (Domain's ZoneSlogRunIns): the Slog the run wakes comes after him all the way, and is no reason to turn off it
class RunJumpUpTask final : public Task
{
public:
    explicit RunJumpUpTask(s32 edge)
        : mEdge(edge)
    {
    }
    std::string Name() const override
    {
        return "Run to the ledge and up";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mEdge;
    // 0 the run and the jump, 1 up from hanging
    s32 mPhase = 0;
};

class PressTask final : public Task
{
public:
    PressTask(std::string name, u32 bits, s32 frames)
        : mName(std::move(name))
        , mBits(bits)
        , mFrames(frames)
    {
    }
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot&, const std::string&) override
    {
        if (mDone)
        {
            return TaskStep::Done();
        }
        mDone = true;
        return TaskStep::Do(Prim::Wait(mFrames, mBits));
    }

private:
    std::string mName;
    u32 mBits;
    s32 mFrames;
    bool mDone = false;
};

// A task whose failing is no matter: done either way (AO's pair of Sligs, the first taken over shot by the other)
class AnywayTask final : public Task
{
public:
    explicit AnywayTask(std::unique_ptr<Task> inner)
        : mInner(std::move(inner))
    {
    }
    std::string Name() const override
    {
        return mInner->Name();
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override
    {
        TaskStep step = mInner->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return TaskStep::Done();
        }
        return step;
    }

private:
    std::unique_ptr<Task> mInner;
};

class SequenceTask final : public Task
{
public:
    SequenceTask(std::string name, std::unique_ptr<Task> first, std::unique_ptr<Task> second)
        : mName(std::move(name))
        , mFirst(std::move(first))
        , mSecond(std::move(second))
    {
    }
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override
    {
        if (mFirst)
        {
            const TaskStep step = mFirst->Next(bot, lastFailed);
            if (step.mKind != TaskStep::Kind::eDone)
            {
                return step;
            }
            mFirst.reset();
        }
        return mSecond->Next(bot, lastFailed);
    }
    // The first of the two while it is still at it, or null
    const Task* First() const
    {
        return mFirst.get();
    }

private:
    std::string mName;
    std::unique_ptr<Task> mFirst;
    std::unique_ptr<Task> mSecond;
};

// AO, saving them: before a Slig is lured under a thing that drops (LureSligTask with a lever): a Mudokon at its work under that
// thing is called off it, and it and any others that follow him are brought to the lever's cell and told to wait there, out of the
// thing's reach and not taken along into the Slig's sight. RuptureFarms' path 18: #6014 works at 7708 under the barrel of 7731 and
// died with the Slig; #6013 and #7018 were shot as he came to be seen with one in tow (a31).
class ClearTheDropTask final : public Task
{
public:
    ClearTheDropTask(u32 lever, s32 park)
        : mLever(lever)
        , mPark(park)
    {
    }
    std::string Name() const override
    {
        return "clear the drop of Mudokons";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // A Mudokon that follows him and has stopped clear of the drop: it can be told to wait
    static bool ParkedClear(s32 mudX, s32 mudY, bool moving, s32 dropX, s32 floorY);

private:
    u32 mLever;
    s32 mPark;
    u32 mMud = 0;
    s32 mPhase = 0;
    s32 mWaits = 0;
    std::unique_ptr<Task> mRecruit;
    std::unique_ptr<GoToTask> mGo;
};

// A Mudokon that stands a cell from a lever: hello and work, said from within two cells of it, and it pulls it
// (Mudokon.cpp, Brain_4_ListeningToAbe: on work it pulls a lever a grid to either side of it)
class MudLeverTask final : public Task
{
public:
    // (caged, mode 1: one in a cage with its lever, told to follow him up to the bars first; mode 2: told from the
    // floor under its ledge, Domain::MudLevers)
    MudLeverTask(u32 mudId, u32 leverId, s32 mode = 0)
        : mMud(mudId)
        , mLever(leverId)
        , mCaged(mode == 1)
        , mUnder(mode == 2)
    {
    }
    std::string Name() const override
    {
        return "Have Mudokon#" + std::to_string(mMud) + " work Lever#" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mMud;
    u32 mLever;
    bool mCaged = false;
    bool mUnder = false;
    std::unique_ptr<GoToTask> mGo;
    s32 mStart = -1;
    s32 mFrames = 0;
    s32 mWorkSaid = 0;
    s32 mHelloAt = -1000;
    s32 mFollowAt = -1000;
};

class SendToWheelTask final : public Task
{
public:
    SendToWheelTask(u32 mudId, u32 wheelId)
        : mMud(mudId)
        , mWheel(wheelId)
    {
    }
    std::string Name() const override
    {
        return "Send Mudokon#" + std::to_string(mMud) + " to wheel #" + std::to_string(mWheel);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mMud;
    u32 mWheel;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<RecruitTask> mRecruit;
    s32 mPhase = 0;
    s32 mWaits = 0;
    s32 mLastX = 0;
    s32 mStill = 0;
    s32 mSaid = 0;
};

// Wheels that only count turned together: Mudokons are brought along, stop at the wheels on the way to Abe's, are
// told to work, and Abe turns the last one
class WorkTogetherTask final : public Task
{
public:
    explicit WorkTogetherTask(u32 logicId)
        : mLogic(logicId)
    {
    }
    std::string Name() const override
    {
        return "Work together for SwitchLogic#" + std::to_string(mLogic);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLogic;
    Team mTeam;
    bool mPlanned = false;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<RecruitTask> mRecruit;
    u32 mRecruiting = 0;
    s32 mRecruits = 0;
    s32 mStage = 0;
    s32 mWaits = 0;
    s32 mStill = 0;
    s32 mLastSum = 0;
    s32 mRounds = 0;
    s32 mTurns = 0;
    u32 mMine = 0;
    bool mSaidWork = false;
    // Levers: a Mudokon is led to the cell its lever is pulled from and told to wait there; then Abe's own, with
    // "Work" said as he pulls
    TaskStep Levers(Bot& bot, const std::string& lastFailed);
    std::unique_ptr<Task> mUse;
    s32 mLeverStage = 0;
    s32 mPlaceWaits = 0;
    s32 mLastMudX = 0;
public:
    // Planned from below (Team::mBelow): it keeps him out of the flying Sligs' sight itself
    bool MindsFliers() const
    {
        return mPlanned && mTeam.mBelow;
    }

private:
    // From below (Team::mBelow): the Mudokons dropped onto the wheels' floor one at a time, and each sent to a wheel
    // from the floor under it. What is done is read from where they are each time (the plan may start it over).
    TaskStep FromBelow(Bot& bot, const std::string& lastFailed);
    // Hello until it listens, then word (a word at most every so often)
    TaskStep BelowTalk(Bot& bot, const Entity& mud, u32 word, const char* what);
    // All o' ya, then word (to all of them on his screen)
    TaskStep GroupSay(Bot& bot, u32 word, const char* what);
    bool mBelowAllYa = false;
    s32 mBelowSaidAt = -1000;
    // From the flying Sligs' rounds (Bot::Fliers), the frames from now to the first in [from, to] in which one would see
    // him at x, y (to + 1: none would; from: one is on that screen whose round isn't known)
    s32 BelowSeen(const Bot& bot, s32 x, s32 y, s32 from, s32 to) const;
    std::string BelowFliersNote(const Bot& bot) const;
    // Where he was when he went to hide, and what is to be clear of them from there to go back
    s32 mBelowBack = -1;
    bool mBelowBanned = false;
    u32 mBelowMud = 0;
    s32 mBelowLastX = 0;
    s32 mBelowStill = 0;
    s32 mBelowSince = 1000;
    s32 mBelowPulled = 1000;
    s32 mBelowTalks = 0;
    s32 mBelowWaits = 0;
    s32 mBelowFrames = 0;
    s32 mBelowGoes = 0;
    s32 mBelowLeads = 0;
    bool mBelowHiding = false;
    s32 mBelowAway = 0;
    s32 mBelowHides = 0;
    s32 mBelowWaitsHidden = 0;
    // (the frame until which the way he is going was seen to be clear of them)
    s32 mBelowGoUntil = -1;
    // (each Mudokon's x as last seen, and for how many calls it has been there)
    std::map<u32, std::pair<s32, s32>> mBelowStillAt;
};

// Slap a Mudokon until it is dead
class KillTask final : public Task
{
public:
    explicit KillTask(u32 mudId)
        : mMud(mudId)
    {
    }
    std::string Name() const override
    {
        return "Kill Mudokon#" + std::to_string(mMud);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mMud;
    std::unique_ptr<GoToTask> mGo;
    s32 mSlaps = 0;
    s32 mCloseIns = 0;
    s32 mWaits = 0;
    bool mNoStand = false;
    bool mPause = false;
    s32 mHeld = 0;
};

// Another task, with any Slig that watches the place it works at got rid of first: Abe takes it over from a floor
// it can't see him on and blows it up
class ClearSligTask final : public Task
{
public:
    // What a call while waiting to take a Slig over counts against the 2400 of the chant: 20, or the 6 frames waited
    // while it is off his screen where that is counted as it is (the Brewery's path 10)
    static s32 ChantWaitUnits(bool here, bool offScreenAsItIs);
    // Whether the chant is held while the Slig to take over is off his screen (AO: it is picked 70 frames after the last frame with none on it)
    static bool ChantWhileOff(bool isAe);
    // shootIt: the entity is a Mudokon to be killed, which the Slig can do as well
    ClearSligTask(u32 entity, std::function<std::unique_ptr<Task>()> make, bool shootIt = false)
        : mEntity(entity)
        , mShootIt(shootIt)
        , mMake(std::move(make))
        , mInner(mMake())
    {
    }
    // A Slig that has woken next to Abe (he came down beside it): chant where he stands, shoot what else is on
    // its floor with it, burst it. Nothing is done after.
    static std::unique_ptr<ClearSligTask> Ambush()
    {
        auto task = std::make_unique<ClearSligTask>(0, []() -> std::unique_ptr<Task>
        {
            return nullptr;
        });
        task->mAmbush = true;
        return task;
    }
    // A Slig on the floor a flying mine comes down to: chant where he stands (out of reach of the blast), and
    // walk it into the mine. Both are gone. (The walkthrough's way with the Barracks' workers' campus: "possess
    // the sleeping Slig. Use him to blow up the Flying Mine.")
    // (AE, saving them: backNode >= 0, there first, out of the blast's reach and off the Slig's floor, and still there)
    static std::unique_ptr<ClearSligTask> IntoMine(u32 mine, s32 backNode = -1)
    {
        std::unique_ptr<ClearSligTask> task = Ambush();
        task->mMine = mine;
        task->mBackNode = backNode;
        return task;
    }
    // Which side of a lever what it lets out comes from: -1 left only, 1 right only, 0 none or both (AO, rule 19: the end a possessed Slig pulls from)
    static s32 KennelSide(const World& world, const Entity& lever);
    static s32 KennelStand(const NavGraph& nav, const Entity& lever, s32 at, bool half, s32 kennelSide, const std::function<bool(s32)>& reaches);
    ~ClearSligTask() override;
    std::string Name() const override
    {
        return mInner ? mInner->Name() : mMine ? "Walk a Slig into the flying mine" : "Take over the Slig that woke";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The Slig that would see Abe working at (x, y), or null. Asleep ones and ones not about don't count.
    static const SligAt* Watcher(const NavGraph& nav, const World& world, s32 x, s32 y, bool half);
    // A shot of the Slig he is in gets to x on its floor: it stops at the edge of the screen shown (Bullet.cpp)
    static bool ShotReaches(const NavGraph& nav, const SligAt& me, s32 targetX);
    // What to hold as the Slig "me" to shoot what is at x on its floor, or 0 when x is null: nothing left to
    // shoot, time to burst
    static u32 AsSlig(const SligAt& me, const s32* x);
    // Where the next thing to shoot is: another Slig on its floor, then the Mudokon (if it is to die)
    // (slogs: the Slogs on its level near it too)
    // (nav: not one past a wall on its floor, which it would walk into holding the way to it till it gave up)
    static bool Target(const World& world, const SligAt& me, const Entity* mud, s32& x, bool slogs = true, const NavGraph* nav = nullptr);
    // AO: whether the alarm a shot under the claw (a security orb entity, its alarm's switch in mInputs[0]) sets off lets
    // something out: a switch that another thing of the map uses (a Slig spawner, a door). A claw read without one: yes.
    static bool AlarmLetsOut(const World& world, const Entity& claw);
    // Nothing that is to live stands in the way of a shot along the floor at what is at targetX: a Mudokon that
    // has ducked is under it. toDie is the Mudokon that may be hit, or 0
    static bool LevelShotClear(const World& world, const SligAt& me, s32 targetX, u32 toDie);
    // (AO) The same by AO's bullet: fired from some 19 over the Slig's feet (half that at half scale), it takes the nearest
    // Mudokon, Slig, Slog or Abe whose box meets the band from 15 over that to 5 under it, along the screen that way from the
    // Slig's x on (Bullet::ShootObject): one at the Slig's own place as well. A ducked Mudokon (its top some 10 over its feet) on
    // the Slig's own floor is under it, one scrubbing crouched (some 32) is not. Measured: from the Slig at 590,314 #1003 ducked
    // at top 300 was shot (the Rupture Farms return's path 16), from 795 #8011 at 781 (the Stock Yards' path 2, its floor 6
    // lower); from 316 #4004 at 303..307 was not (path 15). Judged from where the Mudokons are now, out to the further of where the target is now
    // (targetX) and where it will be when the shot goes off (aheadX), and a cell on: a target walking past a Mudokon leaves it
    // nearer the Slig than the target.
    static bool AoLevelShotClear(const World& world, const SligAt& me, s32 targetX, u32 toDie, s32 aheadX);
    // (AO) Whether every Mudokon in the line of the shot (the stretch AoLevelShotClear judges) is seen ducking for a "look out"
    // (Entity::mAct), or knocked down or dead: one low for any other reason may be up again as the shot goes off
    static bool AoLineDucking(const World& world, const SligAt& me, s32 targetX, u32 toDie, s32 aheadX);
    // (AO) Whether the "look out" keys are still to be held: the Slig taken over says it at the end of its speak motion
    // (Slig::Motion_18_GameSpeak, then GetNextMotionIncGameSpeak), and only with the speak key still held then; let go after 2
    // frames it said nothing and stood (Motion_18 -> stand, never Motion_27_SpeakLookOut). The Stock Yards' path 2: none of
    // the look-outs to #8011 and #8013 was said, they never ducked, and the Slig they waited out beat #8011 to death.
    static bool LookOutHeld(s32 motion, s32 now, s32 lookOutAt);
    // (AO, saving them) How often the Slig says "look out" to the Mudokons in the line of its shot, firing once all of them have
    // been down at once kClearFrames running (AoLevelShotClear): they duck up to 60 frames after it and stay down 60; said again
    // before they are up it keeps them crouched instead (measured: said every 30 frames, the two by the Rupture Farms return's
    // path 15's Slig#4010 sat crouched, tops 282..285, for 300 frames; said every 60, #4004 was down at 303..307 between)
    // (AO, saving them; measured once the key was held through the speak motion (LookOutHeld): the stand scrubber of the Rupture Farms
    // return's path 15, #13011, went down at "look out" and was under the shot from some 45 to 108 frames after the press. Said
    // again only once they are up.)
    static constexpr s32 kLookOutWait = 120;
    // (AO, saving them: the frames after the press to which a Mudokon that heard "look out" is under the shot, and how many look-outs
    // are said before the Mudokons in the line are taken not to duck)
    static constexpr s32 kDuckEnd = 108;
    static constexpr s32 kLookOutTries = 10;
    // (AO, saving them) Whether to fire over the Mudokons in the line of the shot: all of them down (AoLevelShotClear) and seen
    // ducking (AoLineDucking) from clearSince (-1: one is not), the frame of the last "look out" lookOutAt. Fired only from a
    // duck seen to begin after that look-out, kClearFrames on and within kDuckBurst: not by how many look-outs were said or how
    // many frames went by. The Stock Yards' path 2: with the timing 12 frames on, #8013 was shot after one look-out, low but not
    // ducking for it.
    static bool AoFireOverDuck(s32 now, s32 lookOutAt, s32 clearSince);
    // (AO) Frames from the fire key to the shot (Slig::Motion_6_Shoot's bullet frame), with some to spare: how far on a walking
    // target is judged
    static constexpr s32 kShotLead = 10;
    // (AO, saving them) Where the Slig taken over walks on to before its "look out" to shoot at what is at targetX: a cell past the
    // furthest Mudokon that is to live and stands up (not crouched) in the line of the shot, so that only crouched ones (which duck
    // at each "look out", Brain_9_CrouchScrub) are left in it; one stood ducks only once in a while (Brain_8_StandScrub). Not to
    // within 60 of the target. me.mX where there is nothing to walk past or no room.
    static s32 AoStandPastMud(const World& world, const SligAt& me, s32 targetX, u32 toDie);
    // (AO) A Mudokon that is to live on the Slig's floor, nearer along it than what is at targetX, on that side: the shot
    // takes it whatever its height (AO Bullet::ShootObject: the nearest Mudokon in the band; a scrubbing one was hit)
    static bool AoMudInLine(const World& world, const SligAt& me, s32 targetX, u32 toDie);
    // (AO) The Slig he is in still coming down onto the floor at floorY (off a ledge or a hoist), not yet stood on it: no shot yet
    static bool AoLanding(const SligAt& me, s32 floorY);
    // A shot out of the screen from the floor behind would hit what is at targetX (and will be at aheadX when it
    // goes off), not a Mudokon in front
    static bool BehindShotClear(const World& world, const SligAt& me, s32 targetX, s32 aheadX);
    // The teleporter a controlled Slig on the floor from x1 to x2 at y takes next: one that leads to a floor not
    // in seen. Null when there is none. dest is the one it comes out of.
    static const Entity* NextTeleporter(const NavGraph& nav, const World& world, s32 x1, s32 x2, s32 y, bool half, const std::vector<s32>& seen, const Entity** dest);
    // The Slig "me" he is in can be sent round by the teleporters of its floor to a Slig that keeps a Mudokon for good:
    // one awake on that Mudokon's floor, its beat all on one screen with a security orb there (never quiet to talk in,
    // and not to be chanted at from there)
    static bool RaidFromHere(const NavGraph& nav, const World& world, const SligAt& me);
    // AE, saving them: a fall off the end of the floor `line` onto one not in seen with a teleporter on it (NextTeleporter),
    // the way on for a raid (an edge, -1: none)
    static s32 RaidDrop(const NavGraph& nav, const World& world, s32 line, const std::vector<s32>& seen);

private:
    // The Slig that woke, his: first to a shut Slig lock near, for its code (Zulag 12: "possess the lower Slig and
    // talk to the Slig Voice Lock"), then burst
    std::unique_ptr<Task> mLockTask;
    // (IntoMine: the cell he goes to before he chants, -1 none, and the frames spent at it)
    s32 mBackNode = -1;
    s32 mBackFrames = 0;
    bool mLockTried = false;
    u32 mLockId = 0;
    // (AO: the frames waited, the lock open, for the Slig a spawner the lock sets going lets out, to shoot it)
    s32 mLockSpawnWait = 0;
    u32 mSetSlog = 0;
    u32 mLockFirst = 0;
    bool mLockFirstTried = false;
    s32 mAlarmLeads = 0;
    s32 mSetPhase = 0;
    // (frames with no Slog about to set on the other, SlogAbout)
    s32 mNoSlogFrames = 0;
    // (calls to wake a Slog asleep)
    s32 mWakeCalls = 0;
    s32 mSetFrames = 0;
    s32 mHereBoys = 0;
    s32 mHereWalk = 0;
    s32 mSlogShots = 0;
    // (AO: frames spent calling an awake Slog off along its level to it, to be shot)
    s32 mFarCalls = 0;
    u32 mEntity;
    bool mShootIt;
    s32 mNoWayOn = 0;
    s32 mShootFrames = 0;
    std::function<std::unique_ptr<Task>()> mMake;
    std::unique_ptr<Task> mInner;
    std::unique_ptr<GoToTask> mGo;
    // 0 the task itself, 1 to the spot, 2 chanting, 3 in the Slig
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mCleared = 0;
    // A raid: a Slig that can be got at is taken over somewhere else and brought here by teleporter, to shoot
    // from the floor behind
    bool FindRaid(Bot& bot, std::function<bool(s32)>& spot) const;
    TaskStep RaidStep(Bot& bot, const SligAt& me);
    bool mRaid = false;
    // (AE, saving them: the Slig a raid came for, seen alive here: where it was last seen, and the frames spent waiting for it to come back)
    bool mSeenAlive = false;
    s32 mSeenX = 0;
    s32 mSeenY = 0;
    s32 mAwayFrames = 0;
    bool mAwayLogged = false;
public:
    // AE, saving them: what a raid does about the Slig it came for (seen alive in it) when that is no longer in reach: it is away, not gone,
    // while it is still in the world (alive, not hit), seen near where it was last seen, within a shot's range of the raider's stretch
    // x1..x2 but out of its reach. The raider then stands at the end of its stretch nearest it, facing its way, until it is in reach again:
    // at most kAwayBudget frames (two of its beats: the Mines' path 1, Slig#33009 walked 3037..3237, some 220 frames to and fro).
    struct Away
    {
        enum class Kind
        {
            eNo,    // gone, or never seen, or waited long enough: as before
            eWalk,  // walk toward mDir to the end of the stretch
            eTurn,  // turn to mDir
            eWait   // stand and watch
        };
        Kind mKind = Kind::eNo;
        bool mLeft = false;
        s32 mX = 0;
        s32 mY = 0;
    };
    static constexpr s32 kAwayBudget = 450;
    static Away AwayCheck(const std::vector<SligAt>& sligs, bool seen, s32 seenX, s32 seenY, const SligAt& me, s32 x1, s32 x2, s32 waited);
    // AO: a Slog about to set on another Slig: one alive, awake or asleep, on or near the level of the Slig he is in and within reach
    // of its call (or none: the one it was to set is dead)
    static bool SlogAbout(const World& world, const SligAt& me);
    static constexpr s32 kNoSlogFrames = 60;
    // The lever (its entity + 1) the Slig he takes over is walked to and made to pull first (Domain's take-over with a
    // lever), then as an ambush
    void PullFirst(u32 leverPlusOne)
    {
        mLever = leverPlusOne;
    }
    // AO: a second lever (+ 1) it is walked to and made to pull after that one, its Slogs shot first (Domain's take-over with
    // two kennel levers)
    void PullNext(u32 leverPlusOne)
    {
        mLever2 = leverPlusOne;
    }
    // The Slig (its entity + 1) it is walked to and made to shoot first (Domain's take-over with a Slig to shoot)
    // The frames with no way on to the Slig it is to shoot after which that is given up: a few steps' worth, a lift on its way
    // or a door that opens is there by then
    static bool NoWayOnIsTheEnd(s32 frames)
    {
        return frames > 150;
    }
    void ShootFirst(u32 sligPlusOne)
    {
        mShootSlig = sligPlusOne;
    }
    // What the take-over was for that is not done yet, "" when nothing: the lever not pulled, the mine not walked onto, and
    // (shotToo) the Slig to shoot not dead yet. Dead is the game's dead state (Entity::mGone, World::mFleechKilled): one
    // off the screen is still about.
    std::string Undone(const World& world, bool shotToo) const;
    // AO: and then this one (+ 1), walked on to from there, after any given before
    void ShootNext(u32 sligPlusOne)
    {
        if (sligPlusOne != 0)
        {
            mShootNext.push_back(sligPlusOne);
        }
    }
    // AO: the Slog (+ 1) to call with "Here boy" and set on that Slig with "Get 'em", not shot till then
    void SetSlog(u32 slogPlusOne)
    {
        mSetSlog = slogPlusOne;
    }
    // AO: the Slig lock (+ 1) it says the code of first, which lets that Slog out
    void LockFirst(u32 lockPlusOne)
    {
        mLockFirst = lockPlusOne;
    }
    // AE: the mine (its entity + 1) the Slig he takes over is walked onto first, which blows up the two of them (Domain's
    // take-over onto a mine)
    void WalkOnto(u32 minePlusOne)
    {
        mOnto = minePlusOne;
    }
    // The Slig to take over: chanted at even asleep
    void Taking(u32 slig)
    {
        mTaking = slig;
    }
    // AO: the Slig to take over comes to his screen by itself (a lever's spawner Slig walking off its own): waited for while it is
    // about, as AE's that runs off and back (ClearSligTask::Next)
    void ComesTo(bool on)
    {
        mComesTo = on;
    }
    // AO, saving them: chanted at from a shadow on the Slig's own floor, begun only with its back to him (Domain's "hidden on its floor")
    void OwnFloor(bool on)
    {
        mOwnFloor = on;
    }
    // AO, saving them: the Slig shoots every Slig of the floor it comes to, one after the other (Domain's shoot of the whole floor)
    void AllOfFloor(bool on)
    {
        mAllOfFloor = on;
    }
    // AO, saving them: the lever pulled again as each Slig over the self-closing trap door it opens comes onto it, those it
    // drops shot as they land (Domain::AoLeverDropsAlive)
    // (ids: the Sligs it is to drop, waited on while one is about off its screen)
    void DropSligs(bool on, std::vector<u32> ids = {})
    {
        mDropSligs = on;
        mDropIds = std::move(ids);
    }
    // AO, saving them: the cell (+ 1) in the trigger zone of Slog kennels it is walked to first, then as an ambush (Domain's
    // AoKennelZoneWalk)
    // (kennels: the World::KennelSwitch indices that walk is for: the take-over is not done, though its Slig is gone, until they are
    // empty: Undone)
    void WalkInto(s32 cellPlusOne, std::vector<s32> kennels = {})
    {
        mZoneCell = cellPlusOne;
        mZoneKennels = std::move(kennels);
    }
    // AO: a Slig at x over a trap door of doorX1..doorX2 on its level, facing left or not, is where a press of the lever now
    // drops it: where it will be the moment the door opens, lead pixels on from x the way it faces (the walk while the
    // pull goes on; 0 for one that stands), is on the door, or a little short of it. The lever's noise as it is pulled
    // stops a Slig walking there (AO Lever::VUpdate, the suspicious noise; Slig::Brain_Walking, Brain_GetAlertedTurn):
    // on the door then, it falls; short of it, it stands there or turns back and the door shuts again for nothing. The
    // Rupture Farms return's path 12: pulled for the Slig at 1452 four cells off, it stopped at 1514 short of the door
    // of 1552..1576 and went back, 22 times.
    static bool DropPullNow(s32 x, bool facingLeft, s32 doorX1, s32 doorX2, s32 lead)
    {
        const s32 at = facingLeft ? x - lead : x + lead;
        return facingLeft ? at >= doorX1 + 2 && at <= doorX2 + 4 : at >= doorX1 - 4 && at <= doorX2 - 2;
    }
    // AO: the pixels a Slig walks in that many frames (BeatWay's walk: 2.75 a frame)
    static s32 SligWalkPixels(s32 frames)
    {
        return frames * 275 / 100;
    }
private:
    friend struct BotTestAccess;
    bool mDropSligs = false;
    std::vector<u32> mDropIds;
    s32 mZoneCell = 0;
    std::vector<s32> mZoneKennels;
    // (the lever + 1 it pulls again for the next, the frames spent at that, DropSligs)
    u32 mDropLever = 0;
    s32 mDropFrames = 0;
    s32 mDropSincePull = 0;
    // (the words said to wake one asleep over the door, and when the last was)
    s32 mDropWakes = 0;
    s32 mDropWokeAt = -1000;
    // (where it stood and the way it faced as it pulled the lever first: back there and that way, a press now pulls it after
    // mDropLead frames, measured each time; when the last press was (-1: none waiting), the Sligs over the door then, and
    // the pulls in a row that dropped none of them)
    s32 mDropAtX = 0;
    bool mDropFaceLeft = false;
    s32 mDropLead = 18;
    s32 mDropPressAt = -1;
    bool mDropOpen = false;
    s32 mDropOver = 0;
    s32 mDropMisses = 0;
    bool DropStep(Bot& bot, const SligAt& me, TaskStep& out);
    bool mOwnFloor = false;
    s32 mBackWaits = 0;
    // (AO, from a shadow on its own floor: the Slig has been seen facing him, so its next turn away is the chant's moment)
    bool mSawItFace = false;
    bool mAllOfFloor = false;
    s32 mAllShots = 0;
    TaskStep LeverStep(Bot& bot, const SligAt& me);
    Prim TurnOrShoot(const World& world, const SligAt& me, bool left);
    static Prim TurnPress(const SligAt& me, bool left);
    static Prim TapShot(const SligAt& me);
    Prim Fire(const World& world, const SligAt& me);
    static bool KennelOnSide(const World& world, const SligAt& me, s32 side);
    // (AO: the frames fire has been held in this burst, Fire)
    s32 mFireFrames = 0;
    // (AO, saving them: the frame to which the Mudokons in the line of the shot are down after "look out", LeverStep)
    s32 mDuckUntil = 0;
    // (AO, saving them: frames walked on past a Mudokon stood in the line of the shot, AoStandPastMud)
    s32 mWalkPastFrames = 0;
    // (AO, saving them: the frame from which all the Mudokons in the line of the shot have been down, -1 while one is not; fired
    // only kClearFrames on (a crouched one's scrub dips as low for a frame or two))
    s32 mClearSince = -1;
    static constexpr s32 kClearFrames = 4;
    // (AO, saving them: the frame of the last "look out", and how long the fire key may be held once they are all down: a
    // Mudokon's duck may end some 20 frames after it began (its timer is set as it hears it, the duck waits for its scrub to
    // play out), and a shot already in the Slig's shoot animation goes off some 10 frames after the key is let go. The Stock
    // Yards' path 2: #8011 down from 28 frames after it to 47, fired at from 38 to 48, its shot as it came up. One shot is a Slig.)
    s32 mLookOutAt = -100000;
    static constexpr s32 kDuckBurst = 8;
    // (AO: the Slig the look-outs are for, and where its target was last frame, for where it will be when the shot goes off)
    u32 mLookOutSlig = 0;
    s32 mShotTargetX = 0;
    s32 mShotTargetFrame = -1;
    static bool KennelGoing(const World& world, const SligAt& me, s32* kennelX, s32 side = 0);
    u32 mLever = 0;
    u32 mLever2 = 0;
    u32 mShootSlig = 0;
    std::vector<u32> mShootNext;
    // AO: the lift stop the Slig first rode a lift away from, on Abe's level (a node, -1: none), and whether it is riding
    // it back there for him before it is burst
    s32 mLiftBack = -1;
    bool mLiftReturning = false;
    u32 mTaking = 0;
    bool mComesTo = false;
    // (the last Slog on its level it shot at: where, and when it was seen)
    s32 mSlogLastX = 0;
    // (the x of the stand it told of, for the log)
    s32 mFixedTold = -1;
    s32 mSlogLastFrame = -1;
    s32 mLeverFrames = 0;
    bool mLeverStepWait = false;
    // (AO: the hold facing a kennel with none of its Slogs about: AO's SlogSpawner lets one out only while fewer Slogs than
    // its at-a-time are in the game, the ones asleep elsewhere counted too)
    s32 mKennelIdle = 0;
    s32 mLiftHold = 0;
    s32 mLiftTargetY = 0;
    s32 mLiftHoldFrames = 0;
    s32 mLeverShotAt = 0;
    // (AE: the frames waited, chant let go of, for the Slig being taken over to come back onto his screen)
    s32 mBackWait = 0;
    // (AE: the beat of the Slig to shoot from behind, as seen so far)
    s32 mBeatSeenMin = 0;
    s32 mBeatSeenMax = 0;
    std::vector<s32> mRaidLines;
    s32 mRaidLine = -1;
    std::string mRaidWhy;
    bool mRaidLooksOnto = false;
    std::set<s32> mRaidCams;
    s32 mRaidHome = -1;
    s32 mTargetSeen = 0;
    s32 mTargetLo = 0;
    s32 mTargetHi = 0;
    s32 mAmbushX = -1;
    // (AE, saving them: the raid's Slig has shot: no looking onto further screens after that)
    bool mRaidShot = false;
    // (frames waited on that floor for a Slig hit to go down)
    s32 mHitWait = 0;
    s32 mFloorFrames = 0;
    s32 mPullTries = 0;
    s32 mPullWait = 0;
    bool mTapped = false;
    // Where the Slig to shoot from behind was a step ago, for where it will be when the shot lands
    s32 mLastTargetX = 0;
    bool mHasLastTarget = false;
    // "Look out" said to a Mudokon in the line of fire, and the frames to wait for it to duck
    s32 mLookOuts = 0;
    s32 mLookOutWait = 0;
    u32 ShootLevel(const World& world, const SligAt& me, s32 targetX, s32 frames);
    // (AO, saving them) frames held with a Mudokon in the line of fire
    s32 mAoMudHolds = 0;
    bool mGaveUp = false;
    bool mAmbush = false;
    // The flying mine the Slig is walked into (0: none), and the frames it has been walked for
    u32 mMine = 0;
    s32 mMineFrames = 0;
    // AE: the mine + 1 on a floor it is walked onto (WalkOnto), and the frames it has been walked for
    u32 mOnto = 0;
    s32 mOntoFrames = 0;
    bool mBehind = false;
    // The power to go unseen kept for the last cell before the Slig's beat: 0 not looked at, 1 to the last cell
    // off its level, 2 waiting there for its back, 3 to that cell, 4 chanting, 5 done with
    s32 mPerch = 0;
    s32 mPerchNode = -1;
    s32 mFootNode = -1;
    s32 mPerchFrames = 0;
    s32 mPerchWaits = 0;
    s32 mPerchStand = 0;
    Bot* mHeld = nullptr;
    // A sortie, when the Slig can't be taken over (a security orb) but leaves the thing's screen on its beat: to
    // a place out of its sight right by the thing (a ledge over its floor, a shadow), out to the thing once the
    // Slig has walked off the screen, and back there. 0 not looked at, 1 to that place, 2 waiting there, 3 out
    // to the thing, 4 back, 5 done
    TaskStep Sortie(Bot& bot, const std::string& lastFailed, s32 x, s32 y, bool half);
    s32 mSortie = 0;
    s32 mSortieNode = -1;
    // The frame a Slig that stays on the screen last faced where he waits (-1: not seen to yet)
    s32 mSortieFaced = -1;
    s32 mSortieWaits = 0;

public:
    // An awake Slig of the floor at (x, y) as it is to someone on that screen (AE): 0 nothing to him (asleep,
    // taken over, another floor), 1 on the screen, 2 off it but coming or standing, 3 off it and walking away:
    // it neither sees nor hears what is on the screen until it is back
    static s32 SligAbout(const NavGraph& nav, const SligAt& slig, s32 x, s32 y, bool half);
    // The place for a sortie to the thing at node `use`: the nearest cell by it (three moves at most) that a
    // Slig on that floor doesn't see, on that screen. -1: none.
    static s32 Haven(const NavGraph& nav, const NavGraph::EdgeCost& cost, s32 use);
};

// AE, saving Mudokons: Sligs drawn to a door and taken over from its far end (Domain::DoorDraw). From the door's near end
// (he is there): through it onto their floor, at a run to the last cell of it on the door's screen towards them, there till
// one has seen him, at a run back and through the door again; and the first of them that comes after him onto the door's
// screen taken over from there (ClearSligTask's ambush): it shoots the other and bursts. Again, up to three times, while
// one of them is about. Measured in the Mines' path 2 (Secret 4): through the door at 3312,2020, out to 3366,1920, the Slig
// of 3498 said "Freeze" 14 frames after he stood there and came after him; back in the doorway at 3312,2020 he chanted,
// it was his at 3244,1920, walked right it shot the other at 3439, and burst. Nothing shot him.
class DoorDrawTask final : public Task
{
public:
    DoorDrawTask(std::string name, s32 edge, std::vector<u32> sligs)
        : mName(std::move(name))
        , mEdge(edge)
        , mSligs(std::move(sligs))
    {
    }
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    std::string mName;
    s32 mEdge;
    std::vector<u32> mSligs;
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mSeenFor = 0;
    s32 mRounds = 0;
    std::unique_ptr<ClearSligTask> mTake;
};

// A floor of Scrabs cleared with one of them: taken over from a ledge, it kills the other Scrabs (a howl gives it
// the power to spin, and what its box is on while it spins dies), stamps on the Fleeches, and is walked over the
// foot switch that shuts a gate behind it before it is let go
class ScrabRampageTask final : public Task
{
public:
    ScrabRampageTask(u32 scrab, s32 spot)
        : mScrab(scrab)
        , mSpot(spot)
    {
    }
    std::string Name() const override
    {
        return "Clear the floor with Scrab #" + std::to_string(mScrab);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mScrab;
    s32 mSpot;
    // 0 to the ledge, 1 chant, 2 hunt, 3 to the trap, 4 let go
    s32 mPhase = 0;
    s32 mFrames = 0;
    // The entity of the Scrab he is in
    u32 mSelf = 0;
    bool mCharged = false;
    s32 mAttacks = 0;
    // Fleeches that got away up a ledge, and runs made at one
    std::vector<u32> mLeft;
    s32 mFleechRuns = 0;
    // 0 not asked for, 1 asked, 2 howling
    s32 mHowl = 0;
    s32 mHowlWait = 0;
    s32 mStamps = 0;
    s32 mTrapX = 0;
    s32 mTrapSwitch = 0;
    // (save_all) It got shut in the trap with the floor not clear: let go, then failed
    bool mShutIn = false;
    std::unique_ptr<GoToTask> mGo;
};

// A Scrab taken over from a ledge and used on a Fleech: the gate between them opened by the lever at hand, the
// Scrab walked to the Fleech and made to stamp on it, walked home again and let go, the gate shut
class ScrabKillTask final : public Task
{
public:
    ScrabKillTask(u32 fleech, u32 scrab, u32 lever)
        : mFleech(fleech)
        , mScrab(scrab)
        , mLever(lever)
    {
    }
    std::string Name() const override
    {
        return "Scrab #" + std::to_string(mScrab) + " kills Fleech #" + std::to_string(mFleech);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mFleech;
    u32 mScrab;
    u32 mLever;
    // 0 open the gate, 1 chant, 2 to the Fleech, 3 stamp, 4 home, 5 let go, 6 shut the gate
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mStamps = 0;
    std::unique_ptr<Task> mUse;
};

// A Scrab taken over from a place on its screen and walked to the Fleeches on the floor of its floor, each stamped
// on. It is left where a gate can be shut on it with the least in its way: at home, or where the Fleeches were
// if that stretch has fewer ways on and off it.
class ScrabHuntTask final : public Task
{
public:
    ScrabHuntTask(u32 scrab, s32 spot)
        : mScrab(scrab)
        , mSpot(spot)
    {
    }
    // (the Fleeches led to it: the ones that are by it when it is taken over, not the ones the map puts there)
    ScrabHuntTask(u32 scrab, s32 spot, std::vector<u32> led)
        : mScrab(scrab)
        , mSpot(spot)
        , mLed(true)
        , mGroup(std::move(led))
    {
    }
    ~ScrabHuntTask() override;
    std::string Name() const override
    {
        return "Scrab #" + std::to_string(mScrab) + " hunts the Fleeches of its floor";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

    // The Fleeches led to it left its floor before it got to one: they can be led to it again
    bool Fled() const
    {
        return mFled;
    }
    enum class Led : u8
    {
        eNear,
        eOffFloor,
        eNone
    };
    // Led Fleeches and none to go for: are there awake ones of its size off its floor (gone up a hoist)?
    static Led LedLeft(const World& world, s32 scrabX, s32 floorY, bool half, bool anyToGoFor);

private:
    u32 mScrab;
    s32 mSpot;
    // Why it ends failed once the Scrab is let go (empty: it does not)
    std::string mFailWhy;
    s32 mOutWaits = 0;
    bool mFled = false;
    // 0 to the spot, 1 chant, 2 hunt, 3 to where it is left, 4 let go
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mStamps = 0;
    s32 mWaits = 0;
    s32 mLine = -1;
    s32 mFloorY = 0;
    s32 mHomeX = 0;
    s32 mLeaveX = 0;
    bool mParked = false;
    // (the ride off the screen and back is the one before a call)
    bool mCallNext = false;
    // (where they are left; 11 telling them to follow first)
    s32 mRidePark = -1;
    bool mCharged = false;
    s32 mHowl = 0;
    s32 mHowlWait = 0;
    s32 mAttacks = 0;
    bool mWrong = false;
    bool mSet = false;
    bool mLed = false;
    s32 mNone = 0;
    std::vector<u32> mGroup;
    std::unique_ptr<GoToTask> mGo;
};

// A ring only a Paramite gets to (it hangs over a floor Abe has no way onto, or one he would not come back from):
// a Paramite of that floor is taken over from a place on its screen that is not on its level, walked under the
// ring, made to jump at it (up: it hangs on and the ring's switch is set as it lets go), and let go. It lives.
// (the walkthrough's way through the Mudomo vaults: "possess the Paramite below you and have him pull the ring,
// then release him")
class ParamitePullTask final : public Task
{
public:
    ParamitePullTask(u32 ring, u32 paramite, s32 spot)
        : mRing(ring)
        , mParamite(paramite)
        , mSpot(spot)
    {
    }
    std::string Name() const override
    {
        return "Paramite #" + std::to_string(mParamite) + " pulls ring #" + std::to_string(mRing);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mRing;
    u32 mParamite;
    s32 mSpot;
    // 0 to the spot, 1 chant, 2 under the ring, 3 pull, 4 let go, 5 himself again
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mPulls = 0;
    s32 mWas = -1;
    // (AE, saving them: the frames waited for rocks to come down, ParamiteRockCover)
    s32 mRockWait = 0;
    s32 mRockCover = -1000000;
    std::unique_ptr<GoToTask> mGo;
};

// A Brew drunk at the machine, to have the fart it gives somewhere else
class DrinkTask final : public Task
{
public:
    explicit DrinkTask(u32 brew)
        : mBrew(brew)
    {
    }
    ~DrinkTask() override;
    std::string Name() const override
    {
        return "Drink at #" + std::to_string(mBrew);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mBrew;
    s32 mDrinks = 0;
    s32 mOutWaits = 0;
    std::unique_ptr<GoToTask> mGo;
};

// A Brew drunk at the machine, the fart it gives taken over and flown to a mine or a Slig (FartFlight), and set
// off there
class FartBombTask final : public Task
{
public:
    // The second failed walk to the perch ends the task
    static bool FailedWalkEnds(s32 fails)
    {
        return fails >= 2;
    }
    // brew 0: with the Brew he has in him, from the cell "from"
    // brew kFlyFrom: flown from the cell from with the Brew he has (Domain's fart from anywhere at a Slig)
    static constexpr u32 kFlyFrom = 0xFFFFFFFFu;
    FartBombTask(u32 target, u32 brew, s32 from = -1)
        : mTarget(target)
        , mBrew(brew)
        , mFrom(from)
    {
    }
    ~FartBombTask() override;
    std::string Name() const override
    {
        return "Fly a fart to #" + std::to_string(mTarget);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mBeamWaits = 0;
    u32 mTarget;
    u32 mBrew;
    s32 mFrom;
    // Where the fart waits for a flying Slig: the end of its track nearest to where it was made
    s32 mParkX = 0;
    s32 mParkY = 0;
    bool mParked = false;
    // (the ride off the screen and back is the one before a call)
    bool mCallNext = false;
    // (where they are left; 11 telling them to follow first)
    s32 mRidePark = -1;
    // Parked between two flying Sligs' tracks, to get both
    bool mBoth = false;
    s32 mSinceBlast = 0;
    // 0 to the machine and drink, 1 fart, 2 chant, 3 fly, 4 chant it off, 5 wait for Abe
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mFarts = 0;
    s32 mDrinks = 0;
    s32 mAfter = 0;
    std::vector<std::pair<s32, s32>> mWay;
    std::size_t mCorner = 0;
    s32 mFlownLog = 0;
    s32 mCornerBest = 100000;
    s32 mCornerStall = 0;
    // (frames until the way to what it is for may be found again from where the fart is)
    s32 mRerouted = 0;
    s32 mLift = 0;
    s32 mSligWaits = 0;
    bool mPerched = false;
    // (the walks to the perch that failed)
    s32 mPerchFails = 0;
    bool mClimbed = false;
    std::unique_ptr<GoToTask> mUp;
    bool mShort = false;
    std::unique_ptr<GoToTask> mGo;
};

// A Slig dropped through a trap door: at the door's lever until the Slig is on the door, then the lever.
// The Slogs of the floor under a pull ring, dropped through the trap doors it opens: from a floor over them, away
// from the ring, until they have come out after him and are shut away from it (a slam door between); then at the
// ring, pulled as one of them runs back over a trap door. (Zulag 5: "Get the Sloggies to chase you past the right
// barrier. When they're caught behind it, run to the ring, then pull it when the Sloggies are running towards you
// to drop them through the trapdoor.")
class SlogRingTask final : public Task
{
public:
    SlogRingTask(u32 ring, s32 at, bool byBone = false)
        : mRing(ring)
        , mAt(at)
        , mByBone(byBone)
    {
    }
    ~SlogRingTask() override;
    // Whether the Slog at slogX is penned in behind the barrier f (a door of a switch): on the floor of Abe's cell (underX,underY),
    // between them, the floor shut (not open under it), and the door not turning over (cycles) for `since` frames, 600 or more
    static bool PennedBehind(const NavInput& in, const World& world, const NavFeature& f, s32 slogX, s32 underX, s32 underY, bool underHalf, bool cycles, s32 since);
    std::string Name() const override
    {
        return "Drop the Slogs under PullRing#" + std::to_string(mRing);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mRing;
    s32 mAt;
    // With a bone tossed over the far trap door (the far Slog's), not by shutting them away
    bool mByBone;
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mGone = 0;
    s32 mAfter = 0;
    s32 mPulls = 0;
    // The frames from setting off for the ring until its trap doors are open: a jump up to it and the pull down
    s32 mDelay = 24;
    s32 mLastFrame = 0;
    std::vector<s32> mLastX;
    s32 mGoal = -1;
    s32 mOver = -1;
    std::set<u32> mSeenIds;
    bool mSeenAny = false;
    bool mBoneInHand = false;
    s32 mBoneTries = 0;
    // The side of the slam door that shuts them away that faces the ring
    s32 mDoorX = 0;
    std::unique_ptr<GoToTask> mGo;
    // The cell mGo goes to, where that changes (the cell a bone is tossed from)
    s32 mGoTo = -1;
    // Tossed (mPhase 4): which way, and when
    bool mTossRight = false;
    s32 mTossFrame = 0;
    // The frame the nearest Slog was first seen eating, as it is now (0: it is not)
    s32 mEatFrom = 0;
    // The quickest pace a Slog has been seen to run at in this, tenths of a pixel a frame
    s32 mTopPace10 = 0;
    std::unique_ptr<Task> mUse;
};

// AE, saving them: a blind Mudokon penned in with a Slog on a floor cut by four slam doors (Domain::FindSlogPen; FeeCo's
// Secret 21). The Slog follows Abe along the floor above, and goes for a Mudokon that is listening to him; one that has
// lost him (he has gone to another screen) it leaves alone, and that one still makes for an open portal in its reach.
// The foot switches flip the doors under whoever steps on them, the Slog too. Worked out by hand (build-bot/fee/s21):
//  1. the Slog under the cell he calls from, between the second and third doors; the second shut behind it, the third
//     and fourth shut; the Slig of the portal's screen taken over and burst (he chants for the portal there)
//  2. called from there, the Mudokon walks to the second door (its steps open the far two)
//  3. from the far cell (the last door's lever): the Slog follows, through to the last stretch, and its own steps open
//     the second door; the last door shut on it
//  4. called again, the Mudokon walks on past the second door to under him, near enough to the portal
//  5. from the far cell, the last door open, the chant: the Mudokon, no longer listening, goes through by itself.
// AE, saving them, the Brewery: the blind Mudokons gathered at a cell, led together down over the floors of Slogs under it
// to their portal (Domain's BlindSlogEscorts). A floor at a time: on the ledge (or lift) over it with them, a bone thrown to
// the far end of the Slogs' pen, "all o' ya" and "follow me", more bones while they walk, "wait" on the lift out, down to
// the ring and its slam door shut on the Slogs, and down the lift with them. Between the floors and after the last, led
// as one is (RescueTask, all of them hearing). Zulag 7: "Slog floors: blind ones to the right edge of the lift, Abe on the
// left edge, All o' ya + Follow me, throw a bone down, drop, swivel, throw another bone right, they walk to the left lift,
// pull the ring as the Slog goes for the 2nd bone (slam door traps it)".
class BlindEscortTask final : public Task
{
public:
    BlindEscortTask(u32 portal, s32 stage, std::vector<u32> muds)
        : mPortal(portal)
        , mStage(stage)
        , mMuds(std::move(muds))
    {
    }
    ~BlindEscortTask() override;
    // The drop to the Slogs' floor refused for the moment (a Slog by where he lands): waited for and asked again, 30 frames
    // a time, 40 times (1200 frames), before the lead is given up with the Mudokons following
    static bool DropIsRetried(s32 retries)
    {
        return retries < 40;
    }
    std::string Name() const override
    {
        return "Lead " + std::to_string(mMuds.size()) + " blind Mudokons over the Slogs' floors to BirdPortal#" + std::to_string(mPortal);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Blind Mudokons over the Slogs' floor: deaf is set when one of them has not been spoken to (not listening, state/100 != 4),
    // ready stays true while all of them listen, stand still and face dir (< 0: left)
    static void ListenFacing(const std::vector<const Entity*>& muds, s32 dir, bool& deaf, bool& ready);

private:
    // The next floor of Slogs on their way: the fall onto it, where the first of them is to stop on it (the far cell of the
    // lift out, else where they leave it), the edge they leave it by, its slam door, the ring that shuts it, its Slog's pen
    struct Crossing final
    {
        s32 mFall = -1;
        s32 mFloorY = 0;
        s32 mDir = 0;
        s32 mStop = -1;
        s32 mExit = -1;
        s32 mDoorX = 0;
        s32 mDoorSwitch = 0;
        bool mDoorStartClosed = false;
        u32 mRing = 0;
        u32 mSlog = 0;
        s32 mPenX1 = 0;
        s32 mPenX2 = 0;
        // The lift out is not at the floor: they stop short of its shaft, and are led onto it after (RescueTask)
        bool mLeadOff = false;
        // The floors of Slogs from this one on
        s32 mFloors = 0;
    };
    // False with why empty: no floor of Slogs left on the way
    bool FindCrossing(Bot& bot, const Entity& lead, Crossing& c, std::string& why) const;
    // A bone onto the far end of the pen from where he stands (false: none to be thrown, step set)
    bool Feed(Bot& bot, TaskStep& step);
    u32 mPortal;
    s32 mStage;
    std::vector<u32> mMuds;
    s32 mPhase = 0;
    Crossing mCross;
    std::unique_ptr<RescueTask> mLead;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<FeedSlogsTask> mFeed;
    std::unique_ptr<RecruitTask> mRecruit;
    std::unique_ptr<UseTask> mUse;
    std::unique_ptr<GetRocksTask> mRocks;
    s32 mKilledAtStart = -1;
    s32 mWaits = 0;
    s32 mBones = 0;
    s32 mStill = 0;
    s32 mLastX = 0;
    bool mWaitSaid = false;
    s32 mCrossings = 0;
    s32 mLegs = 0;
    s32 mLiftUps = 0;
    s32 mFloorsLeft = 0;
    s32 mTopUps = 0;
    u32 mSack = 0;
    // (Zulag 7, three or more: all o' yas said and frames waited for all of them to listen, facing their way, case 6)
    s32 mFaceHellos = 0;
    bool mBoneFirst = false;
    s32 mFaceWaits = 0;
    // (Zulag 7: frames waited on the ledge for the pen's Slog to be at its bone before the drop, case 18)
    s32 mDropWaits = 0;
    // (AE, saving them: the drop onto the Slogs' floor refused for the moment, waited for and asked again, case 15)
    s32 mDropRetries = 0;
    s32 mDropRetryWait = 0;
    bool mDropReThrown = false;
    // (told to follow: no save is taken from here to the task's end)
    bool mFollowing = false;
};

// AE, saving them, the Brewery's path 9 (Zulag 11): a sick pair on a floor beside the lift, cured and told to follow, ridden
// down the lift with him to the cell mStage, told to wait there, and he rides back up to the lift's top cell mTop for the
// next ring (Domain's SickGathers)
class SickGatherTask final : public Task
{
public:
    SickGatherTask(std::vector<u32> muds, s32 stage, s32 top)
        : mMuds(std::move(muds))
        , mStage(stage)
        , mTop(top)
    {
    }
    ~SickGatherTask() override;
    std::string Name() const override
    {
        std::string names;
        for (const u32 id : mMuds)
        {
            names += " #" + std::to_string(id);
        }
        return "Bring the sick Mudokons" + names + " down the lift";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    std::vector<u32> mMuds;
    s32 mStage;
    s32 mTop;
    // 0 cure them and tell them to follow, 1 lead them down, 2 wait said, 3 back up alone
    s32 mPhase = 0;
    std::unique_ptr<RecruitTask> mRecruit;
    std::unique_ptr<GoToTask> mGo;
    s32 mTries = 0;
    s32 mTalk = 0;
    s32 mTalkAt = 0;
};

// AE, saving them, the Brewery's path 5 (Zulag 6): the Mudokons told to follow ("all o' ya"), led up the lift to the cell mStage
// on the trap doors of switch mSwitch, and told to wait there for the lever under them (Domain's TrapGathers)
class TrapGatherTask final : public Task
{
public:
    TrapGatherTask(std::vector<u32> muds, s32 stage, s32 sw)
        : mMuds(std::move(muds))
        , mStage(stage)
        , mSwitch(sw)
    {
    }
    ~TrapGatherTask() override;
    std::string Name() const override
    {
        return "Lead " + std::to_string(mMuds.size()) + " Mudokons onto the trap doors of switch " + std::to_string(mSwitch);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    std::vector<u32> mMuds;
    s32 mStage;
    s32 mSwitch;
    // 0 tell them to follow, 1 lead them there, 2 wait said
    s32 mPhase = 0;
    std::unique_ptr<RecruitTask> mRecruit;
    std::unique_ptr<GoToTask> mGo;
    std::map<u32, s32> mAsked;
    s32 mTries = 0;
    s32 mTalk = 0;
    s32 mTalkAt = 0;
    s32 mSettle = 0;
};

// AO, saving them: Mudokon mMud told to follow, led to the cell mStage out of the reach of a blast planned by it, and told
// to wait (Domain's BlastAsides, Key::Aside)
class MudAsideTask final : public Task
{
public:
    MudAsideTask(u32 mud, s32 stage)
        : mMud(mud)
        , mStage(stage)
    {
    }
    ~MudAsideTask() override;
    std::string Name() const override
    {
        return "Lead Mudokon#" + std::to_string(mMud) + " out of a blast";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mMud;
    s32 mStage;
    // 0 tell it to follow, 1 lead it there, 2 wait said
    s32 mPhase = 0;
    std::unique_ptr<RecruitTask> mRecruit;
    std::unique_ptr<GoToTask> mGo;
    s32 mAsked = 0;
    s32 mTalked = 0;
    s32 mTalkAt = 0;
    s32 mSettle = 0;
};

// AE, saving them, FeeCo's path 5 (the Main Lobby, last time): the blind Mudokons mMuds on the ledge at 620 called down off it,
// one at a time,
// over the lift of 1975..2051 (brought down to 720 first) to the floor of 1912..1962,720: hello and follow me from the cell
// mCall on that lift, facing it, then to the cell mStage, and wait (Domain's FeecoBlindLedge). One left standing on the lift
// is called on to the floor the same way from the cell left of it.
class BlindLedgeTask final : public Task
{
public:
    BlindLedgeTask(std::vector<u32> muds, s32 stage, s32 call)
        : mMuds(std::move(muds))
        , mStage(stage)
        , mCall(call)
    {
    }
    ~BlindLedgeTask() override;
    std::string Name() const override
    {
        return "Call " + std::to_string(mMuds.size()) + " blind Mudokons down off the ledge";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Where a blind one at x,y is: 0 on the ledge at 620, 1 on the lift of 1975..2051 down at 720, 2 on the floor of
    // 1887..1962,720 (where it is wanted), -1 elsewhere
    static s32 Where(s32 x, s32 y);

private:
    std::vector<u32> mMuds;
    // The one being called now (0: none yet)
    u32 mMud = 0;
    s32 mStage;
    s32 mCall;
    // 0 to the cell to call from, 1 calling (hello, follow me), 2 to mStage, 3 waiting for it to come, 4 wait said
    s32 mPhase = 0;
    std::unique_ptr<GoToTask> mGo;
    s32 mTalk = 0;
    s32 mTalkAt = 0;
    s32 mWaited = 0;
    s32 mStill = 0;
    s32 mLastX = 0;
    s32 mTries = 0;
    s32 mFrames = 0;
    // (frames the Mudokon led has been seen in the air off the ledge)
    s32 mInAir = 0;
    // (all of them on the ledge at once, with All o' ya: one called down after another stopped on the lift at 2037,720 and
    // would not come on, lo/g3s1. All of them came, lo/ex5)
    bool mAll = false;
};

// AE, saving them, the Brewery's path 5 (Zulag 6): lever mLever, whose electric wall at x mWallX only flashes on, pulled over and
// over, each pull timed to Slig mSlig's walk through the wall, until the Slig is dead: "Pull the lever repeatedly until you hear
// the Slig above get zapped" (Domain's zap waits)
class ZapPulseTask final : public Task
{
public:
    ZapPulseTask(u32 lever, u32 slig, s32 wallX)
        : mLever(lever)
        , mSlig(slig)
        , mWallX(wallX)
    {
    }
    ~ZapPulseTask() override;
    std::string Name() const override
    {
        return "Pulse Lever#" + std::to_string(mLever) + " to zap Slig#" + std::to_string(mSlig);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Whether a pull started now has the wall on while the Slig at x, facing left or not and walking or not, is in it
    // (the frames from the press to the wall on: lead)
    static bool PullNow(s32 sligX, bool facingLeft, bool walking, s32 wallX, s32 lead);

private:
    u32 mLever;
    u32 mSlig;
    s32 mWallX;
    std::unique_ptr<GoToTask> mGo;
    // (the hand stone by the lever looked into first: its pictures put the wall's screen up, which makes the wall, and it
    // stays once he is back. Off its screen since he came, there is none: Path::Loader makes what is on the screen shown)
    bool mLooked = false;
    // (0 to it, 1 up pressed, then taps through its pictures, one every 40 frames or so, until he is back)
    s32 mLookStep = 0;
    s32 mLookTaps = 0;
    bool mLookTapNext = false;
    // 0 to the lever, 1 at it for the moment, 2 watching what a pull did
    s32 mPhase = 0;
    s32 mPulls = 0;
    s32 mFrames = 0;
    s32 mWatch = 0;
    s32 mTries = 0;
    // (the frames from the press to the wall on that the pulls are timed with, as measured once one is seen; the frame and
    // the Slig's x of the last press; the frame the wall was seen on after it)
    s32 mLead = 3;
    s32 mPressAt = -1;
    s32 mPressX = 0;
    s32 mOnAt = -1;
};

// AE, saving them, the Brewery's path 9 (Zulag 11): the Mudokons gathered at the bottom of the lift each told to follow (the
// sick ones cured first), then Mudokon mLead rescued with them all following (Domain's SickGathers)
class SickGroupTask final : public Task
{
public:
    SickGroupTask(std::vector<u32> muds, u32 lead, u32 portal)
        : mMuds(std::move(muds))
        , mLead(lead)
        , mPortal(portal)
    {
    }
    ~SickGroupTask() override;
    std::string Name() const override
    {
        return "Lead " + std::to_string(mMuds.size()) + " Mudokons with Mudokon#" + std::to_string(mLead) + " to BirdPortal#" + std::to_string(mPortal);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    std::vector<u32> mMuds;
    u32 mLead;
    u32 mPortal;
    std::unique_ptr<RecruitTask> mRecruit;
    std::unique_ptr<RescueTask> mRescue;
    std::map<u32, s32> mAsked;
    // (on the way, before the floor of the Sligs in the background: the ones that stopped following told again, so many times)
    s32 mRetold = 0;
};

class SlogPenTask final : public Task
{
public:
    SlogPenTask(u32 mud, u32 portal)
        : mMud(mud)
        , mPortal(portal)
    {
    }
    ~SlogPenTask() override;
    std::string Name() const override
    {
        return "Lead Mudokon#" + std::to_string(mMud) + " past the Slog of its pen";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    // Go to the cell (true: on the way, step set)
    bool GoTo(Bot& bot, s32 node, const std::string& lastFailed, TaskStep& step);
    // Set door i shut or open by its lever (true: under way, step set)
    bool SetDoor(Bot& bot, s32 i, bool shut, const std::string& lastFailed, TaskStep& step);
    // Take over the Slig of the portal's screen and burst it, from where he stands (true: under way, step set)
    bool BurstSlig(Bot& bot, TaskStep& step);
    // Hello and Follow me from where he stands, once the Sligs of the background aren't facing him
    TaskStep Call(Bot& bot);
    u32 mMud;
    u32 mPortal;
    bool mFound = false;
    Domain::SlogPen mPen;
    s32 mFrames = 0;
    s32 mMudX = 0;
    s32 mSlogX = 0;
    // The frames the Mudokon has stood where it is
    s32 mMudStill = 0;
    s32 mLastMudX = 0;
    // Waits for the Slog to come where it is wanted, for a Slig to turn, after a call
    s32 mWaits = 0;
    s32 mSaveWaits = 0;
    bool mLeverGo = false;
    s32 mZWaits = 0;
    s32 mCalls = 0;
    s32 mCallWait = 0;
    s32 mChants = 0;
    s32 mPossessChants = 0;
    s32 mPossessedFor = 0;
    s32 mGoes = 0;
    s32 mUses = 0;
    s32 mGoTo = -1;
    s32 mPhaseLogged = -1;
    // The Slig of the portal's screen seen gone, from the far cell
    bool mSligDone = false;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
};

class SligDropTask final : public Task
{
public:
    SligDropTask(u32 lever, u32 slig, s32 door)
        : mLever(lever)
        , mSlig(slig)
        , mDoor(door)
    {
    }
    ~SligDropTask() override;
    std::string Name() const override
    {
        return "Drop Slig #" + std::to_string(mSlig) + " through the trap door";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // (AO, saving them) the lever is timed by the task's own Slig: another one of the door's floor is not it (0: one the
    // map does not know, as before)
    static bool Tracks(u32 seenId, u32 own, bool aoSaves)
    {
        return !aoSaves || seenId == 0 || seenId == own;
    }

private:
    u32 mLever;
    u32 mSlig;
    s32 mDoor;
    // (AO, saving them) the times its Slig turned at the door's end of its beat without having been on it, its facing, and
    // whether it was on it
    s32 mShortTurns = 0;
    s32 mFacing = -1;
    bool mBeenOn = false;
    s32 mFrames = 0;
    s32 mPulls = 0;
    s32 mAfter = 0;
    // Where the Slig was a frame ago, the frames a pull takes to open the door (measured on the first, 16 until
    // then), and the frame and the switch's value as the pull under way was begun
    s32 mLastX = 0;
    s32 mLastFrame = 0;
    s32 mDelay = 16;
    s32 mPulledAt = 0;
    s32 mWas = 0;
    // (AO, saving them) words said to wake the Slig asleep, and the frames to the next
    s32 mWakeWords = 0;
    s32 mWakeWait = 0;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
};

// Sligs he can't take over, got rid of with a flying Slig: from a cell where he isn't seen he takes over the one
// its spawner makes, flies it (FlierFlight) to a place off each Slig's level and throws a grenade at it, then
// bursts it. A flying Slig that is shot is not the end: the spawner makes another as he stands there.
class FlierBombTask final : public Task
{
public:
    // lever: not for the Sligs, but to pull that lever with it
    // lock: nor for a lever, but to say that Slig lock's code back to it
    // orb: none of those, but to be burst by that security orb, which goes with it
    FlierBombTask(u32 spawner, s32 spot, u32 lever = 0, u32 lock = 0, u32 orb = 0)
        : mSpawner(spawner)
        , mSpot(spot)
        , mLever(lever)
        , mLock(lock)
        , mOrb(orb)
    {
    }
    ~FlierBombTask() override;
    // How long a spawner that went off with its flying Slig is waited for before its lever is asked of the plan again
    // (-1: not given up on). With a flying Slig about it is the other's to be waited for, when saving Mudokons.
    // The foe-fire rules (a grenade place and an ambush place out of the other flying Slig's fire) are for an errand to pull a
    // lever; one to burst a SecurityOrb or for Sligs keeps the plain pick.
    static bool FireRulesApply(bool lever, bool orb)
    {
        return lever && !orb;
    }
    // (and for an errand with a spawner's flying Slig, a lever's or not: a foe on its way is a permanent danger, got out of its fire
    // or at the cost of the flier, the lever bringing the next)
    static bool FireRulesApplyTo(bool lever, bool fromSpawner, bool orb)
    {
        return (lever || fromSpawner) && !orb;
    }
    static s32 SpawnerOffWait(bool saves, bool fliersAbout, bool othersOnly)
    {
        if (!fliersAbout)
        {
            return saves ? 400 : 90;
        }
        return othersOnly ? 400 : -1;
    }
    // A foe that has not moved more than 12 either way for 90 frames hangs there: it is not waited for to turn or to come
    static bool FoeHangs(s32 hungFrames)
    {
        return hungFrames >= 90;
    }
    // What is left of the time a Slig of the background keeps its back to the flier (facing one way), the least of two things: the
    // least time a run that way has been seen to last (`least`) less how long this one has (`elapsed`), only when it was seen from its
    // start (`whole`); and the time it takes to walk to where its last run that way ended, its beat's end (`hasEnd`, `endX`), at 4
    // pixels a frame, which is faster than it walks. With neither, -1. Zulag 11's Slig at 1602,1420: "back 317" from least 375, and it
    // turned at its beat's end at 1584 some 24 frames on, shooting the flier on its hop (f1060610): the walk to 1584 is 4 frames.
    static s32 BackLeft(bool whole, s32 least, s32 elapsed, bool hasEnd, s32 slX, s32 endX)
    {
        const s32 byTime = whole && least >= 0 ? least - elapsed : -1;
        // (a Slig of the background walks 232 px in 202 frames, measured: 5 frames for 6 px)
        const s32 byWalk = hasEnd ? std::abs(slX - endX) * 5 / 6 : -1;
        if (byTime < 0 || byWalk < 0)
        {
            return byTime < 0 ? byWalk : byTime;
        }
        return std::min(byTime, byWalk);
    }
    // A hop that lost a flying Slig before is begun only with more of the Sligs' time away to spare: 30 frames a loss
    static s32 HopMargin(s32 need, s32 lost)
    {
        return need + 30 * lost;
    }
    // Saving them, with hops cut as lost and so no way from crate to crate: it stays in cover and waits rather than leaving at
    // once to fly on in the open, where the Sligs of the background shot it 22..46 frames after: until the Sligs give it the margin
    // of a hop that lost one (marginOk), or 3000 frames (it was a fixed 228, the frames the full run f_m16 waited, whatever the
    // Sligs' phase)
    static bool LeavesCoverWithNoPlan(bool saves, bool hopsCut, s32 waited, bool marginOk = false)
    {
        return !saves || !hopsCut || marginOk || waited >= 3000;
    }
    // One frame in cover with no plan: whether it waits, counting the wait on in held (never back to 0 here), so that the wait is
    // waited once and not begun again each time it ends
    static bool NoPlanWaitStep(bool saves, bool hopsCut, s32& held, bool marginOk = false)
    {
        if (LeavesCoverWithNoPlan(saves, hopsCut, held, marginOk))
        {
            return false;
        }
        held++;
        return true;
    }
    // AE save_all, the Brewery's path 3: not for any of those, but for the Slogs of floor y within 200 of x, thrown at as
    // mines are (Domain::SlogTargets; Domain::Builder::Fliers' Slog throws)
    void SetSlogBurst(s32 x, s32 y)
    {
        mBurstX = x;
        mBurstY = y;
    }
    std::string Name() const override
    {
        if (mBurstX != 0)
        {
            return "Throw at the Slogs at " + std::to_string(mBurstX) + "," + std::to_string(mBurstY) + " with the flying Slig of #" + std::to_string(mSpawner);
        }
        return mOrb ? "Burst the flying Slig of #" + std::to_string(mSpawner) + " by SecurityOrb#" + std::to_string(mOrb) : mLock ? "Open SligLock#" + std::to_string(mLock) + " with the flying Slig of #" + std::to_string(mSpawner) : mLever ? "Pull #" + std::to_string(mLever) + " with the flying Slig of #" + std::to_string(mSpawner) : "Bomb the Sligs with the flying Slig of #" + std::to_string(mSpawner);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    // (SetSlogBurst: where)
    s32 mBurstX = 0;
    s32 mBurstY = 0;
    // (frames waited for a pen's Mudokon to drop once its lever is pulled)
    s32 mPenWait = 0;
    // (the shot the flier last got no nearer to, and how many times running: see FlierBombTask::Next)
    s32 mStallShot = -1;
    s32 mStallsAt = 0;
    s32 mAimWaits = 0;
    // (given up on: the flying Slig burst first, so that Abe is himself again, as long as that takes)
    s32 mGiveUpChants = 0;
    // The Sligs of the background seen from the flying Slig: since when each has faced it or had its back to it,
    // and the least time it has had its back to it, start to end
    struct ZWatch final
    {
        s32 mSince = -1;
        s32 mFace = 0;
        bool mWhole = false;
        s32 mLeast[2] = {-1, -1};
        // where it was as its last run each way ended: its beat's end that way
        bool mHasEnd[2] = {false, false};
        s32 mEndX[2] = {0, 0};
    };
    std::map<u32, ZWatch> mZWatch;
    s32 mZRetries = 0;
    bool mRetarget = false;
    FlownAt mBoxSeen;
    s32 mZClock = 0;
    // The crossing (FlierFlight::ZCross): the stop a leg in the open is flown to (from, to), 0 frames when none; the look over the edge of the
    // next screen (where it began, the frames it has lasted); what was said
    bool mCrossLeg = false;
    std::vector<std::pair<s32, s32>> mCrossCorners;
    s32 mCrossX = 0;
    s32 mCrossY = 0;
    s32 mCrossFromX = 0;
    s32 mCrossFromY = 0;
    s32 mCrossFrames = 0;
    // where the leg was 120 frames ago, and the cells it was found pressed against (shut for the next way)
    s32 mCrossMarkX = 0;
    s32 mCrossMarkY = 0;
    std::vector<NavLine> mCrossBlocks;
    bool mCrossLooking = false;
    s32 mCrossLookX = 0;
    s32 mCrossLookY = 0;
    s32 mCrossBackX = 0;
    s32 mCrossBackY = 0;
    s32 mCrossLookFrames = 0;
    s32 mCrossLookCam = 0;
    std::vector<s32> mCrossLooked;
    s32 mCrossSaid = 0;
    std::vector<std::pair<s32, s32>> mCrossRoute;
    s32 mCrossRouteX = -100000;
    s32 mCrossRouteY = -100000;
    s32 mCrossRouteGoal = 0;
    // The other flying Slig's round, for the leg to a lever: its poses from the frame mFoeAt
    std::vector<FlierFlight::FoePose> mFoePoses;
    s32 mFoeAt = -100000;
    s32 mFoeLap = 0;
    s32 mAimShift = 0;
    // A Slig on a level the way goes through was seen to face this way (its back since is all ahead), and the
    // frames waited for one that only showed its back
    bool mSawFace = false;
    s32 mBackWait = 0;
    u32 mSpawner;
    s32 mSpot;
    u32 mLever;
    u32 mLock;
    u32 mOrb;
    // (the orb taken on once the lever, lock or Sligs were done, not planned as a step of its own)
    bool mOrbAfter = false;
    // For a lock: what was last said of another flying Slig on its screen (0 nothing, 1 behind it, 2 keeping
    // back, 3 thrown), and the grenades thrown at such
    s32 mFoeSaid = 0;
    // (AE, saving them: the chant protector orb it is flown to before it is burst, and the frames of that)
    // Another flying Slig on the next screen on the way, waited for from this one with a grenade: 0 none / 1 at the
    // place or on the way to it / 2 thrown at least once; the place; the frames of it; which track (the first
    // corner of its box) and the tracks done with
    s32 mAmbush = 0;
    s32 mAmbushX = 0;
    s32 mAmbushY = 0;
    s32 mAmbushFrames = 0;
    // (AE, saving them, the Barracks' path 14, Secret 20: the moving bombs its lever lets go, bombed where they wait first: frames
    // at it, grenades thrown, frames since the last, and the one the last was thrown at)
    s32 mInterceptFrames = 0;
    s32 mPhase75 = 0;
    s32 mParkKill = 0;
    s32 mParkTarget = 0;
    s32 mParkKillFrames = 0;
    s32 mParkFacing = 0;
    // (and where grenades were thrown from that missed the bomb parked now, and how many were: thrown again from a place that clears)
    std::vector<std::array<s32, 2>> mParkMissed;
    s32 mParkTries = 0;
    s32 mParkThrowX = 0;
    s32 mParkThrowY = 0;
    s32 mPhase75Frames = 0;
    s32 mBomb75X = 0;
    s32 mBomb75Y = 0;
    s32 mBomb75NextX = 0;
    s32 mBomb75NextY = 0;
    s32 mInterceptLeg = 0;
    bool mInterceptThrown = false;
    s32 mInterceptThrownAt = 0;
    std::vector<RockAt> mInterceptPrev;
    s32 mPreBombFrames = 0;
    s32 mPreBombThrows = 0;
    s32 mPreBombSince = 100;
    bool mPreBombLogged = false;
    s32 mPreBombKey = 0;
    s32 mPreBombStill = 0;
    s32 mPreBombLastX = 0;
    s32 mPreBombLastY = 0;
    s32 mPreBombStuck = 0;
    std::vector<s32> mPreBombSkip;
    FlierWatch mPreyWatch;
    // (where it left its way for that, to go back to: 3 is on the way back)
    s32 mAmbushFromX = 0;
    s32 mAmbushFromY = 0;
    // Held (pushing at something) at one place: how often there, and the way out along its own track
    s32 mHeldTimes = 0;
    s32 mHeldX = 0;
    s32 mHeldY = 0;
    s32 mEscape = 0;
    s32 mEscapeX = 0;
    s32 mEscapeY = 0;
    s32 mEscapes = 0;
    // (and how long it has been no nearer where it is going, and how far that was)
    s32 mProgressFrames = 0;
    s32 mProgressLeft = 0;
    // (the box of its track: what is found of a track differs with where the flying Slig is on it, so two are
    // the same track where their boxes meet)
    std::array<s32, 4> mAmbushKey{};
    std::vector<std::array<s32, 4>> mAmbushed;
    // (AE, saving them, the Barracks: held off the screen of the orb it is to burst by while another flying Slig is about there,
    // and the dash to it once that one is past it going away)
    bool mOrbDash = false;
    s32 mOrbDashFrames = 0;
    s32 mOrbHold = 0;
    s32 mOrbHoldX = 0;
    s32 mOrbHoldY = 0;
    // (AE, saving them, the Brewery's path 9: the same for the lever it is to pull, with the other flying Slig on its round
    // there)
    bool mLeverDash = false;
    // (saving them: the dash begun because a foe hangs and there is no place to throw at it from that it can not hit; and where the
    // flying Slig last was, for where it is lost)
    bool mDashHang = false;
    s32 mDashHangFrames = 0;
    s32 mLastFlownX = 0;
    s32 mLastFlownY = 0;
    bool mLastFlownSet = false;
    s32 mLeverDashFrames = 0;
    s32 mLeverHold = 0;
    // a flying Slig that sits on the lever's screen, met point-blank (FlierFlight::MeetPlace): where it sat, how long, how long held there
    s32 mMeetSitX = -100000;
    s32 mMeetSitY = 0;
    s32 mMeetSitFrames = 0;
    s32 mMeetFrames = 0;
    s32 mLeverHoldX = 0;
    s32 mLeverHoldY = 0;
    // (and at the orb, the chant held until the other flying Slig will be in the blast: AE, the Barracks)
    s32 mBurstWait = 0;
    // (AE, saving them: the orb got with the flying Slig's own grenade, which blows up on what it touches: where it is thrown
    // from, whether that is worked out, the throws, the frame of the last, the frames it has faced the orb, and that it
    // was given up. A chant makes no blast, so the orb is not burst by it. Said once when it is still there after the burst)
    bool mOrbThrowSet = false;
    bool mOrbThrowFound = false;
    s32 mOrbThrowX = 0;
    s32 mOrbThrowY = 0;
    bool mOrbThrowLeft = false;
    s32 mOrbThrows = 0;
    s32 mOrbThrownAt = -1000;
    s32 mOrbFacing = 0;
    bool mOrbGrenadeGaveUp = false;
    bool mOrbGrenaded = false;
    bool mOrbStillSaid = false;
    s32 mFoeThrown = 0;
    // The flying Slig taken over is a spawner's (a lever brings another): foes on its way are dealt with by the fire rules and may be spent on
    bool mFromSpawner = false;
    // The foe a grenade was thrown at (where it was, and when): seen gone within 90 frames it is counted killed, Bot::NoteFoeKilled
    u32 mFoeWatchEntity = 0;
    s32 mFoeWatchX = 0;
    s32 mFoeWatchY = 0;
    s32 mFoeWatchAt = -1000;
    // A foe on its round: the place held at and the way thrown from it (found once, for the foe's track), when the errand first dealt
    // with it, and what has been said; no look for it before mRoundNoneUntil
    // What could kill the flying Slig in its last frames (logged when it is gone)
    s32 mSeenShootAt = -1000;
    s32 mSeenShootSince = -1000;
    s32 mSeenFoeSince = -1000;
    s32 mSeenShootX = 0;
    s32 mSeenShootY = 0;
    bool mSeenShootZ = false;
    s32 mSeenFoeAt = -1000;
    s32 mSeenFoeX = 0;
    s32 mSeenFoeY = 0;
    s32 mSeenFoeBrain = 0;
    s32 mSeenFlownAt = -1000;
    s32 mSeenFlownX = 0;
    s32 mSeenFlownY = 0;
    bool mRoundHold = false;
    bool mRoundNoHold = false;
    bool mRoundLogged = false;
    s32 mRoundGoUntil = -1;
    u32 mRoundFoe = 0;
    bool mRoundFlyValid = false;
    s32 mRoundFlyX = 0;
    s32 mRoundFlyY = 0;
    s32 mRoundFlyDestX = 0;
    s32 mRoundFlyDestY = 0;
    s32 mRoundX = 0;
    s32 mRoundY = 0;
    bool mRoundLeft = true;
    s32 mRoundSince = -1;
    s32 mRoundNoneUntil = 0;
    s32 mRoundSaid = 0;
    // (AE, saving them: another flying Slig that hangs still is thrown at: the frames it has stayed within 12 of where it was
    // first seen, that place, the place found to throw from, and the grenades thrown at it so)
    s32 mFoeHung = 0;
    s32 mFoeHungX = 0;
    s32 mFoeHungY = 0;
    s32 mFoeSitThrows = 0;
    bool mFoeHangSet = false;
    bool mFoeHangFound = false;
    s32 mFoeHangPlaceX = 0;
    s32 mFoeHangPlaceY = 0;
    // (the place found is one to be got from over the foe's stand-off, which it comes to by itself: that stand-off)
    bool mFoeHangOver = false;
    s32 mFoeOverSX = 0;
    s32 mFoeOverSY = 0;
    // (steered out of where the other can hit him: said once)
    s32 mFoeClearSaid = 0;
    // (6b: backed off to a place out of the other's sight, held there while it is still about the stretch ahead, and the
    // frames after it is let go that the way on is crossed with no more heed of its reach)
    bool mFoeBackOff = false;
    s32 mFoeBackX = 0;
    s32 mFoeBackY = 0;
    s32 mFoeBackFrames = 0;
    s32 mFoeCrossUntil = 0;
    // The frame it last threw at another flying Slig, and where it was: held there while the grenade comes down
    s32 mFoeThrowAt = -1000;
    s32 mFoeThrowX = 0;
    s32 mFoeThrowY = 0;
    // Where it last was with no other on its screen (to go back to out of the other's sight), and the other as
    // last seen from in front: its place, the way it faced, and whether it is to be come at from behind
    s32 mSafeX = 0;
    s32 mSafeY = 0;
    bool mHasSafe = false;
    s32 mFoeX = 0;
    bool mFoeLeft = false;
    bool mFoeRound = false;
    s32 mFoeRoundFrames = 0;
    // What it has said to the lock so far (SligLockTask::Say)
    bool mHi = false;
    s32 mSaid = 0;
    s32 mLockState = -1;
    // What the lever's switch was when this began
    bool mLeverKnown = false;
    bool mOnToSecond = false;
    // (Zulag 2: #7002's or #7003's taken over for Lever#10000 bombs the mines first, the lever after: mLeverAfter)
    bool mBombFirst = false;
    bool mBombFirstDone = false;
    u32 mLeverAfter = 0;
    bool mSecondFirst = false;
    bool mOnToSligs = false;
    s32 mLeverWas = 0;
    std::unique_ptr<GoToTask> mGo;
    // 0 Abe to the cell, 1 chanting, 2 flying, 3 bursting it, 4 Abe again
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
    s32 mAfter = 0;
    s32 mLost = 0;
    // When the last one was lost
    u32 mLostAt = 0;
    // The Sligs to get (Domain::FlierTargets), the frames until they are looked for again, and how many things
    // were known dead when they last were
    std::vector<Domain::FlierTarget> mTargets;
    // (Sligs a grenade missed where they stood still, and where: thrown at there from then on)
    std::map<u32, s32> mStoodAt;
    s32 mTargetsIn = 0;
    std::size_t mKilled = 0;
    // The frames the flying Slig has been off his screen while he chants
    s32 mAway = 0;
    // The Slig it is after, which of the places to throw from, how often all of them have been gone through,
    // and the Sligs given up on
    u32 mTarget = 0;
    std::size_t mShot = 0;
    s32 mRounds = 0;
    std::vector<u32> mGivenUp;
    // 0 the way to where it waits to be found, 1 on the way, 2 waiting there for the moment, 3 to where it
    // throws from, 4 thrown: waiting for it to go off
    s32 mState = 0;
    s32 mStuck = 0;
    s32 mUnstick = 0;
    s32 mLastX = 0;
    s32 mLastY = 0;
    s32 mSince = 0;
    s32 mHeld = 0;
    // How much nearer the Slig than the place to throw from it throws this time (FlierFlight::Shot::mNearer)
    s32 mNearer = 0;
    // The direction buttons it held last frame
    u32 mLastHeld = 0;
    // The frames it has been on the run in to where it waits
    // (AE save_all, the Brewery: the frames the electric wall it waits at has been off, Domain::FlierGates)
    // How long each electric wall of a cycled zone has been off, by its x: the two of Zulag 2's switch 8 go on and off by turns
    std::map<s32, s32> mWallOff;
    s32 mFoeWaitFrames = 0;
    s32 mFoeIgnoreFrames = 0;
    s32 mRunInFrames = 0;
    // The frames since the way to where it throws from was last found
    s32 mLegFrames = 0;
    std::vector<std::pair<s32, s32>> mWay;
    std::size_t mCorner = 0;
    // Where the Slig was a frame ago: where it will be when the grenade comes down
    s32 mLastSligX = 0;
    bool mHasLastSlig = false;
};

// A Slig lock opened with a Slig: called with the lever of its spawner, taken over from by the lever, walked to
// the lock (Domain::SligWay: floors, drops, lifts, teleporters whose levers it pulls), shooting the Sligs it
// walks into, and there it says "Hi" and then the lock's code back to it. It is burst after, unless there is
// another lock shut that it can get to: then it is left as it is for the step that opens that one.
class SligLockTask final : public Task
{
public:
    // lever 0: a Slig the map puts there, taken over from the node stand on its screen
    SligLockTask(u32 lock, u32 slig, u32 lever, s32 stand = -1)
        : mLock(lock)
        , mSlig(slig)
        , mLever(lever)
        , mStand(stand)
    {
    }
    ~SligLockTask() override;
    std::string Name() const override
    {
        return "Open SligLock#" + std::to_string(mLock) + " with Slig#" + std::to_string(mSlig);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // (AO, saving them) The bird portal on the screen of x,y whose doves are there, with an unsaved Mudokon on its floor that runs
    // to it when it opens (Domain::AoRunsToPortalAlone), or null. A chant there opens it, the Mudokon runs for it and his chant is
    // the portal's (Mudokon::FindBirdPortal: Abe::ChangeChantState(1)), not a take-over: "Tell the Mudokon to wait then scatter
    // the birds and disrupt the portal (you'll see why in a minute) ... you can chant to possess him (that's why we scattered the
    // birds)". The Rupture Farms return's path 2, portal 3005 and #3006 at its work by it. abeCam: his camera (off the portal's,
    // its doves are taken as there).
    static const Entity* AoChantTakenByPortal(const NavGraph& nav, const World& world, s32 x, s32 y, s32 abeCam);
    // What the Slig at the lock says next (a speak button, or 0: nothing yet). lockState: Entity::mState of the
    // lock. code: World::mLockCodes. standing: the Slig stands and can speak. hi, said: what it has said this
    // time round, kept by the caller.
    static u32 Say(s32 lockState, const std::vector<s32>& code, bool standing, bool& hi, s32& said);
    // Whether a Slig may walk off a floor's end down to (x, y), going left or right: every other Slig on that
    // floor and on the screen it lands on is ahead of it there and walks away
    // (next: AE, saving them: and no flying Slig over the landing)
    static bool DropClear(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, bool left, bool next = false, bool shortBeat = false);
    // Whether a Slig let go at x,y walking left or right would come on into an electric wall's beam: it stops a cell or
    // two after the key is let go
    static bool BeamAhead(const NavGraph& nav, s32 x, s32 y, bool half, bool left);
    // On his way along the Slig's floor to where it is taken over from: it is meant to see him and come after
    // (and down on its floor already on his way to where it sees him)
    bool Luring() const
    {
        // (and on his way back onto its screen to be seen again, the Brewery: mShowAgains)
        return mLure != nullptr || mAtShow || mShowDown || (mShowAgains > 0 && mShow >= 0);
    }
    // The Sligs it kills once the lock is open, before it is burst
    void Kill(const std::vector<u32>& sligs)
    {
        mKill = sligs;
    }
    // AO: the Slogs of its floor not shot: one is to be set on a Slig after (ClearSligTask::LockFirst)
    void SpareSlogs()
    {
        mSpareSlogs = true;
    }
    // The game's number for a Slig that walks (Slig.hpp: Motion_2_Walking)
    static const s32 kSligWalking = 2;
    // How much of its beat a Slig that walks away from where he is to go has still to walk for him to go down behind
    // it: hung, dropped and stood up again (some 48 frames) and three cells off by the time it has walked that, stood
    // at the end and turned (the brewery's Zulag 4: 2.75 a frame, 24 frames stood, 8 to turn)
    static const s32 kShowRoom = 70;
    // And for one that says "Freeze!" as it sees him (Motion_30_SpeakAIFreeze)
    static const s32 kSligFreeze = 30;

private:
    // Frames it has spent on other Sligs of its floor
    s32 mShot = 0;
    bool mSpareSlogs = false;
    // (AE, saving them, the Brewery's Zulag 10: "look out" said to the Mudokons in the way of a shot, and the wait after)
    s32 mLookOuts = 0;
    s32 mLookOutWait = 0;
    u32 mLock;
    u32 mSlig;
    u32 mLever;
    s32 mStand = -1;
    std::unique_ptr<GoToTask> mToStand;
    std::unique_ptr<UseTask> mPull;
    // The way to where it is taken over from, when that is not by the lever (Domain::SligLockPerch)
    std::unique_ptr<GoToTask> mLure;
    bool mLured = false;
    // With that on another screen: the cell of its floor where it is to see him first, the way there, and whether
    // he is waiting there to be seen
    std::vector<u32> mKill;
    std::set<u32> mKillSkip;
    u32 mHunted = 0;
    s32 mHuntWaits = 0;
    s32 mNoWayFrames = 0;
    s32 mPerch = -1;
    s32 mShow = -1;
    // (AE, saving them, the Brewery: the cell it was first shown from, and how often shown again from there after it never came)
    s32 mShowFirst = -1;
    s32 mShowAgains = 0;
    std::unique_ptr<GoToTask> mToShow;
    bool mAtShow = false;
    s32 mShowWaits = 0;
    // (frames waited for a Slig by where he comes down onto its floor to walk on past)
    s32 mShowNearWaits = 0;
    // The stretch of its floor the Slig has been seen to walk while he waited above it (mShowLo > mShowHi: none yet)
    s32 mShowLo = 1;
    s32 mShowHi = 0;
    // On his way down onto that floor to where it sees him
    bool mShowDown = false;
    // Seen there: off its screen at a run first, this way
    s32 mFleeCam = -1;
    bool mFleeRight = false;
    s32 mFleeFrames = 0;
    bool mFleeJumped = false;
    // 0 the lever, 1 the chant, 2 as the Slig
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
    s32 mGone = 0;
    s32 mCalls = 0;
    s32 mBurst = 0;
    // (AO: off to scare off the doves of a portal his chant would open, before the Slig is called: AoChantTakenByPortal)
    std::unique_ptr<GoToTask> mScatter;
    bool mScattered = false;
    bool mHi = false;
    s32 mSaid = 0;
    // (AO: let go after each word, so that the next, the same word too, is a new press)
    bool mLetGo = false;
    // (AO: frames waited, open, for the Slig a spawner the lock sets going lets out)
    s32 mSpawnWait = 0;
    // (AO: off the floor a chasing Slig it calls comes onto, down a hoist or a drop, before the chant)
    std::unique_ptr<GoToTask> mDrop;
    bool mDropped = false;
    // (AO: then the swap: by the hoist up to where it came from, and up it as the Slig comes down after him)
    s32 mSwapState = 0;
    s32 mSwapWaits = 0;
    s32 mSwapEdge = -1;
    std::unique_ptr<GoToTask> mSwapGo;
    s32 mLastState = 0;
    s32 mTries = 0;
    // A lift being ridden: the button held and where it stops
    u32 mRide = 0;
    s32 mRideY = 0;
    s32 mRideFrames = 0;
    bool mTapped = false;
    s32 mPullTries = 0;
    // AE, saving them, the Barracks: the lever that calls the Slig worked by the Mudokon beside it, told from the floor
    // below, out of the Slig's reach, where he chants (MudCall). 0 not looked at yet, -1 not done so, 1 the Mudokon made
    // to wait at the lever, 2 down to the floor below, 3 told to work it
    s32 mWork = 0;
    u32 mWorker = 0;
    s32 mWorkBelow = -1;
    s32 mWorkFrames = 0;
    s32 mWorkSaid = 0;
    std::unique_ptr<GoToTask> mWorkGo;
    std::unique_ptr<RecruitTask> mWorkSorry;
    bool MudCall(Bot& bot, const Entity& lever, const Entity& slig, const std::string& lastFailed, TaskStep& step);
    s32 mPullWait = 0;
    s32 mDropWaits = 0;
    // The frames at most it stands on a floor waiting for that floor's Sligs
    static const s32 kHoldFrames = 1500;
    s32 mHold = 0;
    s32 mShots = 0;
    s32 mLastNode = -1;
    s32 mStuck = 0;
    // The screen whose Sligs it is shooting from the background over them (-1: none), and frames spent at it
    s32 mZCam = -1;
    s32 mZFrames = 0;
    TaskStep StepTo(const SligAt& me, s32 x);
};

// A lever that makes a Slig level with him (StepKind::eSligCall, Domain::SligCallLedge): pulled, then at a run to
// the foot of the hoist up to the Slig's floor and up to hang there until the Slig has walked off it, up, the
// Slig taken over, a lever pulled with it if one is given, and burst.
class SligCallTask final : public Task
{
public:
    // kill: the Greeters and Slogs it is to shoot (the Brewery, saving them: Domain's GasHazards). The Greeters
    // before the lever, the Slogs after it (they are behind the gate it opens), "Look out!" said before it.
    // pullFirst: the Greeters are behind the gate the lever opens: pulled first, then shot.
    SligCallTask(u32 lever, u32 slig, u32 pull, std::vector<u32> kill = {}, bool pullFirst = false)
        : mLever(lever)
        , mSlig(slig)
        , mPullLever(pull)
        , mKill(std::move(kill))
        , mPullFirst(pullFirst)
    {
    }
    ~SligCallTask() override;
    std::string Name() const override
    {
        return "Call Slig#" + std::to_string(mSlig) + " with Lever#" + std::to_string(mLever);
    }
    // Hanging under the floor it came down on, it is still on that floor after a while (the Brewery's path 18): let go
    // and hang again, at most three times
    static bool SligStaysOver(s32 sligY, s32 floorY, bool half, s32 waited, s32 rehangs);
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    u32 mSlig;
    u32 mPullLever;
    // 0 to the lever, 1 the lever, 2 to the hoist and up to hang, 3 hanging until the Slig is off its floor, 4 up, 5 the chant,
    // 6 as the Slig, 7 the burst
    s32 mPhase = 0;
    s32 mNode = -1;
    s32 mTries = 0;
    s32 mWaits = 0;
    s32 mFrames = 0;
    s32 mPulls = 0;
    s32 mPullWait = 0;
    s32 mShootFrames = 0;
    s32 mRehangs = 0;
    bool mDropping = false;
    bool mTapped = false;
    std::unique_ptr<GoToTask> mGo;
    std::vector<u32> mKill;
    bool mPullFirst = false;
    bool mSlogsLeft = false;
    // (phase 9: the Slogs shot after the lever; the "Look out!"s said, and the frames to wait after one)
    s32 mSlogFrames = 0;
    s32 mLookOuts = 0;
    s32 mLookOutWait = 0;
    bool mWarned = false;
    // (AO: the frame of the last "look out", its key held through the speak motion: ClearSligTask::LookOutHeld)
    s32 mLookOutAt = -100000;

public:
    // (how far up a Slig's gun is, Slig_Shoot: its bullet shells start 24 up, z18/runs/pd2)
    static constexpr s32 kSligGunUp = 24;
    // No Mudokon standing in the way of a shot along the floor at targetX: Zulag 4's Slogs
    static bool SligShotClearOfMudokons(const World& world, const SligAt& me, s32 targetX, s32 toEdge);
};

// Onto a foot switch's cell so that its switch turns over: off it first if he stands on it.
class StepOnTask final : public Task
{
public:
    // want: the switch as the plan has it after (-1: turned over from what it is when this starts). Done as soon
    // as it is: a run that ends on the plate has stepped on it already.
    StepOnTask(u32 plate, s32 on, s32 want = -1)
        : mPlate(plate)
        , mOn(on)
        , mWant(want)
    {
    }
    ~StepOnTask() override;
    std::string Name() const override
    {
        return "Step on foot switch #" + std::to_string(mPlate);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mPlate;
    s32 mOn;
    s32 mWant;
    s32 mPhase = 0;
    s32 mWas = -1;
    s32 mWaits = 0;
    std::unique_ptr<GoToTask> mGo;
};

// AE, saving them, the Brewery's Zulag 13 (path 20): the wired Mudokons that follow him a floor down, on the floor of 1260,
// through a pair of slam doors there, he up on the floor of 1140 past the doors of his own, on their far side. Each one
// that goes through flips the doors with the foot switches of their floor (anyone's), so the first through shuts them on
// the rest, whatever their timing ("make sure you get all 5 Mudokons through. Be patient, moving ahead one section at a
// time, using the buttons up top to let the Mudokons through on the bottom when they get stuck"). He waits on his side
// until none is left behind either door: the first door is opened with his own plate on his side of it, up top; the
// second with his plate between the doors up top (a trip there and back over no other plate), or, where that would
// shut him in, from their floor on his side, stood on its plate there until they are out (the last pair: "go ahead to
// the next screen, down to ground level and back left to free them with the bottom right pressure plate"). Mudokons
// left at 1687 behind the door of 1712 and at 2343 behind the one of 2362 were lost (p20/runs/base_*).
class GateShepherdTask final : public Task
{
public:
    // A pair of slam doors on their floor and his ways to work them
    struct Gate final
    {
        // Their floor's y and his; how far back the Mudokons it waits for may be (the doors before it: they are kept there)
        s32 mLowY = 0;
        s32 mTopY = 0;
        s32 mFromX = 0;
        // The doors of their floor, and the switch value that opens each
        s32 mDoor1X = 0;
        s32 mSw1 = 0;
        s32 mOpen1 = 0;
        s32 mDoor2X = 0;
        s32 mSw2 = 0;
        s32 mOpen2 = 0;
        // His plate up top for the first door's switch, on his side, and where he stands by it
        s32 mPlate1X = 0;
        s32 mStand1X = 0;
        // His plate up top between his doors for the second door's switch, his way to it through the door of his that is open
        // as their first is (0: none to go to), else the plate of their
        // floor on his side for it and where he stands by that
        s32 mPlate2X = 0;
        s32 mHold2X = 0;
        s32 mHoldStandX = 0;
        // Where up top he is on their far side, so that it is for him to wait there (x from, to)
        s32 mZoneX1 = 0;
        s32 mZoneX2 = 0;
        // Only the first door is his to see them through here (his plate for it is between his doors, the second door is
        // left to the plan): done when none is left before the first
        bool mFirstOnly = false;
        // The plate of their floor past the second door for its switch, and his cell up top (the second door's) from which
        // a Mudokon past the doors on its far side, going after him, stops on that plate: stood on it, it holds the
        // second door open for the others (0: none)
        s32 mLurePlateX = 0;
        s32 mLureX = 0;
    };
    enum class Act : u8
    {
        // they are on their way (or nothing he can do helps): wait
        eWait,
        // flip the first door's switch with his plate up top
        eFlip1,
        // to his plate between his doors and back, for the second door's switch
        eTrip2,
        // onto the plate of their floor on his side, and stay on it until they are out
        eHold2,
        eDone,
    };
    // What there is to do, with the Mudokons' x on their floor between the gate's first x and its second door, and
    // the switches as they are
    static Act Decide(const Gate& gate, const std::vector<s32>& mudXs, s32 sw1, s32 sw2);
    // Zulag 13's two pairs of doors on the floor of 1260 (the doors of 1612/1712, then 2362/2462)
    static const std::vector<Gate>& Zulag13();
    // The Mudokons of their floor the gate is for: live, not saved, between its first x and its second door
    static std::vector<s32> MudsOf(const Gate& gate, const World& world);
    // Whether one of the Mudokons of their floor (x) is past the second door on the far side of its plate there, to stop on
    // it from his lure cell, with none left before the first door
    static bool Lures(const Gate& gate, const std::vector<s32>& mudXs);

    explicit GateShepherdTask(s32 gate)
        : mGate(gate)
    {
    }
    ~GateShepherdTask() override;
    std::string Name() const override
    {
        return "Through Zulag 13's doors " + std::to_string(Zulag13()[static_cast<std::size_t>(mGate)].mDoor1X) + "/" +
               std::to_string(Zulag13()[static_cast<std::size_t>(mGate)].mDoor2X) + " with the Mudokons under him";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mGate = 0;
    // (waiting until the Mudokons have stood still a while: their xs then, frames the same, frames waited)
    std::vector<s32> mLastX;
    s32 mStill = 0;
    s32 mWaited = 0;
    // things done; Mudokons left at the last of them, and things done since with no fewer left
    s32 mActs = 0;
    s32 mLeft = -1;
    s32 mNoGain = 0;
    // a flip: 1 off the plate, 2 onto it
    s32 mFlip = 0;
    // a trip: its steps (GoToTask::PlateTrip) and the next one
    std::vector<std::array<s32, 3>> mTrip;
    s32 mTripStep = 0;
    // on the plate of their floor: frames there; times stepped on
    s32 mHeld = -1;
    s32 mHolds = 0;
    s32 mCalls = 0;
    // shut in up top between his doors on a trip (the way out shut by them): goes to and fro there
    s32 mPace = 0;
    // words to say, in turn, before anything else (all o' ya and wait or follow me)
    std::vector<u32> mSay;
    // the frame the last of them was said: 25 frames between, as GoToTask's all o' ya (said straight after it, the word
    // was lost, and those told all o' ya stood waiting for good: none saved, p20/runs/r5_*)
    s32 mSaidAt = -1000;
    bool mLured = false;
    std::unique_ptr<GoToTask> mGo;
};

// AE, saving Mudokons: Mudokons under a drill at work, which will come down on them before he can get them out the
// usual way, told from a side with nothing in the way to step out from under it, and to wait there. Necrum's path 2,
// Secret 11: "as soon as you enter the screen, the bone drill starts dropping ... Say 'All o' ya' and 'Follow me' to
// make the Mudokons take one step to the right, then 'Wait'" (from the ledge right of the well at 2137..2237,1700).
class DrillOffTask final : public Task
{
public:
    explicit DrillOffTask(u32 drill)
        : mDrill(drill)
    {
    }
    ~DrillOffTask() override;
    std::string Name() const override
    {
        return "Mudokons out from under Drill#" + std::to_string(mDrill);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The drill on Abe's screen that has Mudokons under it it is about to come down on (within `frames`), or 0
    static u32 Wanted(const Bot& bot, s32 frames);

private:
    u32 mDrill;
    // -1 left, 1 right, 0 not chosen yet
    s32 mSide = 0;
    s32 mRounds = 0;
    s32 mGoes = 0;
    // How far past the drill's edge on that side the way is clear for them
    s32 mReach = 0;
    s32 mSaid = 0;
    bool mFollowed = false;
    std::unique_ptr<GoToTask> mGo;
};

// Into a cell that is in a zone which sets a switch when he is in it (an invisible switch)
class SwitchZoneTask final : public Task
{
public:
    SwitchZoneTask(s32 switchId, s32 node)
        : mSwitch(switchId)
        , mNode(node)
    {
    }
    ~SwitchZoneTask() override;
    std::string Name() const override
    {
        return "Walk into the zone of switch " + std::to_string(mSwitch);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The zone of that switch sets Slogs on him (it is the switch that angers Slogs the map has awake): the way
    // to go through it at a run, away from them (-1 left, 1 right), or 0 if it sets none on him
    static s32 SetsSlogsOn(const World& world, s32 switchId, s32 abeX, s32 abeY);

private:
    s32 mSwitch;
    s32 mNode;
    bool mBegun = false;
    s32 mWaits = 0;
    // Through it at a run, the way held (-1 left, 1 right; 0: walked to and stood in, 2: not looked at yet), and
    // the frames run on since it set its switch
    s32 mRunThrough = 2;
    s32 mRanOn = 0;
    std::unique_ptr<GoToTask> mGo;
};

// A Paramite taken over and walked to every ring it can get to (Domain::ParamiteTour, by Domain::ParamiteRoute:
// floors, webs, hops and drops), each pulled, and let go under the last.
class ParamiteTourTask final : public Task
{
public:
    // clear: no rings; the Fleeches of its floors eaten, the other Paramites there called along, and all of them
    // left at the end of the floor away from the way out
    ParamiteTourTask(u32 paramite, s32 spot, bool clear = false, bool orders = false)
        : mParamite(paramite)
        , mSpot(spot)
        , mClear(clear)
        , mOrders(orders)
    {
    }
    ~ParamiteTourTask() override;
    std::string Name() const override
    {
        return "Paramite #" + std::to_string(mParamite) + " pulls the rings it can get to";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mParamite;
    s32 mSpot;
    // 0 to the spot, 1 chant, 2 on its way to the next ring, 3 pull, 4 let go, 5 himself again
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mPulls = 0;
    s32 mPulled = 0;
    s32 mWait = 0;
    u32 mRing = 0;
    s32 mWas = 0;
    // The leg under way: its kind (-1 none), where it ends, its web, and the frames it has had
    s32 mLeg = -1;
    s32 mLegTo = -1;
    s32 mLegX = 0;
    s32 mLegFrames = 0;
    // The frames spent after Fleeches
    s32 mHunt = 0;
    // A Fleech it could not eat where it stood (its x), left alone for that many turns, and the bites tried
    s32 mSkipPreyX = -100000;
    s32 mSkipPreyFor = 0;
    // (where the ones it could not get at were: left for good, not gone back to)
    std::vector<s32> mUneatable;
    s32 mEatTries = 0;
    s32 mHuntLastX = -100000;
    s32 mHuntStill = 0;
    // Times it went back for a Fleech of its floor that was still alive when it was to be let go
    s32 mHuntRounds = 0;
    s32 mChaseDx = 0;
    s32 mChaseStill = 0;
    // The frames waited at a gap for a falling rock to go by
    s32 mWaitRock = 0;
    bool mClear = false;
    // Clearing: the Fleeches (their entities) whose places it has been to, the Paramites it has called, what it
    // is saying (0 nothing, then hello, come on, and stay at the end), and where it goes next (-1 none)
    std::set<u32> mBeenTo;
    std::set<u32> mCalled;
    s32 mSay = 0;
    s32 mGoal = -1;
    bool mParked = false;
    // AE, saving them: and then the other Paramites of a screen had to pull theirs by GameSpeak (Domain::ParamiteOrdersFrom):
    // what it is to say there, and how far it has got (0 not yet worked out, 1 on its way there, then "All o' ya", 2 "Work",
    // 3 until those are pulled, 4 "All o' ya", 5 "Follow me", 6 until they have come and "Work", 7 until those are pulled,
    // 10 done)
    bool mOrders = false;
    // (and the rings it has pulled: not again, though one whose switch something sets back is on its round once more.
    // The Mudomo vault's path 14: the pit's trap doors shut again and set 103 back, and the ring was pulled 60 times.)
    std::vector<u32> mDone;
    bool mOrdKnown = false;
    s32 mTalk = 0;
    s32 mTalkFrames = 0;
    s32 mTalkStill = 0;
    std::vector<s32> mHeardX;
    Domain::ParamiteOrders mOrd;
    // (the ride off the screen and back is the one before a call)
    bool mCallNext = false;
    // (where they are left; 11 telling them to follow first)
    s32 mRidePark = -1;
    std::unique_ptr<GoToTask> mGo;
};

// A lock or lever a lone Paramite keeps by: meat thrown the other way draws it off (it goes for meat on its floor
// on the screen he is on, with no wall between, and eats for a while: Paramite::FindMeat), and then it is used.
class MeatLureTask final : public Task
{
public:
    MeatLureTask(u32 entity, u32 paramite, s32 want)
        : mEntity(entity)
        , mParamite(paramite)
        , mWant(want)
    {
    }
    ~MeatLureTask() override;
    std::string Name() const override
    {
        return "Meat for Paramite #" + std::to_string(mParamite) + ", then use #" + std::to_string(mEntity);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mEntity;
    u32 mParamite;
    s32 mWant;
    // 0 to the place to throw from, 1 turn and take the meat in hand, 2 throw, 3 until it is off, 4 use
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mSpot = -1;
    // The side of the thing he throws from (and to): 1 right of it
    s32 mSide = 0;
    ThrowSpot::Kind mKind = ThrowSpot::eForward;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
};

// Meat thrown for Paramites that team up on the way to a cell (Domain::PackLevel): from the last cell of the way
// before their level, onto their level on the side the way does not go, and then until they are off after it.
class MeatFeedTask final : public Task
{
public:
    explicit MeatFeedTask(s32 target)
        : mTarget(target)
    {
    }
    ~MeatFeedTask() override;
    std::string Name() const override
    {
        return "Meat for the Paramites on the way";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mTarget;
    // 0 to the place to throw from, 1 turn and take the meat in hand, 2 throw, 3 until they are off
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mSpot = -1;
    // Where the way comes onto their level, and the way it goes on from there (-1 left)
    s32 mOnto = -1;
    s32 mDir = 0;
    bool mLeft = false;
    // The side the meat goes (-1 left), and where they have to be past on that side to be off after it
    s32 mMeatSide = 0;
    s32 mPastX = 0;
    // As many pieces as there are Paramites on that level, while he has them: thrown so far, and to throw
    s32 mThrown = 0;
    s32 mWant = 1;
    ThrowSpot::Kind mKind = ThrowSpot::eUp;
    std::unique_ptr<GoToTask> mGo;
};

// A lever that wakes Fleeches pulled, and they shut in behind a gate two foot switches work (Domain::FleechPen):
// to the switch beyond the gate that opens it, by the way over the top with them after him, a cell off it toward
// the gate until all of them have come down on that side, and back through the gate over the switch that shuts it.
class FleechPenTask final : public Task
{
public:
    explicit FleechPenTask(u32 lever)
        : mLever(lever)
    {
    }
    ~FleechPenTask() override;
    std::string Name() const override
    {
        return "Lever #" + std::to_string(mLever) + ", and its Fleeches shut in";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    // 0 the lever, 1 to the switch that opens the gate, 2 until they are all on his side of it, 3 back through it
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
    s32 mGate = -1;
    s32 mOpen = -1;
    s32 mShut = -1;
    std::vector<u32> mGroup;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
};

// Fleeches let out with a lever and led to a Scrab that is then taken over to kill them (Domain::LeadFleeches).
// They make for where he is, not along the way he went, and go up a hoist only if they come by it with him
// above: so he is on its top, got to by another way if there is one, until the first of them starts up it, and
// then keeps a few cells ahead of them to where they drop.
// A foot switch of the floor under him, worked by the Mudokons that follow him there (FollowBelow): from the cells
// over it, a cell at a time, each time until they stop, until its switch is as it has to be
// A lift ridden off a stop its mover brings it to while a wheel's switch is on, that switch still on: the wheel
// turned till the switch goes off (it does when turned long enough, WorkWheel::VUpdate) and the lift goes back, then
// for a moment, let go as the switch is on, and the lift comes to the stop again (Domain::LiftCalls)
class LiftCallTask final : public Task
{
public:
    LiftCallTask(u32 wheel, s32 stop)
        : mWheel(wheel)
        , mStop(stop)
    {
    }
    std::string Name() const override
    {
        return (mLever ? "Call the lift back with Lever#" : "Bring the lift back with WorkWheel#") + std::to_string(mWheel);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    // (a wheel, or a lever: mLever, pulled until the lift comes and stays, LeverNext)
    u32 mWheel;
    s32 mStop;
    std::unique_ptr<Task> mOff;
    s32 mPhase = 0;
    s32 mFrames = 0;
    bool mLever = false;
    s32 mPulls = 0;
    s32 mLastY = -100000;
    s32 mStill = 0;
    TaskStep LeverNext(Bot& bot, const std::string& lastFailed);
};

// To the cell given and chant with the Shrykull's power: he turns into it, it zaps what it can on the screen, and
// he is himself again
// A lever on the beat of a Slig, pulled from a shadow beside it behind the Slig's back (Domain: eBackPull): into
// the shadow, there until the Slig walks away past the lever, out to the lever and back into the shadow
class BackPullTask final : public Task
{
public:
    BackPullTask(u32 lever, s32 want, u32 slig, s32 shade)
        : mLever(lever)
        , mWant(want)
        , mSlig(slig)
        , mShade(shade)
    {
    }
    ~BackPullTask() override;
    std::string Name() const override
    {
        return "Use #" + std::to_string(mLever) + " behind Slig#" + std::to_string(mSlig) + "'s back";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    s32 mWant;
    u32 mSlig;
    s32 mShade;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
    // 0 to the shadow, 1 waiting there, 2 at the lever, 3 back
    s32 mPhase = 0;
    // (the Slig was seen facing the shadow's way: one that turns its back then is just turned)
    bool mToward = false;
    s32 mWaits = 0;
    s32 mTries = 0;
};

// A ghost trap that has given its power gives it again once its screen is left and come back to (SlapLock: made
// anew from the map, it gives the power to him on its screen while he hasn't it): off the screen of the cell mNode,
// back to that cell, and there until he has it
class InvisAgainTask final : public Task
{
public:
    explicit InvisAgainTask(s32 node)
        : mNode(node)
    {
    }
    ~InvisAgainTask() override;
    std::string Name() const override
    {
        return "Off the ghost trap's screen and back for its power, to cell " + std::to_string(mNode);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mNode;
    std::unique_ptr<GoToTask> mGo;
    bool mLeft = false;
    s32 mWaits = 0;
    s32 mTries = 0;
};

// AO: rocks thrown from the cell mNode at the flying mines of a way they leave no time for (Domain's FlyingMineRocks),
// each as a mine comes to where the rock will be: the rock's flight (ThrowArc) against where each mine will be
// (BombCycle), the rock out of the hand some 6 frames after the second press. A rock sets one off
// (MovingBomb::VOnThrowableHit) and its air blast takes those by it; it is thrown only where that is well away from
// him (World::kBombClear), and only while none comes at him meanwhile.
// AO: the alarm of a motion detector set off on purpose (Domain's AlarmSligs): at the top of the hoist down mNode over its
// floor, let down to hang as the beam passes over him (moving in it trips it; hanging, like standing, does not), hung there
// until the Slig the alarm makes is gone, then up again
class AlarmHangTask final : public Task
{
public:
    AlarmHangTask(s32 node, u32 spawner, s32 alarm)
        : mNode(node)
        , mSpawner(spawner)
        , mAlarm(alarm)
    {
    }
    ~AlarmHangTask() override;
    std::string Name() const override
    {
        return "Set off the alarm hung from cell " + std::to_string(mNode);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    // The beam over where he is, or about to be in the frames it takes to be let down
    static bool BeamComing(const World& world, s32 x, bool half);
    s32 mNode = -1;
    u32 mSpawner = 0;
    s32 mAlarm = 0;
    std::unique_ptr<GoToTask> mGo;
    s32 mGoes = 0;
    bool mTripped = false;
    s32 mFrames = 0;
    s32 mQuiet = 0;
};

class RockBombsTask final : public Task
{
public:
    RockBombsTask(s32 node, std::vector<u32> bombs)
        : mNode(node)
        , mBombs(std::move(bombs))
    {
    }
    ~RockBombsTask() override;
    std::string Name() const override
    {
        return "Rocks at the flying mines from cell " + std::to_string(mNode);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The throw (a ThrowSpot::Kind) from where he stands, facing that way, whose rock meets a mine: -1 for none now
    static s32 ThrowNow(const Bot& bot, bool faceLeft, s32* hitX = nullptr, s32* hitY = nullptr);
    // The frames from the second press to the rock out of the hand
    static const s32 kRelease = 6;
    // How far off him (along and up, added) where the rock meets a mine has to be: its air blast and those it sets off.
    // (The Stock Yards' way back, path 4: met 146 off at 4559,148 from 4461,221 he died every time; 200 off at 4598,259
    // it was fine.)
    static const s32 kBlastClear = World::kBombClear + 60;

private:
    s32 GoneCount(const World& world) const;
    s32 mNode = -1;
    std::vector<u32> mBombs;
    std::unique_ptr<GoToTask> mGo;
    // 0 getting set, 1 the rock in his hand and waiting for the moment, 2 thrown
    s32 mPhase = 0;
    s32 mKind = 0;
    s32 mWait = 0;
    s32 mGoes = 0;
    s32 mMisses = 0;
    // (AO: holds of the rock with no throw that meets one)
    s32 mNoChance = 0;
    s32 mGoneBefore = 0;
    s32 mSettle = 0;
};

class ShrykullTask final : public Task
{
public:
    // ring: the ring's power (World::mRing) chanted with, not the Shrykull's
    explicit ShrykullTask(s32 node, bool ring = false)
        : mNode(node)
        , mRing(ring)
    {
    }
    ~ShrykullTask() override;
    std::string Name() const override
    {
        return std::string(mRing ? "Chant with the ring" : "Chant as the Shrykull") + " from cell " + std::to_string(mNode);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    bool CutsIn(Bot& bot) override;
    // (AO, saving them) Whether the reflex that zaps a Slig facing him on his floor from where he is may cut in on task:
    // not on a chant where he already is, nor one with the ring; on one still on its way to its cell, yes (Bot::Reflex)
    static bool ZapCutsIn(const Task* task, s32 abeNode)
    {
        const ShrykullTask* shrykull = dynamic_cast<const ShrykullTask*>(task);
        return !shrykull || (!shrykull->mRing && shrykull->mNode != abeNode);
    }

private:
    // Chanted, once he stands
    TaskStep Chant(Bot& bot);
    // With the ring, the moving bombs on his floor near him: none, the chant's time, or one would go up too near him
    // (looked at once a frame)
    enum class BombTime
    {
        eNone,
        eNow,
        eWait
    };
    BombTime Bombs(Bot& bot);
    bool Has(const World& world) const
    {
        return mRing ? world.mRing : world.mShrykull;
    }
    s32 mNode;
    bool mRing;
    std::unique_ptr<GoToTask> mGo;
    bool mChanted = false;
    s32 mWaits = 0;
    s32 mTries = 0;
    s32 mBombsBefore = 0;
    s32 mBombWaits = 0;
    // where the moving bombs were the frame before, to see which are coming
    std::vector<RockAt> mBombsSeen;
    u32 mBombsFrame = 0;
    BombTime mBombTime = BombTime::eNone;
};

// A Paramite that waits just outside the gates of where he is shut in, on the way he goes on by: taken over from in
// there, run to the far end of its floor that way and let go there, so that it is behind him, or out of reach, as he
// goes on at a run. (The second Mudomo vault: shut in with the last lock, one at each gate, they had him as he came
// out; with the one ahead taken off to the end past the well, he was down the well before either got to him.)
class ParamiteAsideTask final : public Task
{
public:
    explicit ParamiteAsideTask(s32 dir)
        : mDir(dir)
    {
    }
    ~ParamiteAsideTask() override;
    std::string Name() const override
    {
        return std::string("Paramite off to the end of its floor ") + (mDir < 0 ? "left" : "right");
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mDir;
    s32 mPhase = 0;
    s32 mFrames = 0;
    // (where it was, and for how many steps it hasn't moved from there: up against the wall at the end)
    s32 mLastX = -1;
    s32 mStill = 0;
};

class LeadBelowTask final : public Task
{
public:
    LeadBelowTask(u32 plate, s32 value)
        : mPlate(plate)
        , mValue(value)
    {
    }
    std::string Name() const override
    {
        return "The Mudokons under him over FootSwitch#" + std::to_string(mPlate) + " until its switch is " + std::to_string(mValue);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Whether he may stop leading them at abeX: not short of a plate whose switch works an electric wall of his further
    // on (x up), as they would go over it again after him, on his way through that wall
    static bool SideDone(const NavInput& in, s32 sw, s32 plateX, s32 abeX);

private:
    u32 mPlate;
    s32 mValue;
    // The cells stood at so far, and whether he is waiting at the last
    s32 mTries = 0;
    bool mThere = false;
    s32 mWaited = 0;
    s32 mStill = 0;
    std::vector<s32> mLastX;
    std::unique_ptr<GoToTask> mGo;
    s32 mGoX = 0;
    // Cells there was no way to
    std::set<s32> mNoWay;
};

// AE, saving them: the Fleeches under a lever's electric wall that only flashes (Domain::WallFleeches, eWallFry): the
// gate beyond them opened, back over the top to the lever with them after him, and the lever pulled as each comes
// through the wall; again for the stragglers, shown where he is from beyond the wall. Done once they are all dead and
// the gates the foot switch's clocks open are open.
class WallFryTask final : public Task
{
public:
    explicit WallFryTask(u32 lever)
        : mLever(lever)
    {
    }
    ~WallFryTask() override;
    std::string Name() const override
    {
        return "Fry the Fleeches with Lever#" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The frames from the press to the wall's flash (measured: the lever's switch is set on the 12th or 13th)
    static constexpr s32 kFlashLead = 13;

private:
    u32 mLever;
    // 0 the gate beyond them, 1 back to the lever, 2 there, pulled as they come through the wall, 3 out beyond the
    // wall to be seen by stragglers, 4 there until one comes, 5 until the clocks' gates are open
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
    s32 mIdle = 0;
    s32 mPulls = 0;
    s32 mLures = 0;
    bool mFound = false;
    Domain::WallFry mFry;
    // Where the Fleeches were the frame before (how fast each comes)
    std::vector<RockAt> mLast;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
};

// AE, saving them, the Brewery: Domain::FleechDrops (eFleechDrop): the Mudokons of the portal's floor brought by its gate,
// the lever pulled from off the trap door and chanted for at once, until they are all in; then the lever pulled as each
// Fleech comes onto the trap door after him, and once more with them all down by the portal, until the gate is shut on them
class FleechDropTask final : public Task
{
public:
    explicit FleechDropTask(u32 lever)
        : mLever(lever)
    {
    }
    ~FleechDropTask() override;
    std::string Name() const override
    {
        return "Drop the Fleeches of Lever#" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    // 0 the Mudokons fetched, 1 led to the gate, 2 the lever, 3 the chant, 4 the Fleeches dropped
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
    s32 mLeads = 0;
    s32 mFetches = 0;
    s32 mChants = 0;
    s32 mPulls = 0;
    s32 mLastPull = -1000;
    s32 mShut = 0;
    bool mAtMud = false;
    bool mFound = false;
    Domain::FleechDrop mDrop;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
    std::unique_ptr<RecruitTask> mRecruit;
};

class FleechLeadTask final : public Task
{
public:
    explicit FleechLeadTask(u32 lever)
        : mLever(lever)
    {
    }
    ~FleechLeadTask() override;
    std::string Name() const override
    {
        return "Fleeches let out with #" + std::to_string(mLever) + " and led to a Scrab";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    void Keep(Bot& bot, const std::set<s32>& edges);

    u32 mLever;
    // 0 the lever, 1 to the top of the next hoist on their way, 2 there until they come up it, 3 on ahead of them
    // to where they drop, 4 over, 5 to where he chants from, 6 there until they are down, 7 the Scrab
    s32 mPhase = 0;
    Domain::FleechLead mLead;
    // How many of the way's edges are behind him
    std::size_t mAt = 0;
    s32 mWaits = 0;
    s32 mClear = 0;
    Bot* mKept = nullptr;
    std::unique_ptr<UseTask> mUse;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<ScrabHuntTask> mHunt;
    s32 mReleads = 0;

public:
    static bool LeadsAgain(bool huntFailed, bool fled, s32 releads)
    {
        return huntFailed && fled && releads < 2;
    }
};

// The Scrabs of a floor got to run off its end: up the hoist there so that they see him, down again to hang from
// the ledge while they come at a run (one that hangs is not seen, and they keep running at where he was), and up
// as they go over. What comes down is loose on the floor below.
class ScrabLureTask final : public Task
{
public:
    // paramites: the web Paramites that come down onto the ledge (Domain::ParamiteWebHoist), not Scrabs: hung from it
    // until they have run off past him, then up
    explicit ScrabLureTask(s32 top, bool paramites = false)
        : mTop(top)
        , mParamites(paramites)
    {
    }
    ~ScrabLureTask() override;
    std::string Name() const override
    {
        return "Lure the Scrabs off the ledge";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mTop;
    bool mParamites = false;
    // Paramites: the running jump along the floor below that catches the hoist (-2: not looked for, -1: none), taken
    // in place of the stop under it (they may be after him), and whether he is off on it
    s32 mJump = -2;
    bool mJumped = false;
    // Paramites: on the way to the top by a chased GoTo (from another floor than the jump's)
    bool mUpGo = false;
    // 0 to the foot of the hoist, 1 up to hang, 2 hanging until they are far off, 3 on top until one runs at him,
    // 4 hanging until it has gone over, 5 up again
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
    s32 mTries = 0;
    std::unique_ptr<GoToTask> mGo;
};

// Something Fleeches guard, used while they are away: he shows himself, has them follow him to the foot of a hoist
// and goes back to the thing by another way (Domain::LureFleeches). From the last place to turn back at, where
// they are by then decides whether he goes on.
class FleechLureTask final : public Task
{
public:
    FleechLureTask(u32 entity, s32 value)
        : mEntity(entity)
        , mValue(value)
    {
    }
    ~FleechLureTask() override;
    std::string Name() const override
    {
        return "Lead the Fleeches off";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    void Keep(Bot& bot, const std::set<s32>& edges);

    u32 mEntity;
    s32 mValue;
    // 0 the way is worked out, 1 to where they are led to, 2 towards them until they come, 3 back there, 4 to the
    // last place to turn back at, 5 the thing is used, 6 out of their reach
    s32 mPhase = 0;
    Domain::FleechLure mLure;
    s32 mTarget = -1;
    // The side of the thing it is used from (-1 its left)
    s32 mSide = -1;
    std::size_t mOutAt = 0;
    s32 mWaits = 0;
    s32 mTries = 0;
    u32 mLedAt = 0;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
    Bot* mKept = nullptr;
};

// A gate worked by its lever until it is shut with every Scrab of its floor on one side of it. With a Scrab on
// each side it is opened while both are on his screen: two that see each other fight, and one dies.
// AO: the lever that takes the lift a Scrab stands on away and back (Domain's eScrabLift): pulled, the lift waited for to
// be gone, pulled again, waited for to be back; again while the Scrab is still on it
class ScrabLiftTask final : public Task
{
public:
    ScrabLiftTask(u32 lever, s32 cell, bool lure)
        : mLever(lever)
        , mCell(cell)
        , mLure(lure)
    {
    }
    ~ScrabLiftTask() override;
    std::string Name() const override
    {
        return "Send the Scrab away on the lift with Lever#" + std::to_string(mLever);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    s32 mCell;
    // 0 pull, 1 wait for it to go, 2 pull back, 3 wait for it back
    s32 mPhase = 0;
    s32 mWaits = 0;
    s32 mRounds = 0;
    std::unique_ptr<UseTask> mUse;
    std::unique_ptr<GoToTask> mGo;
    // (none on it: out to be seen by it and back, a few times. 1 going out, 2 back.)
    s32 mLures = 0;
    s32 mLurePhase = 0;
    s32 mLureAt = -1;
    s32 mAgain = 0;
    // (one not on the lift yet, waited for and lured onto it: Domain's AoScrabLifts, the Scrabanian Temple's door 6)
    bool mLure = false;
};

// AO: a Scrab on the way that sees him as he comes onto its floor, led away from it to a well behind him that throws
// him back past it, and from where that puts him down at a run to the first place past its floor it can't get at him.
// The Scrabanian Temple's path 4: "Run all the way back to the first room and jump into the well. When you land,
// start running back to the right". It follows him off its screen and over the gap it jumps, to the well at 415 that
// puts him down at 615, ahead of it.
class ScrabWellLureTask final : public Task
{
public:
    struct Lure final
    {
        u32 mScrab = 0;
        // Where on its floor it sees him, the well (its edge) and the place past it
        s32 mEntry = -1;
        s32 mWell = -1;
        s32 mRefuge = -1;
        // Where the way was to, gone on to from there
        s32 mTo = -1;
        // A dash from a Scrab seen to jump gaps after him (Bot::ScrabJumps), on his way's floor
        bool mJumper = false;
        // ... from one that strikes at once (no waiting before it does)
        bool mFast = false;
        // ... whose refuge is up a hoist just over the screen's edge that he turns for: onto that screen standing
        bool mLetGo = false;
        // The ways back to the well and on from where it puts him, edge by edge
        std::set<s32> mBack;
        std::set<s32> mOn;
    };
    explicit ScrabWellLureTask(Lure lure)
        : mLure(std::move(lure))
    {
    }
    ~ScrabWellLureTask() override;
    std::string Name() const override
    {
        return "Lead the Scrab away to the well and back past it";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Out to where it sees him: stopped as soon as he is on its screen
    bool CutsIn(Bot& bot) override;
    // One for the way to `to`, if the way passes a Scrab that sees him and there is such a well
    static bool Find(const Bot& bot, s32 to, Lure& lure);
    // AO: no well, a dash: a Scrab on a ledge over the way that comes down after him as he goes by, and a place on the
    // way past it that it can't get at, run to without a stop (mWell -1)
    static bool FindDash(const Bot& bot, s32 to, Lure& lure);

private:
    Lure mLure;
    // 0 out to where it sees him, 1 till it comes, 2 back to the well, 3 into it, 4 on past it, 5 on to where the way was to
    s32 mPhase = 0;
    s32 mWaits = 0;
    // Frames stood at a dash's refuge
    s32 mRested = 0;
    Bot* mKept = nullptr;
    // Told to let go while the camera changes (Lure::mLetGo), till the refuge
    Bot* mLetGoBot = nullptr;
    std::unique_ptr<GoToTask> mGo;
};

// AE, a run that saves Mudokons: into a bird portal on the floor of a loose Scrab that strikes at once, with two wells
// that loop between its floor and one over it. Down onto its floors, then from floor to floor at a run back and forth
// (it is left behind at each drop) and into the well of the portal's floor, which throws him up where it can't get at
// him; the portal chanted open from there; down to the other well, where he waits for the Scrab to be far off on
// the side away from the portal; through that well onto the portal's floor and into the portal at a running jump.
// The Mudanchee vault's path 2, Secret 15: "Run right, left, right, left and jump into the bottom well. Chant to open
// the bird portal. Jump into the upper well when the Scrab is on the right and run and jump into the portal as he
// chases you."
class ScrabPortalTask final : public Task
{
public:
    struct Dash final
    {
        u32 mScrab = 0;
        // The portal's edge, the cell he lets himself down from onto the Scrab's floors, and the edge he does
        s32 mPortal = -1;
        s32 mTop = -1;
        s32 mDown = -1;
        // The well on the portal's floor out to where the Scrab can't get at him, and the one back onto that floor
        s32 mOut = -1;
        s32 mBack = -1;
        // Which way to run on each floor (a line) on the way down to the first well: -1 left, 1 right
        std::map<s32, s32> mDirs;
    };
    explicit ScrabPortalTask(Dash dash)
        : mDash(std::move(dash))
    {
    }
    ~ScrabPortalTask() override;
    std::string Name() const override
    {
        return "Into the bird portal past the Scrab by the wells";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // One for the portal edge, if he is off the Scrab's floors and there are two such wells
    static bool Find(const Bot& bot, s32 portalEdge, Dash& dash, std::string& why);

private:
    Dash mDash;
    // 0 to the top, 1 down, 2 floor to floor, 3 into the first well, 4 out of it, 5 chant, 6 to the other well,
    // 7 until the Scrab is far off, 8 through it, 9 to the portal and in
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mWaits = 0;
    s32 mGoes = 0;
    u32 mHeld = 0;
    std::unique_ptr<GoToTask> mGo;
};

// AO: two Scrabs on one floor that runs from screen to screen fight each other as soon as both are on the screen he is
// on (Scrab::FindScrabToFight), and leave him be meanwhile. With more than one on the floor a way leads over, the one
// on his screen is set on the next: from where it can't get at him he waits until it is a little behind the way, runs
// to the place it can't get at him on the next one's screen with it after him, and waits there while they fight. The
// Scrabanian Temple's door 7 (path 6): "Watch the Scrabs fight and when the remaining one moves to the right then run
// off to the left and onto the next screen jumping to the ledge while the Scrabs battle below."
class ScrabFightTask final : public Task
{
public:
    // A screen it can be led onto: the other Scrab there, the first cell of their floor on the way, the place on
    // that screen it can't get at, and the way there
    struct Option final
    {
        u32 mOther = 0;
        s32 mLanding = -1;
        s32 mRefuge = -1;
        std::set<s32> mWay;
        // The way runs right
        bool mRight = false;
    };
    struct Fight final
    {
        // The one after him (its entity), and the screens it can be led onto, the nearest first
        u32 mScrab = 0;
        std::vector<Option> mOptions;
    };
    explicit ScrabFightTask(Fight fight)
        : mFight(std::move(fight))
    {
    }
    ~ScrabFightTask() override;
    std::string Name() const override
    {
        return "Set Scrab#" + std::to_string(mFight.mScrab) + " on another";
    }
    // Whether the Scrab is 80 to 220 behind the landing, on its floor
    static bool BehindTheWay(s32 landingX, s32 landingY, s32 scrabX, s32 scrabY, bool right, s32 scale);
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // One for the way to `to`, if it leads over the floor of a Scrab on his screen and another is on that floor
    static bool Find(const Bot& bot, s32 to, Fight& fight);

private:
    Fight mFight;
    // The option gone for
    std::size_t mGoing = 0;
    // 0 waiting for the moment, 1 on to the place, 2 there while they fight
    s32 mPhase = 0;
    s32 mWaits = 0;
    // The Scrabs dead when he set out
    std::size_t mKilled = 0;
    Bot* mKept = nullptr;
    std::unique_ptr<GoToTask> mGo;
};

class ScrabPenTask final : public Task
{
public:
    ScrabPenTask(u32 lever, s32 feature, bool left)
        : mLever(lever)
        , mFeature(feature)
        , mLeft(left)
    {
    }
    ~ScrabPenTask() override;
    std::string Name() const override
    {
        return std::string("Shut the Scrabs in ") + (mLeft ? "left" : "right") + " of the gate";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mLever;
    s32 mFeature;
    // The side the Scrabs are to be on
    bool mLeft;
    s32 mFrames = 0;
    s32 mHold = 0;
    bool mSaid = false;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<Task> mUse;
    // AE, saving them: the Scrab taken over and walked to its side of the gate (Park). 0 not looked at, 1 to where the
    // way to the lever goes onto its floor, 2 chant, 3 walk it, 4 let it go, 5 on to the lever at a run, 6 pull at
    // once, 7 on the way, 8 done with
    bool Park(Bot& bot, const std::string& lastFailed, const NavFeature& gate, s32 at, s32 shutValue, TaskStep& out);
    bool ClimbFoot(Bot& bot, s32 at);
    static const ScrabAt* FloorScrab(Bot& bot);
    s32 mPark = 0;
    s32 mParks = 0;
    s32 mParkFrames = 0;
    s32 mParkStill = 0;
    s32 mParkLastX = 0;
    s32 mParkFrom = -1;
    s32 mParkJump = -1;
    bool mParkJumped = false;
    // (AE, saving them: mParkJump is a hop from where he stands, not a run jump)
    bool mParkHop = false;
    // (and the howl it is off at seen: waiting for him to stand, the chant over, to hop)
    bool mParkHopWait = false;
    // (AE, saving them, by the hop: the Scrab walked to the lever's end of its floor and let go there, and the hop
    // made as it walks back away from where he comes down, mParkLandX; mParkAwayFrames counts the wait for that)
    bool mParkFar = false;
    s32 mParkLandX = 0;
    s32 mParkAwayFrames = 0;
    s32 mParkTakeoff = 0;
    bool mParkLeft = false;
    bool mPullAtOnce = false;
    std::unique_ptr<GoToTask> mParkGo;
    // After the run jump, down on the Scrab's floor: 9 chant until it howls, 10 to the foot of the hoist up to the
    // lever's ledge, 11 chant there until it howls afresh, 12 up (Park). The hoist's foot and the way it is faced.
    s32 mClimbFoot = -1;
    bool mClimbLeft = false;
    s32 mFreezeFrames = 0;
    s32 mFreezePrev = -1;
    // Then, with the drills over the gate's Mudokons close to them: away from the screen by a lift and back, which puts
    // them back up (Drill::VScreenChanged). 0 not looked at, 1 down, 2 back, 3 done with.
    bool ResetDrills(Bot& bot, const NavFeature& gate, TaskStep& out);
    s32 mReset = 0;
    s32 mResetFrom = -1;
    s32 mResetTo = -1;
    std::unique_ptr<GoToTask> mResetGo;
};

// AE, saving them: into a bird portal of his on the floor of a loose Scrab that walks a beat, from a ledge over that
// floor. The portal is chanted open from the ledge, and as the Scrab walks off the other way under the ledge he hops
// down behind it and runs and jumps into the portal (VIntoBirdPortal takes a running jump from three cells off). The
// Mudanchee hub's Secret 13 (path 7, camera 7): "When the Scrab is all the way to the left, jump over him and run to the
// portal and jump in". The way the plan has (on foot to the portal, stopped and hopped in from two cells) was too slow
// for every timing ScrabWaryTask knows, and refused. Measured (build-bot/nec/w5/y3): the hop from 462,620 with the
// Scrab at 557 walking left lands at 562 23 frames later, the run takes off at 612 ten frames after, and the Scrab
// only turned at the end of its beat (487) as he was in the portal.
class ScrabPortalDashTask final : public Task
{
public:
    struct Dash final
    {
        // The portal's crossing, the ledge he waits on, the hop down from it and where it lands
        s32 mEdge = -1;
        s32 mPerch = -1;
        s32 mHop = -1;
        s32 mLand = -1;
        // Where the running jump takes off, and the way he runs
        s32 mTakeoff = 0;
        bool mLeft = false;
        s32 mPortalX = 0;
        s32 mPortalY = 0;
    };
    // Whether the crossing is one for this, and how
    static bool Find(const Bot& bot, s32 edge, Dash& dash);
    ScrabPortalDashTask(std::string name, const Dash& dash)
        : mName(std::move(name))
        , mDash(dash)
    {
    }
    ~ScrabPortalDashTask() override;
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    std::string mName;
    Dash mDash;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the ledge, 1 there (face, chant, wait for the moment), 2 hopped down, 3 at the running jump
    s32 mPhase = 0;
    s32 mChants = 0;
    s32 mWaits = 0;
};

// AO, saving them: into a bird portal of his on the floor of a Slog that keeps to it (awake, not after him: it reacts to speech
// only), from a ledge over that floor. Measured (research/sy4_hand/m28): chanted from the far end of the ledge, the portal opens
// and the Slog, angered, runs under him and parks within 13 px of where he stood, and does not move on after: then a hop off the
// lip to the floor, run held through the landing, a turn, and a running jump into the portal from 62 px before it (jumped from 5460 it also got in, but the Slog decides to chase on a tick of about 8 frames, when he is on its floor within about 65 px: in the air by then it does not): in it 30
// frames after the hop, the Slog had not started. The Stock Yards' path 4, Slog#13003 and portal 13000.
class SlogPortalDashTask final : public Task
{
public:
    SlogPortalDashTask(std::string name, u32 slog, s32 portalEdge, s32 hopEdge, s32 chant, s32 drawDown = -1, s32 drawUp = -1)
        : mName(std::move(name))
        , mSlog(slog)
        , mPortalEdge(portalEdge)
        , mHopEdge(hopEdge)
        , mChant(chant)
        , mDrawDown(drawDown)
        , mDrawUp(drawUp)
    {
    }
    ~SlogPortalDashTask() override;
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Take-off: this many px before the portal's x
    static constexpr s32 kTakeoffBefore = 62;
    // Frames from the chant's end until the Slog has calmed down
    static constexpr s32 kCalmAfterChant = 75;

private:
    std::string mName;
    u32 mSlog = 0;
    s32 mPortalEdge = -1;
    s32 mHopEdge = -1;
    // The cell the portal is chanted open from (-1: the far end of the perch's ledge)
    s32 mChant = -1;
    // The running jump down onto the Slog's floor and the one up onto the perch the hop is from, when the Slog is drawn there first (-1: none)
    s32 mDrawDown = -1;
    s32 mDrawUp = -1;
    bool mReChanted = false;
    std::unique_ptr<GoToTask> mGo;
    // -1 the two running jumps of the draw, -2 on up and the Slog to park under him there
    // 0 to the chant cell, 1 chanting, 2 waiting for the Slog to park, 3 to the lip, 4 hopped (run held), 5 at the running jump
    s32 mPhase = 0;
    s32 mChants = 0;
    s32 mParkWaits = 0;
    s32 mSteady = 0;
    s32 mLastSlogX = -100000;
    s32 mFrames = 0;
    s32 mPortalX = 0;
    s32 mFar = -1;
};

// AE, saving them: in a secret gone into by a bird portal past a Scrab (Bot::mSecretPortal), what is done with its
// Mudokons and its Fleeches that the plan has no steps for (Bot::SecretMudsStep). The Mudanchee hub's Secret 13: "Before
// you pull the lever, get 'All ya' to 'Follow me' to make the Mudokons fall into the gap ... have them follow you over the
// edge on the left. Once they're on the ground, tell them to 'Wait'".
class SecretMudsTask final : public Task
{
public:
    // the fetch's wait: true while he is to stay (a Mudokon still up on its floor, or the frames of its landing)
    static bool FetchWaits(bool up, s32 waited, s32& landed);
    enum class Mode
    {
        // From a floor over them on their screen: all o' ya, follow me, and they walk off their floor after him
        eCallDown,
        // On their floor: all o' ya, follow me, to the cell mStand past where they come onto the portal's floor, and
        // all o' ya, wait, once they are there (mWaitX, mWaitY)
        eLeadToWait,
        // The Fleeches about the way out: to mStand, away from it, and waited at (they crawl to under where he is)
        eDrawOff,
        // Followers, on his screen, with a leg ahead that they must not follow: all o' ya is not said, nor follow me: "wait", where
        // they stand and hear it
        eWaitWhereTheyStand,
        // Mudokons waiting on a floor over his, the way to the portal clear: called, and on to mStand along his floor (where they come down
        // after him)
        eFetch,
    };
    // What is said to Mudokons by the state they are in: followers get no hello and no follow me; a leg ahead they must
    // not follow (a drill at work on their way) is a "wait" to those that follow, where they stand and hear it (on his screen:
    // Mudokon::Brain_4 hears him only there); the ones waiting are called with hello and follow me, when they are wanted.
    enum class Words
    {
        eNothing,
        eWait,
        eHelloThenFollowMe,
    };
    static Words WordsFor(bool followers, bool onHisScreen, bool legTheyMustNotFollow, bool wanted);
    SecretMudsTask(Mode mode, std::vector<u32> muds, s32 stand, s32 waitX, s32 waitY)
        : mMode(mode)
        , mMuds(std::move(muds))
        , mStand(stand)
        , mWaitX(waitX)
        , mWaitY(waitY)
    {
    }
    ~SecretMudsTask() override;
    std::string Name() const override
    {
        return mMode == Mode::eCallDown ? "Secret: call its Mudokons down" : mMode == Mode::eLeadToWait ? "Secret: lead its Mudokons to wait" : mMode == Mode::eWaitWhereTheyStand ? "Secret: tell its Mudokons to wait where they stand" : mMode == Mode::eFetch ? "Secret: fetch its Mudokons down" : "Secret: draw the Fleeches off the way out";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    // All o' ya then word, facing them: true once said (step is what to do until then)
    bool Say(Bot& bot, u32 word, bool faceLeft, TaskStep& step);
    Mode mMode;
    std::vector<u32> mMuds;
    s32 mStand = -1;
    s32 mWaitX = 0;
    s32 mWaitY = 0;
    std::unique_ptr<GoToTask> mGo;
    s32 mPhase = 0;
    s32 mSay = 0;
    s32 mLanded = 0;
    s32 mSaidAt = -1000;
    s32 mFrames = 0;
};

// A way that leads over the floor of a Scrab that waits before it strikes (its attack delay), by a player's
// rule: from somewhere it can't see him (a ledge, a platform) he waits until it is so far off that he is down,
// done and out of its sight again before it could be at him, and only then goes. The floor is crossed a stint at
// a time, from one such place to the next. With an entity, that is used on the way and the nearest safe place
// made for.
class ScrabWaryTask final : public Task
{
    friend struct BotTestAccess;

public:
    // The word and the go of a floor that is not a short beat: the Scrabanian Temple's path 6's. Measured on two floors only: stints of under 100 frames, or a
    // best moment leaving less than twice the frames on the floor; the path 8's long floor (120 frames, best 612 or -75) is not it
    static bool LongFloorGo(bool tight, s32 frames, s32 atBest)
    {
        return !tight && (frames < 100 || (atBest >= 0 && atBest < 2 * frames));
    }
    static s32 FallInsteadOfHop(const NavGraph& nav, const std::vector<s32>& path, const std::vector<char>& hot);
    // Why it fails when a Scrab has given no moment for a long while and nothing else has been tried yet
    static constexpr const char* kNoMoment = "no moment the Scrab leaves for a while";
    ScrabWaryTask(std::string name, s32 goal, u32 entity, s32 value)
        : mName(std::move(name))
        , mGoal(goal)
        , mEntity(entity)
        , mValue(value)
    {
    }
    ~ScrabWaryTask() override;
    void SetSay(u32 mud)
    {
        mSayMud = mud;
    }
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Whether the way from where Abe is to a cell (or, with an entity, to where that is used from) is one for
    // this task: he is out of the Scrabs' sight now, the way leads over such a floor, and its first stint can be
    // done in the time the Scrab gives when it is at the far end of its beat
    // note: what was found, for the log
    // (chased: a crossing that is the only way on with something after him; Fleeches awake don't rule it out)
    // The cells a loose Scrab can get at him on. waitingOnly: only those of Scrabs that wait before they strike.
    static std::vector<char> Hot(const Bot& bot, bool waitingOnly = false);
    static bool BansPortalEdge(bool isAe, EdgeKind kind, s32 destX, s32 targetX);
    static bool BeatAllowsGoAnyway(bool beatDecides, s32 waits, s32 goAnywayAfter);
    static bool HurryOnTheFloor(bool isAe, bool going, s32 wentAt);
    static s32 FloorEnd(const NavGraph& nav, const NavNode& land, const std::vector<char>& hot, s32 dir);
    // (whether a chant can open this portal from where he stands: its doves are there (an idle portal seen) and he is out of their reach. Gone, no chant opens it
    // and he stands there for ever: Stock Yards 6's ledge, 600 frames of chant at the portal at 1341)
    static bool ChantOpens(const World& world, const NavGraph& nav, const NavFeature& portal, const AbeState& abe, bool half);
    // (the frames from the go to the stint's first place, the landing: the hoist down's turn and fall, measured 7)
    static const s32 kRaceDrop = 7;
    static const s32 kWordLead = 70;
    static s32 FramesToGo(s32 scrabX, bool scrabWalksLeft, bool abeRunsRight, bool moving, s32 beatEnd, s32 landingX, s32 framesToLand, s32 maxFrames);
    static bool RaceGo(s32 scrabX, bool scrabWalksLeft, bool abeRunsRight, bool moving, s32 beatEnd, s32 landingX, s32 framesToLand, s32* gapAtLanding = nullptr);
    // (the lure is offered when the stint is along a floor of several screens, a Scrab of it is known but not seen, and he stands on a ledge off that floor to come back to)
    static bool WantsLure(s32 screenChanges, s32 framesOnFloor, bool scrabSeen, bool scrabKnown, bool onALedge, s32 lureState);
    static bool Patrols(s32 motion);
    static bool StaysOnTheFloor(bool curOnIt, bool targetOnIt, bool endsInAPortalOnIt);
    static bool LeavesTheFloorOfATarget(bool targetOnItAndHeComesOntoIt, bool fromOnIt, bool toOnIt, bool byAPortal);
    // The floors the race and the lure are for: two gaps between screens at least and more frames on it than a Scrab's walk to its end and back is (Stock Yards 6's
    // lower floor: 311 to 600 frames over four screens), not a temple's floor of 46 to 108, which the walk rules time
    static constexpr s32 kLongFloorScreens = 2;
    static constexpr s32 kLongFloorFrames = 250;
    static bool UsesChase(s32 screenChanges, s32 framesOnFloor, bool scrabSeenOnHisScreen);
    static bool ShortBeat(s32 floorLength, s32 frames);
    // Where the way leads along the floor he lands on (the last place on it), not where the whole way ends: a portal's far side is another screen
    static s32 GoalOnFloor(const NavGraph& nav, const std::vector<s32>& path, const NavNode& land, s32 target);
    static bool GoMoment(const Bot& bot, const NavEdge& first, const std::vector<char>& hot, s32 goalX, std::string* note, s32 window = 22, s32 low = 0, bool turning = false);
    static bool Wanted(const Bot& bot, s32 goal, u32 entity, std::string* note = nullptr, bool chased = false);

private:
    static s32 GoAnywayAfter(const Bot& bot);
    // AO: a Scrab that walks its beat over the whole floor ahead of him gives no moment: it is teased over to his side first.
    // Hung from the ledge over its floor it sees him and runs at him; pulled up as it runs, it walks on under him and from then
    // on keeps to the floor behind him. The guide: "Drop and hang from the left edge to tease the Scrab then pull up as he
    // charges under you." (Scrabanian Temple's path 8, Secret C; the Stock Yards' path 6 is the same.) Read from the Scrab as
    // it is seen: where it is, whether it runs or is in the air.
    // 0 not begun, 1 down onto the hoist until hung, 2 hung until it runs, 3 pulling up, -1 not again (it did not work, or done)
    s32 mTease = 0;
    s32 mTeases = 0;
    bool mTeaseFace = false;
    s32 mTeaseTries = 0;
    u32 mTeaseFrom = 0;
    u32 mTeaseRunAt = 0;
    s32 mTeaseY = 0;
    u32 mTeaseId = 0;
    bool mTeaseHalf = false;
    // Whether the tease has a step to take now (out), and what is wanted of it
    bool TeaseStep(Bot& bot, TaskStep& out);
    // The Mudokon led over its floor: told "follow me" late, just before the go (see Next)
    u32 mSayMud = 0;
    bool mSaidFollow = false;
    s32 mSaidAt = 0;
    s32 mFollowSeenAt = -1;
    bool mBeatDecides = false;
    bool mChaseDecides = false;
    bool mWordNow = false;
    // AO: the lure of a Scrab that is not seen from the ledge (Stock Yards 6's lower floor of five screens, its Scrab loaded only on the camera it is on): 0 not
    // begun, 1 out along the floor to the first cell of its camera, 2 back to the ledge (the Scrab seen on his screen: it comes after him), 3 done
    s32 mLure = 0;
    s32 mLureRefuge = -1;
    s32 mLureEntry = -1;
    u32 mLureScrab = 0;
    s32 mChaseLoggedAt = -1000;
    std::unique_ptr<Task> mSay;
    // AO: his own bird portal on a floor a Scrab may be drawn onto is chanted open first (a Scrab within 75 of an idle portal scares its
    // doves for good; one that is open stays open): from where he is, out of the doves' reach. True with a step to take.
    bool OpenPortalStep(Bot& bot, const std::vector<char>& hot, TaskStep& out);
    s32 mPortalChants = 0;
    // Whether the Scrab behind him is where it leaves him the head start to go (its place against the end of its floor), for the stint's first edge
    // (when a way over its floor was last found)
    s32 mFoundAt = -1;
    struct Stint final
    {
        // The edges of the way from where he is: mFirst is the first onto the Scrab's floor (-1: none on the way)
        std::vector<s32> mPath;
        s32 mFirst = -1;
        // The cell where he is out of its sight again, or -1 when the stint ends at the thing to use
        s32 mExit = -1;
        // Where he is on that floor and how many frames in, and the frames in all
        std::vector<std::pair<s32, s32>> mAt;
        s32 mFrames = 0;
        bool mFound = false;
        // After the thing is used: the place out of its sight to make for (the one that leaves most time)
        s32 mRetreat = -1;
        // The cell it ends at, and for a lock the side it is slapped from (0: as it comes)
        s32 mTarget = -1;
        s32 mSide = 0;
        s32 mSpare = 0;
        // The edges of the stint, on to where he is out of sight again: the way that was timed
        std::set<s32> mEdges;
        // The frames from setting out until it can see him: the turn, the jump, the drop
        s32 mLead = 0;
        // The thing is used from a trap door that it opens: the cell on the Scrab's floor he comes down on (-1: no)
        s32 mDrop = -1;
        // The first cell of the Scrab's floor he is on (or drops past, into a well in it)
        s32 mOnto = -1;
        // AO: a hop off a ledge's end with floor behind it for a run-up is a running jump with the run held through the landing (research/scrab_go_plan.md, section 6): the
        // cell it is begun from (the farthest of the ledge that gives the run-up), and the cell of the floor it comes down on, a cell past the hop's
        s32 mRunUp = -1;
        s32 mRunUpLand = -1;
    };
    // The run-up of a hop: from the take-off cell the cells of its ledge behind it, up to kRunUpCells; -1 when there is none, or where the running jump would come down in the mouth of a
    // well or on no cell of the floor. land gets the cell it comes down on
    static s32 RunUpOf(const NavGraph& nav, const NavEdge& hop, const std::vector<char>& hot, s32* land);
    static constexpr s32 kRunUpCells = 2;
    // The take-off cell of a hop that cell is the run-up of (cur itself when it is none)
    static s32 RunUpBase(const NavGraph& nav, s32 cur, const std::vector<char>& hot);
    // The cells the way goes on at a run past the landing of the running jump, and the least that takes (a run stops within three)
    static s32 RunOnAfter(const NavGraph& nav, const std::vector<s32>& path, s32 land, bool left);
    static constexpr s32 kRunOnCells = 4;

    // best: as it would be with the Scrabs at the ends of their beats that suit best
    // face: the way he has to face to use the thing (-1 left, 1 right, 0 any)
    // drop: the cell he falls to when the thing is used (-1: he stays where he uses it)
    static Stint Plan(const Bot& bot, s32 cur, s32 target, bool use, s32 face, s32 drop, const std::vector<char>& hot, bool best, const NavGraph::EdgeCost* all = nullptr);
    // One way, with some edges left out. Plan tries again without the stint of a way whose first stint can't be done
    // in time even at the best moment: the way with the least of the Scrab's floor may lead through its beat.
    static Stint PlanOnce(const Bot& bot, s32 cur, s32 target, bool use, s32 face, s32 drop, const std::vector<char>& hot, bool best, const std::set<s32>& banned, const NavGraph::EdgeCost* allCost = nullptr);
    // The same for a cell or for an entity, which may have two sides to use it from: the one that leaves most time
    static Stint PlanFor(const Bot& bot, s32 cur, s32 goal, const Entity* entity, const std::vector<char>& hot, bool best);
    static std::vector<Domain::LooseScrab> Scrabs(const World& world, bool waitingOnly = false);
    // The frames to spare with the Scrabs where they are (negative: not enough), or with each put at the end
    // of its beat that suits best
    // note: where the Scrab is and where it is taken to be by then, for the log
    // beatKnown: whether every Scrab that counts has been seen to walk its beat from end to end
    static s32 Spare(const Bot& bot, const Stint& stint, const std::vector<char>& hot, bool best, std::string* note = nullptr, bool* beatKnown = nullptr);

    std::string mName;
    s32 mGoal;
    u32 mEntity;
    s32 mValue;
    bool mUsed = false;
    s32 mWaits = 0;
    // (the most to spare seen while waiting: gone for anyway only at a moment that near it)
    s32 mBestSpare = -100000;
    bool mSaidAnyway = false;
    bool mSaid = false;
    u32 mWentAt = 0;
    s32 mRetreat = -1;
    // AO: the Scrab under the ledge he waits on, as last looked at (its id, the frame, its motion), and the frame it was
    // first seen in its turn at the end of its beat there (0: not seen from its start)
    u32 mTurnScrab = 0;
    u32 mTurnLook = 0;
    s32 mTurnMotion = -1;
    u32 mTurnFrom = 0;
    // The bot it has told to keep to the stint's edges
    Bot* mKept = nullptr;
    // On the way to where a stint starts from, kept to the edges that are out of the Scrabs' sight
    bool mPrefix = false;
    s32 mPrefixFails = 0;
    s32 mDepth = 0;
    // The teleporter by the landing was gone for once (see Next)
    bool mTeleTried = false;
    s32 mTeleDrop = -1;
    s32 mTeleHeld = 0;
    s32 mTeleLand = -1;
    s32 mTeleOut = -1;
    std::set<s32> mTeleFirst;
    std::set<s32> mTeleOn;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<Task> mUse;
};

// Stood in an invisible zone until the flying Slig that is about has gone by and is behind him, going away
class HideTask final : public Task
{
public:
    std::string Name() const override
    {
        return "Keep out of the flying Slig's sight";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    s32 mFrames = 0;
    s32 mClear = 0;
    // A flying Slig that never leaves the screen: out at a run instead, into a well on the floor of the next thing
    // to do (in one he can't be hurt, from the jump in until he is down again where it throws him out), and from
    // there to the thing. 0: not yet; 1: to the well; 2: into it; 3: in it; 4: the thing. And before the run: 5:
    // to the last cell out of sight; 6: there, until the flying Slig is where a call stops it over its upper run;
    // 7: called, until it hangs still. After 1, 8: at the well until its grenade is in the air.
    s32 mDash = 0;
    s32 mDashWell = -1;
    u32 mDashEntity = 0;
    s32 mDashFrames = 0;
    s32 mDashPresses = 0;
    // Before the run (5 to 7, see HideTask::Next): the last cell of the way that is still out of sight, where the
    // well throws him out, how often he has called, how long the flying Slig has hung still, and how long he has
    // stood at the well for its grenade
    s32 mCallSpot = -1;
    s32 mDashOut = -1;
    s32 mCalls = 0;
    s32 mCallFrames = 0;
    s32 mHung = 0;
    s32 mAtWell = 0;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<Task> mUse;
};

// Off the floor of a Slog that is after him, by the nearest way that leads away from it. Coming down next to one,
// the run starts in the air: with the way held as he lands he runs at once, and the landing is nine frames
// shorter (measured in the Mudanchee trial: the Slog has him on the hoist otherwise).
class SlogFleeTask final : public Task
{
public:
    SlogFleeTask(s32 refuge, bool left, s32 fromX, s32 jumpEdge = -1)
        : mRefuge(refuge)
        , mLeft(left)
        , mFromX(fromX)
        , mJumpEdge(jumpEdge)
    {
    }
    std::string Name() const override
    {
        return "Off the Slog's floor";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The running jump at a ledge is taken out of the run he is in while its take-off is still ahead, however little: the
    // pilot asks for the hop over the last stretch, and the run looks for it at each cell it reaches (Abe's run loop, both
    // games). Past the take-off it is the way there from a stand. (Only from more than a cell short of it, a Slog that
    // was seen a frame or two later had him stop under the ledge: let go of, the run slid out past the take-off.)
    static bool JumpsFromRun(Move move, s32 toTakeoff);

private:
    s32 mRefuge = -1;
    bool mLeft = false;
    // Where on its floor the way off starts
    s32 mFromX = 0;
    // The way off is a running jump at a ledge (-1: not): taken out of the run, and the run is not stopped first
    s32 mJumpEdge = -1;
    bool mJumped = false;
    // AO: the well at the refuge he goes into there (an edge), and whether he has (SlogRefuge's wells)
    s32 mWellEdge = -1;
    bool mInWell = false;
public:
    void SetWell(s32 edge)
    {
        mWellEdge = edge;
    }
private:
    s32 mHeld = 0;
    // The way off is a teleporter set off by a foot switch: -1 not looked at yet, 1 run over without a stop
    s32 mThrough = -1;
    std::unique_ptr<GoToTask> mGo;
};

// Slogs gathering behind a gate on Abe's floor that will open (the Mudanchee trial: a spawner behind three timed
// doors), and a Slig on another floor of his screen with a teleporter that brings it to his: Abe stands behind
// where it comes out, takes it over, runs it to the teleporter and stands it in front of him, facing the gate. It
// shoots what comes out, in bursts (held, the recoil walks it back into Abe, who is then in front of the gun),
// and is burst when no more come.
class SlogGuardTask final : public Task
{
public:
    struct Setup final
    {
        s32 mSligX = 0;
        s32 mSligY = 0;
        // Where on the Slig's floor its teleporter takes it, and where on Abe's floor it comes out
        s32 mPlateX = 0;
        s32 mArriveX = 0;
        // 1: the Slogs come from the right
        s32 mSide = 1;
        // The cell Abe chants from
        s32 mStand = -1;
    };
    static bool Find(const Bot& bot, Setup& setup);
    explicit SlogGuardTask(const Setup& setup)
        : mSetup(setup)
    {
    }
    std::string Name() const override
    {
        return "Hold the Slogs off with a Slig";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    Setup mSetup;
    std::unique_ptr<GoToTask> mGo;
    // 0 to the place, 1 chanting, 2 the Slig to its teleporter, 3 to its post, 4 on guard, 5 bursting it
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mQuiet = 0;
    s32 mShot = 0;
    // Slogs seen to come out of the spawner, and how many stood at it the last time he looked
    s32 mCameOut = 0;
    s32 mAtSpawner = -1;
    // Frames waited for Abe to be himself again after the Slig burst
    s32 mBack = 0;
};

// Slogs that run Abe down from a floor he can't get at them on: stand where they come down to him, run back
// past the electric walls on his own floor and throw the lever that turns those on behind him
class SlogTrapTask final : public Task
{
public:
    struct Setup final
    {
        u32 mLever = 0;
        s32 mSwitch = 0;
        // The walls' extent, and the floor they are on
        s32 mX1 = 0;
        s32 mX2 = 0;
        s32 mY = 0;
        // -1: the lever is to the left of the walls, so the Slogs are lured on the right
        s32 mLeverSide = 0;
    };
    // The walls and lever on the floor at y that would do, if there are any
    static bool Find(const NavGraph& nav, const World& world, s32 y, bool half, Setup& setup);
    // A Slog that is on Abe's floor, or on its way down to it
    static bool Coming(const World& world, s32 abeY);
    static bool AnyAwake(const World& world);

    explicit SlogTrapTask(const Setup& setup)
        : mSetup(setup)
    {
    }
    std::string Name() const override
    {
        return "Trap the Slogs";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    Setup mSetup;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<UseTask> mUse;
    // 0 to the lure spot, 1 luring, 2 to the lever, 3 watching them fry, 4 and 5 walls off again
    s32 mPhase = 0;
    s32 mWaits = 0;
    s32 mCells = 2;
    s32 mRounds = 0;
};

// Leave the path by one of the nav graph's exits
class ExitTask final : public Task
{
public:
    explicit ExitTask(s32 exitIdx)
        : mExit(exitIdx)
    {
    }
    std::string Name() const override
    {
        return "Exit " + std::to_string(mExit);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    s32 ExitIndex() const
    {
        return mExit;
    }

private:
    s32 mExit;
    std::unique_ptr<GoToTask> mGo;
    bool mArrived = false;
    s32 mTries = 0;
    s32 mGhostWaits = 0;
    // A bird portal: the way to where it is chanted open from, and the chants made
    std::unique_ptr<GoToTask> mPortalGo;
    bool mAtChant = false;
    s32 mPortalChants = 0;
    // (AO: a bird portal gone into at a running jump from three cells off: stepped back a cell for its run up)
    bool mPortalRunUp = false;
    s32 mStartPath = -1;
    s32 mStartLevel = -1;
};

// AO: the cells and the timings of the web Paramites' ambush on a foot switch's rocks (Bot.cpp's PlateAmbushTask)
struct PlateAmbushRules final
{
    // A runner's speed a frame, the first rock's fall, his roll onto the switch, and the frames ahead looked at
    static constexpr s32 kRunnerStep = 7;
    static constexpr s32 kFall = 16;
    static constexpr s32 kRoll = 4;
    static constexpr s32 kLook = 24;
    struct Cells final
    {
        // The last cell of the webs' screen on the way out
        s32 mEdgeX = 0;
        // The first rock's middle
        s32 mRockX = 0;
        // Where he runs to before the roll into the barrier's tunnel, and the tunnel
        s32 mRunX = 0;
        s32 mTunnelX = 0;
        // The furthest distance from the first rock, of the nearest runner, at which the roll onto the switch is begun
        s32 mRollAt = 0;
    };
    static Cells CellsOf(const NavGraph& nav, const std::vector<Entity>& entities, s32 backNode, s32 pastNode, s32 onNode, s32 dir);
    static bool RollNow(const std::vector<ParamiteAt>& paramites, s32 abeY, const Cells& c, s32 dir);
    static bool Cue(const std::vector<ParamiteAt>& paramites, s32 abeY);
};

} // namespace Bot
