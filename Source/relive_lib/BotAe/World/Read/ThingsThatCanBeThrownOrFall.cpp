#include "../GameViewHelpers.hpp"
#include "../../../logger.hpp"

namespace BotAe {

// Where Abe is, how many things he can throw, how many are out, and for how long.
void GameView::ReadWhereAbeIsAndWhatHeCanThrow(Reading& reading)
{
    World& world = reading.mWorld;
    BaseMap& map = reading.mMap;
    const bool isAe = reading.mGameIsAe;

    world.mRocks = isAe ? (gAbe ? gAbe->mBaseThrowableCount : 0) : (AO::gAbe ? AO::gAbe->field_19C_throwable_count : 0);
    world.mAbeX = isAe ? (gAbe ? FP_GetExponent(gAbe->mXPos) : 0) : (AO::gAbe ? FP_GetExponent(AO::gAbe->mXPos) : 0);
    world.mAbeY = isAe ? (gAbe ? FP_GetExponent(gAbe->mYPos) : 0) : (AO::gAbe ? FP_GetExponent(AO::gAbe->mYPos) : 0);
    world.mRealRocks = map.mThrowable == PathThrowable::eRock;
    world.mThrowablesOut = !isAe && gThrowableArray ? std::max(0, gThrowableArray->mCount - world.mRocks) : 0;
    world.mAeThrowablesOut = isAe && gThrowableArray ? std::max(0, gThrowableArray->mCount - world.mRocks) : 0;
    // (from a frame none was out; a rewind back past it starts it again)
    if (world.mAeThrowablesOut == 0 || world.mAeOutSince < 0 || world.mAeOutSince > static_cast<s32>(sGnFrame))
    {
        world.mAeOutSince = static_cast<s32>(sGnFrame);
    }
    world.mAeOutFor = static_cast<s32>(sGnFrame) - world.mAeOutSince;
}

// AO: the rocks that lie on the ground.
void GameView::ReadAoLooseRocks(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    world.mLooseRocks.clear();
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eRock && static_cast<const AO::Rock*>(pObj)->mState == AO::Rock::RockStates::eOnGround_3)
        {
            const AO::Rock* pRock = static_cast<const AO::Rock*>(pObj);
            RockAt rock;
            rock.mX = FP_GetExponent(pRock->mXPos);
            rock.mY = FP_GetExponent(pRock->mYPos);
            rock.mHalf = pRock->GetSpriteScale() != FP_FromInteger(1);
            world.mLooseRocks.push_back(rock);
        }
    }
}

// Where things fall from, and where every rock, bone, meat and grenade lies or flies.
void GameView::ReadFallingItemsAndThrownThings(Reading& reading)
{
    World& world = reading.mWorld;
    BaseMap& map = reading.mMap;
    const bool isAe = reading.mGameIsAe;

    world.mRocksDown.clear();
    world.mRocksFlying.clear();
    world.mBones.clear();
    world.mFallers.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eRockSpawner)
        {
            RockAt faller;
            faller.mX = FP_GetExponent(pObj->mXPos);
            faller.mY = FP_GetExponent(pObj->mYPos);
            faller.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            faller.mBoxX1 = pObj->VGetBoundingRect().x;
            faller.mBoxX2 = pObj->VGetBoundingRect().w;
            // (both games' FallingItem.cpp: it waits for its switch, then its interval, then falls, and starts over; AE's
            // switch 0 is none, AO's is read as any other)
            if (isAe)
            {
                FallerTiming(*static_cast<const ::FallingItem*>(pObj), false, faller);
            }
            else
            {
                FallerTiming(*static_cast<const AO::FallingItem*>(pObj), true, faller);
            }
            world.mFallers.push_back(faller);
        }
        if (pObj && !pObj->GetDead() && isAe && pObj->Type() == ReliveTypes::eBone && pObj->GetAnimation().GetRender())
        {
            RockAt bone;
            bone.mX = FP_GetExponent(pObj->mXPos);
            bone.mY = FP_GetExponent(pObj->mYPos);
            bone.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            bone.mShown = map.Is_Point_In_Current_Camera(pObj->mCurrentLevel, pObj->mCurrentPath, pObj->mXPos, pObj->mYPos, 0) != 0;
            world.mBones.push_back(bone);
        }
        if (pObj && !pObj->GetDead() && (pObj->Type() == ReliveTypes::eGrenade || pObj->Type() == ReliveTypes::eRock || pObj->Type() == ReliveTypes::eMeat || (isAe && pObj->Type() == ReliveTypes::eBone)))
        {
            RockAt rock;
            rock.mX = FP_GetExponent(pObj->mXPos);
            rock.mY = FP_GetExponent(pObj->mYPos);
            rock.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            // (one that has come to rest can be picked up)
            if (pObj->Type() == ReliveTypes::eGrenade && !world.mGrenadeBoxSeen && !pObj->GetInteractive() && pObj->GetAnimation().GetRender())
            {
                const PSX_RECT rect = pObj->VGetBoundingRect();
                world.mGrenadeBoxSeen = true;
                LOG_INFO("bot: a grenade's box is %d,%d to %d,%d about it", rect.x - rock.mX, rect.y - rock.mY, rect.w - rock.mX, rect.h - rock.mY);
            }
            if (pObj->GetInteractive())
            {
                world.mRocksDown.push_back(rock);
            }
            else if (pObj->GetAnimation().GetRender() && (pObj->mVelX != FP_FromInteger(0) || pObj->mVelY != FP_FromInteger(0)))
            {
                world.mRocksFlying.push_back(rock);
            }
        }
    }
}

} // namespace BotAe
