#include <cmath>
#include "../../../Actions/TaskBase.hpp"
#include "../../../Actions/Sligs/ClearSlig.hpp"
#include "../../GoTo.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../Actions/TaskHelpers.hpp"

#include "Walking.hpp"

namespace Bot {

// HOW (AE): a pack of Paramites on this floor in the way, a few cells on: over them at a running jump, and on beyond.
std::optional<TaskStep> GoToTask::RunningJumpOverAPackOfParamitesInAE(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    const NavNode& to = *walk.mTo;

    // A pack of Paramites on this floor in the way, a few cells on: over them at a running jump, and on beyond.
    // (The second Mudomo vault: "Jump over the Paramites, go left and stop on the first pressure plate beside the
    // Ghost Lock". Walked or run at they had him, every time.) A running jump is some 16 frames in the air at 7.6 a
    // frame: five cells.
    if (bot.IsAe() && Domain::ParamitePack(nav, bot.GetWorld(), here.mX, here.mY, here.mHalf))
    {
        const s32 way = first.mLeft ? -1 : 1;
        const s32 cell = NavGraph::GridStep(here.mHalf);
        // (the floor on ahead that way, cells of it with nothing between: where the jump comes down, past where this
        // step ends if need be. The lock's plate at 1312 is the far side of the Paramites from the well.)
        s32 along = 0;
        for (s32 k = 1; k <= 7; k++)
        {
            const s32 n = nav.NodeAt(here.mX + way * k * cell, here.mY, here.mHalf, 8);
            if (n < 0 || nav.Nodes()[n].mLine != here.mLine || nav.Nodes()[n].mHazard || Domain::GateBetween(nav, bot.GetWorld(), here.mX, nav.Nodes()[n].mX, here.mY, here.mHalf) ||
                Domain::WallBetween(nav, here.mX, nav.Nodes()[n].mX, here.mY, here.mHalf))
            {
                break;
            }
            along = k;
        }
        s32 nearest = 100000;
        s32 farthest = 0;
        for (const ParamiteAt& p : bot.GetWorld().mParamites)
        {
            const s32 ahead = (p.mX - here.mX) * way;
            if (!p.mPossessed && !p.Hidden() && p.mHalf == here.mHalf && std::abs(p.mY - here.mY) <= 30 && ahead > 0 && !Domain::GateBetween(nav, bot.GetWorld(), p.mX, here.mX, here.mY, here.mHalf))
            {
                nearest = std::min(nearest, ahead);
                farthest = std::max(farthest, ahead);
            }
        }
        // (only a walk that takes him to them or past them: one that stops short leaves them be)
        const s32 reach = path.empty() ? 0 : (nav.Nodes()[nav.Edges()[path.back()].mTo].mX - here.mX) * way;
        const bool toThem = nearest < 100000 && reach >= nearest - cell;
        // (all of them inside the jump's first three and a half cells: it comes down past them. Jumped at from five
        // cells off, he came down on them.)
        if (toThem && along >= 6 && nearest >= cell && farthest <= cell * 7 / 2)
        {
            const s32 takeoff = here.mX + way * cell;
            bot.Log("Paramites " + std::to_string(nearest) + " on along this floor: over them at a running jump from " + std::to_string(takeoff));
            mLastEdge = -1;
            return TaskStep::Do(Prim::RunJump(takeoff, first.mLeft));
        }
        // (further off: on until they are that near, and looked at again there; a move further runs him into them)
        if (toThem && along >= 6 && nearest > cell * 3)
        {
            const s32 to = here.mX + way * std::max(cell, nearest - cell * 3);
            return TaskStep::Do(Prim::MoveTo(to, Gait::eWalk));
        }
    }
    return std::nullopt;
}

} // namespace Bot
