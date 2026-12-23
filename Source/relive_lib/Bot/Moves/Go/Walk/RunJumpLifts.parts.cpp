#include <cmath>
#include "../../../Actions/TaskBase.hpp"
#include "../../../Actions/Sligs/ClearSlig.hpp"
#include "../../GoTo.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../Actions/TaskHelpers.hpp"

#include "Walking.hpp"

namespace Bot {

// WHEN: lifts a mover works are watched a while first (130 frames), to see whether they come and go.
std::optional<TaskStep> GoToTask::WatchTheLiftsAMoverWorksBeforeTheChain(Walking& walk)
{
    const Way& way = *walk.mWay;
    const AbeState& abe = way.mAbe;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    bool& any = walk.mAny;
    bool& moved = walk.mMoved;
    bool& movered = walk.mMovered;
    bool& watched = walk.mWatched;
    std::size_t& firstStop = walk.mFirstStop;
    std::vector<std::pair<s32, s32>>& stops = walk.mStops;

    // (ones a mover works are watched a while first, to see whether they come and go; once, as the switches are.
    // On the way to them meanwhile, short of the first: stood still to watch, the final Zulag's two Mudokons
    // waited 130 frames with him at 1337,1500 before he led them to the lifts of 1237,1240.)
    const s32 watchedFor = mLiftWatchFrom < 0 ? 0 : static_cast<s32>(abe.mFrame) - mLiftWatchFrom;
    if (any && movered && !moved && !watched && watchedFor >= 130)
    {
        for (const std::pair<s32, s32>& stop : stops)
        {
            bot.NoteLiftStill(stop.first, stop.second);
        }
    }
    // (not while chased: run from, there is no standing still to watch them. The Rupture Farms return's path 7, run from
    // the Slig the lift brings down to the ledge it walks under: stood 90 frames at 465,1273 by it watching the lift
    // of 74, and shot.)
    if (any && movered && !moved && !watched && watchedFor < 130 && !mChased)
    {
        if (mLiftWatchFrom < 0)
        {
            mLiftWatchFrom = static_cast<s32>(abe.mFrame);
            bot.Log("lifts a mover works ahead: watching whether they come and go");
        }
        if (firstStop == 0)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        last = std::min(last, firstStop - 1);
    }
    return std::nullopt;
}

// WHEN: waited for until all of them have just come, then crossed at a run in one go, the led ones with him.
std::optional<TaskStep> GoToTask::WaitUntilTheLiftsAreAllJustCome(Walking& walk)
{
    const Way& way = *walk.mWay;
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& run = walk.mRun;
    const s32& liftHere = walk.mLiftHere;
    std::size_t& lastStop = walk.mLastStop;
    bool& any = walk.mAny;
    bool& moved = walk.mMoved;
    bool& allHere = walk.mAllHere;

    if (any && moved)
    {
        bool fresh = allHere;
        for (std::size_t k = 0; fresh && k <= lastStop; k++)
        {
            const NavNode& to = nav.Nodes()[nav.Edges()[path[k]].mTo];
            fresh = to.mLiftStop < 0 || to.mLiftStop == liftHere || mLiftAway.count(to.mLiftStop) == 0 || abe.mFrame - mLiftCame[to.mLiftStop] <= 12;
        }
        if (!fresh && mLiftWaits < 1200)
        {
            if (mLiftWaits++ == 0)
            {
                bot.Log("lifts ahead come and go: waiting for them all to have just come");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        mLiftWaits = 0;
        const std::size_t to = std::min(run, lastStop + 1);
        // (where they end in a drop off the last of them the same way, off it at a run with no stop: stopped on
        // it, he rode it away. The final Zulag: off the end of 2075..2151 onto the lift that waits at 1240.)
        if (run == lastStop && run + 1 < path.size() && nav.Edges()[path[run + 1]].mKind == EdgeKind::eFall && nav.Edges()[path[run + 1]].mLeft == first.mLeft)
        {
            bot.Log("the lifts ahead have come: across at a run and off the end of the last");
            mLastEdge = path[run + 1];
            Prim off = Prim::WalkOff(first.mLeft);
            off.mRunOff = 1;
            return TaskStep::Do(off);
        }
        bot.Log("the lifts ahead have come: across at a run to " + std::to_string(nav.Nodes()[nav.Edges()[path[to]].mTo].mX));
        Prim go = Prim::MoveTo(nav.Nodes()[nav.Edges()[path[to]].mTo].mX, Gait::eRun);
        go.mKeen = true;
        return TaskStep::Do(go);
    }
    return std::nullopt;
}

} // namespace Bot
