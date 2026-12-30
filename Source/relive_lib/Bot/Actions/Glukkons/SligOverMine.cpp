#include "SligOverMine.hpp"
#include <algorithm>
#include <iterator>

namespace BotCore {

static const std::size_t kCells = 3; // search: cells it speaks from
static const s32 kWalks = 200;       // search: turns the Slig has to come to the mine

Facts SligOverMine::Preconditions() const
{
    Facts needs = SligOrder::Preconditions();
    std::transform(mBefore.begin(), mBefore.end(), std::back_inserter(needs), [](u32 mine) { return Dead(mine); });
    return needs;
}

// The cells of the mine's floor and screen on its other side from the Slig, that no mine lies in
std::vector<Cell> SligOverMine::Behind(const WorldView& view, const FloorMine& mine, Cell slig)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Bot::NavNode& at = nodes[static_cast<std::size_t>(mine.mCell)];
    const bool left = nodes[static_cast<std::size_t>(slig)].mX > at.mX;
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const Bot::NavNode& node = nodes[i];
        const bool there = !node.mRide && node.StandsUp() && !node.mHazard && node.mY == at.mY && node.mHalf == at.mHalf && view.ScreenOfCell(static_cast<Cell>(i)) == view.ScreenOfCell(mine.mCell);
        there && node.mX != at.mX && (node.mX < at.mX) == left ? cells.push_back(static_cast<Cell>(i)) : void();
    }
    return cells;
}

Lines SligOverMine::InputToPerform(const WorldView& view) const
{
    const Cell slig = CellOf(Now(view));
    Lines lines;
    for (const GlukkonWays::Way& way : slig < 0 ? std::vector<GlukkonWays::Way>() : GlukkonWays(view, mGlukkon.mId, view.CellOf(WhoDoes())).Nearest(Behind(view, mMine, slig), kCells))
    {
        if (view.AreTrue(way.mNeeds))
        {
            Line line = CallIt(view, way, SligHears(mSlig.mId), false);
            line.push_back(GlukkonPilot::SayUntil(GlukkonWord::eComeHere, Dead(mMine.mId), kWalks));
            // (the next one can be called once this one is gone: until then nobody comes, whatever it shouts)
            line.insert(line.end(), mSlig.mLetOutBy > 1 ? 1 : 0, Step::Until(SwitchIs(mSlig.mLetOutBy, 0)));
            lines.push_back(line);
        }
    }
    return lines;
}

void SligOverMine::Find(const WorldView& view, PossibleActions& offers)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    for (const Glukkon& glukkon : view.Glukkons().mAll)
    {
        for (const Stand& slig : view.FloorMines().empty() ? std::vector<Stand>() : StandsOf(view))
        {
            const Bot::NavNode& its = nodes[static_cast<std::size_t>(CellOf(slig.mSlig))];
            for (const FloorMine& mine : view.FloorMines())
            {
                const bool level = mine.mCell >= 0 && nodes[static_cast<std::size_t>(mine.mCell)].mY == its.mY && nodes[static_cast<std::size_t>(mine.mCell)].mHalf == its.mHalf && view.ScreenOfCell(mine.mCell) == view.ScreenOfCell(CellOf(slig.mSlig));
                const GlukkonWays::Way way = level ? WayFrom(view, glukkon, slig, Behind(view, mine, CellOf(slig.mSlig))) : GlukkonWays::Way();
                std::vector<u32> before;
                for (const FloorMine& other : way.mEnd >= 0 ? view.FloorMines() : std::vector<FloorMine>())
                {
                    const s32 x = other.mCell < 0 ? its.mX : nodes[static_cast<std::size_t>(other.mCell)].mX;
                    const s32 to = nodes[static_cast<std::size_t>(mine.mCell)].mX;
                    const bool between = other.mCell >= 0 && nodes[static_cast<std::size_t>(other.mCell)].mY == its.mY && std::min(its.mX, to) < x && x < std::max(its.mX, to);
                    before.insert(before.end(), between ? 1 : 0, other.mId);
                }
                if (way.mEnd >= 0)
                {
                    offers.Add<SligOverMine>(glukkon, slig, mine, before, way);
                }
            }
        }
    }
}

} // namespace BotCore
