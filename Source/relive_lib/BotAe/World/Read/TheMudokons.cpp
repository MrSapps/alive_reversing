#include "../GameViewHelpers.hpp"

namespace BotAe {

// AE: what one Mudokon does, from its brain to its mood.
void GameView::ReadAeMudokon(Reading& reading, BaseAliveGameObject* pObj, Entity* match)
{
    match->mLiveMoving = pObj->mVelX != FP_FromInteger(0);
    match->mFollowing = World::FollowsAbe(static_cast<::Mudokon*>(pObj)->IsFollowingAbe(), static_cast<::Mudokon*>(pObj)->BrainState());
    match->mState = static_cast<::Mudokon*>(pObj)->BrainState() * 100 + static_cast<::Mudokon*>(pObj)->BrainSubState();
    switch (static_cast<::Mudokon*>(pObj)->Emotion())
    {
        case Mud_Emotion::eNormal_0:
            match->mMood = MudMood::eNormal;
            break;
        case Mud_Emotion::eHappy_5:
        case Mud_Emotion::eWired_6:
            match->mMood = MudMood::eWired;
            break;
        case Mud_Emotion::eSick_7:
            match->mMood = MudMood::eSick;
            break;
        default:
            match->mMood = MudMood::eUpset;
            break;
    }
}

// AO: what one Mudokon does, from its brain to whether it follows Abe.
void GameView::ReadAoMudokon(Reading& reading, BaseAliveGameObject* pObj, Entity* match)
{
    // Brain_10_ListeningToAbe: its first states answer the hello (0, 1, 6); from then on it follows him (3: stood by
    // him, and after him once he is more than two cells off, for as long as it hasn't stood 150 frames; 2, 4, 5
    // walking or running after him). Answering it is told so, as AE's brain 4 is (RecruitTask: mState / 100 == 4).
    // Talked to and waited for in sub-state 3, the Rupture Farms return's first Mudokon went back to its work.
    const auto* pAoMud = static_cast<AO::Mudokon*>(pObj);
    const s16 sub = pAoMud->field_1BA_brain_sub_state;
    const bool listens = pAoMud->field_1B8_brain_state == 10 && (sub == 0 || sub == 1 || sub == 6);
    match->mFollowing = pAoMud->field_1B8_brain_state == 10 && !listens;
    match->mState = listens ? 400 + sub : 0;
    match->mAlerted = pAoMud->mAlerted;
}

// Each Mudokon that is about is matched to its place in the map (by id, or the nearest), and what it is doing is
// read.
void GameView::ReadTheMudokons(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // The Mudokons that are about, each given to its TLV's entity: by id, or failing that the nearest
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eMudokon)
        {
            continue;
        }
        const s32 x = FP_GetExponent(pObj->mXPos);
        const s32 y = FP_GetExponent(pObj->mYPos);
        Entity* match = nullptr;
        s32 bestDist = 0;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            Entity& e = world.mEntities[k];
            if (e.mKind != EntityKind::eMudokon || e.mLive)
            {
                continue;
            }
            const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[k]);
            // (AO's Mudokon keeps its TLV's id as its own mTlvId: matched by that, wherever it has gone since. Off past 600
            // the one following him onto the next screen of the Rupture Farms return was taken for none.)
            const Guid& tlvId = GetGameType() == GameType::eAe ? pObj->mBaseGameObjectTlvInfo : static_cast<AO::Mudokon*>(pObj)->mTlvId;
            if (tlvId == pTlv->mId)
            {
                match = &e;
                break;
            }
            const s32 dist = std::abs(e.CentreX() - x) + std::abs(e.mY2 - y);
            if (dist < 600 && (!match || dist < bestDist))
            {
                match = &e;
                bestDist = dist;
            }
        }
        if (!match)
        {
            continue;
        }
        match->mLive = true;
        match->mLiveX = x;
        match->mLiveY = y;
        match->mLiveTop = pObj->VGetBoundingRect().y;
        match->mLiveFacingLeft = pObj->GetAnimation().GetFlipX();
        match->mAct = pObj->mHealth > FP_FromInteger(0) ? MudAct(isAe, pObj->VGetMotion(eMotionType::eCurrentMotion)) : MudDoing::eDead;
        if (isAe)
        {
            ReadAeMudokon(reading, pObj, match);
        }
        else
        {
            ReadAoMudokon(reading, pObj, match);
        }
    }
}

} // namespace BotAe
