#include "EmptyKennel.hpp"
#include "../../Moves/SligPilot.hpp"
#include "../../World/GameSide.hpp"
#include <algorithm>

namespace BotCore {

static const std::size_t kCellsIn = 12; // search: cells of its screen looked at, each a place to stand and shoot
static const std::size_t kApart = 2;   // search: every other one is run in towards
static const s32 kToSetItOff = 90;     // search: turns until the floor it stands on or ran over has set the kennel going
static const s32 kForASlog = 40;       // search: turns a Slog takes to come and fall, at most
static const s32 kForTheFirst = 200;   // search: turns until the first is there

// The first cells of the kennel's screen on the Slig's way on to it, none when it does not walk there
std::vector<Cell> EmptyKennel::StandsOn(const WorldView& view, Cell here) const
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
    // (with Abe on that floor it has to stand on the kennel's side of him: what comes out goes for him)
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Cell abe = view.CellOf(Who::Abe());
    const s32 its = nodes[static_cast<std::size_t>(mKennel.mCell)].mX;
    std::stable_partition(found.begin(), found.end(), [&](const std::pair<std::size_t, Cell>& way) {
        const s32 x = nodes[static_cast<std::size_t>(way.second)].mX;
        const s32 his = abe >= 0 && view.FloorOf(abe) == view.FloorOf(mKennel.mCell) ? nodes[static_cast<std::size_t>(abe)].mX : x;
        return his == x || (his < x) == (x < its);
    });
    std::vector<Cell> cells;
    for (std::size_t i = 1; i < std::min(found.size(), kCellsIn); i++) // (the very first is at the seam: it can not stand there)
    {
        cells.push_back(found[i].second);
    }
    return cells;
}

// Fires until every Slog has come and none lives
static Step FiresUntil(const Fact& empty, s32 maxFrames)
{
    if (!Bot::GameSide::Now().AGunKicksBack())
    {
        return Step::HoldUntil(Bot::Btn::eThrow, empty, maxFrames);
    }
    return Step::ByItsPilot([empty, maxFrames](const LiveFact& live) {
        Bot::LineStep shots;
        shots.mDrive = SligPilot::ShotsUntil(live(empty), maxFrames);
        return shots;
    });
}

// It runs in and shoots from where it slides to a stand, or stands in the very cell. Where a gate is shut before the kennel yet it stands ready and fires as that opens: a shot at the
// gate comes back; or it does not wait for it
Lines EmptyKennel::InputToPerform(const WorldView& view) const
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const std::vector<Cell> cells = StandsOn(view, view.CellOf(Who::Slig(mSligId)));
    Lines lines;
    for (const bool whereItEnds : {true, false})
    {
        for (std::size_t i = 0; i < cells.size(); i += whereItEnds ? kApart : 1)
        {
            const Cell cell = cells[i];
            Step runsIn = Step::MoveTo(cell, Bot::Gait::eRun);
            runsIn.mWhereItEnds = whereItEnds;
            const bool left = nodes[static_cast<std::size_t>(mKennel.mCell)].mX < nodes[static_cast<std::size_t>(cell)].mX;
            const Line ready = {runsIn, Step::Face(left), Step::Until(SwitchIs(mKennel.mSwitch, 1), kToSetItOff)};
            const Line fires = {FiresUntil(Dead(mKennel.mId), kForTheFirst + kForASlog * mKennel.mMore), Step::Until(SligOnFloorOf(mSligId, cell))};
            const Facts gates = view.ShutGatesOn(cell, {mKennel.mCell});
            for (const bool waits : {true, false})
            {
                Line line = waits && gates.empty() ? Line() : ready;
                std::transform(gates.begin(), waits ? gates.end() : gates.begin(), std::back_inserter(line), [](const Fact& open) { return Step::Until(open); });
                line.insert(line.end(), fires.begin(), fires.end());
                waits && gates.empty() ? void() : lines.push_back(line);
            }
        }
    }
    return lines;
}

void EmptyKennel::Find(const WorldView& view, PossibleActions& offers)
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
