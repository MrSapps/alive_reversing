#include "AeSide.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include "../../../../AliveLibAE/Abe.hpp"
#include "../../../../AliveLibAE/MineCar.hpp"
#include "../../../BaseMap.hpp"
#include "../../../Collisions.hpp"
#include "../../../ObjectInit/MineCarInit.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"
#include <cstdlib>

// Exoddus' mine car, in the words of what he rides (World::mMount): where it is, whether it is parked, whether he is in it. It goes only where its
// track goes, so it is no beast that comes to a call. Its speeds and its track are not read: where a held key takes it is asked of the game.
namespace Bot {

// The car he is in, else the one nearest to him (null: none is about)
static ::MineCar* TheCar()
{
    ::MineCar* best = nullptr;
    s32 bestFar = 0;
    for (s32 i = 0; gBaseAliveGameObjects && ::gAbe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eMineCar)
        {
            continue;
        }
        ::MineCar* car = static_cast<::MineCar*>(pObj);
        if (car->field_11C_state != ::MineCarStates::eParkedWithoutAbe_0)
        {
            return car;
        }
        const s32 far = std::abs(FP_GetExponent(car->mXPos - ::gAbe->mXPos)) + std::abs(FP_GetExponent(car->mYPos - ::gAbe->mYPos));
        if (!best || far < bestFar)
        {
            best = car;
            bestFar = far;
        }
    }
    return best;
}

static bool Parked(const ::MineCar& car)
{
    return car.field_11C_state == ::MineCarStates::eParkedWithoutAbe_0 || car.field_11C_state == ::MineCarStates::eParkedWithAbe_1;
}

void AeSide::ReadTheMineCar(Reading& reading)
{
    World& world = reading.mWorld;
    world.mMount = World::MountAt();
    if (const ::MineCar* car = TheCar())
    {
        world.mMount.mLive = true;
        world.mMount.mOnRails = true;
        world.mMount.mX = FP_GetExponent(car->mXPos);
        world.mMount.mY = FP_GetExponent(car->mYPos);
        world.mMount.mLevel = static_cast<s32>(car->mCurrentLevel);
        world.mMount.mPath = car->mCurrentPath;
        world.mMount.mIdle = Parked(*car);
        world.mMount.mRidden = car->field_11C_state != ::MineCarStates::eParkedWithoutAbe_0;
        return;
    }
    // (its screen is not loaded yet: it stands where the game will make it, MineCar's constructor)
    for (std::size_t k = 0; k < world.mEntities.size(); k++)
    {
        if (world.mEntities[k].mKind == EntityKind::eMineCar && !world.mEntities[k].mGone && !world.mMount.mLive)
        {
            const MineCarInit::Result init = MineCarInit::Run(*static_cast<const relive::Path_MineCar*>(world.mTlvs[k]), Placement::Game::eAe, {}, gCollisions->Lines());
            world.mMount.mLive = init.mStanding.mFound;
            world.mMount.mOnRails = true;
            world.mMount.mIdle = true;
            world.mMount.mX = init.mStanding.mX;
            world.mMount.mY = FP_GetExponent(FP_FromRaw(init.mStanding.mYFixed));
            world.mMount.mLevel = static_cast<s32>(reading.mMap.mCurrentLevel);
            world.mMount.mPath = reading.mMap.mCurrentPath;
        }
    }
}

bool AeSide::MountStands(s32& x, s32& y) const
{
    if (sControlledCharacter && BeastTakesAKey(*sControlledCharacter))
    {
        x = FP_GetExponent(sControlledCharacter->mXPos);
        y = FP_GetExponent(sControlledCharacter->mYPos);
        return true;
    }
    const ::MineCar* car = TheCar();
    if (!car || car->field_11C_state != ::MineCarStates::eParkedWithAbe_1)
    {
        return false;
    }
    x = FP_GetExponent(car->mXPos);
    y = FP_GetExponent(car->mYPos);
    return true;
}

} // namespace Bot
