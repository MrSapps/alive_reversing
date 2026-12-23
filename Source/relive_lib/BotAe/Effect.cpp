#include "Effect.hpp"

#include <cstdlib>

namespace BotAe {

const char* WordName(Word word)
{
    switch (word)
    {
        case Word::eNone: return "nothing";
        case Word::eHello: return "hello";
        case Word::eFollowMe: return "follow me";
        case Word::eWait: return "wait";
        case Word::eAnger: return "anger";
        case Word::eWork: return "work";
        case Word::eAllYa: return "all o' ya";
        case Word::eStopIt: return "stop it";
        case Word::eSorry: return "sorry";
        case Word::eWhistleHigh: return "whistle high";
        case Word::eWhistleLow: return "whistle low";
        case Word::eLaugh: return "laugh";
        case Word::eFart: return "fart";
        case Word::eSligHi: return "hi";
        case Word::eSligHereBoy: return "here boy";
        case Word::eSligFreeze: return "freeze";
        case Word::eSligGetEm: return "get 'im";
        case Word::eSligLaugh: return "laugh";
        case Word::eSligBS: return "bs";
        case Word::eSligBS2: return "bs2";
        case Word::eSligLookOut: return "look out";
        case Word::eGlukkonHey: return "hey";
        case Word::eGlukkonDoIt: return "do it";
        case Word::eGlukkonStayHere: return "stay here";
        case Word::eGlukkonCommere: return "commere";
        case Word::eGlukkonAllOYa: return "all o' ya";
        case Word::eGlukkonHeh: return "heh";
        case Word::eGlukkonHelp: return "help";
        case Word::eGlukkonLaugh: return "laugh";
        case Word::eGlukkonKillEm: return "kill 'em";
        case Word::eGlukkonWhat: return "what";
        case Word::eParamite: return "a Paramite's word";
        case Word::eScrab: return "a Scrab's word";
        case Word::eOther: return "other";
    }
    return "?";
}

const char* SpeakerName(Speaker who)
{
    switch (who)
    {
        case Speaker::eNone: return "no one";
        case Speaker::eAbe: return "Abe";
        case Speaker::eSlig: return "the Slig";
        case Speaker::eGlukkon: return "the Glukkon";
        case Speaker::eParamite: return "the Paramite";
        case Speaker::eScrab: return "the Scrab";
    }
    return "?";
}

const char* EffectName(EffectKind kind)
{
    switch (kind)
    {
        case EffectKind::eSay: return "say";
        case EffectKind::eChant: return "chant";
        case EffectKind::eLeave: return "leave";
        case EffectKind::eLever: return "lever";
        case EffectKind::eThrow: return "throw";
        case EffectKind::eShoot: return "shoot";
        case EffectKind::ePickUp: return "pick up";
        case EffectKind::eUse: return "use";
        case EffectKind::eDisarm: return "disarm";
        case EffectKind::eSlapLock: return "slap lock";
        case EffectKind::eEnter: return "enter";
    }
    return "?";
}

std::string Expect::Text() const
{
    const std::string when = " (keys " + std::to_string(mPressed) + ".." + std::to_string(mHeld) + ")";
    switch (mKind)
    {
        case EffectKind::eSay:
            return std::string(SpeakerName(mSpeaker)) + " said nothing" + (mWord == Word::eNone ? std::string() : std::string(" for \"") + WordName(mWord) + "\"") + when;
        case EffectKind::eChant:
            return "Abe did not chant" + when;
        case EffectKind::eLeave:
            return std::string(SpeakerName(mSpeaker)) + " was not left by the chant" + when;
        case EffectKind::eLever:
            return "Lever#" + std::to_string(mEntity) + " left switch " + std::to_string(mSwitch) + " at " + std::to_string(mFrom) + when;
        case EffectKind::eThrow:
            return "nothing left his hand (" + std::to_string(mFromCount) + " in it)" + when;
        case EffectKind::eShoot:
            return "the Slig did not shoot" + when;
        case EffectKind::ePickUp:
            return "nothing was picked up (" + std::to_string(mFromCount) + " in his hand)" + when;
        case EffectKind::eUse:
            return "he used nothing" + when;
        case EffectKind::eDisarm:
            return "the UXB at " + std::to_string(mX) + "," + std::to_string(mY) + " stayed on" + when;
        case EffectKind::eSlapLock:
            return "SlapLock#" + std::to_string(mEntity) + " stayed whole" + when;
        case EffectKind::eEnter:
            return std::string(mKeys & Btn::eUp ? "up" : "down") + " from " + MoveName(mFromMove) + " took him into nothing" + when;
    }
    return "?";
}

static const u32 kSpeakKeys = Btn::eSpeak1 | Btn::eSpeak2 | Btn::eSpeak3 | Btn::eSpeak4 | Btn::eSpeak5 | Btn::eSpeak6 | Btn::eSpeak7 | Btn::eSpeak8;

bool EffectCheck::KeyWord(bool isAe, Speaker who, u32 bits, Word& word)
{
    bits &= kSpeakKeys;
    if (bits == 0 || who == Speaker::eNone)
    {
        return false;
    }
    s32 key = 0;
    for (s32 k = 0; k < 8; k++)
    {
        if (bits & (static_cast<u32>(Btn::eSpeak1) << k))
        {
            key = key == 0 ? k + 1 : -1;
        }
    }
    // (AO: the pad's speak keys are AE's, made into AO's shoulder button and face button by AO's Input.cpp
    // (ConvertAEGamespeakAEtoAOGamespeak): key 3 is L1 + crouch, which is AO's GameSpeak4, and key 4 L1 + throw, its GameSpeak3)
    static const Word kAoAbe[8] = {Word::eHello, Word::eFollowMe, Word::eWait, Word::eAnger, Word::eWhistleLow, Word::eWhistleHigh, Word::eFart, Word::eLaugh};
    static const Word kAoSlig[8] = {Word::eSligHi, Word::eSligHereBoy, Word::eSligGetEm, Word::eSligFreeze, Word::eSligBS2, Word::eSligBS, Word::eSligLookOut, Word::eSligLaugh};
    // (5: a slap at whoever is in front of him, else anger)
    static const Word kAeAbe[8] = {Word::eHello, Word::eFollowMe, Word::eWait, Word::eWork, Word::eNone, Word::eAllYa, Word::eSorry, Word::eStopIt};
    static const Word kSlig[8] = {Word::eSligHi, Word::eSligHereBoy, Word::eSligFreeze, Word::eSligGetEm, Word::eSligBS2, Word::eSligBS, Word::eSligLookOut, Word::eSligLaugh};
    static const Word kGlukkon[8] = {Word::eGlukkonHey, Word::eGlukkonCommere, Word::eGlukkonStayHere, Word::eGlukkonDoIt, Word::eGlukkonKillEm, Word::eGlukkonAllOYa, Word::eGlukkonHelp, Word::eGlukkonLaugh};
    const Word* table = who == Speaker::eAbe ? (isAe ? kAeAbe : kAoAbe) : who == Speaker::eSlig ? (isAe ? kSlig : kAoSlig) : who == Speaker::eGlukkon && isAe ? kGlukkon : nullptr;
    if (key < 0)
    {
        // (keys together: whichever the game takes first, a word of theirs)
        word = Word::eNone;
        return table != nullptr || who == Speaker::eParamite || who == Speaker::eScrab;
    }
    if (table)
    {
        word = table[key - 1];
        return word != Word::eNone;
    }
    word = Word::eNone;
    if (who == Speaker::eParamite)
    {
        return key <= 4 || key == 6;
    }
    return who == Speaker::eScrab && key <= 2;
}

u32 EffectCheck::Within(EffectKind kind)
{
    switch (kind)
    {
        case EffectKind::eSay: return kSayFrames;
        case EffectKind::eChant: return kChantFrames;
        case EffectKind::eLeave: return kLeaveFrames;
        case EffectKind::eLever: return kLeverFrames;
        case EffectKind::eThrow: return kThrowFrames;
        case EffectKind::eShoot: return kShootFrames;
        case EffectKind::ePickUp:
        case EffectKind::eUse:
        case EffectKind::eDisarm:
        case EffectKind::eSlapLock:
            return kUseFrames;
        case EffectKind::eEnter: return kEnterFrames;
    }
    return kSayFrames;
}

bool EffectCheck::ThrowableAtFeet(const World& world, s32 x, s32 y, bool half)
{
    const s32 cell = half ? 12 : 25;
    for (const std::vector<RockAt>* list : {&world.mRocksDown, &world.mBones})
    {
        for (const RockAt& r : *list)
        {
            if (r.mHalf == half && std::abs(r.mX - x) <= cell && std::abs(r.mY - y) <= 20)
            {
                return true;
            }
        }
    }
    return false;
}

const UxbAt* EffectCheck::UxbAt_(const World& world, s32 x, s32 y, bool half)
{
    const s32 cell = half ? 12 : 25;
    for (const UxbAt& u : world.mUxbs)
    {
        if (!u.mOff && u.mHalf == half && std::abs(u.mX - x) <= cell + cell / 2 && std::abs(u.mY - y) <= 20)
        {
            return &u;
        }
    }
    return nullptr;
}

const Entity* EffectCheck::LeverAt(const World& world, s32 x, s32 y, bool facingLeft, bool half, EntityKind kind)
{
    // (both games look for the lever a grid cell in front of him, from a lever TLV he stands in)
    const s32 cell = half ? 12 : 25;
    const s32 front = x + (facingLeft ? -cell : cell);
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == kind && e.mHalf == half && x >= e.mX1 - cell && x <= e.mX2 + cell && front >= e.mX1 - cell / 2 && front <= e.mX2 + cell / 2 &&
            y >= e.mY1 - 10 && y <= e.mY2 + 10)
        {
            return &e;
        }
    }
    return nullptr;
}

bool EffectCheck::Met(const Expect& e, const AbeState& abe, const World& world)
{
    switch (e.mKind)
    {
        case EffectKind::eSay:
            return world.SaidSince(e.mPressed, e.mWord, e.mSpeaker);
        case EffectKind::eChant:
            return abe.mChanting;
        case EffectKind::eLeave:
            return world.mControlled == Speaker::eAbe;
        case EffectKind::eLever:
        {
            const s32 now = world.Switch(e.mSwitch, true);
            return e.mOp == 0 ? now != 0 : e.mOp == 1 ? now == 0 : now != e.mFrom;
        }
        case EffectKind::eThrow:
            return world.mRocks < e.mFromCount;
        case EffectKind::eShoot:
            for (const SligAt& s : world.mSligs)
            {
                if (s.mPossessed && s.mShooting)
                {
                    return true;
                }
            }
            return false;
        case EffectKind::ePickUp:
            return world.mRocks > e.mFromCount;
        case EffectKind::eUse:
            return abe.mThrough != Through::eNone;
        case EffectKind::eDisarm:
            // (he used something else there, a lever by it: that was the press's doing)
            if (abe.mThrough != Through::eNone && abe.mThrough != Through::eSlap)
            {
                return true;
            }
            for (const UxbAt& u : world.mUxbs)
            {
                if (u.mX == e.mX && u.mY == e.mY)
                {
                    return u.mOff;
                }
            }
            // (gone: blown up, or off the path)
            return true;
        case EffectKind::eSlapLock:
            return world.mLocksIntact.count(e.mEntity) == 0;
        case EffectKind::eEnter:
            if (abe.mThrough != Through::eNone || abe.mTransition)
            {
                return true;
            }
            switch (e.mFromMove)
            {
                case Move::eIdle:
                    // (down: a crouch; up with nothing there is nothing)
                    return (e.mKeys & Btn::eDown) != 0 && abe.mMove == Move::eCrouch;
                case Move::eCrouch:
                    return (e.mKeys & Btn::eUp) != 0 && abe.mMove != Move::eCrouch;
                case Move::eHang:
                    return abe.mMove != Move::eHang;
                case Move::eLiftIdle:
                    return abe.mY != e.mFromY || abe.mMove != Move::eLiftIdle;
                default:
                    return true;
            }
    }
    return true;
}

void EffectCheck::Hold(const Expect& e, u32 frame)
{
    for (Expect& open : mOpen)
    {
        if (open.mKind == e.mKind && open.mSpeaker == e.mSpeaker && open.mWord == e.mWord && open.mEntity == e.mEntity)
        {
            open.mHeld = frame;
            open.mBy = e.mBy;
            return;
        }
    }
    mOpen.push_back(e);
}

void EffectCheck::Frame(bool isAe, const AbeState& abe, const World& world, u32 bits, std::vector<Expect>& failed, std::uintptr_t by, std::vector<Expect>* met)
{
    const u32 frame = abe.mFrame;
    if (frame < mLast)
    {
        mOpen.clear();
        mPrevBits = 0;
    }
    mLast = frame;
    // (dead: what he pressed was cut short by what killed him, which the death itself answers for)
    if (abe.mValid && abe.mMove == Move::eDead)
    {
        mOpen.clear();
    }
    for (std::size_t i = 0; i < mOpen.size();)
    {
        const Expect& e = mOpen[i];
        const u32 within = Within(e.mKind);
        if (Met(e, abe, world))
        {
            mMet++;
            if (met)
            {
                met->push_back(e);
            }
            mOpen.erase(mOpen.begin() + static_cast<std::ptrdiff_t>(i));
        }
        else if (frame > e.mHeld + within)
        {
            mFailed++;
            failed.push_back(e);
            mOpen.erase(mOpen.begin() + static_cast<std::ptrdiff_t>(i));
        }
        else
        {
            i++;
        }
    }
    const u32 down = bits & ~mPrevBits;
    mPrevBits = bits;
    if (!abe.mValid || abe.mMove == Move::eDead)
    {
        return;
    }
    // A key newly down opens what it is meant to do; held on, it keeps what it opened from running out
    auto press = [&](Expect e, bool newly)
    {
        e.mPressed = frame;
        e.mHeld = frame;
        e.mBy = by;
        if (newly)
        {
            Hold(e, frame);
            return;
        }
        for (Expect& open : mOpen)
        {
            if (open.mKind == e.mKind && open.mSpeaker == e.mSpeaker && open.mWord == e.mWord && open.mEntity == e.mEntity)
            {
                open.mHeld = frame;
                open.mBy = by;
            }
        }
    };
    Word word = Word::eNone;
    if ((bits & kSpeakKeys) != 0 && KeyWord(isAe, world.mControlled, bits, word))
    {
        Expect e;
        e.mKind = EffectKind::eSay;
        e.mSpeaker = world.mControlled;
        e.mWord = word;
        press(e, (down & kSpeakKeys) != 0);
    }
    if ((bits & Btn::eChant) != 0 && world.mControlled != Speaker::eNone && world.mControlled != Speaker::eElum)
    {
        Expect e;
        e.mKind = world.mControlled == Speaker::eAbe ? EffectKind::eChant : EffectKind::eLeave;
        e.mSpeaker = world.mControlled;
        press(e, (down & Btn::eChant) != 0);
    }
    const bool abeDriven = world.mControlled == Speaker::eAbe && !abe.mRiding && !abe.mTransition;
    const SligAt* slig = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        slig = s.mPossessed ? &s : slig;
    }
    // (a lever pulled by Abe, or by the Slig taken over: from where the one driven stands)
    const bool sligDriven = world.mControlled == Speaker::eSlig && slig && !world.mFlown.mLive;
    const Entity* lever = nullptr;
    if ((down & Btn::eAction) != 0 && abeDriven && abe.mMove == Move::eIdle)
    {
        lever = LeverAt(world, abe.mX, abe.mY, abe.mFacingLeft, abe.mHalfScale);
    }
    else if ((down & Btn::eAction) != 0 && sligDriven && slig->mMotion == 0)
    {
        lever = LeverAt(world, slig->mX, slig->mY, slig->mFacingLeft, slig->mHalf);
    }
    if (lever && lever->mSwitch > 0 && lever->mSwitch < 256)
    {
        Expect e;
        e.mKind = EffectKind::eLever;
        e.mSpeaker = world.mControlled;
        e.mEntity = lever->mId;
        e.mSwitch = lever->mSwitch;
        e.mFrom = world.Switch(lever->mSwitch, true);
        e.mOp = lever->mOp;
        press(e, true);
    }
    else if ((down & Btn::eAction) != 0 && abeDriven && (abe.mMove == Move::eIdle || abe.mMove == Move::eCrouch))
    {
        Expect e;
        e.mSpeaker = Speaker::eAbe;
        e.mFromCount = world.mRocks;
        const UxbAt* uxb = UxbAt_(world, abe.mX, abe.mY, abe.mHalfScale);
        if (uxb)
        {
            e.mKind = EffectKind::eDisarm;
            e.mX = uxb->mX;
            e.mY = uxb->mY;
        }
        else
        {
            e.mKind = ThrowableAtFeet(world, abe.mX, abe.mY, abe.mHalfScale) ? EffectKind::ePickUp : EffectKind::eUse;
        }
        press(e, true);
    }
    // (AE's slap key, at a slap lock that is whole in front of him)
    if (isAe && (down & Btn::eSpeak5) != 0 && abeDriven && abe.mMove == Move::eIdle)
    {
        const Entity* lock = LeverAt(world, abe.mX, abe.mY, abe.mFacingLeft, abe.mHalfScale, EntityKind::eSlapLock);
        if (lock && world.mLocksIntact.count(lock->mId) != 0)
        {
            Expect e;
            e.mKind = EffectKind::eSlapLock;
            e.mSpeaker = Speaker::eAbe;
            e.mEntity = lock->mId;
            press(e, true);
        }
    }
    if ((bits & Btn::eThrow) != 0 && abeDriven && world.mRocks > 0 && ((down & Btn::eThrow) != 0 ? abe.Settled() : true))
    {
        Expect e;
        e.mKind = EffectKind::eThrow;
        e.mSpeaker = Speaker::eAbe;
        e.mFromCount = world.mRocks;
        if ((down & Btn::eThrow) != 0)
        {
            press(e, true);
        }
        else
        {
            for (Expect& open : mOpen)
            {
                if (open.mKind == EffectKind::eThrow)
                {
                    open.mHeld = frame;
                    open.mBy = by;
                }
            }
        }
    }
    if ((down & Btn::eThrow) != 0 && sligDriven && slig->mMotion == 0)
    {
        Expect e;
        e.mKind = EffectKind::eShoot;
        e.mSpeaker = Speaker::eSlig;
        press(e, true);
    }
    const u32 moves = Btn::eLeft | Btn::eRight | Btn::eRun | Btn::eHop | Btn::eAction | Btn::eThrow;
    if ((down & (Btn::eUp | Btn::eDown)) != 0 && (bits & moves) == 0 && abeDriven && abe.Settled())
    {
        Expect e;
        e.mKind = EffectKind::eEnter;
        e.mSpeaker = Speaker::eAbe;
        e.mKeys = bits & (Btn::eUp | Btn::eDown);
        e.mFromMove = abe.mMove;
        e.mFromY = abe.mY;
        // (down while crouched: nothing to see)
        if (!(abe.mMove == Move::eCrouch && (e.mKeys & Btn::eUp) == 0))
        {
            press(e, true);
        }
    }
}

} // namespace BotAe
