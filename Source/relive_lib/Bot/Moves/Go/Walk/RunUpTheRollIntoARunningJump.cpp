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

// HOW: and on from there with a running jump the same way: the run-up, the roll under and the jump.
std::optional<TaskStep> GoToTask::RunUpTheRollIntoARunningJump(Walking& walk)
{
    const Way& way = *walk.mWay;
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    const NavNode& to = *walk.mTo;
    const s32& heading = walk.mHeading;
    std::size_t& lowEnd = walk.mLowEnd;

    // (and on from there with a running jump the same way: the run-up, the roll under and the jump are
    // one move. The Mudomo trial: "quickly duck again on the next screen, then immediately jump to the
    // ledge above". Stood up at the end of the roll to take his run-up, the Paramites had him.)
    if (lowEnd + 1 < path.size() && nav.Edges()[path[lowEnd + 1]].mKind == EdgeKind::eRunJump && nav.Edges()[path[lowEnd + 1]].mLeft == first.mLeft)
    {
        const s32 takeoff = nav.Edges()[path[lowEnd + 1]].mX;
        // (down in the low part already, or nothing low before the jump: the jump's own run-up, which
        // is rolled where it has to be. Measured: from a stand at 2362 it rolled under and was off
        // at 2462. From a run it does not go down by itself: the run into the roll first, to the
        // first low cell.)
        if (lowEnd == last ? (takeoff - here.mX) * heading >= 3 * cell : (abe.mMove == Move::eCrouch || abe.mMove == Move::eRoll || here.mLow))
        {
            mLastEdge = path[lowEnd + 1];
            Prim jump = Prim::RunJump(takeoff, first.mLeft);
            std::size_t on = lowEnd + 2;
            while (on < path.size() && nav.Edges()[path[on]].mKind == EdgeKind::eWalk && nav.Edges()[path[on]].mLeft == first.mLeft)
            {
                on++;
            }
            jump.mRunOut = nav.Edges()[path[lowEnd + 1]].mFeature < 0 && on >= lowEnd + 8;
            // (in a hurry, on into the jumps after it too: the Scrabs' nest's camera 9, landed on the ledge between
            // its gaps and stopped there, the Scrab that jumped after him had him)
            if (mHurry)
            {
                jump.mX2 = nav.Edges()[path[lowEnd + 1]].mX2;
                jump.mX3 = nav.Edges()[path[lowEnd + 1]].mX3;
                mLastEdge = path[ChainJumps(bot, path, lowEnd + 1, jump, true)];
            }
            // (told to run as if chased, with the way on from where it lands a walk to a hoist up: on from the landing
            // into the running jump that catches that hoist, where one sets off ahead of it (Prim mX2). The Paramonian
            // Temple's escape, cam 6: over the gap to 3512, the way on was the walk to the hoist of 3437; landed and
            // stopped, he slid on past the jump's take-off at 3487, turned back for it, and the Paramites had him.)
            if (mChased && jump.mX2 == 0)
            {
                std::size_t k = lowEnd + 2;
                while (k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eWalk && nav.Edges()[path[k]].mLeft == first.mLeft)
                {
                    k++;
                }
                if (k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eHoistUp)
                {
                    const s32 upTo = nav.Edges()[path[k]].mTo;
                    const NavNode& land = nav.Nodes()[nav.Edges()[path[lowEnd + 1]].mTo];
                    const NavGraph::EdgeCost cost = bot.EdgeCostFn();
                    for (std::size_t i = 0; i < nav.Edges().size(); i++)
                    {
                        const NavEdge& c = nav.Edges()[i];
                        if (c.mKind == EdgeKind::eRunJump && c.mTo == upTo && c.mLeft == first.mLeft && c.mFeature >= 0 && nav.Input().mFeatures[c.mFeature].mKind == FeatureKind::eHoist &&
                            nav.Nodes()[c.mFrom].mLine == land.mLine && (c.mX - land.mX) * heading >= 0 && cost(c) >= 0)
                        {
                            jump.mX2 = c.mX;
                            bot.Log("on from the landing at " + std::to_string(land.mX) + " into the running jump off " + std::to_string(c.mX) + " up to " + std::to_string(nav.Nodes()[upTo].mX) + "," +
                                    std::to_string(nav.Nodes()[upTo].mY));
                            break;
                        }
                    }
                }
            }
            return TaskStep::Do(jump);
        }
        if (lowEnd > last && (to.mX - here.mX) * heading >= 3 * cell)
        {
            // (to a stop an even number of cells before the take-off: a roll goes two cells at a
            // time and only comes up into the run at the end of one. Begun at 2387 for the take-off at
            // 2462 he rolled on off the end of the floor.)
            const s32 low = nav.Nodes()[nav.Edges()[path[last + 1]].mTo].mX;
            const s32 pairs = ((takeoff - low) * heading + 2 * cell - 1) / (2 * cell);
            const s32 stop = takeoff - heading * 2 * pairs * cell;
            if ((stop - here.mX) * heading >= 3 * cell)
            {
                // (and on through the roll into the jump, with no stop there: Pilot::StepRunJump)
                Prim jump = Prim::RunJump(takeoff, first.mLeft);
                jump.mRunUp = stop - heading * 2 * cell;
                mLastEdge = path[lowEnd + 1];
                if (mHurry)
                {
                    jump.mX2 = nav.Edges()[path[lowEnd + 1]].mX2;
                    jump.mX3 = nav.Edges()[path[lowEnd + 1]].mX3;
                    mLastEdge = path[ChainJumps(bot, path, lowEnd + 1, jump, true)];
                }
                return TaskStep::Do(jump);
            }
        }
    }
    return std::nullopt;
}

} // namespace Bot
