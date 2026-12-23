#pragma once
#include "../TaskBase.hpp"
#include "../Mudokons/Recruit.hpp"
#include "../Use/Use.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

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
    // What the Slig that is to drop onto a floor asks DropClear: in AE the flying Sligs over where it lands (for the first 900 waits, after which the
    // caller gives up on them) and the short-beat Slig just turned away are asked of, whatever the profile or the level: they are facts of the game
    // (a Slig shoots 30 frames after it sees one, Slig::RespondToEnemyOrPatrol), not of saving Mudokons.
    static bool DropIsClear(const NavGraph& nav, const World& world, const NavNode& to, bool left, bool isAe, s32 dropWaits)
    {
        return DropClear(nav, world, to.mX, to.mY, to.mHalf, left, isAe && dropWaits < 900, isAe);
    }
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
    // Whether the switch of the spawner a Slig comes out of is on, as the game has it (not as a gate it also opened for good, World::mGatesGone, says): a Slig
    // taken for called while its dead one's gate was open was never called again, "no Slig came" 30 times (Zulag 4's path 19)
    static bool SpawnerSwitchOn(const World& world, s32 id)
    {
        return world.Switch(id, true) != 0;
    }
    // The Slig is gone: the lock open is the first result, the Sligs it was to kill gone the second. One alive is a failure that says who, so the plan calls the next Slig.
    TaskStep LostResult(const World& world, bool open) const
    {
        const std::vector<u32> alive = KillsAlive(world, mKill);
        if (open && alive.empty())
        {
            return TaskStep::Done();
        }
        return TaskStep::Failed(open ? "the Slig was gone with Slig#" + std::to_string(alive[0]) + " it was to kill alive" : "the Slig was lost before the lock opened");
    }
    // The Sligs the action is to kill that are still alive: the lock open is its first result, they gone the second
    static std::vector<u32> KillsAlive(const World& world, const std::vector<u32>& kill)
    {
        std::vector<u32> alive;
        for (u32 id : kill)
        {
            const Entity* e = world.Find(id);
            if (e && !e->mGone && world.mFleechKilled.count(id) == 0)
            {
                alive.push_back(id);
            }
        }
        return alive;
    }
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

} // namespace BotAe
