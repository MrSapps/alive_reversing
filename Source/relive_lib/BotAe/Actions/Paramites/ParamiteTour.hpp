#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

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

} // namespace BotAe
