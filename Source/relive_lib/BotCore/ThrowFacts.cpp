#include "ThrowFacts.hpp"
#include "../GameObjects/BaseAliveGameObject.hpp"
#include "../GameObjects/Mine.hpp"
#include "../GameObjects/ThrowableArray.hpp"
#include "../../AliveLibAO/Abe.hpp"
#include "../../AliveLibAO/Paramite.hpp"
#include <algorithm>

namespace BotCore {

static bool Throwable(ReliveTypes type)
{
    return type == ReliveTypes::eGrenade || type == ReliveTypes::eRock || type == ReliveTypes::eMeat;
}

template <class Test>
static bool AnyObject(const Test& test)
{
    const s32 objects = gBaseGameObjects ? gBaseGameObjects->Size() : 0; // (a table world has no game)
    for (s32 i = 0; i < objects; i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && test(*pObj))
        {
            return true;
        }
    }
    return false;
}

// It has come to rest where it can be picked up (the game's own mark: Grenade and Rock set themselves interactive then)
static bool Lies(const BaseGameObject& obj)
{
    return Throwable(obj.Type()) && obj.GetInteractive();
}

// Something thrown that has not ended yet, a blast, or a mine about to blow
static bool Busy(const BaseGameObject& obj)
{
    const bool mine = obj.Type() == ReliveTypes::eMine && static_cast<const Mine&>(obj).mDetonating;
    return mine || (Throwable(obj.Type()) && !obj.GetInteractive()) || obj.Type() == ReliveTypes::eAirExplosion || obj.Type() == ReliveTypes::eGroundExplosion;
}

std::string ThrowFacts::Food()
{
    std::string out;
    AnyObject([&out](const BaseGameObject& obj) {
        if (obj.Type() == ReliveTypes::eParamite || obj.Type() == ReliveTypes::eMeat)
        {
            const auto& thing = static_cast<const BaseAnimatedWithPhysicsGameObject&>(obj);
            const std::string at = std::to_string(FP_GetExponent(thing.mXPos)) + "," + std::to_string(FP_GetExponent(thing.mYPos));
            const auto brain = [&obj](AO::Paramite::TParamiteBrain which) { return static_cast<const AO::Paramite&>(obj).BrainIs(which); };
            out += obj.Type() == ReliveTypes::eMeat ? " meat " + at + (obj.GetInteractive() ? " lies" : " flies") : " paramite " + at + (brain(&AO::Paramite::Brain_4_ChasingAbe) ? " hunts" : brain(&AO::Paramite::Brain_5_SpottedMeat) ? " eats" : "");
        }
        return false;
    });
    return out;
}

bool ThrowFacts::HasObject(const Guid& tlv)
{
    return AnyObject([&tlv](const BaseGameObject& obj) { return obj.VTlvId() == tlv; });
}

bool ThrowFacts::LiesAt(s32& x, s32& y, bool& half)
{
    return AnyObject([&](const BaseGameObject& obj) {
        if (!Lies(obj))
        {
            return false;
        }
        const auto& thing = static_cast<const BaseAnimatedWithPhysicsGameObject&>(obj);
        x = FP_GetExponent(thing.mXPos);
        y = FP_GetExponent(thing.mYPos);
        half = thing.GetSpriteScale() != FP_FromInteger(1);
        return true;
    });
}

s32 ThrowFacts::Carried()
{
    return AO::gAbe ? AO::gAbe->field_19C_throwable_count : 0;
}

bool ThrowFacts::Now(Throwing what)
{
    switch (what)
    {
        case Throwing::eCarries:
            return Carried() > 0;
        case Throwing::eGiven:
            return gThrowableArray && gThrowableArray->mCount > 0;
        case Throwing::eLies:
            return AnyObject(Lies);
        case Throwing::eLetsGo:
            return AO::gAbe && (AO::gAbe->mCurrentMotion == AO::eAbeMotions::Motion_143_RockThrowStandingThrow || AO::gAbe->mCurrentMotion == AO::eAbeMotions::Motion_146_RockThrowCrouchingThrow);
        case Throwing::eBusy:
            return AnyObject(Busy);
        case Throwing::eShrykull:
            return AO::gAbe && AO::gAbe->mRingPulseTimer != 0 && AO::gAbe->mHaveShrykull;
    }
    return false;
}

} // namespace BotCore
