#include "PullLever.hpp"
#include "../Line.hpp"
#include <algorithm>

// A lock with a spirit in it is slapped (Exoddus): the part of PullLever that says how.
namespace BotCore {

// With a Scrab about on the lock's floor: the nearest floor it does not come to (-1: there is none, or no such floor)
Cell PullLever::AwayTo(const View& view) const
{
    const Cell here = view.CellOf(mWho);
    const bool slaps = mLever.mKind == Lever::Kind::eSpirit && !mLever.mBroken && here >= 0;
    const auto by = std::find_if(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& hunter) { return slaps && hunter.mCanBeTaken && !hunter.mEatsMeat && hunter.mCell >= 0 && view.StretchOf(hunter.mCell) == view.StretchOf(here); });
    const std::vector<Cell> floors = by == view.Hunters().end() ? std::vector<Cell>() : view.Rests(by->mCell, here, false, 1);
    return floors.empty() ? -1 : floors[0];
}

// He stays by it until its switch has turned; the second way, with a Scrab about, is to be off to another floor as soon as it is broken. Which of them he lives through is
// the game's to say: on the way off there may be somebody else (Mudanchee 6: a Fleech)
Lines PullLever::Slaps(const View& view, bool faceLeft) const
{
    const Line stays = {Step::Face(faceLeft), Step::HoldUntil(Bot::Btn::eSpeak5, Dead(mLever.mId))};
    const Cell away = AwayTo(view);
    if (away < 0)
    {
        return {stays};
    }
    Line leaves = stays;
    // (it throws him back a cell or so as it breaks)
    leaves.push_back(Step::Until(HeStands()));
    const Line up = WayLine(view.Map(), view.WayEdges(view.CellOf(mWho), away, true), Bot::Gait::eRun);
    leaves.insert(leaves.end(), up.begin(), up.end());
    return {stays, leaves};
}

Cell PullLever::EndCell(const View& view, std::size_t variant) const
{
    const Cell away = variant > 0 ? AwayTo(view) : -1;
    return away >= 0 ? away : view.CellOf(mWho);
}

} // namespace BotCore
