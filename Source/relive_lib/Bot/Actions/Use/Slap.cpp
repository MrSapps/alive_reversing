#include "PullLever.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>

// A lock with a spirit in it is slapped (Exoddus): the part of PullLever that says how.
namespace BotCore {

// A Scrab on the floor of that cell (null: there is none)
const Hunter* PullLever::ScrabBy(const WorldView& view, Cell cell)
{
    const auto by = std::find_if(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& hunter) { return cell >= 0 && hunter.mCanBeTaken && !hunter.mEatsMeat && hunter.mCell >= 0 && view.FloorOf(hunter.mCell) == view.FloorOf(cell); });
    return by == view.Hunters().end() ? nullptr : &*by;
}

// The nearest floor the Scrab about does not come to (-1: there is no Scrab, or no such floor)
Cell PullLever::AwayTo(const WorldView& view) const
{
    const Cell here = view.CellOf(mWho);
    const Hunter* by = ScrabBy(view, here);
    const std::vector<Cell> floors = by ? view.Rests(by->mCell, here, false, 1) : std::vector<Cell>();
    return floors.empty() ? -1 : floors[0];
}

// He stays by it until its switch has turned. To be off as soon as it is broken is an action of its own: on the way there may be somebody else (Mudanchee 6: a Fleech), and
// each has one line, so that it is played on with what comes before and after it
Lines PullLever::Slap(const WorldView& view, bool faceLeft) const
{
    Line line = {Step::Face(faceLeft), Step::HoldUntil(Bot::Btn::eSpeak5, Dead(mLever.mId))};
    if (mLeaves)
    {
        const Cell away = AwayTo(view);
        if (away < 0)
        {
            return {};
        }
        // (it throws him back a cell or so as it breaks)
        line.push_back(Step::Until(HeStands()));
        const Line off = WayLine(view.Map(), view.WayEdges(view.CellOf(mWho), away, true), Bot::Gait::eRun);
        line.insert(line.end(), off.begin(), off.end());
    }
    return {line};
}

Cell PullLever::EndCell(const WorldView& view, std::size_t) const
{
    return mLeaves ? AwayTo(view) : view.CellOf(mWho);
}

void PullLever::FindSlapAndLeave(const WorldView& view, const Lever& lever, PossibleActions& offers)
{
    const bool scrab = std::any_of(lever.mStands.begin(), lever.mStands.end(), [&view](const Lever::Stand& stand) { return ScrabBy(view, stand.mCell) != nullptr; });
    if (lever.mKind == Lever::Kind::eSpirit && !lever.mBroken && scrab)
    {
        offers.Add<PullLever>(Who::Abe(), lever, std::vector<RingTarget>(), false, true);
    }
}

} // namespace BotCore
