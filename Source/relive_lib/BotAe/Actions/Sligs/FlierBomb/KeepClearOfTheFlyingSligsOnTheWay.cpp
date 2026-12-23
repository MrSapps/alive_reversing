#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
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

#include "Flying.hpp"

namespace BotAe {

// Another flying Slig on the way: held where it threw from while the grenade comes down, kept out of its sight,
// thrown at, gone round.
std::optional<TaskStep> FlierBombTask::KeepClearOfTheFlyingSligsOnTheWay(Flying& fly)
{
    std::vector<Domain::FlierTarget>& targets = fly.mTargets;
    const Entity*& lever = fly.mLever;
    const Entity*& orb = fly.mOrb;
    const Entity*& lock = fly.mLock;

    // along and 6 up, a pixel a frame more down each frame), no nearer than its blast leaves it alone.
    // (and on the way to a lever: the Barracks' path 14, where the one over the lever of 214 bombed it as it hung
    // by that lever)
    // (and on the way to Sligs to bomb: Zulag 11, "blow up the other flying Slig", whose round down the shaft at
    // 1195..1400 bombed the one taken over each time it came by)
    if (lock || lever || orb || !targets.empty())
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
        };
        static const Part kParts[] = {
            // The grenade at the other flying Slig: seen gone, it is killed; held where it was thrown from while it comes down.
            {"NoteTheGrenadeAtTheOtherFlyingSligAndHoldWhereItWasThrownFrom", &FlierBombTask::NoteTheGrenadeAtTheOtherFlyingSligAndHoldWhereItWasThrownFrom},
            // A flying Slig on its round: waited for where it never sees him, thrown at when it passes under the grenade.
            {"TakeTheRoundOfAFlyingSligOnItsRound", &FlierBombTask::TakeTheRoundOfAFlyingSligOnItsRound},
            // The other flying Slig on this screen that is in the way.
            {"FindTheOtherFlyingSligOnTheScreen", &FlierBombTask::FindTheOtherFlyingSligOnTheScreen},
            // The Barracks: on the way to an orb, another flying Slig on its screen: held on the screen before, out of its sight,
            // until it is past.
            {"WaitOnTheScreenBeforeTheOrbInTheBarracks", &FlierBombTask::WaitOnTheScreenBeforeTheOrbInTheBarracks},
            // A flying Slig of the map sitting on the lever's screen: held beside it until one of them is gone; 600 frames at
            // most.
            {"HoldBesideTheLeverWhileAMapsFlyingSligSitsOnItsScreen", &FlierBombTask::HoldBesideTheLeverWhileAMapsFlyingSligSitsOnItsScreen},
            // Zulag 11 (AE, saving them): the lever's flying Slig on its round: dashed past to the lever.
            {"DashPastTheFlyingSligToTheLeverInZulagEleven", &FlierBombTask::DashPastTheFlyingSligToTheLeverInZulagEleven},
            // The dash hung for 500 frames or is not on: let go.
            {"LetGoOfTheDashHang", &FlierBombTask::LetGoOfTheDashHang},
            // On a dash to the orb or the lever: no heed of the other flying Slig.
            {"HeedNoFlyingSligInADash", &FlierBombTask::HeedNoFlyingSligInADash},
            // Zulag 2 (AE, saving them): one waited for that never comes is let be after ten seconds, for twenty.
            {"LetBeAFlyingSligThatNeverComesInZulagTwo", &FlierBombTask::LetBeAFlyingSligThatNeverComesInZulagTwo},
            // A place the other can hit from is left for the nearest one it cannot.
            {"GoToAPlaceClearOfTheOtherFlyingSligsReach", &FlierBombTask::GoToAPlaceClearOfTheOtherFlyingSligsReach},
            // One on its round by the lever that faces it: kept out of its height until it has its back to it.
            {"KeepUnderTheOtherOnItsRoundByTheLever", &FlierBombTask::KeepUnderTheOtherOnItsRoundByTheLever},
            // The other flying Slig on the screen: hung for, ambushed, thrown at, or gone round.
            {"DealWithTheOtherFlyingSligInTheWay", &FlierBombTask::DealWithTheOtherFlyingSligInTheWay},
            // A lever's errand: backed off out of the other's sight, kept there while it is about, 900 frames at most.
            {"BackOffOutOfTheOthersSight", &FlierBombTask::BackOffOutOfTheOthersSight},
            // None on the screen: what was said and done about it is reset.
            {"ForgetWhatWasDoneAboutTheOtherFlyingSlig", &FlierBombTask::ForgetWhatWasDoneAboutTheOtherFlyingSlig},
        };
        for (const Part& part : kParts)
        {
            if (const std::optional<TaskStep> done = (this->*part.mAsk)(fly))
            {
                return *done;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe

