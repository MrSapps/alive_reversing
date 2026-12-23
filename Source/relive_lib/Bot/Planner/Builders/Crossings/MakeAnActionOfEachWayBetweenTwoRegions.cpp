#include "../../../Domain.hpp"
#include "../../../Actions/TaskBase.hpp"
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
#include "../../DomainHelpers.hpp"

#include "Ways.hpp"
#include "Crossing.hpp"

namespace Bot {

// From region to region: one action (or more) for each of those ways.
void Domain::Builder::MakeAnActionOfEachWayBetweenTwoRegions(Ways& ways)
{
    const std::vector<NavEdge>& edges = mEdges;
    Domain& d = mD;

    ways.mCrossFrom = d.mActions.size();
    for (std::size_t i = 0; i < edges.size(); i++)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<CrossingVerdict> (Domain::Builder::*mAsk)(Crossing&);
        };
        static const Part kParts[] = {
            // The edge and the regions it joins: one inside a region, or one that cannot be used now, is left.
            {"TakeTheEdgeIfItIsUsed", &Domain::Builder::TakeTheEdgeIfItIsUsed},
            // The condition the edge carries, if any (a gate, a trap door, a mine, an electric wall); not the cheapest of its
            // kind between the two regions: left.
            {"LeaveAllButTheCheapestWayOfEachKind", &Domain::Builder::LeaveAllButTheCheapestWayOfEachKind},
            // AO: nor down a lift's shaft with the lift standing at that stop now, nor where the way to it is that lift ridden
            // down.
            {"LeaveTheWayDownAShaftWhereTheLiftStandsInAo", &Domain::Builder::LeaveTheWayDownAShaftWhereTheLiftStandsInAo},
            // What the crossing needs: to be in the region it starts from; AE, saving them: for a hop over a scrap of floor, the
            // Mudokons of the floor it lands on saved.
            {"NeedHisRegionAndTheMudokonsOfTheFloorAScrapHopLandsOnInAe", &Domain::Builder::NeedHisRegionAndTheMudokonsOfTheFloorAScrapHopLandsOnInAe},
            // AO: on from the floor of a Slig that a timed mine by it can get, off the far side of it from that mine: with it
            // dead first.
            {"NeedTheSligByATimedMineDeadBeforeWalkingByItInAo", &Domain::Builder::NeedTheSligByATimedMineDeadBeforeWalkingByItInAo},
            // Onto the stop of a lift away: once it is brought there (AO: or there now); a lift ridden past a floor a Slig is
            // awake on, the beast's bell, a Slig's floor ridden onto: with those Sligs dead.
            {"NeedTheLiftOrTheBeastThereAndTheSligsOfTheRideDead", &Domain::Builder::NeedTheLiftOrTheBeastThereAndTheSligsOfTheRideDead},
            // The switch that shuts the way set, unless it goes by turns by itself (an angry worker's lever, a zone's trap doors
            // in AE) or is a lift's mover.
            {"NeedTheSwitchOfTheConditionTheEdgeCarries", &Domain::Builder::NeedTheSwitchOfTheConditionTheEdgeCarries},
            // On along a floor Sligs walk under a security orb, from the side of an open gate its lever is on: with the gate shut
            // on them first; down by the lever's side, dearer the further from the lever.
            {"ShutTheGateOnTheSligsOfAFloorUnderASecurityOrbFirst", &Domain::Builder::ShutTheGateOnTheSligsOfAFloorUnderASecurityOrbFirst},
            // An edge carries one condition: the other dangers on it (a Slog pen, a flier's stretch, several mines of a running
            // jump, a mine an electric wall's beam reaches in AO) are needed gone too.
            {"NeedTheOtherDangersTheEdgeCarriesGoneToo", &Domain::Builder::NeedTheOtherDangersTheEdgeCarriesGoneToo},
            // AO: onto the floor of a Slog kennel's trigger zone from outside it, with that kennel let out first.
            {"NeedTheKennelOfTheZoneHeEntersLetOutInAo", &Domain::Builder::NeedTheKennelOfTheZoneHeEntersLetOutInAo},
            // A teleporter whose switch is made of others: those that nothing in it sets have to be on first.
            {"NeedTheLocksOfATeleportersSwitchOnFirst", &Domain::Builder::NeedTheLocksOfATeleportersSwitchOnFirst},
            // Onto a floor a loose Scrab can get at him on (off one is fine): only unseen, or with a gate shut between them; the
            // second way is made apart (other, both).
            {"GoUnseenOrBehindAGateOntoAFloorALooseScrabReaches", &Domain::Builder::GoUnseenOrBehindAGateOntoAFloorALooseScrabReaches},
            // Down onto a floor a Slog that is after him is loose on: not while it is (AO: a drop onto a chasing Slog's floor is
            // priced instead, and a Slog lured onto a mine is no hindrance).
            {"NeedNoSlogLooseOnTheFloorHeComesOnto", &Domain::Builder::NeedNoSlogLooseOnTheFloorHeComesOnto},
            // AO: onto the floor of a motion detector whose alarm makes a Slig, with that Slig gone first; a way the flying mines
            // leave no time for, with the moving bombs of its screen gone.
            {"NeedTheSligOfAMotionDetectorAndTheMovingBombsOfTheScreenGoneInAo", &Domain::Builder::NeedTheSligOfAMotionDetectorAndTheMovingBombsOfTheScreenGoneInAo},
            // Onto a floor whose Sligs electric walls are there to get: with those Sligs gone, or dearly (zapped).
            {"FindTheSligsOnTheFloorElectricWallsGet", &Domain::Builder::FindTheSligsOnTheFloorElectricWallsGet},
            // AO, saving them: through a bird portal of his own, the Sligs that walk into the reach of its doves dead, and a mine
            // on the run-up to it blown.
            {"NeedTheScarersAndTheMinesOfABirdPortalGoneInAo", &Domain::Builder::NeedTheScarersAndTheMinesOfABirdPortalGoneInAo},
            // AO, saving them: a running jump over the beat of a Slig awake on its floor and screen, out of the shadows: with
            // that Slig dead.
            {"NeedTheSligOfTheBeatARunningJumpGoesOverDeadInAo", &Domain::Builder::NeedTheSligOfTheBeatARunningJumpGoesOverDeadInAo},
            // The step of the crossing; of the two ways, with the power to go unseen and with a gate, the one without the power
            // comes first.
            {"BeginTheStepAndPutTheWayThatDoesWithoutThePowerFirst", &Domain::Builder::BeginTheStepAndPutTheWayThatDoesWithoutThePowerFirst},
            // AO: onto the floor of a Slig he has run from this visit, near it, or of a spawner's Slig that is out after him:
            // with it dead (landGuards, spawnGuards).
            {"NeedTheSligsHeHasRunFromOrThatAreOutAfterHimDeadInAo", &Domain::Builder::NeedTheSligsHeHasRunFromOrThatAreOutAfterHimDeadInAo},
            // Down onto a floor right by a Slig awake on it, out of the shadows, where its beat is narrow, a bomb can be armed for
            // it or a drop smashes it: with it dead.
            {"NeedTheSligOfALandingDeadWhereItsBeatIsNarrowOrABombOrADropSmashesIt", &Domain::Builder::NeedTheSligOfALandingDeadWhereItsBeatIsNarrowOrABombOrADropSmashesIt},
            // Down in front of a Slig awake that faces where he lands: with it dead, or unseen (facingGuards, facing).
            {"NeedTheSligsFacingWhereHeLandsDeadOrUnseen", &Domain::Builder::NeedTheSligsFacingWhereHeLandsDeadOrUnseen},
            // AO: up a hoist from another screen in front of one the map has face it; down into the zone of spawners' Sligs or
            // onto their floor: with them dead.
            {"NeedTheSligsAHoistUpOrASpawnersZoneLandsHimByDeadInAo", &Domain::Builder::NeedTheSligsAHoistUpOrASpawnersZoneLandsHimByDeadInAo},
            // From or onto a floor Sligs watch with no shadow to go by: unseen, or with those Sligs dead (sligFloor).
            {"GoUnseenOrWithTheWatchersDeadFromOrOntoAFloorSligsWatch", &Domain::Builder::GoUnseenOrWithTheWatchersDeadFromOrOntoAFloorSligsWatch},
            // The ways past the Sligs it lands by: with the Sligs it lands in front of dead, or unseen; dearer in over a screen's
            // edge.
            {"MakeTheWaysWithTheSligsItLandsByDeadOrUnseen", &Domain::Builder::MakeTheWaysWithTheSligsItLandsByDeadOrUnseen},
            // Onto the floor a Slig walks, from off it: dearer; AE: and onto a floor with Slogs up on it.
            {"PriceALandingOnTheBeatOfASligOrWithSlogsUpOn", &Domain::Builder::PriceALandingOnTheBeatOfASligOrWithSlogsUpOn},
            // Riding or landing into the waking reach of a Slig asleep at his level on its screen: with it dead; dearly woken
            // where there may be no getting at it.
            {"NeedTheSligAsleepAtHisLevelDeadBeforeHeLandsOrRidesInItsReach", &Domain::Builder::NeedTheSligAsleepAtHisLevelDeadBeforeHeLandsOrRidesInItsReach},
            // The cost of the beats and the Slogs, and the way with the Sligs electric walls get dead.
            {"MakeTheWayWithTheSligsElectricWallsGetDead", &Domain::Builder::MakeTheWayWithTheSligsElectricWallsGetDead},
            // What the crossing gives: the region it lands in; AO, saving them: the switch of a zone that shuts a way, if he goes
            // into one.
            {"GiveTheRegionHeLandsInAndTheSwitchOfAZoneThatShutsAWayInAo", &Domain::Builder::GiveTheRegionHeLandsInAndTheSwitchOfAZoneThatShutsAWayInAo},
            // AE, a run that saves Mudokons: off a lift at a stop its mover brings it to, the lift is there, for the walk back
            // onto it.
            {"GiveTheLiftHeLeavesAtItsStopInAe", &Domain::Builder::GiveTheLiftHeLeavesAtItsStopInAe},
            // AO, where a lift stays where it is ridden to: off it at a stop, it is there and at none of its shaft's other stops.
            {"GiveTheLiftHeLeavesAtItsStopAndTakeItFromItsOtherStopsInAo", &Domain::Builder::GiveTheLiftHeLeavesAtItsStopAndTakeItFromItsOtherStopsInAo},
            // Off the beast he rides: it is left standing there, and got on again by the way back onto it.
            {"GiveTheBeastLeftStandingAndTheWayBackOntoItWhenHeGetsOffIt", &Domain::Builder::GiveTheBeastLeftStandingAndTheWayBackOntoItWhenHeGetsOffIt},
            // AE, saving them all: onto another floor where a Paramite has too little of it behind it to back off from him:
            // unseen, or dearly as he is.
            {"KeepOffAFloorWhereAParamiteIsCorneredUnlessUnseenInAe", &Domain::Builder::KeepOffAFloorWhereAParamiteIsCorneredUnlessUnseenInAe},
            // AO, saving them: a bird portal out onto the floor of a pack that is up, which carries meat: the corner's own
            // condition is not asked of it.
            {"TakeTheCornerOfAPackOutOfTheNeedsOfABirdPortalInAo", &Domain::Builder::TakeTheCornerOfAPackOutOfTheNeedsOfABirdPortalInAo},
            // What the crossing costs, with everything above added, and its name.
            {"PriceAndNameTheCrossing", &Domain::Builder::PriceAndNameTheCrossing},
            // The crossing itself, unless a Slig faces the landing and never turns; AO: a bird portal onto a pack that is awake
            // is come out of with a piece of meat in hand.
            {"MakeTheCrossingUnlessASligThatNeverTurnsFacesTheLanding", &Domain::Builder::MakeTheCrossingUnlessASligThatNeverTurnsFacesTheLanding},
            // With the Paramite cornered: the way as it is, dearly; with the sleeper woken: the way with it dead.
            {"MakeTheWaysPastACorneredParamiteAndASleeper", &Domain::Builder::MakeTheWaysPastACorneredParamiteAndASleeper},
            // AO: onto the stretch of a pair of Sligs awake on one floor of one screen, dearly, with them alive.
            {"MakeTheWayThroughAPairOfSligsDearlyInAo", &Domain::Builder::MakeTheWayThroughAPairOfSligsDearlyInAo},
            // Past a moving bomb that waits where it is put, once its switch has set it going round its track: timed against it
            // as it goes (AO: also where that bomb is the edge's second condition).
            {"MakeTheWayPastAMovingBombTimedAgainstIt", &Domain::Builder::MakeTheWayPastAMovingBombTimedAgainstIt},
            // Seen, onto the Scrab's floor and straight off it: to a cell of that floor the Scrab can't get to, timed against the
            // Scrab.
            {"MakeTheWayOntoAScrabsFloorAndStraightOffTimedAgainstTheScrab", &Domain::Builder::MakeTheWayOntoAScrabsFloorAndStraightOffTimedAgainstTheScrab},
        };
        Crossing crossing{&ways, i};
        bool stop = false;
        for (const Part& part : kParts)
        {
            const std::optional<CrossingVerdict> verdict = (this->*part.mAsk)(crossing);
            if (verdict)
            {
                stop = *verdict == CrossingVerdict::eStopCrossing;
                break;
            }
        }
        if (stop)
        {
            break;
        }
    }
}

} // namespace Bot

