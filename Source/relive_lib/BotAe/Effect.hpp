#pragma once

#include "GameView.hpp"
#include "World.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace BotAe {

// What a press of the pad is meant to do in the game, checked against what the world view reads after it: pressing a key is
// not taken for its effect. (An AO Slig taken over says "look out" only with the key still held at the end of its speak
// motion: held for 2 frames it was never said, and the Mudokons never ducked.)
enum class EffectKind : u8
{
    eSay,      // a speak key: the word it says, by whoever the pad drives (World::mSaid)
    eChant,    // the chant key, Abe driven: he chants (AbeState::mChanting)
    eLeave,    // the chant key, in what he has taken over: he is back in himself (World::mControlled)
    eLever,    // the action key, Abe (or the Slig taken over) stood at a lever and facing it: its switch is as the lever sets
               // it (World::mSwitches)
    eThrow,    // the throw key, Abe driven with something to throw: one fewer in his hand (World::mRocks)
    eShoot,    // the throw key, a Slig on foot driven: it is in its shoot motion (SligAt::mShooting)
    ePickUp,   // the action key, a rock or bone at his feet: one more in his hand (World::mRocks)
    eUse,      // the action key, at nothing else checked: he goes into a use (AbeState::mThrough not none: a wheel, a
               // machine, a hand stone, a slap at a UXB...); with nothing there AE's Abe shrugs
    eDisarm,   // the action key by a UXB that is on: it goes off (UxbAt::mOff)
    eSlapLock, // AE's slap key facing a slap lock that is whole: it is broken (World::mLocksIntact)
    eEnter,    // up or down from standing, crouched, hanging or on a lift's rope: a door, well, hoist or lift taken (mThrough),
               // a crouch or a stand, off the ledge, or the lift moving
};

const char* EffectName(EffectKind kind);

// One press and what is to come of it
struct Expect final
{
    EffectKind mKind = EffectKind::eSay;
    Speaker mSpeaker = Speaker::eNone;
    // (eSay) the word; Word::eNone: any word of mSpeaker's
    Word mWord = Word::eNone;
    // The first frame the key was down, and the last
    u32 mPressed = 0;
    u32 mHeld = 0;
    // (eLever) the lever, its switch, that switch's value when the key went down, and how the lever sets it (Entity::mOp)
    u32 mEntity = 0;
    s32 mSwitch = 0;
    s32 mFrom = 0;
    s32 mOp = 0;
    // (eThrow, ePickUp) how many were in his hand; (eEnter) the keys, his move and his height when pressed; (eDisarm, eSlapLock)
    // where the thing is / the lock's entity in mEntity
    s32 mFromCount = 0;
    u32 mKeys = 0;
    Move mFromMove = Move::eIdle;
    s32 mFromY = 0;
    s32 mX = 0;
    s32 mY = 0;
    // Who pressed it (Bot: the task or reflex whose step it was, 0: none)
    std::uintptr_t mBy = 0;

    std::string Text() const;
};

// The presses not yet seen to have done what they were meant to. Fed every frame (Bot::Update) with the world as read and the
// buttons that go in: what has come in is let go, what has not come by its time is given back as failed (a silent failure: the
// game did not do it). Back at an earlier frame (a restore) all are let go: those presses never happened.
class EffectCheck final
{
public:
    // Frames after the key was last held within which its effect is to be seen. AO's Slig says its word at the end of its
    // speak motion (Motion_18_GameSpeak), AE's Glukkon a few frames into its; a lever's switch changes as the pull's
    // animation gets to it.
    static constexpr u32 kSayFrames = 40;
    static constexpr u32 kChantFrames = 20;
    static constexpr u32 kLeaveFrames = 90;
    static constexpr u32 kLeverFrames = 60;
    static constexpr u32 kThrowFrames = 40;
    static constexpr u32 kShootFrames = 20;
    static constexpr u32 kUseFrames = 40;
    static constexpr u32 kEnterFrames = 30;
    // The window of e's kind
    static u32 Within(EffectKind kind);

    // The word a speak key says for whoever the pad drives: false if it says nothing that is checked (AE's Abe's slap key,
    // which is a slap at anyone in front of him, a Paramite's key 5). word Word::eNone: any of who's words.
    static bool KeyWord(bool isAe, Speaker who, u32 bits, Word& word);
    // The lever (an Entity of EntityKind::eLever) Abe stood at x,y facing that way pulls with the action key, or null
    static const Entity* LeverAt(const World& world, s32 x, s32 y, bool facingLeft, bool half, EntityKind kind = EntityKind::eLever);
    // A rock or bone lying where he stands, to be picked up
    static bool ThrowableAtFeet(const World& world, s32 x, s32 y, bool half);
    // The UXB that is on within reach of his action key from x,y (null: none)
    static const UxbAt* UxbAt_(const World& world, s32 x, s32 y, bool half);
    // Whether what e expects has come, as the world is now
    static bool Met(const Expect& e, const AbeState& abe, const World& world);

    // Every frame, with the game as read this frame and the buttons that go in on it. failed gets what has not come in time.
    // by: who the buttons are for (Expect::mBy). met (if given) gets what came in this frame.
    void Frame(bool isAe, const AbeState& abe, const World& world, u32 bits, std::vector<Expect>& failed, std::uintptr_t by = 0, std::vector<Expect>* met = nullptr);
    const std::vector<Expect>& Open() const
    {
        return mOpen;
    }
    // Over the run: presses whose effect came, and that did not
    s32 mMet = 0;
    s32 mFailed = 0;

private:
    void Hold(const Expect& e, u32 frame);
    std::vector<Expect> mOpen;
    u32 mPrevBits = 0;
    u32 mLast = 0;
};

} // namespace BotAe
