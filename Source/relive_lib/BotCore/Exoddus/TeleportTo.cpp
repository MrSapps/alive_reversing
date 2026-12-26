#include "TeleportTo.hpp"
#include <algorithm>

namespace BotCore {

Facts TeleportTo::Leaves(const View& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom(mPlace))
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

Cell TeleportTo::Lands(const View& view, const Lever& lever, Cell stand)
{
    const Bot::NavGraph& map = view.Map();
    for (const Bot::NavEdge& edge : map.Edges())
    {
        if (edge.mFrom == stand && edge.mKind == Bot::EdgeKind::eTeleport && edge.mFeature >= 0 && map.Input().mFeatures[static_cast<std::size_t>(edge.mFeature)].mSwitch == lever.mSwitch)
        {
            return edge.mTo;
        }
    }
    return -1;
}

// The nearest cell of the place by the map's way on foot from a cell (-1: none)
static Cell WalkOn(const View& view, Place place, Cell from)
{
    Cell to = -1;
    s32 best = 0;
    for (const Cell cell : view.CellsOf(place))
    {
        const s32 frames = cell == from ? 0 : view.WalkFrames(from, cell);
        if (frames >= 0 && (to < 0 || frames < best))
        {
            to = cell;
            best = frames;
        }
    }
    return to;
}

// He may stand on the lever's other side, outside the teleporter: in the same line he first goes on foot to the stand that is in it
Lines TeleportTo::Do(const View& view) const
{
    Lines lines;
    const Cell here = view.CellOf(Who::Abe());
    const auto onFoot = [&view](Cell from, Cell to, Bot::Gait gait) { return from == to ? Line() : WayLine(view.Map(), view.WayEdges(from, to, gait == Bot::Gait::eRun), gait); };
    for (const Lever& lever : view.Levers())
    {
        const std::vector<Lever::Stand>& stands = lever.mStands;
        const bool byIt = lever.mId == mLever && std::any_of(stands.begin(), stands.end(), [here](const Lever::Stand& stand) { return stand.mCell == here; });
        for (std::size_t i = 0; byIt && i < stands.size(); i++)
        {
            const Cell lands = Lands(view, lever, stands[i].mCell);
            const Cell to = lands >= 0 ? WalkOn(view, mPlace, lands) : -1;
            if (to < 0 || (stands[i].mCell != here && view.WalkFrames(here, stands[i].mCell) < 0))
            {
                continue;
            }
            for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eWalk})
            {
                Line line = onFoot(here, stands[i].mCell, gait);
                line.insert(line.end(), {Step::Face(stands[i].mFaceLeft), Step::Press(Bot::Btn::eAction), Step::Until(At(Who::Abe(), lands))});
                const Line on = onFoot(lands, to, gait);
                line.insert(line.end(), on.begin(), on.end());
                lines.push_back(line);
            }
        }
    }
    return lines;
}

void TeleportTo::Find(const View& view, Offers& offers)
{
    const Cell here = view.CellOf(Who::Abe());
    for (const Lever& lever : view.Levers())
    {
        std::vector<Cell> lands;
        for (const Lever::Stand& stand : lever.mStands)
        {
            lands.push_back(Lands(view, lever, stand.mCell));
        }
        for (const Place& place : view.Places())
        {
            const std::vector<Cell> cells = view.CellsOf(place);
            const bool onFoot = std::any_of(cells.begin(), cells.end(), [&](Cell cell) { return cell == here || (here >= 0 && view.WalkFrames(here, cell) >= 0); });
            if (!onFoot && std::any_of(lands.begin(), lands.end(), [&](Cell from) { return from >= 0 && WalkOn(view, place, from) >= 0; }))
            {
                offers.Add<TeleportTo>(lever.mId, place);
            }
        }
    }
}

} // namespace BotCore
