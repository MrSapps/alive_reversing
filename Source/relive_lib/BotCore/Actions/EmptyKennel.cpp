#include "EmptyKennel.hpp"
#include <algorithm>

namespace BotCore {

static const std::size_t kCellsIn = 7; // search: cells of its screen looked at, each a place to stand and shoot
static const std::size_t kApart = 2;   // search: every other one (the very first is at the seam: it can not stand there)
static const s32 kToSetItOff = 90;     // search: turns until the floor it stands on or ran over has set the kennel going
static const s32 kForASlog = 40;       // search: turns a Slog takes to come and fall, at most
static const s32 kForTheFirst = 200;   // search: turns until the first is there
static const s32 kInABurst = 4;        // search: how many come and fall in one, about
static const s32 kBurst = 60;          // search: turns the trigger is held before it steps up again

// The first cells of the kennel's screen on the Slig's way on to it, none when it does not walk there
std::vector<Cell> EmptyKennel::StandsOn(const View& view, Cell here) const
{
    std::vector<std::pair<std::size_t, Cell>> found; // the edges there, the cell
    for (const Cell cell : here < 0 ? std::vector<Cell>() : view.CellsOf({PlaceKind::eShootFrom, mKennel.mId}))
    {
        if (view.ScreenOfCell(cell) == view.ScreenOfCell(mKennel.mCell) && view.ByWalksAlone(here, cell))
        {
            found.push_back({view.SligsWay(here, cell).size(), cell});
        }
    }
    std::sort(found.begin(), found.end());
    std::vector<Cell> cells;
    for (std::size_t i = 1; i < found.size() && cells.size() < kCellsIn; i += kApart)
    {
        cells.push_back(found[i].second);
    }
    return cells;
}

Lines EmptyKennel::Do(const View& view) const
{
    const Cell here = view.CellOf(Who::Slig(mSligId));
    Lines lines;
    Lines inBursts;
    for (const Cell cell : StandsOn(view, here))
    {
        const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
        const Line stand = {Step::MoveTo(cell, Bot::Gait::eRun), Step::Face(nodes[static_cast<std::size_t>(mKennel.mCell)].mX < nodes[static_cast<std::size_t>(cell)].mX)};
        const Line toTheEnd = {Step::Until(SwitchIs(mKennel.mSwitch, 1), kToSetItOff), Step::HoldUntil(Bot::Btn::eThrow, Dead(mKennel.mId), kForTheFirst + kForASlog * mKennel.mMore), Step::Until(SligOnFloorOf(mSligId, cell))};
        Line line = stand;
        line.insert(line.end(), toTheEnd.begin(), toTheEnd.end());
        lines.push_back(line);
        line = stand;
        for (s32 i = 0; i < mKennel.mMore / kInABurst; i++)
        {
            line.push_back(Step::Hold(Bot::Btn::eThrow, kBurst));
            line.insert(line.end(), stand.begin(), stand.end());
        }
        line.insert(line.end(), toTheEnd.begin(), toTheEnd.end());
        inBursts.push_back(line);
    }
    lines.insert(lines.end(), inBursts.begin(), inBursts.end());
    return lines;
}

void EmptyKennel::Find(const View& view, Offers& offers)
{
    for (const Sligger& slig : view.Sligs())
    {
        for (const Kennel& kennel : view.Kennels())
        {
            if (slig.mDrivable && kennel.mCell >= 0)
            {
                const bool byLever = std::any_of(view.Levers().begin(), view.Levers().end(), [&kennel](const Lever& lever) { return lever.mSwitch == kennel.mSwitch; });
                offers.Add<EmptyKennel>(slig.mId, kennel, byLever);
            }
        }
    }
}

} // namespace BotCore
