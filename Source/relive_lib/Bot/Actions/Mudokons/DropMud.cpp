#include "DropMud.hpp"
#include "CallTo.hpp"
#include "../Use/PullLever.hpp"
#include "../../World/Drops.hpp"
#include "../../World/GameSide.hpp"
#include <cstdlib>

namespace BotCore {

static const s32 kFallsWithin = 150; // search: turns from the pull to the end of the fall; it was not on the door when they are over

Facts DropMud::ExpectedResult() const
{
    Facts changes = {StandsOn(mMud, mTo)};
    if (!mBy.empty())
    {
        changes.push_back(StandsBy(mMud, mBy.front())); // (the fact names one portal: WorldView::NoteWhoIsByAPortal)
    }
    return changes;
}

// The lever as it is pulled, and then until the Mudokon is on the floor below (the switch's value is no part of it: the door may shut by itself)
Lines DropMud::InputToPerform(const WorldView& view) const
{
    Lines lines = PullLever(Who::Abe(), mLever).InputToPerform(view);
    for (Line& line : lines)
    {
        line.pop_back();
        line.push_back(Step::Until(StandsOn(mMud, mTo), kFallsWithin));
        if (!mBy.empty()) // (it is on that floor's cells before it has landed: by the portal it is when it has)
        {
            line.push_back(Step::Until(StandsBy(mMud, mBy.front()), kFallsWithin));
        }
    }
    return lines;
}

void DropMud::Find(const WorldView& view, PossibleActions& offers)
{
    const Bot::NavGraph& map = view.Map();
    for (const Lever& lever : view.Levers())
    {
        const Cell door = lever.mKind == Lever::Kind::eLever ? Drops::DoorOf(map, lever.mSwitch) : -1;
        const Cell under = door < 0 ? -1 : Drops::UnderDoor(map, lever.mSwitch);
        if (under < 0)
        {
            continue;
        }
        // (the portals of the floor below whose run-in the game's own test gives it from where it lands)
        std::vector<u32> by;
        for (const Portal& portal : view.Portals())
        {
            const bool itsFloor = !portal.mChantCells.empty() && view.StretchOf(portal.mChantCells.front()) == view.StretchOf(under);
            if (itsFloor && Bot::GameSide::Now().MudokonRunsIntoAPortal(FP_FromInteger(std::abs(map.Nodes()[static_cast<std::size_t>(under)].mX - portal.mX)), FP_FromInteger(0)))
            {
                by.push_back(portal.mId);
            }
        }
        for (const Mudokon& mud : view.Mudokons())
        {
            if (mud.mAlive && !mud.mRescuedNow && mud.mWalksOn && mud.mCell >= 0 && view.StretchOf(mud.mCell) == view.StretchOf(door))
            {
                offers.Add<CallTo>(mud.mId, lever.mId);
                offers.Add<DropMud>(lever, mud.mId, view.StretchOf(door), view.StretchOf(under), by);
            }
        }
    }
}

} // namespace BotCore
