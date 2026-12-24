#include "../Domain.hpp"
#include "../Actions/TaskBase.hpp"
#include "../BeatWay.hpp"
#include "../FollowBelow.hpp"
#include "../FartFlight.hpp"
#include "../ZCrossing.hpp"
#include "../ThrowArc.hpp"
#include "../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "DomainHelpers.hpp"

namespace Bot {

const char* EntityKindName(EntityKind kind)
{
    switch (kind)
    {
        case EntityKind::eLever: return "Lever";
        case EntityKind::ePullRing: return "PullRing";
        case EntityKind::eWorkWheel: return "WorkWheel";
        case EntityKind::eMudokon: return "Mudokon";
        case EntityKind::eBirdPortal: return "BirdPortal";
        case EntityKind::eSwitchLogic: return "SwitchLogic";
        case EntityKind::eSlig: return "Slig";
        case EntityKind::eSecurityOrb: return "SecurityOrb";
        case EntityKind::eHandStone: return "HandStone";
        case EntityKind::eSlapLock: return "SlapLock";
        case EntityKind::eFleech: return "Fleech";
        case EntityKind::eScrab: return "Scrab";
        case EntityKind::eLaughingGas: return "LaughingGas";
        case EntityKind::eTeleporter: return "Teleporter";
        case EntityKind::eSligLock: return "SligLock";
        case EntityKind::eMine: return "Mine";
        case EntityKind::eUxb: return "UXB";
        case EntityKind::eCrawler: return "Crawler";
        case EntityKind::ePantsLocker: return "Locker";
        case EntityKind::eSligButton: return "SligButton";
        case EntityKind::eVoiceLock: return "VoiceLock";
        case EntityKind::eSlog: return "Slog";
        case EntityKind::eRockSack: return "RockSack";
        case EntityKind::eBrew: return "Brew";
        case EntityKind::eFlier: return "FlyingSlig";
        case EntityKind::eGreeter: return "Greeter";
        case EntityKind::eFlierSpawner: return "FlierSpawner";
        case EntityKind::eDrill: return "Drill";
        case EntityKind::eMineCar: return "MineCar";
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
    }
    return "?";
}

} // namespace Bot
