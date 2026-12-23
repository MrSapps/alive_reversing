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

#include "Beside.hpp"

namespace BotAe {

// S6b2. With no cell of the portal's floor clear of its doves: he goes to a cell of its screen on another floor, and
// the Mudokon follows his x onto the floor by itself.
std::optional<TaskStep> RescueTask::LeadItByHisXOntoItsFloorWhenNoCellIsClear(Rescuing& r, Beside& beside)
{
    Leading& leading = *beside.mLeading;
    Bot& bot = r.mBot;
    const World& world = *r.mWorld;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;
    const s32& node = leading.mNode;
    s32& leadNode = leading.mLeadNode;
    const NavGraph& g = *beside.mG;
    const bool& noneOnItsFloor = beside.mNoneOnItsFloor;

    // (S6b2. With no cell of the portal's floor clear of its doves on its screen: he goes to a cell of that screen on another
    // floor, or across a gap, by a way of his own that keeps clear of the doves, and the Mudokon, following his x along its
    // own floor (AO Mudokon's Brain_10: toward his x, whatever floor he is on, to its floor's end or two cells from his x),
    // comes onto the portal's floor by itself. Chanted for from there. The Scrabanian Temple's path 6: "drop down and jump
    // the gap running left. Jump the gap on the next screen and immediately jump to the ledge. Chant to free the Mudokon".)
    mLeadByX = false;
    if (noneOnItsFloor && node >= 0 && mud->mLive && bot.AbeNode() >= 0)
    {
        const s32 mudAt = g.NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf, 30);
        const s32 cam = g.CameraOf(portal->CentreX(), portal->mY2 - 5);
        const s32 left = portal->mX1;
        const s32 py = portal->mY2;
        const bool half = portal->mHalf;
        const auto scared = [&g, cam, left, py, half](s32 n)
        {
            const NavNode& at = g.Nodes()[static_cast<std::size_t>(n)];
            return at.mHalf == half && g.CameraOf(at.mX, at.mY - 5) == cam && Domain::AoDovesScared(at.mX, at.mY, left, py, half);
        };
        // (his way may go along a Scrab's floor: the way itself times that, GoToTask)
        const NavGraph::EdgeCost all = bot.EdgeCostFn(true, true);
        if (mPortalLogs < 8)
        {
            bot.Log("(AO lead by x: Mudokon at node " + std::to_string(mudAt) + ", it would stop at " + (mudAt < 0 ? std::string("-") : std::to_string(g.Nodes()[static_cast<std::size_t>(Domain::AoFollowerStop(g, mudAt, g.Nodes()[static_cast<std::size_t>(leadNode)].mX))].mX)) +
                    " for him at " + std::to_string(g.Nodes()[static_cast<std::size_t>(leadNode)].mX) + "," + std::to_string(g.Nodes()[static_cast<std::size_t>(leadNode)].mY) + ", cells with no way of his " +
                    std::to_string(mudAt < 0 ? -1 : Domain::AoLeadByX(g, mudAt, portal->mX1, portal->CentreX(), portal->mY2, portal->mHalf, nullptr)) + ")");
        }
        const s32 by = mudAt < 0 ? -1 : Domain::AoLeadByX(g, mudAt, portal->mX1, portal->CentreX(), portal->mY2, portal->mHalf, [&g, &bot, &all, &scared](s32 to)
                                                        {
                                                            std::vector<s32> way;
                                                            return g.FindPath(bot.AbeNode(), [to](s32 n) { return n == to; }, [&all, &scared](const NavEdge& e) -> s32 { return scared(e.mTo) ? -1 : all(e); }, way);
                                                        });
        // (AO: Paramites that team up on the level he chants from: meat for them first, PackMeatStep)
        if (by >= 0 && !mPackFed && world.ThrowablesAreMeat() && world.mRocks > 0 && Domain::PackLevel(g, world, by))
        {
            mPackBy = by;
            const TaskStep fed = PackMeatStep(bot, by);
            if (fed.mKind == TaskStep::Kind::ePrim)
            {
                // (back to this step to lead once the meat is down: it is begun again from the portal)
                mPhase = RescuePhase::eLeadItToThePortal;
                return fed;
            }
        }
        // (with no meat in hand: the sack over them knocked down, PackSackStep)
        if (by >= 0 && !mPackFed && world.mRocks <= 0 && Domain::KnockSack(g, world, nullptr, bot.AbeNode(), nullptr, true))
        {
            mPackBy = by;
            const TaskStep fed = PackSackStep(bot, by);
            if (fed.mKind == TaskStep::Kind::ePrim)
            {
                mPhase = RescuePhase::eLeadItToThePortal;
                return fed;
            }
        }
        if (by >= 0)
        {
            mLeadByX = true;
            const NavGraph* gp = &g;
            bot.Log("no cell of the floor of Mudokon#" + std::to_string(mMud) + "'s portal is out of reach of its doves on its screen: it follows his x along its own floor onto that one, chanted for from " +
                    std::to_string(g.Nodes()[static_cast<std::size_t>(by)].mX) + "," + std::to_string(g.Nodes()[static_cast<std::size_t>(by)].mY));
            // (over a Scrab's floor: a timed stint to the ledge across, ScrabWaryTask. The Scrabanian Temple's path 8, Secret C.)
            std::string wnote;
            if (ScrabWaryTask::Wanted(bot, by, 0, &wnote))
            {
                bot.Log("the way to chant from leads over a Scrab's floor: " + wnote);
                auto wary = std::make_unique<ScrabWaryTask>("to chant from, over a Scrab's floor", by, 0, 0);
                wary->SetSay(mMud);
                mWary = std::move(wary);
                return Next(bot, "");
            }
            mGo = std::make_unique<GoToTask>("to chant from, the Mudokon along its floor", [by](s32 n)
                                             { return n == by; });
            mGo->SetRefuse([gp, cam, left, py, half](s32 n)
                           {
                               const NavNode& at = gp->Nodes()[static_cast<std::size_t>(n)];
                               return at.mHalf == half && gp->CameraOf(at.mX, at.mY - 5) == cam && Domain::AoDovesScared(at.mX, at.mY, left, py, half);
                           });
            return Next(bot, "");
        }
    }
    return std::nullopt;
}

} // namespace BotAe
