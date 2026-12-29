#include "SligBody.hpp"
#include "../../BaseMap.hpp"
#include "../../GameObjects/BaseAliveGameObject.hpp"
#include "../../data_conversion/relive_tlvs.hpp"
#include "../World/GameSide.hpp"
#include "../../Engine.hpp"

extern s16 gNumCamSwappers; // Engine.cpp

namespace BotCore {

static bool IsABody(const BaseAliveGameObject& object)
{
    return object.Type() == ReliveTypes::eSlig || object.Type() == ReliveTypes::eGlukkon;
}

static BaseAliveGameObject* Find(const Guid& object)
{
    for (s32 i = 0; gBaseAliveGameObjects && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && IsABody(*pObj) && pObj->mBaseGameObjectId == object)
        {
            return pObj;
        }
    }
    return nullptr;
}

Guid SligBody::ObjectOf(const Guid& tlvGuid)
{
    for (s32 i = 0; gBaseAliveGameObjects && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eSlig)
        {
            // (its own TLV, or the bound marker's for one a SligBoundLeft/Right made again: as World's ReadTheSligs reads it)
            const Guid& id = pObj->VTlvId();
            if (id == tlvGuid)
            {
                return pObj->mBaseGameObjectId;
            }
        }
    }
    return Guid{};
}

SligBody::Doing SligBody::DoingOf(s16 motion)
{
    return Bot::GameSide::Now().SligDoingOf(motion);
}

static Bot::Move MoveOf(SligBody::Doing doing)
{
    switch (doing)
    {
        case SligBody::Doing::eStanding: return Bot::Move::eIdle;
        case SligBody::Doing::eTurning: return Bot::Move::eTurn;
        case SligBody::Doing::eWalking: return Bot::Move::eWalk;
        case SligBody::Doing::eRunning: return Bot::Move::eRun;
        case SligBody::Doing::eAir: return Bot::Move::eAir;
        default: return Bot::Move::eBusy;
    }
}

// (of a Glukkon: GameSide::Held says what it does, by its own motions)
static Bot::Move MoveOf(Bot::BodyDoing doing)
{
    switch (doing)
    {
        case Bot::BodyDoing::eStands: return Bot::Move::eIdle;
        case Bot::BodyDoing::eMoves: return Bot::Move::eWalk;
        case Bot::BodyDoing::eFalls: return Bot::Move::eAir;
        default: return Bot::Move::eBusy;
    }
}

Bot::AbeState SligBody::Read(BaseMap& map, const Guid& object)
{
    Bot::AbeState s;
    s.mFrame = sGnFrame;
    s.mLevel = static_cast<s32>(map.mCurrentLevel);
    s.mPath = map.mCurrentPath;
    s.mCamera = map.mCurrentCamera;
    BaseAliveGameObject* pSlig = Find(object);
    if (!pSlig || pSlig->GetDead())
    {
        return s;
    }
    s.mValid = true;
    s.mXFp = pSlig->mXPos.fpValue;
    s.mYFp = pSlig->mYPos.fpValue;
    s.mX = FP_GetExponent(pSlig->mXPos);
    s.mY = FP_GetExponent(pSlig->mYPos);
    s.mVelXFp = pSlig->mVelX.fpValue;
    s.mVelYFp = pSlig->mVelY.fpValue;
    s.mFacingLeft = pSlig->GetAnimation().GetFlipX();
    s.mHalfScale = pSlig->GetSpriteScale() != FP_FromInteger(1);
    const PSX_RECT box = pSlig->VGetBoundingRect();
    s.mTop = box.y;
    s.mBoxX1 = box.x;
    s.mBoxX2 = box.w;
    s.mBoxBottom = box.h;
    s.mMotion = pSlig->VGetMotion(eMotionType::eCurrentMotion);
    s.mAnimFrame = static_cast<s16>(pSlig->GetAnimation().GetCurrentFrame());
    s.mMove = pSlig->Type() == ReliveTypes::eSlig ? MoveOf(DoingOf(s.mMotion)) : MoveOf(Bot::GameSide::Now().Held().mDoing);
    s.mHealthFp = pSlig->mHealth.fpValue;
    if (!(pSlig->mHealth > FP_FromInteger(0)))
    {
        s.mMove = Bot::Move::eDead;
    }
    s.mOnGround = pSlig->BaseAliveGameObjectCollisionLine != nullptr;
    s.mTransition = gNumCamSwappers != 0 || map.mCamState != BaseMap::CamChangeStates::eInactive_0 || map.GetActiveModal() != nullptr;
    return s;
}

std::function<Bot::AbeState(BaseMap&)> SligBody::Reader(const Guid& object)
{
    return [object](BaseMap& map) { return Read(map, object); };
}

bool SligBody::Held(const Guid& object)
{
    const BaseAliveGameObject* pSlig = Find(object);
    return pSlig && !pSlig->GetDead() && sControlledCharacter == pSlig && pSlig->mHealth > FP_FromInteger(0);
}

bool SligBody::Controlled(const Guid& object)
{
    const BaseAliveGameObject* pSlig = Find(object);
    return pSlig && sControlledCharacter == pSlig;
}

bool SligBody::Gone(const Guid& object)
{
    const BaseAliveGameObject* pSlig = Find(object);
    return !pSlig || pSlig->GetDead() || pSlig->mHealth <= FP_FromInteger(0);
}

} // namespace BotCore
