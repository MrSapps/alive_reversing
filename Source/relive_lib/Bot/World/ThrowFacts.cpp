#include "ThrowFacts.hpp"
#include "ThrowThings.hpp"
#include "../../GameObjects/BaseAliveGameObject.hpp"
#include "../../GameObjects/Mine.hpp"
#include "../../GameObjects/ThrowableArray.hpp"
#include "GameSide.hpp"
#include <algorithm>

namespace BotCore {

static bool Throwable(ReliveTypes type)
{
    return type == ReliveTypes::eGrenade || type == ReliveTypes::eRock || type == ReliveTypes::eMeat || type == ReliveTypes::eBone;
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

std::vector<ThrowFacts::Piece> ThrowFacts::Out()
{
    std::vector<Piece> out;
    AnyObject([&out](const BaseGameObject& obj) {
        if (Throwable(obj.Type()))
        {
            const auto& thing = static_cast<const BaseAnimatedWithPhysicsGameObject&>(obj);
            out.push_back({obj.mBaseGameObjectId, FP_GetExponent(thing.mXPos), FP_GetExponent(thing.mYPos), thing.GetSpriteScale() != FP_FromInteger(1), Lies(obj)});
        }
        return false; // (every one of them)
    });
    return out;
}

const ThrowFacts::Piece* ThrowFacts::ToPickUp(const std::vector<Piece>& out, const std::vector<Guid>& meals)
{
    const Piece* best = nullptr;
    for (const Piece& piece : out)
    {
        const bool eaten = std::find(meals.begin(), meals.end(), piece.mObject) != meals.end();
        if (!eaten && (!best || (piece.mLies && !best->mLies)))
        {
            best = &piece;
        }
    }
    return best;
}

Facts ThrowFacts::OfWhatHeHas()
{
    Facts facts = {Thrown(Throwing::eCarries), Thrown(Throwing::eGiven)};
    for (s32 number = 1; number <= kMostGiven; number++)
    {
        facts.push_back(CarriesSoMany(static_cast<u32>(number)));
    }
    return facts;
}

s32 ThrowFacts::Carried()
{
    return Bot::GameSide::Now().Carried();
}

std::vector<Throwing> ThrowFacts::Asked()
{
    std::vector<Throwing> asked = {Throwing::eCarries, Throwing::eGiven, Throwing::eLies, Throwing::eBusy, Throwing::eShrykull, Throwing::eMeat};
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
        case Throwing::eMeat:
            return Bot::GameSide::Now().CarriesMeat();
        case Throwing::eSoMany:
            break;
    }
    return false;
}

} // namespace BotCore
