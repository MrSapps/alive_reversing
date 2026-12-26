#include "AoSide.hpp"
#include "../../../Events.hpp"
#include "../../../GameObjects/ThrowableArray.hpp"
#include "../../../GameObjects/RollingBallStopper.hpp"
#include "../../../GameObjects/Grenade.hpp"
#include "../../../SwitchStates.hpp"
#include "../../../../AliveLibAO/BeeSwarm.hpp"
#include "../../../../AliveLibAO/MovingBomb.hpp"
#include "../../../../AliveLibAO/Elum.hpp"
#include "../../../../AliveLibAO/MeatSaw.hpp"
#include "../../../../AliveLibAO/Paramite.hpp"
#include "../../../../AliveLibAO/SecurityDoor.hpp"
#include "../../../../AliveLibAO/SlingMudokon.hpp"

// Oddysee's answers to what the core asks of creatures and of Abe's hands, by AO's own classes and enums (moved here from BotCore as they stood)
namespace Bot {

bool AoSide::Hunts(BaseAliveGameObject& creature) const
{
    return creature.Type() == ReliveTypes::eScrab ? static_cast<AO::Scrab&>(creature).Chasing() : creature.Type() == ReliveTypes::eSlog && static_cast<AO::Slog&>(creature).ChasingAbe();
}

s32 AoSide::ParamiteHunger(BaseAliveGameObject& creature) const
{
    AO::Paramite& paramite = static_cast<AO::Paramite&>(creature);
    return paramite.BrainIs(&AO::Paramite::Brain_5_SpottedMeat) ? 2 : paramite.BrainIs(&AO::Paramite::Brain_4_ChasingAbe) ? 1 : 0; // packing
}

bool AoSide::IsLooseAfterHim(BaseGameObject& object) const
{
    switch (object.Type())
    {
        case ReliveTypes::eScrab:
        case ReliveTypes::eSlog: return Hunts(static_cast<BaseAliveGameObject&>(object));
        case ReliveTypes::eParamite: return ParamiteHunger(static_cast<BaseAliveGameObject&>(object)) == 1;
        case ReliveTypes::eSlig: return SligKnowsOfAbe(static_cast<BaseAliveGameObject&>(object));
        case ReliveTypes::eBeeSwarm: return AO::gAbe && static_cast<AO::BeeSwarm&>(object).Chases(AO::gAbe->mBaseGameObjectId);
        case ReliveTypes::eMovingBomb: return static_cast<AO::MovingBomb&>(object).IsUnderWay();
        case ReliveTypes::eGrenade: return static_cast<::Grenade&>(object).WillGoOff();
        default: return false;
    }
}

const BaseAliveGameObject* AoSide::WhomAChantTakes() const
{
    return AO::Abe::FindObjectToPossess();
}

const BaseGameObject* AoSide::WhatHoldsTheMount() const
{
    if (!AO::gElum || AO::gElum->GetDead() || AO::gElum->mBrainIdx != AO::Elum::kHoneyBrain || AO::gElum->mStrugglingWithBees)
    {
        return nullptr;
    }
    // (it smells honey on the screen he is on only, where the game has the objects: Elum::FindHoney)
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && (pObj->Type() == ReliveTypes::eHoneySack || pObj->Type() == ReliveTypes::eBeeNest))
        {
            return pObj;
        }
    }
    return nullptr;
}

void AoSide::Probe(GameNote& note) const
{
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eSlig)
        {
            const AO::Slig* pSlig = static_cast<const AO::Slig*>(pObj);
            note.Add(" slig #,# motion # sub #", {FP_GetExponent(pSlig->mXPos), FP_GetExponent(pSlig->mYPos), static_cast<s32>(pSlig->mCurrentMotion), static_cast<s32>(pSlig->mBrainSubState)});
            note.AddIf(pSlig->GetDead(), " dead");
        }
        if (pObj && (pObj->Type() == ReliveTypes::eScrab || pObj->Type() == ReliveTypes::eSlog))
        {
            note.Add(pObj->Type() == ReliveTypes::eScrab ? " scrab #,#" : " slog #,#", {FP_GetExponent(pObj->mXPos), FP_GetExponent(pObj->mYPos)});
            note.AddIf(Hunts(*pObj), " hunts");
            note.Add(pObj->GetAnimation().GetFlipX() ? " left" : " right");
        }
    }
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        const BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eMudokon && !pObj->GetDead())
        {
            const AO::Mudokon* pMud = static_cast<const AO::Mudokon*>(pObj);
            note.Add(" mud @ # brain #/# motion #", {pMud->VTlvId().FirstPart(), FP_GetExponent(pMud->mXPos), pMud->field_1B8_brain_state, pMud->field_1BA_brain_sub_state, static_cast<s32>(pMud->mCurrentMotion)});
            note.AddIf(pMud->mAlerted, " alerted");
            note.AddIf(pMud->mDeaf, " deaf");
        }
    }
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eRollingBallStopper)
        {
            const auto& stop = static_cast<const ::RollingBallStopper&>(*pObj);
            note.Add(" stopper state # sw ##", {static_cast<s32>(stop.mState), SwitchStates_Get(stop.mStopperSwitchId), SwitchStates_Get(stop.mBallSwitchId)});
        }
        if (pObj && pObj->Type() == ReliveTypes::eFootSwitch)
        {
            note.Add(" plate");
        }
        if (pObj && pObj->Type() == ReliveTypes::eRollingBall)
        {
            const auto& ball = static_cast<const BaseAliveGameObject&>(*pObj);
            note.Add(" ball #,#", {FP_GetExponent(ball.mXPos), FP_GetExponent(ball.mYPos)});
        }
        if (pObj && (pObj->Type() == ReliveTypes::eParamite || pObj->Type() == ReliveTypes::eMeat))
        {
            const auto& thing = static_cast<const BaseAnimatedWithPhysicsGameObject&>(*pObj);
            const s32 hunger = pObj->Type() == ReliveTypes::eParamite ? ParamiteHunger(static_cast<BaseAliveGameObject&>(*pObj)) : 0;
            note.Add(pObj->Type() == ReliveTypes::eParamite ? " paramite #,#" : " meat #,#", {FP_GetExponent(thing.mXPos), FP_GetExponent(thing.mYPos)});
            note.Add(hunger == 1 ? " hunts" : hunger == 2 ? " after meat" : pObj->GetInteractive() ? " lies" : "");
            note.AddIf(pObj->Type() == ReliveTypes::eParamite && static_cast<const BaseAliveGameObject&>(*pObj).mHealth <= FP_FromInteger(0), " dead");
        }
        if (pObj && (pObj->Type() == ReliveTypes::eTimedMine || pObj->Type() == ReliveTypes::eGrenade || pObj->Type() == ReliveTypes::eRock))
        {
            const auto& thing = static_cast<const BaseAnimatedWithPhysicsGameObject&>(*pObj);
            note.Add(pObj->Type() == ReliveTypes::eTimedMine ? " bomb #,#" : " thrown #,#", {FP_GetExponent(thing.mXPos), FP_GetExponent(thing.mYPos)});
        }
        if (pObj && pObj->Type() == ReliveTypes::eMeatSaw)
        {
            const AO::MeatSaw::BotView saw = static_cast<AO::MeatSaw*>(pObj)->ForBot();
            note.Add(" saw # down # by #", {(saw.mRect.x + saw.mRect.w) / 2, saw.mDown, saw.mSpeed});
        }
    }
}

SligDoing AoSide::SligDoingOf(s16 motion) const
{
    using M = AO::eSligMotions;
    switch (static_cast<M>(motion))
    {
        case M::Motion_0_StandIdle:
            return SligDoing::eStanding;
        case M::Motion_5_TurnAroundStanding:
        case M::Motion_10_SlidingTurn:
            return SligDoing::eTurning;
        case M::Motion_1_StandToWalk:
        case M::Motion_2_Walking:
        case M::Motion_15_SteppingToStand:
        case M::Motion_16_StandingToStep:
        case M::Motion_19_WalkToStand:
            return SligDoing::eWalking;
        case M::Motion_3_StandToRun:
        case M::Motion_4_Running:
        case M::Motion_9_SlidingToStand:
            return SligDoing::eRunning;
        case M::Motion_6_Shoot:
        case M::Motion_43_ShootZ:
            return SligDoing::eShooting;
        case M::State_46_PullLever_46A590:
            return SligDoing::eLever;
        case M::Motion_7_Falling:
        case M::Motion_39_OutToFall:
        case M::Motion_40_FallingInitiate:
        case M::Motion_41_LandingSoft:
        case M::Motion_42_LandingFatal:
            return SligDoing::eAir;
        case M::Motion_35_Knockback:
        case M::Motion_36_KnockbackToStand:
        case M::Motion_45_Smash:
        case M::Motion_20_Recoil:
            return SligDoing::eHurt;
        default:
            return SligDoing::eBusy;
    }
}

SligSays AoSide::SligSaysOf(s16 motion) const
{
    using M = AO::eSligMotions;
    const M m = static_cast<M>(motion);
    return m == M::Motion_30_SpeakWhat || m == M::Motion_32_Blurgh ? SligSays::eRefuses : m == M::Motion_18_GameSpeak ? SligSays::eSpeaks : SligSays::eNothing;
}

static Talk HowFar(const AO::SecurityDoor& lock)
{
    switch (lock.mState)
    {
        case AO::SecurityDoorStates::eListeningForHi_3:
            return Talk::eWantsHello;
        case AO::SecurityDoorStates::eListeningForPassword_8:
        case AO::SecurityDoorStates::eCheckingIfPasswordMatches_9:
            return Talk::eWantsCode;
        default:
            return Talk::eNot;
    }
}

Talk AoSide::TalkOf(const Guid& tlvGuid) const
{
    const s32 objects = gBaseGameObjects ? gBaseGameObjects->Size() : 0; // (a table world has no game)
    for (s32 i = 0; i < objects; i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead())
        {
            continue;
        }
        if (pObj->Type() == ReliveTypes::SlingMud)
        {
            const AO::SlingMudokon& sentry = static_cast<const AO::SlingMudokon&>(*pObj);
            if (sentry.mTlvId == tlvGuid)
            {
                return sentry.ListensForCode() ? Talk::eWantsCode : Talk::eNot;
            }
        }
        if (pObj->Type() == ReliveTypes::eRingOrLiftMud && static_cast<const AO::Mudokon&>(*pObj).mTlvId == tlvGuid)
        {
            const AO::Mudokon& singer = static_cast<const AO::Mudokon&>(*pObj);
            return singer.WantsHello() ? Talk::eWantsHello : singer.ListensForCode() ? Talk::eWantsCode : Talk::eNot;
        }
        // (the lock's type is left eNone by its constructor: found by its class)
        const AO::SecurityDoor* pLock = pObj->Type() == ReliveTypes::eNone ? dynamic_cast<const AO::SecurityDoor*>(pObj) : nullptr;
        if (pLock && pLock->mTlvId == tlvGuid)
        {
            return HowFar(*pLock);
        }
    }
    return Talk::eGone;
}

s32 AoSide::Carried() const
{
    return AO::gAbe ? AO::gAbe->field_19C_throwable_count : 0;
}

bool AoSide::LetsGoOfAThrow() const
{
    return AO::gAbe && (AO::gAbe->mCurrentMotion == AO::eAbeMotions::Motion_143_RockThrowStandingThrow || AO::gAbe->mCurrentMotion == AO::eAbeMotions::Motion_146_RockThrowCrouchingThrow);
}

bool AoSide::HasShrykull() const
{
    return AO::gAbe && AO::gAbe->mRingPulseTimer != 0 && AO::gAbe->mHaveShrykull;
}

} // namespace Bot
