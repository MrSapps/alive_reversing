#include "../GameViewHelpers.hpp"
#include "../../../logger.hpp"

namespace Bot {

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

}

// AE: how many bottles each brew machine has left; with none left it is as good as gone.
void GameView::ReadAeBrewMachines(Reading& reading)
{
    World& world = reading.mWorld;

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

    // (AO: the claw's box, as it swings, about where the map has it: what is thrown comes back off it as off AE's orb)
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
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

    // (Fleech.hpp: motion 0 is asleep on the floor, 17 asleep hanging by its tongue)
    const s16 motion = pObj->VGetMotion(eMotionType::eCurrentMotion);
    if (motion != 0 && motion != 17)
    {
        // (11 raises its head to the hoist, 12 climbs)
        at.mClimbing = motion == 11 || motion == 12;
        at.mChasing = false;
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

}

} // namespace Bot
