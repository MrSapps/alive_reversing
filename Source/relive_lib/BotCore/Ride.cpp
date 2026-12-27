#include "Ride.hpp"

namespace BotCore {

Cell Ride::Under(const Bot::NavGraph& map, s32 x, s32 y, bool half)
{
    for (const s32 side : {0, -1, 1})
    {
        const Cell cell = map.NodeAt(x + side * Bot::NavGraph::GridStep(half), y, half);
        if (cell >= 0 && map.Nodes()[static_cast<std::size_t>(cell)].mTwin >= 0)
        {
            return cell;
        }
    }
    return map.NodeAt(x, y, half);
}

Cell Ride::CellOf(const Bot::NavGraph& map, const Bot::AbeState& abe)
{
    // (getting on or off he is in neither cell: the game has him on the beast until he stands beside it)
    const bool nowhere = !abe.mValid || abe.mThrough == Bot::Through::eMount || abe.mThrough == Bot::Through::eMineCar;
    const Cell foot = nowhere ? -1 : abe.mRiding && abe.mOnGround ? Under(map, abe.mX, abe.mY, abe.mHalfScale) : map.NodeAt(abe.mX, abe.mY, abe.mHalfScale);
    return foot >= 0 && abe.mRiding ? map.Nodes()[static_cast<std::size_t>(foot)].mTwin : foot;
}

bool Ride::Takes(const Bot::NavGraph& map, const Bot::NavEdge& edge)
{
    const bool ridden = map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mRide;
    return edge.mKind == Bot::EdgeKind::eMount || edge.mKind == Bot::EdgeKind::eDismount || (edge.mKind == Bot::EdgeKind::eLift && ridden);
}

static Bot::LineStep Key(const Bot::Prim& prim)
{
    Bot::LineStep step;
    step.mPrim = prim;
    return step;
}

// On, from the cell on foot: when it stands on his screen he calls it (the key is held only while it is not where he stands), and the action key
// (Abe::HandleDoAction: it gets him on before anything else; the up key does too, but on a lift's platform up is the rope's)
static void GetOn(Cell foot, Cell riding, const LiveFact& live, std::vector<Bot::LineStep>& out)
{
    out.push_back(Bot::LineStep::Until(live(BeastBy()), kUntilCap, FactText(BeastBy())));
    out.push_back(Bot::LineStep::HoldUntil(Bot::Btn::eSpeak2, live(BeastIn(foot)), kUntilCap, FactText(BeastIn(foot))));
    out.push_back(Key(Bot::Prim::Press(Bot::Btn::eAction)));
    out.push_back(Bot::LineStep::Until(live(At(Who::Abe(), riding)), kUntilCap, FactText(At(Who::Abe(), riding))));
}

// Off: to the cell's own place first (a line that begins as it walks would have it stop a cell on), and down once it stands
static void GetOff(Cell foot, s32 x, const LiveFact& live, std::vector<Bot::LineStep>& out)
{
    out.push_back(Key(Bot::Prim::MoveTo(x, Bot::Gait::eWalk)));
    out.push_back(Bot::LineStep::Until(live(RidesStill()), kUntilCap, FactText(RidesStill())));
    out.push_back(Key(Bot::Prim::Press(Bot::Btn::eDown)));
    out.push_back(Bot::LineStep::Until(live(At(Who::Abe(), foot)), kUntilCap, FactText(At(Who::Abe(), foot))));
}

std::vector<Bot::LineStep> Ride::Steps(const Bot::NavGraph& map, const Bot::NavEdge& edge, const LiveFact& live, bool staysOff)
{
    std::vector<Bot::LineStep> out;
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const Bot::NavNode& to = map.Nodes()[static_cast<std::size_t>(edge.mTo)];
    switch (edge.mKind)
    {
        case Bot::EdgeKind::eMount:
            GetOn(edge.mFrom, edge.mTo, live, out);
            break;
        case Bot::EdgeKind::eDismount:
            GetOff(edge.mTo, to.mX, live, out);
            // (by itself it follows him, over a floor's end too)
            map.Input().mRide ? out.push_back(Bot::LineStep::HoldUntil(Bot::Btn::eSpeak3, live(BeastStays()), kUntilCap, FactText(BeastStays()))) : void();
            break;
        default:
            // (a lift: the beast stands on the platform while he works it, and goes with it)
            GetOff(from.mTwin, from.mX, live, out);
            out.push_back(Key(Bot::Prim::Lift(to.mY)));
            out.push_back(Bot::LineStep::Until(live(At(Who::Abe(), to.mTwin)), kUntilCap, FactText(At(Who::Abe(), to.mTwin))));
            !staysOff ? GetOn(to.mTwin, edge.mTo, live, out) : void();
            break;
    }
    return out;
}

} // namespace BotCore
