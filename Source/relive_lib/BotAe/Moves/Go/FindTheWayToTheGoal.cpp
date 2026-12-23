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

// Finds the way to the goal; with none: a lift comes, a lift is called, a gate is pulled, or the step fails.
std::optional<TaskStep> GoToTask::FindTheWayToTheGoal(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;
    bool& led = going.mLed;
    bool& zOther = going.mZOther;

    // (in a hurry, AO: a running jump from further back is as good as its run-up, NavGraph::kRunBackCost)
    const NavGraph::EdgeCost baseCost = bot.EdgeCostFn(mPastScrabs, true, mDropTimed);
    const bool hurry = mHurry;
    const std::function<bool(s32)>& refuse = mRefuse;
    going.mGoCost = [baseCost, hurry, &refuse](const NavEdge& e) -> s32
    {
        // (cells the one who sends him keeps him out of: RescueTask's way round a bird portal's doves)
        if (refuse && refuse(e.mTo))
        {
            return -1;
        }
        const s32 c = baseCost(e);
        if (c < 0 || e.mKind != EdgeKind::eRunJump || e.mCost < NavGraph::kRunBackCost || e.mCost > NavGraph::kRunBackCost + 14)
        {
            return c;
        }
        return hurry ? c - e.mCost + 40 : c;
    };
    const NavGraph::EdgeCost& goCost = going.mGoCost;
    if (!atGoal && !led && !zOther && (!nav.FindPath(cur, mIsGoal, goCost, path) || path.empty()))
    {
        // With a lift on its way to a stop the way goes onto: that is waited for (one a timer sends, after the
        // lever that dropped him here: the Mudomo hub at 3187,1260)
        const NavGraph::EdgeCost all = bot.EdgeCostFn();
        const World& w = bot.GetWorld();
        const auto away = [&nav, &w](const NavEdge& e)
        {
            const NavNode& to = nav.Nodes()[e.mTo];
            return to.mLiftStop >= 0 && nav.Nodes()[e.mFrom].mLiftStop < 0 && !w.LiftAtStop(nav.Input().mFeatures[to.mLiftStop].mX1, nav.Input().mFeatures[to.mLiftStop].mX2, to.mY, nav.Input().mFeatures[to.mLiftStop].mA != 0);
        };
        std::vector<s32> soon;
        if (mLiftComeWaits < 400 && nav.FindPath(cur, mIsGoal, [&](const NavEdge& e) -> s32
                                                 {
                                                     s32 sw = 0;
                                                     s32 value = 0;
                                                     const s32 cost = all(e);
                                                     // (not a drop down a shaft onto the lift at another stop: that is no stop it is waited at)
                                                     return cost < 0 && away(e) && e.mShaft < 0 && !(nav.Condition(e, &sw, &value) && w.Switch(sw) != value) ? e.mCost : cost;
                                                 }, soon))
        {
            for (s32 idx : soon)
            {
                const NavEdge& e = nav.Edges()[idx];
                if (all(e) >= 0 || !away(e))
                {
                    continue;
                }
                const NavNode& stop = nav.Nodes()[e.mTo];
                for (const LiftAt& lift : w.mLifts)
                {
                    if (stop.mX >= lift.mX1 && stop.mX <= lift.mX2)
                    {
                        const bool moves = mLiftComeY != -100000 && lift.mY != mLiftComeY;
                        const bool nearer = std::abs(lift.mY - stop.mY) < std::abs(mLiftComeY - stop.mY);
                        const bool first = mLiftComeY == -100000;
                        mLiftComeY = lift.mY;
                        if (first || (moves && nearer))
                        {
                            if (mLiftComeWaits == 0)
                            {
                                bot.Log("the lift is on its way to " + std::to_string(stop.mX) + "," + std::to_string(stop.mY) + ": waiting for it");
                            }
                            mLiftComeWaits += 2;
                            return TaskStep::Do(Prim::Wait(2));
                        }
                    }
                }
                break;
            }
            // A lift that is at its other stop, with a lever by the way that sends it to this one (a lift mover):
            // the lever is pulled. (Feeco's path 3, where a Slig has ridden it down: "using the lever to summon
            // the lift back up".)
            for (s32 idx : soon)
            {
                const NavEdge& e = nav.Edges()[idx];
                if (all(e) >= 0 || !away(e) || mLiftCalls >= 3)
                {
                    continue;
                }
                const NavNode& stop = nav.Nodes()[e.mTo];
                const s32 moverSwitch = nav.Input().mFeatures[stop.mLiftStop].mSwitch;
                for (const Entity& lever : w.mEntities)
                {
                    // (its switch on already, and the lift ridden off since: off, and on again if that is not it.
                    // A lift mover sends the lift its way as its switch goes on and back as it goes off. Zulag 10,
                    // the lift at 1962 that the Slig rode up after the lever had sent it down.)
                    if (moverSwitch <= 1 || lever.mKind != EntityKind::eLever || lever.mSwitch != moverSwitch)
                    {
                        continue;
                    }
                    const s32 at = Domain::UseNode(nav, lever, nullptr);
                    std::vector<s32> toLever;
                    if (at >= 0 && (at == cur || nav.FindPath(cur, [at](s32 n)
                                                              { return n == at; }, all, toLever)))
                    {
                        mLiftCalls++;
                        mLiftComeWaits = 0;
                        mLiftComeY = -100000;
                        bot.Log("the lift is away from " + std::to_string(stop.mX) + "," + std::to_string(stop.mY) + ": calling it with Lever#" + std::to_string(lever.mId));
                        mLiftCall = std::make_unique<UseTask>(lever.mId, w.Switch(moverSwitch) != 0 ? 0 : 1);
                        return Next(bot, "");
                    }
                }
                break;
            }
        }
        // Leading Mudokons (or on the way to them for it, mPullGates), a gate shut by a lever he can get to, which opens it (and may shut another behind):
        // the lever is pulled, and on from there. Zulag 5's Slog pen, whose lever 140 opens the gate at 762 and
        // shuts the one at 1062: in with the gate behind open, the lever, and out by the other. ("Go left and have
        // the last Mudokon 'Follow me' to the right to join the others".)
        if ((mLeading || mPullGates) && mGateCalls < 4)
        {
            std::vector<char> got(nav.Nodes().size(), 0);
            std::vector<s32> none;
            nav.FindPath(cur, [&got](s32 n)
                         {
                             got[n] = 1;
                             return false;
                         }, all, none);
            got[cur] = 1;
            for (const NavEdge& e : nav.Edges())
            {
                s32 sw = 0;
                s32 value = 0;
                if (!got[e.mFrom] || got[e.mTo] || !nav.Condition(e, &sw, &value) || sw <= 1 || sw >= 256 || w.Switch(sw) == value)
                {
                    continue;
                }
                for (const Entity& lever : w.mEntities)
                {
                    const s32 at = lever.mKind == EntityKind::eLever && lever.mSwitch == sw && !lever.mGone ? Domain::UseNode(nav, lever, nullptr) : -1;
                    if (at >= 0 && got[at])
                    {
                        mGateCalls++;
                        bot.Log("leading, the gate at " + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + " is shut: Lever#" + std::to_string(lever.mId) + " for it");
                        mLiftCall = std::make_unique<UseTask>(lever.mId, value);
                        return Next(bot, "");
                    }
                }
            }
        }
        // (what stops it, for the log: the edges out of what can be got to that the cost function refuses)
        std::string why;
        bool noRouteLiftAway = false;
        {
            std::vector<char> got(nav.Nodes().size(), 0);
            std::vector<s32> none;
            nav.FindPath(cur, [&got](s32 n)
                         {
                             got[n] = 1;
                             return false;
                         }, all, none);
            s32 listed = 0;
            bool liftAway = false;
            for (const NavEdge& e : nav.Edges())
            {
                if (got[e.mFrom] && !got[e.mTo] && all(e) < 0 && listed < 40 && e.mKind != EdgeKind::eMount)
                {
                    listed++;
                    why += std::string(listed == 1 ? " (refused: " : ", ") + EdgeKindName(e.mKind) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY);
                    // (and what of it is known: Sligs watch where it goes, or a switch has it shut)
                    s32 sw = 0;
                    s32 value = 0;
                    const NavNode& to = nav.Nodes()[e.mTo];
                    why += Domain::SligWatched(nav, w, to.mX, to.mY, to.mHalf) ? " watched" : "";
                    why += nav.Condition(e, &sw, &value) && w.Switch(sw) != value ? " shut by " + std::to_string(sw) : "";
                    why += bot.Banned(static_cast<s32>(&e - nav.Edges().data())) ? " banned" : "";
                    // (and by which rule of the costs, for one that none of those is: Bot.cpp's line)
                    all(e);
                    why += " @" + std::to_string(bot.RefusedAt());
                    liftAway = liftAway || bot.RefusedAt() == Bot::kRefusedLiftAway;
                }
            }
            why += listed ? ")" : "";
            why += liftAway ? std::string(kLiftAway) : "";
            noRouteLiftAway = liftAway;
            // (and whether the goal is to be got to at all, and where its cells are: a goal no cell of which can be got to by any
            // way is not a matter of what the costs refuse)
            s32 goals = 0;
            s32 reached = 0;
            std::string cells;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                if (mIsGoal(static_cast<s32>(n)))
                {
                    goals++;
                    reached += got[n] ? 1 : 0;
                    cells += (goals <= 4 ? " " + std::to_string(nav.Nodes()[n].mX) + "," + std::to_string(nav.Nodes()[n].mY) : "");
                }
            }
            why += " [goal cells " + std::to_string(goals) + cells + ", " + std::to_string(reached) + " got to]";
            // (the edges out of what the way's own costs get to that they refuse, where those are not the ones above)
            std::vector<char> gotGo(nav.Nodes().size(), 0);
            nav.FindPath(cur, [&gotGo](s32 n)
                         {
                             gotGo[n] = 1;
                             return false;
                         }, goCost, none);
            s32 refusedGo = 0;
            for (const NavEdge& e : nav.Edges())
            {
                if (gotGo[e.mFrom] && !gotGo[e.mTo] && got[e.mTo] && goCost(e) < 0 && refusedGo++ < 8)
                {
                    why += " [way's costs refuse " + std::string(EdgeKindName(e.mKind)) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + " @" + std::to_string(bot.RefusedAt()) + "]";
                }
            }
        }
        return TaskStep::Failed("no route from " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + why, FailWhy::eNoRoute, noRouteLiftAway ? FailFlag::kLiftAway : 0u);
    }
    return std::nullopt;
}

} // namespace BotAe
