#include "../GameViewHelpers.hpp"

namespace BotAe {

// Forgets the Scrabs of the last read (they are read below), and where each bat of AO is.
void GameView::ReadAoBats(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    world.mScrabs.clear();
    world.mBats.clear();
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eBat)
        {
            const AO::Bat* bat = static_cast<const AO::Bat*>(pObj);
            world.mBats.push_back({FP_GetExponent(bat->mXPos), FP_GetExponent(bat->mYPos), static_cast<s32>(bat->mBatState)});
        }
    }
}

// AO: where each of the glowing balls that hunt is.
void GameView::ReadAoZBalls(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    world.mZBalls.clear();
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eZBall)
        {
            AO::ZBall* ball = static_cast<AO::ZBall*>(pObj);
            World::ZBallAt at;
            at.mX = FP_GetExponent(ball->mXPos);
            at.mY = FP_GetExponent(ball->mYPos);
            at.mFrame = ball->GetAnimation().GetCurrentFrame();
            at.mCounter = static_cast<s32>(ball->GetAnimation().GetFrameChangeCounter());
            at.mDelay = static_cast<s32>(ball->GetAnimation().GetFrameDelay());
            at.mFrames = static_cast<s32>(ball->GetAnimation().mAnimRes.mJsonPtr->mFrames.size());
            at.mHalf = ball->GetSpriteScale() != FP_FromInteger(1);
            world.mZBalls.push_back(at);
        }
    }
}

} // namespace BotAe
