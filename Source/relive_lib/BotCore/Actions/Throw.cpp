#include "Throw.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const std::size_t kCellsTried = 7;              // search: cells of his floor a throw is asked from, the nearest first
static const std::size_t kEveryOther = 2;              // search: every other one of them
static const s32 kBurns[] = {0, 24, 48, 59, 66, 72, 78}; // search: turns a grenade is held before it is let go of (it ticks every 16; with the last ones it blows up in the air near him)

std::vector<Cell> Throw::CellsOfFloor(const View& view, Cell here, std::size_t most)
{
    std::vector<std::pair<s32, Cell>> found;
    if (here < 0)
    {
        return {};
    }
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Bot::NavNode& at = nodes[static_cast<std::size_t>(here)];
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const Bot::NavNode& node = nodes[i];
        const Cell cell = static_cast<Cell>(i);
        const std::vector<s32> way = node.mLine == at.mLine && node.mHalf == at.mHalf && !node.mRide && cell != here ? view.WayEdges(here, cell) : std::vector<s32>();
        const bool onFoot = std::all_of(way.begin(), way.end(), [&view](s32 edge) { return view.Map().Edges()[static_cast<std::size_t>(edge)].mKind == Bot::EdgeKind::eWalk; });
        if (cell == here || (!way.empty() && onFoot))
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

Facts Throw::Changes() const
{
    // (that it eats is the end of the line: it is at the meat then, wherever that lies, and he is nothing to it for a while)
    Facts changes = mTarget.mEats ? Facts{Changed(mTarget.mStopKey)} : Facts{Dead(mTarget.mId), Changed(mTarget.mStopKey)};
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

// Every other cell (a blast is wider than one), and whether he throws away from the thing there: meat is thrown the other way too, it draws who eats it to where it lies
static std::vector<std::pair<Cell, bool>> ThrownFrom(const std::vector<Cell>& cells, const Target& target)
{
    std::vector<std::pair<Cell, bool>> from;
    for (const bool away : {false, true})
    {
        for (std::size_t i = 0; (!away || target.mEats) && i < (target.mLive ? cells.size() : std::min<std::size_t>(cells.size(), 1)); i += kEveryOther)
        {
            from.push_back({cells[i], away});
        }
    }
    return from;
}

Lines Throw::Do(const View& view) const
{
    Lines lines;
    const Cell here = view.CellOf(Who::Abe());
    const std::vector<Cell> cells = CellsOfHisFloor(view, kCellsTried);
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
            Line begin;
            if (cell != here)
            {
                begin.push_back(Step::MoveTo(cell, Bot::Gait::eRun));
            }
            begin.push_back(Step::Face(left));
            // The key is held from the first turn on (let go of before the throw it is taken back), the aim comes on when he throws
            const auto add = [&](const Line& before, u32 aim, const Line& after) {
                Line line = before;
                line.insert(line.end(), {Step::Hold(Bot::Btn::eThrow, 1 + burn), Step::HoldUntil(Bot::Btn::eThrow | aim, Thrown(Throwing::eLetsGo)), Step::Until(mTarget.mEats ? Eats(mTarget.mId) : Thrown(Throwing::eBusy, false))});
                line.insert(line.end(), after.begin(), after.end());
                lines.push_back(line);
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
    return lines;
}

std::string Throw::Text() const
{
    return std::string(mTarget.mEats ? "Feed Paramite#" : mTarget.mSlig ? "Throw at Slig#" : "Throw at bomb#") + std::to_string(mTarget.mId);
}

void Throw::Find(const View& view, Offers& offers)
{
    for (const Target& target : view.Targets())
    {
        offers.Add<Throw>(target, view.Carried() <= 1);
    }
}

// One after the other, each when the last has blown up: to the one side, or to the other
Lines ThrowAway::Do(const View& view) const
{
    Lines lines;
    for (const Cell cell : Throw::CellsOfHisFloor(view, kCellsTried))
    {
        for (const u32 aim : {static_cast<u32>(Bot::Btn::eLeft), static_cast<u32>(Bot::Btn::eRight)})
        {
            Line line = {Step::MoveTo(cell), Step::Face(aim == Bot::Btn::eLeft)};
            for (s32 i = 0; i < mNumber; i++)
            {
                line.insert(line.end(), {Step::Hold(Bot::Btn::eThrow, 1), Step::HoldUntil(Bot::Btn::eThrow | aim, Thrown(Throwing::eLetsGo)), Step::Until(Thrown(Throwing::eBusy, false))});
            }
            lines.push_back(line);
        }
    }
    return lines;
}

void ThrowAway::Find(const View& view, Offers& offers)
{
    const bool givesMore = std::any_of(view.Givers().begin(), view.Givers().end(), [&view](const Giver& giver) { return !giver.mLies && giver.mGives > view.Carried(); });
    if (view.Carried() > 0 && givesMore && view.ThrowsBurn()) // (a rock lies there after, and the giver gives none while it does)
    {
        offers.Add<ThrowAway>(view.Carried());
    }
}

} // namespace BotCore
