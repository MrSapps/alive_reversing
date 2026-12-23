#include "WorldView.hpp"
#include "../Bot.hpp"
#include "../NavGraph.hpp"

namespace BotAe {

// What the actions of Use/, Items/, Slogs/ and Mudokons/ ask of the world

s32 SlogsSetOnHim(const World& world, s32 switchId, s32 abeX, s32 abeY)
{
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSlog && !e.mGone && e.mInputs[5] == switchId && switchId > 1 && std::abs(e.mY2 - abeY) <= 60)
        {
            return abeX >= e.CentreX() ? 1 : -1;
        }
    }
    return 0;
}

std::vector<Cell> WorldView::CellsInSwitchZone(s32 sw) const
{
    std::vector<Cell> cells;
    for (const NavFeature& f : Map().Input().mFeatures)
    {
        if (f.mKind != FeatureKind::eSwitchZone || f.mA != 0 || f.mSwitch != sw)
        {
            continue;
        }
        for (std::size_t n = 0; n < Map().Nodes().size(); n++)
        {
            const NavNode& node = Map().Nodes()[n];
            if ((f.mAnyScale || f.mHalf == node.mHalf) && !node.mHazard && node.mX >= f.mX1 && node.mX <= f.mX2 && node.mY - 5 >= f.mY1 && node.mY - 5 <= f.mY2)
            {
                cells.push_back(static_cast<Cell>(n));
            }
        }
    }
    return cells;
}

s32 WorldView::RunAwayFromSlogsOf(s32 sw) const
{
    return SlogsSetOnHim(mBot.GetWorld(), sw, Abe().mX, Abe().mY);
}

bool WorldView::WalksStraightTo(Cell cell, bool left) const
{
    std::vector<s32> way;
    if (AbeCell() < 0 || !Map().FindPath(AbeCell(), cell, mBot.EdgeCostFn(), way))
    {
        return false;
    }
    for (const s32 edge : way)
    {
        if (Map().Edges()[edge].mKind != EdgeKind::eWalk || Map().Edges()[edge].mLeft != left)
        {
            return false;
        }
    }
    return true;
}

Cell WorldView::StandCellBesideLowRock(Cell rock) const
{
    if (rock < 0 || !Map().Nodes()[rock].mLow)
    {
        return -1;
    }
    const NavNode& at = Map().Nodes()[rock];
    const s32 cell = NavGraph::GridStep(at.mHalf);
    const s32 firstSide = Abe().mX < at.mX ? -1 : 1;
    for (s32 k = 0; k < 2; k++)
    {
        const s32 side = k == 0 ? firstSide : -firstSide;
        const Cell n = Map().NodeAt(at.mX + side * cell, at.mY, at.mHalf, 12);
        if (n >= 0 && n != rock && Map().Nodes()[n].mLine == at.mLine && !Map().Nodes()[n].mHazard && std::abs(Map().Nodes()[n].mX - (at.mX + side * cell)) <= cell / 2)
        {
            return n;
        }
    }
    return -1;
}

bool WorldView::BeesAreAfterHim() const
{
    return !mBot.GetWorld().mBeesAfter.empty();
}

std::pair<s32, s32> WorldView::StretchOfFloorSlogsWaitOn(u32 slog) const
{
    const Entity* thing = Find(slog);
    return thing ? std::make_pair(thing->mInputs[2], thing->mInputs[3]) : std::make_pair(0, 0);
}

} // namespace BotAe
