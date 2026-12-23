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

// AO: down off the Slig floor, the swap: up the hoist again as the Slig comes down after him, to chant from the ledge
// where it cannot get at him.
std::optional<TaskStep> SligLockTask::SwapPlacesWithTheSligComingDown(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& slig = going.mSlig;
    const Entity*& lever = going.mLever;

    // (AO, and down off its floor: the swap. "Jump to the ledge just as the Slig is coming down. Now that you've
    // switched places go ahead and possess him": by the hoist back up, and up it as the Slig comes down onto his floor
    // after him, chanted from there, where it can't get at him. The chant takes 100 frames, and chanted below it came
    // down and shot him first. Zulag 2's path 2, the hoist of 2488 up to the lever's ledge.)
    if (!bot.IsAe() && mPhase == 1 && mDropped && mSwapState < 3 && slig->mInputs[0] == 1 && lever && bot.Abe().Settled())
    {
        const s32 at = bot.AbeNode();
        const s32 stand = Domain::UseNode(nav, *lever, nullptr);
        if (mSwapState == 0)
        {
            mSwapState = 3;
            for (s32 k = 0; at >= 0 && stand >= 0 && k < static_cast<s32>(nav.Edges().size()); k++)
            {
                const NavEdge& e = nav.Edges()[k];
                if (e.mKind == EdgeKind::eHoistUp && nav.Nodes()[e.mFrom].mLine == nav.Nodes()[at].mLine && nav.Nodes()[e.mTo].mLine == nav.Nodes()[stand].mLine &&
                    std::abs(nav.Nodes()[e.mFrom].mX - bot.Abe().mX) <= 200)
                {
                    mSwapEdge = k;
                    mSwapState = 1;
                    bot.Log("the swap: by the hoist at " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + ", up it as the Slig comes down");
                }
            }
        }
        if (mSwapState == 1)
        {
            const s32 foot = nav.Edges()[mSwapEdge].mFrom;
            if (at != foot)
            {
                if (!mSwapGo)
                {
                    mSwapGo = std::make_unique<GoToTask>("to the foot of the hoist for the swap", [foot](s32 n)
                                                         { return n == foot; });
                }
                const TaskStep step = mSwapGo->Next(bot, lastFailed);
                if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
                {
                    return step;
                }
            }
            mSwapGo.reset();
            mSwapState = 2;
        }
        if (mSwapState == 2)
        {
            // (it is coming down: off the ledge's floor, lower than it and over his)
            bool down = false;
            for (const SligAt& s : world.mSligs)
            {
                down = down || (!s.mPossessed && s.mY > nav.Nodes()[stand].mY + 10 && std::abs(s.mX - bot.Abe().mX) <= 250);
            }
            if (!down && mSwapWaits++ < 400)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            mSwapState = 3;
            const s32 top = nav.Edges()[mSwapEdge].mTo;
            mSwapGo = std::make_unique<GoToTask>("up for the swap", [top](s32 n)
                                                 { return n == top; });
            mSwapGo->SetHurry(true);
        }
    }
    return std::nullopt;
}

} // namespace Bot
