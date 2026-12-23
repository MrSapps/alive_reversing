#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include "../../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../../ThrowArc.hpp"
#include "../../../BaseMap.hpp"
#include "../../../GameType.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Moves/GoTo.hpp"
#include "../../Run/BotHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

#include "EdgeRules.hpp"

namespace BotAe {

// AE: a jump or a drop onto a screen where a Slig is awake under a security orb is dear (+4000) where a quiet way
// down is near.
std::optional<s32> EdgeRules::MakeAJumpOrDropOntoASligsScreenUnderAnOrbDear(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;

    // (AE's only: AO's Rupture Farms was four deaths the worse with it)
    if (know->mNav.Input().mIsAe && (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eRunJump))
    {
        const NavGraph& graph = know->mNav;
        const NavNode& to = graph.Nodes()[e.mTo];
        const s32 cam = graph.CameraOf(to.mX, to.mY - 5);
        bool orb = false;
        for (const Entity& o : world->mEntities)
        {
            orb = orb || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && graph.CameraOf(o.mX1, o.mY1) == cam);
        }
        bool slig = false;
        for (const SligAt& sl : world->mSligs)
        {
            slig = slig || (!sl.mAsleep && !sl.mPossessed && sl.mHalf == to.mHalf && graph.CameraOf(sl.mX, sl.mY - 5) == cam);
        }
        // (into a shadow too: he is seen in the air, and heard as he lands)
        // (where there is a quiet way down to that floor close by: a hoist to be let down by, within three cells
        // of where this leaves its floor. With none the jump is the way, as in Bonewerkz' rock sack room,
        // which was twelve deaths and no plan with this for every jump.)
        bool quiet = false;
        const NavNode& off = graph.Nodes()[e.mFrom];
        for (std::size_t n = 0; orb && slig && !quiet && n < graph.Nodes().size(); n++)
        {
            const NavNode& near = graph.Nodes()[n];
            if (near.mLine != off.mLine || std::abs(near.mX - off.mX) > 3 * NavGraph::GridStep(off.mHalf))
            {
                continue;
            }
            for (s32 k = 0; k < near.mEdgeCount; k++)
            {
                const NavEdge& down = graph.Edges()[near.mFirstEdge + k];
                quiet = quiet || (down.mKind == EdgeKind::eHoistDown && std::abs(graph.Nodes()[down.mTo].mY - to.mY) <= 10);
            }
        }
        // (or a hoist that comes up or down onto the very floor this ends on: the running jump across to the
        // ledge at 1737,1400 there, which the hoist under it leads up to from the shadow)
        for (std::size_t k = 0; orb && slig && !quiet && k < graph.Edges().size(); k++)
        {
            const NavEdge& hoist = graph.Edges()[k];
            quiet = (hoist.mKind == EdgeKind::eHoistUp || hoist.mKind == EdgeKind::eHoistDown) && graph.Nodes()[hoist.mTo].mLine == to.mLine;
        }
        // (and only on a screen with shadows on the floor it ends on: there the way is from shadow to shadow.
        // Without this Bonewerkz' rock sack room was twelve deaths and no plan.)
        bool shadows = false;
        for (std::size_t n = 0; orb && slig && quiet && !shadows && n < graph.Nodes().size(); n++)
        {
            const NavNode& sh = graph.Nodes()[n];
            shadows = sh.mHidden && sh.mHalf == to.mHalf && graph.CameraOf(sh.mX, sh.mY - 5) == cam;
        }
        quiet = quiet && shadows;
        // (not the drop that comes down beside the lever of an open gate across that floor: that is the way to
        // shut the gate on them, timed by GoToTask)
        for (const NavFeature& gate : graph.Input().mFeatures)
        {
            if (!quiet || gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mBeam || gate.mStartClosed || gate.mSwitch <= 1 || gate.mHalf != to.mHalf || std::abs(gate.mY1 - to.mY) > 30 || world->Switch(gate.mSwitch) != 0)
            {
                continue;
            }
            const s32 gx = (gate.mX1 + gate.mX2) / 2;
            for (const Entity& en : world->mEntities)
            {
                if (en.mKind == EntityKind::eLever && en.mSwitch == gate.mSwitch && std::abs(en.mY2 - to.mY) <= 30 && (en.CentreX() - gx) * (to.mX - gx) > 0 && std::abs(to.mX - gx) <= 150)
                {
                    quiet = false;
                }
            }
        }
        if (orb && slig && quiet && !world->mInvisible)
        {
            return e.mCost + 4000;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
