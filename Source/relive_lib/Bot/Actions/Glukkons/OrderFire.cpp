#include "OrderFire.hpp"
#include <cstdlib>

namespace BotCore {

static const std::size_t kCells = 3; // search: cells it speaks from

// The cells of the Slig's screen on the target's side of it, above or below the line of fire
std::vector<Cell> OrderFire::From(const WorldView& view, Cell slig, Cell target)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Bot::NavNode& its = nodes[static_cast<std::size_t>(slig)];
    const bool left = nodes[static_cast<std::size_t>(target)].mX < its.mX;
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const bool side = nodes[i].mX != its.mX && (nodes[i].mX < its.mX) == left;
        const bool past = std::abs(nodes[i].mY - its.mY) > 2 * Bot::NavGraph::GridStep(its.mHalf);
        if (side && past && !nodes[i].mRide && nodes[i].StandsUp() && nodes[i].mHalf == its.mHalf && view.ScreenOfCell(static_cast<Cell>(i)) == view.ScreenOfCell(slig))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

Lines OrderFire::InputToPerform(const WorldView& view) const
{
    const Cell slig = CellOf(Now(view));
    Lines lines;
    for (const GlukkonWays::Way& way : slig < 0 ? std::vector<GlukkonWays::Way>() : GlukkonWays(view, mGlukkon.mId, view.CellOf(WhoDoes())).Nearest(From(view, slig, mAt), kCells))
    {
        if (view.AreTrue(way.mNeeds))
        {
            Line line = CallIt(view, way, SligHears(mSlig.mId), false);
            line.insert(line.end(), {GlukkonPilot::Say(GlukkonWord::eKillEm), Step::Until(Dead(mTarget))});
            lines.push_back(line);
        }
    }
    return lines;
}

void OrderFire::Find(const WorldView& view, PossibleActions& offers)
{
    struct Target final
    {
        u32 mId;
        u32 mStopKey;
        Cell mCell;
    };
    std::vector<Target> targets;
    for (const Sligger& slig : view.Glukkons().mAll.empty() ? std::vector<Sligger>() : view.Sligs())
    {
        slig.mAlive && CellOf(slig) >= 0 ? targets.push_back({slig.mId, slig.StopperKey(), CellOf(slig)}) : void();
    }
    for (const Hunter& hunter : view.Glukkons().mAll.empty() ? std::vector<Hunter>() : view.Hunters())
    {
        hunter.mCell >= 0 ? targets.push_back({hunter.mId, NumberOfGuid(hunter.mGuid), hunter.mCell}) : void();
    }
    for (const Glukkon& glukkon : view.Glukkons().mAll)
    {
        const GlukkonWays ways(view, glukkon.mId, glukkon.mCell);
        for (const Sligger& slig : view.Sligs())
        {
            for (const Target& target : Hears(slig) ? targets : std::vector<Target>())
            {
                const bool level = target.mId != slig.mId && view.Glukkons().FloorOf(target.mCell) == view.Glukkons().FloorOf(CellOf(slig)) && view.ScreenOfCell(target.mCell) == view.ScreenOfCell(CellOf(slig));
                const GlukkonWays::Way way = level ? ways.To(From(view, CellOf(slig), target.mCell)) : GlukkonWays::Way();
                if (way.mEnd >= 0)
                {
                    offers.Add<OrderFire>(glukkon, Stand{slig, 0}, target.mId, target.mStopKey, target.mCell, way);
                }
            }
        }
    }
}

} // namespace BotCore
