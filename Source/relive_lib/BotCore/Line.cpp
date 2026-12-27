#include "Line.hpp"
#include "Hang.hpp"
#include "IntoWell.hpp"
#include "PortalWay.hpp"
#include "Ride.hpp"
#include "SligPilot.hpp"
#include <algorithm>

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

Step Step::RunJump(Cell takeOff, bool left)
{
    Step step = Face(left);
    step.mKind = Kind::eRunJump;
    step.mCell = takeOff;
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

Step Step::HoldWhile(u32 bits, const Facts& facts, const Fact& until)
{
    Step step = HoldUntil(bits, until);
    step.mWhile = facts;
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

// Every kind of edge the map has, by name. Not yet: a teleporter's lever.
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
        case Bot::EdgeKind::eMount:
        case Bot::EdgeKind::eDismount:
            return true;
        case Bot::EdgeKind::eTeleport:
            return false;
    }
    return false;
}

static u32 SpeakBits(Speak what)
{
    static const u32 kKeys[] = {Bot::Btn::eSpeak1, Bot::Btn::eSpeak2, Bot::Btn::eSpeak3, Bot::Btn::eSpeak4, Bot::Btn::eSpeak6, Bot::Btn::eSpeak7}; // (as Speak)
    return kKeys[static_cast<std::size_t>(what)];
}

// A drop off the end of a floor or a running jump that he runs into and out of: the way and the run key stay held until he is on his feet on the far floor.
// A jump that comes down short leaves him with his hands on the far ledge: up is held with them, which only a hanging Abe heeds (Abe::Motion_66_LedgeHang)
static std::vector<Bot::LineStep> RunThrough(const Bot::NavEdge& edge, bool ridden, const LiveFact& live)
{
    std::vector<Bot::LineStep> out;
    u32 keys = Bot::Btn::eRun | (edge.mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight);
    if (edge.mKind == Bot::EdgeKind::eRunJump)
    {
        Bot::LineStep jump;
        jump.mPrim = RunJumpOf(edge, ridden);
        jump.mPrim.mRunOut = true;
        out.push_back(jump);
        keys |= ridden ? 0 : Bot::Btn::eUp;
    }
    const Fact lands = OnFloorOf(edge.mTo);
    if (edge.mKind != Bot::EdgeKind::eFall)
    {
        out.push_back(Bot::LineStep::HoldUntil(keys, live(lands), kUntilCap, FactText(lands)));
        return out;
    }
    // (off a floor's end at a run he may catch a ledge the map has him fall past: up only then, a run with up held is a jump)
    const auto over = [stands = live(lands), hangs = live(HangsBy(-1))]() { return stands() || hangs(); };
    out.push_back(Bot::LineStep::HoldUntil(keys, over, kUntilCap, FactText(lands)));
    out.push_back(Bot::LineStep::HoldUntil(Bot::Btn::eUp, live(ComesUpOn(edge.mTo)), kUntilCap, FactText(ComesUpOn(edge.mTo))));
    out.push_back(Bot::LineStep::Until(live(lands), kUntilCap, FactText(lands)));
    return out;
}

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
                out.push_back(Bot::LineStep::HoldUntil(step.mBits, SoOrNoLonger(step.mFact, step.mWhile, live), step.mMaxFrames, FactText(step.mFact)));
                continue;
            case Step::Kind::eEdge:
            {
                const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(step.mEdge)];
                const Bot::NavNode& to = map.Nodes()[static_cast<std::size_t>(edge.mTo)];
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

static const std::size_t kStepsToItsCell = 2; // packing: a jump, a drop and a portal end with a walk to their cell and the wait until he is there

// A walk, a run or a roll to a cell; of a roll how it begins and how it ends
static Bot::Prim MoveOf(const Step& step, const Bot::NavGraph& map)
{
    Bot::Prim move = Bot::Prim::MoveTo(map.Nodes()[static_cast<std::size_t>(step.mCell)].mX, step.mGait);
    move.mRunOut = step.mRunsOn;
    move.mEndsLow = step.mEndsLow;
    move.mRunUp = step.mRunUp >= 0 ? map.Nodes()[static_cast<std::size_t>(step.mRunUp)].mX : 0;
    return move;
}

static void AddHoldUntil(const Step& step, const Bot::NavGraph& map, const LiveFact& live, std::vector<Bot::LineStep>& out)
{
    if (step.mEdge >= 0)
    {
        Hang::RollsOff(step.mBits, map.Edges()[static_cast<std::size_t>(step.mEdge)].mTo, live, out);
        return;
    }
    out.push_back(Bot::LineStep::HoldUntil(step.mBits, live(step.mFact), step.mMaxFrames, FactText(step.mFact)));
    // (the chant's key is let go, the chant may go on: one that has begun to take over a Slig does so to its end)
    step.mBits == Bot::Btn::eChant ? out.push_back(Bot::LineStep::Until(live(ChantOver()), kUntilCap, FactText(ChantOver()))) : void();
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
                ask.mPrim = MoveOf(step, map);
                break;
            case Step::Kind::eFace:
            case Step::Kind::eRunJump:
                ask.mPrim = step.mCell < 0 ? Bot::Prim::Face(step.mLeft) : Bot::Prim::RunJump(map.Nodes()[static_cast<std::size_t>(step.mCell)].mX, step.mLeft);
                break;
            case Step::Kind::eSay:
                if (step.mHasListener)
                {
                    out.push_back(Bot::LineStep::Until(live(WaitsForAWord(step.mListener)), kUntilCap, FactText(WaitsForAWord(step.mListener))));
                }
                ask.mPrim = Bot::Prim::Press(SpeakBits(step.mSpeak));
                break;
            case Step::Kind::ePress:
                ask.mPrim = Bot::Prim::Press(step.mBits);
                break;
            case Step::Kind::eDriven: ask.mDrive = step.mDrive; break;
            case Step::Kind::eHold:
                ask.mPrim = Bot::Prim::Wait(step.mFrames, step.mBits);
                break;
            case Step::Kind::eHoldUntil:
                AddHoldUntil(step, map, live, out);
                continue;
            case Step::Kind::eUntil:
                out.push_back(Bot::LineStep::Until(live(step.mFact), step.mMaxFrames, FactText(step.mFact)));
                continue;
            case Step::Kind::eEdge:
            {
                const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(step.mEdge)];
                std::vector<Bot::LineStep> steps = Ride::Takes(map, edge) ? Ride::Steps(map, edge, live, step.mRunsOn) : Hang::LetsGo(map, edge) ? Hang::LetGoSteps(edge, live) : step.mHangs ? Hang::Steps(edge, live) : edge.mKind == Bot::EdgeKind::eWell && step.mRunsOn ? IntoWell::Steps(map, edge, step.mLeft, live) : edge.mKind == Bot::EdgeKind::ePortal ? PortalWay::Steps(map, edge, live, step.mRunsOn) : step.mRunsOn ? RunThrough(edge, map.Nodes()[static_cast<std::size_t>(edge.mTo)].mRide, live) : EdgeSteps(edge, map.Nodes()[static_cast<std::size_t>(edge.mTo)], live);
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
