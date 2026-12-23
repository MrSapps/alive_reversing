#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../SligLock.hpp"
#include "../../Use/Use.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Going.hpp"

namespace Bot {

// A Slig called by a lever comes out near him: he goes down off its floor first, down a hoist or a drop, so that it
// does not shoot him at the lever.
std::optional<TaskStep> SligLockTask::GetOffTheFloorTheCalledSligComesOnto(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;
    const NavGraph& nav = bot.Nav();
    const Entity*& slig = going.mSlig;

    // (AO: a Slig called that comes out after him, from near: off his floor before it is there, down a hoist or a
    // drop, and the chant from below, where it doesn't shoot. Zulag 2's path 2: the lever of 2513,694 sends one down
    // the lift beside it, which shot him on the ledge as it stopped; "run off as a Slig rides the elevator down".)
    // (AE, saving Mudokons too: the Barracks' Block 3, Suite B, path 15 cam 2: the lever of 575..651,99 drops a Slig in
    // at 475..500 onto that floor, which shot him at the lever 12 times; "pull the lever from the right side and
    // immediately lower yourself down the ledge. Possess the Slig")
    if ((!bot.IsAe() || bot.SavesMudokons()) && mPhase == 1 && !mDropped && slig->mInputs[0] == 1 && std::abs(slig->CentreX() - bot.Abe().mX) <= 300)
    {
        // (off already, at a run from the lever (UseTask): only waited for to land)
        if (!mDrop && (!bot.Abe().Settled() || bot.Abe().mMove != Move::eIdle))
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        // (AE, saving them, the Brewery: one that drops in past the end of his floor comes down onto the floor under
        // him, not onto his: he stays up and chants from there. Zulag 4's path 19: the spawner of 938,544 past the lever's
        // floor of 700..900 at 640; he went down onto the Slig's floor at 720 by it and was shot, over and over.)
        if (!mDrop && bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && bot.AbeNode() >= 0)
        {
            const s32 line = nav.Nodes()[bot.AbeNode()].mLine;
            s32 x1 = 1 << 30;
            s32 x2 = -(1 << 30);
            for (const NavNode& n : nav.Nodes())
            {
                if (n.mLine == line)
                {
                    x1 = std::min(x1, n.mX);
                    x2 = std::max(x2, n.mX);
                }
            }
            const s32 margin = NavGraph::GridStep(slig->mHalf) / 2;
            if (slig->CentreX() < x1 - margin || slig->CentreX() > x2 + margin)
            {
                bot.Log("the called Slig drops in past the end of his floor (" + std::to_string(x1) + ".." + std::to_string(x2) + "): he stays up there");
                mDropped = true;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        if (!mDrop)
        {
            const s32 at = bot.AbeNode();
            s32 down = -1;
            for (s32 k = 0; at >= 0 && k < nav.Nodes()[at].mEdgeCount; k++)
            {
                const NavEdge& e = nav.Edges()[nav.Nodes()[at].mFirstEdge + k];
                const s32 drop = nav.Nodes()[e.mTo].mY - nav.Nodes()[at].mY;
                if ((e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eFall) && drop >= 50 && drop <= 150 && !nav.Condition(e, nullptr, nullptr) &&
                    (down < 0 || e.mKind == EdgeKind::eHoistDown))
                {
                    down = e.mTo;
                }
            }
            // (AE: or from a cell or two along his floor, the ledge's end beside the lever: Suite B's hoist at 637,100,
            // the lever's cell 612)
            for (s32 k = 0; bot.IsAe() && down < 0 && at >= 0 && k < static_cast<s32>(nav.Edges().size()); k++)
            {
                const NavEdge& e = nav.Edges()[k];
                const NavNode& from = nav.Nodes()[e.mFrom];
                const s32 drop = nav.Nodes()[e.mTo].mY - from.mY;
                if (e.mKind == EdgeKind::eHoistDown && from.mLine == nav.Nodes()[at].mLine && std::abs(from.mX - bot.Abe().mX) <= 2 * NavGraph::GridStep(from.mHalf) && drop >= 50 && drop <= 150 &&
                    !nav.Condition(e, nullptr, nullptr))
                {
                    down = e.mTo;
                }
            }
            if (down < 0)
            {
                mDropped = true;
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log("off the floor the called Slig comes onto: down to " + std::to_string(nav.Nodes()[down].mX) + "," + std::to_string(nav.Nodes()[down].mY));
            // (AE: down by a bird portal whose doves that scares off, all the same: they are back once he is off its
            // screen. Suite B's hoist at 637,100 lands by the portal of 637,200; refused, he stayed at the lever and was shot.)
            if (bot.IsAe() && bot.SavesMudokons())
            {
                bot.LetDovesDownTo(down);
            }
            mDrop = std::make_unique<GoToTask>("off the called Slig's floor", [down](s32 n)
                                               { return n == down; });
        }
        const TaskStep step = mDrop->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        mDrop.reset();
        mDropped = true;
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

} // namespace Bot
