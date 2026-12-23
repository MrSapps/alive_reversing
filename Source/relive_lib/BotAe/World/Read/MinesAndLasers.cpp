#include "../GameViewHelpers.hpp"

namespace BotAe {

// Where each UXB mine is, and whether it is green or off; and which of the map's it is.
void GameView::ReadTheUxbs(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    world.mUxbs.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eUXB)
        {
            UxbAt uxb;
            uxb.mX = FP_GetExponent(pObj->mXPos);
            uxb.mY = FP_GetExponent(pObj->mYPos);
            uxb.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            uxb.mGreen = isAe ? static_cast<const ::UXB*>(pObj)->IsGreen() : static_cast<const AO::UXB*>(pObj)->IsGreen();
            uxb.mOff = isAe ? static_cast<const ::UXB*>(pObj)->IsOff() : static_cast<const AO::UXB*>(pObj)->IsOff();
            world.mUxbs.push_back(uxb);
            // (and the one of the map it is: as it is now, not as its TLV last had it)
            for (Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eUxb && e.mHalf == uxb.mHalf && uxb.mX >= e.mX1 - 6 && uxb.mX <= e.mX2 + 6 && uxb.mY >= e.mY1 - 10 && uxb.mY <= e.mY2 + 10)
                {
                    e.mGone = uxb.mOff;
                }
            }
        }
    }
}

// Every Slig lock is at rest until it is seen to do something.
void GameView::ForgetWhatTheSligLocksWereDoing(Reading& reading)
{
    World& world = reading.mWorld;

    // Slig locks: what each that is about is doing
    for (Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSligLock)
        {
            e.mState = 0;
        }
    }
}

// AE: what each Slig lock (security door) is doing: saying hi, waiting for the password...
void GameView::ReadAeSligLocks(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    for (s32 i = 0; isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        const ::SecurityDoor* pLock = pObj && !pObj->GetDead() ? dynamic_cast<const ::SecurityDoor*>(pObj) : nullptr;
        if (!pLock)
        {
            continue;
        }
        const s32 x = FP_GetExponent(pLock->mXPos);
        const s32 y = FP_GetExponent(pLock->mYPos);
        for (Entity& e : world.mEntities)
        {
            if (e.mKind != EntityKind::eSligLock || x < e.mX1 || x > e.mX2 || y < e.mY1 || y > e.mY2)
            {
                continue;
            }
            e.mLive = true;
            switch (pLock->State())
            {
                case SecurityDoorStates::eInactive_0: e.mState = 0; break;
                case SecurityDoorStates::eSayingHi_2:
                case SecurityDoorStates::eListeningForHi_3: e.mState = 1; break;
                case SecurityDoorStates::eWaitingToSayPassword_4:
                case SecurityDoorStates::ePreparingToSayPassword_5:
                case SecurityDoorStates::eSayingPassword_6:
                case SecurityDoorStates::ePausing_7: e.mState = 2; break;
                case SecurityDoorStates::eListeningForPassword_9:
                case SecurityDoorStates::eCheckingIfPasswordMatches_10: e.mState = 3; break;
                case SecurityDoorStates::eSuccess_11:
                case SecurityDoorStates::eSuccessChime_1: e.mState = 4; break;
                case SecurityDoorStates::eFailure_12:
                case SecurityDoorStates::eLaughAtFailure_13: e.mState = 5; break;
            }
        }
    }
}

// AO: what each Slig lock is doing; it has fewer states than AE's.
void GameView::ReadAoSligLocks(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // (AO's, with fewer states: the success chime is its last, and no failure but the laugh. Zulag 2's start.)
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        // (its type is left eNone, AO's constructor: found by its class)
        const AO::SecurityDoor* pLock = pObj && !pObj->GetDead() ? dynamic_cast<const AO::SecurityDoor*>(pObj) : nullptr;
        if (!pLock)
        {
            continue;
        }
        // (by its TLV: it is drawn at the map's xpos/ypos, over its box, Zulag 2's at 448,764 for the box of 406..506,789)
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            Entity& e = world.mEntities[k];
            if (e.mKind != EntityKind::eSligLock || pLock->mTlvId != static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                continue;
            }
            e.mLive = true;
            switch (pLock->mState)
            {
                case AO::SecurityDoorStates::eInactive_0: e.mState = 0; break;
                case AO::SecurityDoorStates::eSayingHi_2:
                case AO::SecurityDoorStates::eListeningForHi_3: e.mState = 1; break;
                case AO::SecurityDoorStates::eWaitingToSayPassword_4:
                case AO::SecurityDoorStates::ePreparingToSayPassword_5:
                case AO::SecurityDoorStates::eSayingPassword_6:
                case AO::SecurityDoorStates::ePausing_7: e.mState = 2; break;
                case AO::SecurityDoorStates::eListeningForPassword_8:
                case AO::SecurityDoorStates::eCheckingIfPasswordMatches_9: e.mState = 3; break;
                case AO::SecurityDoorStates::eSuccessChime_1: e.mState = 4; break;
                case AO::SecurityDoorStates::eLaughAtFailure_10: e.mState = 5; break;
            }
        }
    }
}

// Where each motion detector's beam is now.
void GameView::ReadTheMotionDetectorBeams(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    world.mBeams.clear();
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        ::MotionDetector* pDetector = isAe && pObj && !pObj->GetDead() ? dynamic_cast<::MotionDetector*>(pObj) : nullptr;
        AO::MotionDetector* pAoDetector = !isAe && pObj && !pObj->GetDead() ? dynamic_cast<AO::MotionDetector*>(pObj) : nullptr;
        PSX_RECT laser = {};
        BeamAt beam;
        // (AO's has no greeter to go along with)
        const bool on = pDetector ? pDetector->BeamNow(laser, beam.mMinX, beam.mMaxX, beam.mVel256, beam.mPause, beam.mDrift256) : pAoDetector && pAoDetector->BeamNow(laser, beam.mMinX, beam.mMaxX, beam.mVel256, beam.mPause);
        if (on)
        {
            const BaseAnimatedWithPhysicsGameObject* pBody = pDetector ? static_cast<const BaseAnimatedWithPhysicsGameObject*>(pDetector) : pAoDetector;
            beam.mX1 = laser.x;
            beam.mY1 = laser.y;
            beam.mX2 = laser.w;
            beam.mY2 = laser.h;
            beam.mHalf = pBody->GetSpriteScale() != FP_FromInteger(1);
            beam.mEndPause = (pDetector ? ::MotionDetector::kEndPause : AO::MotionDetector::kEndPause) + 1;
            world.mBeams.push_back(beam);
        }
    }
}

// Where each flying mine that is moving, or about to, is.
void GameView::ReadTheFlyingMinesThatGo(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    world.mBombs.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        // (AO's is of the type eTimedMine, and only one that goes is a flying mine: the others wait for a switch)
        if (!pObj || pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0) || pObj->Type() != (isAe ? ReliveTypes::eTimedMine_or_MovingBomb : ReliveTypes::eTimedMine))
        {
            continue;
        }
        // (a timed mine has the same type)
        const ::MovingBomb* pBomb = isAe ? dynamic_cast<::MovingBomb*>(pObj) : nullptr;
        const AO::MovingBomb* pAoBomb = isAe ? nullptr : dynamic_cast<AO::MovingBomb*>(pObj);
        // (AO: one that is there is not gone, whatever its TLV says: put back by a save from before a grenade got it, its
        // TLV stays deleted. Zulag 3's Door #2, path 5: back to f=18521 from after the mine of 533,699 was blown up, it was
        // taken for gone, and the run-jump past it planned and died at 18 times.)
        for (std::size_t k = 0; pAoBomb && pAoBomb->mState != AO::MovingBomb::States::eBlowingUp_6 && pAoBomb->mState != AO::MovingBomb::States::eKillMovingBomb_7 && k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eMovingBomb && k < world.mTlvs.size() && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pAoBomb->mTlvId)
            {
                world.mEntities[k].mGone = false;
            }
        }
        // (nor one that waits with no speed to start at: a hazard where it is, Domain. One with a speed to start at is a
        // flying mine that is still for now, there in the way of what goes past it: Scrabania's path 7, the one of 52 in
        // the gap at 5607,1740, which a running jump over the gap went into.)
        if (!pBomb && (!pAoBomb || (!SwitchStates_Get(pAoBomb->mStartMovingSwitchId) && pAoBomb->mVelX <= FP_FromInteger(0))))
        {
            continue;
        }
        BombCycle::Seen bomb;
        bomb.mId = pBomb ? pBomb->TlvId().GetTlvInfo().tlvOffset : pAoBomb->mTlvId.GetTlvInfo().tlvOffset;
        bomb.mX = pObj->mXPos.fpValue / 256;
        bomb.mY = pObj->mYPos.fpValue / 256;
        const PSX_RECT box = pObj->VGetBoundingRect();
        bomb.mLeft = box.x - FP_GetExponent(pObj->mXPos);
        bomb.mTop = box.y - FP_GetExponent(pObj->mYPos);
        bomb.mRight = box.w - FP_GetExponent(pObj->mXPos);
        bomb.mBottom = box.h - FP_GetExponent(pObj->mYPos);
        bomb.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        // (how long it waits yet at the stopper it is stopped at: Scrabania's path 9, the mine of the room of the ring
        // Mudokon, which goes from stopper to stopper and waits at each between 30 and 60 frames)
        if (pAoBomb && pAoBomb->mState == AO::MovingBomb::States::eWaitABit_4)
        {
            bomb.mWaitLeft = std::max(0, pAoBomb->mTimer - static_cast<s32>(sGnFrame));
        }
        world.mBombs.push_back(bomb);
    }
}

// AE: where each drill is in its stroke.
void GameView::ReadAeDrills(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    world.mSweeps.clear();
    for (s32 i = 0; isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eDrill)
        {
            continue;
        }
        ::Drill* pDrill = static_cast<::Drill*>(pObj);
        SweepAt sweep;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eDrill && pDrill->TlvId() == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                sweep.mId = world.mEntities[k].mId;
                world.mEntities[k].mLive = true;
            }
        }
        const PSX_RECT rect = pDrill->KillRect();
        sweep.mX1 = rect.x;
        sweep.mY1 = rect.y;
        sweep.mX2 = rect.w;
        sweep.mY2 = rect.h;
        sweep.mHalf = pDrill->GetSpriteScale() != FP_FromInteger(1);
        sweep.mVertical = pDrill->Direction() == relive::Path_Drill::DrillDirection::eDown;
        sweep.mSign = pDrill->Direction() == relive::Path_Drill::DrillDirection::eRight ? 1 : -1;
        sweep.mOffset = pDrill->Offset().fpValue / 256;
        sweep.mTravel = pDrill->Travel() * 256;
        sweep.mSpeed = pDrill->StrokeSpeed().fpValue / 256;
        sweep.mPhase = pDrill->GetStroke() == ::Drill::Stroke::eParked ? 0 : (pDrill->GetStroke() == ::Drill::Stroke::eOut ? 1 : 2);
        sweep.mPause = pDrill->PauseLeft();
        sweep.mRest = pDrill->RestAfter();
        sweep.mWillStart = pDrill->WillStart();
        world.mSweeps.push_back(sweep);
    }
}

// AO: where each meat saw is in its stroke.
void GameView::ReadAoMeatSaws(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // AO's meat saws, as sweeps that go down and back up: those that go by themselves too, which the map's features
    // don't have. The Rupture Farms return's path 18, the two saws of 6479 and 6681 on the way to the lever of 8755:
    // walked into, six times.
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eMeatSaw)
        {
            continue;
        }
        AO::MeatSaw* pSaw = static_cast<AO::MeatSaw*>(pObj);
        const AO::MeatSaw::BotView v = pSaw->ForBot();
        SweepAt sweep;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eDrill && v.mTlvId == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                sweep.mId = world.mEntities[k].mId;
                world.mEntities[k].mLive = true;
                // (the switch value it stops at, as the saw has it: BuildEntities' guess from its TLV)
                if (v.mStopValue >= 0 && world.mEntities[k].mInputs[0] == 1)
                {
                    world.mEntities[k].mInputs[1] = v.mStopValue;
                }
            }
        }
        sweep.mX1 = v.mRect.x;
        sweep.mY1 = v.mRect.y;
        sweep.mX2 = v.mRect.w;
        sweep.mY2 = v.mRect.h;
        sweep.mHalf = pSaw->GetSpriteScale() != FP_FromInteger(1);
        sweep.mVertical = true;
        // (the offset is how far it is from all the way down: it shrinks as it goes down, and the box goes down)
        sweep.mSign = -1;
        sweep.mTravel = v.mTravel * 256;
        sweep.mOffset = std::max(0, v.mTravel - v.mDown) * 256;
        sweep.mSpeed = v.mSpeed * 256;
        sweep.mPhase = v.mPhase;
        sweep.mPause = v.mPauseLeft;
        sweep.mRest = v.mRest;
        sweep.mWillStart = v.mWillStart;
        sweep.mNextSpeed = v.mNextSpeed * 256;
        sweep.mNextRest = v.mNextRest;
        sweep.mNextWillStart = v.mNextWillStart ? 1 : 0;
        sweep.mByMiddle = true;
        sweep.mFlipSwitch = v.mFlipSwitch;
        sweep.mFlipValue = v.mFlipValue;
        sweep.mFlipRest = v.mFlipRest;
        world.mSweeps.push_back(sweep);
    }
}

} // namespace BotAe
