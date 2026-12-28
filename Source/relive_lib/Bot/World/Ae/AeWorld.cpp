#include "AeSide.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../GameObjects/ThrowableArray.hpp"
#include "../../../GameObjects/TimerTrigger.hpp"
#include "../../../BaseMap.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"
#include "../../../../AliveLibAE/Abe.hpp"
#include "../../../../AliveLibAE/Slig.hpp"
#include "../../../../AliveLibAE/Slog.hpp"
#include "../../../../AliveLibAE/SlogSpawner.hpp"
#include "../../../../AliveLibAE/UXB.hpp"
#include <algorithm>

// Exoddus' Sligs, Slogs and UXBs and what Abe has, read into the same facts as Oddysee's (World.hpp), by AE's own classes and enums.
namespace Bot {

// What one Slig does, from its beat to what it knows
static void ReadOneSlig(::Slig& game, SligAt& slig)
{
    s32 wakeCells = 0;
    game.Beat(slig.mBeatMin, slig.mBeatMax, wakeCells, slig.mSightDelay);
    slig.mBeatPause = game.BeatPause();
    game.BeatPauses(slig.mPauseLeft, slig.mPauseRight);
    game.BeatPausesMax(slig.mPauseLeftMax, slig.mPauseRightMax);
    slig.mWake = wakeCells * (slig.mHalf ? 13 : 25);
    slig.mAsleep = game.Asleep();
    slig.mShooting = game.Shoots();
    slig.mKnowsOfAbe = game.KnowsOfAbe();
    slig.mListening = game.Listening();
    slig.mZShoot = slig.mHalf && game.CanZShoot();
    slig.mZLooks = slig.mZShoot && game.LooksToZShoot();
    game.ZShootTiming(slig.mZShootDelay, slig.mZShots);
    slig.mAwaitsAWord = game.AwaitsAGlukkonsWord();
    slig.mLeverOnDoIt = slig.mAwaitsAWord ? game.LeverOnDoIt() : Guid{};
    slig.mSendsItsLift = slig.mAwaitsAWord && game.SendsItsLiftOnDoIt();
}

// Every Slig that is about: where it is, what it does; and which Slig of the map each one is (Exoddus' keeps its TLV's id as its own). A dead one is gone from the map.
void AeSide::ReadTheSligs(Reading& reading)
{
    World& world = reading.mWorld;
    world.mSligs.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->Type() != ReliveTypes::eSlig)
        {
            continue;
        }
        const bool dead = pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0);
        SligAt slig;
        slig.mX = FP_GetExponent(pObj->mXPos);
        slig.mY = FP_GetExponent(pObj->mYPos);
        slig.mFacingLeft = pObj->GetAnimation().GetFlipX();
        slig.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        slig.mPossessed = pObj->GetPossessed();
        slig.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
        slig.mGuid = pObj->mBaseGameObjectId;
        if (!dead)
        {
            ReadOneSlig(static_cast<::Slig&>(*pObj), slig);
            world.mSligs.push_back(slig);
        }
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            Entity& e = world.mEntities[k];
            if (e.mKind != EntityKind::eSlig || pObj->mBaseGameObjectTlvInfo != static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                continue;
            }
            e.mGone = dead;
            if (!dead && !e.mLive)
            {
                e.mLive = true;
                e.mLiveX = slig.mX;
                e.mLiveY = slig.mY;
                world.mSligs.back().mId = e.mId;
            }
        }
    }
}

// Where Abe is and what he has to throw. NOT DONE: the ring, the Shrykull, the healing chant and the Brew are read as none.
void AeSide::ReadWhereAbeIsAndWhatHeHas(Reading& reading)
{
    World& world = reading.mWorld;
    world.mRocks = ::gAbe ? ::gAbe->mBaseThrowableCount : 0;
    world.mAbeX = ::gAbe ? FP_GetExponent(::gAbe->mXPos) : 0;
    world.mAbeY = ::gAbe ? FP_GetExponent(::gAbe->mYPos) : 0;
    // (a bone neither: nothing of it goes off by itself, and a mine it hits goes off as from a rock)
    world.mGivesBones = reading.mMap.mThrowable == PathThrowable::eBone;
    world.mRealRocks = world.mGivesBones || reading.mMap.mThrowable == PathThrowable::eRock;
    world.mThrowablesOut = gThrowableArray ? std::max(0, gThrowableArray->mCount - world.mRocks) : 0;
    world.mBrew = ::gAbe && ::gAbe->HasEvilFart();
    world.mHeals = ::gAbe && ::gAbe->mHaveHealing && ::gAbe->mRingPulseTimer;
    world.mShrykull = false;
    world.mInvisible = ::gAbe && ::gAbe->GetInvisible();
    world.mInvisCharge = ::gAbe && ::gAbe->mHaveInvisibility && ::gAbe->mRingPulseTimer;
}

// Where each UXB is, and whether it is green or off; and which of the map's it is
void AeSide::ReadTheUxbs(Reading& reading)
{
    World& world = reading.mWorld;
    world.mUxbs.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eUXB)
        {
            continue;
        }
        const ::UXB& game = static_cast<const ::UXB&>(*pObj);
        UxbAt uxb;
        uxb.mX = FP_GetExponent(pObj->mXPos);
        uxb.mY = FP_GetExponent(pObj->mYPos);
        uxb.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        uxb.mGreen = game.IsGreen();
        uxb.mOff = game.IsOff();
        world.mUxbs.push_back(uxb);
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eUxb && pObj->mBaseGameObjectTlvInfo == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                world.mEntities[k].mGone = uxb.mOff;
            }
        }
    }
}

// Where each Slog is, whether it sleeps or is after him
void AeSide::ReadTheSlogs(Reading& reading)
{
    World& world = reading.mWorld;
    world.mSlogs.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eSlog || !(pObj->mHealth > FP_FromInteger(0)))
        {
            continue;
        }
        const ::Slog& game = static_cast<const ::Slog&>(*pObj);
        SlogAt slog;
        slog.mX = FP_GetExponent(pObj->mXPos);
        slog.mY = FP_GetExponent(pObj->mYPos);
        slog.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
        slog.mAsleep = static_cast<::eSlogMotions>(slog.mMotion) == ::eSlogMotions::Motion_15_Sleeping;
        slog.mFacesLeft = pObj->GetAnimation().GetFlipX();
        slog.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        slog.mChasing = game.ChasingAbe();
        world.mSlogs.push_back(slog);
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            Entity& e = world.mEntities[k];
            if (e.mKind == EntityKind::eSlog && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->mBaseGameObjectTlvInfo)
            {
                e.mLive = true;
                e.mAfterHim = slog.mChasing;
                e.mAsleep = slog.mAsleep;
                e.mEats = static_cast<::eSlogMotions>(slog.mMotion) == ::eSlogMotions::Motion_20_Eating;
            }
        }
    }
}

// Which timers run now: each of their outputs is a switch that will be turned by itself
void AeSide::ReadTheTimers(Reading& reading)
{
    World& world = reading.mWorld;
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        const TimerTrigger* timer = pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eTimerTrigger ? static_cast<const TimerTrigger*>(pObj) : nullptr;
        for (std::size_t k = 0; timer && timer->Runs() && k < world.mEntities.size(); k++)
        {
            Entity& e = world.mEntities[k];
            e.mLive = e.mLive || (e.mKind == EntityKind::eSwitchLogic && e.mHoldOnly && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == timer->TlvInfo());
        }
    }
}

std::vector<KennelNow> AeSide::KennelsAbout() const
{
    std::vector<KennelNow> about;
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (const ::SlogSpawner* kennel = pObj && !pObj->GetDead() ? dynamic_cast<const ::SlogSpawner*>(pObj) : nullptr)
        {
            about.push_back({kennel->TlvInfo(), kennel->StillToMake(), FP_GetExponent(kennel->XPos())});
        }
    }
    return about;
}

} // namespace Bot
