#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../World/NavGraph.hpp"
#include "../World/World.hpp"

namespace Bot {

const char* EntityKindName(EntityKind kind)
{
    switch (kind)
    {
        case EntityKind::eLever: return "Lever";
        case EntityKind::ePullRing: return "PullRing";
        case EntityKind::eMudokon: return "Mudokon";
        case EntityKind::eBirdPortal: return "BirdPortal";
        case EntityKind::eSwitchLogic: return "SwitchLogic";
        case EntityKind::eSlig: return "Slig";
        case EntityKind::eSecurityOrb: return "SecurityOrb";
        case EntityKind::eHandStone: return "HandStone";
        case EntityKind::eScrab: return "Scrab";
        case EntityKind::eSligLock: return "SligLock";
        case EntityKind::eMine: return "Mine";
        case EntityKind::eUxb: return "UXB";
        case EntityKind::eSlog: return "Slog";
        case EntityKind::eRockSack: return "RockSack";
        case EntityKind::eDrill: return "Drill";
        case EntityKind::eParamite: return "Paramite";
        case EntityKind::eFootSwitch: return "FootSwitch";
        case EntityKind::eSentry: return "Sentry";
        case EntityKind::eChimeLock: return "ChimeLock";
        case EntityKind::eMountBell: return "MountBell";
        case EntityKind::eDropper: return "Dropper";
        case EntityKind::eRingMud: return "RingMud";
        case EntityKind::eMovingBomb: return "MovingBomb";
        case EntityKind::eHoney: return "Honey";
        case EntityKind::eBeeNest: return "BeeNest";
        case EntityKind::eHoneySack: return "HoneySack";
        case EntityKind::eRollingBall: return "RollingBall";
        case EntityKind::eBeeHole: return "BeeHole";
        case EntityKind::eTimedMine: return "TimedMine";
        case EntityKind::eWorkWheel: return "WorkWheel";
        case EntityKind::eMineCar: return "MineCar";
        case EntityKind::eSpiritLock: return "SpiritLock";
        case EntityKind::eFleech: return "Fleech";
        case EntityKind::eSwitchZone: return "SwitchZone";
        case EntityKind::eBrewMachine: return "BrewMachine";
        case EntityKind::eFlier: return "Flier";
        case EntityKind::eGlukkon: return "Glukkon";
        case EntityKind::eVoiceLock: return "VoiceLock";
        case EntityKind::eNakedSlig: return "NakedSlig";
        case EntityKind::eNakedButton: return "NakedButton";
    }
    return "?";
}

} // namespace Bot
