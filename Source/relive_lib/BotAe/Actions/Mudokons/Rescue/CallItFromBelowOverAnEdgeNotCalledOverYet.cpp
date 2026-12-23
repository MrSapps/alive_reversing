#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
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

#include "Calling.hpp"

namespace BotAe {

// An edge not called over yet: where he calls it from, a cell he gets to near by, on that screen or the next.
std::optional<TaskStep> RescueTask::CallItFromBelowOverAnEdgeNotCalledOverYet(Rescuing& r, Calling& calling)
{
    Stepping& stepping = *calling.mStepping;
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;
    const AbeState& abe = *r.mAbe;
    const NavGraph& g = *stepping.mG;
    s32& edge = calling.mEdge;

    if (edge >= 0 && mDropEdge != edge)
    {
        const s32 from = bot.AbeNode();
        const NavGraph::EdgeCost all = bot.EdgeCostFn();
        // (a cell he gets to near by, on that screen or the next: not one reached the long way round, through a portal and back
        // over the level. The Stock Yards' path 2: called off the ledge of 5360..5510,315 from 5660,317, by way of the floor
        // below and the portal of 4636, and the Mudokon was left behind; the end of its ledge was the cell, hung from and climbed
        // back up to)
        const s32 call = from < 0 ? -1 : Domain::AoScreenDropCallCell(g, g.Edges()[edge], [&g, from, &all](s32 n)
                                                                       {
                                                                           std::vector<s32> way;
                                                                           return n == from || (g.FindPath(from, n, all, way) && Domain::NearWay(g, way));
                                                                       });
        const NavNode& end = g.Nodes()[g.Edges()[edge].mFrom];
        if (call < 0)
        {
            bot.Log("(Mudokon#" + std::to_string(mMud) + "'s way goes off the end of its floor at " + std::to_string(end.mX) + "," + std::to_string(end.mY) + " onto another screen: no cell of his on its screen past that end to call it off from)");
            mDropGoes = 99;
        }
        else if (const SweepAt* gapless = mud->mFollowing && mSawFlips < 2 ? GaplessSaw(bot.GetWorld().mSweeps, mud->mLiveX, end.mX, mud->mLiveY, mud->mHalf) : nullptr;
                 gapless && SawFlipLever(bot, *gapless))
        {
            // (a saw over its way to the end that never rests, as its switch is: turned the way that rests by its lever
            // first, wherever that is, and then on as before. RuptureFarms' path 15, Secret Area B: saw 11002 over the
            // floor of 794 runs on with no rest at sw39 as it starts, 45 frames each stroke the other way; "pull the
            // lever to slow the meat grinder above and speed up the one you just went past", Lever#12006 on the floor
            // of 1275 below.)
            return Next(bot, "");
        }
        else if (mud->mFollowing && mDropSweepWaits < 600 &&
                 FollowerSwept(bot.GetWorld().mSweeps, mud->mLiveX, end.mX, mud->mLiveY, mud->mHalf, abe.mX, (g.Nodes()[call].mX < abe.mX) != abe.mFacingLeft))
        {
            // (it comes on after him to the end as he goes, under what sweeps its floor on the way: he sets off when that
            // is clear)
            if (mDropSweepWaits == 0)
            {
                bot.Log("Mudokon#" + std::to_string(mMud) + " would walk under a saw on its way to the end of its floor at " + std::to_string(end.mX) + ": waiting for it to be out of the way");
            }
            // (and not where he stands under a sweep himself: there to the nearest cell out of its way. RuptureFarms'
            // path 15, Secret A: he waited for #15016 at 1464 under the saw of 1447..1473, and it had him three times.)
            const s32 wait = SweepFreeWait(g, bot.GetWorld().mSweeps, from, end.mX, 40);
            if (wait >= 0 && wait != from && abe.Settled())
            {
                bot.Log("waiting out of the saw's way at " + std::to_string(g.Nodes()[wait].mX) + "," + std::to_string(g.Nodes()[wait].mY));
                return TaskStep::Do(Prim::MoveTo(g.Nodes()[wait].mX));
            }
            mDropSweepWaits += 2;
            return TaskStep::Do(Prim::Wait(2));
        }
        else
        {
            mDropSweepWaits = 0;
            mDropEdge = edge;
            mDropCall = call;
            mDropGoes++;
            mDropWaits = 0;
            mDropMudX = -1;
            mGo.reset();
            mDropGo = GoToNode(call);
            bot.Log("Mudokon#" + std::to_string(mMud) + "'s way goes off the end of its floor at " + std::to_string(end.mX) + "," + std::to_string(end.mY) + " down onto another screen, where it hears him no more: called off it from " +
                    std::to_string(g.Nodes()[call].mX) + "," + std::to_string(g.Nodes()[call].mY));
        }
    }
    return std::nullopt;
}

} // namespace BotAe
