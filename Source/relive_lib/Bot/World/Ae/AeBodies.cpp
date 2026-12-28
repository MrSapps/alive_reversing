#include "AeSide.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../../AliveLibAE/Abe.hpp"
#include "../../../../AliveLibAE/CrawlingSlig.hpp"
#include "../../../../AliveLibAE/EvilFart.hpp"
#include "../../../../AliveLibAE/FlyingSlig.hpp"
#include "../../../../AliveLibAE/Glukkon.hpp"
#include "../../../../AliveLibAE/Slig.hpp"

// The body the pad drives in Exoddus and what it does, by each class's own motions.
namespace Bot {

static BodyDoing SligDoes(s16 motion)
{
    switch (GameSide::Now().SligDoingOf(motion))
    {
        case SligDoing::eStanding: return BodyDoing::eStands;
        case SligDoing::eTurning:
        case SligDoing::eWalking:
        case SligDoing::eRunning: return BodyDoing::eMoves;
        case SligDoing::eLever: return BodyDoing::ePulls;
        case SligDoing::eAir: return BodyDoing::eFalls;
        case SligDoing::eHurt: return BodyDoing::eHurt;
        default: return GameSide::Now().SligSaysOf(motion) == SligSays::eSpeaks ? BodyDoing::eSpeaks : BodyDoing::eOther;
    }
}

static BodyDoing FlierDoes(s16 motion)
{
    using M = ::eFlyingSligMotions;
    switch (static_cast<M>(motion))
    {
        case M::Motion_0_Idle: return BodyDoing::eStands;
        case M::Motion_7_LeverPull: return BodyDoing::ePulls;
        case M::Motion_8_GameSpeak: return BodyDoing::eSpeaks;
        case M::Motion_9_Possession: return BodyDoing::eOther;
        case M::Motion_19_DownKnockback:
        case M::Motion_20_UpKnockback: return BodyDoing::eHurt;
        default: return BodyDoing::eMoves;
    }
}

static BodyDoing GlukkonDoes(s16 motion)
{
    using M = ::eGlukkonMotions;
    switch (static_cast<M>(motion))
    {
        case M::Motion_0_Idle: return BodyDoing::eStands;
        case M::Motion_1_Walk:
        case M::Motion_2_Turn:
        case M::Motion_4_Jump:
        case M::Motion_14_BeginWalk:
        case M::Motion_15_EndWalk:
        case M::Motion_16_StandToJump:
        case M::Motion_17_JumpToStand:
        case M::Motion_18_WalkToJump:
        case M::Motion_19_JumpToWalk:
        case M::Motion_24_EndSingleStep: return BodyDoing::eMoves;
        case M::Motion_5_JumpToFall:
        case M::Motion_6_WalkToFall:
        case M::Motion_7_Fall:
        case M::Motion_8_DeathFall:
        case M::Motion_9_Land: return BodyDoing::eFalls;
        case M::Motion_11_Speak1:
        case M::Motion_12_Speak2:
        case M::Motion_13_LongLaugh:
        case M::Motion_23_Speak3: return BodyDoing::eSpeaks;
        case M::Motion_3_KnockBack:
        case M::Motion_20_KnockBackStandBegin:
        case M::Motion_21_GetShot:
        case M::Motion_22_KnockBackStandEnd: return BodyDoing::eHurt;
        default: return BodyDoing::eOther;
    }
}

static BodyDoing NakedDoes(s16 motion)
{
    using M = ::CrawlingSligMotion;
    switch (static_cast<M>(motion))
    {
        case M::Motion_0_Idle: return BodyDoing::eStands;
        case M::Motion_1_UsingButton: return BodyDoing::ePulls;
        case M::Motion_3_Crawling:
        case M::Motion_10_PushingWall:
        case M::Motion_11_TurnAround:
        case M::Motion_15_EndCrawling:
        case M::Motion_16_IdleToPushingWall:
        case M::Motion_17_EndPushingWall: return BodyDoing::eMoves;
        case M::Motion_4_StartFalling:
        case M::Motion_5_Falling:
        case M::Motion_6_Landing: return BodyDoing::eFalls;
        case M::Motion_8_Speaking: return BodyDoing::eSpeaks;
        default: return BodyDoing::eOther;
    }
}

// (a fart has no motions: it stands when nothing moves it, and is his no more once it has gone off)
static BodyDoing FartDoes(const ::EvilFart& fart)
{
    return fart.Exploded() ? BodyDoing::eHurt : fart.mVelX == FP_FromInteger(0) && fart.mVelY == FP_FromInteger(0) ? BodyDoing::eStands : BodyDoing::eMoves;
}

HeldBody AeSide::Held() const
{
    HeldBody held;
    BaseAliveGameObject* body = sControlledCharacter;
    if (!body || body == ::gAbe || body->GetDead() || !(body->mHealth > FP_FromInteger(0)))
    {
        return held;
    }
    const s16 motion = body->VGetMotion(eMotionType::eCurrentMotion);
    switch (body->Type())
    {
        case ReliveTypes::eSlig:
            held.mBody = BotCore::Who::Kind::eSlig;
            held.mDoing = SligDoes(motion);
            break;
        case ReliveTypes::eFlyingSlig:
            held.mBody = BotCore::Who::Kind::eFlier;
            held.mDoing = FlierDoes(motion);
            break;
        case ReliveTypes::eGlukkon:
            held.mBody = BotCore::Who::Kind::eGlukkon;
            held.mDoing = GlukkonDoes(motion);
            break;
        case ReliveTypes::eCrawlingSlig:
            held.mBody = BotCore::Who::Kind::eNaked;
            held.mDoing = NakedDoes(motion);
            break;
        case ReliveTypes::eEvilFart:
            held.mBody = BotCore::Who::Kind::eFart;
            held.mDoing = FartDoes(static_cast<const ::EvilFart&>(*body));
            break;
        default: // (a Scrab, a Paramite: World::mHeldBeast)
            return held;
    }
    held.mTlv = body->VTlvId();
    held.mX = FP_GetExponent(body->mXPos);
    held.mY = FP_GetExponent(body->mYPos);
    held.mVelXFp = body->mVelX.fpValue;
    held.mVelYFp = body->mVelY.fpValue;
    held.mFacingLeft = body->GetAnimation().GetFlipX();
    held.mHalf = body->GetSpriteScale() != FP_FromInteger(1);
    return held;
}

s32 AeSide::GunKicksBackIn() const
{
    return sControlledCharacter && sControlledCharacter->Type() == ReliveTypes::eSlig ? static_cast<const ::Slig*>(sControlledCharacter)->KicksBackIn() : 0;
}

} // namespace Bot
