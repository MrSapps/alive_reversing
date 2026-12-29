#include "WorldView.hpp"
#include <iterator>
#include <functional>
#include <algorithm>

// The one place where the game is asked whether a fact is at the value wanted, for the waits and the keeps of a line and for the goals.
// May know: which facts are so or not, which have several values, and which nothing reads. About 80 lines.
namespace BotCore {

// How a fact is read from the game as it is: as one that is so or not (its value 0 says it is not), as one of several values, or not at all
Reading ReadingOf(const Fact& fact)
{
    Who who;
    Place place;
    switch (KindOf(fact))
    {
        case FactKind::eHolds:
        case FactKind::eAnswered:
        case FactKind::eBirdsAt:
        case FactKind::eFollowing:
        case FactKind::eRescued:
        case FactKind::eDead:
        case FactKind::eCalm:
        case FactKind::eDucks:
        case FactKind::ePortalOpen:
        case FactKind::eThrown:
        case FactKind::eRidesWith:
        case FactKind::eThrough:
        case FactKind::eWaitsForAWord:
            return Reading::eYesOrNo;
        case FactKind::eChantOver: // (what he flies is known by its number)
            return fact.mKey == FliesNothing().mKey || fact.mKey == RunsAtHim(false, 0).mKey ? Reading::eByValue : Reading::eYesOrNo;
        case FactKind::eIn: // (of the places only a creature's screen is read here: the others are cells, Runner::LiveOf)
            return AsIn(fact, who, place) && place.mKind == PlaceKind::eSligScreen ? Reading::eYesOrNo : Reading::eNot;
        case FactKind::eAt:
        case FactKind::eSwitch:
        case FactKind::eStandsOn:
        case FactKind::eWaitsAt:
        case FactKind::eOnFloorOf:
        case FactKind::eComesUpOn:
        case FactKind::eHangsBy:
        case FactKind::eHunts:
        case FactKind::eTalk:
        case FactKind::eBeast:
            return Reading::eByValue;
        case FactKind::eStandsBy: // (by which portal, by which lever: that it is by none is not read)
        case FactKind::eComesBy:
        case FactKind::eWaitsBy:
            return fact.mValue != 0 ? Reading::eByValue : Reading::eNot;
        case FactKind::eChanged:
        case FactKind::eLeft:
        case FactKind::eFirst:
        case FactKind::eCount:
            break;
    }
    return Reading::eNot;
}

// Whether the game has the fact at the value asked for. The one place that knows of a "not": the reads below say whether it is so
bool WorldView::Live(const Bot::World& world, const Bot::AbeState& abe, const Bot::NavGraph& map, const Fact& fact)
{
    if (GlukkonsHere::IsAbout(world, fact))
    {
        return GlukkonsHere::Live(world, map, fact);
    }
    const bool no = fact.mValue == 0 && ReadingOf(fact) == Reading::eYesOrNo;
    return no ? !ReadLive(world, abe, map, {fact.mKey, 1}) : ReadLive(world, abe, map, fact);
}

// The fact is so, or one of the others is no longer
std::function<bool()> SoOrNoLonger(const Fact& so, const Facts& others, const std::function<std::function<bool()>(const Fact&)>& live)
{
    std::vector<std::function<bool()>> still;
    std::transform(others.begin(), others.end(), std::back_inserter(still), live);
    return [is = live(so), still]() { return is() || std::any_of(still.begin(), still.end(), [](const std::function<bool()>& other) { return !other(); }); };
}

} // namespace BotCore
