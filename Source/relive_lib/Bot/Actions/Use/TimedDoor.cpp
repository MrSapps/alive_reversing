#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "TimedDoor.hpp"
#include "Use.hpp"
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

TimedDoorTask::~TimedDoorTask()
{
}

bool TimedDoorTask::ThroughDoor(const NavGraph& nav, s32 edge, s32 node)
{
    if (edge < 0 || node < 0)
    {
        return false;
    }
    const NavNode& top = nav.Nodes()[nav.Edges()[edge].mFrom];
    const NavNode& land = nav.Nodes()[nav.Edges()[edge].mTo];
    const NavNode& n = nav.Nodes()[node];
    // (down past the door's floor, no lower than where the crossing lands, and not far off along: under the door)
    return n.mHalf == top.mHalf && n.mY > top.mY + 40 && n.mY <= land.mY + 10 && std::abs(n.mX - land.mX) <= 4 * NavGraph::GridStep(n.mHalf) + std::abs(land.mX - top.mX);
}

s32 TimedDoorTask::LandRunWay(const NavGraph& nav, s32 useNode, s32 edge)
{
    if (useNode < 0 || edge < 0)
    {
        return 0;
    }
    const NavNode& at = nav.Nodes()[useNode];
    const NavNode& start = nav.Nodes()[nav.Edges()[edge].mFrom];
    // (at his own floor's height, a cell or more off: the ring's trap door is ahead of him along it)
    if (start.mHalf != at.mHalf || std::abs(start.mY - at.mY) > 10)
    {
        return 0;
    }
    // (or a run into the door from the ring's own cell, NavGraph::RunIntoTrap: run its way as he lands. The Rupture Farms
    // return's path 15, ring #6000 at 7508 with its door at 7619: let to land and stand first, he set off 38 frames after the
    // grab, ran over the shut door and on to 8782; landed into the run, he was through)
    if (std::abs(start.mX - at.mX) < NavGraph::GridStep(at.mHalf))
    {
        const NavEdge& e = nav.Edges()[edge];
        return e.mRunIn ? (e.mLeft ? -1 : 1) : 0;
    }
    return start.mX < at.mX ? -1 : 1;
}

TaskStep TimedDoorTask::Next(Bot& bot, const std::string& lastFailed)
{
    if (!mPulled)
    {
        if (!mUse)
        {
            auto use = std::make_unique<UseTask>(mLever, mWant);
            // AO: a ring with the trap door's edge along his floor: pulled facing it, landing into a run that way (LandRunWay)
            const Entity* ring = bot.GetWorld().Find(mLever);
            const s32 way = ring && ring->mKind == EntityKind::ePullRing && mEdge >= 0 ? LandRunWay(bot.Nav(), Domain::UseNode(bot.Nav(), *ring, nullptr), mEdge) : 0;
            if (way != 0)
            {
                use->SetLandRun(way);
            }
            // (AE, saving them: through a door a lever opens under him, the walk out of the landing held as he comes down onto the floor
            // below, for what the plan does next: the hand run of Secret 13 held right through the fall, walked out of the landing 13
            // frames sooner)
            
            mUse = std::move(use);
        }
        // AE, saving them all: a ring that drops him through a trap door onto a floor a drill sweeps: pulled only when
        // his way off that floor, out of the drill's reach, is clear of it as he will go it after landing, the
        // walkthrough's "pull the ring when the drill below is on the left, then hold right to roll under the pipe and
        // drop off the edge". Measured (the Mudomo vault's path 15, ring #6009 at 1187,360): the press to his feet on
        // the floor of 460 is 30 frames, and he is turned and crouched to roll some 35 later. Timed for the landing cell
        // only, he landed with the drill parked by the way out and coming back for him.
        
        const TaskStep step = mUse->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        mPulled = true;
        bot.TimedRun(true);
        const s32 to = mOut >= 0 ? mOut : bot.Nav().Edges()[mEdge].mTo;
        // (AO: or wherever under the door he comes down, through it at a run: RuptureFarms' path 15, run off through the door of
        // ring #6000 at 8650,316, he came down on the ledge of 694 at 8757, past the 8657,794 the walk off was drawn to, and
        // was killed hoisting down to it by the Slig asleep there; that ledge was where the plan went next. ThroughDoor)
        const NavGraph* nav = &bot.Nav();
        const s32 edge = mEdge;
        const bool anyUnder = mOut < 0;
        mGo = std::make_unique<GoToTask>("through before it shuts", [to, nav, edge, anyUnder](s32 n)
                                         { return n == to || (anyUnder && ThroughDoor(*nav, edge, n)); });
        mGo->SetHurry(true);
        // (the thing the plan was for next is the lever just pulled: what it goes on to is the second)
        mGo->SetPlanSecond();
        if (mOut >= 0)
        {
            mGo->SetChased(true);
            mGo->SetRollOff();
        }
        bot.Log("the lever is pulled: through to " + std::to_string(bot.Nav().Nodes()[to].mX) + "," + std::to_string(bot.Nav().Nodes()[to].mY) + " before the trap door shuts");
    }
    const TaskStep step = mGo->Next(bot, lastFailed);
    if (step.mKind != TaskStep::Kind::ePrim)
    {
        bot.TimedRun(false);
    }
    return step;
}

} // namespace Bot
