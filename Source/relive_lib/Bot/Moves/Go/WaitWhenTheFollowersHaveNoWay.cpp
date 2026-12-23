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


namespace Bot {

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
        if (following)
        {
            if (mLeadNoWay == 0)
            {
                // (AE, saving them all, the Brewery: and what stops their way, for the log: the edges out of what they can be
                // led to that are not theirs or that the costs refuse. Zulag 9's path 17, #1005 at 662,460, s22/brew/z9b72.)
                std::string why;
                // (and the Barracks: Block 2's #10008/#10009 led from 987,1500 to the portal at 937,720, e181)
                if (bot.SavesMudokons())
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

} // namespace Bot
