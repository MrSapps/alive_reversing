#include "OrderAlong.hpp"
#include <cstdlib>
#include <set>

namespace BotCore {

static const std::size_t kCells = 3; // search: cells it speaks from
static const s32 kOutOfItsWay = 3;   // search: cells beyond where it comes down itself, so that the Slig goes on over the end
static const s32 kFarthest = 5;      // search: farther off than that the Slig runs

Lines OrderAlong::InputToPerform(const WorldView& view) const
{
    const Bot::NavEdge& edge = view.Map().Edges()[static_cast<std::size_t>(mEdge)];
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Bot::NavNode& lands = nodes[static_cast<std::size_t>(edge.mTo)];
    const Cell slig = CellOf(Now(view));
    std::vector<Cell> beyond;
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const s32 cells = std::abs(nodes[i].mX - lands.mX) / Bot::NavGraph::GridStep(lands.mHalf);
        cells >= kOutOfItsWay && cells <= kFarthest && !nodes[i].mRide && nodes[i].StandsUp() && view.Glukkons().FloorOf(static_cast<Cell>(i)) == mTo ? beyond.push_back(static_cast<Cell>(i)) : void();
    }
    Lines lines;
    for (const GlukkonWays::Way& way : slig < 0 ? std::vector<GlukkonWays::Way>() : GlukkonWays(view, mGlukkon.mId, view.CellOf(WhoDoes())).Nearest(SpeaksFrom(view, XOf(view, slig), slig), kCells))
    {
        for (const GlukkonWays::Way& off : view.AreTrue(way.mNeeds) ? GlukkonWays(view, mGlukkon.mId, edge.mTo).Nearest(beyond, kCells) : std::vector<GlukkonWays::Way>())
        {
            Line line = CallIt(view, way, SligHears(mSlig.mId), false);
            line.push_back(GlukkonPilot::Say(GlukkonWord::eComeHere));
            line.insert(line.end(), {Step::MoveTo(edge.mFrom), Step::Edge(mEdge)});
            const Line on = GlukkonWays::LineOf(off);
            line.insert(line.end(), on.begin(), on.end());
            line.insert(line.end(), {Step::Face(XOf(view, edge.mFrom) < XOf(view, off.mEnd)), Step::Until(IsOn(mSlig.mId, mTo))});
            lines.push_back(line);
        }
    }
    return lines;
}

void OrderAlong::Find(const WorldView& view, PossibleActions& offers)
{
    const std::vector<Bot::NavEdge>& edges = view.Map().Edges();
    const std::vector<Stand> stands = StandsOf(view);
    for (const Glukkon& glukkon : view.Glukkons().mAll)
    {
        for (std::size_t i = 0; i < edges.size() && !stands.empty(); i++)
        {
            const bool falls = edges[i].mKind == Bot::EdgeKind::eFall && !edges[i].mHung && !edges[i].mCrouched && edges[i].mWell < 0 && view.Map().Nodes()[static_cast<std::size_t>(edges[i].mFrom)].mTrapDoor < 0;
            for (const Stand& slig : falls ? stands : std::vector<Stand>())
            {
                const bool level = view.Glukkons().FloorOf(CellOf(slig.mSlig)) == view.Glukkons().FloorOf(edges[i].mFrom);
                const GlukkonWays::Way way = level ? WayFrom(view, glukkon, slig, {edges[i].mFrom}) : GlukkonWays::Way();
                if (way.mEnd >= 0)
                {
                    offers.Add<OrderAlong>(glukkon, slig, static_cast<s32>(i), view.Glukkons().FloorOf(edges[i].mTo), way);
                }
            }
        }
    }
}

} // namespace BotCore
