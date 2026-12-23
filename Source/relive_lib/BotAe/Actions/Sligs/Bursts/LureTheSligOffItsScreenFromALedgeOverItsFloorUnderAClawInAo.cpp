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

// The security orbs of its screen. AO: under a claw whose zap the chant would meet, the Slig is drawn off its screen
// from a ledge over its floor to be taken over on the next one.
std::optional<OneSligVerdict> Domain::Builder::LureTheSligOffItsScreenFromALedgeOverItsFloorUnderAClawInAo(OneSlig& one)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const s32& sx = one.mSx;
    const s32& sy = one.mSy;
    const s32& cam = one.mCam;

    std::vector<Goap::Fact>& orbs = one.mOrbs;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam)
        {
            orbs.push_back({Key::Switch(World::HazardSwitch(e.mId)), 1});
        }
    }
    // (AO: a claw on its screen, which zaps any chant there: drawn off the screen instead, to be taken over on the next
    // one when it has come after him (the plan made again from where it is then). From a ledge over its floor with a
    // drop off the end of it, towards the nearer edge of the screen. Zulag 2's path 10: the Slig asleep at 4411 by the
    // lever of the kennel, with the claw of 4401: "Wait for the Slig to turn his back (facing right) then run off the
    // ledge and back into the other room ... You should now be in a position to safely possess the Slig below".)
    one.mLured = false;
    bool& lured = one.mLured;
    // (AO, saving them: not one whose beat takes it off that screen by itself: it is off the claw's screen half the
    // time, and there is nothing to draw off. Nor from a ledge another Slig's beat comes onto on that screen: the walk
    // to the cell is in that one's sight. The Stock Yards' path 1: the Slig of 3439,322 with bounds 2630..3582 under
    // the claw of 3388, from the ledge of 3512,220 that the Slig of 4470 walks to 3536; dead twelve times, a5.)
    const s32 camLeft0 = sx / 1024 * 1024;
    const bool walksOff = mSaves && slig.mBeatMax > slig.mBeatMin && (slig.mBeatMin < camLeft0 || slig.mBeatMax > camLeft0 + 1024);
    if (!nav.Input().mIsAe && !orbs.empty() && slig.mSwitch <= 1 && !walksOff)
    {
        const s32 camLeft = sx / 1024 * 1024;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& node = nav.Nodes()[n];
            if (node.mHalf != slig.mHalf || nav.CameraOf(node.mX, node.mY - 5) != cam || sy - node.mY < 60 || sy - node.mY > 150 || mD.mRegions[n] < 0)
            {
                continue;
            }
            // (AO, saving them: nor a cell in the open under a Slig of the background that shoots whatever is in front of it: he
            // waits there for the Slig below to turn its back, and it is shot first. The Scrabania temple's path 3, dead at
            // 1514,1175 three times in four.)
            if (!LureCellOk(nav, world, static_cast<s32>(n)))
            {
                continue;
            }
            bool othersLedge = false;
            for (const Entity& o : mSaves ? world.mEntities : NoneOf<Entity>())
            {
                if (o.mKind != EntityKind::eSlig || o.mId == slig.mId || o.mGone || o.mHalf != node.mHalf || d.mStart.Has({Key::Mud(o.mId), 2}))
                {
                    continue;
                }
                const s32 oy = o.mLive ? o.mLiveY : o.mY2;
                const s32 ox = o.mLive ? o.mLiveX : o.CentreX();
                // (the point of its beat nearest the cell: on the cell's screen, level with it)
                const s32 nearX = o.mBeatMax > o.mBeatMin ? std::clamp(node.mX, o.mBeatMin, o.mBeatMax) : ox;
                othersLedge = othersLedge || (std::abs(oy - node.mY) <= 40 && nav.CameraOf(nearX, oy - 5) == cam);
            }
            if (othersLedge)
            {
                continue;
            }
            const bool left = node.mX - camLeft < camLeft + 1024 - node.mX;
            bool drop = false;
            for (s32 k = 0; k < node.mEdgeCount; k++)
            {
                const NavEdge& e = nav.Edges()[node.mFirstEdge + k];
                drop = drop || (e.mKind == EdgeKind::eFall && e.mLeft == left && nav.Nodes()[e.mTo].mY > node.mY + 40);
            }
            // (and only one that can come after him onto the next screen that way, along its floors: not through a
            // tunnel it can't get under, the Slig of 2577 past the one of 2426..2501, drawn off over and over)
            const s32 from = SligNode(nav, slig);
            const s32 nextCam = nav.CameraOf(left ? camLeft - 300 : camLeft + 1024 + 300, sy - 5);
            std::vector<s32> follow;
            if (!drop || from < 0 || !nav.FindPath(from, [&nav, nextCam, sy](s32 x)
                                                    { return nav.CameraOf(nav.Nodes()[x].mX, nav.Nodes()[x].mY - 5) == nextCam && std::abs(nav.Nodes()[x].mY - sy) <= 30; },
                                                    SligWays(nav, world, false), follow))
            {
                continue;
            }
            DomainStep lure;
            lure.mKind = StepKind::eLureSlig;
            lure.mEntity = slig.mId;
            lure.mEdge = static_cast<s32>(n);
            lure.mOther = left ? 1 : 0;
            add("Lure Slig#" + std::to_string(slig.mId) + " off its screen from " + std::to_string(node.mX) + "," + std::to_string(node.mY), {regionFact(static_cast<s32>(n)), {Key::Mud(slig.mId), 0}}, orbs, 1500, lure);
            lured = true;
            break;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
