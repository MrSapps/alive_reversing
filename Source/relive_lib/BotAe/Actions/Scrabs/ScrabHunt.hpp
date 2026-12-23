#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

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

} // namespace BotAe
