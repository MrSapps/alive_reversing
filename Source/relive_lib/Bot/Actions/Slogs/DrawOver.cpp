#include "DrawOver.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const s32 kTimesAWalk = 6;          // search: dearer than a Lure and than a throw with a trip to what gives a rock
static const s32 kCallAtMost = 60;         // search: one that hears a chant is after him in about ten turns
static const std::size_t kCellsIn = 2;     // search: how far inside its screen he calls from (at the seam the game may have him on the screen before)
static const std::size_t kShowsTried = 2;  // search: the cells nearest to the mine beyond it
static const s32 kLooks[] = {0, 15};       // search: turns he stands there once it is after him
static const s32 kRunsOver = 300;          // search: turns it is given to come as far as the mine

static const Bot::NavNode& NodeOf(const WorldView& view, Cell cell)
{
    return view.Map().Nodes()[static_cast<std::size_t>(cell)];
}

// The cells he gets to from there over nothing that has to be gone first, the nearest first
static std::vector<Cell> Reached(const WorldView& view, Cell from, const std::function<bool(Cell)>& wanted)
{
    std::vector<std::pair<s32, Cell>> ways;
    for (std::size_t i = 0; i < view.Map().Nodes().size(); i++)
    {
        const Cell cell = static_cast<Cell>(i);
        const bool stands = !NodeOf(view, cell).mRide && !NodeOf(view, cell).mLow && wanted(cell);
        const s32 frames = !stands ? -1 : cell == from ? 0 : view.WalkFrames(from, cell);
        if (frames >= 0 && !WorldView::GoesThroughAThing(frames))
        {
            ways.push_back({frames, cell});
        }
    }
    std::sort(ways.begin(), ways.end());
    std::vector<Cell> cells;
    std::transform(ways.begin(), ways.end(), std::back_inserter(cells), [](const auto& way) { return way.second; });
    return cells;
}

// One that is awake is called from where he is
std::vector<Cell> DrawOver::CallsFrom(const WorldView& view, Cell here) const
{
    if (!mHunter.mAsleep)
    {
        return {here};
    }
    std::vector<Cell> cells = Reached(view, here, [&](Cell cell) { return view.ScreenOfCell(cell) == view.ScreenOfCell(mHunter.mCell) && view.FloorOf(cell) != view.FloorOf(mHunter.mCell); });
    cells.erase(cells.begin(), cells.begin() + static_cast<std::ptrdiff_t>(cells.empty() ? 0 : std::min(kCellsIn, cells.size() - 1)));
    cells.resize(std::min<std::size_t>(cells.size(), 1));
    return cells;
}

// The mine's own floor on the side the hunter does not come from
std::vector<Cell> DrawOver::ShowsAt(const WorldView& view, Cell from) const
{
    const auto x = [&view](Cell cell) { return NodeOf(view, cell).mX; };
    std::vector<Cell> cells = Reached(view, from, [&](Cell cell) {
        return cell != mMine.mCell && view.ScreenOfCell(cell) == view.ScreenOfCell(mMine.mCell) && view.FloorOf(cell) == view.FloorOf(mMine.mCell) && (x(cell) < x(mMine.mCell)) == (x(mMine.mCell) < x(mHunter.mCell));
    });
    std::stable_sort(cells.begin(), cells.end(), [&](Cell a, Cell b) { return std::abs(x(a) - x(mMine.mCell)) < std::abs(x(b) - x(mMine.mCell)); });
    cells.resize(std::min(cells.size(), kShowsTried));
    return cells;
}

static void Append(Line& line, const Line& more)
{
    line.insert(line.end(), more.begin(), more.end());
}

static Line Run(const WorldView& view, Cell from, Cell to)
{
    return from == to ? Line() : WayLine(view.Map(), view.WayEdges(from, to, true), Bot::Gait::eRun);
}

Lines DrawOver::InputToPerform(const WorldView& view) const
{
    Lines lines;
    const Cell here = view.CellOf(Who::Abe());
    for (const Cell call : here < 0 ? std::vector<Cell>() : CallsFrom(view, here))
    {
        for (const Cell show : ShowsAt(view, call))
        {
            const std::vector<Cell> hides = Reached(view, show, [&](Cell cell) { return view.ScreenOfCell(cell) == view.ScreenOfCell(show) && view.FloorOf(cell) != view.FloorOf(show); });
            for (const s32 looks : hides.empty() ? std::vector<s32>() : std::vector<s32>(std::begin(kLooks), std::end(kLooks)))
            {
                Line line = Run(view, here, call);
                if (mHunter.mAsleep)
                {
                    line.push_back(Step::HoldUntil(Bot::Btn::eChant, Hunts(mHunter.mId), kCallAtMost));
                }
                Append(line, Run(view, call, show));
                line.insert(line.end(), {Step::Until(Hunts(mHunter.mId), kCallAtMost), Step::Hold(0, looks)});
                line.erase(line.end() - (looks == 0 ? 1 : 0), line.end());
                Append(line, Run(view, show, hides[0]));
                line.push_back(Step::Until(Dead(mMine.mId), kRunsOver));
                lines.push_back(line);
            }
        }
    }
    return lines;
}

s32 DrawOver::Cost(const Bot::NavGraph&) const
{
    return kTimesAWalk * kRoughCost;
}

// The barriers on its way there, each with the value that lets it by
static Facts BarriersBetween(const WorldView& view, const std::vector<s32>& way)
{
    Facts needs;
    for (const s32 at : way)
    {
        s32 switchId = 0;
        s32 value = 0;
        const Bot::NavEdge& edge = view.Map().Edges()[static_cast<std::size_t>(at)];
        if (edge.mClear < 0 && view.BarrierOf(edge, switchId, value) && std::find(needs.begin(), needs.end(), SwitchIs(switchId, value)) == needs.end())
        {
            needs.push_back(SwitchIs(switchId, value));
        }
    }
    return needs;
}

void DrawOver::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Hunter& hunter : view.Hunters())
    {
        for (const FloorMine& mine : view.FloorMines())
        {
            const bool walks = hunter.mCell >= 0 && mine.mCell >= 0 && !hunter.mEatsMeat && hunter.mCell != mine.mCell && view.ByWalksAlone(hunter.mCell, mine.mCell);
            const std::vector<s32> way = walks ? view.SligsWay(hunter.mCell, mine.mCell) : std::vector<s32>();
            const auto isBefore = [&](const FloorMine& other) {
                return other.mId != mine.mId && std::any_of(way.begin(), way.end(), [&](s32 at) { return view.Map().Edges()[static_cast<std::size_t>(at)].mTo == other.mCell; });
            };
            if (!way.empty() && std::none_of(view.FloorMines().begin(), view.FloorMines().end(), isBefore))
            {
                offers.Add<DrawOver>(hunter, mine, BarriersBetween(view, way));
            }
        }
    }
}

} // namespace BotCore
