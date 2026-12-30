#include "SligOrder.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

// (within so many cells of the Glukkon a Slig walks; farther off it runs, and running it sees neither lever nor lift: Slig::Brain_ListenToGlukkon_Moving)
static const s32 kFarthest = 5; // search: the cells it is asked from; which of them do the game says

Facts SligOrder::Preconditions() const
{
    Facts needs = GlukkonErrand::Preconditions();
    needs.push_back(Fact{Dead(mSlig.mId).mKey, 0});
    needs.insert(needs.end(), mSlig.mMadeBy != 0 ? 1 : 0, SwitchIs(mSlig.mMadeBy, 1));
    needs.insert(needs.end(), mBroughtTo > 0 ? 1 : 0, IsOn(mSlig.mId, mBroughtTo));
    return needs;
}

std::vector<SligOrder::Stand> SligOrder::StandsOf(const WorldView& view)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const auto takes = [&nodes](const Bot::NavEdge& edge) {
        const Bot::NavNode& from = nodes[static_cast<std::size_t>(edge.mFrom)];
        const bool falls = edge.mKind == Bot::EdgeKind::eFall && !edge.mHung && !edge.mCrouched && edge.mWell < 0 && from.mTrapDoor < 0;
        return !from.mRide && from.StandsUp() && nodes[static_cast<std::size_t>(edge.mTo)].StandsUp() && (falls || edge.mKind == Bot::EdgeKind::eLift);
    };
    std::vector<Stand> stands;
    for (const Sligger& slig : view.Glukkons().mAll.empty() ? std::vector<Sligger>() : view.Sligs())
    {
        if (!Hears(slig))
        {
            continue;
        }
        const std::size_t first = stands.size();
        stands.push_back({slig, 0});
        const s32 its = view.Glukkons().FloorOf(CellOf(slig));
        for (std::size_t i = first; i < stands.size(); i++)
        {
            const s32 floor = view.Glukkons().FloorOf(CellOf(stands[i].mSlig));
            for (const Bot::NavEdge& edge : view.Map().Edges())
            {
                const s32 to = takes(edge) && view.Glukkons().FloorOf(edge.mFrom) == floor ? view.Glukkons().FloorOf(edge.mTo) : its;
                if (to != its && std::none_of(stands.begin() + static_cast<std::ptrdiff_t>(first), stands.end(), [to](const Stand& known) { return known.mFloor == to; }))
                {
                    stands.push_back({slig, to});
                    stands.back().mSlig.mCell = edge.mTo;
                }
            }
        }
    }
    return stands;
}

GlukkonWays::Way SligOrder::WayFrom(const WorldView& view, const Glukkon& glukkon, const Stand& stand, const std::vector<Cell>& to)
{
    GlukkonWays::Way way = GlukkonWays(view, glukkon.mId, stand.mFloor > 0 ? CellOf(stand.mSlig) : glukkon.mCell).To(to);
    way.mNeeds.insert(way.mNeeds.begin(), stand.mFloor > 0 ? 1 : 0, GlukkonOn(glukkon.mId, stand.mFloor));
    return way;
}

const Sligger& SligOrder::Now(const WorldView& view) const
{
    const auto it = std::find_if(view.Sligs().begin(), view.Sligs().end(), [this](const Sligger& slig) { return slig.mId == mSlig.mId; });
    return it == view.Sligs().end() ? mSlig : *it;
}

bool SligOrder::IsBy(const WorldView& view, s32 x, Cell slig)
{
    const s32 step = Bot::NavGraph::GridStep(view.Map().Nodes()[static_cast<std::size_t>(slig)].mHalf);
    return std::abs(XOf(view, slig) - x) <= step + step / 2; // (the cells are not quite where the lever is; what the game says of it is waited for)
}

std::vector<u32> SligOrder::MinesBefore(const WorldView& view, Cell slig, s32 x)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Bot::NavNode& its = nodes[static_cast<std::size_t>(slig)];
    std::vector<u32> before;
    for (const FloorMine& mine : view.FloorMines())
    {
        const Bot::NavNode* at = mine.mCell < 0 ? nullptr : &nodes[static_cast<std::size_t>(mine.mCell)];
        const bool between = at && at->mY == its.mY && at->mHalf == its.mHalf && std::min(its.mX, x) < at->mX && at->mX < std::max(its.mX, x);
        before.insert(before.end(), between ? 1 : 0, mine.mId);
    }
    return before;
}

std::vector<Cell> SligOrder::Beyond(const WorldView& view, s32 x, Cell slig, bool fromTheLeft)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Bot::NavNode& its = nodes[static_cast<std::size_t>(slig)];
    const s32 step = Bot::NavGraph::GridStep(its.mHalf);
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const s32 past = fromTheLeft ? nodes[i].mX - x : x - nodes[i].mX; // (before the lever itself will do: the Slig stops a cell short of it, and that is beside the lever)
        const bool stands = !nodes[i].mRide && nodes[i].StandsUp() && nodes[i].mHalf == its.mHalf && view.Map().CameraOf(nodes[i].mX, nodes[i].mY) == view.Map().CameraOf(x, its.mY);
        stands && past >= -step / 2 && past <= kFarthest * step ? cells.push_back(static_cast<Cell>(i)) : void();
    }
    return cells;
}

std::vector<Cell> SligOrder::SpeaksFrom(const WorldView& view, s32 x, Cell slig)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Bot::NavNode& its = nodes[static_cast<std::size_t>(slig)];
    std::vector<Cell> cells = Beyond(view, x, slig, its.mX < x);
    for (std::size_t i = 0; i < nodes.size() && IsBy(view, x, slig); i++)
    {
        const bool stands = !nodes[i].mRide && nodes[i].StandsUp() && nodes[i].mHalf == its.mHalf && view.Map().CameraOf(nodes[i].mX, nodes[i].mY) == view.Map().CameraOf(x, its.mY);
        const bool off = std::abs(nodes[i].mX - its.mX) >= Bot::NavGraph::GridStep(its.mHalf);
        stands && off && std::find(cells.begin(), cells.end(), static_cast<Cell>(i)) == cells.end() ? cells.push_back(static_cast<Cell>(i)) : void();
    }
    return cells;
}

Line SligOrder::CallIt(const WorldView& view, const GlukkonWays::Way& way, const Fact& stands, bool comes) const
{
    Line line = GlukkonWays::LineOf(way);
    line.insert(line.end(), {Step::Face(XOf(view, CellOf(Now(view))) < XOf(view, way.mEnd)), GlukkonPilot::Say(GlukkonWord::eHey), Step::Until(SligHears(mSlig.mId))});
    if (comes)
    {
        line.push_back(GlukkonPilot::SayUnless(GlukkonWord::eComeHere, stands)); // (one that has followed already would come on past it)
    }
    line.push_back(Step::Until(stands));
    return line;
}

Line SligOrder::LeadIt(const WorldView& view, const GlukkonWays::Way& way, const Fact& stands) const
{
    const Cell slig = CellOf(Now(view));
    if (view.ScreenOfCell(slig) == view.ScreenOfCell(way.mEnd))
    {
        return {};
    }
    const GlukkonWays::Way near = GlukkonWays(view, mGlukkon.mId, view.CellOf(WhoDoes())).To(SpeaksFrom(view, XOf(view, slig), slig));
    const GlukkonWays::Way on = GlukkonWays(view, mGlukkon.mId, near.mEnd).To({way.mEnd});
    if (near.mEnd < 0 || on.mEnd < 0 || !view.AreTrue(near.mNeeds) || !view.AreTrue(on.mNeeds))
    {
        return {};
    }
    Line line = CallIt(view, near, SligHears(mSlig.mId), false);
    line.push_back(GlukkonPilot::Say(GlukkonWord::eComeHere));
    const Line walks = GlukkonWays::LineOf(on);
    line.insert(line.end(), walks.begin(), walks.end());
    line.insert(line.end(), {Step::Face(XOf(view, near.mEnd) < XOf(view, way.mEnd)), Step::Until(stands)}); // (it hears who faces it)
    return line;
}

} // namespace BotCore
