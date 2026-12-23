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

// WHERE: the lifts the chain goes over: which of them are here, moving, worked by a mover.
std::optional<TaskStep> GoToTask::FindTheLiftsOnTheRunningJumpChain(Walking& walk)
{
    const Way& way = *walk.mWay;
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;

    const World& world = bot.GetWorld();
    walk.mLiftHere = nav.Nodes()[cur].mLiftStop;
    const s32& liftHere = walk.mLiftHere;
    walk.mLastStop = 0;
    std::size_t& lastStop = walk.mLastStop;
    walk.mAny = false;
    bool& any = walk.mAny;
    walk.mMoved = false;
    bool& moved = walk.mMoved;
    walk.mAllHere = true;
    bool& allHere = walk.mAllHere;
    walk.mMovered = false;
    bool& movered = walk.mMovered;
    walk.mWatched = true;
    bool& watched = walk.mWatched;
    walk.mFirstStop = path.size();
    std::size_t& firstStop = walk.mFirstStop;
    std::vector<std::pair<s32, s32>>& stops = walk.mStops;
    for (std::size_t k = 0; k <= last && k < path.size(); k++)
    {
        const NavNode& to = nav.Nodes()[nav.Edges()[path[k]].mTo];
        if (to.mLiftStop < 0 || to.mLiftStop == liftHere)
        {
            continue;
        }
        const NavFeature& stop = nav.Input().mFeatures[to.mLiftStop];
        any = true;
        lastStop = k;
        firstStop = std::min(firstStop, k);
        if (!world.LiftAtStop(stop.mX1, stop.mX2, to.mY, stop.mA != 0))
        {
            mLiftAway.insert(to.mLiftStop);
            mLiftCame.erase(to.mLiftStop);
            allHere = false;
        }
        else if (mLiftCame.count(to.mLiftStop) == 0)
        {
            mLiftCame[to.mLiftStop] = abe.mFrame;
        }
        moved = moved || mLiftAway.count(to.mLiftStop) != 0;
        // (a mover's switch is on the stop it brings the lift to: any stop of the column)
        s32 switches = 0;
        // (a mover takes its lift to its stop when its switch goes on and back when it goes off, and no more: one
        // whose switches haven't changed in a while stays where it is until something turns them over. The bot
        // sees every switch, on whatever screen. The final Zulag: the lift of 1150, its mover's switch set by the
        // wheels of 8011 250 frames before, watched 130 frames more with the Mudokons he was leading to it.)
        bool quiet = true;
        for (const NavFeature& other : nav.Input().mFeatures)
        {
            if (other.mKind == stop.mKind && std::abs(other.mX1 - stop.mX1) <= 2 && other.mSwitch > 1)
            {
                movered = true;
                switches = switches * 31 + other.mSwitch * 2 + (world.Switch(other.mSwitch) ? 1 : 0);
                s32 since = 0;
                bot.SwitchCycles(other.mSwitch, &since);
                quiet = quiet && since >= 300;
            }
        }
        // (only one there to be seen: one off the screens there are is where it was last seen, and watching that
        // shows nothing. Watched once its screen is liftHere. The final Zulag: the lifts of 1237,1240 watched from
        // 1337,1500 a screen under them, 130 frames by the Mudokons he was leading there.)
        bool live = false;
        for (const LiftAt& lift : world.mLifts)
        {
            live = live || std::abs(lift.mX1 + lift.mX2 - stop.mX1 - stop.mX2) <= 24;
        }
        if (live)
        {
            stops.push_back({to.mLiftStop, switches});
        }
        watched = watched && (!live || quiet || bot.LiftSeenStill(to.mLiftStop, switches));
    }
    return std::nullopt;
}

} // namespace Bot
