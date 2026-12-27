#include "Go.hpp"
#include "OpenPortal.hpp"
#include "../Hang.hpp"
#include "../Line.hpp"
#include "../PortalWay.hpp"
#include <algorithm>
#include <tuple>

namespace BotCore {

static const Bot::Gait kGaits[] = {Bot::Gait::eRun, Bot::Gait::eWalk, Bot::Gait::eSneak, Bot::Gait::eRoll};

static const std::size_t kCellsOfAGo = 4; // search: a place's first cells are tried; the next ones come in as these are barred

// A Slig has a walk and a run: the first two of the gaits
static const std::size_t kSligGaits = 2;

std::size_t Go::GaitsPerWay() const
{
    return mWho.mKind == Who::Kind::eSlig ? kSligGaits : sizeof(kGaits) / sizeof(kGaits[0]);
}

// Where he is no more once he is in this place
Facts Go::Leaves(const View& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom(mPlace))
    {
        left.push_back(In(mWho, place));
    }
    return left;
}

// Why the map's way there is no line: the kinds of edge on it that no line holds, or that the map has no way at all (a mine cuts the floor)
static std::string WhatALineLacks(const View& view, Cell from, const std::vector<Cell>& cells)
{
    const Bot::NavGraph& map = view.Map();
    std::vector<s32> edges;
    const bool any = map.FindPath(from, [&cells](s32 node) { return std::find(cells.begin(), cells.end(), node) != cells.end(); }, nullptr, edges);
    if (!any)
    {
        return "the map has no way there by any kind of edge";
    }
    std::string out = "the map's way needs:";
    for (const s32 at : edges)
    {
        const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(at)];
        // (or the beast, where it does not come to him)
        if (!EdgeInLines(edge) || (edge.mKind == Bot::EdgeKind::eMount && !view.TheBeast().ComesTo(map, edge.mFrom)))
        {
            const Bot::NavNode& node = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
            out += std::string(" ") + Bot::EdgeKindName(edge.mKind) + " at " + std::to_string(node.mX) + "," + std::to_string(node.mY);
        }
        else if (edge.mKind == Bot::EdgeKind::ePortal && !PortalWay::Taken(map, edge))
        {
            const Bot::NavNode& node = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
            out += " a portal at " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " with no cell to hop from (a mine lies there, or the doves mind him)";
        }
    }
    return out;
}

std::string Go::WhyNoLine(const View& view) const
{
    const std::vector<Cell> cells = view.CellsOf(mPlace);
    const Cell from = view.CellOf(mWho);
    std::string out = std::to_string(cells.size()) + " cells in the place, none with a way from here; cells:";
    for (std::size_t i = 0; i < cells.size() && i < 6; i++) // search: the first few are enough to see where they are
    {
        const Bot::NavNode& n = view.Map().Nodes()[static_cast<std::size_t>(cells[i])];
        out += " " + std::to_string(cells[i]) + "@" + std::to_string(n.mX) + "," + std::to_string(n.mY);
    }
    if (from < 0)
    {
        return out + "; he is in no cell of the map";
    }
    const Bot::NavNode& here = view.Map().Nodes()[static_cast<std::size_t>(from)];
    const std::string beast = view.TheBeast().mCell < 0 ? "" : "; the beast stands in cell " + std::to_string(view.TheBeast().mCell);
    return out + "; he is at " + std::to_string(here.mX) + "," + std::to_string(here.mY) + (here.mRide ? " riding" : "") + beast + "; " + WhatALineLacks(view, from, cells);
}

// A word reaches the whole screen: he says it from another floor than the Mudokon's only when no cell of its own has a way
static void KeepToItsFloor(const View& view, u32 mudId, std::vector<std::pair<s32, Cell>>& ways)
{
    const auto mud = std::find_if(view.Mudokons().begin(), view.Mudokons().end(), [mudId](const Mudokon& m) { return m.mId == mudId; });
    if (mud == view.Mudokons().end() || mud->mCell < 0)
    {
        return;
    }
    const auto& nodes = view.Map().Nodes();
    const auto off = [&](const std::pair<s32, Cell>& way) { return nodes[static_cast<std::size_t>(way.second)].mLine != nodes[static_cast<std::size_t>(mud->mCell)].mLine; };
    if (!std::all_of(ways.begin(), ways.end(), off))
    {
        ways.erase(std::remove_if(ways.begin(), ways.end(), off), ways.end());
    }
}

// To throw at a thing: from another floor than its own, where the blast is, before that one, and from its own screen before the ones beside it; a floor behind
// a mine after every one that is free. For what eats its own screen is not first: meat draws it to where it lies, and the nearest cell by the way is the
// farthest from it
static void OrderToThrow(const View& view, u32 targetId, std::vector<std::pair<s32, Cell>>& ways)
{
    const auto target = std::find_if(view.Targets().begin(), view.Targets().end(), [targetId](const Target& t) { return t.mId == targetId; });
    if (target == view.Targets().end())
    {
        return;
    }
    const Bot::NavGraph& map = view.Map();
    const Cell its = map.NodeAt(target->mX, target->mY, target->mHalf);
    const auto key = [&map, target, its](const std::pair<s32, Cell>& way) {
        const Bot::NavNode& node = map.Nodes()[static_cast<std::size_t>(way.second)];
        const bool itsFloor = its >= 0 && node.mLine == map.Nodes()[static_cast<std::size_t>(its)].mLine;
        return std::make_tuple(View::GoesThroughAThing(way.first), itsFloor, !target->mEats && map.CameraOf(node.mX, node.mY) != map.CameraOf(target->mX, target->mY));
    };
    std::stable_sort(ways.begin(), ways.end(), [&key](const std::pair<s32, Cell>& a, const std::pair<s32, Cell>& b) { return key(a) < key(b); });
}

// Out of a path on the beast where there is a way for it, however much shorter it is on foot: what comes after may be only for the beast, and from there it can not be fetched
static void TakeTheBeastAlong(const View& view, std::vector<std::pair<s32, Cell>>& ways)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    std::stable_partition(ways.begin(), ways.end(), [&nodes](const std::pair<s32, Cell>& way) { return nodes[static_cast<std::size_t>(way.second)].mRide && !View::GoesThroughAThing(way.first); });
}

// What each kind of place has its cells in another order for than the nearest first
void Go::OrderByTheKind(const View& view, std::vector<std::pair<s32, Cell>>& ways) const
{
    if (mPlace.mKind == PlaceKind::eExit)
    {
        TakeTheBeastAlong(view, ways);
    }
    if (mPlace.mKind == PlaceKind::eThrowFrom)
    {
        OrderToThrow(view, mPlace.mId, ways);
    }
    if (mPlace.mKind == PlaceKind::eHello)
    {
        KeepToItsFloor(view, mPlace.mId, ways);
    }
}

std::vector<std::pair<s32, Cell>> Go::WaysFrom(const View& view) const
{
    const Cell from = view.CellOf(mWho);
    std::vector<std::pair<s32, Cell>> ways;
    for (const Cell cell : view.CellsOf(mPlace))
    {
        const bool slig = mWho.mKind == Who::Kind::eSlig;
        const s32 frames = cell == from ? 0 : slig && view.SligsWay(from, cell).empty() ? -1 : view.WalkFrames(from, cell);
        if (frames >= 0 && !(View::GoesThroughAThing(frames) && OpenPortal::HasToBeFirst(view, view.WayEdges(from, cell))))
        {
            ways.push_back({frames, cell});
        }
    }
    // (a hello place's cells come nearest the Mudokon first: it is the one nearest Abe that answers, so that order stays; a stop's cells
    // have theirs too (Runner::StopOnTheWay); the others the nearest by the way first)
    if (mPlace.mKind != PlaceKind::eHello && mPlace.mKind != PlaceKind::eNearer)
    {
        std::stable_sort(ways.begin(), ways.end());
    }
    OrderByTheKind(view, ways);
    if (mPlace.mKind == PlaceKind::eOffScreen)
    {
        ways.resize(std::min<std::size_t>(ways.size(), 1)); // the nearest by the way: the other side is another place
        return ways;
    }
    // After a cell of the place that was no use (barred), the cells on ANOTHER floor come first, then the rest by frames: neighbours on the floor of a
    // barred cell mostly share its fate, and if they do not they come later (order only, none is left out)
    const std::vector<Cell> barred = view.BarredIn(mPlace);
    if (!barred.empty())
    {
        const Bot::NavNode& last = view.Map().Nodes()[static_cast<std::size_t>(barred.back())];
        std::stable_partition(ways.begin(), ways.end(), [&](const std::pair<s32, Cell>& way) {
            const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(way.second)];
            return node.mLine != last.mLine || node.mHalf != last.mHalf;
        });
    }
    // The first cells of the place's order, and the nearest cell of each other floor too (a cell of another floor is another chance, not one more of the same)
    // (a stop's ledges are tried besides those, not in their stead)
    const auto hasLedge = [&](const std::pair<s32, Cell>& way) { return way.second != from && !Hang::WayTo(view, from, way.second, true).empty(); };
    const std::size_t first = std::min(ways.size(), kCellsOfAGo + (mPlace.mKind == PlaceKind::eNearer ? static_cast<std::size_t>(std::count_if(ways.begin(), ways.end(), hasLedge)) : 0));
    std::vector<std::pair<s32, Cell>> chosen(ways.begin(), ways.begin() + static_cast<std::ptrdiff_t>(first));
    for (std::size_t i = first; i < ways.size(); i++)
    {
        const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(ways[i].second)];
        const bool seen = std::any_of(chosen.begin(), chosen.end(), [&](const std::pair<s32, Cell>& way) {
            const Bot::NavNode& other = view.Map().Nodes()[static_cast<std::size_t>(way.second)];
            return other.mLine == node.mLine && other.mHalf == node.mHalf;
        });
        if (!seen)
        {
            chosen.push_back(ways[i]);
        }
    }
    Beast::AgainOnFoot(view, from, chosen);
    return chosen;
}

Cell Go::EndCell(const View& view, std::size_t variant) const
{
    const std::vector<std::pair<s32, Cell>> ways = WaysFrom(view);
    const std::size_t way = variant / GaitsPerWay();
    return way < ways.size() ? ways[way].second : -1;
}

static const s32 kStepsToGetOff = 12; // search: turns of the map's way the beast may walk before he gets off it

// On foot from where he rides, by the nearest cell he can get off in: where he came in to the path there may be none (empty: there is none near)
static std::vector<s32> OffAndOnFoot(const View& view, Cell from, Cell to)
{
    const std::vector<Bot::NavEdge>& edges = view.Map().Edges();
    std::vector<s32> best;
    s32 nearest = kStepsToGetOff + 1;
    for (std::size_t i = 0; view.Map().Nodes()[static_cast<std::size_t>(from)].mRide && i < edges.size(); i++)
    {
        const s32 frames = edges[i].mKind == Bot::EdgeKind::eDismount ? view.WalkFrames(from, edges[i].mFrom) : -1;
        const std::vector<s32> onFoot = frames >= 0 && frames < nearest ? view.WayEdges(edges[i].mTo, to, false, true) : std::vector<s32>();
        if (!onFoot.empty())
        {
            nearest = frames;
            best = view.WayEdges(from, edges[i].mFrom);
            best.push_back(static_cast<s32>(i));
            best.insert(best.end(), onFoot.begin(), onFoot.end());
        }
    }
    return best;
}

// A sneak and a roll are his own: by those the way is on foot where there is one (off the beast first, unless he stays on it), and the ridden way else
static std::vector<s32> WayBy(const View& view, Cell from, Cell to, Bot::Gait gait, bool staysOn)
{
    const bool own = !staysOn && (gait == Bot::Gait::eSneak || gait == Bot::Gait::eRoll);
    std::vector<s32> onFoot = own ? view.WayEdges(from, to, false, true) : std::vector<s32>();
    onFoot = own && onFoot.empty() ? OffAndOnFoot(view, from, to) : onFoot;
    return onFoot.empty() ? view.WayEdges(from, to, gait == Bot::Gait::eRun) : onFoot;
}

Lines Go::Do(const View& view) const
{
    const Cell from = view.CellOf(mWho);
    const std::vector<std::pair<s32, Cell>> ways = WaysFrom(view);
    // Each cell the four ways, a run first (the fewest frames), then a walk, a sneak, a roll: a sneak may pass where a run is heard
    Lines lines;
    for (std::size_t w = 0; w < ways.size(); w++)
    {
        const auto& way = ways[w];
        const bool staysOn = std::find(ways.begin() + static_cast<std::ptrdiff_t>(w) + 1, ways.end(), way) != ways.end(); // (it comes once more, on foot)
        for (std::size_t g = 0; g < GaitsPerWay(); g++)
        {
            const bool run = kGaits[g] == Bot::Gait::eRun;
            // (a stop that has a ledge to hang from: he waits hanging from it)
            const std::vector<s32> toLedge = WaitsThere() && mWho.mKind == Who::Kind::eAbe && way.second != from ? Hang::WayTo(view, from, way.second, run) : std::vector<s32>();
            lines.push_back(WayLine(view.Map(), mWho.mKind == Who::Kind::eSlig ? view.SligsWay(from, way.second) : toLedge.empty() ? WayBy(view, from, way.second, kGaits[g], staysOn) : toLedge, kGaits[g], [&view](u32 portal) { return view.IsTrue(PortalOpen(portal)); }));
            if (!toLedge.empty() && !lines.back().empty() && lines.back().back().mKind == Step::Kind::eEdge)
            {
                lines.back().back().mHangs = true;
            }
        }
    }
    return lines;
}

std::string Go::Text() const
{
    // (his own way and that of the Slig he holds are two actions: what one can not do the other may)
    return std::string(mWho.mKind == Who::Kind::eSlig ? "Slig goes to place " : "Go to place ") + std::to_string(static_cast<s32>(mPlace.mKind)) + "#" + std::to_string(mPlace.mId) + (mPortal != 0 ? " by portal#" + std::to_string(mPortal) + " opened first" : "");
}

void Go::Find(const View& view, Offers& offers)
{
    Offers portals;
    OpenPortal::Find(view, portals);
    const bool anyPortal = !portals.All().empty(); // (else no way needs one)
    const Cell here = view.CellOf(Who::Abe());
    const std::vector<s32> frames = anyPortal && here >= 0 ? view.FramesFrom(here) : std::vector<s32>();
    for (const Place& place : view.Places())
    {
        offers.Add<Go>(Who::Abe(), place, 0, view.GoesByAKennel(place));
        // (the first of its cells that he has a way to: a word reaches a Mudokon on a ledge from below, and its own ledge comes first in the list)
        const std::vector<Cell> cells = frames.empty() ? std::vector<Cell>() : view.CellsOf(place);
        const auto to = std::find_if(cells.begin(), cells.end(), [&frames](Cell cell) { return frames[static_cast<std::size_t>(cell)] >= 0; });
        const u32 portal = to == cells.end() ? 0 : OpenPortal::OnTheWay(view, view.WayEdges(here, *to));
        if (portal != 0)
        {
            offers.Add<Go>(Who::Abe(), place, portal);
        }
        // the Slig he holds goes where it can do something: to a lever's stand, to a cell to shoot from, or to a stop on its way there
        if (place.mKind == PlaceKind::eLeverStand || place.mKind == PlaceKind::eShootFrom || place.mKind == PlaceKind::eNearer)
        {
            for (const Sligger& slig : view.Sligs())
            {
                if (slig.mDrivable && view.WalksTo(slig, place))
                {
                    offers.Add<Go>(Who::Slig(slig.mId), place);
                }
            }
        }
    }
}

} // namespace BotCore
