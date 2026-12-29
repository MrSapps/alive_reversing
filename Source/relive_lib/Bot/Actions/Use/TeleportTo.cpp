#include "TeleportTo.hpp"
#include "../../Moves/OnFoot.hpp"
#include <algorithm>

namespace BotCore {

Facts TeleportTo::Leaves(const WorldView& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom(mPlace))
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

Cell TeleportTo::Lands(const WorldView& view, const Lever& lever, Cell stand)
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

// He may stand on the lever's other side, outside the teleporter: in the same line he first goes on foot to the stand that is in it
Lines TeleportTo::InputToPerform(const WorldView& view) const
{
    Lines lines;
    OnFoot onFeet(view);
    const Cell here = view.CellOf(Who::Abe());
    const auto onFoot = [&view](Cell from, Cell to, Bot::Gait gait) { return from == to ? Line() : WayLine(view.Map(), view.WayEdges(from, to, gait == Bot::Gait::eRun), gait); };
    for (const Lever& lever : view.Levers())
    {
        const std::vector<Lever::Stand>& stands = lever.mStands;
        const bool byIt = lever.mId == mLever && std::any_of(stands.begin(), stands.end(), [here](const Lever::Stand& stand) { return stand.mCell == here; });
        for (std::size_t i = 0; byIt && i < stands.size(); i++)
        {
            const Cell lands = Lands(view, lever, stands[i].mCell);
            s32 frames = 0;
            const Cell to = lands >= 0 ? onFeet.Nearest(lands, view.CellsOf(mPlace), frames) : -1;
            if (to < 0 || (stands[i].mCell != here && view.WalkFrames(here, stands[i].mCell) < 0))
            {
                continue;
            }
            for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eWalk, Bot::Gait::eSneak}) // (past a Slog that sleeps there he sneaks)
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

void TeleportTo::Find(const WorldView& view, PossibleActions& offers)
{
    OnFoot onFeet(view);
    const Cell here = view.CellOf(Who::Abe());
    for (const Lever& lever : view.Levers())
    {
        std::vector<Cell> lands;
        for (const Lever::Stand& stand : lever.mStands)
        {
            const Cell to = Lands(view, lever, stand.mCell);
            lands.insert(lands.end(), to >= 0 ? 1 : 0, to);
        }
        for (const Place& place : lands.empty() ? std::vector<Place>() : view.Places())
        {
            const std::vector<Cell> cells = view.CellsOf(place);
            if (!onFeet.ToAny(here, cells) && std::any_of(lands.begin(), lands.end(), [&](Cell from) { return onFeet.ToAny(from, cells); }))
            {
                offers.Add<TeleportTo>(lever.mId, place);
            }
        }
    }
}

} // namespace BotCore
