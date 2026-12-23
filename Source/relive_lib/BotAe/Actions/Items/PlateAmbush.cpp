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
#include "PlateAmbush.hpp"
#include "../../Run/BotHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// AO: the cells and the timings of PlateAmbushTask, from the switch, its droppers, the screen's edge and the barrier
PlateAmbushRules::Cells PlateAmbushRules::CellsOf(const NavGraph& nav, const std::vector<Entity>& entities, s32 backNode, s32 pastNode, s32 onNode, s32 dir)
{
    Cells c;
    const NavNode& past = nav.Nodes()[pastNode];
    const NavNode& back = nav.Nodes()[backNode];
    const NavNode& on = nav.Nodes()[onNode];
    const s32 cell = NavGraph::GridStep(on.mHalf);
    // (the last cell of the webs' screen on the way out: the one past the first from them whose walk goes over the screen's edge)
    c.mEdgeX = back.mX;
    for (s32 x = past.mX; (x - back.mX) * dir > 0; x -= dir * cell)
    {
        const s32 n = nav.NodeAt(x, past.mY, past.mHalf, 12);
        if (n >= 0 && nav.AtScreenEdge(n))
        {
            // (the walk from the cell over the edge starts on the far side: the cell on the webs' side of it is the last of the screen)
            c.mEdgeX = nav.Nodes()[n].mX + dir * cell;
            break;
        }
    }
    // (the rock nearest to the switch, its near edge: the cell before it, at a run, is where the barrier ends and the roll starts)
    s32 nearEdge = 0;
    for (const Entity& drop : entities)
    {
        const s32 off = (drop.CentreX() - on.mX) * dir;
        if (drop.mKind == EntityKind::eDropper && !drop.mGone && drop.mHalf == on.mHalf && off >= 50 && off <= 220 && (c.mRockX == 0 || off < (c.mRockX - on.mX) * dir))
        {
            c.mRockX = drop.CentreX();
            nearEdge = dir > 0 ? drop.mX1 : drop.mX2;
        }
    }
    if (c.mRockX == 0)
    {
        c.mRockX = on.mX + dir * 6 * cell;
        nearEdge = c.mRockX;
    }
    c.mRunX = on.mX + dir * (std::abs(nearEdge - on.mX) / cell) * cell;
    c.mTunnelX = on.mX + dir * cell;
    // (both in the rock's reach, 50 past its middle at most, when it lands: a runner is 7 a frame, a rock 16 frames, his roll over the
    // switch 4 more, and a margin)
    c.mRollAt = 50 + kRunnerStep * (kFall + kRoll) + 29;
    return c;
}

// (the Paramite after him that is running and nearest to the first rock is within the reach of it by the time the rock lands)
bool PlateAmbushRules::RollNow(const std::vector<ParamiteAt>& paramites, s32 abeY, const Cells& c, s32 dir)
{
    s32 best = 100000;
    for (const ParamiteAt& p : paramites)
    {
        if (!p.mPossessed && !p.Hidden() && p.mBrain == 2 && p.mSub == 7 && std::abs(p.mY - abeY) < 40)
        {
            best = std::min(best, (p.mX - c.mRockX) * dir);
        }
    }
    return best <= c.mRollAt;
}

// (one after him at the last motion of its hiss: its run is 40 frames after the hiss began)
bool PlateAmbushRules::Cue(const std::vector<ParamiteAt>& paramites, s32 abeY)
{
    for (const ParamiteAt& p : paramites)
    {
        if (!p.mPossessed && !p.Hidden() && p.mBrain == 2 && p.mMotion == 17 && std::abs(p.mY - abeY) < 40)
        {
            return true;
        }
    }
    return false;
}

} // namespace BotAe
