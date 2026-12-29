#include "Crush.hpp"
#include "../Items/Throw.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const s32 kTimesAWalk = 5;         // search: dearer than a Lure
static const std::size_t kCellsIn = 12;   // search: the cells of its floor about it that he goes in to, every other one
static const std::size_t kCellsFrom = 3;  // search: (a ball) the cells beyond its switch the meat is thrown from, the nearest to it first
static const s32 kRollsOver = 300;        // search: (a ball) turns until the switch is trodden on, and then until it has rolled over who came for the meat

static void Append(Line& line, const Line& more)
{
    line.insert(line.end(), more.begin(), more.end());
}

// Where a way leaves the screen of a cell: its first edge that ends on another one, a cell short of it (the last cell of a screen is the next one's first
// to the game)
static std::vector<s32>::const_iterator OffTheScreen(const WorldView& view, const std::vector<s32>& way, Cell of)
{
    auto leaves = std::find_if(way.begin(), way.end(), [&](s32 edge) { return view.ScreenOfCell(view.Map().Edges()[static_cast<std::size_t>(edge)].mTo) != view.ScreenOfCell(of); });
    return leaves != way.end() && leaves != way.begin() ? leaves - 1 : leaves;
}

// It eats, and no other of its kind is on its screen: two of them hunt, one alone only follows
bool Crush::OnlyFollows(const WorldView& view) const
{
    return mHunter.mEatsMeat && !view.IsTrue(Hunts(mHunter.mId)) && std::none_of(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& other) {
               return other.mId != mHunter.mId && other.mEatsMeat && other.mCell >= 0 && view.ScreenOfCell(other.mCell) == view.ScreenOfCell(mHunter.mCell);
           });
}

// In to that cell at a run and back over the switch: at a run, or at a walk to the farthest cell of the switch's screen beyond it
Line Crush::Drawn(const WorldView& view, Cell in, Back how) const
{
    const Bot::NavGraph& map = view.Map();
    const auto off = [&](Cell cell) { return std::abs(map.Nodes()[static_cast<std::size_t>(cell)].mX - map.Nodes()[static_cast<std::size_t>(mPlate.mOn)].mX); };
    const Bot::Gait gait = how == Back::eWalked ? Bot::Gait::eWalk : Bot::Gait::eRun;
    const auto far = std::max_element(mPlate.mFrom.begin(), mPlate.mFrom.end(), [&off](Cell a, Cell b) { return off(a) < off(b); });
    Line line = WayLine(map, view.WayEdges(view.CellOf(Who::Abe()), in, true), Bot::Gait::eRun);
    const std::vector<s32> back = view.WayEdges(in, how == Back::eWalked && far != mPlate.mFrom.end() ? *far : mPlate.mBeyond, how != Back::eWalked);
    auto leaves = back.begin();
    if (how == Back::eChased)
    {
        leaves = OffTheScreen(view, back, in);
        if (leaves == back.end())
        {
            return {}; // (the switch is on its screen: there is no edge to stand by)
        }
        Append(line, WayLine(map, std::vector<s32>(back.begin(), leaves), gait));
        line.push_back(Step::Until(Hunts(mHunter.mId)));
    }
    Append(line, WayLine(map, std::vector<s32>(leaves, back.end()), gait));
    line.push_back(Step::Until(Dead(mHunter.mId)));
    return line;
}

Facts Crush::ExpectedResult() const
{
    Facts changes = {Dead(mHunter.mId), Changed(NumberOfGuid(mHunter.mGuid))};
    if (mPlate.mPlugs != 0)
    {
        changes.push_back(Changed(mPlate.mPlugs));
    }
    if (mPlate.mBall != 0 && mLast)
    {
        changes.push_back(Thrown(Throwing::eCarries, false));
    }
    return changes;
}

// From the floor of another level he stands on: at a run to a cell beyond the switch on its screen, the meat thrown to the ball's side each way the game has
// him throw, and at a run back to where he was, until the hunter is dead and the ball lies. Where the meat comes to rest and who goes over the switch for it
// the game says
Lines Crush::Fed(const WorldView& view) const
{
    Lines lines;
    const Cell here = view.CellOf(Who::Abe());
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const bool left = nodes[static_cast<std::size_t>(mPlate.mBefore)].mX < nodes[static_cast<std::size_t>(mPlate.mOn)].mX;
    const u32 ahead = left ? Bot::Btn::eLeft : Bot::Btn::eRight;
    std::vector<Cell> from = mPlate.mFrom;
    std::sort(from.begin(), from.end(), [&](Cell a, Cell b) { return view.WalkFrames(a, mPlate.mOn) < view.WalkFrames(b, mPlate.mOn); });
    for (std::size_t i = 0; view.IsTrue(In(Who::Abe(), {PlaceKind::eThrowFrom, mPlate.mBall})) && i < from.size() && i < kCellsFrom; i++)
    {
        for (const u32 aim : {static_cast<u32>(Bot::Btn::eDown), ahead, static_cast<u32>(Bot::Btn::eUp)})
        {
            Line line = WayLine(view.Map(), view.WayEdges(here, from[i], true), Bot::Gait::eRun);
            line.insert(line.end(), {Step::Face(left), Step::Hold(Bot::Btn::eThrow, 1), Step::HoldUntil(Bot::Btn::eThrow | aim, Thrown(Throwing::eLetsGo))});
            // (the switch is gone with its screen, as all of a screen is: he is on it until it is trodden on, at the edge)
            const std::vector<s32> back = view.WayEdges(from[i], here, true);
            const auto leaves = OffTheScreen(view, back, mPlate.mOn);
            Append(line, WayLine(view.Map(), std::vector<s32>(back.begin(), leaves), Bot::Gait::eRun));
            line.push_back(Step::Until(SwitchIs(mPlate.mSwitch, 1), kRollsOver));
            Append(line, WayLine(view.Map(), std::vector<s32>(leaves, back.end()), Bot::Gait::eRun));
            line.insert(line.end(), {Step::Until(Dead(mHunter.mId), kRollsOver), Step::Until(Dead(mPlate.mBall))});
            lines.push_back(line);
        }
    }
    return lines;
}

Lines Crush::InputToPerform(const WorldView& view) const
{
    Lines lines;
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0 || mHunter.mCell < 0)
    {
        return {};
    }
    if (mPlate.mBall != 0)
    {
        return Fed(view);
    }
    const std::vector<Cell> about = Throw::CellsOfFloor(view, mHunter.mCell, kCellsIn);
    const s32 step = 2 * Bot::NavGraph::GridStep(view.Map().Nodes()[static_cast<std::size_t>(mHunter.mCell)].mHalf);
    for (const Back how : {OnlyFollows(view) ? Back::eWalked : Back::eChased, Back::eAtOnce})
    {
        for (const Cell in : about)
        {
            const s32 off = std::abs(view.Map().Nodes()[static_cast<std::size_t>(in)].mX - view.Map().Nodes()[static_cast<std::size_t>(mHunter.mCell)].mX);
            if (off % step != 0 || view.ScreenOfCell(in) != view.ScreenOfCell(mHunter.mCell) || (in != here && view.WalkFrames(here, in) < 0))
            {
                continue;
            }
            if (const Line line = Drawn(view, in, how); !line.empty())
            {
                lines.push_back(line);
            }
        }
    }
    // (beyond the switch already: one that is after him comes under the rocks, one that only follows him comes to rest some way from him, it may be under them)
    const s32 toBeyond = here == mPlate.mBeyond ? 0 : view.WalkFrames(here, mPlate.mBeyond);
    if (toBeyond >= 0 && toBeyond < view.WalkFrames(here, mPlate.mBefore))
    {
        Line stepOn = {Step::MoveTo(mPlate.mBeyond, Bot::Gait::eRun), Step::MoveTo(mPlate.mOn), Step::Until(Dead(mHunter.mId))};
        stepOn.erase(stepOn.begin(), stepOn.begin() + (here == mPlate.mBeyond ? 1 : 0));
        lines.insert(view.IsTrue(Hunts(mHunter.mId)) ? lines.begin() : lines.end(), stepOn);
    }
    return lines;
}

s32 Crush::Cost(const Bot::NavGraph&) const
{
    return kTimesAWalk * kRoughCost + mPlace;
}

// Whether it can come over a ball's switch at all: it eats and walks to a cell beside the switch without leaving its floor (he does not step on such a switch,
// so no way of his ends on it). How far off it is does not matter to the game: meat on the screen he is on is found from anywhere, and the ball rolls on along
// that floor. Nobody once the ball has rolled
static bool ComesOver(const WorldView& view, const Hunter& hunter, const Plate& plate)
{
    return hunter.mEatsMeat && (view.ByWalksAlone(hunter.mCell, plate.mBefore) || view.ByWalksAlone(hunter.mCell, plate.mBeyond)) && !view.IsTrue(Dead(plate.mBall));
}

void Crush::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Hunter& hunter : view.Hunters())
    {
        std::vector<std::pair<s32, std::size_t>> near; // the frames from it to the switch, the switch
        for (std::size_t i = 0; hunter.mCell >= 0 && i < view.Plates().size(); i++)
        {
            const s32 before = view.WalkFrames(hunter.mCell, view.Plates()[i].mBefore);
            const s32 beyond = view.WalkFrames(hunter.mCell, view.Plates()[i].mBeyond);
            if (view.Plates()[i].mBall != 0 ? ComesOver(view, hunter, view.Plates()[i]) : before >= 0 && (beyond < 0 || before < beyond))
            {
                near.push_back({before >= 0 ? before : beyond, i});
            }
        }
        std::sort(near.begin(), near.end());
        for (std::size_t i = 0; i < near.size(); i++)
        {
            offers.Add<Crush>(hunter, view.Plates()[near[i].second], static_cast<s32>(i), view.Carried() <= 1);
        }
    }
}

} // namespace BotCore
