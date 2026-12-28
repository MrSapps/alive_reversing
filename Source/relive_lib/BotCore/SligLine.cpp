#include "Line.hpp"
#include "SligPilot.hpp"
#include <cstdlib>

// How the line of a Slig he holds becomes the steps the Ask plays (Abe's: Line.cpp).
namespace BotCore {

// With the cells of its level, by which the run is counted: between two screens there is a stretch with none
static std::shared_ptr<Bot::BodyStep> RunsIn(const Bot::NavGraph& map, Cell to)
{
    const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(to)];
    std::vector<s32> cells;
    for (const Bot::NavNode& node : map.Nodes())
    {
        if (node.mHalf == at.mHalf && !node.mRide && std::abs(node.mY - at.mY) < Bot::NavGraph::GridStep(at.mHalf))
        {
            cells.push_back(node.mX);
        }
    }
    return SligPilot::RunIn(at.mX, cells);
}

// The line of a Slig Abe holds: the steps of its own pilot (SligPilot); the walk edges of the map are moves, a fall and a lift its own (it has no hop or hoist: a line
// with one is none)
bool SligSteps(const Line& line, const Bot::NavGraph& map, const LiveFact& live, std::vector<Bot::LineStep>& out)
{
    bool walked = false; // the step before is a walk
    for (std::size_t i = 0; i < line.size(); i++)
    {
        const Step& step = line[i];
        walked = i > 0 && line[i - 1].mKind == Step::Kind::eMoveTo;
        Bot::LineStep ask;
        switch (step.mKind)
        {
            case Step::Kind::eUntil:
                out.push_back(Bot::LineStep::Until(live(step.mFact), step.mMaxFrames, FactText(step.mFact)));
                continue;
            case Step::Kind::eHoldUntil:
                out.push_back(Bot::LineStep::HoldUntil(step.mBits, SoOrNoLonger(step.mFact, step.mWhile, live), step.mMaxFrames, FactText(step.mFact)));
                continue;
            case Step::Kind::eEdge:
            {
                const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(step.mEdge)];
                const Bot::NavNode& to = map.Nodes()[static_cast<std::size_t>(edge.mTo)];
                if (edge.mKind == Bot::EdgeKind::eTeleport)
                {
                    // (it is gone as soon as it comes on to the plate: the walk to that cell is a part of this step)
                    walked ? out.pop_back() : void();
                    ask.mDrive = SligPilot::ByAPlate(map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mX, to.mX, to.mY);
                    out.push_back(ask);
                    continue;
                }
                if (edge.mKind == Bot::EdgeKind::eFall || edge.mKind == Bot::EdgeKind::eLift)
                {
                    ask.mDrive = SligPilot::OffOrLift(edge, to.mY);
                    out.push_back(ask);
                }
                else if (edge.mKind != Bot::EdgeKind::eWalk)
                {
                    return false;
                }
                ask.mDrive = SligPilot::MoveTo(to.mX, true);
                out.push_back(ask);
                continue;
            }
            case Step::Kind::eByItsPilot:
                out.push_back(step.mMade(live));
                continue;
            case Step::Kind::eHold:
                ask.mPrim = Bot::Prim::Wait(step.mFrames, step.mBits);
                out.push_back(ask);
                continue;
            default:
                break;
        }
        ask.mDrive = step.mWhereItEnds ? RunsIn(map, step.mCell) : SligPilot::DriveOf(step, step.mKind == Step::Kind::eMoveTo ? map.Nodes()[static_cast<std::size_t>(step.mCell)].mX : 0);
        if (!ask.mDrive)
        {
            return false;
        }
        out.push_back(ask);
    }
    return true;
}

} // namespace BotCore
