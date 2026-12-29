#include "DropOn.hpp"
#include "../Use/PullLever.hpp"
#include <algorithm>

namespace BotCore {

static const s32 kFallsWithin = 150; // search: turns from the pull to the end of the fall; it was not on the door when they are over

// The lever as it is pulled, and then until the Slig is dead (the switch's value is no part of it: the door may shut by itself and put it back)
Lines DropOn::InputToPerform(const WorldView& view) const
{
    Lines lines = PullLever(Who::Abe(), mLever).InputToPerform(view);
    for (Line& line : lines)
    {
        if (mLever.mKind == Lever::Kind::eLever)
        {
            line.pop_back();
        }
        line.push_back(Step::Until(Dead(mWho), kFallsWithin));
    }
    return lines;
}

std::string DropOn::Text() const
{
    return (mHunter ? "Drop hunter#" : "Drop Slig#") + std::to_string(mWho) + " by lever#" + std::to_string(mLever.mId);
}

// Whether a trap door of the lever's switch, or a saw it sets going, is in the stretch of floor the cell is on (-1: in any)
static bool InItsFloor(const WorldView& view, const Lever& lever, Cell cell)
{
    const auto& nodes = view.Map().Nodes();
    const s32 switchId = lever.mSwitch;
    if (cell >= 0 && std::any_of(lever.mSaws.begin(), lever.mSaws.end(), [&](Cell saw) { return view.FloorOf(saw) == view.FloorOf(cell); }))
    {
        return true;
    }
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const s32 door = nodes[i].mTrapDoor;
        if (door >= 0 && view.Map().Input().mFeatures[static_cast<std::size_t>(door)].mSwitch == switchId && (cell < 0 || view.FloorOf(static_cast<Cell>(i)) == view.FloorOf(cell)))
        {
            return true;
        }
    }
    return false;
}

void DropOn::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Lever& lever : view.Levers())
    {
        for (const Sligger& slig : view.Sligs())
        {
            if (slig.mAlive && !slig.mHeld && slig.mFloorCell >= 0 && InItsFloor(view, lever, slig.mFloorCell))
            {
                offers.Add<DropOn>(lever, slig.mId, slig.StopperKey());
            }
        }
        // (who runs after him comes to the door by itself, from wherever it is)
        for (const Hunter& hunter : InItsFloor(view, lever, -1) ? view.Hunters() : std::vector<Hunter>())
        {
            offers.Add<DropOn>(lever, hunter.mId, NumberOfGuid(hunter.mGuid), true);
        }
    }
}

} // namespace BotCore
