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

// Leading and no way the followers can take just now: wait for a while (or send the lift away, or wait for the
// doves).
std::optional<TaskStep> GoToTask::WaitWhenTheFollowersHaveNoWay(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    const bool& atGoal = going.mAtGoal;
    bool& led = going.mLed;

    // (no way they can follow him by just now, with them following: waited for a while, not gone off by a door
    // they don't go through. The final Zulag: the trap door of 16 that the angry Mudokon's lever opens and shuts
    // on the floor to wheels 17 and 18, "wait for the trapdoor to close"; gone by the background, the Mudokon
    // after him under the drills of 1650..1774 was drilled.)
    if (!atGoal && mLeading && !led && mLeadNoWay < 600)
    {
        bool following = false;
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            following = following || (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing);
        }
        // (AE: unless what keeps them from it is a UXB that his way hops over: that is turned off for them below, not
        // waited for. Mines path 1, Mudokon#8005 led from 2412,1400 to the portal at 1012 past the UXBs at 1663 and
        // 1713: waited for until it went back to its work, six times over, and never saved.)
        std::vector<s32> way;
        if (following && bot.IsAe() && mDisarms < 4 && nav.FindPath(cur, mIsGoal, bot.EdgeCostFn(mPastScrabs, true, mDropTimed), way) && DisarmTask::OnWay(bot.GetWorld(), nav, way))
        {
            following = false;
        }
        // (AE, saving them: where the only way on for them is down by a bird portal whose doves it scares off, that way
        // after all, as Bot::NoWayOut lets it: the doves are back once he has been off its screen, RescueTask. The Barracks'
        // path 14, #3006 after the flying Slig pulled Lever#4002: the fall off 487,1380 by the portal of 513,1500 was the
        // only way down, refused for its doves; waited for twice 600 frames, the rescue was given up, full run smg11. Half
        // the wait first, for what shuts their way only for now: a trap door, a Slig going by.)
        if (following && bot.IsAe() && bot.SavesMudokons() && mLeadNoWay == 300 && bot.LetDovesFromHere())
        {
            bot.Log("no way the ones following him can come by but down by a bird portal, which scares its doves off: down that way after all");
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        // (AE, saving them, the Barracks: where what shuts their way is a lift away from the stop they would walk onto, and
        // from that stop on the lifts would take them to the portal: led to the cell before it first, then the lift brought
        // there (mLiftStage). Block 2's #10008/#10009 led from 987,1500 to the portal at 937,720: up lift 33 to 960 with him,
        // and the walk 1287,960->1262,960 onto the lift of 1237 shut, that lift up at 840; waited for 600 frames each time
        // and given up, e182. "Step forward and hop to the other lift. Take the lift down and have the Mudokons 'Follow me'
        // ... Ride the lift up to the very top.")
        if (following && mLiftStage == 0 && mLeadNoWay == 0 && bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBarracks)
        {
            const NavGraph::EdgeCost all = bot.EdgeCostFn();
            const auto theirs = [&all](const NavEdge& e) -> s32
            { return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? all(e) : -1; };
            const auto anyLift = [](const NavEdge& e) -> s32
            { return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? e.mCost : -1; };
            std::vector<char> got(nav.Nodes().size(), 0);
            std::vector<s32> none;
            nav.FindPath(cur, [&got](s32 n)
                         {
                             got[n] = 1;
                             return false;
                         }, theirs, none);
            for (const NavEdge& e : nav.Edges())
            {
                const NavNode& to = nav.Nodes()[e.mTo];
                if (e.mKind != EdgeKind::eWalk || !got[e.mFrom] || got[e.mTo] || to.mLiftStop < 0 || all(e) >= 0)
                {
                    continue;
                }
                const NavFeature& stop = nav.Input().mFeatures[to.mLiftStop];
                std::vector<s32> on;
                if (bot.GetWorld().LiftAtStop(stop.mX1, stop.mX2, to.mY, stop.mA != 0) || !nav.FindPath(e.mTo, mIsGoal, anyLift, on))
                {
                    continue;
                }
                // (left in a cover on that floor near it, where there is one: the cell by the stop is out in the open under
                // the Sligs in the background, and he went on from it at once, not timed, and was shot. Block 2's 1287,960,
                // e185; the cover of 1337,960 is two cells on, on the top stop of lift 33, another line, e186.)
                s32 board = e.mFrom;
                const NavNode& by = nav.Nodes()[e.mFrom];
                for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()) && !by.mZCover; n++)
                {
                    const NavNode& c = nav.Nodes()[n];
                    if (got[n] && c.mZCover && std::abs(c.mY - by.mY) <= 5 && c.mHalf == by.mHalf && std::abs(c.mX - by.mX) <= 4 * NavGraph::GridStep(by.mHalf) &&
                        (board == e.mFrom || std::abs(c.mX - by.mX) < std::abs(nav.Nodes()[board].mX - by.mX)))
                    {
                        board = n;
                    }
                }
                mLiftStage = 1;
                mLiftBoard = board;
                mLiftStopAt = e.mTo;
                mGoalAfterLift = mIsGoal;
                mIsGoal = [board](s32 n)
                { return n == board; };
                bot.Log("no way the ones following him can come by: the lift of the stop at " + std::to_string(to.mX) + "," + std::to_string(to.mY) + " is away. Led to " +
                        std::to_string(nav.Nodes()[board].mX) + "," + std::to_string(nav.Nodes()[board].mY) + " first, the lift brought there after");
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        if (following)
        {
            if (mLeadNoWay == 0)
            {
                // (AE, saving them all, the Brewery: and what stops their way, for the log: the edges out of what they can be
                // led to that are not theirs or that the costs refuse. Zulag 9's path 17, #1005 at 662,460, s22/brew/z9b72.)
                std::string why;
                // (and the Barracks: Block 2's #10008/#10009 led from 987,1500 to the portal at 937,720, e181)
                if (bot.SavesMudokons() && (!bot.IsAe() || bot.GetWorld().mBrewery || bot.GetWorld().mBarracks))
                {
                    const NavGraph::EdgeCost all = bot.EdgeCostFn();
                    const auto theirs = [&all](const NavEdge& e) -> s32
                    { return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? all(e) : -1; };
                    std::vector<char> got(nav.Nodes().size(), 0);
                    std::vector<s32> none;
                    nav.FindPath(cur, [&got](s32 n)
                                 {
                                     got[n] = 1;
                                     return false;
                                 }, theirs, none);
                    s32 listed = 0;
                    for (const NavEdge& e : nav.Edges())
                    {
                        if (got[e.mFrom] && !got[e.mTo] && listed < 30 && e.mKind != EdgeKind::eMount)
                        {
                            listed++;
                            s32 sw = 0;
                            s32 value = 0;
                            why += std::string(listed == 1 ? " (out of their reach: " : ", ") + EdgeKindName(e.mKind) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" +
                                   std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + (nav.Condition(e, &sw, &value) && bot.GetWorld().Switch(sw) != value ? " shut by " + std::to_string(sw) : "") +
                                   (all(e) < 0 ? " @" + std::to_string(bot.RefusedAt()) : "");
                        }
                    }
                    why += listed ? ")" : "";
                }
                bot.Log("no way the ones following him can come by just now: waiting" + why);
            }
            mLeadNoWay += 10;
            mSteps--;
            return TaskStep::Do(Prim::Wait(10));
        }
    }
    return std::nullopt;
}

} // namespace BotAe
