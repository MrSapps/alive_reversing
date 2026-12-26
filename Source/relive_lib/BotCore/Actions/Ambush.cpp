#include "Ambush.hpp"
#include "../Hang.hpp"
#include "../Line.hpp"
#include "Defuse.hpp"
#include "Throw.hpp"
#include <algorithm>
#include <iterator>

namespace BotCore {

static const s32 kTimesAWalk = 3;         // search: dearer than a way round it, cheaper than a Lure
static const std::size_t kStandsTried = 2; // search: the nearest cells beside the bomb
static const std::size_t kHidesTried = 2;  // search: the nearest ledges to go back to
static const std::size_t kFloorOfAScreen = 40; // search: more cells than a floor has on one screen
static const s32 kABeat = 1200;           // search: the turns a Slig is given to come by
static const Bot::Gait kGaitsIn[] = {Bot::Gait::eRun, Bot::Gait::eSneak}; // (a run is heard)

std::size_t Ambush::GaitsPerWay() const
{
    return std::size(kGaitsIn);
}

// The nearest of the cells by the way from one of them
static std::vector<Cell> Nearest(const View& view, Cell from, const std::vector<Cell>& cells, std::size_t many)
{
    std::vector<std::pair<s32, Cell>> ways;
    for (const Cell cell : cells)
    {
        const s32 frames = cell == from ? 0 : view.WalkFrames(from, cell);
        if (frames >= 0)
        {
            ways.push_back({frames, cell});
        }
    }
    std::sort(ways.begin(), ways.end());
    std::vector<Cell> nearest;
    for (std::size_t i = 0; i < std::min(ways.size(), many); i++)
    {
        nearest.push_back(ways[i].second);
    }
    return nearest;
}

static void Append(Line& line, const Line& more)
{
    line.insert(line.end(), more.begin(), more.end());
}

// The cells of the floor he turns a timed bomb on from that are on the bomb's screen and on the side away from the hunter, the farthest first
static std::vector<Cell> AwayOnItsScreen(const View& view, Cell stand, Cell hunter)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const auto x = [&nodes](Cell cell) { return nodes[static_cast<std::size_t>(cell)].mX; };
    std::vector<Cell> cells = Throw::CellsOfFloor(view, stand, kFloorOfAScreen);
    cells.erase(std::remove_if(cells.begin(), cells.end(), [&](Cell cell) { return view.ScreenOfCell(cell) != view.ScreenOfCell(stand) || (x(cell) < x(stand)) != (x(stand) < x(hunter)); }), cells.end());
    std::reverse(cells.begin(), cells.end());
    cells.resize(std::min(cells.size(), kHidesTried + 1));
    return cells;
}

Lines Ambush::Do(const View& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    const auto bomb = std::find_if(view.Bombs().begin(), view.Bombs().end(), [this](const Bomb& b) { return b.mId == mBomb; });
    if (here < 0 || bomb == view.Bombs().end())
    {
        return {};
    }
    const Line dead = {Step::Until(Dead(mSlig), kABeat)};
    if (bomb->mOn)
    {
        return {dead}; // (he hangs already, and the bomb waits)
    }
    Lines lines;
    for (const Cell stand : Nearest(view, here, bomb->mStands, kStandsTried))
    {
        for (const Cell hide : mAt >= 0 ? AwayOnItsScreen(view, stand, mAt) : Nearest(view, stand, view.CellsOf({PlaceKind::eHide, mBomb}), kHidesTried))
        {
            for (const Bot::Gait gait : kGaitsIn)
            {
                Line line = WayLine(view.Map(), view.WayEdges(here, stand, gait == Bot::Gait::eRun), gait);
                Append(line, Defuse::Press(view, *bomb, stand, Armed(mBomb)));
                Append(line, WayLine(view.Map(), mAt >= 0 ? view.WayEdges(stand, hide, true) : Hang::WayTo(view, stand, hide, true), Bot::Gait::eRun));
                line.back().mHangs = mAt < 0 && line.back().mKind == Step::Kind::eEdge;
                Append(line, dead);
                lines.push_back(line);
            }
        }
    }
    return lines;
}

s32 Ambush::Cost(const Bot::NavGraph&) const
{
    return kTimesAWalk * kRoughCost;
}

void Ambush::Find(const View& view, Offers& offers)
{
    for (const Sligger& slig : view.Sligs())
    {
        for (const Bomb& bomb : view.Bombs())
        {
            const auto itsFloor = [&](Cell cell) { return view.StretchOf(cell) == view.StretchOf(slig.mFloorCell); };
            if (!bomb.mTimed && slig.mAlive && !slig.mHeld && slig.mFloorCell >= 0 && std::any_of(bomb.mStands.begin(), bomb.mStands.end(), itsFloor))
            {
                offers.Add<Ambush>(slig, bomb.mId);
            }
        }
    }
}

void Ambush::FindTimed(const View& view, Offers& offers)
{
    for (const Hunter& hunter : view.Hunters())
    {
        for (const Bomb& bomb : view.Bombs())
        {
            const auto itsFloor = [&](Cell cell) { return view.StretchOf(cell) == view.StretchOf(hunter.mCell); };
            if (bomb.mTimed && hunter.mCell >= 0 && std::any_of(bomb.mStands.begin(), bomb.mStands.end(), itsFloor))
            {
                offers.Add<Ambush>(hunter, bomb.mId);
            }
        }
    }
}

} // namespace BotCore
