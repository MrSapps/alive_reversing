#include "../GameViewHelpers.hpp"
#include "../../../../AliveLibAE/InvisibleEffect.hpp"

namespace Bot {

// AE: whether Abe has the Brew's fart, and where the one he let go is flying.
void GameView::ReadAeEvilFart(Reading& reading)
{
    World& world = reading.mWorld;

    world.mBrew = false;
    world.mFart = {};
}

// Whether Abe can turn invisible, can chant to the Shrykull, can heal, is invisible now, and how long it lasts.
void GameView::ReadAbesPowers(Reading& reading)
{
    World& world = reading.mWorld;

    world.mInvisCharge = false;
    // (AO's too: given in Monsaic Lines once both temples are done, Abe.cpp's mGiveShrykullFromBigFace. "Chant to unleash
    // your awesome new powers ... blue death obliterates everything on the screen.")
    world.mShrykull = (AO::gAbe && AO::gAbe->mRingPulseTimer != 0 && AO::gAbe->mHaveShrykull != 0);
    world.mHealing = false;
    world.mInvisible = false;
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

} // namespace Bot
