#include "Throw.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const std::size_t kCellsTried = 7;              // search: cells of his floor a throw is asked from, the nearest first
static const std::size_t kEveryOther = 2;              // search: every other one of them
static const s32 kFallsWithin = 160;                    // search: turns after the throw a sack that was hit is down in (one that hangs still then was not hit)
static const s32 kBurns[] = {0, 24, 48, 59, 66, 72, 78}; // search: turns a grenade is held before it is let go of (it ticks every 16; with the last ones it blows up in the air near him)

// (rolled: not those, but the cells he can stand in that a roll along his floor takes him to from a cell too low to stand in: there he can only throw
// crouched, and where he can aim is a roll away)
std::vector<Cell> Throw::CellsOfFloor(const WorldView& view, Cell here, std::size_t most, bool rolled)
{
    std::vector<std::pair<s32, Cell>> found;
    if (here < 0)
    {
        return {};
    }
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Bot::NavNode& at = nodes[static_cast<std::size_t>(here)];
    const auto kindOf = [&view](s32 edge) { return view.Map().Edges()[static_cast<std::size_t>(edge)].mKind; };
    for (std::size_t i = 0; i < nodes.size() && (at.mLow || !rolled); i++)
    {
        const Bot::NavNode& node = nodes[i];
        const Cell cell = static_cast<Cell>(i);
        const std::vector<s32> way = node.mLine == at.mLine && node.mHalf == at.mHalf && !node.mRide && cell != here ? view.WayEdges(here, cell) : std::vector<s32>();
        const bool onFoot = std::all_of(way.begin(), way.end(), [&](s32 edge) { return kindOf(edge) == Bot::EdgeKind::eWalk; });
        const bool byARoll = !onFoot && !node.mLow && std::all_of(way.begin(), way.end(), [&](s32 edge) { return kindOf(edge) == Bot::EdgeKind::eWalk || kindOf(edge) == Bot::EdgeKind::eRoll; });
        if (rolled ? byARoll : cell == here || (!way.empty() && onFoot))
        {
            found.push_back({std::abs(node.mX - at.mX), cell});
        }
    }
    std::sort(found.begin(), found.end());
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < found.size() && i < most; i++)
    {
        cells.push_back(found[i].second);
    }
    return cells;
}

// The cells too low to stand in that he rolls to along such a floor, on the thing's side of him, the nearest first: what he throws crouched comes down a
// few cells ahead of him, so in a tunnel he has to be that near, and how near is the game's answer
std::vector<Cell> Throw::CrawledTo(const WorldView& view, Cell here, s32 towardsX, std::size_t most)
{
    std::vector<std::pair<s32, Cell>> found;
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const auto rollOrWalk = [&view](s32 edge) {
        const Bot::EdgeKind kind = view.Map().Edges()[static_cast<std::size_t>(edge)].mKind;
        return kind == Bot::EdgeKind::eWalk || kind == Bot::EdgeKind::eRoll;
    };
    for (std::size_t i = 0; here >= 0 && nodes[static_cast<std::size_t>(here)].mLow && i < nodes.size(); i++)
    {
        const Bot::NavNode& at = nodes[static_cast<std::size_t>(here)];
        const Bot::NavNode& node = nodes[i];
        const bool ahead = node.mLow && !node.mRide && node.mLine == at.mLine && node.mHalf == at.mHalf && (node.mX < at.mX) == (towardsX < at.mX) && node.mX != at.mX;
        const std::vector<s32> way = ahead ? view.WayEdges(here, static_cast<Cell>(i)) : std::vector<s32>();
        if (!way.empty() && std::all_of(way.begin(), way.end(), rollOrWalk))
        {
            found.push_back({std::abs(node.mX - at.mX), static_cast<Cell>(i)});
        }
    }
    std::sort(found.begin(), found.end());
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < found.size() && i < most; i++)
    {
        cells.push_back(found[i].second);
    }
    return cells;
}

Facts Throw::Preconditions() const
{
    Facts needs = {In(Who::Abe(), {PlaceKind::eThrowFrom, mTarget.mId}), Thrown(Throwing::eCarries)};
    mTarget.mFalls && mTarget.mForBeast ? needs.push_back(BeastEats()) : void();
    needs.insert(needs.end(), mTarget.mEats || mTarget.mFalls ? 0 : 1, Thrown(Throwing::eMeat, false));
    return needs;
}

Facts Throw::ExpectedResult() const
{
    // (that it eats is the end of the line: it is at the meat then, wherever that lies, and he is nothing to it for a while)
    Facts changes = mTarget.mEats ? Facts{Changed(mTarget.mStopKey)} : Facts{Dead(mTarget.mId), Changed(mTarget.mStopKey)};
    mTarget.mFrees != 0 ? changes.push_back(Changed(mTarget.mFrees)) : void();
    if (mLast)
    {
        changes.push_back(Thrown(Throwing::eCarries, false));
    }
    if (mLast && !mTarget.mEats) // (meat lies there until it is eaten)
    {
        changes.push_back(Thrown(Throwing::eGiven, false));
    }
    return changes;
}

// Every other cell (a blast is wider than one) and the last of them, so that a floor is asked to its end (one of two cells: from both: under a ledge it is the one cell that
// the throw goes up past it from), and whether he throws away from the thing there: meat is thrown the other way too, it draws who eats it to where it lies
static std::vector<std::pair<Cell, bool>> ThrownFrom(const std::vector<Cell>& cells, const Target& target)
{
    std::vector<std::pair<Cell, bool>> from;
    for (const bool away : {false, true})
    {
        const std::size_t count = target.mLive ? cells.size() : std::min<std::size_t>(cells.size(), 1);
        for (std::size_t i = 0; (!away || target.mEats) && i < count; i += i + kEveryOther < count || i + 1 == count ? kEveryOther : 1)
        {
            from.push_back({cells[i], away});
        }
    }
    return from;
}

// Out of the way of the bees of a sack: the nearest and the furthest cell on foot to each side that is on another screen than it
static std::vector<Cell> AwayFrom(const WorldView& view, Cell from, const Target& target)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    std::vector<bool> comes(nodes.size(), false);
    std::vector<Cell> open = {from};
    std::vector<Cell> away = {-1, -1, -1, -1};
    comes[static_cast<std::size_t>(from)] = true;
    while (!open.empty())
    {
        const Cell at = open.back();
        open.pop_back();
        const Bot::NavNode& node = nodes[static_cast<std::size_t>(at)];
        const std::size_t side = node.mX < target.mX ? 0 : 2;
        const bool there = view.Map().CameraOf(node.mX, node.mY) != view.Map().CameraOf(target.mX, target.mY);
        const auto off = [&](Cell cell) { return std::abs(nodes[static_cast<std::size_t>(cell)].mX - target.mX); };
        away[side] = there && (away[side] < 0 || off(at) < off(away[side])) ? at : away[side];
        away[side + 1] = there && (away[side + 1] < 0 || off(at) > off(away[side + 1])) ? at : away[side + 1];
        for (const Bot::NavEdge& edge : view.Map().Edges())
        {
            if (edge.mFrom == at && edge.mKind == Bot::EdgeKind::eWalk && !comes[static_cast<std::size_t>(edge.mTo)])
            {
                comes[static_cast<std::size_t>(edge.mTo)] = true;
                open.push_back(edge.mTo);
            }
        }
    }
    away.erase(std::remove(away.begin(), away.end(), -1), away.end());
    return away;
}

Lines Throw::InputToPerform(const WorldView& view) const
{
    Lines lines;
    // (the cells a roll away after all the others: what is asked from those he walks to stays as it was)
    AddFrom(view, CellsOfHisFloor(view, kCellsTried), lines);
    AddFrom(view, CellsOfFloor(view, view.CellOf(Who::Abe()), kCellsTried, true), lines);
    AddFrom(view, CrawledTo(view, view.CellOf(Who::Abe()), mTarget.mX, kCellsTried), lines);
    return lines;
}

void Throw::AddFrom(const WorldView& view, const std::vector<Cell>& cells, Lines& lines) const
{
    const Cell here = view.CellOf(Who::Abe());
    for (const s32 burn : kBurns)
    {
        if (burn > 0 && (!view.ThrowsBurn() || !mTarget.mLive || mTarget.mEats))
        {
            break;
        }
        // (with no object of it nothing can hit it now: his own cell is asked, for the game to say no, and the plan goes on to a cell of another floor)
        for (const std::pair<Cell, bool>& from : ThrownFrom(cells, mTarget))
        {
            const Cell cell = from.first;
            const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(cell)];
            const bool left = (mTarget.mX < node.mX) != from.second;
            const u32 ahead = left ? Bot::Btn::eLeft : Bot::Btn::eRight;
            const u32 back = left ? Bot::Btn::eRight : Bot::Btn::eLeft;
            // (a way with a roll in it is the map's own line: a run does not take him through what he can not stand in)
            const std::vector<s32> way = cell != here ? view.WayEdges(here, cell) : std::vector<s32>();
            const bool rolls = std::any_of(way.begin(), way.end(), [&view](s32 edge) { return view.Map().Edges()[static_cast<std::size_t>(edge)].mKind == Bot::EdgeKind::eRoll; });
            Line begin = rolls ? WayLine(view.Map(), way, Bot::Gait::eRun) : Line();
            if (cell != here && !rolls)
            {
                begin.push_back(Step::MoveTo(cell, Bot::Gait::eRun));
            }
            if (rolls && !node.mLow && begin.back().mKind == Step::Kind::eMoveTo && begin.back().mGait == Bot::Gait::eRoll)
            {
                begin.push_back(Step::Press(Bot::Btn::eUp)); // (a roll ends crouched: he aims on his feet)
            }
            begin.push_back(Step::Face(left));
            // The key is held from the first turn on (let go of before the throw it is taken back), the aim comes on when he throws
            const auto add = [&](const Line& before, u32 aim, const Line& after) {
                Line line = before;
                line.insert(line.end(), {Step::Hold(Bot::Btn::eThrow, 1 + burn), Step::HoldUntil(Bot::Btn::eThrow | aim, Thrown(Throwing::eLetsGo)), Step::Until(mTarget.mEats ? Eats(mTarget.mAnyEats ? kAnyHunter : mTarget.mId) : Thrown(Throwing::eBusy, false))});
                line.insert(line.end(), after.begin(), after.end());
                mTarget.mFalls ? line.insert(line.end(), {Step::Until(Dead(mTarget.mId), kFallsWithin), Step::Until(NoBees())}) : line.end();
                lines.push_back(line);
                // (its bees are after him, and he outruns them: off at once, the sack falls by itself)
                for (const Cell away : mTarget.mFalls ? AwayFrom(view, cell, mTarget) : std::vector<Cell>())
                {
                    lines.push_back(line);
                    lines.back().insert(lines.back().end() - 2, Step::MoveTo(away, Bot::Gait::eRun)); // (before the two waits: that it lies, and that they have let go of him)
                }
            };
            if (!node.mLow)
            {
                for (const u32 aim : {ahead, static_cast<u32>(Bot::Btn::eUp), static_cast<u32>(Bot::Btn::eDown), back})
                {
                    add(begin, aim, {});
                }
            }
            Line crouched = begin;
            if (!node.mLow) // (under a low ceiling he crouches already)
            {
                crouched.push_back(Step::Press(Bot::Btn::eDown));
            }
            add(crouched, ahead, node.mLow ? Line() : Line{Step::Press(Bot::Btn::eUp)});
        }
    }
}

std::string Throw::Text() const
{
    return std::string(mTarget.mAnyEats ? "Feed Slog#" : mTarget.mEats ? "Feed Paramite#" : mTarget.mSlig ? "Throw at Slig#" : mTarget.mFalls ? "Throw at honey sack#" : "Throw at bomb#") + std::to_string(mTarget.mId);
}

// A Slog that is awake obeys the Slig he takes over, and may be all that reaches the next one: it is blown up after the plans that use it. One asleep obeys nobody
static bool IsOfUse(const WorldView& view, const Target& target)
{
    const bool slog = std::any_of(view.Hunters().begin(), view.Hunters().end(), [&target](const Hunter& hunter) { return hunter.mId == target.mId && !hunter.mAsleep && !hunter.mEatsMeat; });
    return slog && std::any_of(view.Sligs().begin(), view.Sligs().end(), [](const Sligger& slig) { return slig.mAlive && !slig.mHeld; });
}

void Throw::Find(const WorldView& view, PossibleActions& offers)
{
    // (of a row of mines the nearest first: it is what he comes to, and over the others he may get when it is gone)
    std::vector<Target> targets = view.Targets();
    const Cell here = view.CellOf(Who::Abe());
    if (here >= 0)
    {
        const Bot::NavNode& at = view.Map().Nodes()[static_cast<std::size_t>(here)];
        const auto far = [&at](const Target& target) { return std::abs(target.mX - at.mX) + std::abs(target.mY - at.mY); };
        std::stable_sort(targets.begin(), targets.end(), [&far](const Target& a, const Target& b) { return far(a) < far(b); });
    }
    s32 place = 0;
    for (const Target& target : targets)
    {
        offers.Add<Throw>(target, view.Carried() <= 1, IsOfUse(view, target), place++, view.Givers().empty());
    }
}

// One after the other, each when the last has blown up: to the one side, or to the other
Lines ThrowAway::InputToPerform(const WorldView& view) const
{
    Lines lines;
    for (const Cell cell : Throw::CellsOfHisFloor(view, kCellsTried))
    {
        for (const u32 aim : {static_cast<u32>(Bot::Btn::eLeft), static_cast<u32>(Bot::Btn::eRight)})
        {
            Line line;
            for (s32 i = 0; i < mNumber; i++) // (each from where he stands and is up again: the blast of the one before may have knocked him down)
            {
                line.insert(line.end(), {Step::MoveTo(cell), Step::Face(aim == Bot::Btn::eLeft), Step::Hold(Bot::Btn::eThrow, 1), Step::HoldUntil(Bot::Btn::eThrow | aim, Thrown(Throwing::eLetsGo)), Step::Until(Thrown(Throwing::eBusy, false))});
            }
            lines.push_back(line);
        }
    }
    return lines;
}

void ThrowAway::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Giver& giver : view.Givers())
    {
        // (a rock lies there after, and the giver gives none while it does. Meat he has come in with, where rocks are given: he can take none while he has it)
        const bool more = !giver.mLies && giver.mGives > view.Carried() && view.ThrowsBurn();
        if (view.Carried() > 0 && (more || (view.IsTrue(Thrown(Throwing::eMeat)) && !view.ThrowsBurn())))
        {
            offers.Add<ThrowAway>(view.Carried(), giver.mId);
        }
    }
}

} // namespace BotCore
