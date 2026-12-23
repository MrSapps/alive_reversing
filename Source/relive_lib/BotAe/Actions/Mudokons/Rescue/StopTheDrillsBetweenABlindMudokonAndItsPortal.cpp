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

#include "Rescuing.hpp"

namespace BotAe {

// A blind Mudokon: the drills between it and its portal are stopped first.
std::optional<TaskStep> RescueTask::StopTheDrillsBetweenABlindMudokonAndItsPortal(Rescuing& r)
{
    Bot& bot = r.mBot;
    const World& world = *r.mWorld;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;
    const AbeState& abe = *r.mAbe;

    if (mud->mBlind && !mOffDrill && mPhase < RescuePhase::eChant && bot.AbeNode() >= 0 && abe.Settled())
    {
        const s32 mx = mud->mLive ? mud->mLiveX : mud->CentreX();
        const s32 my = mud->mLive ? mud->mLiveY : mud->mY2;
        const s32 px = portal->CentreX();
        // (AE, saving them: from where its way comes onto the portal's floor, BlindWay. The Mines' path 4: the three of
        // 1587..2012,1140 come down by the lift of 1387 to the portal of 1812; the drill of 1900..2126 on that floor,
        // always on, is right of the portal and not on their way, and every rescue of theirs was given up for it.)
        s32 fromX = mx;
        if (bot.IsAe() && bot.SavesMudokons() && std::abs(portal->mY2 - my) > 20)
        {
            const NavGraph& nav = bot.Nav();
            const s32 mudNode = Domain::UseNode(nav, *mud, nullptr);
            const s32 at = nav.NodeAt(px, portal->mY2, portal->mHalf, 30);
            std::vector<s32> way;
            if (at >= 0 && Domain::BlindWay(nav, world, mudNode, *portal, false, way, true))
            {
                for (const s32 idx : way)
                {
                    const NavNode& n = nav.Nodes()[nav.Edges()[idx].mTo];
                    if (n.mLine == nav.Nodes()[at].mLine)
                    {
                        fromX = n.mX;
                        break;
                    }
                }
            }
        }
        for (const Entity& drill : world.mEntities)
        {
            // (with Mudokons to save, those on the portal's floor wherever it starts from: led down onto that floor
            // first, it walked on into them while he went for their levers. The Mines' path 4, from the ledge at
            // 737,1400: "pull all three levers to deactivate the drills" comes before leading them.)
            const s32 fy = bot.SavesMudokons() ? portal->mY2 : my;
            if (drill.mKind != EntityKind::eDrill || drill.mHalf != mud->mHalf || !world.SweepRuns(drill) || (!bot.SavesMudokons() && std::abs(portal->mY2 - my) > 20) || drill.mX2 < std::min(fromX, px) || drill.mX1 > std::max(fromX, px) || drill.mY2 < fy - (mud->mHalf ? 30 : 60) || drill.mY1 > fy)
            {
                continue;
            }
            // (its lever, by whatever way there is to it: past drills too, which the walk there times)
            const Entity* lever = nullptr;
            const s32 want = drill.mInputs[1] ? 1 : 0;
            for (const Entity& e : world.mEntities)
            {
                std::vector<s32> path;
                const s32 node = (e.mKind == EntityKind::eLever || e.mKind == EntityKind::ePullRing) && e.mSwitch == drill.mSwitch && (e.mOp == 2 || e.mOp == (want ? 0 : 1)) && drill.mInputs[0] == 1 && drill.mInputs[2] == 0 ? Domain::UseNode(bot.Nav(), e, nullptr) : -1;
                if (node >= 0 && bot.Nav().FindPath(bot.AbeNode(), node, bot.EdgeCostFn(), path))
                {
                    lever = &e;
                    break;
                }
            }
            if (lever)
            {
                bot.Log("Drill#" + std::to_string(drill.mId) + " is between the blind Mudokon and its portal: stopping it with " + std::string(EntityKindName(lever->mKind)) + "#" + std::to_string(lever->mId) + " first");
                mGo.reset();
                mDrillStop = std::make_unique<UseTask>(lever->mId, want);
                return Next(bot, "");
            }
            if (bot.SavesMudokons())
            {
                return TaskStep::Failed("a drill at work between the Mudokon and its portal: Drill#" + std::to_string(drill.mId) + " from " + std::to_string(fromX));
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
