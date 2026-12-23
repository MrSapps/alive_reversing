#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../../Planner/DomainHelpers.hpp"

#include "Bursts.hpp"

namespace BotAe {

// AE, saving them: the raid on a sad Mudokon's keeper (SadKeeper): a Slig taken over from a cell to shoot it.
void Domain::Builder::RaidASadMudokonsKeeperInAe(Bursts& bursts)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const u32& onlySlig = bursts.mOnlySlig;

    // (AE, saving them: the raid on a sad Mudokon's keeper, SadKeeper. Bonewerkz' Secret 22: "possess a Slig from the
    // background. Kill the other Slig and pull the lever at the bottom from the right side to teleport to the background and
    // join Abe. Go left and shoot the Sligs in the foreground".)
    std::set<u32> raided;
    for (const Entity& mud : onlySlig != 0 ? NoneOf<Entity>() : world.mEntities)
    {
        const Entity* keeper = mud.mKind == EntityKind::eMudokon ? SadKeeper(nav, world, mud) : nullptr;
        if (!keeper || !raided.insert(keeper->mId).second || d.mStart.Has({Key::Mud(keeper->mId), 2}))
        {
            continue;
        }
        const s32 cell = RaidCell(nav, world, d.mRegions, *keeper);
        if (cell < 0)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eBurstSlig;
        step.mEntity = 0;
        step.mEdge = cell;
        add("Raid on Slig#" + std::to_string(keeper->mId) + " by a Slig taken over from " + std::to_string(nav.Nodes()[cell].mX) + "," + std::to_string(nav.Nodes()[cell].mY), {regionFact(cell), {Key::Mud(keeper->mId), 0}},
            {{Key::Mud(keeper->mId), 2}}, 1500, step);
    }
}

} // namespace BotAe
