#include "ThrowFacts.hpp"
#include "ThrowThings.hpp"
#include "../GameObjects/BaseAliveGameObject.hpp"
#include "../GameObjects/Mine.hpp"
#include "../GameObjects/ThrowableArray.hpp"
#include "../Bot/World/GameSide.hpp"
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
    return Bot::GameSide::Now().Carried();
}

std::vector<Throwing> ThrowFacts::Asked()
{
    std::vector<Throwing> asked = {Throwing::eCarries, Throwing::eGiven, Throwing::eLies, Throwing::eBusy, Throwing::eShrykull};
    for (s32 number = 1; number <= kMostGiven; number++)
    {
        asked.push_back(static_cast<Throwing>(static_cast<s32>(Throwing::eSoMany) + number));
    }
    return asked;
}

bool ThrowFacts::Now(Throwing what)
{
    if (what > Throwing::eSoMany)
    {
        return Carried() >= static_cast<s32>(what) - static_cast<s32>(Throwing::eSoMany);
    }
    switch (what)
    {
        case Throwing::eCarries:
            return Carried() > 0;
        case Throwing::eGiven:
            return gThrowableArray && gThrowableArray->mCount > 0;
        case Throwing::eLies:
            return AnyObject(Lies);
        case Throwing::eLetsGo:
            return Bot::GameSide::Now().LetsGoOfAThrow();
        case Throwing::eBusy:
            return AnyObject(Busy);
        case Throwing::eShrykull:
            return Bot::GameSide::Now().HasShrykull();
        case Throwing::eSoMany:
            break;
    }
    return false;
}

bool ThrowFacts::OnAFloorWithAMine(const Bot::NavGraph& map, const std::vector<Target>& things, Cell cell)
{
    return std::any_of(things.begin(), things.end(), [&](const Target& thing) {
        const Cell under = thing.mSlig || thing.mHere ? -1 : map.NodeAt(thing.mX, thing.mY, thing.mHalf);
        return under >= 0 && map.Nodes()[static_cast<std::size_t>(under)].mLine == map.Nodes()[static_cast<std::size_t>(cell)].mLine;
    });
}

} // namespace BotCore
