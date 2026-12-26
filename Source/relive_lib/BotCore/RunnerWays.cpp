#include "Runner.hpp"
#include "Hang.hpp"
#include <algorithm>

// A way whose starts all failed gives way to another one: the jumps and drops of it a try died in cost more from now on, so that the map's cheapest way
// is one round them. Only the order: with no other way it is the same way again, and an edge costs what it did once what stopped him there has changed.
namespace BotCore {

static const std::size_t kNamesShown = 60; // packing: enough of the edges for the log

// He came to his end in the edge itself, not on the run-up to it (a jump's own step begins where he stands, which may be screens away). A jump that comes down
// short or long ends past its far cell: the side the run-up is not on is open
static bool DiedIn(const Bot::NavGraph& map, const Bot::NavEdge& edge, const Bot::Answer::Stop& stop)
{
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const Bot::NavNode& to = map.Nodes()[static_cast<std::size_t>(edge.mTo)];
    const s32 step = Bot::NavGraph::GridStep(from.mHalf);
    if (edge.mKind != Bot::EdgeKind::eRunJump)
    {
        return true;
    }
    const bool past = edge.mLeft ? stop.mX < from.mX - step : stop.mX > from.mX + step;
    return past || (stop.mX >= std::min(from.mX, to.mX) - step && stop.mX <= std::max(from.mX, to.mX) + step);
}

// The same jump: over the same gap from the same floor to the same, whatever cell of it he begins from or comes down in (the map has one for each).
// On one floor there is no gap: what a jump there clears is a matter of where it takes off (a row of mines), so only those from the same spot are the same
static bool SameJump(const Bot::NavGraph& map, const Bot::NavEdge& a, const Bot::NavEdge& b)
{
    const auto line = [&map](s32 cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mLine; };
    const bool jumps = (a.mKind == Bot::EdgeKind::eRunJump || a.mKind == Bot::EdgeKind::eHop) && (line(a.mFrom) != line(a.mTo) || a.mX == b.mX);
    return jumps && b.mKind == a.mKind && a.mLeft == b.mLeft && line(a.mFrom) == line(b.mFrom) && line(a.mTo) == line(b.mTo);
}

// One that hunts him on its floor (a Scrab, a Slog, a Paramite) was the end of that try
bool Runner::ByAHunter(const View& view, const Bot::Answer::Stop& stop)
{
    return std::any_of(view.Hunters().begin(), view.Hunters().end(), [&stop](const Hunter& hunter) { return hunter.mGuid == stop.mByTlv; });
}

// The edges of the line the failed tries were in the middle of (a stop names its step of the ask's line, which has several for an edge)
void Runner::NoteDyingEdges(const Action& action, const View& view, const Bot::Answer& answer)
{
    const Lines lines = action.Do(view);
    if (action.WhoDoes().mKind != Who::Kind::eAbe || mVariant >= lines.size())
    {
        return;
    }
    const LiveFact none = [](const Fact&) { return []() { return false; }; };
    s32 begins = static_cast<s32>(ToAskLine(action.WhoDoes(), Hang::PullUp(view, action.WhoDoes()), view.Map(), none).size());
    Cell stood = view.CellOf(action.WhoDoes()); // the cell that floor began in for him
    s32 floor = begins; // where the floor before this jump or climb began: a hunter that has him on it has him on the way to that, and another leaves the floor elsewhere
    for (const BotCore::Step& step : lines[mVariant])
    {
        const s32 ends = begins + static_cast<s32>(ToAskLine(action.WhoDoes(), {step}, view.Map(), none).size());
        const bool edge = step.mKind == BotCore::Step::Kind::eEdge;
        for (const Bot::Answer::Stop& stop : answer.mStops)
        {
            const bool known = std::any_of(mDearEdges.begin(), mDearEdges.end(), [&step](const DearEdge& dear) { return dear.mEdge == step.mEdge; });
            const bool onTheFloor = floor <= stop.mPrim && stop.mPrim < begins && ByAHunter(view, stop);
            // (birds that the way itself scares off, before the chant that needs them: round that edge first)
            const bool scares = stop.mKind == Bot::StopKind::eKeepBroken && stop.mKeep >= 0 && static_cast<std::size_t>(stop.mKeep) < mKeepFacts.size() && KindOf(mKeepFacts[static_cast<std::size_t>(stop.mKeep)]) == FactKind::eBirdsAt;
            if (edge && (scares || stop.mKind != Bot::StopKind::eKeepBroken) && !known && (onTheFloor || (begins <= stop.mPrim && stop.mPrim < ends && DiedIn(view.Map(), view.Map().Edges()[static_cast<std::size_t>(step.mEdge)], stop))))
            {
                DearEdge dear;
                dear.mEdge = step.mEdge;
                dear.mStopper.mType = stop.mBy;
                dear.mStopper.mGuid = stop.mById;
                dear.mStopper.mTlv = stop.mByTlv;
                dear.mStopper.mSwitch = stop.mBy == ReliveTypes::eNone ? -1 : view.SwitchOfThing(NumberOfGuid(stop.mByTlv));
                dear.mStopper.mObject = stop.mBy == ReliveTypes::eNone ? 0 : mAsk.StopperKey(stop.mBy, stop.mById, stop.mByTlv);
                dear.mStopper.mKey = stop.mBy == ReliveTypes::eNone ? 0 : KeyOf(dear.mStopper);
                mDearEdges.push_back(dear);
                for (std::size_t i = 0; i < view.Map().Edges().size(); i++)
                {
                    const Bot::NavEdge& off = view.Map().Edges()[static_cast<std::size_t>(step.mEdge)];
                    if (static_cast<s32>(i) != step.mEdge && (SameJump(view.Map(), view.Map().Edges()[i], off) || (onTheFloor && CameAlong(view.Map(), view.Map().Edges()[i], off, stood))))
                    {
                        dear.mEdge = static_cast<s32>(i);
                        mDearEdges.push_back(dear);
                    }
                }
            }
        }
        floor = edge ? ends : floor;
        stood = edge ? view.Map().Edges()[static_cast<std::size_t>(step.mEdge)].mTo : stood;
        begins = ends;
    }
}

std::vector<s32> Runner::DearEdges() const
{
    if (mCloseUp >= 0)
    {
        return mNearest[static_cast<std::size_t>(mCloseUp)].mDear; // (it is that way that is looked at again)
    }
    std::vector<s32> edges;
    for (const DearEdge& dear : mDearEdges)
    {
        // (nothing named, or not seen yet when it was noted: nothing says that it has changed)
        const bool unknown = dear.mStopper.mType == ReliveTypes::eNone || dear.mStopper.mObject == 0;
        if (dear.mInForce && (unknown || KeyOf(dear.mStopper) == dear.mStopper.mKey))
        {
            edges.push_back(dear.mEdge);
        }
    }
    return edges;
}

static bool SameLines(const Lines& a, const Lines& b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Line& l, const Line& m) {
               return l.size() == m.size() && std::equal(l.begin(), l.end(), m.begin(), [](const Step& s, const Step& t) { return s.mKind == t.mKind && s.mEdge == t.mEdge && s.mCell == t.mCell; });
           });
}

// True when the edges the tries died in, once dear, make the action's ways others: it is asked again by those, from the narrowest width
bool Runner::AnotherWay(const Action& action, const View& view)
{
    const Lines before = action.Do(view);
    std::string names;
    for (DearEdge& dear : mDearEdges)
    {
        if (!dear.mInForce && !dear.mGoneRound)
        {
            const Bot::NavEdge& edge = view.Map().Edges()[static_cast<std::size_t>(dear.mEdge)];
            const Bot::NavNode& from = view.Map().Nodes()[static_cast<std::size_t>(edge.mFrom)];
            names += names.size() > kNamesShown ? std::string() : std::string(names.empty() ? "" : ", ") + Bot::EdgeKindName(edge.mKind) + " at " + std::to_string(from.mX) + "," + std::to_string(from.mY);
            dear.mInForce = true;
        }
    }
    if (names.empty())
    {
        return false;
    }
    view.SetDearEdges(DearEdges());
    const bool another = !SameLines(before, action.Do(view));
    mAsk.Log("[core] " + action.Text() + ": no start gets past: " + names + (another ? ": another way" : ": there is no other way: the first one again, with later starts"));
    if (!another)
    {
        // (all of them have failed at the first widths: which way it is does not decide it, so when does, and the first is the quickest)
        for (DearEdge& dear : mDearEdges)
        {
            dear.mInForce = false;
            dear.mGoneRound = true;
        }
        view.SetDearEdges(DearEdges());
    }
    if (another)
    {
        mStage = 0;
        mVariant = 0;
        mBadVariants.clear();
        mAlike = true;
        mAlikeLater = false;
        mAlikeHits.clear();
        mHits.clear();
    }
    return another;
}

} // namespace BotCore
