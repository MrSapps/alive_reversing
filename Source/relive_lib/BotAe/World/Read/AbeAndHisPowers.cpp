#include "../GameViewHelpers.hpp"
#include "../../../../AliveLibAE/InvisibleEffect.hpp"

namespace BotAe {

// AE: whether Abe has the Brew's fart, and where the one he let go is flying.
void GameView::ReadAeEvilFart(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    world.mBrew = isAe && gAbe && gAbe->HasEvilFart();
    world.mFart = {};
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eEvilFart)
        {
            const EvilFart* pFart = static_cast<const EvilFart*>(pObj);
            world.mFart.mLive = true;
            world.mFart.mX100 = static_cast<s32>(static_cast<s64>(pObj->mXPos.fpValue) * 100 / 65536);
            world.mFart.mY100 = static_cast<s32>(static_cast<s64>(pObj->mYPos.fpValue) * 100 / 65536);
            world.mFart.mVelX100 = static_cast<s32>(static_cast<s64>(pObj->mVelX.fpValue) * 100 / 65536);
            world.mFart.mVelY100 = static_cast<s32>(static_cast<s64>(pObj->mVelY.fpValue) * 100 / 65536);
            world.mFart.mFlown = sControlledCharacter == pObj;
            world.mFart.mExploded = pFart->Exploded();
            world.mFart.mFramesLeft = pFart->FramesLeft();
            world.mFart.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        }
    }
}

// Whether Abe can turn invisible, can chant to the Shrykull, can heal, is invisible now, and how long it lasts.
void GameView::ReadAbesPowers(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    world.mInvisCharge = isAe && gAbe && gAbe->mHaveInvisibility != 0;
    // (AO's too: given in Monsaic Lines once both temples are done, Abe.cpp's mGiveShrykullFromBigFace. "Chant to unleash
    // your awesome new powers ... blue death obliterates everything on the screen.")
    world.mShrykull = isAe ? (gAbe && gAbe->mRingPulseTimer != 0 && gAbe->mHaveShrykull != 0) : (AO::gAbe && AO::gAbe->mRingPulseTimer != 0 && AO::gAbe->mHaveShrykull != 0);
    world.mHealing = isAe && gAbe && gAbe->mHaveHealing;
    world.mInvisible = isAe && gAbe && gAbe->GetInvisible();
    {
        const s32 timer = world.mInvisible ? gAbe->InvisibilityTimer() - static_cast<s32>(sGnFrame) : 0;
        if (!world.mInvisible || timer > 0)
        {
            world.mInvisFadeAt = 0;
            world.mInvisLeft = world.mInvisible ? timer + InvisibleEffect::kFadeBackFrames : 0;
        }
        else
        {
            if (world.mInvisFadeAt == 0)
            {
                world.mInvisFadeAt = sGnFrame;
            }
            world.mInvisLeft = std::max(0, InvisibleEffect::kFadeBackFrames - static_cast<s32>(sGnFrame - world.mInvisFadeAt));
        }
    }
    world.mInvisEver = world.mInvisEver || world.mInvisCharge || world.mInvisible;
}

} // namespace BotAe
