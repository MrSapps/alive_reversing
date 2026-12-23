#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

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

} // namespace BotAe
