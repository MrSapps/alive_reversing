#include "../GameViewHelpers.hpp"

namespace BotAe {

// Which bird portals are open, and which wait for a chant (or, in AO, are not open).
void GameView::ReadTheBirdPortals(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // Bird portals that are open: one can be gone into (both games' are an IBirdPortal)
    world.mPortalsOpen.clear();
    world.mPortalsIdle.clear();
    world.mAoPortalsIdle.clear();
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eBirdPortal)
        {
            IBirdPortal* pPortal = static_cast<IBirdPortal*>(pObj);
            // (and a Shrykull portal's, BirdPortal::IsScaredAway is the same for both: Bonewerkz' path 3, #12015 led to 1972,379
            // by the portal of 1980,380 for the chant, its doves flew off, and three hundred frames of chant opened nothing)
            if (isAe && pPortal->mState == PortalStates::IdlePortal_1 && (pPortal->mPortalType == relive::Path_BirdPortal::PortalType::eWorker || pPortal->mPortalType == relive::Path_BirdPortal::PortalType::eShrykull))
            {
                RockAt idle;
                idle.mX = FP_GetExponent(pPortal->mXPos);
                idle.mY = FP_GetExponent(pPortal->mHitY);
                // (its scale is the TLV's: IBirdPortal keeps its own out of reach)
                for (const Entity& e : world.mEntities)
                {
                    if (e.mKind == EntityKind::eBirdPortal && std::abs(e.CentreX() - idle.mX) <= 40 && std::abs(e.mY2 - idle.mY) <= 60)
                    {
                        idle.mHalf = e.mHalf;
                    }
                }
                world.mPortalsIdle.push_back(idle);
            }
            // (AO: every one there is that is not open, waiting or opening: one whose doves are scared away is dead and gone from
            // the list, BirdPortal::IdlePortal_1)
            if (!isAe && !pPortal->IsActivePortalState())
            {
                RockAt idle;
                idle.mX = FP_GetExponent(pPortal->mXPos);
                idle.mY = FP_GetExponent(pPortal->mHitY);
                world.mAoPortalsIdle.push_back(idle);
            }
            if (pPortal->IsActivePortalState())
            {
                RockAt at;
                at.mX = FP_GetExponent(pPortal->mXPos);
                at.mY = FP_GetExponent(pPortal->mYPos);
                world.mPortalsOpen.push_back(at);
            }
        }
    }
}

// AE: the flying Slig Abe is flying, if he is.
void GameView::ReadTheFlyingSligAbeFlies(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    world.mFlown = FlownAt();
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eFlyingSlig && pObj->mHealth > FP_FromInteger(0) && pObj->GetPossessed() && sControlledCharacter == pObj)
        {
            const auto* pFlier = static_cast<const FlyingSlig*>(pObj);
            world.mFlown.mLive = true;
            world.mFlown.mX100 = static_cast<s32>(static_cast<s64>(pFlier->field_294_nextXPos.fpValue) * 100 / 65536);
            world.mFlown.mY100 = static_cast<s32>(static_cast<s64>(pFlier->field_298_nextYPos.fpValue) * 100 / 65536);
            world.mFlown.mVelX100 = static_cast<s32>(static_cast<s64>(pObj->mVelX.fpValue) * 100 / 65536);
            world.mFlown.mVelY100 = static_cast<s32>(static_cast<s64>(pObj->mVelY.fpValue) * 100 / 65536);
            world.mFlown.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            world.mFlown.mFacingLeft = pObj->GetAnimation().GetFlipX();
            world.mFlown.mCanThrow = pFlier->GrenadeReady();
            world.mFlown.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            const PSX_RECT box = pObj->VGetBoundingRect();
            // (from the point the bot has for it, where it is going: it is drawn some 20 under that)
            const s32 px = world.mFlown.mX100 / 100;
            const s32 py = world.mFlown.mY100 / 100;
            world.mFlown.mBoxLeft = px - box.x;
            world.mFlown.mBoxRight = box.w - px;
            world.mFlown.mBoxOver = py - box.y;
            world.mFlown.mBoxUnder = box.h - py;
        }
    }
}

// AE: where each flying Slig that nobody flies is, and what it is doing.
void GameView::ReadTheFlyingSligsThatHuntHim(Reading& reading)
{
    World& world = reading.mWorld;

    world.mFliers.clear();
}

// AE: where each mine car is and whether Abe rides it.
void GameView::ReadAeMineCars(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eFlyingSlig && pObj->mHealth > FP_FromInteger(0) && !pObj->GetPossessed())
        {
            FlierAt flier;
            flier.mX = FP_GetExponent(pObj->mXPos);
            flier.mY = FP_GetExponent(pObj->mYPos);
            flier.mVelX = pObj->mVelX.fpValue / 256;
            flier.mVelY = pObj->mVelY.fpValue / 256;
            flier.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            flier.mFacingLeft = pObj->GetAnimation().GetFlipX();
            {
                auto* pFly = const_cast<FlyingSlig*>(static_cast<const FlyingSlig*>(pObj));
                flier.mBrain = static_cast<FlierBrain>(pFly->BrainKind());
                flier.mForward = pFly->GoesForward();
                flier.mTopSpeed = std::max<s32>(1, FP_GetExponent(pFly->field_2A8_max_x_speed));
                flier.mTimerLeft = std::max(0, pFly->TimerFrame() - static_cast<s32>(sGnFrame));
            }
            for (std::size_t k = 0; k < world.mEntities.size() && k < world.mTlvs.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eFlier && world.mTlvs[k] && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->mBaseGameObjectTlvInfo)
                {
                    flier.mEntity = world.mEntities[k].mId;
                }
            }
            world.mFliers.push_back(flier);
        }
    }
}

// AE: where each Greeter is, which way it goes and whether it is after Abe.
void GameView::ReadAeGreeters(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eMineCar)
        {
            continue;
        }
        for (Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eMineCar)
            {
                e.mLive = true;
                e.mLiveX = FP_GetExponent(pObj->mXPos);
                e.mLiveY = FP_GetExponent(pObj->mYPos);
                e.mState = sControlledCharacter == pObj ? 1 : 0;
            }
        }
    }

    // (AE: where each Greeter is, which way it goes and whether it is after him: GoToTask::GreeterLanding)
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eGreeter)
        {
            continue;
        }
        for (std::size_t k = 0; k < world.mEntities.size() && k < world.mTlvs.size(); k++)
        {
            Entity& e = world.mEntities[k];
            const Greeter* greeter = static_cast<const Greeter*>(pObj);
            if (e.mKind == EntityKind::eGreeter && world.mTlvs[k] && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == greeter->TlvId())
            {
                e.mLive = true;
                e.mLiveX = FP_GetExponent(pObj->mXPos);
                e.mLiveY = FP_GetExponent(pObj->mYPos);
                // (it goes right with its picture flipped: Greeter::VUpdate's mVelX)
                e.mLiveFacingLeft = !pObj->GetAnimation().GetFlipX();
                e.mState = static_cast<s32>(greeter->mBrainState);
                e.mSpeakIn = std::max(0, greeter->SpeakTimer() - static_cast<s32>(sGnFrame));
            }
        }
    }
}

} // namespace BotAe
