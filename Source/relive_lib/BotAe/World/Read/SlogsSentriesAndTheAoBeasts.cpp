#include "../GameViewHelpers.hpp"

namespace BotAe {

// Where each Slog is, whether it sleeps, wakes or chases; and the switch Abe is about to set under his feet.
void GameView::ReadTheSlogsAndWhatWakesThem(Reading& reading)
{
    World& world = reading.mWorld;
    BaseMap& map = reading.mMap;
    const bool isAe = reading.mGameIsAe;

    world.mSlogs.clear();
    // The switch that where Abe stands is about to set (an invisible switch sets its own a few frames after he
    // is in it): a Slog that this sets on him is as good as awake
    s32 soonOn = -1;
    if (isAe && gAbe)
    {
        const s16 ax = static_cast<s16>(FP_GetExponent(gAbe->mXPos));
        const s16 ay = static_cast<s16>(FP_GetExponent(gAbe->mYPos));
        if (relive::Path_TLV* pTlv = map.VTLV_Get_At_Of_Type(ax, ay, ax, ay, ReliveTypes::eInvisibleSwitch).GetTlv())
        {
            soonOn = static_cast<relive::Path_InvisibleSwitch*>(pTlv)->mSwitchId;
        }
    }
    world.mSoonOn = soonOn;
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSlog && pObj->mHealth > FP_FromInteger(0))
        {
            SlogAt slog;
            slog.mX = FP_GetExponent(pObj->mXPos);
            slog.mY = FP_GetExponent(pObj->mYPos);
            // Motion_15_Sleeping in AE, Motion_16_Sleeping in AO
            slog.mAsleep = pObj->VGetMotion(eMotionType::eCurrentMotion) == (isAe ? 15 : 16);
            slog.mFacesLeft = pObj->GetAnimation().GetFlipX();
            slog.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            slog.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            const s32 anger = isAe ? static_cast<::Slog*>(pObj)->AngerSwitchId() : 0;
            slog.mWaking = slog.mAsleep && anger > 1 && (SwitchStates_Get(anger) != 0 || anger == soonOn);
            slog.mChasing = isAe ? static_cast<::Slog*>(pObj)->ChasingAbe() : static_cast<AO::Slog*>(pObj)->ChasingAbe();
            world.mSlogs.push_back(slog);
            // (and its entity, the one of its TLV: there, and after him or not)
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                Entity& e = world.mEntities[k];
                if (e.mKind == EntityKind::eSlog && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->mBaseGameObjectTlvInfo)
                {
                    e.mLive = true;
                    e.mState = slog.mChasing ? 1 : 0;
                }
            }
        }
    }
}

// AO: where each sentry is and the words it wants said.
void GameView::ReadAoSentries(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // AO's sentries, and what to say to them (Abe.cpp: speak 6 a high whistle, 5 a low one, 7 a fart, 8 a laugh)
    world.mSentries.clear();
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::SlingMud)
        {
            continue;
        }
        const AO::SlingMudokon* pSentry = static_cast<const AO::SlingMudokon*>(pObj);
        World::SentryAt sentry;
        sentry.mX = FP_GetExponent(pObj->mXPos);
        sentry.mY = FP_GetExponent(pObj->mYPos);
        sentry.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        sentry.mListens = pSentry->ListensForCode();
        for (AO::GameSpeakEvents word : pSentry->Code())
        {
            sentry.mSay.push_back(word == AO::GameSpeakEvents::eAbe_WhistleHigh ? Btn::eSpeak6 : word == AO::GameSpeakEvents::eAbe_WhistleLow ? Btn::eSpeak5 : word == AO::GameSpeakEvents::eAbe_Fart ? Btn::eSpeak7 : Btn::eSpeak8);
        }
        world.mSentries.push_back(sentry);
    }
}

// AO: which honey sacks have been knocked down.
void GameView::ReadAoHoneySacks(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // AO's honey sacks: one that lies well under where it hung has been knocked down (HoneySack's eFallOnGround_2 on)
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eHoneySack)
        {
            continue;
        }
        const BaseAnimatedWithPhysicsGameObject* pSack = static_cast<const BaseAnimatedWithPhysicsGameObject*>(pObj);
        for (Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eHoneySack && std::abs(FP_GetExponent(pSack->mXPos) - e.mX1) <= 30 && FP_GetExponent(pSack->mYPos) > e.mY1 + 30)
            {
                e.mGone = true;
            }
        }
    }
}

// AO: where each swarm of bees that chases Abe is.
void GameView::ReadAoBeesAfterAbe(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    world.mBeesAfter.clear();
    for (s32 i = 0; !isAe && AO::gAbe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eBeeSwarm)
        {
            continue;
        }
        const AO::BeeSwarm* pSwarm = static_cast<const AO::BeeSwarm*>(pObj);
        if (pSwarm->mSwarmState == AO::BeeSwarm::BeeSwarmStates::eAttackChase_1 && pSwarm->mChaseTarget == AO::gAbe->mBaseGameObjectId)
        {
            RockAt bees;
            bees.mX = FP_GetExponent(pSwarm->mXPos);
            bees.mY = FP_GetExponent(pSwarm->mYPos);
            world.mBeesAfter.push_back(bees);
        }
    }
}

// AO: where Elum is and what he is doing.
void GameView::ReadAoElum(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // AO's Elum, or the bell that brings it
    world.mMount = World::MountAt();
    if (!isAe && AO::gElum && !AO::gElum->GetDead())
    {
        AO::Elum* pElum = AO::gElum;
        world.mMount.mLive = pElum->mHealth > FP_FromInteger(0);
        world.mMount.mX = FP_GetExponent(pElum->mXPos);
        world.mMount.mY = FP_GetExponent(pElum->mYPos);
        world.mMount.mLevel = static_cast<s32>(pElum->mCurrentLevel);
        world.mMount.mPath = pElum->mCurrentPath;
        world.mMount.mFacingLeft = pElum->GetAnimation().GetFlipX();
        world.mMount.mRidden = sControlledCharacter == pElum;
        // (Abe::TryMountElum: stood still, not after honey (brain 1), not fighting off bees)
        world.mMount.mReady = pElum->mCurrentMotion == AO::eElumMotions::Motion_1_Idle && pElum->mBrainIdx != 1 && !pElum->mStrugglingWithBees;
        world.mMount.mStaying = pElum->mDontFollowAbe == 1;
        world.mMount.mMotion = static_cast<s32>(pElum->mCurrentMotion);
        world.mMount.mEating = pElum->mBrainIdx == 1 && !pElum->mStrugglingWithBees;
    }
}

// The switch of Elum's bell: on while Elum is there.
void GameView::ReadTheBellThatBringsElum(Reading& reading)
{
    World& world = reading.mWorld;

    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eMountBell && e.mSwitch > 1 && e.mSwitch < 256)
        {
            // (with the beast here its bell has done what it is for: its switch, which the hammer puts back as it rings,
            // is taken for on. Scrabania's path 1: the pull ring of 10 was pulled again and again.)
            if (world.mMount.mLive)
            {
                world.mSwitches[e.mSwitch] = 1;
            }
            else
            {
                world.mMount.mSwitch = e.mSwitch;
            }
        }
    }
}

} // namespace BotAe
