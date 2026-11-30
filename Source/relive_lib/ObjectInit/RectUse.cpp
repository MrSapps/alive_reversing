#include "RectUse.hpp"
#include "../ObjectTypes.hpp"

struct PointType
{
    ReliveTypes mType;
    const char* mReason;
};

// Checked in AE and AO both where the type is in both. The sources are the constructors named; "TL" is the TLV's top left.
static const PointType kPointTypes[] = {
    {ReliveTypes::eSecurityOrb, "AliveLibAE/SecurityOrb.cpp:35, AliveLibAO/SecurityOrb.cpp:33: position = TL"},
    {ReliveTypes::eBackgroundAnimation, "relive_lib/GameObjects/BackgroundAnimation.cpp:30: position = TL"},
    {ReliveTypes::eBackgroundGlukkon, "AliveLibAO/BackgroundGlukkon.cpp:52: position = TL"},
    {ReliveTypes::eBeeNest, "AliveLibAO/BeeNest.cpp:26: swarm position = TL"},
    {ReliveTypes::eFlintLockFire, "AliveLibAO/FlintLockFire.cpp:91: position = TL"},
    {ReliveTypes::eHintFly, "AliveLibAO/HintFly.cpp:78: position = TL"},
    {ReliveTypes::eLightEffect, "AliveLibAO/LightEffect.cpp:41: position = TL"},
    {ReliveTypes::eMeatSack, "AliveLibAE/MeatSack.cpp:38, AliveLibAO/MeatSack.cpp:38: position = TL"},
    {ReliveTypes::eRollingBall, "AliveLibAE/RollingBall.cpp:76, AliveLibAO/RollingBall.cpp:76: position = TL"},
    {ReliveTypes::eZBall, "AliveLibAO/ZBall.cpp:87: position = TL"},
    {ReliveTypes::eZzzSpawner, "relive_lib/GameObjects/ZzzSpawner.cpp:16: position = TL"},
    {ReliveTypes::eTorturedMud, "AliveLibAE/TorturedMudokon.cpp:35: position = TL"},
    {ReliveTypes::eHoneySack, "AliveLibAO/HoneySack.cpp:42: position = TL"},
    {ReliveTypes::eGasEmitter, "relive_lib/GameObjects/GasEmitter.cpp:40: emitter position = TL"},
};

RectUse::Kind RectUse::Of(ReliveTypes type)
{
    return Reason(type)[0] ? Kind::ePoint : Kind::eArea;
}

const char* RectUse::Reason(ReliveTypes type)
{
    for (const PointType& point : kPointTypes)
    {
        if (point.mType == type)
        {
            return point.mReason;
        }
    }
    return "";
}
