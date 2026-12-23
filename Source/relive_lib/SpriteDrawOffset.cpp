#include "SpriteDrawOffset.hpp"

s32 SpriteDrawOffset::AeY(ReliveTypes type, bool halfScale)
{
    if (type == ReliveTypes::eSlog)
    {
        return halfScale ? 2 : 1;
    }
    return 0;
}

s32 SpriteDrawOffset::AoY(ReliveTypes type)
{
    switch (type)
    {
        // These set mYOffset = 0 in their constructors
        case ReliveTypes::eMovingBomb:
        case ReliveTypes::eMotionDetector:
        case ReliveTypes::eMeatSaw:
        case ReliveTypes::eSecurityDoor:
        case ReliveTypes::eTrapDoor:
        case ReliveTypes::eParamiteWeb:
        case ReliveTypes::eParamiteWebLine:
        case ReliveTypes::eBoomMachine:
        case ReliveTypes::eRope:
        case ReliveTypes::eBackgroundAnimation:
            return 0;

        default:
            return kAoDefaultY;
    }
}
