#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"


namespace BotAe {

// AO: Sligs in the background shoot into the floor: wait at rest until none can see the next stretch, then go it
// whole.
std::optional<TaskStep> GoToTask::CrossBackgroundSligsFromStopToStop(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;
    bool& zOther = going.mZOther;
    const NavGraph::EdgeCost& goCost = going.mGoCost;

    // AO: the Sligs in the background that shoot into the foreground. ZCrossing is the one owner of the way over their screens: it holds
    // him at rest in a stop until it is certain that none of them can look at the leg to the next stop, then sends him the whole
    // leg (the path is cut at its stop), and fails when no window comes (research/bgsligs_plan.md)
    // (leading too: a led leg is ZCrossing's like any, and only "no first sight" passes it, for the Mudokon with him)
    // (riding is not its crossing: the beast has its own box, speeds and starts, none of them in ZCrossing's numbers; the old overhead decider below keeps
    // the rider. Scrabanian 6, f=171809: a run timed 62 frames for Abe, shot at 3487 on Elum, every retry)
    if (!atGoal && !zOther && !path.empty() && !nav.Input().mIsAe && !bot.GetWorld().mInvisible && !abe.mRiding)
    {
        if (!mZCross.Active() && bot.ZLeg().mStop >= 0)
        {
            mZCross.Adopt(bot.ZLeg());
        }
        const ZCrossing::Answer crossing = mZCross.Ask(nav, abe, bot.GetWorld().Threats(), path, cur, mDwell > 0 ? mDwell + 24 : 0, mLeading, &bot.GetBombCycle());
        bot.ZLeg() = mZCross.Carry();
        if (!crossing.mSay.empty())
        {
            bot.Log(crossing.mSay);
        }
        if (crossing.mKind == ZCrossing::Kind::eHold)
        {
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (crossing.mKind == ZCrossing::Kind::eFail)
        {
            return TaskStep::Failed(crossing.mSay, FailWhy::eOther, FailFlag::kNoZWindow);
        }
        // (a mine that goes round over the leg is timed step by step by BombStep, not run into: the leg is cut at its stop and goes on below.
        // Scrabanian 6, the floor 3312..3687 under two Sligs: a run from 3437 into the mine coming the other way, dead at 3487 on every retry)
        bool mineOnLeg = false;
        if (crossing.mKind == ZCrossing::Kind::eGo && crossing.mDirect)
        {
            mineOnLeg = GoToTask::MineOnLeg(bot.GetWorld().mBombs, abe.mX, crossing.mAim, abe.mY);
        }
        // (a leg ZCrossing has timed against the mine itself (mMine) is not the mine code's: one owner)
        if (crossing.mKind == ZCrossing::Kind::eGo && crossing.mDirect && (!mineOnLeg || crossing.mMine))
        {
            // The whole leg on foot along one floor: gone at its gait to the stop's cell, as timed
            return TaskStep::Do(Prim::MoveTo(crossing.mAim, crossing.mGait));
        }
        if (crossing.mKind == ZCrossing::Kind::eGo)
        {
            std::size_t cut = 0;
            while (cut < path.size() && nav.Edges()[path[cut]].mTo != crossing.mStop)
            {
                cut++;
            }
            if (cut < path.size())
            {
                path.resize(cut + 1);
            }
            else if (!nav.FindPath(cur, crossing.mStop, goCost, path))
            {
                bot.Log("ZCrossing: no way to its stop " + std::to_string(nav.Nodes()[crossing.mStop].mX) + " under this task's costs");
                mZCross.Reset();
            }
            else if (path.empty())
            {
                // On the stop's cell and not yet at rest on it: let him settle (the way on from here is asked again then)
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
