#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"


namespace BotAe {

// (and the reach of its beat on its floor, for the beam's sweep about it: its Scrab bounds' ends, or where it is)
static std::pair<s32, s32> GreeterBeat(const World& world, s32 x, s32 y)
{
    s32 lo = x;
    s32 hi = x;
    s32 leftEnd = -100000;
    s32 rightEnd = 100000;
    for (const std::pair<s32, s32>& b : world.mScrabBoundsLeft)
    {
        if (std::abs(b.second - y) <= 30 && b.first < x)
        {
            leftEnd = std::max(leftEnd, b.first + 23);
        }
    }
    for (const std::pair<s32, s32>& b : world.mScrabBoundsRight)
    {
        if (std::abs(b.second - y) <= 30 && b.first > x)
        {
            rightEnd = std::min(rightEnd, b.first - 23);
        }
    }
    lo = leftEnd > -100000 && x - leftEnd < 600 ? leftEnd : x - 300;
    hi = rightEnd < 100000 && rightEnd - x < 600 ? rightEnd : x + 300;
    return {lo, hi};
}

// AE: along a Greeter's floor to the hoist past it: walk onto its screen and stop, to see it first.
std::optional<TaskStep> GoToTask::WalkOntoAGreetersScreenAndStop(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;

    // (AE, saving them: along a Greeter's floor to the hoist up off it, past the Greeter: "On the next screen, there
    // isn't any cover. You have to run past the Greeter and hoist up to the door before he zaps you. Wait until his
    // beam is on his left side before doing this, so you'll already be past him when you alert him to your presence."
    // Not seen until its screen is: walked onto that screen and stopped (still, its beam does not see him), and from
    // there ZWatched's Greeter rule times the way on from the cover. FeeCo's path 10, Terminal 5's
    // last Greeter (beat 514..646): run in from 787 as it appeared heading for him with its beam in front, it had him
    // at 699 and zapped him at 641, six times the same, and Terminal 5's #2008 and #2009 were not saved.)
    if (!atGoal && bot.IsAe() && bot.SavesMudokons() && !path.empty() && nav.Edges()[path[0]].mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[nav.Edges()[path[0]].mTo].mY - nav.Nodes()[cur].mY) <= 5)
    {
        const World& world = bot.GetWorld();
        const NavNode& here = nav.Nodes()[cur];
        const s32 dir = nav.Nodes()[nav.Edges()[path[0]].mTo].mX < here.mX ? -1 : 1;
        std::size_t endIdx = 0;
        while (endIdx + 1 < path.size())
        {
            const NavEdge& e = nav.Edges()[path[endIdx + 1]];
            if (e.mKind != EdgeKind::eWalk || std::abs(nav.Nodes()[e.mTo].mY - here.mY) > 5 || (nav.Nodes()[e.mTo].mX - nav.Nodes()[e.mFrom].mX) * dir <= 0)
            {
                break;
            }
            endIdx++;
        }
        const s32 endX = nav.Nodes()[nav.Edges()[path[endIdx]].mTo].mX;
        const bool toHoist = endIdx + 1 < path.size() && nav.Edges()[path[endIdx + 1]].mKind == EdgeKind::eHoistUp;
        for (const Entity& g : toHoist ? world.mEntities : NoneOf<Entity>())
        {
            const s32 gy = g.mLive ? g.mLiveY : g.mY2;
            const s32 gx = g.mLive ? g.mLiveX : g.CentreX();
            if (g.mKind != EntityKind::eGreeter || g.mGone || g.mHalf != here.mHalf || std::abs(gy - here.mY) > 20 || (gx - here.mX) * dir <= 0 || (g.mLive && (g.mState == 3 || g.mState == 4 || g.mState == 6)))
            {
                continue;
            }
            const std::pair<s32, s32> beat = GreeterBeat(world, gx, gy);
            const s32 zoneLo = beat.first - 95;
            const s32 zoneHi = beat.second + 95;
            if (std::max(here.mX, endX) < zoneLo || std::min(here.mX, endX) > zoneHi)
            {
                continue;
            }
            const s32 gCam = nav.CameraOf(gx, gy - 5);
            if (!g.mLive)
            {
                // (onto its screen and no further, at a walk: from the last cells before it, so that the way up to there is
                // as it was. From 1362 on the far side of the crate the walk to 737 went by the rolls and the falls.)
                for (std::size_t k = 0; k <= endIdx && k < 3; k++)
                {
                    const NavNode& n = nav.Nodes()[nav.Edges()[path[k]].mTo];
                    if (nav.CameraOf(n.mX, n.mY - 5) == gCam && nav.CameraOf(here.mX, here.mY - 5) != gCam)
                    {
                        bot.Log("Greeter#" + std::to_string(g.mId) + " on the way to the hoist at " + std::to_string(endX) + ": onto its screen to " + std::to_string(n.mX) + " to see it first");
                        mLastEdge = -1;
                        return TaskStep::Do(Prim::MoveTo(n.mX, Gait::eWalk));
                    }
                }
                continue;
            }
            // (seen: ZWatched times the way on from here, with its own rule for a Greeter before a hoist, from the cover
            // by it. Played out here as a run to the hoist instead (v80..v82), it took the walks of the whole corridor
            // for that run, from 1437 past each Greeter in turn, and died 15 times at 1437.)
        }
    }
    return std::nullopt;
}

} // namespace BotAe
