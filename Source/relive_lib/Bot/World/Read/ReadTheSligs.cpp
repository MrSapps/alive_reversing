#include "../GameViewHelpers.hpp"

namespace Bot {
// AO: what one Slig does, from its beat to whether it is the game's ender.
void GameView::ReadAoSlig(Reading& reading, BaseAliveGameObject* pObj, SligAt& slig, bool& disappears)
{
    static_cast<AO::Slig*>(pObj)->Beat(slig.mBeatMin, slig.mBeatMax, slig.mBeatPause, slig.mSightDelay);
    static_cast<AO::Slig*>(pObj)->BeatPauses(slig.mPauseLeft, slig.mPauseRight);
    static_cast<AO::Slig*>(pObj)->BeatPausesMax(slig.mPauseLeftMax, slig.mPauseRightMax);
    slig.mWake = static_cast<AO::Slig*>(pObj)->WakeCells() * (slig.mHalf ? 13 : 25);
    slig.mListening = static_cast<AO::Slig*>(pObj)->Listening();
    slig.mStandLeftNow = static_cast<AO::Slig*>(pObj)->StandFramesLeft();
    slig.mBrainCode = static_cast<AO::Slig*>(pObj)->BrainCode();
    slig.mBrainSub = static_cast<AO::Slig*>(pObj)->BrainSub();
    slig.mKnowsOfAbe = static_cast<AO::Slig*>(pObj)->KnowsOfAbe();
    slig.mGuid = pObj->mBaseGameObjectId;
    slig.mShootsPossessed = static_cast<AO::Slig*>(pObj)->ShootsPossessedSligs();
    slig.mBeatsMud = static_cast<AO::Slig*>(pObj)->BeatsMudokons();
    // (one in the background that shoots into the foreground: Scrabania's path 6, the one whose beat ends by
    // the lever of 16, in front of the cover of 1304..1413)
    disappears = static_cast<AO::Slig*>(pObj)->DisappearsAtOnce();
    slig.mZShoot = slig.mHalf && !disappears && static_cast<AO::Slig*>(pObj)->CanZShoot();
    slig.mZLooks = slig.mZShoot && static_cast<AO::Slig*>(pObj)->LooksToZShoot();
    slig.mSelfCover = slig.mZShoot && static_cast<AO::Slig*>(pObj)->BehindCover();
    static_cast<AO::Slig*>(pObj)->ZShootTiming(slig.mZShootDelay, slig.mZShots);
}

// Every Slig that is about: where it is, what it is doing and its beat; and which Slig of the map each one is. A dead
// one is gone from the map.
void GameView::ReadTheSligs(Reading& reading)
{
    World& world = reading.mWorld;

    world.mSligs.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        // (one there dead, its body not gone yet: the one of the map it is is gone for good, not one yet to be seen where
        // the map starts it. The Scrabanian Temple's path 3: crushed by the rock of 3014, it was taken for one at 1489
        // facing where the way down lands, and he waited at the lever for it until the Slig in the background shot him.)
        if (pObj && pObj->Type() == ReliveTypes::eSlig && (pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0)))
        {
            // (AO: its own TLV's, as for a live one below: field_134_tlvInfo is the bound marker's for one a SligBoundLeft/Right
            // made. RuptureFarms' path 16: Slig#9009, of bound 14, blown up by the grenade, was not taken for gone, and the grenade
            // "did not get" it: the throw failed, and the plan was thought out again without it)
            const AO::Slig* pDeadAo = static_cast<const AO::Slig*>(pObj);
            const Guid& deadId = pDeadAo->field_174_tlv ? pDeadAo->field_174_tlv->mId : pDeadAo->field_134_tlvInfo;
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eSlig && deadId == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
                {
                    world.mEntities[k].mGone = true;
                }
            }
        }
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSlig && pObj->mHealth > FP_FromInteger(0))
        {
            SligAt slig;
            slig.mX = FP_GetExponent(pObj->mXPos);
            slig.mY = FP_GetExponent(pObj->mYPos);
            slig.mFacingLeft = pObj->GetAnimation().GetFlipX();
            slig.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            slig.mPossessed = pObj->GetPossessed();
            const s16 motion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            // Motion_32_Sleeping in AE, Motion_33_Sleeping in AO
            slig.mAsleep = motion == (33);
            slig.mMotion = motion;
            slig.mShooting = motion == 6 || motion == (43);
            bool disappears = false;
            {
                ReadAoSlig(reading, pObj, slig, disappears);
            }
            world.mSligs.push_back(slig);
            // (the one of the map it is, and where it is now: one a trap door has let down is off its floor)
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                Entity& e = world.mEntities[k];
                // (AO's Slig keeps the TLV it came from in a field of its own; field_134_tlvInfo is the bound marker's for
                // one a SligBoundLeft/Right made again (Slig.cpp's save notes it): field_174_tlv is its own. The Rupture
                // Farms return's path 18, the Slig of 3562 made again by its bound at 2305: unknown at 2612, walked into.)
                const AO::Slig* pAoSlig = static_cast<const AO::Slig*>(pObj);
                const Guid& tlvId = pAoSlig->field_174_tlv ? pAoSlig->field_174_tlv->mId : pAoSlig->field_134_tlvInfo;
                if (e.mKind == EntityKind::eSlig && !e.mLive && tlvId == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
                {
                    // (about, so not gone, whatever its TLV says: AO's SligSpawner deletes its TLV as it lets its Slig out.
                    // Rupture Farms' path 15: spawner #2002's Slig, out on its beat under the ledge of 2563,214, was taken for
                    // dead as he came onto its screen, "the grenade got Slig#2002" with none thrown, and it shot him.)
                    e.mGone = false;
                    e.mLive = true;
                    e.mLiveX = slig.mX;
                    e.mLiveY = slig.mY;
                    world.mSligs.back().mId = e.mId;
                    break;
                }
            }
            // (the game's ender: it looks at nothing and shoots nothing, and is gone in a few frames: no Sligs of the world to be waited for or stopped by)
            if (disappears)
            {
                world.mSligs.pop_back();
            }
        }
    }
}

} // namespace Bot
