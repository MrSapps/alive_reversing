#include "LeaveFart.hpp"
#include "../../Moves/OnFoot.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const s32 kNear = 4;         // search: cells: from farther off, or farther below, than this a cloud is not asked about
static const s32 kBack[] = {8, 14}; // search: cells he runs back
static const s32 kGoesOff = 400;    // search: turns until it has gone off (the game: 220 and the blast)

// The cell of the same floor so many cells further, or the last one there is that way before its end or a mine
static Cell Back(const WorldView& view, Cell from, bool left, s32 cells)
{
    const Bot::NavGraph& map = view.Map();
    Cell back = from;
    for (s32 i = 0; i < cells; i++)
    {
        const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(back)];
        const Cell next = map.NodeAt(at.mX + (left ? -1 : 1) * Bot::NavGraph::GridStep(at.mHalf), at.mY, at.mHalf);
        const Bot::NavNode& on = map.Nodes()[static_cast<std::size_t>(next < 0 ? back : next)];
        if (next < 0 || next == back || on.mLine != at.mLine || (on.mHazard && !view.IsGone(on.mClear)))
        {
            break;
        }
        back = next;
    }
    return back;
}

Lines LeaveFart::InputToPerform(const WorldView& view) const
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Cell here = view.CellOf(Who::Abe());
    OnFoot onFeet(view);
    std::vector<std::pair<s32, Cell>> by; // (how many cells off, the cell)
    for (std::size_t i = 0; here >= 0 && i < nodes.size(); i++)
    {
        const Bot::NavNode& n = nodes[i];
        const s32 step = Bot::NavGraph::GridStep(n.mHalf);
        const s32 off = std::abs(n.mX - mTarget.mX) / step;
        const s32 over = n.mY - mTarget.mY; // how far the thing's floor is over this one
        const bool near = std::abs(over) <= step ? off >= 1 && off <= kNear : over > 0 && over <= kNear * step && off <= kNear;
        const bool free = !n.mRide && !n.mLow && (!n.mHazard || view.IsGone(n.mClear));
        if (free && n.mHalf == mTarget.mHalf && near && (static_cast<Cell>(i) == here || onFeet.ToAny(here, {static_cast<Cell>(i)})))
        {
            by.push_back({off, static_cast<Cell>(i)});
        }
    }
    std::sort(by.rbegin(), by.rend()); // (the farthest first: he is out of it soonest)
    Lines lines;
    for (const auto& [off, cell] : by)
    {
        const bool left = nodes[static_cast<std::size_t>(cell)].mX < mTarget.mX;
        for (const s32 cells : kBack)
        {
            Line line = cell == here ? Line() : WayLine(view.Map(), view.WayEdges(here, cell), Bot::Gait::eRun);
            line.push_back(Step::Press(Bot::Btn::eFartOrRoll));
            line.push_back(Step::MoveTo(Back(view, cell, left, cells), Bot::Gait::eRun));
            line.push_back(Step::Until(Dead(mTarget.mId), kGoesOff));
            lines.push_back(line);
        }
    }
    return lines;
}

// Each thing on a floor of his scale, where he has a brew or a machine gives one
void LeaveFart::Find(const WorldView& view, PossibleActions& offers)
{
    const std::vector<Brewer>& brewers = view.Air().mBrewers;
    if (!view.IsTrue(HasBrew()) && std::none_of(brewers.begin(), brewers.end(), [](const Brewer& brewer) { return brewer.mLeft > 0 && !brewer.mStands.empty(); }))
    {
        return;
    }
    for (const AirTarget& target : view.Air().mTargets)
    {
        if (target.mLies || target.mSlig)
        {
            offers.Add<LeaveFart>(target);
        }
    }
}

} // namespace BotCore
