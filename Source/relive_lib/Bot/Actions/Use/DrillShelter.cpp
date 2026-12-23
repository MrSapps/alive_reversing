#include <cmath>
#include "../TaskBase.hpp"
#include "DrillShelter.hpp"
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

namespace Bot {

DrillShelterTask::~DrillShelterTask() = default;

// (Fleeches after him near enough to come at him)
static bool FleechesAfterHim(Bot& bot)
{
    for (const RockAt& f : bot.GetWorld().mFleechesAwake)
    {
        if (f.mChasing && f.mHalf == bot.Abe().mHalfScale && std::abs(f.mX - bot.Abe().mX) <= 600 && std::abs(f.mY - bot.Abe().mY) <= 400)
        {
            return true;
        }
    }
    return false;
}

s32 DrillShelterTask::Find(Bot& bot)
{
    if (!bot.IsAe() || !bot.SavesMudokons() || bot.AbeNode() < 0 || !FleechesAfterHim(bot))
    {
        return -1;
    }
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    std::vector<char> shelter(nav.Nodes().size(), 0);
    bool any = false;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        if (c.mLine < 0 || c.mRide || c.mHalf != bot.Abe().mHalfScale)
        {
            continue;
        }
        const NavLine& line = nav.Input().mLines[c.mLine];
        const s32 cell = NavGraph::GridStep(c.mHalf);
        const bool corner = c.mX - std::min(line.mX1, line.mX2) < cell || std::max(line.mX1, line.mX2) - c.mX < cell;
        const s32 tall = c.mHalf ? 30 : 60;
        for (const Entity& drill : corner ? world.mEntities : NoneOf<Entity>())
        {
            // (one that goes along, over where he stands and clear of him crouched: 678 over the floor of 719)
            if (drill.mKind == EntityKind::eDrill && drill.mHalf == c.mHalf && drill.mX2 - drill.mX1 > drill.mY2 - drill.mY1 && world.SweepLive(drill) && c.mX >= drill.mX1 - 11 && c.mX <= drill.mX2 + 11 &&
                drill.mY2 >= c.mY - tall && drill.mY2 < c.mY - tall / 2 - 4)
            {
                shelter[n] = 1;
                any = true;
            }
        }
    }
    if (!any)
    {
        return -1;
    }
    if (shelter[bot.AbeNode()])
    {
        return bot.AbeNode();
    }
    std::vector<s32> path;
    if (!nav.FindPath(bot.AbeNode(), [&shelter](s32 n) { return shelter[n] != 0; }, bot.EdgeCostFn(), path) || path.empty())
    {
        return -1;
    }
    return nav.Edges()[path.back()].mTo;
}

TaskStep DrillShelterTask::Next(Bot& bot, const std::string& lastFailed)
{
    const AbeState& abe = bot.Abe();
    if (!mThere)
    {
        if (bot.AbeNode() == mNode && abe.Settled())
        {
            mThere = true;
            mGo.reset();
            bot.Log("in the corner at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " under the drill: crouched there for the Fleeches");
        }
        else
        {
            if (!mGo)
            {
                mGo = GoToNode(mNode);
                mGo->SetStayDown();
                mGo->SetHurry(true);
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
            if (bot.AbeNode() != mNode)
            {
                return TaskStep::Failed("couldn't get to the corner under the drill");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    if (abe.mMove != Move::eCrouch)
    {
        return abe.Settled() ? TaskStep::Do(Prim::Press(Btn::eDown)) : TaskStep::Do(Prim::Wait(1));
    }
    if (FleechesAfterHim(bot) && mWaits < 1500)
    {
        mWaits += 4;
        return TaskStep::Do(Prim::Wait(4));
    }
    bot.Log(mWaits >= 1500 ? "the Fleeches are still about: on all the same" : "no Fleech after him any more");
    return TaskStep::Done();
}

} // namespace Bot
