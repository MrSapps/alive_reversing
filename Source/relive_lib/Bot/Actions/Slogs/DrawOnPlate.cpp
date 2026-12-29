#include "DrawOnPlate.hpp"
#include "../Use/StepOn.hpp"
#include "../Items/Throw.hpp"
#include <algorithm>

namespace BotCore {

static const std::size_t kCellsTried = 5; // search: the cells of his floor he throws from, his own first

Facts DrawOnPlate::ExpectedResult() const
{
    Facts changes = StepOn::ChangesOf(mPlate);
    changes.push_back(Changed(mEater.mStopKey));
    return changes;
}

Lines DrawOnPlate::InputToPerform(const WorldView& view) const
{
    Lines lines;
    const Cell here = view.CellOf(Who::Abe());
    for (const Cell cell : Throw::CellsOfHisFloor(view, kCellsTried))
    {
        const bool left = mPlate.mX < view.Map().Nodes()[static_cast<std::size_t>(cell)].mX;
        const u32 ahead = left ? Bot::Btn::eLeft : Bot::Btn::eRight;
        for (const u32 aim : {ahead, static_cast<u32>(Bot::Btn::eUp), static_cast<u32>(Bot::Btn::eDown)})
        {
            Line line = cell == here ? Line() : Line{Step::MoveTo(cell, Bot::Gait::eRun)};
            line.insert(line.end(), {Step::Face(left), Step::Hold(Bot::Btn::eThrow, 1), Step::HoldUntil(Bot::Btn::eThrow | aim, Thrown(Throwing::eLetsGo)), Step::Until(SwitchIs(mPlate.mSwitch, mPlate.mValueAfterPull))});
            lines.push_back(line);
        }
    }
    return lines;
}

void DrawOnPlate::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Lever& plate : view.Steps())
    {
        for (const Target& eater : plate.mByAnyone && !view.IsTrue(SwitchIs(plate.mSwitch, plate.mValueAfterPull)) ? view.Targets() : std::vector<Target>())
        {
            const auto its = std::find_if(view.Hunters().begin(), view.Hunters().end(), [&eater](const Hunter& hunter) { return hunter.mId == eater.mId; });
            if (eater.mAnyEats && its != view.Hunters().end() && its->mCell >= 0 && view.FloorOf(its->mCell) == view.FloorOf(plate.mStands[0].mCell))
            {
                offers.Add<DrawOnPlate>(eater, plate);
            }
        }
    }
}

} // namespace BotCore
