#include "DropOn.hpp"
#include "PullLever.hpp"
#include <algorithm>

namespace BotCore {

static const s32 kFallsWithin = 150; // search: turns from the pull to the end of the fall; it was not on the door when they are over

// The lever as it is pulled, and then until the Slig is dead (the switch's value is no part of it: the door may shut by itself and put it back)
Lines DropOn::Do(const View& view) const
{
    Lines lines = PullLever(Who::Abe(), mLever).Do(view);
    for (Line& line : lines)
    {
        if (mLever.mKind == Lever::Kind::eLever)
        {
            line.pop_back();
        }
        line.push_back(Step::Until(Dead(mSlig), kFallsWithin));
    }
    return lines;
}

std::string DropOn::Text() const
{
    return "Drop Slig#" + std::to_string(mSlig) + " by lever#" + std::to_string(mLever.mId);
}

// Whether a trap door of the switch is in the stretch of floor the cell is on
static bool InItsFloor(const View& view, s32 switchId, Cell cell)
{
    const auto& nodes = view.Map().Nodes();
    for (std::size_t i = 0; i < nodes.size(); i++)
    {
        const s32 door = nodes[i].mTrapDoor;
        if (door >= 0 && view.Map().Input().mFeatures[static_cast<std::size_t>(door)].mSwitch == switchId && view.StretchOf(static_cast<Cell>(i)) == view.StretchOf(cell))
        {
            return true;
        }
    }
    return false;
}

void DropOn::Find(const View& view, Offers& offers)
{
    for (const Lever& lever : view.Levers())
    {
        for (const Sligger& slig : view.Sligs())
        {
            if (slig.mAlive && !slig.mHeld && slig.mFloorCell >= 0 && InItsFloor(view, lever.mSwitch, slig.mFloorCell))
            {
                offers.Add<DropOn>(lever, slig.mId, slig.StopperKey());
            }
        }
    }
}

} // namespace BotCore
