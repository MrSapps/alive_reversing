#include "IntoWell.hpp"
#include "../../Bot/World/GameSide.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const std::size_t kCellsOfTheRun = 8; // search: in a shorter one he is not at his pace yet where the keys are to be let go, or comes out of a roll beyond it: it is walked at its end
static const s32 kSlide2 = 7;                // search: twice the cells before the well at which the keys of the run are let go. They are read every second cell and the slide is two cells long: he ends in it or a cell short and walks that one. Let go of a cell later he may go over it, and turning back costs him the well where a Scrab is behind him

bool IntoWell::FromARun(const Bot::NavGraph& map, const std::vector<s32>& edges, std::size_t well)
{
    if (!Bot::GameSide::Now().SlidesIntoAWell() || well >= edges.size() || well < kCellsOfTheRun || map.Edges()[static_cast<std::size_t>(edges[well])].mKind != Bot::EdgeKind::eWell)
    {
        return false;
    }
    const bool left = map.Edges()[static_cast<std::size_t>(edges[well - 1])].mLeft;
    return std::all_of(edges.begin() + static_cast<std::ptrdiff_t>(well - kCellsOfTheRun), edges.begin() + static_cast<std::ptrdiff_t>(well), [&](s32 at) { return map.Edges()[static_cast<std::size_t>(at)].mKind == Bot::EdgeKind::eWalk && map.Edges()[static_cast<std::size_t>(at)].mLeft == left; });
}

std::vector<Bot::LineStep> IntoWell::Steps(const Bot::NavGraph& map, const Bot::NavEdge& well, bool left, const LiveFact& live)
{
    const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(well.mFrom)];
    const Bot::NavNode& to = map.Nodes()[static_cast<std::size_t>(well.mTo)];
    const u32 way = left ? Bot::Btn::eLeft : Bot::Btn::eRight;
    const s32 letGo = at.mX + (left ? 1 : -1) * kSlide2 * Bot::NavGraph::GridStep(at.mHalf) / 2;
    const Fact comes = HeReaches(letGo, left);
    // (the slide is over when the well has him, or when he stands by it)
    const auto slid = [in = live(InWell()), stands = live(HeStands())]() { return in() || stands(); };
    // Where the slide did not end in it he walks to it from this side or from beyond. A stride decides two thirds on whether another follows (Abe::Motion_1_WalkLoop), so
    // the key is let go as soon as the one to the well's cell has begun; where that has brought him is asked only when he stands
    const u32 back = left ? Bot::Btn::eRight : Bot::Btn::eLeft;
    const s32 begun = Bot::NavGraph::GridStep(at.mHalf) - 1;
    const auto until = [&live](s32 x, bool goingLeft) { return [in = live(InWell()), at = live(HeReaches(x, goingLeft))]() { return in() || at(); }; };
    std::vector<Bot::LineStep> steps = {Bot::LineStep::HoldUntil(Bot::Btn::eRun | way, live(comes), kUntilCap, FactText(comes)), Bot::LineStep::HoldUntil(Bot::Btn::eUp, slid, kUntilCap, "slid into the well")};
    steps.push_back(Bot::LineStep::HoldUntil(way, until(at.mX + (left ? begun : -begun), left), kUntilCap, "come to the well"));
    steps.push_back(Bot::LineStep::Until(slid, kUntilCap, "stands by the well"));
    steps.push_back(Bot::LineStep::HoldUntil(back, until(at.mX + (left ? -begun : begun), !left), kUntilCap, "back to the well"));
    steps.push_back(Bot::LineStep::Until(slid, kUntilCap, "stands at the well"));
    const std::vector<Bot::LineStep> in = EdgeSteps(well, to, live);
    steps.insert(steps.end(), in.begin(), in.end());
    return steps;
}

} // namespace BotCore
