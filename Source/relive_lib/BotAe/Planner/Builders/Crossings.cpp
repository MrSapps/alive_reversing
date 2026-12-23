#include "../../Domain.hpp"
#include "../../Actions/TaskBase.hpp"
#include "../../BeatWay.hpp"
#include "../../FollowBelow.hpp"
#include "../../FartFlight.hpp"
#include "../../ZCrossing.hpp"
#include "../../ThrowArc.hpp"
#include "../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../DomainHelpers.hpp"
#include "Crossings/Ways.hpp"

namespace BotAe {

void Domain::Builder::Crossings()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const std::vector<std::pair<const Entity*, const BeamArea*>> alarms = AlarmSpawners(nav, world);
    const std::vector<AoScrabLift> scrabLifts = AoScrabLifts(nav, world);
    // The parts of this, in the order they run (what each is for: over each part):
    struct Part final
    {
        const char* mName;
        void (Domain::Builder::*mAsk)(Ways&);
    };
    static const Part kParts[] = {
        // A lever an angry Mudokon stands by turns over by itself: its switch is cycled by that Mudokon (mCycledBy).
        {"NoteTheLeversAnAngryWorkerKeepsTurningOver", &Domain::Builder::NoteTheLeversAnAngryWorkerKeepsTurningOver},
        // The floors a Slog that is after him is on with no bone to keep it there: not come down onto. AO: one awake by the map
        // whose screen is not loaded yet counts as well.
        {"NoteTheFloorsASlogThatIsAfterHimIsLooseOn", &Domain::Builder::NoteTheFloorsASlogThatIsAfterHimIsLooseOn},
        // Where a thing falls over and over onto such a floor, a bone thrown under it puts the Slog there for as long as it eats:
        // an action for each such thing.
        {"ThrowABoneUnderAThingThatFallsOntoASlogsFloor", &Domain::Builder::ThrowABoneUnderAThingThatFallsOntoASlogsFloor},
        // Electric walls that are off, across a floor a Slig of the map walks: on, they get it as it walks its beat. An action
        // that waits for it, or (the Brewery's path 5) pulses the lever that flashes the wall.
        {"WaitForAnElectricWallToGetASligOfItsFloor", &Domain::Builder::WaitForAnElectricWallToGetASligOfItsFloor},
        // One way for each pair of regions and each thing that shuts it: the cheapest, by what tells them apart (mCheapest).
        {"FindTheCheapestWayOfEachKindBetweenTwoRegions", &Domain::Builder::FindTheCheapestWayOfEachKindBetweenTwoRegions},
        // From region to region: one action (or more) for each of those ways.
        {"MakeAnActionOfEachWayBetweenTwoRegions", &Domain::Builder::MakeAnActionOfEachWayBetweenTwoRegions},
        // AO, saving them: a crossing that lands him by the doves of a Mudokons' bird portal from out of their reach is dear
        // (LandsByDoves).
        {"PriceTheCrossingsThatLandByTheDovesOfABirdPortalInAo", &Domain::Builder::PriceTheCrossingsThatLandByTheDovesOfABirdPortalInAo},
    };
    Ways ways{&alarms, &scrabLifts};
    for (const Part& part : kParts)
    {
        (this->*part.mAsk)(ways);
    }
}

} // namespace BotAe

