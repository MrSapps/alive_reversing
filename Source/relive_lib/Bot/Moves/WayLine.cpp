#include "Line.hpp"
#include "Hang.hpp"
#include "IntoWell.hpp"
#include "OutOfARoll.hpp"
#include "../World/GameSide.hpp"
#include <algorithm>

// The map's way as the steps of a line, by one gait.
namespace BotCore {

static const std::size_t kCellsOfARoll = 3; // search: shorter walks are not rolled
static const std::size_t kCellsOfARunUp = 40; // search: the jump's own run-up gives up after 200 turns
static const s32 kDash = 6;                  // search: turns a direction and the run key are held for a dash

// He runs from his first step (a MoveTo so short is only walked). True when there is a gap right behind it that the dash carries him over too: then the line goes
// on from its far side
static bool Dash(Line& line, const Bot::NavGraph& map, const Bot::NavEdge& walk, s32 next)
{
    line.push_back(Step::Face(walk.mLeft));
    line.push_back(Step::Hold(Bot::Btn::eRun | (walk.mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight), kDash));
    const Bot::NavEdge* gap = next >= 0 ? &map.Edges()[static_cast<std::size_t>(next)] : nullptr;
    if (!gap || gap->mLeft != walk.mLeft || (gap->mKind != Bot::EdgeKind::eHop && gap->mKind != Bot::EdgeKind::eRunJump))
    {
        return false;
    }
    line.insert(line.end(), {Step::HoldUntil(Bot::Btn::eUp, ComesUpOn(gap->mTo)), Step::Until(OnFloorOf(gap->mTo)), Step::MoveTo(gap->mTo, Bot::Gait::eRun)});
    return true;
}

// A drop off a floor's end or a running jump (neither one that ends with his hands on a ledge: there up is wanted, not the run) with more floor to run on beyond it, the same way
static bool RunsOn(const Bot::NavGraph& map, const std::vector<s32>& edges, std::size_t i)
{
    const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(edges[i])];
    const Bot::NavEdge* next = i + 1 < edges.size() ? &map.Edges()[static_cast<std::size_t>(edges[i + 1])] : nullptr;
    // (the beast goes off a floor at a walk: the map's fall is worked out for that, and by a run it comes down far beyond, NavGraphHelpers' kRideWalk)
    const bool ridden = map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mRide;
    const bool out = (edge.mKind == Bot::EdgeKind::eFall && !ridden && !edge.mHung && !edge.mCrouched && !edge.mOnlyWalked) || (edge.mKind == Bot::EdgeKind::eRunJump && edge.mFeature < 0);
    return out && next && next->mLeft == edge.mLeft && (next->mKind == Bot::EdgeKind::eWalk || next->mKind == Bot::EdgeKind::eRunJump || next->mKind == Bot::EdgeKind::eFall);
}

static bool IsNext(const Bot::NavGraph& map, const std::vector<s32>& edges, std::size_t i, Bot::EdgeKind kind, bool left)
{
    return i < edges.size() && map.Edges()[static_cast<std::size_t>(edges[i])].mKind == kind && map.Edges()[static_cast<std::size_t>(edges[i])].mLeft == left;
}

// What a run goes into without a stop before it: whoever is behind him has him at a stop
static bool RunsInto(const Bot::NavGraph& map, const std::vector<s32>& edges, std::size_t i, bool left)
{
    return IsNext(map, edges, i, Bot::EdgeKind::eRunJump, left) || (IsNext(map, edges, i, Bot::EdgeKind::eFall, left) && RunsOn(map, edges, i)) || IntoWell::FromARun(map, edges, i);
}

static bool IntoAnOpenPortal(const Bot::NavGraph& map, const std::vector<s32>& edges, std::size_t i, bool left, const std::function<bool(u32)>& isOpen)
{
    return isOpen && IsNext(map, edges, i, Bot::EdgeKind::ePortal, left) && isOpen(map.Input().mFeatures[static_cast<std::size_t>(map.Edges()[static_cast<std::size_t>(edges[i])].mFeature)].mId);
}

static const std::size_t kCellsToStop = 4; // search: a run needs this many to come to a stand

// What a roll comes up into at a run, with no stop after it: a run long enough to stop in, the next roll, a jump or a drop the same way
static bool RunsOutInto(const Bot::NavGraph& map, const std::vector<s32>& edges, std::size_t i, bool left)
{
    const std::size_t stands = i + kCellsToStop;
    for (; i < stands && IsNext(map, edges, i, Bot::EdgeKind::eWalk, left); i++)
    {
    }
    const bool misses = IsNext(map, edges, i, Bot::EdgeKind::eRunJump, left) && !Bot::GameSide::Now().JumpsOutOfARoll();
    return i == stands || IsNext(map, edges, i, Bot::EdgeKind::eRoll, left) || (RunsInto(map, edges, i, left) && !misses);
}

// A jump, a drop, a portal or a teleporter puts him down on a floor, a cell or two from where the map says
static bool LandsNearItsCell(const Bot::NavGraph& map, const Step& step)
{
    if (step.mKind != Step::Kind::eEdge)
    {
        return false;
    }
    const Bot::EdgeKind kind = map.Edges()[static_cast<std::size_t>(step.mEdge)].mKind;
    return kind == Bot::EdgeKind::ePortal || kind == Bot::EdgeKind::eTeleport || (!step.mRunsOn && (kind == Bot::EdgeKind::eHop || kind == Bot::EdgeKind::eFall || kind == Bot::EdgeKind::eRunJump));
}

// How he goes down into a roll that begins in that cell: out of a run up to runUp, or from a stand (-1), where down may be the way to climb down
static void BeginsIn(const Bot::NavGraph& map, Step& roll, Cell from, Cell runUp)
{
    roll.mRunUp = runUp;
    roll.mWalksIn = runUp < 0 && Hang::DownClimbsDown(map, from);
}

// A roll that comes to the end of its floor goes on over it and down: there is no stop in its last cell (upTo: the cell before that, -1: he is in it; runUp: where a run
// goes down into it, -1: he stands, in the cell from). One that goes on from where he comes down does so without the walk to the map's cell: whoever is behind him has him at a stop
static void RollOff(const Bot::NavGraph& map, Line& line, Cell from, Cell upTo, const Bot::NavEdge& fall, s32 at, Cell runUp, bool goesOn)
{
    line.push_back(upTo >= 0 ? Step::MoveTo(upTo, Bot::Gait::eRoll) : Step::Press(Bot::Btn::eDown));
    BeginsIn(map, line.back(), from, runUp);
    // (a fall may have put him down in that cell, on his feet: under the ceiling of the last one he goes on only crouched)
    line.back().mEndsLow = map.Nodes()[static_cast<std::size_t>(fall.mFrom)].mLow;
    line.push_back(Step::HoldUntil(fall.mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight, OnFloorOf(fall.mTo)));
    line.back().mEdge = at;
    if (!goesOn)
    {
        line.push_back(Step::MoveTo(fall.mTo, Bot::Gait::eWalk));
    }
}

// After a drop there is more floor the same way: he goes on from where he comes down (a gate may have shut behind him, between there and the map's cell)
static bool GoesOn(const Bot::NavGraph& map, const std::vector<s32>& edges, std::size_t drop, Bot::Gait gait)
{
    const bool left = map.Edges()[static_cast<std::size_t>(edges[drop])].mLeft;
    return (gait == Bot::Gait::eRun && RunsOn(map, edges, drop)) || IsNext(map, edges, drop + 1, Bot::EdgeKind::eWalk, left) || IsNext(map, edges, drop + 1, Bot::EdgeKind::eRoll, left);
}

// Out of a teleporter he goes down into a roll from where he is put, at the run he went in by: the cell the roll begins in (-1: there is none such)
static Cell OutOfATeleporter(const Bot::NavGraph& map, Line& line, const Bot::NavEdge& roll)
{
    const bool out = roll.mKind == Bot::EdgeKind::eRoll && !line.empty() && line.back().mKind == Step::Kind::eEdge && map.Edges()[static_cast<std::size_t>(line.back().mEdge)].mKind == Bot::EdgeKind::eTeleport;
    if (!out)
    {
        return -1;
    }
    line.back().mWalksOn = true;
    return roll.mFrom;
}

// (down is another matter there than to crouch: he climbs down from the ledge, or takes the rope of the lift he stands on)
static bool DownTakesHim(const Bot::NavGraph& map, Cell cell)
{
    const auto look = [&map, cell]() { return std::any_of(map.Edges().begin(), map.Edges().end(), [cell](const Bot::NavEdge& e) { return e.mFrom == cell && (e.mKind == Bot::EdgeKind::eHoistDown || e.mKind == Bot::EdgeKind::eLift); }) ? 1 : 0; };
    return map.Once(Bot::NavGraph::Known::eHoistsDown, cell, look) != 0;
}

// An edge that is no walk and no roll along a floor, as the map's kind says. A fall the map has him roll off by, come to on his feet: down first, then the roll
static void AsTheMapSays(const Bot::NavGraph& map, Line& line, const std::vector<s32>& edges, std::size_t i, Bot::Gait gait)
{
    const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(edges[i])];
    if (edge.mKind == Bot::EdgeKind::eFall && edge.mCrouched && edge.mMeasured) // (a reckoned one says only that a roll may go off it)
    {
        RollOff(map, line, edge.mFrom, -1, edge, edges[i], -1, GoesOn(map, edges, i, gait));
        return;
    }
    line.push_back(Step::Edge(edges[i], gait == Bot::Gait::eRun && (edge.mKind == Bot::EdgeKind::ePortal || RunsOn(map, edges, i) || IntoWell::FromARun(map, edges, i)))), line.back().mLeft = i > 0 && map.Edges()[static_cast<std::size_t>(edges[i - 1])].mLeft; // (the way he comes to it)
    line.back().mRunUp = gait == Bot::Gait::eRun && i > 0 && (IsNext(map, edges, i - 1, Bot::EdgeKind::eWalk, edge.mLeft) || (line.back().mLeft == edge.mLeft && RunsOn(map, edges, i - 1))) ? OutOfARoll::OnTheWayTo(map, edge) : -1;
}

// The edges of one floor in a row are ONE move by the gait, as far as the last of them; the edges of another kind are taken as the map says
Line WayLine(const Bot::NavGraph& map, const std::vector<s32>& edges, Bot::Gait gait, const std::function<bool(u32)>& isOpen)
{
    Line line;
    Cell runUp = -1;
    for (std::size_t i = 0; i < edges.size(); i++)
    {
        const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(edges[i])];
        if (edge.mKind != Bot::EdgeKind::eWalk && edge.mKind != Bot::EdgeKind::eRoll)
        {
            AsTheMapSays(map, line, edges, i, gait);
            continue;
        }
        const std::size_t first = i;
        while (IsNext(map, edges, i + 1, edge.mKind, edge.mLeft))
        {
            i++;
        }
        const s32 last = edges[i];
        // A stretch he can only roll (no room to stand) stays a roll; the walks are by the gait asked, but for a roll from a ledge or a lift, where down is not to
        // crouch (he runs it), and one of a cell or two, which is no roll (it carries him further). Where the way begins with one that is a dash (above)
        const bool isShort = i + 1 - first < kCellsOfARoll;
        const bool noRoll = gait == Bot::Gait::eRoll && (isShort || DownTakesHim(map, edge.mFrom));
        const Bot::Gait by = edge.mKind == Bot::EdgeKind::eRoll ? Bot::Gait::eRoll : noRoll ? Bot::Gait::eRun : gait;
        if (noRoll && isShort && first == 0 && edge.mKind == Bot::EdgeKind::eWalk && Dash(line, map, edge, i + 1 < edges.size() ? edges[i + 1] : -1))
        {
            i++;
            continue;
        }
        if (gait == Bot::Gait::eRun && by == gait && i + 1 - first <= kCellsOfARunUp && (RunsInto(map, edges, i + 1, edge.mLeft) || IntoAnOpenPortal(map, edges, i + 1, edge.mLeft, isOpen)))
        {
            continue; // (both begin with a run from where he stands)
        }
        // (a run that comes to where he can only roll goes down into the roll with no stop: whoever is behind him has him at a stop)
        if (gait == Bot::Gait::eRun && by == gait && IsNext(map, edges, i + 1, Bot::EdgeKind::eRoll, edge.mLeft))
        {
            OutOfATeleporter(map, line, map.Edges()[static_cast<std::size_t>(edges[i + 1])]), runUp = map.Edges()[static_cast<std::size_t>(edges[i + 1])].mFrom;
            continue;
        }
        runUp = runUp < 0 && gait == Bot::Gait::eRun ? OutOfATeleporter(map, line, edge) : runUp;
        const Bot::NavEdge* next = i + 1 < edges.size() ? &map.Edges()[static_cast<std::size_t>(edges[i + 1])] : nullptr;
        const bool off = edge.mKind == Bot::EdgeKind::eRoll && next && next->mKind == Bot::EdgeKind::eFall && (!next->mHung || next->mCrouched) && !next->mOnlyWalked && next->mLeft == edge.mLeft;
        if (off || (by == Bot::Gait::eRoll && gait == Bot::Gait::eRun && OutOfARoll::Jumps(map, edges, i + 1, runUp, line)))
        {
            off ? RollOff(map, line, edge.mFrom, i > first || runUp >= 0 ? map.Edges()[static_cast<std::size_t>(last)].mFrom : -1, *next, edges[i + 1], runUp, GoesOn(map, edges, i + 1, gait)) : void(line.back().mRunsOn = RunsOn(map, edges, i + 1));
            runUp = -1, i++;
            continue;
        }
        if (!line.empty() && LandsNearItsCell(map, line.back()) && by != Bot::Gait::eRoll)
        {
            line.back().mWalksOn = true;
        }
        line.push_back(Step::MoveTo(map.Edges()[static_cast<std::size_t>(last)].mTo, by));
        edge.mKind == Bot::EdgeKind::eRoll ? BeginsIn(map, line.back(), edge.mFrom, runUp) : void();
        runUp = -1, line.back().mRunsOn = gait == Bot::Gait::eRun && by == Bot::Gait::eRoll && RunsOutInto(map, edges, i + 1, edge.mLeft);
        const bool goesOn = i + 1 < edges.size() && !map.Nodes()[static_cast<std::size_t>(map.Edges()[static_cast<std::size_t>(last)].mTo)].mLow;
        if (by == Bot::Gait::eRoll && !line.back().mRunsOn && (edge.mKind == Bot::EdgeKind::eWalk || goesOn))
        {
            line.push_back(Step::Press(Bot::Btn::eUp)); // (a roll ends crouched: what comes next begins on his feet)
        }
    }
    return line;
}

// A running jump as the map has it: where it takes off, and on the beast where again when it is two or three in one run (it has no room to stop between them;
// on foot he comes down and stops, and the jumps after the first are edges of their own)
Bot::Prim RunJumpOf(const Bot::NavEdge& edge, bool ridden)
{
    Bot::Prim jump = Bot::Prim::RunJump(edge.mX, edge.mLeft);
    jump.mX2 = ridden ? edge.mX2 : 0;
    jump.mX3 = ridden ? edge.mX3 : 0;
    return jump;
}

// One edge as the map's kind says, and every edge ends the same way: Until he stands in the cell the edge leads to (At(to)). A button pressed does not end
// a step, he standing on the far side does. A hoist up is HoldUntil(up): from the ledge he hangs from (AO Abe::Motion_66_LedgeHang) he pulls himself up
// only when up is held, and he comes up by himself once he has begun (Motion_64_LedgeAscend): up held any longer is the beginning of the next hoist, where
// two are above each other. The hoist, the door and the well take
// their key from the foot of the edge, where the Go before it left him: the map's edge is made for that cell and side.
std::vector<Bot::LineStep> EdgeSteps(const Bot::NavEdge& edge, const Bot::NavNode& to, const LiveFact& live)
{
    const auto holdUntil = [&live](u32 bits, const Fact& fact) { return Bot::LineStep::HoldUntil(bits, live(fact), kUntilCap, FactText(fact)); };
    std::vector<Bot::LineStep> out;
    // A jump or a fall may end with his hands on the far ledge (up is held; on his feet nothing is pressed: the fact is looked at first), and a cell or two from where the map puts it, by his pace: once he stands on that floor he walks the rest
    const Bot::LineStep pulledUp = holdUntil(Bot::Btn::eUp, ComesUpOn(edge.mTo));
    const Bot::LineStep standsThere = Bot::LineStep::Until(live(OnFloorOf(edge.mTo)), kUntilCap, FactText(OnFloorOf(edge.mTo)));
    // (his hands are on a ledge of another floor than the map has him come to: up held brings him on to that one, never here)
    Bot::LineStep landed = pulledUp;
    landed.mInVain = [hangs = live(HangsBy(-1)), there = live(HangsBy(edge.mTo))]() { return hangs() && !there(); };
    auto add = [&out](const Bot::Prim& prim) {
        Bot::LineStep step;
        step.mPrim = prim;
        out.push_back(step);
    };
    const bool dropsIn = edge.mKind == Bot::EdgeKind::eHoistDown && edge.mWell >= 0; // (once the well has him down is let go of too, or he drops off the ledge it throws him to)
    switch (dropsIn ? Bot::EdgeKind::eWell : edge.mKind)
    {
        case Bot::EdgeKind::eWalk:
        case Bot::EdgeKind::eRoll:
            add(Bot::Prim::MoveTo(to.mX, edge.mKind == Bot::EdgeKind::eRoll ? Bot::Gait::eRoll : Bot::Gait::eRun));
            break;
        case Bot::EdgeKind::eFall:
        case Bot::EdgeKind::eHop:
            add(Bot::Prim::Face(edge.mLeft));
            add(edge.mKind == Bot::EdgeKind::eFall ? Bot::Prim::WalkOff(edge.mLeft) : Bot::Prim::Press(Bot::Btn::eHop));
            out.push_back(landed);
            out.push_back(standsThere);
            add(Bot::Prim::MoveTo(to.mX, Bot::Gait::eWalk));
            break;
        case Bot::EdgeKind::eHoistUp:
            out.push_back(pulledUp);
            break;
        case Bot::EdgeKind::eDoor:
            return {holdUntil(Bot::Btn::eUp, At(Who::Abe(), edge.mTo))};
        case Bot::EdgeKind::eTeleport: // (on its plate he has nothing to press)
        case Bot::EdgeKind::eWell:
            // (what it throws him out with is the game's: he comes down a cell or so from where the map puts it. It may be on the floor he went in from: first it has him)
            out.insert(out.end(), edge.mKind != Bot::EdgeKind::eTeleport ? 1 : 0, holdUntil(dropsIn ? Bot::Btn::eDown : Bot::Btn::eUp, InWell()));
            out.insert(out.end(), edge.mHung || dropsIn ? 1 : 0, dropsIn ? landed : pulledUp); // (one that throws him to a ledge's edge: his hands are on it)
            out.push_back(standsThere);
            add(Bot::Prim::MoveTo(to.mX, Bot::Gait::eWalk));
            break;
        case Bot::EdgeKind::eHoistDown:
            return {holdUntil(Bot::Btn::eDown, At(Who::Abe(), edge.mTo))};
        case Bot::EdgeKind::eLift:
            add(Bot::Prim::Lift(to.mY));
            break;
        case Bot::EdgeKind::eRunJump:
            add(RunJumpOf(edge, to.mRide));
            out.push_back(landed);
            out.push_back(standsThere);
            add(Bot::Prim::MoveTo(to.mX, Bot::Gait::eWalk));
            break;
        default:
            return out;
    }
    out.push_back(Bot::LineStep::Until(live(At(Who::Abe(), edge.mTo)), kUntilCap, FactText(At(Who::Abe(), edge.mTo))));
    return out;
}

s32 ReachOf(const Bot::NavGraph& map, const Lines& lines, Cell from)
{
    const std::vector<Bot::NavNode>& nodes = map.Nodes();
    const Bot::NavNode& at = nodes[static_cast<std::size_t>(from)];
    s32 reach = 0;
    for (const Line& line : lines)
    {
        for (const Step& step : line)
        {
            const bool there = step.mKind == Step::Kind::eMoveTo && step.mCell >= 0 && nodes[static_cast<std::size_t>(step.mCell)].mLine == at.mLine;
            reach = there ? std::max(reach, std::abs(nodes[static_cast<std::size_t>(step.mCell)].mX - at.mX)) : reach;
        }
    }
    return reach;
}

} // namespace BotCore
