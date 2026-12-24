#include "Line.hpp"
#include <algorithm>

// The map's way as the steps of a line, by one gait.
namespace BotCore {

static const std::size_t kCellsOfARoll = 3; // search: shorter walks are not rolled
static const std::size_t kCellsOfARunUp = 40; // search: the jump's own run-up gives up after 200 turns
static const s32 kDash = 6;                  // search: turns a direction and the run key are held for a dash

// He runs from his first step (a MoveTo so short is only walked). True when there is a gap right behind it that the dash carries him over too: then the line goes
// on from its far side
static bool Dash(Line& line, const Bot::NavGraph& map, const Bot::NavEdge& walk, s32 next)
{
    line.push_back(Step::Face(walk.mLeft));
    line.push_back(Step::Hold(Bot::Btn::eRun | (walk.mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight), kDash));
    const Bot::NavEdge* gap = next >= 0 ? &map.Edges()[static_cast<std::size_t>(next)] : nullptr;
    if (!gap || gap->mLeft != walk.mLeft || (gap->mKind != Bot::EdgeKind::eHop && gap->mKind != Bot::EdgeKind::eRunJump))
    {
        return false;
    }
    line.insert(line.end(), {Step::HoldUntil(Bot::Btn::eUp, ComesUpOn(gap->mTo)), Step::Until(OnFloorOf(gap->mTo)), Step::MoveTo(gap->mTo, Bot::Gait::eRun)});
    return true;
}

// The edges of one floor in a row are ONE move by the gait, as far as the last of them; the edges of another kind are taken as the map says
Line WayLine(const Bot::NavGraph& map, const std::vector<s32>& edges, Bot::Gait gait)
{
    Line line;
    for (std::size_t i = 0; i < edges.size(); i++)
    {
        const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(edges[i])];
        if (edge.mKind != Bot::EdgeKind::eWalk && edge.mKind != Bot::EdgeKind::eRoll)
        {
            line.push_back(Step::Edge(edges[i]));
            continue;
        }
        const std::size_t first = i;
        while (i + 1 < edges.size() && map.Edges()[static_cast<std::size_t>(edges[i + 1])].mKind == edge.mKind && map.Edges()[static_cast<std::size_t>(edges[i + 1])].mLeft == edge.mLeft)
        {
            i++;
        }
        const s32 last = edges[i];
        // A stretch he can only roll (no room to stand) stays a roll; the walks are by the gait asked, but for a roll from a ledge, where to crouch is to climb
        // down (he runs it), and one of a cell or two, which is no roll (it carries him further). Where the way begins with one that is a dash (above)
        const bool onALedge = std::any_of(map.Edges().begin(), map.Edges().end(), [&edge](const Bot::NavEdge& e) { return e.mFrom == edge.mFrom && e.mKind == Bot::EdgeKind::eHoistDown; });
        const bool isShort = i + 1 - first < kCellsOfARoll;
        const bool noRoll = gait == Bot::Gait::eRoll && (onALedge || isShort);
        const Bot::Gait by = edge.mKind == Bot::EdgeKind::eRoll ? Bot::Gait::eRoll : noRoll ? Bot::Gait::eRun : gait;
        if (noRoll && isShort && first == 0 && edge.mKind == Bot::EdgeKind::eWalk && Dash(line, map, edge, i + 1 < edges.size() ? edges[i + 1] : -1))
        {
            i++;
            continue;
        }
        const Bot::NavEdge* next = i + 1 < edges.size() ? &map.Edges()[static_cast<std::size_t>(edges[i + 1])] : nullptr;
        if (by == Bot::Gait::eRun && next && next->mKind == Bot::EdgeKind::eRunJump && next->mLeft == edge.mLeft && i + 1 - first <= kCellsOfARunUp)
        {
            continue; // (the jump is run up to from where he stands: a stop before it costs a second, and whoever is behind him has him)
        }
        line.push_back(Step::MoveTo(map.Edges()[static_cast<std::size_t>(last)].mTo, by));
        const bool goesOn = i + 1 < edges.size() && !map.Nodes()[static_cast<std::size_t>(map.Edges()[static_cast<std::size_t>(last)].mTo)].mLow;
        if (by == Bot::Gait::eRoll && (edge.mKind == Bot::EdgeKind::eWalk || goesOn))
        {
            line.push_back(Step::Press(Bot::Btn::eUp)); // (a roll ends crouched: what comes next begins on his feet)
        }
    }
    return line;
}

} // namespace BotCore
