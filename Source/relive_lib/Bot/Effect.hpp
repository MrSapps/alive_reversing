#pragma once

#include "GameView.hpp"
#include "World.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace Bot {

// What a press of the pad is meant to do in the game, checked against what the world view reads after it: pressing a key is
// not taken for its effect. (An AO Slig taken over says "look out" only with the key still held at the end of its speak
// motion: held for 2 frames it was never said, and the Mudokons never ducked.)
enum class EffectKind : u8
{
    eSay,      // a speak key: the word it says, by whoever the pad drives (World::mSaid)
    eChant,    // the chant key, Abe driven: he chants (AbeState::mChanting)
    eLeave,    // the chant key, in what he has taken over: he is back in himself (World::mControlled)
    eLever,    // the action key, Abe stood at a lever and facing it: its switch is as the lever sets it (World::mSwitches)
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

    // The word a speak key says for whoever the pad drives: false if it says nothing that is checked (AE's Abe's slap key,
    // which is a slap at anyone in front of him, a Paramite's key 5). word Word::eNone: any of who's words.
    static bool KeyWord(bool isAe, Speaker who, u32 bits, Word& word);
    // The lever (an Entity of EntityKind::eLever) Abe stood at x,y facing that way pulls with the action key, or null
    static const Entity* LeverAt(const World& world, s32 x, s32 y, bool facingLeft, bool half);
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

} // namespace Bot
