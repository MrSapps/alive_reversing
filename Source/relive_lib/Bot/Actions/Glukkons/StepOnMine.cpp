#include "StepOnMine.hpp"

namespace BotCore {

static const s32 kForGood = 10; // search: times dearer when it does not come again
static const s32 kWide = 3;     // search: cells a mine may take up to each side

Facts StepOnMine::ExpectedResult() const
{
    Facts changes = {Dead(mMine.mId), Changed(NumberOfGuid(mMine.mGuid))};
    const Facts spent = Spent();
    changes.insert(changes.end(), spent.begin(), spent.end());
    return changes;
}

s32 StepOnMine::Cost(const Bot::NavGraph&) const
{
    return mGlukkon.ComesAgain() ? kRoughCost : kForGood * kRoughCost;
}

// The nearest cell to each side of it that it does not lie in
std::vector<Cell> StepOnMine::Beside(const WorldView& view, const FloorMine& mine)
{
    std::vector<Cell> cells;
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    for (const s32 side : {-1, 1})
    {
        Cell cell = mine.mCell;
        for (s32 i = 0; cell >= 0 && i < kWide && nodes[static_cast<std::size_t>(cell)].mHazard; i++)
        {
            const Bot::NavNode& at = nodes[static_cast<std::size_t>(cell)];
            cell = view.Map().NodeAt(view.Map().StepX(at.mX, side, at.mHalf), at.mY, at.mHalf);
        }
        cells.insert(cells.end(), cell >= 0 && !nodes[static_cast<std::size_t>(cell)].mHazard ? 1 : 0, cell);
    }
    return cells;
}

Lines StepOnMine::InputToPerform(const WorldView& view) const
{
    Lines lines;
    for (const GlukkonWays::Way& way : GlukkonWays(view, mGlukkon.mId, view.CellOf(WhoDoes())).Nearest(Beside(view, mMine), 2))
    {
        if (view.AreTrue(way.mNeeds))
        {
            Line line = GlukkonWays::LineOf(way);
            line.insert(line.end(), {Step::HoldUntil(XOf(view, mMine.mCell) < XOf(view, way.mEnd) ? Bot::Btn::eLeft : Bot::Btn::eRight, Dead(mMine.mId)), Step::Until(HoldsNobody())});
            lines.push_back(line);
        }
    }
    return lines;
}

void StepOnMine::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Glukkon& glukkon : view.Glukkons().mAll)
    {
        const GlukkonWays ways(view, glukkon.mId, MustLive(view, glukkon) ? -1 : glukkon.mCell);
        for (const FloorMine& mine : view.FloorMines())
        {
            const GlukkonWays::Way way = mine.mCell < 0 ? GlukkonWays::Way() : ways.To(Beside(view, mine));
            if (way.mEnd >= 0)
            {
                offers.Add<StepOnMine>(glukkon, mine, way);
            }
        }
    }
}

} // namespace BotCore
