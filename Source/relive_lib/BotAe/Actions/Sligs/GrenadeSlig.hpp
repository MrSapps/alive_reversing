#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// A grenade from a boom machine thrown at a Slig he can't take over (Domain::GrenadeTargets): to a cell to throw
// from, there until the Slig is where the grenade will go off, thrown, and down on his knees until it has (who
// stands by a blast is thrown over, and that is heard).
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

} // namespace BotAe
