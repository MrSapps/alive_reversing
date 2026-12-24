#include "Line.hpp"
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
    step.mKind = Kind::eChant;
    step.mBits = bits;
    step.mFrames = frames;
    return step;
}

Step Step::Chant(s32 frames)
{
    return Hold(Bot::Btn::eChant, frames);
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

Step Step::Edge(s32 edgeIndex)
{
    Step step;
    step.mKind = Kind::eEdge;
    step.mEdge = edgeIndex;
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
            case Step::Kind::eChant:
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
            case Step::Kind::eChant:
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
                const std::vector<Bot::LineStep> steps = edge.mKind == Bot::EdgeKind::ePortal ? PortalWay::Steps(map, edge, live) : EdgeSteps(edge, map.Nodes()[static_cast<std::size_t>(edge.mTo)], live);
                out.insert(out.end(), steps.begin(), steps.end());
                continue;
            }
        }
        out.push_back(ask);
    }
    return out;
}

static const std::size_t kCellsOfARoll = 3; // search: shorter walks are not rolled
static const s32 kDash = 6;                  // search: turns a direction and the run key are held for a dash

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
        // down (he runs it), and one of a cell or two, which is no roll (it carries him further). Where the way begins with one that is a dash, the run key held from his
        // first step, as a MoveTo so short is only walked: he comes to a stop beyond the cell and walks back to it
        const bool onALedge = std::any_of(map.Edges().begin(), map.Edges().end(), [&edge](const Bot::NavEdge& e) { return e.mFrom == edge.mFrom && e.mKind == Bot::EdgeKind::eHoistDown; });
        const bool isShort = i + 1 - first < kCellsOfARoll;
        const bool noRoll = gait == Bot::Gait::eRoll && (onALedge || isShort);
        const Bot::Gait by = edge.mKind == Bot::EdgeKind::eRoll ? Bot::Gait::eRoll : noRoll ? Bot::Gait::eRun : gait;
        if (noRoll && isShort && first == 0 && edge.mKind == Bot::EdgeKind::eWalk)
        {
            line.push_back(Step::Face(edge.mLeft));
            line.push_back(Step::Hold(Bot::Btn::eRun | (edge.mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight), kDash));
            // (a gap right behind it: the dash carries him over that too)
            const Bot::NavEdge* gap = i + 1 < edges.size() ? &map.Edges()[static_cast<std::size_t>(edges[i + 1])] : nullptr;
            if (gap && gap->mLeft == edge.mLeft && (gap->mKind == Bot::EdgeKind::eHop || gap->mKind == Bot::EdgeKind::eRunJump))
            {
                i++;
                line.insert(line.end(), {Step::HoldUntil(Bot::Btn::eUp, ComesUpOn(gap->mTo)), Step::Until(OnFloorOf(gap->mTo)), Step::MoveTo(gap->mTo, Bot::Gait::eRun)});
                continue;
            }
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
