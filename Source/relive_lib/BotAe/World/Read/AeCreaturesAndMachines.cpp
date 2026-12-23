#include "../GameViewHelpers.hpp"
#include "../../../logger.hpp"

namespace BotAe {

// Clears what the last read had of the Paramites, Slurgs, Fleeches, slap locks and Glukkons (and keeps the Slurgs, to
// tell which way each goes).
void GameView::ForgetWhatTheLastReadHadOfTheCreatures(Reading& reading)
{
    World& world = reading.mWorld;

    world.mParamites.clear();
    reading.mSlurgsBefore = world.mSlurgs;
    world.mSlurgs.clear();
    world.mFleechesAwake.clear();
    world.mFleechesAsleep.clear();
    world.mLocksIntact.clear();
    world.mGlukkons.clear();
}

// AE: where each Glukkon is and what it is doing.
void GameView::ReadAeGlukkons(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eGlukkon && pObj->mHealth > FP_FromInteger(0))
        {
            GlukkonAt glukkon;
            glukkon.mX = FP_GetExponent(pObj->mXPos);
            glukkon.mY = FP_GetExponent(pObj->mYPos);
            glukkon.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            glukkon.mFacingLeft = pObj->GetAnimation().GetFlipX();
            glukkon.mPossessed = pObj == sControlledCharacter;
            glukkon.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            glukkon.mSpawnSwitch = static_cast<const ::Glukkon*>(pObj)->SpawnSwitchId();
            glukkon.mOut = pObj->GetCanBePossessed();
            world.mGlukkons.push_back(glukkon);
        }
    }
}

// AE: how many bottles each brew machine has left; with none left it is as good as gone.
void GameView::ReadAeBrewMachines(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // A Brew machine with none left is as good as gone (Terminal 5's has two)
    for (s32 i = 0; isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eBrewMachine)
        {
            const s32 left = static_cast<BrewMachine*>(pObj)->GetRemainingBrewCount();
            const s32 x = FP_GetExponent(static_cast<BrewMachine*>(pObj)->mXPos);
            const s32 y = FP_GetExponent(static_cast<BrewMachine*>(pObj)->mYPos);
            for (Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eBrew && std::abs(e.CentreX() - x) <= 60 && std::abs(e.mY2 - y) <= 80)
                {
                    e.mState = left;
                    e.mGone = e.mGone || left <= 0;
                }
            }
        }
    }
}

// Clears the crawling Sligs and whether Abe is one.
void GameView::ForgetTheCrawlingSligsOfTheLastRead(Reading& reading)
{
    World& world = reading.mWorld;

    world.mCrawlers.clear();
    world.mCrawlerMine = false;
}

// AO: the box of the security claw as it swings.
void GameView::ReadAoSecurityClaws(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // (AO: the claw's box, as it swings, about where the map has it: what is thrown comes back off it as off AE's orb)
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSecurityClaw)
        {
            const AO::SecurityClaw* pClaw = static_cast<const AO::SecurityClaw*>(pObj);
            const PSX_RECT rect = pObj->VGetBoundingRect();
            const s32 scale = pObj->GetSpriteScale() != FP_FromInteger(1) ? 2 : 1;
            const s32 about[4] = {(rect.x - FP_GetExponent(pClaw->mClawX)) * scale, (rect.y - FP_GetExponent(pClaw->mClawY)) * scale, (rect.w - FP_GetExponent(pClaw->mClawX)) * scale, (rect.h - FP_GetExponent(pClaw->mClawY)) * scale};
            if (about[0] < world.mClawBox[0] || about[1] < world.mClawBox[1] || about[2] > world.mClawBox[2] || about[3] > world.mClawBox[3])
            {
                world.mClawBox[0] = std::min(world.mClawBox[0], about[0]);
                world.mClawBox[1] = std::min(world.mClawBox[1], about[1]);
                world.mClawBox[2] = std::max(world.mClawBox[2], about[2]);
                world.mClawBox[3] = std::max(world.mClawBox[3], about[3]);
                LOG_INFO("bot: a security claw's box is %d,%d to %d,%d about it", world.mClawBox[0], world.mClawBox[1], world.mClawBox[2], world.mClawBox[3]);
            }
        }
    }
}

// AE: the box of the security orb, and where each crawling Slig is (or that Abe is one).
void GameView::ReadAeSecurityOrbsAndCrawlingSligs(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSecurityOrb && !world.mOrbBoxKnown)
        {
            const PSX_RECT rect = pObj->VGetBoundingRect();
            const s32 scale = pObj->GetSpriteScale() != FP_FromInteger(1) ? 2 : 1;
            world.mOrbBox[0] = (rect.x - FP_GetExponent(pObj->mXPos)) * scale;
            world.mOrbBox[1] = (rect.y - FP_GetExponent(pObj->mYPos)) * scale;
            world.mOrbBox[2] = (rect.w - FP_GetExponent(pObj->mXPos)) * scale;
            world.mOrbBox[3] = (rect.h - FP_GetExponent(pObj->mYPos)) * scale;
            world.mOrbBoxKnown = true;
            LOG_INFO("bot: a security orb's box is %d,%d to %d,%d about it", world.mOrbBox[0], world.mOrbBox[1], world.mOrbBox[2], world.mOrbBox[3]);
        }
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eCrawlingSlig && pObj->mHealth > FP_FromInteger(0))
        {
            if (pObj == sControlledCharacter)
            {
                world.mCrawlerMine = true;
                world.mCrawlerX = FP_GetExponent(pObj->mXPos);
                world.mCrawlerY = FP_GetExponent(pObj->mYPos);
                world.mCrawlerLeft = pObj->GetAnimation().GetFlipX();
                continue;
            }
            RockAt crawler;
            crawler.mX = FP_GetExponent(pObj->mXPos);
            crawler.mY = FP_GetExponent(pObj->mYPos);
            crawler.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            crawler.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            world.mCrawlers.push_back(crawler);
        }
    }
}

// AE: one Scrab.
void GameView::ReadAeScrab(Reading& reading, BaseAliveGameObject* pObj, const RockAt& at, u32 scrabId)
{
    World& world = reading.mWorld;

    ScrabAt scrab;
    scrab.mId = scrabId;
    scrab.mX = at.mX;
    scrab.mY = at.mY;
    scrab.mHalf = at.mHalf;
    scrab.mPossessed = pObj->GetPossessed();
    scrab.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
    scrab.mFacesLeft = pObj->GetAnimation().GetFlipX();
    world.mScrabs.push_back(scrab);
}

// AE: one Paramite.
void GameView::ReadAeParamite(Reading& reading, BaseAliveGameObject* pObj, const RockAt& at)
{
    World& world = reading.mWorld;

    const ::Paramite* game = static_cast<const ::Paramite*>(pObj);
    ParamiteAt paramite;
    for (std::size_t k = 0; k < world.mEntities.size(); k++)
    {
        if (world.mEntities[k].mKind == EntityKind::eParamite && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->mBaseGameObjectTlvInfo)
        {
            paramite.mId = world.mEntities[k].mId;
        }
    }
    paramite.mX = at.mX;
    paramite.mY = at.mY;
    paramite.mHalf = at.mHalf;
    paramite.mPossessed = pObj->GetPossessed();
    paramite.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
    paramite.mFacesLeft = pObj->GetAnimation().GetFlipX();
    paramite.mBrain = game->BrainIndex();
    paramite.mSub = game->BrainSubState();
    world.mParamites.push_back(paramite);
}

// AE: one Slurg, and which way it goes.
void GameView::ReadAeSlurg(Reading& reading, BaseAliveGameObject* pObj, const RockAt& at)
{
    World& world = reading.mWorld;
    const std::vector<SlurgAt>& slurgsBefore = reading.mSlurgsBefore;

    SlurgAt slurg;
    slurg.mX = at.mX;
    slurg.mY = at.mY;
    slurg.mHalf = at.mHalf;
    const PSX_RECT box = pObj->VGetBoundingRect();
    slurg.mX1 = box.x;
    slurg.mX2 = box.w;
    // Which way it goes: from where it was the frame before (it moves a pixel every other frame)
    for (const SlurgAt& was : slurgsBefore)
    {
        if (was.mHalf == slurg.mHalf && was.mY == slurg.mY && std::abs(was.mX - slurg.mX) <= 2)
        {
            slurg.mDir = slurg.mX > was.mX ? 1 : (slurg.mX < was.mX ? -1 : was.mDir);
            break;
        }
    }
    world.mSlurgs.push_back(slurg);
}

// AE: one Fleech: asleep, or awake and climbing or chasing.
void GameView::ReadAeFleech(Reading& reading, BaseAliveGameObject* pObj, RockAt& at)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // (Fleech.hpp: motion 0 is asleep on the floor, 17 asleep hanging by its tongue)
    const s16 motion = pObj->VGetMotion(eMotionType::eCurrentMotion);
    if (motion != 0 && motion != 17)
    {
        // (11 raises its head to the hoist, 12 climbs)
        at.mClimbing = motion == 11 || motion == 12;
        at.mChasing = isAe && static_cast<::Fleech*>(pObj)->IsChasingAbe();
        world.mFleechesAwake.push_back(at);
    }
    else
    {
        world.mFleechesAsleep.push_back(at);
    }
}

// AE: which slap locks are still shut, and where each Scrab, Paramite, Slurg and Fleech is and what it is doing.
void GameView::ReadAeSlapLocksScrabsParamitesSlurgsAndFleeches(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSlapLock && static_cast<const SlapLock*>(pObj)->Intact())
        {
            // (which of the path's it is: by where it stands, in the middle of its TLV on its lower edge)
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eSlapLock && std::abs(e.CentreX() - FP_GetExponent(pObj->mXPos)) <= 2 && std::abs(e.mY2 - FP_GetExponent(pObj->mYPos)) <= 2)
                {
                    world.mLocksIntact.insert(e.mId);
                }
            }
            continue;
        }
        // Which of the path's Scrabs it is: by its TLV, since one that is chased off its floor is no longer where
        // the map put it
        u32 scrabId = 0;
        if (pObj && pObj->Type() == ReliveTypes::eScrab)
        {
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eScrab && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->mBaseGameObjectTlvInfo)
                {
                    scrabId = world.mEntities[k].mId;
                }
            }
            // (one that lost a fight lies there a while before its TLV says it is gone)
            if (scrabId != 0 && pObj->mHealth <= FP_FromInteger(0))
            {
                world.mScrabsKilled.insert(scrabId);
            }
        }
        if (!pObj || pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0))
        {
            continue;
        }
        RockAt at;
        at.mX = FP_GetExponent(pObj->mXPos);
        at.mY = FP_GetExponent(pObj->mYPos);
        at.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        if (pObj->Type() == ReliveTypes::eScrab)
        {
            ReadAeScrab(reading, pObj, at, scrabId);
        }
        else if (pObj->Type() == ReliveTypes::eParamite)
        {
            ReadAeParamite(reading, pObj, at);
        }
        else if (pObj->Type() == ReliveTypes::eSlurg)
        {
            ReadAeSlurg(reading, pObj, at);
        }
        else if (pObj->Type() == ReliveTypes::eFleech)
        {
            ReadAeFleech(reading, pObj, at);
        }
    }
}

} // namespace BotAe
