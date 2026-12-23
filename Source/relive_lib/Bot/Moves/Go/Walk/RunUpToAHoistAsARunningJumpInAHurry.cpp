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

// HOW (AO), in a hurry: a walk to the foot of a hoist that is climbed next is a running jump.
std::optional<TaskStep> GoToTask::RunUpToAHoistAsARunningJumpInAHurry(Walking& walk)
{
    const Way& way = *walk.mWay;
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;

    // AO, in a hurry: a walk to the foot of a hoist that is climbed next, two to four cells on, is a running jump that
    // catches it instead, with no stop under it. The Scrabs' nest, with the Scrab that jumps each gap after him: "jump to
    // the ledge on the right and climb up", down at 2513 off the gap and up at 2588. (Measured in the Barracks' war room:
    // from a stand, in the air two cells on, hung from the hoist's ledge a cell after.)
    if (mHurry && !bot.IsAe() && abe.mOnGround)
    {
        std::size_t k = 0;
        while (k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eWalk && nav.Edges()[path[k]].mLeft == first.mLeft)
        {
            k++;
        }
        // (only a hoist grabbed facing the way he runs: the nest's at 7483, the right end of the lever's ledge, is grabbed
        // facing left, and the jump at it from the left went on under the ledge)
        const s32 hoistFeature = k < path.size() ? nav.Edges()[path[k]].mFeature : -1;
        const bool faces = hoistFeature >= 0 && (nav.Input().mFeatures[hoistFeature].mDir == 2 || (nav.Input().mFeatures[hoistFeature].mDir == 0) == first.mLeft);
        // (one grabbed the other way, further off: at a run to it, not a roll past it, and up held as he stands there:
        // the game turns him and he climbs, no wait. The nest's camera 11, its Scrab in 29 frames behind him.)
        if (k > 0 && k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eHoistUp && !faces)
        {
            const s32 dir = first.mLeft ? -1 : 1;
            const s32 foot = nav.Nodes()[nav.Edges()[path[k]].mFrom].mX;
            const s32 cell = NavGraph::GridStep(abe.mHalfScale);
            const s32 ahead = (foot - abe.mX) * dir;
            if (ahead > 6 * cell)
            {
                bot.Log("in a hurry: at a run to the hoist at " + std::to_string(foot) + ", the stop's slide under it");
                Prim run = Prim::MoveTo(foot, Gait::eRun);
                run.mKeen = true;
                // (not up at once with a Scrab on this floor, that can run after him by the time he is there: ClimbStep
                // times it. The nest's camera 11: its floor Scrab still turned to go after him as he set off.)
                // (then the run is only the walk to its foot, the edge it is learnt by: taken for the hoist, a stop at its
                // foot was a hoist that "led to 7483,798, not 7483,700" and the way on was gone)
                mLastEdge = path[k - 1];
                if (ScrabRunsAt(bot.GetWorld(), foot, nav.Nodes()[nav.Edges()[path[k]].mFrom].mY, abe.mHalfScale, true) < 0)
                {
                    run.mAfter = Btn::eUp;
                    mLastEdge = path[k];
                }
                return TaskStep::Do(run);
            }
        }
        // (a running jump through a hoist catches its ledge only where the graph has that jump to the ledge: a ledge with no edge to catch in the air is
        // only had from under, up held. The Scrabanian Temple's path 8: the right ledge at 1564 was flown over from 1514, and it was the portal at 1603.)
        bool jumpCatches = false;
        if (k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eHoistUp)
        {
            for (const NavEdge& e : nav.Edges())
            {
                jumpCatches = jumpCatches || (e.mKind == EdgeKind::eRunJump && e.mTo == nav.Edges()[path[k]].mTo);
            }
        }
        if (k > 0 && k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eHoistUp && faces && (jumpCatches || bot.IsAe()))
        {
            const s32 dir = first.mLeft ? -1 : 1;
            const s32 cell = NavGraph::GridStep(abe.mHalfScale);
            const s32 foot = nav.Nodes()[nav.Edges()[path[k]].mFrom].mX;
            const s32 ahead = (foot - abe.mX) * dir;
            // (the jump is asked for at his run-up's first run frame: from a stand a cell and a half on from where he stands, from a run where he
            // is, at the take-off at the soonest: and an open portal of his own within three cells of that takes it)
            const s32 takeoffX = foot - dir * 2 * cell;
            const bool running = abe.mMove == Move::eRun;
            const s32 acceptX = ((takeoffX - abe.mX) * dir > 0 ? takeoffX : abe.mX) + (running ? 0 : dir * 18);
            const bool portalAhead = OpenPortalWithin(bot.GetWorld(), nav, acceptX, nav.Nodes()[nav.Edges()[path[k]].mFrom].mY, first.mLeft, abe.mHalfScale, 3);
            if (ahead >= 2 * cell && ahead <= 4 * cell && !portalAhead)
            {
                bot.Log("in a hurry: up the hoist at " + std::to_string(foot) + " with a running jump, no stop under it");
                return TaskStep::Do(Prim::RunJump(foot - dir * 2 * cell, first.mLeft));
            }
            // (further off: on at a run into the jump, not on past it with a roll or a slide to a stop. The nest's camera 11,
            // run and rolled to the hoist at 7483 from 6609, on to 7508 and back, and the Scrab had him.)
            if (ahead > 4 * cell && !portalAhead)
            {
                // (the run there and the jump as one: a stop from a run slides two to four cells, run to 7408 he slid to
                // 7508. A running jump that goes through a hoist he faces catches its ledge, NavGraph::AddRunJumps.)
                bot.Log("in a hurry: on at a run and up the hoist at " + std::to_string(foot) + " with a running jump");
                return TaskStep::Do(Prim::RunJump(foot - dir * 2 * cell, first.mLeft));
            }
        }
    }
    return std::nullopt;
}

} // namespace Bot
