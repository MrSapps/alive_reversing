#include "Runner.hpp"
#include "../Moves/Hang.hpp"
#include "../Planner/WaysAlike.hpp"
#include "../Moves/ReckonedWays.hpp"
#include <algorithm>

// A way whose starts all failed gives way to another one: the jumps and drops of it a try died in cost more from now on, so that the map's cheapest way
// is one round them. Only the order: with no other way it is the same way again, and an edge costs what it did once what stopped him there has changed.
namespace BotCore {

static const std::size_t kNamesShown = 60; // packing: enough of the edges for the log

// He came to his end in the edge itself, not on the run-up to it (a jump's own step begins where he stands, which may be screens away)
static bool DiedIn(const Bot::NavGraph& map, const Bot::NavEdge& edge, const Bot::Answer::Stop& stop)
{
    const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    const s32 step = Bot::NavGraph::GridStep(from.mHalf);
    return !map.Input().mMeasured ? ReckonedWays::DiedIn(map, edge, stop.mX) : edge.mKind != Bot::EdgeKind::eRunJump || (edge.mLeft ? stop.mX <= from.mX + step : stop.mX >= from.mX - step);
}

// The same way off that floor: the pilot is told the same (what he does, to which side, where he takes off), however far back he begins to run
bool WaysAlike::SameOrder(const Bot::NavGraph& map, const Bot::NavEdge& a, const Bot::NavEdge& b)
{
    const auto line = [&map](s32 cell) { return map.Nodes()[static_cast<std::size_t>(cell)].mLine; };
    return a.mKind == b.mKind && a.mLeft == b.mLeft && (a.mKind == Bot::EdgeKind::eRunJump ? a.mX == b.mX && line(a.mFrom) == line(b.mFrom) : a.mFrom == b.mFrom);
}

// He stood on another floor than the edge was to bring him to, and not the one it left: a way that comes down on that floor is what the game made of the drop,
// not what failed (the map has both a drop to a floor and one past it: the game takes the first, and that one keeps its price)
bool WaysAlike::CameDownOn(const Bot::NavGraph& map, const Bot::NavEdge& way, const Bot::NavEdge& off, s32 x, s32 y, bool half)
{
    const Cell stands = map.NodeAt(x, y, half);
    return stands >= 0 && !Drops::Joined(map, stands, off.mTo) && !Drops::Joined(map, stands, off.mFrom) && Drops::Joined(map, stands, way.mTo);
}

// It has him on the floor at that spot: he comes to its far cell there, or runs out over the spot from where he comes down
bool WaysAlike::Covers(const Bot::NavGraph& map, const Bot::NavEdge& edge, s32 x, s32 y)
{
    const Bot::NavNode& to = map.Nodes()[static_cast<std::size_t>(edge.mTo)];
    const s32 lands = edge.mMeasured && edge.mLandX != 0 ? edge.mLandX : to.mX;
    const s32 half = Bot::NavGraph::GridStep(to.mHalf) / 2;
    return std::abs(to.mY - y) <= half && std::min(lands, to.mX) - half <= x && x <= std::max(lands, to.mX) + half;
}

// One that hunts him on its floor (a Scrab, a Slog, a Paramite) was the end of that try
bool Runner::ByAHunter(const WorldView& view, const Bot::Answer::Stop& stop)
{
    return std::any_of(view.Hunters().begin(), view.Hunters().end(), [&stop](const Hunter& hunter) { return hunter.mGuid == stop.mByTlv; });
}

// The edges of the line the failed tries were in the middle of (a stop names its step of the ask's line, which has several for an edge)
void Runner::NoteDyingEdges(const Action& action, const WorldView& view, const Bot::Answer& answer)
{
    const Lines lines = mLines.Of(action, view);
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
            const bool unharmed = stop.mKind == Bot::StopKind::eFactNotTrue && stop.mBy == ReliveTypes::eNone; // (a wait ran out, and nothing was the matter with him)
            const bool scares = stop.mKind == Bot::StopKind::eKeepBroken && stop.mKeep >= 0 && static_cast<std::size_t>(stop.mKeep) < mKeepFacts.size() && KindOf(mKeepFacts[static_cast<std::size_t>(stop.mKeep)]) == FactKind::eBirdsAt;
            if (edge && (scares || stop.mHarm || stop.mKind != Bot::StopKind::eKeepBroken) && !known && (onTheFloor || (begins <= stop.mPrim && stop.mPrim < ends && DiedIn(view.Map(), view.Map().Edges()[static_cast<std::size_t>(step.mEdge)], stop))))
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
                    const Bot::NavEdge& way = view.Map().Edges()[i];
                    const bool same = view.Map().Input().mMeasured ? WaysAlike::SameOrder(view.Map(), way, off) || (WaysAlike::Covers(view.Map(), way, stop.mX, stop.mY) && !scares) : ReckonedWays::SameJump(view.Map(), way, off) || (onTheFloor && ReckonedWays::CameAlong(view.Map(), way, off, stood));
                    if (static_cast<s32>(i) != step.mEdge && same && !(unharmed && WaysAlike::CameDownOn(view.Map(), way, off, stop.mX, stop.mY, stop.mHalf)))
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

static bool SameLines(const Lines& a, const Lines& b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Line& l, const Line& m) {
               return l.size() == m.size() && std::equal(l.begin(), l.end(), m.begin(), [](const Step& s, const Step& t) { return s.mKind == t.mKind && s.mEdge == t.mEdge && s.mCell == t.mCell; });
           });
}

// True when the edges the tries died in, once dear, make the action's ways others: it is asked again by those, from the narrowest width
bool Runner::AnotherWay(const Action& action, const WorldView& view)
{
    const Lines before = mLines.Of(action, view);
    std::string names;
    for (DearEdge& dear : mDearEdges)
    {
        if (!dear.mInForce && !dear.IsLetGoFor(action.Text(), view.Map().Nodes()[static_cast<std::size_t>(view.Map().Edges()[static_cast<std::size_t>(dear.mEdge)].mTo)].mRide))
        {
            const Bot::NavEdge& edge = view.Map().Edges()[static_cast<std::size_t>(dear.mEdge)];
            const Bot::NavNode& from = view.Map().Nodes()[static_cast<std::size_t>(edge.mFrom)];
            names += names.size() > kNamesShown ? std::string() : std::string(names.empty() ? "" : ", ") + Bot::EdgeKindName(edge.mKind) + " at " + std::to_string(from.mX) + "," + std::to_string(from.mY) + (dear.mStopper.mType == ReliveTypes::eNone ? "" : std::string(" by ") + ReliveTypeName(dear.mStopper.mType));
            dear.mInForce = true;
        }
    }
    if (names.empty())
    {
        return false;
    }
    view.SetDearEdges(DearEdges());
    const bool another = !SameLines(before, mLines.Of(action, view));
    mAsk.Log("[core] " + action.Text() + ": no start gets past: " + names + (another ? ": another way" : ": there is no other way: the first one again, with later starts"));
    if (!another)
    {
        // (all of them have failed at the first widths: which way it is does not decide it, so when does, and the first is the quickest)
        for (DearEdge& dear : mDearEdges)
        {
            dear.mInForce = false;
            dear.mGoneRound.push_back(action.Text());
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
        mNearest.clear();
    }
    return another;
}

// The other way has failed at every start too. The first one was asked at the first widths only, and what was his end there (a bomb that swings over it) may be gone
// later: it has its later starts before the never. Once: nothing is dear after that
bool Runner::TheFirstWayLater(const Action& action, const WorldView& view, s32 from)
{
    const Lines before = mLines.Of(action, view);
    for (DearEdge& dear : mDearEdges)
    {
        dear.mInForce ? dear.mGoneRound.push_back(action.Text()) : void();
        dear.mInForce = false;
    }
    view.SetDearEdges(DearEdges());
    if (SameLines(before, mLines.Of(action, view)))
    {
        return false;
    }
    mAsk.Log("[core] " + action.Text() + ": the other way fails at every start too: the first one again, with later starts");
    mStage = from;
    mVariant = 0;
    mBadVariants.clear();
    mAlike = true;
    mAlikeLater = false;
    mAlikeHits.clear();
    mHits.clear();
    mNearest.clear();
    return true;
}

// The first way has failed at every start, in edges that were let go because another action's way round them failed somewhere else. That way got past them, and
// this action may not go where it failed: it is asked by the way round before the never. Once for each action
bool Runner::TheWayRoundAfterAll(const Action& action, const WorldView& view)
{
    const Lines before = mLines.Of(action, view);
    const std::string text = action.Text();
    bool any = false;
    for (DearEdge& dear : mDearEdges)
    {
        if (!dear.mInForce && !dear.mGoneRound.empty() && std::find(dear.mGoneRound.begin(), dear.mGoneRound.end(), text) == dear.mGoneRound.end())
        {
            dear.mInForce = true;
            dear.mGoneRound.push_back(text);
            any = true;
        }
    }
    view.SetDearEdges(DearEdges());
    if (!any || SameLines(before, mLines.Of(action, view)))
    {
        std::for_each(mDearEdges.begin(), mDearEdges.end(), [](DearEdge& dear) { dear.mInForce = false; });
        view.SetDearEdges(DearEdges());
        return false;
    }
    mAsk.Log("[core] " + text + ": the first way fails at every start: the way round that another action went, before the never");
    mStage = 0;
    mVariant = 0;
    mBadVariants.clear();
    mAlike = true;
    mAlikeLater = false;
    mAlikeHits.clear();
    mHits.clear();
    mNearest.clear();
    return true;
}

// He walks along a floor and one that hunts there is the end of him at every start: the map's way that is not over that one's floor comes before it is woken, drawn off
// or gone nearer to (one that is after him follows him: that is another matter). What bars that way may be a thing an action changes (a well that leads elsewhere): then the never is about that
bool Runner::RoundTheHuntersFloor(const Action& action, const WorldView& view, const Bot::Answer& answer)
{
    Place place;
    const Cell here = view.CellOf(Who::Abe());
    if (action.WhoDoes().mKind != Who::Kind::eAbe || here < 0 || !action.Destination(place))
    {
        return false;
    }
    const Lines before = mLines.Of(action, view);
    std::vector<DearEdge> held;
    for (const Hunter& hunter : view.Hunters())
    {
        const auto stop = std::find_if(answer.mStops.begin(), answer.mStops.end(), [&hunter](const Bot::Answer::Stop& s) { return s.mByTlv == hunter.mGuid; });
        const bool holds = hunter.mCell >= 0 && stop != answer.mStops.end() && !view.IsTrue(Hunts(hunter.mId));
        for (std::size_t i = 0; holds && i < view.Map().Edges().size(); i++)
        {
            const Cell to = view.Map().Edges()[i].mTo;
            if (view.FloorOf(to) == view.FloorOf(hunter.mCell) && view.ScreenOfCell(to) == view.ScreenOfCell(hunter.mCell))
            {
                held.push_back({});
                held.back().mEdge = static_cast<s32>(i);
                held.back().mStopper.mType = stop->mBy;
                held.back().mStopper.mGuid = stop->mById;
                held.back().mStopper.mTlv = stop->mByTlv;
                held.back().mStopper.mObject = mAsk.StopperKey(stop->mBy, stop->mById, stop->mByTlv);
                held.back().mStopper.mKey = KeyOf(held.back().mStopper);
            }
        }
    }
    if (held.empty())
    {
        return false;
    }
    std::vector<s32> dear = DearEdges();
    std::transform(held.begin(), held.end(), std::back_inserter(dear), [](const DearEdge& edge) { return edge.mEdge; });
    view.SetDearEdges(dear);
    const bool open = !SameLines(before, mLines.Of(action, view));
    const std::vector<s32> things = view.ThingsBefore(here, view.CellsOf(place));
    view.SetDearEdges(DearEdges());
    if (open)
    {
        mDearEdges.insert(mDearEdges.end(), held.begin(), held.end());
        return AnotherWay(action, view);
    }
    if (things.empty() || !IsAboutThoseAlone(action, view, things))
    {
        return false;
    }
    mAsk.Log("[core] " + action.Text() + ": who hunts there holds that floor: first what bars the way round it");
    return true;
}

} // namespace BotCore
