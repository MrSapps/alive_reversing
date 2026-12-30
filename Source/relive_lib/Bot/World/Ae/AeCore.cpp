#include "AeSide.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../../AliveLibAE/Abe.hpp"
#include "../../../../AliveLibAE/Fleech.hpp"
#include "../../../../AliveLibAE/FlyingSlig.hpp"
#include "../../../../AliveLibAE/Mudokon.hpp"
#include "../../../../AliveLibAE/Paramite.hpp"
#include "../../../../AliveLibAE/Scrab.hpp"
#include "../../../../AliveLibAE/Slig.hpp"
#include "../../../../AliveLibAE/Slog.hpp"

// Exoddus' answers to what the core asks of creatures and of Abe's hands, by AE's own classes and enums
namespace Bot {

bool AeSide::Hunts(BaseAliveGameObject& creature) const
{
    if (creature.Type() == ReliveTypes::eFlyingSlig)
    {
        using F = ::FlyingSlig;
        F& flier = static_cast<F&>(creature);
        return flier.BrainIs(&F::Brain_9_SpottedEnemy) || flier.BrainIs(&F::Brain_4_ChasingEnemy) || flier.BrainIs(&F::Brain_10_LaunchingGrenade);
    }
    switch (creature.Type())
    {
        case ReliveTypes::eSlog: return static_cast<::Slog&>(creature).ChasingAbe();
        case ReliveTypes::eScrab: return static_cast<::Scrab&>(creature).BrainIs(&::Scrab::Brain_1_ChasingEnemy);
        case ReliveTypes::eParamite: return ParamiteHunger(creature) == 1;
        case ReliveTypes::eFleech: return static_cast<::Fleech&>(creature).IsChasingAbe();
        default: return false;
    }
}

s32 AeSide::ParamiteHunger(BaseAliveGameObject& creature) const
{
    const ::Paramite& paramite = static_cast<const ::Paramite&>(creature);
    return paramite.ChasingAbe() ? 1 : paramite.AfterMeat() ? 2 : 0;
}

const BaseAliveGameObject* AeSide::WhomAChantTakes() const
{
    return ::gAbe ? ::gAbe->ObjectAChantTakes() : nullptr;
}

// What a flying Slig is at, by its own brain, for the log (no place: it moves every frame, and a trace has a row for each change)
static const char* FlierIsAt(::FlyingSlig& flier)
{
    using F = ::FlyingSlig;
    return flier.BrainIs(&F::Brain_2_Moving) || flier.BrainIs(&F::Brain_5_Idle)                 ? "on its round"
         : flier.BrainIs(&F::Brain_3_GetAlerted)                                                ? "heard him"
         : flier.BrainIs(&F::Brain_9_SpottedEnemy)                                              ? "saw him"
         : flier.BrainIs(&F::Brain_4_ChasingEnemy)                                              ? "after him"
         : flier.BrainIs(&F::Brain_10_LaunchingGrenade)                                         ? "throws"
         : flier.BrainIs(&F::Brain_7_PanicMoving) || flier.BrainIs(&F::Brain_8_PanicIdle)       ? "panics"
                                                                                                : "other";
}

void AeSide::Probe(GameNote& note) const
{
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead())
        {
            continue;
        }
        const s32 x = FP_GetExponent(pObj->mXPos);
        const s32 y = FP_GetExponent(pObj->mYPos);
        if (pObj->Type() == ReliveTypes::eSlig)
        {
            note.Add(" slig #,# motion #", {x, y, pObj->VGetMotion(eMotionType::eCurrentMotion)});
            note.AddIf(static_cast<::Slig*>(pObj)->KnowsOfAbe(), " knows");
            note.AddIf(static_cast<::Slig*>(pObj)->AwaitsAGlukkonsWord(), " listens");
        }
        if (pObj->Type() == ReliveTypes::eGlukkon)
        {
            note.Add(" glukkon #,# motion #", {x, y, pObj->VGetMotion(eMotionType::eCurrentMotion)});
            note.AddIf(sControlledCharacter == pObj, " his");
        }
        if (pObj->Type() == ReliveTypes::eFlyingSlig)
        {
            note.Add(" flier ");
            note.Add(FlierIsAt(static_cast<::FlyingSlig&>(*pObj)));
        }
        if (pObj->Type() == ReliveTypes::eSlog)
        {
            note.Add(" slog #,#", {x, y});
            note.AddIf(Hunts(*pObj), " hunts");
        }
        if (pObj->Type() == ReliveTypes::eFleech)
        {
            const ::eFleechMotions motion = static_cast<::eFleechMotions>(pObj->VGetMotion(eMotionType::eCurrentMotion));
            const bool sleeps = motion == ::eFleechMotions::Motion_0_Sleeping || motion == ::eFleechMotions::Motion_17_SleepingWithTongue;
            note.Add(sleeps ? " fleech sleeps" : Hunts(*pObj) ? " fleech hunts" : " fleech"); // (no place: it moves every turn, and a trace has a row for each change)
        }
        if (pObj->Type() == ReliveTypes::eMudokon)
        {
            const ::Mudokon* pMud = static_cast<const ::Mudokon*>(pObj);
            note.Add(" mud @ #,# brain #/# motion # mood #", {pObj->VTlvId().FirstPart(), x, y, static_cast<s32>(pMud->BrainState()), static_cast<s32>(pMud->BrainSubState()), pObj->VGetMotion(eMotionType::eCurrentMotion), static_cast<s32>(pMud->Emotion())});
            note.AddIf(pMud->IsFollowingAbe(), " follows");
        }
    }
}

SligDoing AeSide::SligDoingOf(s16 motion) const
{
    using M = ::eSligMotions;
    switch (static_cast<M>(motion))
    {
        case M::Motion_0_StandIdle:
            return SligDoing::eStanding;
        case M::Motion_5_TurnAroundStanding:
        case M::Motion_9_SlidingTurn:
            return SligDoing::eTurning;
        case M::Motion_1_StandToWalk:
        case M::Motion_2_Walking:
        case M::Motion_14_SteppingToStand:
        case M::Motion_15_StandingToStep:
        case M::Motion_18_WalkToStand:
            return SligDoing::eWalking;
        case M::Motion_3_StandToRun:
        case M::Motion_4_Running:
        case M::Motion_8_SlidingToStand:
            return SligDoing::eRunning;
        case M::Motion_6_Shoot:
        case M::Motion_42_ShootZ:
            return SligDoing::eShooting;
        case M::Motion_45_PullLever:
            return SligDoing::eLever;
        case M::Motion_7_Falling:
        case M::Motion_38_OutToFall:
        case M::Motion_39_FallingInitiate:
        case M::Motion_40_LandingSoft:
        case M::Motion_41_LandingFatal:
            return SligDoing::eAir;
        case M::Motion_34_Knockback:
        case M::Motion_35_KnockbackToStand:
        case M::Motion_44_Smash:
        case M::Motion_19_Recoil:
            return SligDoing::eHurt;
        default:
            return SligDoing::eBusy;
    }
}

SligSays AeSide::SligSaysOf(s16 motion) const
{
    using M = ::eSligMotions;
    const M m = static_cast<M>(motion);
    return m == M::Motion_29_SpeakWhat || m == M::Motion_31_Blurgh ? SligSays::eRefuses : m == M::Motion_17_GameSpeak ? SligSays::eSpeaks : SligSays::eNothing;
}

bool AeSide::CarriesMeat() const
{
    return ::gAbe && ::gAbe->mBaseThrowableCount > 0 && ::gAbe->mThrowableCarry.mType == PathThrowable::eMeat;
}

s32 AeSide::Carried() const
{
    return ::gAbe ? ::gAbe->mBaseThrowableCount : 0;
}

bool AeSide::LetsGoOfAThrow() const
{
    return ::gAbe && (::gAbe->mCurrentMotion == ::eAbeMotions::Motion_105_RockThrowStandingThrow || ::gAbe->mCurrentMotion == ::eAbeMotions::Motion_108_RockThrowCrouchingThrow);
}

bool AeSide::HasShrykull() const
{
    return ::gAbe && ::gAbe->mRingPulseTimer != 0 && ::gAbe->mHaveShrykull != 0;
}

} // namespace Bot
