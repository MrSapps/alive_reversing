#pragma once
#include "../TaskBase.hpp"
#include "FlierBomb.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Take over a Glukkon (from the cell mFrom, unless he is in one already), walk it into a voice lock's box and say
// what the lock wants said: "Hey" to its "Hey", "Do it" to its "What?" (GlukkonSwitch). He stays in the Glukkon.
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

} // namespace BotAe
