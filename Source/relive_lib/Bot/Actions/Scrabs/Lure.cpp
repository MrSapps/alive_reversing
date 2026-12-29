#include "Lure.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>

namespace BotCore {

static const s32 kTimesAWalk = 4;       // search: dearer than any way round it
static const s32 kTimesAMeal = 12;      // search: for one that eats: dearer than any plan with a meal for it (that keeps it busy while he does what he came for)
static const std::size_t kRestsTried = 8; // search: the nearest floors to run back to (a portal that stands open brings some near that are far)
static const std::size_t kRestsFromOneThatEats = 2; // search: the same for a Paramite: each is asked with every way of fetching it

// The cells of his way to it, as far as the first of its floor on its screen: from another floor it may never see him (none: he has no way there)
std::vector<Cell> Lure::WayIn(const WorldView& view, const Hunter& hunter, Bot::Gait gait)
{
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0 || hunter.mCell < 0)
    {
        return {};
    }
    const auto meets = [&](Cell cell) { return view.ScreenOfCell(cell) == view.ScreenOfCell(hunter.mCell) && view.FloorOf(cell) == view.FloorOf(hunter.mCell); };
    std::vector<Cell> way = {here};
    const std::vector<s32> edges = meets(here) ? std::vector<s32>() : view.WayEdges(here, hunter.mCell, gait == Bot::Gait::eRun);
    for (std::size_t i = 0; i < edges.size() && !meets(way.back()); i++)
    {
        way.push_back(view.Map().Edges()[static_cast<std::size_t>(edges[i])].mTo);
    }
    return meets(way.back()) ? way : std::vector<Cell>();
}

Line Lure::UntilItHunts(const WorldView& view, const Hunter& hunter, const std::vector<Cell>& way, Bot::Gait gait)
{
    const Cell last = way[way.size() - 2];
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const bool left = nodes[static_cast<std::size_t>(way.back())].mX < nodes[static_cast<std::size_t>(last)].mX;
    const bool byRun = gait == Bot::Gait::eRun;
    Line line = WayLine(view.Map(), view.WayEdges(way[0], last, byRun), gait);
    line.push_back(Step::HoldUntil((byRun ? Bot::Btn::eRun : 0) | (left ? Bot::Btn::eLeft : Bot::Btn::eRight), Hunts(hunter.mId)));
    return line;
}

// Back at a run, or as he came where he rolls: the shots of a Slig go over him
static Bot::Gait BackBy(Bot::Gait in)
{
    return in == Bot::Gait::eRoll ? in : Bot::Gait::eRun;
}

// In until it is after him (how far that is it decides), and back
Line Lure::InAndBack(const WorldView& view, const std::vector<Cell>& way, Bot::Gait gait) const
{
    // (a Slig sees him as he comes on to its screen and shoots soon after: to the first cell of it and back at once, and the wait at the end says whether it came)
    Line line = mSlig ? WayLine(view.Map(), view.WayEdges(way[0], way.back(), gait == Bot::Gait::eRun), gait) : UntilItHunts(view, mHunter, way, gait);
    const Line back = WayLine(view.Map(), view.WayEdges(way.back(), mRest, true), BackBy(gait));
    line.insert(line.end(), back.begin(), back.end());
    return line;
}

// Down on to its floor from another one: it sees him there, and he runs on without a stop
Line Lure::DownAndOn(const WorldView& view, Cell down, Bot::Gait gait) const
{
    std::vector<s32> edges = view.WayEdges(view.CellOf(Who::Abe()), down, gait == Bot::Gait::eRun);
    const std::vector<s32> on = view.WayEdges(down, mRest, true);
    edges.insert(edges.end(), on.begin(), on.end());
    return WayLine(view.Map(), edges, gait);
}

// To its screen and as far as the foot of the last climb, ride or jump of the way to the rest. There he stands until it is after him, and goes on: one on a floor
// above sees him, comes down, and he is up by then (empty: that foot is on another screen, or on its own floor)
Line Lure::AwaitedAtTheFoot(const WorldView& view, Bot::Gait gait) const
{
    std::vector<s32> way = view.WayEdges(view.CellOf(Who::Abe()), mRest, gait == Bot::Gait::eRun);
    const std::vector<Bot::NavEdge>& edges = view.Map().Edges();
    const auto last = std::find_if(way.rbegin(), way.rend(), [&edges](s32 edge) { return edges[static_cast<std::size_t>(edge)].mKind != Bot::EdgeKind::eWalk; });
    const Cell foot = last == way.rend() ? -1 : edges[static_cast<std::size_t>(*last)].mFrom;
    if (foot < 0 || mHunter.mCell < 0 || view.ScreenOfCell(foot) != view.ScreenOfCell(mHunter.mCell) || view.FloorOf(foot) == view.FloorOf(mHunter.mCell))
    {
        return {};
    }
    const std::vector<s32> on(last.base() - 1, way.end());
    way.erase(last.base() - 1, way.end());
    Line line = WayLine(view.Map(), way, gait);
    line.push_back(Step::Until(Hunts(mHunter.mId)));
    const Line up = WayLine(view.Map(), on, Bot::Gait::eRun);
    line.insert(line.end(), up.begin(), up.end());
    return line;
}

static const s32 kCallAtMost = 60;       // search: one that hears a chant is after him in about ten turns
static const std::size_t kWellsTried = 2; // search: the nearest wells of its floor
static const std::size_t kCellsIn = 2;    // search: how far inside its screen he calls from

// The edges through a well that he can take now from a cell of its level with a way from where he meets it, the nearest first
std::vector<s32> Lure::WellsBack(const WorldView& view, const Hunter& hunter, Cell in)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    std::vector<std::pair<s32, s32>> found; // the frames there, the edge
    for (std::size_t i = 0; i < view.Map().Edges().size(); i++)
    {
        const Bot::NavEdge& edge = view.Map().Edges()[i];
        const Bot::NavNode& from = nodes[static_cast<std::size_t>(edge.mFrom)];
        const bool itsLevel = from.mHalf == nodes[static_cast<std::size_t>(hunter.mCell)].mHalf && std::abs(from.mY - nodes[static_cast<std::size_t>(hunter.mCell)].mY) < Bot::NavGraph::GridStep(from.mHalf);
        const s32 frames = edge.mKind == Bot::EdgeKind::eWell && itsLevel && !from.mRide && !view.GoesElsewhereNow(edge) ? view.WalkFrames(in, edge.mFrom) : -1;
        if (frames >= 0 && !WorldView::GoesThroughAThing(frames))
        {
            found.push_back({frames, static_cast<s32>(i)});
        }
    }
    std::sort(found.begin(), found.end());
    std::vector<s32> wells;
    for (std::size_t i = 0; i < std::min(found.size(), kWellsTried); i++)
    {
        wells.push_back(found[i].second);
    }
    return wells;
}

Line Lure::CalledThroughAWell(const WorldView& view) const
{
    const std::vector<Cell> in = WayIn(view, mHunter, Bot::Gait::eRun);
    if (in.empty())
    {
        return {};
    }
    // (not from the first cell of its screen: at the seam the game may have him on the screen before, where it does not hear him)
    Cell call = in.back();
    const std::vector<s32> on = in.size() > 1 ? view.WayEdges(call, mHunter.mCell, true) : std::vector<s32>();
    for (std::size_t i = 0; i < std::min(on.size(), kCellsIn) && view.Map().Edges()[static_cast<std::size_t>(on[i])].mKind == Bot::EdgeKind::eWalk; i++)
    {
        call = view.Map().Edges()[static_cast<std::size_t>(on[i])].mTo;
    }
    Line line = WayLine(view.Map(), view.WayEdges(in[0], call, true), Bot::Gait::eRun);
    line.push_back(Step::HoldUntil(Bot::Btn::eChant, Hunts(mHunter.mId), kCallAtMost));
    std::vector<s32> back = view.WayEdges(call, view.Map().Edges()[static_cast<std::size_t>(mThrough)].mFrom, true);
    back.push_back(mThrough);
    const Line out = WayLine(view.Map(), back, Bot::Gait::eRun);
    line.insert(line.end(), out.begin(), out.end()); // (it runs on past the well and about: he does not wait there for it to stop, what comes next is asked from where he is put down)
    return line;
}

static const Bot::Gait kGaitsIn[] = {Bot::Gait::eRun, Bot::Gait::eWalk}; // (from a walk he turns at once, a run slides on)

// It is after him already, where it stands: far from him it does nothing at all, not even lose him. So he waits for that on the rest, or goes first as far as one of the
// screens on the way to it, until it comes, and back. How far is enough the game says
Lines Lure::Fetched(const WorldView& view) const
{
    Lines lines;
    for (const Bot::Gait gait : kGaitsIn)
    {
        const std::vector<Cell> in = WayIn(view, mHunter, gait);
        for (std::size_t i = 0; i < in.size(); i++)
        {
            if (i == 0 || view.ScreenOfCell(in[i]) != view.ScreenOfCell(in[i - 1]))
            {
                Line line = WayLine(view.Map(), view.WayEdges(in[0], in[i], gait == Bot::Gait::eRun), gait);
                const Line back = WayLine(view.Map(), view.WayEdges(in[i], mRest, true), Bot::Gait::eRun);
                line.insert(line.end(), back.begin(), back.end());
                line.push_back(Step::Until(Over()));
                lines.push_back(line);
            }
        }
    }
    return lines;
}

Lines Lure::InputToPerform(const WorldView& view) const
{
    if (mThrough >= 0)
    {
        const Line called = CalledThroughAWell(view);
        return called.empty() ? Lines() : Lines{called};
    }
    if (mHunter.mEatsMeat)
    {
        return Fetched(view);
    }
    Lines lines;
    std::vector<Bot::Gait> gaits(std::begin(kGaitsIn), std::end(kGaitsIn));
    gaits.insert(gaits.end(), mSlig ? 1 : 0, Bot::Gait::eRoll);
    for (const Bot::Gait gait : gaits)
    {
        const std::vector<Cell> in = WayIn(view, mHunter, gait);
        if (!in.empty())
        {
            const bool walksIn = in.size() > 1 && view.FloorOf(in[in.size() - 2]) == view.FloorOf(in.back());
            Line line = walksIn ? InAndBack(view, in, gait) : DownAndOn(view, in.back(), gait);
            line.push_back(Step::Until(Over()));
            lines.push_back(line);
        }
        const Line awaited = mSlig ? Line() : AwaitedAtTheFoot(view, gait);
        if (!awaited.empty())
        {
            lines.push_back(awaited);
            lines.back().push_back(Step::Until(Over()));
        }
    }
    // (it is after him already, under the ledge he stands on: to the rest and nowhere else first, it comes along by itself)
    Line straight = mSlig || !view.IsTrue(Hunts(mHunter.mId)) ? Line() : WayLine(view.Map(), view.WayEdges(view.CellOf(Who::Abe()), mRest, true), Bot::Gait::eRun);
    if (!straight.empty())
    {
        straight.push_back(Step::Until(Over()));
        lines.push_back(straight);
    }
    // (one that stands under him and does not lose him while it sees him there has come away from where it was all the same, if he can stay)
    for (std::size_t i = 0, ways = mSlig ? 0 : lines.size(); i < ways; i++)
    {
        lines.push_back(lines[i]);
        lines.back().pop_back();
    }
    // (a Slig that did not come as far as his screen may be off its own all the same: the plan goes on from where he and it are then)
    const std::size_t most = mSlig ? lines.size() : 0;
    for (std::size_t i = 0; i < most; i++)
    {
        lines.push_back(Line(lines[i].begin(), lines[i].end() - 1));
    }
    return lines;
}

s32 Lure::Cost(const Bot::NavGraph&) const
{
    return (mHunter.mEatsMeat ? kTimesAMeal : kTimesAWalk) * kRoughCost + mPlace;
}

// It is after him and he stands on a ledge over it: it comes along under him to either end of that ledge, and from the end it is not under he has the start of it
static std::vector<Cell> EndsOfHisLedge(const WorldView& view, const Hunter& hunter)
{
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0 || !view.IsTrue(Hunts(hunter.mId)) || view.FloorOf(here) == view.FloorOf(hunter.mCell))
    {
        return {};
    }
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        if (!nodes[i].mRide && view.FloorOf(static_cast<Cell>(i)) == view.FloorOf(here))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    const auto ends = std::minmax_element(cells.begin(), cells.end(), [&nodes](Cell a, Cell b) { return nodes[static_cast<std::size_t>(a)].mX < nodes[static_cast<std::size_t>(b)].mX; });
    std::vector<Cell> found = {*ends.first, *ends.second};
    found.erase(std::remove(found.begin(), found.end(), here), found.end());
    return found;
}

void Lure::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Hunter& hunter : view.Hunters())
    {
        // (one that sleeps is left asleep; Throw feeds the one that eats, but not one that is after him and far off: it looks for no meat then, it only stands so)
        const bool farOff = view.IsTrue(Hunts(hunter.mId)) && view.ScreenOfCell(hunter.mCell) != view.ScreenOfCell(view.CellOf(Who::Abe()));
        if (hunter.mAsleep || (hunter.mEatsMeat && !farOff))
        {
            continue;
        }
        const std::vector<Cell> in = WayIn(view, hunter, Bot::Gait::eRun);
        s32 place = 0;
        for (const s32 well : in.empty() || hunter.mEatsMeat ? std::vector<s32>() : WellsBack(view, hunter, in.back()))
        {
            offers.Add<Lure>(hunter, view.Map().Edges()[static_cast<std::size_t>(well)].mTo, place++, well);
        }
        for (const Cell rest : in.empty() ? std::vector<Cell>() : view.Rests(hunter.mCell, in.back(), false, hunter.mEatsMeat ? kRestsFromOneThatEats : kRestsTried))
        {
            offers.Add<Lure>(hunter, rest, place++);
        }
        for (const Cell end : in.empty() || hunter.mEatsMeat ? std::vector<Cell>() : EndsOfHisLedge(view, hunter))
        {
            offers.Add<Lure>(hunter, end, place++);
        }
    }
    for (const Sligger& slig : view.Sligs())
    {
        const Hunter as{slig.mId, slig.mGuid, slig.mFloorCell, false};
        const std::vector<Cell> in = slig.mChases && slig.mAlive && slig.mAwake && !slig.mHeld ? WayIn(view, as, Bot::Gait::eRun) : std::vector<Cell>();
        s32 place = 0;
        for (const Cell rest : in.empty() ? std::vector<Cell>() : view.Rests(as.mCell, in.back(), true, kRestsTried))
        {
            offers.Add<Lure>(slig, rest, place++);
        }
    }
}

} // namespace BotCore
