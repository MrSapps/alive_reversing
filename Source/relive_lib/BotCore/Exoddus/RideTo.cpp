#include "RideTo.hpp"
#include "TrackSurvey.hpp"
#include <algorithm>
#include <set>

namespace BotCore {

static const s32 kRideCap = 2000;   // search: a ride that has not come to its spot after this many turns fails the try (the longest measured: 700)
static const s32 kKeyFrames = 2;    // search: the frames the key of getting in or out is held (the game reads it in one)
static const std::size_t kWays = 3; // search: the ways by the rails that are tried, the fewest rides first

Facts RideTo::Needs() const
{
    Facts needs = mGates;
    needs.push_back(In(Who::Abe(), {PlaceKind::eMount, 0})); // (last: he goes to it when the gate is open)
    return needs;
}

Facts RideTo::Leaves(const View& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom(mPlace))
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

// The nearest cell of the place by the map's way on foot from a cell (false: none)
static bool WalkOn(const View& view, Place place, RideTo::Way& way)
{
    way.mTo = -1;
    for (const Cell cell : view.CellsOf(place))
    {
        const s32 frames = cell == way.mOut ? 0 : view.WalkFrames(way.mOut, cell);
        if (frames >= 0 && (way.mTo < 0 || frames < way.mFrames))
        {
            way.mTo = cell;
            way.mFrames = frames;
        }
    }
    return way.mTo >= 0;
}

std::vector<RideTo::Way> RideTo::Ways(const View& view, Place place)
{
    const Bot::NavGraph& map = view.Map();
    std::vector<Way> ways;
    std::vector<Way> open(1);
    std::set<std::pair<s32, s32>> seen = {{view.TheBeast().mX, view.TheBeast().mY}};
    for (std::size_t at = 0; at < open.size(); at++)
    {
        const Way from = open[at];
        const s32 x = from.mRides.empty() ? view.TheBeast().mX : from.mRides.back().mToX;
        const s32 y = from.mRides.empty() ? view.TheBeast().mY : from.mRides.back().mToY;
        for (const Bot::NavRide& ride : map.Rides())
        {
            if (ride.mFromX != x || ride.mFromY != y || !seen.insert({ride.mToX, ride.mToY}).second)
            {
                continue;
            }
            Way next = from;
            next.mRides.push_back(ride);
            open.push_back(next);
            next.mOut = map.NodeAt(ride.mToX, ride.mToY, false);
            if (next.mOut >= 0 && WalkOn(view, place, next))
            {
                ways.push_back(next);
            }
        }
    }
    std::stable_sort(ways.begin(), ways.end(), [](const Way& a, const Way& b) { return a.mRides.size() < b.mRides.size(); });
    ways.resize(std::min(ways.size(), kWays));
    return ways;
}

Lines RideTo::Do(const View& view) const
{
    Lines lines;
    for (const Way& way : Ways(view, mPlace))
    {
        for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eWalk})
        {
            Line line = {Step::Hold(Bot::Btn::eUp, kKeyFrames), Step::Until(RidesStill())};
            for (const Bot::NavRide& ride : way.mRides)
            {
                line.push_back(Step::HoldUntil(ride.mKeys, RidesStillAt(ride.mToX, ride.mToY), kRideCap));
            }
            line.push_back(Step::Hold(Bot::Btn::eAction, kKeyFrames));
            line.push_back(Step::Until(At(Who::Abe(), way.mOut)));
            const Line onFoot = way.mTo == way.mOut ? Line() : WayLine(view.Map(), view.WayEdges(way.mOut, way.mTo, gait == Bot::Gait::eRun), gait);
            line.insert(line.end(), onFoot.begin(), onFoot.end());
            lines.push_back(line);
        }
    }
    return lines;
}

void RideTo::Find(const View& view, Offers& offers)
{
    const Beast& beast = view.TheBeast();
    if (!beast.mOnRails || beast.mCell < 0)
    {
        return;
    }
    const Cell here = view.CellOf(Who::Abe());
    const Facts gates = TrackSurvey::FirstShutGate(view);
    const bool known = view.Map().RidesKnownFrom(beast.mX, beast.mY);
    for (const Place& place : view.Places())
    {
        const std::vector<Cell> cells = view.CellsOf(place);
        const bool onFoot = std::any_of(cells.begin(), cells.end(), [&](Cell cell) { return cell == here || (here >= 0 && view.WalkFrames(here, cell) >= 0); });
        // (before the game has been asked where the rails go, it is offered for each such place: he goes to it, and the game is asked there)
        if (place.mKind == PlaceKind::eMount || cells.empty() || onFoot)
        {
            continue;
        }
        const bool rides = known && !Ways(view, place).empty();
        if (rides || !known || !gates.empty())
        {
            offers.Add<RideTo>(place, rides ? Facts() : gates);
        }
    }
}

} // namespace BotCore
