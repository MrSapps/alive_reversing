#include "Runner.hpp"
#include "../Moves/Hang.hpp"
#include <algorithm>
#include <cstdlib>

// Where the drops and jumps of a line really came down: the game shows it, and the map has it from then on.
namespace BotCore {

static const s32 kSameLevel = 5; // packing: the pixels a floor's height is out by between the map and where he stands

// The map has a drop or a jump come down where it does not: the wait for him to be there ran out, nothing was the matter with him, and he stands on another floor.
// The game's word is a way of the map from then on. Rolled off a floor's end he may come over the hole to a floor of the same height: that is a roll
void Runner::NoteLandings(const Action& action, const WorldView& view, const Bot::Answer& answer)
{
    const Lines lines = mLines.Of(action, view);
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
            // (off a floor he can only roll along every drop is a roll's, also where its last cell has room to stand)
            const bool low = map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mLow || Drops::OnlyRolledTo(map, edge);
            if (drops && stands != edge.mFrom && view.FloorOf(stands) != view.FloorOf(edge.mTo) && (!rolled || sameLevel || low))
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
            mLines.Forget(); // (they were made without this way)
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

// Then the line is over before the floor is gone, or as he comes down: he is in no cell yet, nothing could be asked from there, and nobody looked what became of him. He is
// watched until he stands on another floor; who has him on the way down is the end of the try. Not where the line has taken him off the door by itself
void Runner::WatchHimDown(Bot::Ask& ask, const WorldView& view, const Action& action, std::size_t variant)
{
    const Cell here = view.CellOf(action.WhoDoes());
    if (ask.mLine.empty() || action.WhoDoes().mKind != Who::Kind::eAbe || !action.TakesHisFloorAway(view) || action.EndCell(view, variant) != here)
    {
        return;
    }
    // (as PullLever::DropsHim: the switch as it will be has to open the door)
    const Bot::NavFeature& door = view.Map().Input().mFeatures[static_cast<std::size_t>(view.Map().Nodes()[static_cast<std::size_t>(here)].mTrapDoor)];
    const Facts changes = action.ExpectedResult();
    if (door.mCycles || std::find(changes.begin(), changes.end(), SwitchIs(static_cast<u32>(door.mSwitch), door.mStartClosed ? 1 : 0)) == changes.end())
    {
        return;
    }
    ask.mComesDown = [stands = mAsk.Live(HeStands()), onIt = mAsk.Live(OnFloorOf(here))]() { return stands() && !onIt(); };
}

// And, after those cells, one of each floor above or below that the way has on the screens after his own: what comes at him begins with the screen next to it too, and there it does not
// reach him (a Greeter goes to and fro on the floor of FeeCo's stone: seen from the landing over it, it is a matter of the moment when he goes down). The nearest floor first
std::vector<Cell> Runner::WithTheFloorsBefore(const WorldView& view, const std::vector<Cell>& way, std::size_t hit, std::vector<Cell> cells)
{
    const auto line = [&view](Cell cell) { return view.Map().Nodes()[static_cast<std::size_t>(cell)].mLine; };
    s32 last = line(way[hit]);
    for (std::size_t i = hit; i-- > 0 && view.ScreenOfCell(way[i]) != view.ScreenOfCell(way[0]);)
    {
        const bool another = line(way[i]) != last;
        last = line(way[i]);
        cells.insert(cells.end(), another ? 1 : 0, way[i]);
    }
    return cells;
}

} // namespace BotCore
