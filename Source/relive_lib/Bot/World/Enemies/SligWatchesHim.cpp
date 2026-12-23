// Whether the Sligs on a Mudokon's floor let him speak to it or slap it (WorldView)
#include "../WorldView.hpp"
#include "../../Bot.hpp"
#include "../../NavGraph.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../SligCycle.hpp"
#include <cstdlib>

namespace Bot {

// Where the Mudokon is: its live place, or the one it stands at
static s32 MudokonX(const Entity& mud)
{
    return mud.mLive ? mud.mLiveX : mud.CentreX();
}

static s32 MudokonY(const Entity& mud)
{
    return mud.mLive ? mud.mLiveY : mud.mY2;
}

// Abe is on the Mudokon's floor and near it
static bool IsNearOnItsFloor(const AbeState& abe, const Entity& mud)
{
    return std::abs(abe.mY - MudokonY(mud)) <= 45 && std::abs(abe.mX - MudokonX(mud)) <= 450;
}

bool WorldView::SligNeverLeavesTheScreenOf(const Entity& mud, SligScreen screen) const
{
    const s32 x = MudokonX(mud);
    const s32 y = MudokonY(mud);
    if (!IsNearOnItsFloor(mBot.Abe(), mud))
    {
        return false;
    }
    for (const SligAt& slig : mBot.GetWorld().mSligs)
    {
        if (slig.mAsleep || slig.mPossessed || slig.mHalf != mud.mHalf || std::abs(slig.mY - y) > 45 || std::abs(slig.mX - x) >= 450 || !mBot.BeatStaysOnScreen(slig))
        {
            continue;
        }
        const NavGraph& map = mBot.Nav();
        if (screen == SligScreen::eTheMudokons && map.CameraOf(slig.mX, slig.mY - 5) != map.CameraOf(x, y - 5))
        {
            continue;
        }
        return true;
    }
    return false;
}

SligWatch WorldView::SligsWatching(const Entity& mud, s32 quietNeeded, s32 heldFor, SligScreen screen) const
{
    const bool waitedLongEnough = heldFor > kMostFramesHeldForSligs;
    if (mBot.QuietFrames(MudokonX(mud), MudokonY(mud), mud.mHalf) >= quietNeeded || waitedLongEnough || !IsNearOnItsFloor(mBot.Abe(), mud))
    {
        return SligWatch::eNothingToWaitFor;
    }
    return SligNeverLeavesTheScreenOf(mud, screen) ? SligWatch::eNeverLeavesTheScreen : SligWatch::eWaitForItsBack;
}

bool WorldView::NoQuietForAWordFromAnotherFloor(const Entity& mud, s32 quietNeeded) const
{
    return std::abs(mBot.Abe().mY - MudokonY(mud)) > 45 && mBot.QuietForWord(MudokonY(mud), mud.mHalf) < quietNeeded;
}

bool WorldView::ASligInTheBackgroundWatches(s32 x, s32 y, bool half, s32 frames) const
{
    const NavGraph& map = mBot.Nav();
    const s32 node = map.NodeAt(x, y, half);
    if (node < 0 || map.Nodes()[node].mZCover || !GoToTask::ZShooterAbout(map, mBot.GetWorld(), x, y))
    {
        return false;
    }
    const SligCycle& cycle = mBot.GetSligCycle();
    return cycle.Key() != mBot.Abe().mPath * 65536 + map.CameraOf(x, y - 5) || cycle.WatchedFor(x, frames);
}

} // namespace Bot
