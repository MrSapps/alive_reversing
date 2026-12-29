#include "TeleportThere.hpp"
#include "../../Moves/OnFoot.hpp"
#include "TeleportTo.hpp"

namespace BotCore {

static const s32 kTimesDearer = 4; // search: after the teleports that lead on to a place in the same line

std::vector<std::pair<Lever::Stand, Cell>> TeleportThere::StandsInIt(const WorldView& view) const
{
    std::vector<std::pair<Lever::Stand, Cell>> stands;
    const Cell here = view.CellOf(Who::Abe());
    for (const Lever::Stand& stand : mLever.mStands)
    {
        const Cell lands = TeleportTo::Lands(view, mLever, stand.mCell);
        if (here >= 0 && lands >= 0 && (stand.mCell == here || view.WalkFrames(here, stand.mCell) >= 0))
        {
            stands.push_back({stand, lands});
        }
    }
    return stands;
}

Lines TeleportThere::InputToPerform(const WorldView& view) const
{
    Lines lines;
    const Cell here = view.CellOf(Who::Abe());
    for (const auto& [stand, lands] : StandsInIt(view))
    {
        Line line = stand.mCell == here ? Line() : WayLine(view.Map(), view.WayEdges(here, stand.mCell), Bot::Gait::eWalk);
        line.insert(line.end(), {Step::Face(stand.mFaceLeft), Step::Press(Bot::Btn::eAction), Step::Until(At(Who::Abe(), lands))});
        lines.push_back(line);
    }
    return lines;
}

Cell TeleportThere::EndCell(const WorldView& view, std::size_t variant) const
{
    const auto stands = StandsInIt(view);
    return variant < stands.size() ? stands[variant].second : -1;
}

s32 TeleportThere::Cost(const Bot::NavGraph&) const
{
    return kTimesDearer * kRoughCost;
}

void TeleportThere::Find(const WorldView& view, PossibleActions& offers)
{
    OnFoot onFeet(view);
    const Cell here = view.CellOf(Who::Abe());
    for (const Lever& lever : view.Levers())
    {
        std::vector<Cell> lands;
        for (const Lever::Stand& stand : lever.mStands)
        {
            const Cell to = TeleportTo::Lands(view, lever, stand.mCell);
            lands.insert(lands.end(), to >= 0 ? 1 : 0, to);
        }
        const auto onThatSide = [&](Cell cell) {
            return cell >= 0 && !onFeet.ToAny(here, {cell}) && std::any_of(lands.begin(), lands.end(), [&](Cell from) { return onFeet.ToAny(from, {cell}); });
        };
        Facts others;
        for (const Hunter& hunter : lands.empty() ? std::vector<Hunter>() : view.Hunters())
        {
            onThatSide(hunter.mCell) ? others.push_back(Changed(NumberOfGuid(hunter.mGuid))) : void();
        }
        for (const Sligger& slig : lands.empty() ? std::vector<Sligger>() : view.Sligs())
        {
            slig.mAlive && !slig.mHeld && onThatSide(slig.mFloorCell) ? others.push_back(Changed(slig.StopperKey())) : void();
        }
        for (const Sleeper& sleeper : lands.empty() ? std::vector<Sleeper>() : view.Sleepers())
        {
            onThatSide(sleeper.mCell) ? others.push_back(Changed(sleeper.mStopKey)) : void();
        }
        others.empty() ? void() : offers.Add<TeleportThere>(lever, others);
    }
}

} // namespace BotCore
