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

namespace BotAe {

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

s32 Domain::ExitAway(const NavGraph& nav, s32 node, s32 x)
{
    if (nav.Input().mIsAe || node < 0)
    {
        return -1;
    }
    const NavNode& at = nav.Nodes()[node];
    for (std::size_t i = 0; i < nav.Exits().size(); i++)
    {
        const NavExit& ex = nav.Exits()[i];
        const NavNode* by = ex.mNode >= 0 ? &nav.Nodes()[ex.mNode] : nullptr;
        if (by && by->mLine == at.mLine && std::abs(by->mX - at.mX) <= 4 * NavGraph::GridStep(at.mHalf) && (by->mX - at.mX) * (x - at.mX) < 0)
        {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

std::string Domain::Text() const
{
    std::string out = "start";
    for (const Goap::Fact& f : mStart.Facts())
    {
        out += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
    }
    out += "\n";
    for (const Goap::Action& a : mActions)
    {
        out += a.mName + " cost " + std::to_string(a.mCost) + " needs";
        for (const Goap::Fact& f : a.mPre)
        {
            out += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
        }
        out += " gives";
        for (const Goap::Fact& f : a.mEffects)
        {
            out += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
        }
        out += "\n";
    }
    return out;
}

std::string Domain::ExitName(const NavGraph& nav, const NavExit& x)
{
    // (one that needs no place to stand, a level loader, by where it is)
    const NavFeature& f = nav.Input().mFeatures[x.mFeature];
    const s32 ex = x.mNode >= 0 ? nav.Nodes()[x.mNode].mX : (f.mX1 + f.mX2) / 2;
    const s32 ey = x.mNode >= 0 ? nav.Nodes()[x.mNode].mY : f.mY2;
    return "Exit " + std::to_string(ex) + "," + std::to_string(ey) + " to path " + std::to_string(f.mDestPath);
}

bool Domain::FloorOpen(const NavInput& in, const World& world, s32 x1, s32 x2, s32 y, bool half)
{
    for (const NavFeature& f : in.mFeatures)
    {
        if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mHalf == half && f.mX2 >= std::min(x1, x2) && f.mX1 <= std::max(x1, x2) && f.mY1 <= y && f.mY2 >= y - 40 &&
            f.mSwitch > 1 && (world.Switch(f.mSwitch) != 0) != f.mStartClosed)
        {
            return false;
        }
    }
    return true;
}

} // namespace BotAe
