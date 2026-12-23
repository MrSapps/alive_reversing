#include "../GameViewHelpers.hpp"

namespace BotAe {

// Where each lift is now, and remembers where it has been seen.
void GameView::ReadTheLiftsThatAreAbout(Reading& reading)
{
    World& world = reading.mWorld;

    world.mLifts.clear();
    for (s32 i = 0; i < PlatformBase::Platforms().Size(); i++)
    {
        BaseGameObject* pObj = PlatformBase::Platforms().ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eLiftPoint)
        {
            const PathLine* pLine = static_cast<PlatformBase*>(pObj)->GetPlatformLine();
            if (pLine)
            {
                world.mLifts.push_back({pLine->mRect.x, pLine->mRect.w, pLine->mRect.y});
                bool had = false;
                for (LiftAt& seen : world.mLiftsSeen)
                {
                    if (seen.mX1 == pLine->mRect.x)
                    {
                        seen = world.mLifts.back();
                        had = true;
                    }
                }
                if (!had)
                {
                    world.mLiftsSeen.push_back(world.mLifts.back());
                }
            }
        }
    }
}

// A lift that is not about (its screen is not loaded) is where the map says it stands: remembers that.
void GameView::ReadTheLiftsThatAreNotAboutNow(Reading& reading)
{
    World& world = reading.mWorld;

    // (AO: and a lift not about now where the map's TLVs say it stands: it is put there again when its screen is loaded. Its
    // memory, mLiftsSeen, is begun again with each path. The Rupture Farms return's path 4: back from path 8, the lift of 43
    // ridden down to 675 on the way in was taken to be at its start, 317, and the way up by it to want it brought down
    // first, which nothing does (only riding moves it): no way out.)
    for (const void* p : world.mLiftTlvs)
    {
        const auto* pLift = static_cast<const relive::Path_LiftPoint*>(p);
        if (!(pLift->mTlvSpecificMeaning & 2) || pLift->mLiftPointStopType == relive::Path_LiftPoint::LiftPointStopType::eStartPointOnly)
        {
            continue;
        }
        const LiftAt at{pLift->mTopLeftX, pLift->mBottomRightX, pLift->mTopLeftY};
        bool about = false;
        for (const LiftAt& lift : world.mLifts)
        {
            about = about || std::abs(lift.mX1 + lift.mX2 - at.mX1 - at.mX2) <= 24;
        }
        if (about)
        {
            continue;
        }
        bool had = false;
        for (LiftAt& seen : world.mLiftsSeen)
        {
            if (std::abs(seen.mX1 + seen.mX2 - at.mX1 - at.mX2) <= 24)
            {
                seen = at;
                had = true;
            }
        }
        if (!had)
        {
            world.mLiftsSeen.push_back(at);
        }
    }
}

} // namespace BotAe
