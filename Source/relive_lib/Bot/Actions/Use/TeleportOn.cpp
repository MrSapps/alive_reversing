#include "TeleportOn.hpp"
#include "../../Moves/OnFoot.hpp"
#include "TeleportTo.hpp"
#include <algorithm>

namespace BotCore {

// Where that plate puts him who steps on it there, once the teleporter it stands in may go (-1: it stands in none that those switches work)
static Cell PutBy(const WorldView& view, const Lever& plate, const Works& works, Cell stand)
{
    Lever teleporter = plate;
    teleporter.mSwitch = works.mSwitch;
    return TeleportTo::Lands(view, teleporter, stand);
}

Facts TeleportOn::Preconditions() const
{
    Facts needs;
    for (const s32 input : mWorks.mInputs)
    {
        needs.insert(needs.end(), input == mPlate.mSwitch ? 0 : 1, SwitchIs(input, 1));
    }
    return needs;
}

Facts TeleportOn::Leaves(const WorldView& view) const
{
    Facts left;
    for (const Place& place : view.PlacesApartFrom(mPlace))
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

Lines TeleportOn::InputToPerform(const WorldView& view) const
{
    Lines lines;
    OnFoot onFeet(view);
    const Cell here = view.CellOf(Who::Abe());
    const auto onFoot = [&view](Cell from, Cell to, Bot::Gait gait) { return from == to ? Line() : WayLine(view.Map(), view.WayEdges(from, to, gait == Bot::Gait::eRun), gait); };
    for (const Lever::Stand& stand : here < 0 ? std::vector<Lever::Stand>() : mPlate.mStands)
    {
        const Cell lands = PutBy(view, mPlate, mWorks, stand.mCell);
        s32 frames = 0;
        const Cell to = lands >= 0 ? onFeet.Nearest(lands, view.CellsOf(mPlace), frames) : -1;
        for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eWalk})
        {
            Line line = onFoot(here, stand.mCell, gait);
            if (to < 0 || line.empty())
            {
                break;
            }
            line.push_back(Step::Until(OnFloorOf(lands)));
            const Line on = onFoot(lands, to, gait);
            line.insert(line.end(), on.begin(), on.end());
            lines.push_back(line);
        }
    }
    return lines;
}

void TeleportOn::Find(const WorldView& view, PossibleActions& offers)
{
    OnFoot onFeet(view);
    const Cell here = view.CellOf(Who::Abe());
    for (const Works& works : view.AllWorks())
    {
        for (const Lever& plate : view.Steps())
        {
            const bool its = !works.mAtOnce && std::find(works.mInputs.begin(), works.mInputs.end(), plate.mSwitch) != works.mInputs.end();
            const auto stand = std::find_if(plate.mStands.begin(), plate.mStands.end(), [&](const Lever::Stand& s) { return its && PutBy(view, plate, works, s.mCell) >= 0; });
            const Cell lands = stand == plate.mStands.end() ? -1 : PutBy(view, plate, works, stand->mCell);
            for (const Place& place : lands < 0 ? std::vector<Place>() : view.Places())
            {
                const std::vector<Cell> cells = view.CellsOf(place);
                if (!onFeet.ToAny(here, cells) && onFeet.ToAny(lands, cells))
                {
                    offers.Add<TeleportOn>(plate, works, place);
                }
            }
        }
    }
}

} // namespace BotCore
