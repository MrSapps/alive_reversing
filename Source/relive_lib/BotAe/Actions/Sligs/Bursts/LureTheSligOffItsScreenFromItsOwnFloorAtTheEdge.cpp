#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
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
#include "../../../Planner/DomainHelpers.hpp"

#include "OneSlig.hpp"

namespace BotAe {

// AO, and AE's FeeCo: with no ledge, from its own floor at the edge of its screen: it says freeze, comes after him
// onto the next screen, and is taken over there from a cell off its floor.
std::optional<OneSligVerdict> Domain::Builder::LureTheSligOffItsScreenFromItsOwnFloorAtTheEdge(OneSlig& one)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const Entity& slig = *one.mSlig;
    const s32& sy = one.mSy;
    const s32& cam = one.mCam;
    std::vector<Goap::Fact>& orbs = one.mOrbs;
    bool& lured = one.mLured;

    // (AO: or, with no ledge over its floor, from its own floor at the edge of its screen, for one that goes after what it
    // has seen: seen there, it says "Freeze" and waits before it shoots (Slig::Brain_SpottedEnemy); gone off its screen in
    // that wait, it comes after him onto the next one (ToChase), where he is by then off its floor, in a cell to take it
    // over from. The Paramonian Temple's path 1, the Slig of 2588 by the lift, with the orb of 2634: "head right and get
    // the Slig to follow you. Run back and jump in the well to reappear in the background where you can safely chant to
    // possess your host".)
    // (AE, saving them, the same: FeeCo's lobby, Secret 26, the Slig of 1962..2162,460 under the orb of 2166,300, "Wait at
    // the edge for the Slig there to notice you, then step back into the previous screen and climb up to the first
    // ledge. When the Slig who is chasing you runs onto the screen, he'll get chopped up by the drill." Measured: gone
    // off its screen in its wait after "Freeze" it comes, later it is gone with the screen.)
    if ((!nav.Input().mIsAe || (nav.Input().mSaves && world.mFeeco)) && !orbs.empty() && slig.mSwitch <= 1 && !lured && slig.mState != 1 && slig.mInputs[1] == 1 && slig.mInputs[3] > 0)
    {
        const s32 from = SligNode(nav, slig);
        for (std::size_t n = 0; n < nav.Nodes().size() && from >= 0 && !lured; n++)
        {
            const NavNode& node = nav.Nodes()[n];
            if (node.mHalf != slig.mHalf || node.mHazard || node.mRide || nav.CameraOf(node.mX, node.mY - 5) != cam || std::abs(node.mY - sy) > 10 || mD.mRegions[n] < 0)
            {
                continue;
            }
            // (the last cell of the screen, a walk over its edge onto the next, along the same floor)
            for (s32 k = 0; k < node.mEdgeCount && !lured; k++)
            {
                const NavEdge& out = nav.Edges()[node.mFirstEdge + k];
                const NavNode& over = nav.Nodes()[out.mTo];
                const s32 nextCam = nav.CameraOf(over.mX, over.mY - 5);
                if (out.mKind != EdgeKind::eWalk || nextCam == cam || std::abs(over.mY - node.mY) > 10)
                {
                    continue;
                }
                bool nextOrb = false;
                for (const Entity& e : world.mEntities)
                {
                    nextOrb = nextOrb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == nextCam);
                }
                std::vector<s32> follow;
                if (nextOrb || !nav.FindPath(from, [&nav, nextCam, sy](s32 x)
                                             { return nav.CameraOf(nav.Nodes()[x].mX, nav.Nodes()[x].mY - 5) == nextCam && std::abs(nav.Nodes()[x].mY - sy) <= 30; },
                                             SligWays(nav, world, false), follow))
                {
                    continue;
                }
                // Where he waits for it, off its floor on that screen: of its scale first, then of the other (the
                // take-over is planned again from there, with it on that screen)
                s32 hide = -1;
                for (s32 pass = 0; pass < 2 && hide < 0; pass++)
                {
                    for (std::size_t h = 0; h < nav.Nodes().size(); h++)
                    {
                        const NavNode& c = nav.Nodes()[h];
                        if ((c.mHalf != slig.mHalf) != (pass == 1) || c.mHazard || c.mRide || c.mLow || nav.AtScreenEdge(static_cast<s32>(h)) || nav.CameraOf(c.mX, c.mY - 5) != nextCam ||
                            (c.mHalf == slig.mHalf && std::abs(c.mY - sy) <= 40) || mD.mRegions[h] < 0)
                        {
                            continue;
                        }
                        if (hide < 0 || std::abs(c.mX - over.mX) < std::abs(nav.Nodes()[hide].mX - over.mX))
                        {
                            hide = static_cast<s32>(h);
                        }
                    }
                }
                if (hide < 0)
                {
                    continue;
                }
                // (begun a cell in from the edge: a cell over the screen's gap is stopped short of, on the screen before)
                s32 at = static_cast<s32>(n);
                for (s32 j = 0; j < node.mEdgeCount; j++)
                {
                    const NavEdge& in = nav.Edges()[node.mFirstEdge + j];
                    const NavNode& c = nav.Nodes()[in.mTo];
                    if (in.mKind == EdgeKind::eWalk && (c.mX > node.mX) == (over.mX < node.mX) && c.mHalf == node.mHalf && std::abs(c.mY - node.mY) <= 10 &&
                        nav.CameraOf(c.mX, c.mY - 5) == cam && !c.mHazard && mD.mRegions[in.mTo] == mD.mRegions[n])
                    {
                        at = in.mTo;
                        break;
                    }
                }
                DomainStep lure;
                lure.mKind = StepKind::eLureSlig;
                lure.mEntity = slig.mId;
                lure.mEdge = at;
                lure.mOther = over.mX < node.mX ? 1 : 0;
                lure.mTarget = static_cast<u32>(hide) + 1;
                // (AE, saving them, in FeeCo: its way after him goes under a drill at work, which it runs into: dead then.
                // The lobby's Secret 26, the Slig of 1962 into the drill of 1762.)
                std::vector<Goap::Fact> lureGives = orbs;
                // (its way along its floor on the next screen, past where the path to that screen ends: v103 looked at
                // that path only, which stops at the screen's edge, short of the drill)
                bool drilled = false;
                for (std::size_t m = 0; nav.Input().mIsAe && world.mFeeco && m < nav.Nodes().size() && !drilled; m++)
                {
                    const NavNode& c = nav.Nodes()[m];
                    if (c.mHalf != slig.mHalf || std::abs(c.mY - sy) > 10 || nav.CameraOf(c.mX, c.mY - 5) != nextCam || (c.mX - over.mX) * (over.mX - node.mX) < 0)
                    {
                        continue;
                    }
                    for (s32 high = 0; high < 2 && !drilled; high++)
                    {
                        const Entity* drill = Domain::DrillAt(nav, world, static_cast<s32>(m), high != 0);
                        drilled = drill && drill->mHalf == slig.mHalf && world.SweepRuns(*drill);
                    }
                }
                if (drilled)
                {
                    lureGives.push_back({Key::Mud(slig.mId), 2});
                }
                add("Lure Slig#" + std::to_string(slig.mId) + " off its screen, seen from " + std::to_string(nav.Nodes()[at].mX) + "," + std::to_string(nav.Nodes()[at].mY) + ", to " +
                        std::to_string(nav.Nodes()[hide].mX) + "," + std::to_string(nav.Nodes()[hide].mY) + (drilled ? " into the drill" : ""),
                    {regionFact(at), {Key::Mud(slig.mId), 0}}, lureGives, 1500, lure);
                lured = true;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
