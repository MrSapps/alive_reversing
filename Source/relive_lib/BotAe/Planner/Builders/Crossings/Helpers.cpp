#include "Helpers.hpp"
#include "../../../Actions/TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotAe {

// An edge that comes down from over a floor onto the side of an open gate across it that the gate's lever is on,
// anywhere but where that lever is pulled from
bool GateLeverFar(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    if (from.mY >= to.mY - 30)
    {
        return false;
    }
    for (const NavFeature& gate : nav.Input().mFeatures)
    {
        if (gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mBeam || gate.mStartClosed || gate.mSwitch <= 1 || gate.mA != 0 || gate.mHalf != to.mHalf || std::abs(gate.mY1 - to.mY) > 10 || world.Switch(gate.mSwitch) != 0)
        {
            continue;
        }
        const s32 gateX = (gate.mX1 + gate.mX2) / 2;
        for (const Entity& en : world.mEntities)
        {
            if (en.mKind == EntityKind::eLever && en.mSwitch == gate.mSwitch && std::abs(en.mY2 - to.mY) <= 30 && (en.CentreX() - gateX) * (to.mX - gateX) > 0 && std::abs(to.mX - gateX) <= 150 &&
                Domain::UseNode(nav, en, nullptr) != e.mTo)
            {
                return true;
            }
        }
    }
    return false;
}

// Whether a thing a lever drops from the ceiling lands on the beat of this Slig, awake, the lever off its floor
// (Builder::SligSmashes)
bool SmashableSlig(const NavGraph& nav, const World& world, const Entity& slig)
{
    const s32 at = slig.mKind == EntityKind::eSlig ? Domain::SligNode(nav, slig) : -1;
    if (at < 0 || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mBeatMax <= slig.mBeatMin)
    {
        return false;
    }
    for (const Entity& drop : world.mEntities)
    {
        if (drop.mKind != EntityKind::eDropper || drop.mGone || drop.mSwitch <= 1 || world.Switch(drop.mSwitch) != 0 || drop.mHalf != slig.mHalf || drop.CentreX() < slig.mBeatMin ||
            drop.CentreX() > slig.mBeatMax || drop.mY1 > nav.Nodes()[at].mY)
        {
            continue;
        }
        for (const Entity& lever : world.mEntities)
        {
            const s32 use = lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch == drop.mSwitch ? Domain::UseNode(nav, lever, nullptr) : -1;
            if (use >= 0 && nav.Nodes()[use].mLine != nav.Nodes()[at].mLine)
            {
                return true;
            }
        }
    }
    return false;
}

// What it costs to cross unseen, in the power he spends: a way with the power is dearer than one with a gate
// (the power is not spent where a gate does as well)
s32 Domain::Builder::UnseenCost(const std::vector<Goap::Fact>& facts)
{
    return std::find(facts.begin(), facts.end(), Goap::Fact{Key::kInvisNow, 1}) != facts.end() ? 300 : 0;
}

} // namespace BotAe
