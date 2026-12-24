#include "Line.hpp"
#include "Hang.hpp"
#include "PortalWay.hpp"
#include "SligPilot.hpp"

namespace BotCore {

Step Step::MoveTo(Cell cell, Bot::Gait gait)
{
    Step step;
    step.mKind = Kind::eMoveTo;
    step.mCell = cell;
    step.mGait = gait;
    return step;
}

Step Step::Face(bool left)
{
    Step step;
    step.mKind = Kind::eFace;
    step.mLeft = left;
    return step;
}

Step Step::Say(Speak what)
{
    Step step;
    step.mKind = Kind::eSay;
    step.mSpeak = what;
    return step;
}

Step Step::Press(u32 bits)
{
    Step step;
    step.mKind = Kind::ePress;
    step.mBits = bits;
    return step;
}

Step Step::Hold(u32 bits, s32 frames)
{
    Step step;
    step.mKind = Kind::eHold;
    step.mBits = bits;
    step.mFrames = frames;
    return step;
}

Step Step::HoldUntil(u32 bits, const Fact& fact, s32 maxFrames)
{
    Step step = Until(fact, maxFrames);
    step.mKind = Kind::eHoldUntil;
    step.mBits = bits;
    return step;
}

Step Step::Until(const Fact& fact, s32 maxFrames)
{
    Step step;
    step.mKind = Kind::eUntil;
    step.mFact = fact;
    step.mMaxFrames = maxFrames;
    return step;
}

Step Step::SayTo(Speak what, u32 mudId)
{
    Step step = Say(what);
    step.mHasListener = true;
    step.mListener = mudId;
    return step;
}

Step Step::Edge(s32 edgeIndex, bool runsOn)
{
    Step step;
    step.mKind = Kind::eEdge;
    step.mEdge = edgeIndex;
    step.mRunsOn = runsOn;
    return step;
}

// Every kind of edge the map has, by name. Not yet: a teleporter's lever, the beast's mount and dismount.
bool EdgeKindInLines(Bot::EdgeKind kind)
{
    switch (kind)
    {
        case Bot::EdgeKind::eWalk:
        case Bot::EdgeKind::eFall:
        case Bot::EdgeKind::eHop:
        case Bot::EdgeKind::eRunJump:
        case Bot::EdgeKind::eLift:
        case Bot::EdgeKind::eRoll:
        case Bot::EdgeKind::eHoistUp:
        case Bot::EdgeKind::eHoistDown:
        case Bot::EdgeKind::eDoor:
        case Bot::EdgeKind::eWell:
        case Bot::EdgeKind::ePortal:
            return true;
        case Bot::EdgeKind::eTeleport:
        case Bot::EdgeKind::eMount:
        case Bot::EdgeKind::eDismount:
            return false;
    }
    return false;
}

static u32 SpeakBits(Speak what)
{
    return what == Speak::eHello ? Bot::Btn::eSpeak1 : what == Speak::eFollowMe ? Bot::Btn::eSpeak2 : Bot::Btn::eSpeak3;
}

// One edge as the map's kind says, and every edge ends the same way: Until he stands in the cell the edge leads to (At(to)). A button pressed does not end
// a step, he standing on the far side does. A hoist up is HoldUntil(up): from the ledge he hangs from (AO Abe::Motion_66_LedgeHang) he pulls himself up
// only when up is held, and he comes up by himself once he has begun (Motion_64_LedgeAscend): up held any longer is the beginning of the next hoist, where
// two are above each other. The hoist, the door and the well take
// their key from the foot of the edge, where the Go before it left him: the map's edge is made for that cell and side.
std::vector<Bot::LineStep> EdgeSteps(const Bot::NavEdge& edge, const Bot::NavNode& to, const LiveFact& live)
{
    std::vector<Bot::LineStep> out;
    // A jump or a fall may end with his hands on the far ledge (up is held; on his feet nothing is pressed: the fact is looked at first), and a cell or two from
    // where the map puts it, by his pace: once he stands on that floor he walks the rest
    const Bot::LineStep pulledUp = Bot::LineStep::HoldUntil(Bot::Btn::eUp, live(ComesUpOn(edge.mTo)), kUntilCap, FactText(ComesUpOn(edge.mTo)));
    const Bot::LineStep standsThere = Bot::LineStep::Until(live(OnFloorOf(edge.mTo)), kUntilCap, FactText(OnFloorOf(edge.mTo)));
    const std::function<bool()> arrived = live(At(Who::Abe(), edge.mTo));
    const std::string name = FactText(At(Who::Abe(), edge.mTo));
    const Bot::LineStep upTo = Bot::LineStep::HoldUntil(Bot::Btn::eUp, arrived, kUntilCap, name);
    auto add = [&out](const Bot::Prim& prim) {
        Bot::LineStep step;
        step.mPrim = prim;
        out.push_back(step);
    };
    switch (edge.mKind)
    {
        case Bot::EdgeKind::eWalk:
            add(Bot::Prim::MoveTo(to.mX, Bot::Gait::eRun));
            break;
        case Bot::EdgeKind::eFall:
            add(Bot::Prim::Face(edge.mLeft));
            add(Bot::Prim::WalkOff(edge.mLeft));
            out.push_back(pulledUp);
            out.push_back(standsThere);
            add(Bot::Prim::MoveTo(to.mX, Bot::Gait::eWalk));
            break;
        case Bot::EdgeKind::eHop:
            add(Bot::Prim::Face(edge.mLeft));
            add(Bot::Prim::Press(Bot::Btn::eHop));
            out.push_back(pulledUp);
            out.push_back(standsThere);
            add(Bot::Prim::MoveTo(to.mX, Bot::Gait::eWalk));
            break;
        case Bot::EdgeKind::eHoistUp:
            out.push_back(pulledUp);
            break;
        case Bot::EdgeKind::eDoor:
        case Bot::EdgeKind::eWell:
            out.push_back(upTo);
            return out;
        case Bot::EdgeKind::eHoistDown:
            out.push_back(Bot::LineStep::HoldUntil(Bot::Btn::eDown, arrived, kUntilCap, name));
            return out;
        case Bot::EdgeKind::eRoll:
            add(Bot::Prim::MoveTo(to.mX, Bot::Gait::eRoll));
            break;
        case Bot::EdgeKind::eLift:
            add(Bot::Prim::Lift(to.mY));
            break;
        case Bot::EdgeKind::eRunJump:
            add(Bot::Prim::RunJump(edge.mX, edge.mLeft));
            out.push_back(pulledUp);
            out.push_back(standsThere);
            add(Bot::Prim::MoveTo(to.mX, Bot::Gait::eWalk));
            break;
        default:
            return out;
    }
    out.push_back(Bot::LineStep::Until(arrived, kUntilCap, name));
    return out;
}

// A drop off the end of a floor or a running jump that he runs into and out of: the way and the run key stay held until he is on his feet on the far floor
static std::vector<Bot::LineStep> RunThrough(const Bot::NavEdge& edge, const LiveFact& live)
{
    std::vector<Bot::LineStep> out;
    if (edge.mKind == Bot::EdgeKind::eRunJump)
    {
        Bot::LineStep jump;
        jump.mPrim = Bot::Prim::RunJump(edge.mX, edge.mLeft);
        jump.mPrim.mRunOut = true;
        out.push_back(jump);
    }
    const Fact lands = OnFloorOf(edge.mTo);
    out.push_back(Bot::LineStep::HoldUntil(Bot::Btn::eRun | (edge.mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight), live(lands), kUntilCap, FactText(lands)));
    return out;
}

// The line of a Slig Abe holds: the steps of its own pilot (SligPilot); the walk edges of the map are moves (it has no hop, fall or hoist: a line
// with one is none)
static bool SligSteps(Who /*who*/, const Line& line, const Bot::NavGraph& map, const LiveFact& live, std::vector<Bot::LineStep>& out)
{
    for (const Step& step : line)
    {
        Bot::LineStep ask;
        switch (step.mKind)
        {
            case Step::Kind::eUntil:
                out.push_back(Bot::LineStep::Until(live(step.mFact), step.mMaxFrames, FactText(step.mFact)));
                continue;
            case Step::Kind::eHoldUntil:
                out.push_back(Bot::LineStep::HoldUntil(step.mBits, live(step.mFact), step.mMaxFrames, FactText(step.mFact)));
                continue;
            case Step::Kind::eEdge:
            {
                const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(step.mEdge)];
                if (edge.mKind != Bot::EdgeKind::eWalk)
                {
                    return false;
                }
                ask.mDrive = SligPilot::MoveTo(map.Nodes()[static_cast<std::size_t>(edge.mTo)].mX, true);
                out.push_back(ask);
                continue;
            }
            case Step::Kind::eHold:
                ask.mPrim = Bot::Prim::Wait(step.mFrames, step.mBits);
                out.push_back(ask);
                continue;
            default:
                break;
        }
        ask.mDrive = SligPilot::DriveOf(step, step.mKind == Step::Kind::eMoveTo ? map.Nodes()[static_cast<std::size_t>(step.mCell)].mX : 0);
        if (!ask.mDrive)
        {
            return false;
        }
        out.push_back(ask);
    }
    return true;
}

static const std::size_t kStepsToItsCell = 2; // packing: a jump, a drop and a portal end with a walk to their cell and the wait until he is there

std::vector<Bot::LineStep> ToAskLine(Who who, const Line& line, const Bot::NavGraph& map, const LiveFact& live)
{
    std::vector<Bot::LineStep> out;
    if (who.mKind == Who::Kind::eSlig)
    {
        return SligSteps(who, line, map, live, out) ? out : std::vector<Bot::LineStep>{};
    }
    for (const Step& step : line)
    {
        Bot::LineStep ask;
        switch (step.mKind)
        {
            case Step::Kind::eMoveTo:
                ask.mPrim = Bot::Prim::MoveTo(map.Nodes()[static_cast<std::size_t>(step.mCell)].mX, step.mGait);
                break;
            case Step::Kind::eFace:
                ask.mPrim = Bot::Prim::Face(step.mLeft);
                break;
            case Step::Kind::eSay:
                if (step.mHasListener)
                {
                    out.push_back(Bot::LineStep::Until(live(WaitsForAWord(step.mListener)), kUntilCap));
                }
                ask.mPrim = Bot::Prim::Press(SpeakBits(step.mSpeak));
                break;
            case Step::Kind::ePress:
                ask.mPrim = Bot::Prim::Press(step.mBits);
                break;
            case Step::Kind::eHold:
                ask.mPrim = Bot::Prim::Wait(step.mFrames, step.mBits);
                break;
            case Step::Kind::eHoldUntil:
                out.push_back(Bot::LineStep::HoldUntil(step.mBits, live(step.mFact), step.mMaxFrames, FactText(step.mFact)));
                continue;
            case Step::Kind::eUntil:
                out.push_back(Bot::LineStep::Until(live(step.mFact), step.mMaxFrames));
                continue;
            case Step::Kind::eEdge:
            {
                const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(step.mEdge)];
                std::vector<Bot::LineStep> steps = step.mHangs ? Hang::Steps(edge, live) : edge.mKind == Bot::EdgeKind::ePortal ? PortalWay::Steps(map, edge, live, step.mRunsOn) : step.mRunsOn ? RunThrough(edge, live) : EdgeSteps(edge, map.Nodes()[static_cast<std::size_t>(edge.mTo)], live);
                if (step.mWalksOn && steps.size() > kStepsToItsCell)
                {
                    steps.resize(steps.size() - kStepsToItsCell);
                    steps.push_back(Bot::LineStep::Until(live(OnFloorOf(edge.mTo)), kUntilCap, FactText(OnFloorOf(edge.mTo))));
                }
                out.insert(out.end(), steps.begin(), steps.end());
                continue;
            }
        }
        out.push_back(ask);
    }
    return out;
}

} // namespace BotCore
