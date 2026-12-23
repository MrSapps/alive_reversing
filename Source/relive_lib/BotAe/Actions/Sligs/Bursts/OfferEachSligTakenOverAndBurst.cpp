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
#include "OneSlig.hpp"

namespace BotAe {

// For each Slig there is to take over: from which cells, what it is made to do, and what that needs.
void Domain::Builder::OfferEachSligTakenOverAndBurst(Bursts& bursts)
{
    const World& world = mWorld;

    for (const Entity& slig : world.mEntities)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<OneSligVerdict> (Domain::Builder::*mAsk)(OneSlig&);
        };
        static const Part kParts[] = {
            // Only the Slig asked for; one a spawner has made counts as any other; one shut in a kennel is lured out; one gone,
            // in a kennel or dead already is skipped. Where it is: its place and screen.
            {"LureTheSligOfAKennelOutAndSkipThoseNotToBeTakenOver", &Domain::Builder::LureTheSligOfAKennelOutAndSkipThoseNotToBeTakenOver},
            // The other Sligs of its floor and screen: whether it is alone, which of them spare a Slig taken over (they do not
            // shoot it), which are on a floor under it; a guess costs more.
            {"FindTheSligsOnItsScreenThatWouldShootTheOneTakenOver", &Domain::Builder::FindTheSligsOnItsScreenThatWouldShootTheOneTakenOver},
            // Two Sligs on a screen: the other shoots the one taken over and is taken over next (AO, and FeeCo's lobby): the
            // pair, if there are no more than two.
            {"FindTheMateOfAPairOnItsScreen", &Domain::Builder::FindTheMateOfAPairOnItsScreen},
            // AE, the Barracks: Sligs in the background, two or more on a screen, taken over one at a time from a cover, the
            // nearest first.
            {"FindTheChainOfSligsInTheBackgroundThatShootFromACover", &Domain::Builder::FindTheChainOfSligsInTheBackgroundThatShootFromACover},
            // AO: skip a Slig whose sleeping mate has a Mudokon between them (its chant wakes it); where the only mates are on
            // other floors it counts as alone; with mates and no way to take them on, skip it.
            {"DecideWhetherTheSligsMatesLeaveItAloneOrSkipIt", &Domain::Builder::DecideWhetherTheSligsMatesLeaveItAloneOrSkipIt},
            // AO: one alone in the background that shoots into the foreground is taken over from a cover in the foreground
            // (zLone).
            {"FindIfALoneSligInTheBackgroundShootsIntoTheForeground", &Domain::Builder::FindIfALoneSligInTheBackgroundShootsIntoTheForeground},
            // The security orbs of its screen. AO: under a claw whose zap the chant would meet, the Slig is drawn off its screen
            // from a ledge over its floor to be taken over on the next one.
            {"LureTheSligOffItsScreenFromALedgeOverItsFloorUnderAClawInAo", &Domain::Builder::LureTheSligOffItsScreenFromALedgeOverItsFloorUnderAClawInAo},
            // AO, and AE's FeeCo: with no ledge, from its own floor at the edge of its screen: it says freeze, comes after him
            // onto the next screen, and is taken over there from a cell off its floor.
            {"LureTheSligOffItsScreenFromItsOwnFloorAtTheEdge", &Domain::Builder::LureTheSligOffItsScreenFromItsOwnFloorAtTheEdge},
            // AO, saving them: a Slig that goes after what it sees is drawn onto the next screen of its floor under a thing a
            // lever drops there, the lever pulled from a shadow past the thing.
            {"LureTheSligOntoWhatALeverDropsOnTheNextScreenInAo", &Domain::Builder::LureTheSligOntoWhatALeverDropsOnTheNextScreenInAo},
            // Whether the chant may take it from the other scale, and (AO) whether floors are swapped with it: hung under a
            // ledge's end until it walks off, then up onto it.
            {"WorkOutIfTheOtherScaleOrASwapOfFloorsDoes", &Domain::Builder::WorkOutIfTheOtherScaleOrASwapOfFloorsDoes},
            // Each cell he can chant at it from, a region once, in two goes for each scale: what the take-over needs, what it is
            // made to do after, and what each costs.
            {"OfferTheTakeOversFromTheCellsHeCanChantAtItFrom", &Domain::Builder::OfferTheTakeOversFromTheCellsHeCanChantAtItFrom},
            // AE, saving them: a half-scale Slig taken over from a cell of its screen off its floor, walked to over a Slig in
            // front that walks among Mudokons, and made to shoot it out of the screen.
            {"OfferShootingASligInFrontFromBehindInAe", &Domain::Builder::OfferShootingASligInFrontFromBehindInAe},
        };
        OneSlig one{&bursts, &slig};
        bool stop = false;
        for (const Part& part : kParts)
        {
            const std::optional<OneSligVerdict> verdict = (this->*part.mAsk)(one);
            if (verdict)
            {
                stop = *verdict == OneSligVerdict::eStopTheSligs;
                break;
            }
        }
        if (stop)
        {
            break;
        }
    }
}

} // namespace BotAe

