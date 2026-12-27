#include "../GameViewHelpers.hpp"

namespace Bot {

// Where each Slog is, whether it sleeps, wakes or chases; and the switch Abe is about to set under his feet.
void GameView::ReadTheSlogsAndWhatWakesThem(Reading& reading)
{
    World& world = reading.mWorld;

    world.mSlogs.clear();
    // The switch that where Abe stands is about to set (an invisible switch sets its own a few frames after he
    // is in it): a Slog that this sets on him is as good as awake
    s32 soonOn = -1;
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSlog && pObj->mHealth > FP_FromInteger(0))
        {
            SlogAt slog;
            slog.mX = FP_GetExponent(pObj->mXPos);
            slog.mY = FP_GetExponent(pObj->mYPos);
            // Motion_15_Sleeping in AE, Motion_16_Sleeping in AO
            slog.mAsleep = pObj->VGetMotion(eMotionType::eCurrentMotion) == (16);
            slog.mFacesLeft = pObj->GetAnimation().GetFlipX();
            slog.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            slog.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            const s32 anger = 0;
            slog.mWaking = slog.mAsleep && anger > 1 && (SwitchStates_Get(anger) != 0 || anger == soonOn);
            slog.mChasing = static_cast<AO::Slog*>(pObj)->ChasingAbe();
            world.mSlogs.push_back(slog);
            // (and its entity, the one of its TLV: there, and after him or not. The Slog's own word for its TLV: its mBaseGameObjectTlvInfo is not that)
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                Entity& e = world.mEntities[k];
                if (e.mKind == EntityKind::eSlog && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->VTlvId())
                {
                    e.mLive = true;
                    e.mLiveX = slog.mX;
                    e.mLiveY = slog.mY;
                    e.mState = slog.mChasing ? 1 : 0;
                    e.mAfterHim = slog.mChasing;
                    e.mAsleep = slog.mAsleep;
                    e.mHeels = static_cast<AO::Slog*>(pObj)->WaitsByItsSlig();
                }
            }
        }
    }
}

// AO: where each sentry is and the words it wants said.
void GameView::ReadAoSentries(Reading& reading)
{

    // AO's sentries, and what to say to them (Abe.cpp: speak 6 a high whistle, 5 a low one, 7 a fart, 8 a laugh)
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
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
    }
}

// AO: which honey sacks have been knocked down.
void GameView::ReadAoHoneySacks(Reading& reading)
{
    World& world = reading.mWorld;

    // (the game keeps in its TLV how far it fell: HoneySack's destructor)
    for (std::size_t k = 0; k < world.mEntities.size() && k < world.mTlvs.size(); k++)
    {
        Entity& e = world.mEntities[k];
        e.mGone = e.mGone || (e.mKind == EntityKind::eHoneySack && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvSpecificMeaning != 0);
    }
    // AO's honey sacks: one that lies well under where it hung has been knocked down (HoneySack's eFallOnGround_2 on)
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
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
    // (the honey under it goes with it)
    for (Entity& honey : world.mEntities)
    {
        honey.mGone = honey.mGone || (honey.mKind == EntityKind::eHoney && std::any_of(world.mEntities.begin(), world.mEntities.end(), [&honey](const Entity& sack) { return sack.mKind == EntityKind::eHoneySack && sack.mGone && sack.mCamera == honey.mCamera; }));
    }
}

// AO: where each swarm of bees that chases Abe is.
void GameView::ReadAoBeesAfterAbe(Reading& reading)
{

    for (s32 i = 0; AO::gAbe && i < gBaseGameObjects->Size(); i++)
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
        }
    }
}

// AO: where Elum is and what he is doing.
void GameView::ReadAoElum(Reading& reading)
{
    World& world = reading.mWorld;

    // AO's Elum, or the bell that brings it
    world.mMount = World::MountAt();
    if (AO::gElum && !AO::gElum->GetDead())
    {
        AO::Elum* pElum = AO::gElum;
        world.mMount.mLive = pElum->mHealth > FP_FromInteger(0);
        world.mMount.mX = FP_GetExponent(pElum->mXPos);
        world.mMount.mY = FP_GetExponent(pElum->mYPos);
        world.mMount.mLevel = static_cast<s32>(pElum->mCurrentLevel);
        world.mMount.mPath = pElum->mCurrentPath;
        world.mMount.mFacingLeft = pElum->GetAnimation().GetFlipX();
        // (Abe::TryMountElum: stood still, not after honey, not fighting off bees)
        world.mMount.mMotion = static_cast<s32>(pElum->mCurrentMotion);
        world.mMount.mIdle = pElum->mCurrentMotion == AO::eElumMotions::Motion_1_Idle;
        world.mMount.mStays = pElum->mDontFollowAbe != 0;
        world.mMount.mStung = pElum->mStungByBees;
        world.mMount.mEating = pElum->mBrainIdx == AO::Elum::kHoneyBrain && !pElum->mStrugglingWithBees;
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

} // namespace Bot
