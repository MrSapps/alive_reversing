#include "PullLever.hpp"
#include "../Line.hpp"
#include <algorithm>

// A lock with a spirit in it is slapped (Exoddus): the part of PullLever that says how.
namespace BotCore {

// With a Scrab about on the lock's floor he is off to the nearest floor it does not come to as soon as the lock is broken (-1: there is none, or no such floor)
Cell PullLever::AwayTo(const View& view) const
{
    const Cell here = view.CellOf(mWho);
    const bool slaps = mLever.mKind == Lever::Kind::eSpirit && !mLever.mBroken && here >= 0;
    const auto by = std::find_if(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& hunter) { return slaps && hunter.mCanBeTaken && !hunter.mEatsMeat && hunter.mCell >= 0 && view.StretchOf(hunter.mCell) == view.StretchOf(here); });
    const std::vector<Cell> floors = by == view.Hunters().end() ? std::vector<Cell>() : view.Rests(by->mCell, here, false, 1);
    return floors.empty() ? -1 : floors[0];
}

Line PullLever::Slap(const View& view, bool faceLeft) const
{
    Line line = {Step::Face(faceLeft), Step::HoldUntil(Bot::Btn::eSpeak5, Dead(mLever.mId))};
    const Cell away = AwayTo(view);
    if (away >= 0)
    {
        // (it throws him back a cell or so as it breaks)
        line.push_back(Step::Until(HeStands()));
        const Line up = WayLine(view.Map(), view.WayEdges(view.CellOf(mWho), away, true), Bot::Gait::eRun);
        line.insert(line.end(), up.begin(), up.end());
    }
    return line;
}

Cell PullLever::EndCell(const View& view, std::size_t) const
{
    const Cell away = AwayTo(view);
    return away >= 0 ? away : view.CellOf(mWho);
}

} // namespace BotCore
