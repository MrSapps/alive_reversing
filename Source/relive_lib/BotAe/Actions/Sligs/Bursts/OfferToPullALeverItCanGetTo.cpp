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

#include "OneCell.hpp"
#include "OneLever.hpp"

namespace BotAe {

// Walked first to a lever it can get to, by its floors, lifts and drops, and made to pull it there: what he can't get
// to himself; and on to a second one, or to a Slig level with it.
std::optional<OneCellVerdict> Domain::Builder::OfferToPullALeverItCanGetTo(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const Entity& slig = *one.mSlig;
    const s32& sx = one.mSx;
    const s32& sy = one.mSy;
    const std::size_t& k = cell.mK;

    // Or walked first to a lever it can get to, by its floors, lifts and drops, and made to pull it there: what
    // he can't get to himself. Scrabania's path 7: "climb the left ledges to the screen above and chant to
    // possess the Slig. Have him go to the right and kill the sleeping Slig. Take the elevator down then drop
    // to the ground and pull the lever."
    cell.mFrom = nav.Input().mSligsPullLevers ? nav.NodeAt(sx, sy, slig.mHalf, 30) : -1;
    s32& from = cell.mFrom;
    // (AO: one stood in the void past a screen's edge, where no cell is: from the nearest cell of its floor, a few
    // cells off. Paramonia's path 9, Slig#1008 at 661 past the edge at 624 of the floor of 245..622: no cell, so it
    // was never walked to shoot Slig#2003, and the way out that needs that one dead was never found. "Use him to
    // kill the other Slig on the right then destroy him".)
    for (s32 k = 1; from < 0 && !nav.Input().mIsAe && nav.Input().mSligsPullLevers && k <= 3; k++)
    {
        for (const s32 side : {-1, 1})
        {
            const s32 near = nav.NodeAt(sx + side * k * NavGraph::GridStep(slig.mHalf), sy, slig.mHalf, 30);
            if (from < 0 && near >= 0 && !nav.Nodes()[near].mRide)
            {
                from = near;
            }
        }
    }
    for (const Entity& lever : from >= 0 ? world.mEntities : NoneOf<Entity>())
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<OneLeverVerdict> (Domain::Builder::*mAsk)(OneLever&);
        };
        static const Part kParts[] = {
            // A lever not pulled yet that the Slig can get to; one whose switch nothing known reads is a way of last resort
            // (dear).
            {"TakeTheLeverTheSligCanGetToAndBeginThePullStep", &Domain::Builder::TakeTheLeverTheSligCanGetToAndBeginThePullStep},
            // The Slogs the map has asleep on the lever's screen dead first (its shots wake them); the Sligs spawners let out on
            // the way that it shoots as they come; the pull.
            {"OfferPullingTheLeverWithTheSlogsAsleepThereAndTheSligsLetOutGone", &Domain::Builder::OfferPullingTheLeverWithTheSlogsAsleepThereAndTheSligsLetOutGone},
            // AO, saving them: pulled again as each Slig over the self-closing trap door it opens comes onto it, shot as they
            // land.
            {"OfferPullingItAgainForEachSligItDropsAlive", &Domain::Builder::OfferPullingItAgainForEachSligItDropsAlive},
            // AO: on from a lever that sets a Slog kennel going to another such, once the first has let out all it has.
            {"OfferPullingTheNextLeverOfAKennelAfterThisOne", &Domain::Builder::OfferPullingTheNextLeverOfAKennelAfterThisOne},
            // AO: on from any lever to another it can get to after (only where sparing is planned): the Slig taken over is spent
            // with the first pull.
            {"OfferPullingAnyOtherLeverItCanGetToAfterIt", &Domain::Builder::OfferPullingAnyOtherLeverItCanGetToAfterIt},
            // On from the lever to where another Slig is level with it on its screen, and shoot that, a little cheaper than the
            // pull alone.
            {"OfferShootingASligLevelWithTheLeverAfterPullingIt", &Domain::Builder::OfferShootingASligLevelWithTheLeverAfterPullingIt},
        };
        OneLever pulling{&cell, &lever};
        bool stop = false;
        for (const Part& part : kParts)
        {
            const std::optional<OneLeverVerdict> verdict = (this->*part.mAsk)(pulling);
            if (verdict)
            {
                stop = *verdict == OneLeverVerdict::eStopTheLevers;
                break;
            }
        }
        if (stop)
        {
            break;
        }
    }
    return std::nullopt;
}

} // namespace BotAe

