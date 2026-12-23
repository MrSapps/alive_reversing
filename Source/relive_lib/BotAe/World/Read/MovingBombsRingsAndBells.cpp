#include "../GameViewHelpers.hpp"

namespace BotAe {

// AO: where each moving bomb is.
void GameView::ReadAoMovingBombs(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // AO's moving bombs, where they are now
    world.mMovingBombs.clear();
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        // (AO's moving bomb is of the type eTimedMine: MovingBomb.cpp)
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eTimedMine)
        {
            RockAt bomb;
            bomb.mX = FP_GetExponent(pObj->mXPos);
            bomb.mY = FP_GetExponent(pObj->mYPos);
            bomb.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            world.mMovingBombs.push_back(bomb);
        }
    }
}

// AE: where each moving bomb is.
void GameView::ReadAeMovingBombs(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // AE's, the same way (MovingBomb.cpp: eTimedMine_or_MovingBomb)
    world.mAeMovingBombs.clear();
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eTimedMine_or_MovingBomb && pObj->mHealth > FP_FromInteger(0))
        {
            RockAt bomb;
            bomb.mX = FP_GetExponent(pObj->mXPos);
            bomb.mY = FP_GetExponent(pObj->mYPos);
            bomb.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            world.mAeMovingBombs.push_back(bomb);
        }
    }
}

// AO: whether the ring's power is on, and where each Mudokon that listens for a code is and the code it wants.
void GameView::ReadAoRingMudokonsAndTheRingsPower(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // AO's ring Mudokons, and the ring's power
    world.mListeners.clear();
    world.mRing = !isAe && AO::gAbe && AO::gAbe->mRingPulseTimer > static_cast<s32>(sGnFrame) && AO::gAbe->mHaveShrykull == 0;
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eRingOrLiftMud)
        {
            continue;
        }
        const AO::Mudokon* pMud = static_cast<const AO::Mudokon*>(pObj);
        World::ListenerAt at;
        at.mX = FP_GetExponent(pObj->mXPos);
        at.mY = FP_GetExponent(pObj->mYPos);
        at.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        at.mFacingLeft = pObj->GetAnimation().GetFlipX();
        at.mWantsHello = pMud->WantsHello();
        at.mListens = pMud->ListensForCode();
        for (const AO::GameSpeakEvents word : pMud->Code())
        {
            at.mSay.push_back(word == AO::GameSpeakEvents::eAbe_WhistleHigh ? Btn::eSpeak6 : word == AO::GameSpeakEvents::eAbe_WhistleLow ? Btn::eSpeak5 : word == AO::GameSpeakEvents::eAbe_Fart ? Btn::eSpeak7 : Btn::eSpeak8);
        }
        world.mListeners.push_back(at);
    }
}

// AO: where each bell lock is and the buttons that ring its song.
void GameView::ReadAoChimeLocks(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // AO's bells, and the buttons that ring each note (ChimeLock.cpp, taken over: left the big bell, up the middle,
    // right the small one)
    world.mChimes.clear();
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eChimeLock)
        {
            continue;
        }
        const AO::ChimeLock* pLock = static_cast<const AO::ChimeLock*>(pObj);
        World::ChimeAt chime;
        chime.mX = FP_GetExponent(pObj->mXPos);
        chime.mY = FP_GetExponent(pObj->mYPos);
        chime.mKnowsSong = pLock->KnowsSong();
        chime.mPossessed = sControlledCharacter == pObj;
        for (s32 note : pLock->Code())
        {
            chime.mRing.push_back(note == 1 ? Btn::eLeft : note == 2 ? Btn::eUp : Btn::eRight);
        }
        world.mChimes.push_back(chime);
    }
}

} // namespace BotAe
