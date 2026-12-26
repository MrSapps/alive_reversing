#include "Ambush.hpp"
#include "../Hang.hpp"
#include "../Line.hpp"
#include "Defuse.hpp"
#include <algorithm>
#include <iterator>

namespace BotCore {

static const s32 kTimesAWalk = 3;         // search: dearer than a way round it, cheaper than a Lure
static const std::size_t kStandsTried = 2; // search: the nearest cells beside the bomb
static const std::size_t kHidesTried = 2;  // search: the nearest ledges to go back to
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

// From his crouch by the bomb by a roll off the end of the floor and down (to get up first is to be seen), and on along the floor he comes down on as far as
// the screen goes: the blast may set off what lies below
static Line OffAndAway(const View& view, Cell bomb, Cell below)
{
    const auto x = [&view](Cell cell) { return view.Map().Nodes()[static_cast<std::size_t>(cell)].mX; };
    Cell off = below;
    for (const s32 edge : view.WayEdges(bomb, below, true))
    {
        const Cell next = view.Map().Edges()[static_cast<std::size_t>(edge)].mTo;
        off = view.StretchOf(next) == view.StretchOf(bomb) ? next : off;
    }
    const bool left = x(off) < x(bomb);
    Cell away = below;
    for (std::size_t i = 0; i < view.Map().Nodes().size(); i++)
    {
        const Cell cell = static_cast<Cell>(i);
        const bool there = !view.Map().Nodes()[i].mRide && view.StretchOf(cell) == view.StretchOf(below) && view.ScreenOfCell(cell) == view.ScreenOfCell(below);
        away = there && (left ? x(cell) < x(away) : x(cell) > x(away)) ? cell : away;
    }
    return {Step::HoldUntil(left ? Bot::Btn::eLeft : Bot::Btn::eRight, OnFloorOf(below)), Step::MoveTo(away, Bot::Gait::eRun)};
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
        for (const Cell hide : Nearest(view, stand, view.CellsOf({PlaceKind::eHide, mBomb}), kHidesTried))
        {
            for (const Bot::Gait gait : kGaitsIn)
            {
                Line line = WayLine(view.Map(), view.WayEdges(here, stand, gait == Bot::Gait::eRun), gait);
                Append(line, Defuse::Press(view, *bomb, stand, Armed(mBomb)));
                const std::vector<s32> toLedge = Hang::WayTo(view, stand, hide, true);
                Append(line, WayLine(view.Map(), toLedge, Bot::Gait::eRun));
                line.back().mHangs = line.back().mKind == Step::Kind::eEdge;
                if (toLedge.empty())
                {
                    line.pop_back(); // (he stays down)
                    Append(line, OffAndAway(view, stand, hide));
                }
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
            if (slig.mAlive && !slig.mHeld && slig.mFloorCell >= 0 && std::any_of(bomb.mStands.begin(), bomb.mStands.end(), itsFloor))
            {
                offers.Add<Ambush>(slig, bomb.mId);
            }
        }
    }
}

} // namespace BotCore
