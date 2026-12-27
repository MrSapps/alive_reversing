#include "AeSide.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"
#include "../../../../AliveLibAE/Abe.hpp"
#include "../../../../AliveLibAE/Mudokon.hpp"
#include "../../../../AliveLibAE/MudokonEnums.hpp"

// Exoddus' Mudokons, read into the same facts as Oddysee's: it waits for a word, it comes with him, it has answered. The tests are the game's own
// (Mudokon::ListensToAbe, WaitsForAWord, IsFollowingAbe), where its brain's states have their names.
// Its mood by the game's own enum. NOT DONE (plan section 4): what it works at.
namespace Bot {

// How it feels, by the game's own enum
static MudMood MoodOf(::Mud_Emotion emotion)
{
    switch (emotion)
    {
        case ::Mud_Emotion::eAngry_1:
        case ::Mud_Emotion::eAggressive_2:
            return MudMood::eAngry;
        case ::Mud_Emotion::eSad_3:
            return MudMood::eSad;
        case ::Mud_Emotion::eSuicidal_4:
            return MudMood::eSuicidal;
        case ::Mud_Emotion::eWired_6:
            return MudMood::eWired;
        case ::Mud_Emotion::eSick_7:
            return MudMood::eSick;
        case ::Mud_Emotion::eNormal_0:
        case ::Mud_Emotion::eHappy_5:
            break;
    }
    return MudMood::eNormal;
}

// The wheel whose TLV it stands in while it turns one (Mudokon::FindWheel)
static u32 WheelItTurns(const World& world, const Entity& mud, s16 motion)
{
    for (const Entity& wheel : world.mEntities)
    {
        const bool in = wheel.mKind == EntityKind::eWorkWheel && wheel.mHalf == mud.mHalf && mud.mLiveX >= wheel.mX1 && mud.mLiveX <= wheel.mX2 && mud.mLiveY >= wheel.mY1 && mud.mLiveY <= wheel.mY2;
        if (in && static_cast<::eMudMotions>(motion) == ::eMudMotions::Motion_58_TurnWheelLoop)
        {
            return wheel.mId;
        }
    }
    return 0;
}

s32 AeSide::CellsAFollowerStopsFromHim() const
{
    return ::Mudokon::kCellsItStopsFromHim;
}

void AeSide::ReadTheMudokons(Reading& reading)
{
    World& world = reading.mWorld;
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eMudokon)
        {
            continue;
        }
        const ::Mudokon& game = static_cast<const ::Mudokon&>(*pObj);
        // (Exoddus' Mudokon keeps its TLV's id as its own: by that, wherever it has gone since)
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            Entity& e = world.mEntities[k];
            if (e.mKind != EntityKind::eMudokon || e.mLive || pObj->mBaseGameObjectTlvInfo != static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                continue;
            }
            e.mLive = true;
            e.mLiveX = FP_GetExponent(pObj->mXPos);
            e.mLiveY = FP_GetExponent(pObj->mYPos);
            e.mLiveTop = pObj->VGetBoundingRect().y;
            e.mLiveFacingLeft = pObj->GetAnimation().GetFlipX();
            const s16 motion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            e.mAct = pObj->mHealth > FP_FromInteger(0) ? GameSide::Now().MudAct(motion) : MudDoing::eDead;
            e.mAlerted = game.ListensToAbe();
            e.mWaitsForAWord = game.WaitsForAWord() && static_cast<::eMudMotions>(motion) == ::eMudMotions::Motion_0_Idle;
            e.mComesWithHim = game.IsFollowingAbe();
            e.mMood = MoodOf(game.Emotion());
            e.mTurnsWheel = WheelItTurns(world, e, motion);
            e.mDucks = static_cast<::eMudMotions>(motion) == ::eMudMotions::Motion_53_Duck;
            e.mOnHisPlatform = ::gAbe && pObj->BaseAliveGameObject_PlatformId != Guid{} && pObj->BaseAliveGameObject_PlatformId == ::gAbe->BaseAliveGameObject_PlatformId;
            break;
        }
    }
}

} // namespace Bot
