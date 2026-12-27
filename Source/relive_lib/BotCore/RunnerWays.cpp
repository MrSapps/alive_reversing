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

static const s32 kSameLevel = 5; // packing: the pixels a floor's height is out by between the map and where he stands

// The map has a drop or a jump come down where it does not: the wait for him to be there ran out, nothing was the matter with him, and he stands on another floor.
// The game's word is a way of the map from then on. Rolled off a floor's end he may come over the hole to a floor of the same height: that is a roll
void Runner::NoteLandings(const Action& action, const View& view, const Bot::Answer& answer)
{
    const Lines lines = action.Do(view);
    if (action.WhoDoes().mKind != Who::Kind::eAbe || mVariant >= lines.size())
    {
        return;
    }
    const Bot::NavGraph& map = view.Map();
    const LiveFact none = [](const Fact&) { return []() { return false; }; };
    s32 begins = static_cast<s32>(ToAskLine(action.WhoDoes(), Hang::PullUp(view, action.WhoDoes()), map, none).size());
    std::vector<Bot::NavEdge> found;
    for (const BotCore::Step& step : lines[mVariant])
    {
        const s32 ends = begins + static_cast<s32>(ToAskLine(action.WhoDoes(), {step}, map, none).size());
        // (every start of it came down there: once it may have been a blast, or somebody, that sent him elsewhere)
        const auto cellOf = [&](const Bot::Answer::Stop& stop) { return stop.mKind == Bot::StopKind::eFactNotTrue && stop.mBy == ReliveTypes::eNone && begins <= stop.mPrim && stop.mPrim < ends ? map.NodeAt(stop.mX, stop.mY, stop.mHalf) : -1; };
        const Cell first = step.mEdge < 0 || answer.mStops.size() < 2 ? -1 : cellOf(answer.mStops.front());
        const Cell stands = std::all_of(answer.mStops.begin(), answer.mStops.end(), [&](const Bot::Answer::Stop& stop) { return cellOf(stop) == first; }) ? first : -1;
        if (stands < 0 && step.mEdge >= 0 && answer.mStops.size() > 1 && answer.mStops.front().mKind == Bot::StopKind::eFactNotTrue && begins <= answer.mStops.front().mPrim && answer.mStops.front().mPrim < ends)
        {
            const Bot::Answer::Stop& stop = answer.mStops.front();
            mAsk.Log("[core] he came down where the map has no floor: " + std::to_string(stop.mX) + "," + std::to_string(stop.mY) + (stop.mHalf ? " half" : "") + (stop.mHangs ? " hung" : ""));
        }
        if (stands >= 0)
        {
            Bot::NavEdge edge = map.Edges()[static_cast<std::size_t>(step.mEdge)];
            const bool sameLevel = std::abs(map.Nodes()[static_cast<std::size_t>(stands)].mY - map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mY) <= kSameLevel;
            const bool rolled = step.mKind == BotCore::Step::Kind::eHoldUntil;
            const bool drops = edge.mKind == Bot::EdgeKind::eFall || edge.mKind == Bot::EdgeKind::eHop || edge.mKind == Bot::EdgeKind::eRunJump || edge.mKind == Bot::EdgeKind::eWell;
            // (off a floor he can only roll along every drop is a roll's)
            const bool low = map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mLow;
            if (drops && stands != edge.mFrom && view.StretchOf(stands) != view.StretchOf(edge.mTo) && (!rolled || sameLevel || low))
            {
                edge.mTo = stands;
                edge.mKind = rolled && sameLevel ? Bot::EdgeKind::eRoll : edge.mKind;
                edge.mFeature = rolled ? -1 : edge.mFeature;
                edge.mHung = answer.mStops.front().mHangs;
                found.push_back(edge);
                DearEdge dear;
                dear.mEdge = step.mEdge;
                rolled && std::none_of(mDearEdges.begin(), mDearEdges.end(), [&step](const DearEdge& d) { return d.mEdge == step.mEdge; }) ? mDearEdges.push_back(dear) : void(); // (a jump or a drop on his feet has its price already: NoteDyingEdges)
            }
        }
        begins = ends;
    }
    for (const Bot::NavEdge& edge : found)
    {
        if (map.Learn(edge))
        {
            const auto at = [&map](Cell cell) { return std::to_string(map.Nodes()[static_cast<std::size_t>(cell)].mX) + "," + std::to_string(map.Nodes()[static_cast<std::size_t>(cell)].mY); };
            mAsk.Log(std::string("[core] the map learns: ") + Bot::EdgeKindName(edge.mKind) + " " + at(edge.mFrom) + " -> " + at(edge.mTo));
        }
    }
}

std::vector<s32> Runner::DearEdges() const
{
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
        if (!dear.mInForce && !dear.IsLetGoFor(action.Text(), view.Map().Nodes()[static_cast<std::size_t>(view.Map().Edges()[static_cast<std::size_t>(dear.mEdge)].mTo)].mRide))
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
bool Runner::TheFirstWayLater(const Action& action, const View& view, s32 from)
{
    const Lines before = action.Do(view);
    for (DearEdge& dear : mDearEdges)
    {
        dear.mInForce ? dear.mGoneRound.push_back(action.Text()) : void();
        dear.mInForce = false;
    }
    view.SetDearEdges(DearEdges());
    if (SameLines(before, action.Do(view)))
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

// He walks along a floor and one that hunts there is the end of him at every start: the map's way that is not over that one's floor comes before it is woken, drawn off
// or gone nearer to (one that is after him follows him: that is another matter). What bars that way may be a thing an action changes (a well that leads elsewhere): then the never is about that
bool Runner::RoundTheHuntersFloor(const Action& action, const View& view, const Bot::Answer& answer)
{
    Place place;
    const Cell here = view.CellOf(Who::Abe());
    if (action.WhoDoes().mKind != Who::Kind::eAbe || here < 0 || !action.Destination(place))
    {
        return false;
    }
    const Lines before = action.Do(view);
    std::vector<DearEdge> held;
    for (const Hunter& hunter : view.Hunters())
    {
        const auto stop = std::find_if(answer.mStops.begin(), answer.mStops.end(), [&hunter](const Bot::Answer::Stop& s) { return s.mByTlv == hunter.mGuid; });
        const bool holds = hunter.mCell >= 0 && stop != answer.mStops.end() && !view.IsTrue(Hunts(hunter.mId));
        for (std::size_t i = 0; holds && i < view.Map().Edges().size(); i++)
        {
            const Cell to = view.Map().Edges()[i].mTo;
            if (view.StretchOf(to) == view.StretchOf(hunter.mCell) && view.ScreenOfCell(to) == view.ScreenOfCell(hunter.mCell))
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
    const bool open = !SameLines(before, action.Do(view));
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
