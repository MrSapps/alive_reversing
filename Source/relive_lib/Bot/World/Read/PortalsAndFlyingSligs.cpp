#include "../GameViewHelpers.hpp"

namespace Bot {

// Which bird portals are open, and which wait for a chant (or, in AO, are not open).
void GameView::ReadTheBirdPortals(Reading& reading)
{
    World& world = reading.mWorld;

    // Bird portals that are open: one can be gone into (both games' are an IBirdPortal)
    world.mPortalsOpen.clear();
    world.mPortalsIdle.clear();
    world.mAoPortalsIdle.clear();
    world.mPortalsWithBirds.clear();
    world.mOpenPortals.clear();
    world.mScreenChanges = reading.mMap.mCamState != BaseMap::CamChangeStates::eInactive_0;
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eBirdPortal)
        {
            IBirdPortal* pPortal = static_cast<IBirdPortal*>(pObj);
            if (pPortal->mState != PortalStates::IdlePortal_1 || pPortal->DovesExist())
            {
                world.mPortalsWithBirds.push_back(pPortal->VTlvId());
            }
            if (!pPortal->IsActivePortalState())
            {
                RockAt idle;
                idle.mX = FP_GetExponent(pPortal->mXPos);
                idle.mY = FP_GetExponent(pPortal->mHitY);
                world.mAoPortalsIdle.push_back(idle);
            }
            if (pPortal->IsActivePortalState())
            {
                RockAt at;
                at.mX = FP_GetExponent(pPortal->mXPos);
                at.mY = FP_GetExponent(pPortal->mYPos);
                world.mPortalsOpen.push_back(at);
                world.mOpenPortals.push_back(pPortal->VTlvId());
            }
        }
    }
}

// AE: the flying Slig Abe is flying, if he is.
void GameView::ReadTheFlyingSligAbeFlies(Reading& reading)
{
    World& world = reading.mWorld;

    world.mFlown = FlownAt();
}

// AE: where each flying Slig that nobody flies is, and what it is doing.
void GameView::ReadTheFlyingSligsThatHuntHim(Reading& reading)
{
    World& world = reading.mWorld;

    world.mFliers.clear();
}

// AE: where each mine car is and whether Abe rides it.
void GameView::ReadAeMineCars(Reading& reading)
{
    World& world = reading.mWorld;

}

// AE: where each Greeter is, which way it goes and whether it is after Abe.
void GameView::ReadAeGreeters(Reading& reading)
{
    World& world = reading.mWorld;


}

} // namespace Bot
