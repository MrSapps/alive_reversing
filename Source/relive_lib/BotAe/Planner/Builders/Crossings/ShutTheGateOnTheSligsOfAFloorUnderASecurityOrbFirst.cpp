#include "../../../Domain.hpp"
#include "../../../Actions/TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../DomainHelpers.hpp"

#include "Crossing.hpp"

namespace BotAe {

// On along a floor Sligs walk under a security orb, from the side of an open gate its lever is on: with the gate shut
// on them first; down by the lever's side, dearer the further from the lever.
std::optional<CrossingVerdict> Domain::Builder::ShutTheGateOnTheSligsOfAFloorUnderASecurityOrbFirst(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    crossing.mThroughGate = 0;
    s32& throughGate = crossing.mThroughGate;
    // On along a floor that Sligs walk under a security orb (they are not to be taken over), from the side of
    // an open gate that its lever is on: with the gate shut on them first. (FeeCo's Executive Offices: "hop
    // right to land beside the lever and pull it, all while the Sligs are at the left side, raising a
    // slamdoor to prevent them from shooting you".)
    {
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        for (const NavFeature& gate : nav.Input().mFeatures)
        {
            // (down onto that floor on the lever's side from over it: the dearer the further from the lever it comes
            // down, there is no time for a walk. Of the drop to 2012 and the hop to 2087 there, by the lever at
            // 2087, the hop: dropped, he was shot 65 frames on with the lever a cell away.)
            if (gate.mKind == FeatureKind::eBarrier && gate.mSolid && !gate.mBeam && !gate.mStartClosed && gate.mSwitch > 1 && gate.mA == 0 && gate.mHalf == to.mHalf && std::abs(gate.mY1 - to.mY) <= 10 && from.mY < to.mY - 30 &&
                world.Switch(gate.mSwitch) == 0)
            {
                const s32 gateX = (gate.mX1 + gate.mX2) / 2;
                for (const Entity& en : world.mEntities)
                {
                    if (en.mKind == EntityKind::eLever && en.mSwitch == gate.mSwitch && std::abs(en.mY2 - to.mY) <= 30 && (en.CentreX() - gateX) * (to.mX - gateX) > 0 && std::abs(to.mX - gateX) <= 150)
                    {
                        throughGate = std::max(throughGate, std::abs(en.CentreX() - to.mX) * 4);
                    }
                }
            }
            if (gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mBeam || gate.mStartClosed || gate.mSwitch <= 1 || gate.mA != 0 || gate.mHalf != from.mHalf || std::abs(gate.mY1 - from.mY) > 10 ||
                std::abs(to.mY - from.mY) > 10)
            {
                continue;
            }
            const s32 gx = (gate.mX1 + gate.mX2) / 2;
            const s32 cam = nav.CameraOf(gx, from.mY - 5);
            bool orb = false;
            bool sligs = false;
            s32 leverX = 0;
            bool lever = false;
            for (const Entity& en : world.mEntities)
            {
                orb = orb || (en.mKind == EntityKind::eSecurityOrb && !en.mGone && nav.CameraOf(en.mX1, en.mY1) == cam);
                sligs = sligs || (en.mKind == EntityKind::eSlig && !en.mGone && en.mHalf == from.mHalf && std::abs(en.mY2 - from.mY) <= 30 && nav.CameraOf(en.CentreX(), en.mY2 - 5) == cam);
                if (en.mKind == EntityKind::eLever && en.mSwitch == gate.mSwitch && std::abs(en.mY2 - from.mY) <= 30)
                {
                    lever = true;
                    leverX = en.CentreX();
                }
            }
            // (on away from the gate: back towards it is no going on)
            if (orb && sligs && lever && (from.mX - gx) * (leverX - gx) > 0 && (to.mX - gx) * (leverX - gx) > 0 && std::abs(to.mX - gx) > std::abs(from.mX - gx))
            {
                pre.push_back({Key::Switch(gate.mSwitch), 1});
            }
            // (and through that gate on foot from their side to the lever's: dear, the way to the lever is one
            // that comes down beside it)
            if (orb && sligs && lever && (from.mX - gx) * (leverX - gx) <= 0 && (to.mX - gx) * (leverX - gx) > 0)
            {
                throughGate = 3000;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
