#include "Work.hpp"
#include "Lead.hpp"
#include "../../World/GameSide.hpp"

namespace BotCore {

static const Bot::Gait kGaits[] = {Bot::Gait::eWalk, Bot::Gait::eSneak, Bot::Gait::eRun};

Facts Work::Preconditions() const
{
    Facts needs;
    for (const u32 mud : mCrew)
    {
        needs.push_back(Following(mud));
        needs.insert(needs.end(), mScreen >= 0 ? 1 : 0, BidesOn(mud, mScreen));
    }
    return needs;
}

Facts Work::ExpectedResult() const
{
    // (once he is taken away, the wheels stop and where he stood is of another path: leaving is all that is left of it)
    return mExit >= 0 ? Facts{Left(mExit)} : Facts{SwitchIs(mWorks.mSwitch, 1), In(Who::Abe(), {PlaceKind::eLeverStand, mOwn.mId})};
}

Facts Work::Leaves(const WorldView& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom({PlaceKind::eLeverStand, mOwn.mId}))
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

bool Work::Destination(Place& place) const
{
    place = {PlaceKind::eLeverStand, mOwn.mId};
    return true;
}

std::size_t Work::GaitsPerWay() const
{
    return std::size(kGaits);
}

// The end of his floor that way, to where one that follows walks after him and steps off: he may have hopped from before it
static s32 EndOfFloor(const Bot::NavGraph& map, Cell from, bool left)
{
    const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(from)];
    s32 end = at.mX;
    for (Cell cell = from; cell >= 0 && map.Nodes()[static_cast<std::size_t>(cell)].mLine == at.mLine;)
    {
        end = map.Nodes()[static_cast<std::size_t>(cell)].mX;
        cell = map.NodeAt(end + (left ? -1 : 1) * Bot::NavGraph::GridStep(at.mHalf), at.mY, at.mHalf);
    }
    return end;
}

// The way with those that follow: below each drop he goes on from under the floor's end, a cell further than one that follows stops from him, so that
// they step off it, and waits until each is down
Line Work::WayWithACrew(const WorldView& view, const std::vector<s32>& edges, Bot::Gait gait, const std::vector<u32>& crew)
{
    const Bot::NavGraph& map = view.Map();
    const s32 cells = Bot::GameSide::Now().CellsAFollowerStopsFromHim() + 1;
    Line line;
    std::vector<s32> part;
    const auto add = [&]() {
        for (const Step& step : WayLine(map, part, gait))
        {
            // (a lift goes when each of them has come up on to it)
            const bool lift = step.mKind == Step::Kind::eEdge && map.Edges()[static_cast<std::size_t>(step.mEdge)].mKind == Bot::EdgeKind::eLift;
            for (const u32 mud : lift ? crew : std::vector<u32>())
            {
                line.push_back(Step::Until(RidesWith(mud)));
            }
            line.push_back(step);
        }
        part.clear();
    };
    for (const s32 index : edges)
    {
        part.push_back(index);
        const Bot::NavEdge& edge = map.Edges()[static_cast<std::size_t>(index)];
        const Bot::NavNode& from = map.Nodes()[static_cast<std::size_t>(edge.mFrom)];
        const Bot::NavNode& to = map.Nodes()[static_cast<std::size_t>(edge.mTo)];
        // (off a floor's end by a step, a hop or his hands, down to another)
        if ((edge.mKind != Bot::EdgeKind::eFall && edge.mKind != Bot::EdgeKind::eHoistDown && edge.mKind != Bot::EdgeKind::eHop) || to.mY <= from.mY)
        {
            continue;
        }
        add();
        const Cell on = map.NodeAt(EndOfFloor(map, edge.mFrom, edge.mLeft) + (edge.mLeft ? -cells : cells) * Bot::NavGraph::GridStep(to.mHalf), to.mY, to.mHalf);
        if (on >= 0 && view.StretchOf(on) == view.StretchOf(edge.mTo))
        {
            line.push_back(Step::MoveTo(on, gait));
        }
        for (const u32 mud : crew)
        {
            line.push_back(Step::Until(StandsOn(mud, view.StretchOf(edge.mTo))));
        }
    }
    add();
    return line;
}

Lines Work::InputToPerform(const WorldView& view) const
{
    Lines lines;
    for (const Cell cell : Lead::CellsByWay(view, {PlaceKind::eLeverStand, mOwn.mId}))
    {
        for (const Bot::Gait gait : kGaits)
        {
            Line line = WayWithACrew(view, view.WayEdges(view.CellOf(Who::Abe()), cell, gait == Bot::Gait::eRun), gait, mCrew);
            for (const u32 mud : mCrew)
            {
                line.push_back(Step::Until(WaitsForAWord(mud)));
            }
            line.push_back(Step::Say(Speak::eWork));
            line.push_back(Step::HoldUntil(Bot::Btn::eUp, SwitchIs(mWorks.mSwitch, 1)));
            if (mExit >= 0)
            {
                line.push_back(Step::Until(Left(mExit)));
            }
            lines.push_back(line);
        }
    }
    return lines;
}

std::string Work::Text() const
{
    return "Work the wheels of switch " + std::to_string(mWorks.mSwitch) + " with the Mudokons with #" + std::to_string(mCrew.front()) + " and #" + std::to_string(mCrew.back()) + ", his wheel#" + std::to_string(mOwn.mId);
}

void Work::Find(const WorldView& view, PossibleActions& offers)
{
    const Bot::NavGraph& map = view.Map();
    for (const Works& works : view.AllWorks())
    {
        // (a level loader takes him the moment its switch is on: the line that sets it is the one that leaves)
        s32 exit = -1;
        for (std::size_t i = 0; i < map.Exits().size(); i++)
        {
            const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(map.Exits()[i].mFeature)];
            exit = way.mKind == Bot::FeatureKind::eLevelLoader && way.mSwitch == works.mSwitch ? static_cast<s32>(i) : exit;
        }
        s32 screen = -1;
        for (const std::vector<u32>& crew : view.WantsFromElsewhere(works) ? view.CrewsFor(works, screen) : view.Crews())
        {
            for (const Lever& lever : view.Levers())
            {
                const bool ofThese = std::find(works.mWheels.begin(), works.mWheels.end(), lever.mId) != works.mWheels.end();
                if (ofThese && crew.size() + 1 >= works.mWheels.size() && works.mWheels.size() == works.mInputs.size() && !view.IsTrue(SwitchIs(works.mSwitch, 1)))
                {
                    offers.Add<Work>(works, crew, lever, exit, screen);
                }
            }
        }
    }
}

} // namespace BotCore
