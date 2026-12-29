#include "SligOrder.hpp"
#include <cstdlib>

namespace BotCore {

// (within so many cells of the Glukkon a Slig walks; farther off it runs, and running it sees neither lever nor lift: Slig::Brain_ListenToGlukkon_Moving)
static const s32 kNearest = 2;  // search: nearer than that it stands in the way of who is to come there
static const s32 kFarthest = 5; // search: the cells it is asked from; which of them do the game says

Facts SligOrder::Preconditions() const
{
    Facts needs = GlukkonErrand::Preconditions();
    needs.push_back(Fact{Dead(mSlig.mId).mKey, 0});
    needs.insert(needs.end(), mSlig.mMadeBy != 0 ? 1 : 0, SwitchIs(mSlig.mMadeBy, 1));
    return needs;
}

const Sligger& SligOrder::Now(const WorldView& view) const
{
    const auto it = std::find_if(view.Sligs().begin(), view.Sligs().end(), [this](const Sligger& slig) { return slig.mId == mSlig.mId; });
    return it == view.Sligs().end() ? mSlig : *it;
}

bool SligOrder::IsBy(const WorldView& view, s32 x, Cell slig)
{
    return std::abs(XOf(view, slig) - x) <= Bot::NavGraph::GridStep(view.Map().Nodes()[static_cast<std::size_t>(slig)].mHalf);
}

std::vector<Cell> SligOrder::SpeaksFrom(const WorldView& view, s32 x, Cell slig)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Bot::NavNode& its = nodes[static_cast<std::size_t>(slig)];
    const s32 step = Bot::NavGraph::GridStep(its.mHalf);
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const bool beyond = (nodes[i].mX > x) == (its.mX < x) && std::abs(nodes[i].mX - x) >= kNearest * step && std::abs(nodes[i].mX - x) <= kFarthest * step;
        const bool stands = !nodes[i].mRide && !nodes[i].mLow && nodes[i].mHalf == its.mHalf && view.Map().CameraOf(nodes[i].mX, nodes[i].mY) == view.Map().CameraOf(x, its.mY);
        if (stands && (beyond || (IsBy(view, x, slig) && std::abs(nodes[i].mX - its.mX) >= step)))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

Line SligOrder::CallIt(const WorldView& view, const GlukkonWays::Way& way, const Fact& stands, bool comes) const
{
    Line line = GlukkonWays::LineOf(way);
    line.insert(line.end(), {Step::Face(XOf(view, CellOf(Now(view))) < XOf(view, way.mEnd)), GlukkonPilot::Say(GlukkonWord::eHey), Step::Until(SligHears(mSlig.mId))});
    if (comes)
    {
        line.push_back(GlukkonPilot::Say(GlukkonWord::eComeHere));
    }
    line.push_back(Step::Until(stands));
    return line;
}

} // namespace BotCore
