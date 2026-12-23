#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "StepOn.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace BotAe {

StepOnTask::~StepOnTask() = default;

TaskStep StepOnTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* plate = world.Find(mPlate);
    if (!plate)
    {
        return TaskStep::Failed("no such entity");
    }
    if (mWas < 0)
    {
        mWas = world.Switch(plate->mSwitch, true);
    }
    if (world.Switch(plate->mSwitch, true) != mWas || (mWant >= 0 && (world.Switch(plate->mSwitch, true) != 0 ? 1 : 0) == mWant))
    {
        return TaskStep::Done();
    }
    TaskStep step;
    if (!RunGo(mGo, bot, lastFailed, step))
    {
        return step;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        return step;
    }
    if (++mWaits > 40)
    {
        return TaskStep::Failed("the foot switch did nothing");
    }
    const s32 on = mOn;
    if (bot.AbeNode() == on && mPhase == 0)
    {
        // (on it already: a cell off it, on the same floor, and back)
        mPhase = 1;
        const NavGraph* g = &nav;
        const s32 cell = NavGraph::GridStep(nav.Nodes()[on].mHalf);
        mGo = std::make_unique<GoToTask>("off the foot switch", [g, on, cell](s32 n)
                                         { return n != on && g->Nodes()[n].mLine == g->Nodes()[on].mLine && std::abs(g->Nodes()[n].mX - g->Nodes()[on].mX) <= cell + 2; });
        return TaskStep::Do(Prim::Wait(1));
    }
    if (bot.AbeNode() != on)
    {
        // (along his own floor, a few cells off with nothing between: walked onto. By the way the costs of
        // plates have, the way to it from beside it was a hop over it onto the other plate of its gate, which
        // turned the gate the other way: the second Mudomo vault's locks)
        const NavNode& here = nav.Nodes()[bot.AbeNode() >= 0 ? bot.AbeNode() : on];
        const NavNode& to = nav.Nodes()[on];
        if (bot.AbeNode() >= 0 && here.mLine == to.mLine && std::abs(here.mX - to.mX) <= 6 * NavGraph::GridStep(to.mHalf) &&
            !Domain::GateBetween(nav, world, here.mX, to.mX, to.mY, to.mHalf) && !Domain::WallBetween(nav, here.mX, to.mX, to.mY, to.mHalf))
        {
            return TaskStep::Do(Prim::MoveTo(to.mX, Gait::eWalk));
        }
        mPhase = 2;
        mGo = std::make_unique<GoToTask>("onto the foot switch", [on](s32 n)
                                         { return n == on; });
        return TaskStep::Do(Prim::Wait(1));
    }
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace BotAe
