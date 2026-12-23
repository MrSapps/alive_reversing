#include <cmath>
#include "../Actions/TaskBase.hpp"
#include "../Actions/Sligs/ClearSlig.hpp"
#include "GoTo.hpp"
#include "../BeatWay.hpp"
#include "../ZWindow.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include "../ThrowArc.hpp"
#include "../FartFlight.hpp"
#include "../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../Actions/TaskHelpers.hpp"

namespace BotAe {

bool GoToTask::StopSlidesIntoWall(const NavGraph& nav, const NavNode& stopAt, bool left)
{
    const s32 cell = NavGraph::GridStep(stopAt.mHalf);
    return nav.WalledStanding(stopAt.mX, stopAt.mX + (left ? -4 : 4) * cell, stopAt.mY, stopAt.mHalf);
}

bool GoToTask::TurnsFrom(const SligAt& slig, s32 x)
{
    // (5 turns where it stands, and faces the other way when that is done)
    return slig.mMotion == 5 && (x < slig.mX) == slig.mFacingLeft;
}

s32 GoToTask::StopBefore(const NavGraph& nav, const World& world, const std::vector<s32>& path)
{
    const NavEdge& first = nav.Edges()[path[0]];
    for (std::size_t k = 0; k < path.size() && k < 12; k++)
    {
        const NavEdge& e = nav.Edges()[path[k]];
        if (e.mKind != EdgeKind::eWalk || e.mLeft != first.mLeft)
        {
            break;
        }
        if (Domain::TooFastToWalk(nav, world, nav.Nodes()[e.mTo]))
        {
            return k == 0 || Domain::TooFastToWalk(nav, world, nav.Nodes()[e.mFrom]) ? -1 : nav.Nodes()[e.mFrom].mX;
        }
    }
    return -1;
}

bool GoToTask::TurnedBack(s32 node)
{
    if (node < 0 || node == mTurnCell)
    {
        return false;
    }
    mTurnBacks = node == mTurnPrev ? mTurnBacks + 1 : 0;
    mTurnPrev = mTurnCell;
    mTurnCell = node;
    return mTurnBacks >= kTurnBacksMax;
}

// AO: a cell where Abe stood still is in an invisible zone, by his idle frame's box (VGetBoundingRect, 22 either side of
// him: 1592..1636 at 1614), which IsInInvisibleZone wants all inside the zone. Narrower than NavGraph's mHidden, which is
// for him on the move. The Stock Yards' path 3, camera 5: the zones of 1462..1512 and 1312..1364 under the Slig's beat
// hide him stood at 1489 and at 1339, and nowhere else between the shadow at the screen's right end and its left edge.
static bool AoStillCover(const NavGraph& nav, const NavNode& n)
{
    const s32 w = n.mHalf ? 11 : 22;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eInvisibleZone && n.mX - w >= f.mX1 && n.mX + w <= f.mX2 && n.mY >= f.mY1 + NavGraph::ZoneTall(nav.Input(), false) && n.mY <= f.mY2 + 4)
        {
            return true;
        }
    }
    return false;
}

TaskStep GoToTask::WalkStep(Bot& bot, const std::string& lastFailed, const Way& way)
{
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    const s32 cur = way.mCur;
    std::vector<s32>& path = way.mPath;
    const bool led = way.mLed;
    const std::size_t sweepStop = way.mSweepStop;
    const bool sweepWalk = way.mSweepWalk;
    const std::size_t sweepRoll = way.mSweepRoll;
    const NavEdge& first = way.mFirst;
    // (AO: a running jump whose run-up starts on the first cell of a screen, at the end of the walk onto it from the other
    // screen, or back at it, he being past it already: no stop there, at a run from where he is and off at its takeoff. That
    // cell can't be stood on: come onto it from the other screen he is a cell or two past it before he stands, and a walk
    // back onto it takes him over the edge again. The Rupture Farms return's path 3, Zulag 2's door 1, the jump over the
    // mines of 1477..1526 from 1264: from 1314 back to 1264, out at 615 and in again at 1289, for ever. Measured by hand
    // (rfr/h3k*.txt, h3j*.txt): at a run from 615 over the edge, or from a stand at 1314, off at 1439 or 1464 he is over them
    // onto 1589..1614.)
    if (!bot.IsAe() && abe.mOnGround)
    {
        for (std::size_t k = 0; k < path.size() && k < 6; k++)
        {
            const NavEdge& e = nav.Edges()[path[k]];
            if (e.mKind == EdgeKind::eRunJump)
            {
                const NavNode& start = nav.Nodes()[e.mFrom];
                const s32 dir = e.mLeft ? -1 : 1;
                const bool ahead = (e.mX - abe.mX) * dir > 0;
                // (the screen's first cell, and he on the other screen by its edge or on this one past it)
                const bool across = nav.CameraOf(abe.mX, abe.mY - 5) != nav.CameraOf(start.mX, start.mY - 5);
                if (nav.AtScreenEdge(e.mFrom) && ahead && start.mHalf == abe.mHalfScale && ((across && k <= 2) || (abe.mX - start.mX) * dir > 0))
                {
                    mLastEdge = path[k];
                    Prim jump = Prim::RunJump(e.mX, e.mLeft);
                    jump.mX2 = e.mX2;
                    jump.mX3 = e.mX3;
                    return TaskStep::Do(jump);
                }
                break;
            }
            if (e.mKind != EdgeKind::eWalk)
            {
                break;
            }
        }
    }
    // (AO: a walk along plain floor the way of a running jump that comes next, its takeoff three cells or more ahead: the
    // walk and the jump in one, at a run, as the Slog's chase takes it. Run to the cell its run-up starts from, the stop
    // slid him two to three cells past it, under the ledge and out of the run-up. The Rupture Farms return's path 10: run
    // from 315 for the jump at 1389 up to the ledge of 1464,216, he stood at 1464,316, the Slig of 1539 turned to him, and
    // the way off its floor was back three cells for the run-up: shot at 1375. The way the Slog chased him, the same jump
    // from the run caught the ledge every time.)
    // (AO: in a hurry, with his own bird portal open at the end of the walk: a running jump asked for with it three cells ahead is taken into it
    // (Abe::CheckForPortalAndRunJump), and that is the way in with a Scrab after him, no walk back to a cell to stand in it. The Scrabanian
    // Temple's path 8, the last way back: landed at 1514 past the portal's cell of 1489, and caught on the walk back.)
    if (!bot.IsAe() && mHurry && abe.mOnGround && !led)
    {
        const bool left = first.mLeft;
        for (std::size_t k = 0; k < path.size() && k < 8; k++)
        {
            const NavEdge& e = nav.Edges()[path[k]];
            if (e.mKind == EdgeKind::ePortal && e.mFeature >= 0)
            {
                s32 takeoff = 0;
                if (PortalJump(bot.GetWorld(), nav, e, abe.mX, left, abe.mHalfScale, &takeoff))
                {
                    bot.Log("a running jump into his open bird portal from " + std::to_string(takeoff) + ": taken in at a run");
                    mLastEdge = path[k];
                    return TaskStep::Do(Prim::RunJump(takeoff, left));
                }
                break;
            }
            if (e.mKind != EdgeKind::eWalk || e.mLeft != left)
            {
                break;
            }
        }
    }
    if (!bot.IsAe() && abe.mOnGround && !led && !bot.GetBombCycle().Any())
    {
        s32 k = RunIntoJump(nav, path, abe.mX, abe.mHalfScale);
        // (not past a Slig seen on that floor: the walk's own way by it, sneaked or waited for, is the way)
        for (const SligAt& slig : k >= 0 ? bot.GetWorld().mSligs : NoneOf<SligAt>())
        {
            const s32 takeoff = nav.Nodes()[nav.Edges()[path[static_cast<std::size_t>(k)]].mFrom].mX;
            if (!slig.mPossessed && slig.mHalf == abe.mHalfScale && std::abs(slig.mY - abe.mY) <= 45 && slig.mX >= std::min(abe.mX, takeoff) - 200 && slig.mX <= std::max(abe.mX, takeoff) + 200)
            {
                k = -1;
            }
        }
        // (AO: not a jump that takes off facing an open bird portal three cells on: he jumps into it instead. Rupture Farms'
        // path 15, the pit of the portal of 8761: chanted open for the way back, the run into the jump at 8682 up the hoist
        // of 8732 took him through it to 8582,316, and the rock sack's ledge was out of reach.)
        if (k >= 0)
        {
            const NavEdge& e = nav.Edges()[path[static_cast<std::size_t>(k)]];
            const s32 takeoff = e.mKind == EdgeKind::eHoistUp ? nav.Nodes()[e.mFrom].mX - (first.mLeft ? -1 : 1) * 2 * NavGraph::GridStep(abe.mHalfScale) : e.mX;
            if (JumpIntoOpenPortal(bot.GetWorld(), nav, takeoff, nav.Nodes()[e.mFrom].mY, first.mLeft, abe.mHalfScale))
            {
                if (mRunIntoJumpTold != -2 - path[static_cast<std::size_t>(k)])
                {
                    mRunIntoJumpTold = -2 - path[static_cast<std::size_t>(k)];
                    bot.Log("no running jump at " + std::to_string(takeoff) + ": an open bird portal ahead would take him in; walked instead");
                }
                k = -1;
            }
        }
        if (k >= 0)
        {
            const NavEdge& e = nav.Edges()[path[static_cast<std::size_t>(k)]];
            const bool hoist = e.mKind == EdgeKind::eHoistUp;
            const bool left = first.mLeft;
            const s32 takeoff = hoist ? nav.Nodes()[e.mFrom].mX - (left ? -1 : 1) * 2 * NavGraph::GridStep(abe.mHalfScale) : e.mX;
            if (mRunIntoJumpTold != path[static_cast<std::size_t>(k)])
            {
                mRunIntoJumpTold = path[static_cast<std::size_t>(k)];
                bot.Log("on at a run into the running jump at " + std::to_string(takeoff) + " to " + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + (hoist ? " up the hoist" : "") + ", no stop before it");
            }
            mLastEdge = path[static_cast<std::size_t>(k)];
            Prim jump = Prim::RunJump(takeoff, left);
            if (!hoist)
            {
                jump.mX2 = e.mX2;
                jump.mX3 = e.mX3;
            }
            return TaskStep::Do(jump);
        }
    }
    // (AO: back a cell for a run up to a running jump (RunJumpStep): the walk to its takeoff and the jump in one, at a run)
    if (mJumpBackedUp && !bot.IsAe() && path.size() >= 2 && nav.Edges()[path[1]].mKind == EdgeKind::eRunJump && nav.Edges()[path[1]].mLeft == first.mLeft)
    {
        mJumpBackedUp = false;
        const NavEdge& jumpEdge = nav.Edges()[path[1]];
        mLastEdge = path[1];
        Prim jump = Prim::RunJump(jumpEdge.mX, jumpEdge.mLeft);
        jump.mX2 = jumpEdge.mX2;
        jump.mX3 = jumpEdge.mX3;
        return TaskStep::Do(jump);
    }
    // AO, in a hurry: a walk to the foot of a hoist that is climbed next, two to four cells on, is a running jump that
    // catches it instead, with no stop under it. The Scrabs' nest, with the Scrab that jumps each gap after him: "jump to
    // the ledge on the right and climb up", down at 2513 off the gap and up at 2588. (Measured in the Barracks' war room:
    // from a stand, in the air two cells on, hung from the hoist's ledge a cell after.)
    if (mHurry && !bot.IsAe() && abe.mOnGround)
    {
        std::size_t k = 0;
        while (k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eWalk && nav.Edges()[path[k]].mLeft == first.mLeft)
        {
            k++;
        }
        // (only a hoist grabbed facing the way he runs: the nest's at 7483, the right end of the lever's ledge, is grabbed
        // facing left, and the jump at it from the left went on under the ledge)
        const s32 hoistFeature = k < path.size() ? nav.Edges()[path[k]].mFeature : -1;
        const bool faces = hoistFeature >= 0 && (nav.Input().mFeatures[hoistFeature].mDir == 2 || (nav.Input().mFeatures[hoistFeature].mDir == 0) == first.mLeft);
        // (one grabbed the other way, further off: at a run to it, not a roll past it, and up held as he stands there:
        // the game turns him and he climbs, no wait. The nest's camera 11, its Scrab in 29 frames behind him.)
        if (k > 0 && k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eHoistUp && !faces)
        {
            const s32 dir = first.mLeft ? -1 : 1;
            const s32 foot = nav.Nodes()[nav.Edges()[path[k]].mFrom].mX;
            const s32 cell = NavGraph::GridStep(abe.mHalfScale);
            const s32 ahead = (foot - abe.mX) * dir;
            if (ahead > 6 * cell)
            {
                bot.Log("in a hurry: at a run to the hoist at " + std::to_string(foot) + ", the stop's slide under it");
                Prim run = Prim::MoveTo(foot, Gait::eRun);
                run.mKeen = true;
                // (not up at once with a Scrab on this floor, that can run after him by the time he is there: ClimbStep
                // times it. The nest's camera 11: its floor Scrab still turned to go after him as he set off.)
                // (then the run is only the walk to its foot, the edge it is learnt by: taken for the hoist, a stop at its
                // foot was a hoist that "led to 7483,798, not 7483,700" and the way on was gone)
                mLastEdge = path[k - 1];
                if (ScrabRunsAt(bot.GetWorld(), foot, nav.Nodes()[nav.Edges()[path[k]].mFrom].mY, abe.mHalfScale, true) < 0)
                {
                    run.mAfter = Btn::eUp;
                    mLastEdge = path[k];
                }
                return TaskStep::Do(run);
            }
        }
        // (a running jump through a hoist catches its ledge only where the graph has that jump to the ledge: a ledge with no edge to catch in the air is
        // only had from under, up held. The Scrabanian Temple's path 8: the right ledge at 1564 was flown over from 1514, and it was the portal at 1603.)
        bool jumpCatches = false;
        if (k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eHoistUp)
        {
            for (const NavEdge& e : nav.Edges())
            {
                jumpCatches = jumpCatches || (e.mKind == EdgeKind::eRunJump && e.mTo == nav.Edges()[path[k]].mTo);
            }
        }
        if (k > 0 && k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eHoistUp && faces && (jumpCatches || bot.IsAe()))
        {
            const s32 dir = first.mLeft ? -1 : 1;
            const s32 cell = NavGraph::GridStep(abe.mHalfScale);
            const s32 foot = nav.Nodes()[nav.Edges()[path[k]].mFrom].mX;
            const s32 ahead = (foot - abe.mX) * dir;
            // (the jump is asked for at his run-up's first run frame: from a stand a cell and a half on from where he stands, from a run where he
            // is, at the take-off at the soonest: and an open portal of his own within three cells of that takes it)
            const s32 takeoffX = foot - dir * 2 * cell;
            const bool running = abe.mMove == Move::eRun;
            const s32 acceptX = ((takeoffX - abe.mX) * dir > 0 ? takeoffX : abe.mX) + (running ? 0 : dir * 18);
            const bool portalAhead = OpenPortalWithin(bot.GetWorld(), nav, acceptX, nav.Nodes()[nav.Edges()[path[k]].mFrom].mY, first.mLeft, abe.mHalfScale, 3);
            if (ahead >= 2 * cell && ahead <= 4 * cell && !portalAhead)
            {
                bot.Log("in a hurry: up the hoist at " + std::to_string(foot) + " with a running jump, no stop under it");
                return TaskStep::Do(Prim::RunJump(foot - dir * 2 * cell, first.mLeft));
            }
            // (further off: on at a run into the jump, not on past it with a roll or a slide to a stop. The nest's camera 11,
            // run and rolled to the hoist at 7483 from 6609, on to 7508 and back, and the Scrab had him.)
            if (ahead > 4 * cell && !portalAhead)
            {
                // (the run there and the jump as one: a stop from a run slides two to four cells, run to 7408 he slid to
                // 7508. A running jump that goes through a hoist he faces catches its ledge, NavGraph::AddRunJumps.)
                bot.Log("in a hurry: on at a run and up the hoist at " + std::to_string(foot) + " with a running jump");
                return TaskStep::Do(Prim::RunJump(foot - dir * 2 * cell, first.mLeft));
            }
        }
    }
    // As far as the walk goes the same way
    // (and not on through an electric wall that others can turn on while he walks to it: he stops before it and
    // looks again. Zulag 13: the Mudokons under him go over the plates of its walls' switches behind him.)
    const auto othersSet = [&](s32 edge)
    {
        const s32 feature = nav.Edges()[edge].mFeature;
        if (feature < 0 || nav.Input().mFeatures[feature].mKind != FeatureKind::eBarrier || !nav.Input().mFeatures[feature].mBeam)
        {
            return false;
        }
        for (const Entity& plate : bot.GetWorld().mEntities)
        {
            if (plate.mKind == EntityKind::eFootSwitch && !plate.mGone && plate.mInputs[0] == 1 && plate.mSwitch == nav.Input().mFeatures[feature].mSwitch)
            {
                return true;
            }
        }
        return false;
    };
    std::size_t run = 0;
    while (run + 1 < path.size() && nav.Edges()[path[run + 1]].mKind == EdgeKind::eWalk && nav.Edges()[path[run + 1]].mLeft == first.mLeft)
    {
        run++;
    }
    std::size_t wall = 0;
    while (wall <= run && !othersSet(path[wall]))
    {
        wall++;
    }
    // (one of those he stops two cells short of, and goes from there through the whole of it and a cell on in one
    // go: the cell next to it is in its reach, and a cell in it one to die in. Zulag 13: at 1362 by the wall at
    // 1375, and at 2012 in the one at 2000, as the Mudokons under him turned them on.)
    // Not while a Mudokon that follows him is near a plate that works it, about to go over it.
    if (wall <= run && wall <= 1 && mWallWaits < 150)
    {
        const s32 sw = nav.Input().mFeatures[nav.Edges()[path[wall]].mFeature].mSwitch;
        bool near = false;
        for (const Entity& mud : bot.GetWorld().mEntities)
        {
            if (mud.mKind != EntityKind::eMudokon || mud.mGone || !mud.mLive || !mud.mFollowing)
            {
                continue;
            }
            for (const Entity& plate : bot.GetWorld().mEntities)
            {
                near = near || (plate.mKind == EntityKind::eFootSwitch && !plate.mGone && plate.mInputs[0] == 1 && plate.mSwitch == sw && std::abs(mud.mLiveY - plate.mY2) <= 30 && std::abs(mud.mLiveX - plate.CentreX()) < 75);
            }
        }
        if (near)
        {
            if (mWallWaits++ == 0)
            {
                bot.Log("a Mudokon following him is by a plate that works the electric wall ahead: waits");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    mWallWaits = 0;
    std::size_t last = run;
    if (wall <= run && wall <= 1)
    {
        last = wall;
        while (last + 1 <= run && nav.Edges()[path[last + 1]].mFeature == nav.Edges()[path[wall]].mFeature)
        {
            last++;
        }
        last = std::min(run, last + 1);
    }
    else if (wall <= run)
    {
        last = wall - 2;
    }
    // (running jumps with no stop between, which are only there with a flying Slig about: straight into
    // them from the run, without the stop at the cell the run-up would begin at)
    if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eRunJump && nav.Edges()[path[last + 1]].mX2 != 0 && nav.Edges()[path[last + 1]].mLeft == first.mLeft && sweepStop > last && !led)
    {
        const NavEdge& chain = nav.Edges()[path[last + 1]];
        mLastEdge = path[last + 1];
        Prim jump = Prim::RunJump(chain.mX, chain.mLeft);
        jump.mX2 = chain.mX2;
        jump.mX3 = chain.mX3;
        return TaskStep::Do(jump);
    }
    // Lifts ahead on this walk that come and go by themselves (seen away from their stops while he was at this):
    // waited for until all of them have just come, then crossed at a run in one go, the led ones with him. The
    // final Zulag: "run across the lifts when they're even", 2037 and 2112 of 1120 that its timer moves 60
    // frames on from each time they are even; walked, he went off the end of the second one into its shaft.
    {
        const World& world = bot.GetWorld();
        const s32 here = nav.Nodes()[cur].mLiftStop;
        std::size_t lastStop = 0;
        bool any = false;
        bool moved = false;
        bool allHere = true;
        bool movered = false;
        bool watched = true;
        std::size_t firstStop = path.size();
        std::vector<std::pair<s32, s32>> stops;
        for (std::size_t k = 0; k <= last && k < path.size(); k++)
        {
            const NavNode& to = nav.Nodes()[nav.Edges()[path[k]].mTo];
            if (to.mLiftStop < 0 || to.mLiftStop == here)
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
            // shows nothing. Watched once its screen is here. The final Zulag: the lifts of 1237,1240 watched from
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
        if (any && moved)
        {
            bool fresh = allHere;
            for (std::size_t k = 0; fresh && k <= lastStop; k++)
            {
                const NavNode& to = nav.Nodes()[nav.Edges()[path[k]].mTo];
                fresh = to.mLiftStop < 0 || to.mLiftStop == here || mLiftAway.count(to.mLiftStop) == 0 || abe.mFrame - mLiftCame[to.mLiftStop] <= 12;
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
    }
    if (led)
    {
        last = std::min<std::size_t>(last, 3);
    }
    if (sweepStop <= last)
    {
        last = sweepStop - 1;
    }
    if (sweepRoll > 0)
    {
        return TaskStep::Do(Prim::MoveTo(nav.Nodes()[nav.Edges()[path[std::min(last, sweepRoll - 1)]].mTo].mX, Gait::eRoll));
    }
    // AO: a step from one screen's floor to the next's (the game puts him across what lies between) that
    // leaves fewer than four cells to where this ends is no place for a run: he comes out of it at
    // speed with no room to stop, and off a ledge's end. Up to it as ever, and over it at a walk.
    // (not where he is not to stop at all, chased on into a running jump after it: the Paramonian Temple's escape, cams 6
    // and 9, over 4336 -> 3687 into the jump over the gap at 3612, over 1264 -> 615 into the jump up to the ledge at 440.
    // Walked over, he stopped past the edge, and the Paramites after him or below had him.)
    const bool runOnInto = mChased && last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eRunJump && nav.Edges()[path[last + 1]].mLeft == first.mLeft;
    if (!bot.IsAe() && !runOnInto)
    {
        const s32 step = NavGraph::GridStep(nav.Nodes()[cur].mHalf);
        for (std::size_t k = 0; k <= last; k++)
        {
            const NavEdge& e = nav.Edges()[path[k]];
            if (std::abs(nav.Nodes()[e.mTo].mX - nav.Nodes()[e.mFrom].mX) > 3 * step && last - k < 4)
            {
                if (k == 0)
                {
                    return TaskStep::Do(Prim::MoveTo(nav.Nodes()[nav.Edges()[path[last]].mTo].mX, Gait::eWalk));
                }
                // (and where the cell before the step over is in the screen's void past its edge, where the pilot takes a walk
                // to it as done as soon as he is by it (Pilot's MoveTo): on over the edge at a walk. The Rupture Farms return's
                // path 11: told to walk to 2288,316, 240 into its screen, he stood at 2338 with the walk done every frame for
                // 400 frames, three times, and the path was given up.)
                const s32 beforeX = nav.Nodes()[e.mFrom].mX;
                const s32 camX = (beforeX >= 0 ? beforeX / 1024 : (beforeX - 1023) / 1024) * 1024;
                // (as far as over it, that is, and no further, with what follows still to say how and when: the Sligs, the
                // shadows. Gone on at once, he walked from 2463 to 615 by the Stock Yards' path 3 Slig of 1314, out of the
                // shadow at 1614 and into its sight.)
                if (beforeX - camX < 256 || beforeX - camX > 624)
                {
                    last = k;
                    break;
                }
                last = k - 1;
                break;
            }
        }
    }
    // AE: a Slig that stands guard between him and a hoist three cells on: up it by a running jump
    if (last + 1 < path.size() && nav.Edges()[path[last]].mTo == nav.Edges()[path[last + 1]].mFrom)
    {
        const s32 takeoff = JumpUpPastGuard(nav, bot.GetWorld(), cur, nav.Edges()[path[last + 1]], mHurry);
        if (takeoff != 0)
        {
            bot.Log("past the Slig that stands guard at a running jump from " + std::to_string(takeoff) + " that catches the hoist behind it");
            mLastEdge = path[last + 1];
            // (past one that waits for a noise: it hears the run and turns to him, and one hit is certain. 11 frames to the hang and the
            // pull up after, about 35 in all; no failed try. A second hit is.)
            const SligAt* heard = Sentry(bot.GetWorld(), nav.Nodes()[cur].mX, nav.Nodes()[cur].mY, nav.Nodes()[cur].mHalf);
            if (heard && heard->mWaitsForNoise)
            {
                bot.ExpectAHit(kHitExpectedFrames);
            }
            return TaskStep::Do(Prim::RunJump(takeoff, first.mLeft));
        }
    }
    // AE: a Slig that stands guard on this floor between him and a well, its back to him: through it at a
    // run and into the well without stopping. The run is heard, and it turns to it, which is nine frames it
    // sees nothing in; by then he is past it and sliding into the well, where nothing hurts him. Measured
    // in the Barracks' first path, up the hoist at 1987,1400 behind the guard at 1962 with the well at
    // 1912: in the well 12 frames after the run began, not hit. (Hopped, he lands on the well and stands
    // there: dead. Walked or sneaked he is in front of it for a second.)
    if (bot.IsAe() && last + 1 < path.size())
    {
        const NavEdge& into = nav.Edges()[path[last + 1]];
        const NavNode& from = nav.Nodes()[cur];
        const NavNode& end = nav.Nodes()[nav.Edges()[path[last]].mTo];
        const s32 way = first.mLeft ? -1 : 1;
        const SligAt* guard = Sentry(bot.GetWorld(), from.mX, from.mY, from.mHalf);
        if (into.mKind == EdgeKind::eWell && into.mWell >= 0 && guard && (guard->mX - from.mX) * way > 0 && (end.mX - guard->mX) * way > 0 && (end.mX - from.mX) * way >= 3 * NavGraph::GridStep(from.mHalf) &&
            guard->mFacingLeft == first.mLeft)
        {
            const NavFeature& well = nav.Input().mFeatures[into.mWell];
            bot.Log("past the Slig that stands at " + std::to_string(guard->mX) + " at a run and into the well at " + std::to_string(end.mX) + " without stopping");
            mLastEdge = path[last + 1];
            return TaskStep::Do(Prim::RunWell(way > 0 ? well.mX1 : well.mX2, way < 0));
        }
    }
    // Sligs on this floor: quietly near a sleeping one, and past one that is awake only where he can't see
    bool sneak = false;
    bool slurgRun = false;
    bool slogSneak = false;
    s32 slurgStop = -1;
    bool overhead = false;
    bool zRun = false;
    bool zHold = false;
    s32 trailX = 0;
    bool outrun = false;
    const NavNode& here = nav.Nodes()[cur];
    const s32 cell = NavGraph::GridStep(here.mHalf);
    bool dash = false;
    bool pastItAny = false;
    bool nearsItAny = false;
    // (AO: a Slog awake that an invisible switch on the way ahead sets on him, its anger switch: at a run from here,
    // over the switch and on. Snuck up to it, he was caught as he got going. Zulag 2's path 10, the Slog on the ledge
    // over the door and the switch of 453..578: "Run to the right and jump to a hidden ledge above the Employee
    // Status Screen".)
    for (const Entity& slog : nav.Input().mIsAe ? NoneOf<Entity>() : bot.GetWorld().mEntities)
    {
        if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mInputs[5] <= 1 || bot.GetWorld().Switch(slog.mInputs[5]) != 0)
        {
            continue;
        }
        for (std::size_t i = 0; i < path.size() && i < 20 && !outrun; i++)
        {
            const NavNode& at = nav.Nodes()[nav.Edges()[path[i]].mTo];
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                if (f.mKind == FeatureKind::eSwitchZone && f.mSwitch == slog.mInputs[5] && f.mA == 0 && at.mX >= f.mX1 && at.mX <= f.mX2 && at.mY >= f.mY1 - 10 && at.mY <= f.mY2 + 10)
                {
                    outrun = true;
                }
            }
        }
    }
    for (const SligAt& slig : bot.GetWorld().Threats())
    {
        // A sortie, and this one has walked off his screen: nothing of it to mind until it is back
        if (bot.IsAe() && bot.Dashing() && slig.mSeen && ClearSligTask::SligAbout(nav, slig, here.mX, here.mY, here.mHalf) == 3)
        {
            dash = true;
            continue;
        }
        // A sleeping one hears steps on any floor of its screen; one that is awake sees along its own
        // AO: one awake in the background of his screen shoots into the foreground at what it faces, its
        // delay after it first faces it (Slig.cpp: VIsFacingMe, no invisible zone, no Z cover). Noise has
        // nothing to do with it and bullet walls don't stop it. Its three shots are aimed behind where
        // he runs (Bullet.cpp: his x less two frames of his speed, and 32, 16 and 0 towards the Slig),
        // so they hit one who runs towards it or stands, and miss one who runs away from it. The way
        // by: behind its back while it walks ahead of him, and past it at a run when it stands at the
        // end of its beat, so that it is behind him when it shoots. He doesn't start towards one that
        // faces him. Rupture Farms' path 18, first screen.
        if (!bot.IsAe() && !slig.mPossessed && !slig.mAsleep && slig.mHalf != here.mHalf && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(here.mX, here.mY - 5))
        {
            // (one that shoots into the foreground is ZCrossing's alone: not waited for here, which stood him in the open in the middle of a leg)
            if (slig.mZShoot && !abe.mRiding)
            {
                continue;
            }
            const s32 way = first.mLeft ? -1 : 1;
            const bool facesHim = slig.mMotion == 5 || slig.mFacingLeft == (here.mX < slig.mX);
            const bool ahead = (slig.mX - here.mX) * way > 0;
            if (!ahead || (!facesHim && slig.mMotion == 0 && std::abs(slig.mX - here.mX) <= 3 * cell))
            {
                zRun = true;
            }
            else
            {
                overhead = true;
                zHold = facesHim;
                trailX = slig.mX - way * 40;
            }
            continue;
        }
        if (slig.mPossessed || (!slig.mAsleep && (slig.mHalf != here.mHalf || std::abs(slig.mY - here.mY) > 45)))
        {
            continue;
        }
        const s32 sligCam = nav.CameraOf(slig.mX, slig.mY - 5);
        // One that is awake and walking is on Abe's screen before long: a screen and a half of its floor
        // either way is as good as seen
        const s32 reach = slig.mAsleep || !slig.mSeen ? 0 : 600;
        const auto close = [&](s32 x)
        {
            if (slig.mAsleep && slig.mWake > 0)
            {
                // (what wakes it is a noise this near; two cells more for where a step ends)
                return nav.CameraOf(x, here.mY - 5) == sligCam && std::abs(x - slig.mX) <= slig.mWake + 2 * cell;
            }
            return nav.CameraOf(x, here.mY - 5) == sligCam || std::abs(x - slig.mX) < reach;
        };
        // (AO: and a cell he is hidden in stood still is cover to stop in, from which the next stretch is timed again: the
        // Stock Yards' path 3, from the shadow at 1614 to the one of 1489 as the Slig walks off left, there while it goes
        // by him to its right end and back, to the one of 1339 as it walks off left again, and off its screen as it walks
        // away right. Its beat leaves no time for any two of those at once.)
        const auto open = [&](const NavNode& n)
        {
            return !n.mHidden && (bot.IsAe() || slig.mAsleep || !AoStillCover(nav, n)) && close(n.mX);
        };
        bool near = close(here.mX);
        for (std::size_t i = 0; i <= last; i++)
        {
            near = near || close(nav.Nodes()[nav.Edges()[path[i]].mTo].mX);
        }
        if (!near)
        {
            continue;
        }
        // (not past it from its front to behind its back: the wait before it shoots is for what it comes on
        // as it walks. A footstep behind it alerts it, and alerted it turns and shoots at once. The Mines'
        // path 1 at 3187,1400: run past, shot 13 frames after it began to turn, a cell short of the shadow.)
        bool pastIt = false;
        if (!slig.mAsleep && slig.mFacingLeft == (here.mX < slig.mX))
        {
            for (std::size_t i = 0; i <= last; i++)
            {
                const s32 x = nav.Nodes()[nav.Edges()[path[i]].mTo].mX;
                pastIt = pastIt || ((x < slig.mX) != (here.mX < slig.mX) && !nav.Nodes()[nav.Edges()[path[i]].mTo].mHidden);
            }
        }
        // (nor past it from behind as it walks on, into its sight on its screen: it turns at its beat's end, or at his
        // footsteps, with him in front of it. Scrabania's path 6: on after the Slig walking to the lever at 1389, by its
        // beat's end at 1395, and past it to the lever.)
        if (!nav.Input().mIsAe && !slig.mAsleep && slig.mFacingLeft == (here.mX > slig.mX))
        {
            for (std::size_t i = 0; i <= last; i++)
            {
                const NavNode& n = nav.Nodes()[nav.Edges()[path[i]].mTo];
                pastIt = pastIt || ((n.mX < slig.mX) != (here.mX < slig.mX) && !n.mHidden && nav.CameraOf(n.mX, n.mY - 5) == sligCam);
            }
        }
        // (nor to a stop by it: the wait is cut short by one that he comes at from within three cells, Brain_SpottedEnemy's
        // VIsObj_GettingNear_On_X and VIsObjNearby, in both games. AO's Stock Yards' path 1: run for the hoist at 1389
        // that the Slig stood by, shot 14 frames after it saw him. A run on by it is the run it was measured for.)
        const s32 endX = nav.Nodes()[nav.Edges()[path[last]].mTo].mX;
        bool nearsIt = std::abs(endX - slig.mX) <= 4 * cell && std::abs(endX - slig.mX) < std::abs(here.mX - slig.mX);
        // (nor where he is in front of it, out in the open, for longer than it waits: from the first such cell to the
        // leg's end at what a run comes to with its stop, 4.5 a frame, and what he does there after. The same path: run
        // past the two from behind to that hoist, shot as he went up it, 53 frames after he was by them.)
        // (up to where he is off its screen or in a shadow: only a stop in its sight has the 25 more)
        const auto inSight = [&](std::size_t i)
        {
            const NavNode& n = nav.Nodes()[nav.Edges()[path[i]].mTo];
            return !n.mHidden && nav.CameraOf(n.mX, n.mY - 5) == sligCam;
        };
        for (std::size_t i = 0; i <= last && !nearsIt; i++)
        {
            const NavNode& n = nav.Nodes()[nav.Edges()[path[i]].mTo];
            if (inSight(i) && (n.mX < slig.mX) == slig.mFacingLeft)
            {
                std::size_t k = i;
                while (k < last && inSight(k + 1))
                {
                    k++;
                }
                nearsIt = std::abs(nav.Nodes()[nav.Edges()[path[k]].mTo].mX - n.mX) * 10 / 45 + (k == last ? 25 : 0) >= slig.mSightDelay;
                break;
            }
        }
        pastItAny = pastItAny || pastIt;
        nearsItAny = nearsItAny || nearsIt;
        if (!slig.mAsleep && slig.mSightDelay >= World::kOutrunDelay && !pastIt && !nearsIt)
        {
            // One that waits before it shoots at what it sees is run from: measured, he is off its screen
            // and up the next hoist before it has caught up, and it shoots at nothing on the way
            outrun = true;
            continue;
        }
        sneak = true;
        if (slig.mAsleep)
        {
            // Stop before its screen, so whatever has to be put right first (a laughing Mudokon in tow) can be
            std::size_t firstIn = 0;
            while (firstIn <= last && !close(nav.Nodes()[nav.Edges()[path[firstIn]].mTo].mX))
            {
                firstIn++;
            }
            // (a few cells before it, to have room for that)
            if (firstIn > 3 && firstIn <= last && !close(here.mX))
            {
                last = firstIn - 4;
            }
            continue;
        }
        // The cells ahead up to the first he could see Abe in
        std::size_t firstOpen = 0;
        while (firstOpen <= last && !open(nav.Nodes()[nav.Edges()[path[firstOpen]].mTo]))
        {
            firstOpen++;
        }
        if (firstOpen > last)
        {
            continue;
        }
        if (firstOpen > 0)
        {
            last = firstOpen - 1;
            continue;
        }
        // Out in the open next: only behind his back, as far as the next cover
        std::size_t lastOpen = 0;
        while (lastOpen + 1 <= last && open(nav.Nodes()[nav.Edges()[path[lastOpen + 1]].mTo]))
        {
            lastOpen++;
        }
        bool behind = true;
        for (std::size_t i = 0; i <= lastOpen; i++)
        {
            const s32 x = nav.Nodes()[nav.Edges()[path[i]].mTo].mX;
            behind = behind && (slig.mFacingLeft ? x > slig.mX + cell / 2 : x < slig.mX - cell / 2);
        }
        // AO: behind its back is behind it as it walks away from him, and with the time for it. It turns
        // at the end of its beat, two cells short of the bound, after its wait there: what it has left to
        // walk at 2.7 a frame and that wait have to cover his way to the next cover at a sneak's 2.5.
        // He is the slower, so he stays behind it. Path 18's fourth screen: begun as it stood at its
        // beat's end, it turned with him between the two invisible zones.
        // (AE: tried the same with its beat's ends, Feeco's path 9, and it was worse, 7 deaths for 3. What
        // it has there instead: one that stands or turns has not got its back to him, it is about to
        // have its front. One that stood at its beat's end turned as he came out of the shadow at 737
        // for the one at 637, two cells in the open.)
        // (unless it has only just come to stand with its back to all of his way, and stands for long:
        // BeatPause is the least it stands at an end of its beat. The Barracks' path 7: the one by the
        // boom machine walks two cells and stands 120 frames and more each way, never anything else.)
        Stood* stood = nullptr;
        if (slig.mMotion == 0)
        {
            const u32 now = bot.Abe().mFrame;
            for (Stood& s : mStood)
            {
                if (s.mX == slig.mX && s.mLeft == slig.mFacingLeft)
                {
                    stood = &s;
                }
            }
            if (!stood)
            {
                mStood.push_back({slig.mX, slig.mFacingLeft, now, now});
                stood = &mStood.back();
            }
            if (now - stood->mLast > 12)
            {
                stood->mSince = now;
            }
            stood->mLast = now;
        }
        if (bot.IsAe() && (slig.mMotion == 0 || slig.mMotion == 5))
        {
            const s32 need = (static_cast<s32>(lastOpen) + 2) * cell * 10 / 25 + 12;
            const bool long_ = behind && stood && stood->mSince != stood->mLast && slig.mBeatPause - static_cast<s32>(stood->mLast - stood->mSince) >= need + 12;
            behind = long_;
        }
        // And two more ways of being out of its sight for as long as the way to the next cover takes (at a
        // sneak's 2.5 a frame), where its beat is known: it walks ahead of him the way he goes, at 2.77,
        // with enough of its beat left (the cells in front of it are behind it by the time he is in
        // them); or it is on another screen than his whole way and will not be on one of them before he
        // is across (AE: it sees what is on its own screen). Feeco's path 9 with its two Sligs out of
        // step: never both with their backs to him, but one leads him while the other is a screen off.
        if (bot.IsAe() && !behind && slig.mBeatMax > slig.mBeatMin)
        {
            // (one that can shoot him is ZCrossing's, whole: its legs are timed, not waited for or trailed here. This keeps the other-size case.)
            if (slig.mZShoot && !abe.mRiding)
            {
                continue;
            }
            const s32 way = first.mLeft ? -1 : 1;
            const s32 need = (static_cast<s32>(lastOpen) + 2) * cell * 10 / 25 + 12;
            const bool walking = slig.mMotion != 0 && slig.mMotion != 5;
            const s32 left = slig.mFacingLeft ? slig.mX - slig.mBeatMin : slig.mBeatMax - slig.mX;
            if (walking && slig.mFacingLeft == first.mLeft && (slig.mX - here.mX) * way > cell / 2 && std::max(0, left) * 100 / 277 + slig.mBeatPause >= need)
            {
                behind = true;
            }
            const s32 camW = nav.Input().mCamW;
            const s32 farX = nav.Nodes()[nav.Edges()[path[std::min(last, lastOpen + 1)]].mTo].mX;
            const s32 lo = std::min(here.mX, farX) / camW;
            const s32 hi = std::max(here.mX, farX) / camW;
            const s32 at = slig.mX / camW;
            if (at < lo || at > hi)
            {
                // (coming: as far as the edge of the nearest of his screens. Going: its beat's end, its
                // wait there and the way back first.)
                const s32 edge = at > hi ? (hi + 1) * camW : lo * camW;
                const bool coming = slig.mFacingLeft == (at > hi);
                const s32 frames = coming ? std::abs(slig.mX - edge) * 100 / 277
                                          : (std::max(0, left) * 2 + std::abs(slig.mX - edge)) * 100 / 277 + slig.mBeatPause;
                if (frames >= need)
                {
                    behind = true;
                }
            }
        }
        if (!bot.IsAe() && slig.mBeatMax > slig.mBeatMin)
        {
            const s32 way = first.mLeft ? -1 : 1;
            // (as far as it walks: over a screen's edge AO's floors go on 624 nearer than their x, NavGraph::AlongX)
            const s32 alongX = nav.AlongX(slig.mX, slig.mHalf);
            const s32 left = slig.mFacingLeft ? alongX - (nav.AlongX(slig.mBeatMin, slig.mHalf) + 2 * cell) : (nav.AlongX(slig.mBeatMax, slig.mHalf) - 2 * cell) - alongX;
            const s32 need = (static_cast<s32>(lastOpen) + 2) * cell * 10 / 25 + 12;
            // (ahead of him and going his way, or behind him and going the other)
            const bool away = slig.mFacingLeft == first.mLeft ? (slig.mX - here.mX) * way > cell / 2 : (here.mX - slig.mX) * way > cell / 2;
            // (and when it stops, it has a cell more to walk to a stand, stands that end's own pause and takes
            // kSligTurnFaces to come round. Measured in the Stock Yards' path 1: with its beat's left bound at 1350 it
            // stopped walking at 1400 and stood at 1364 or 1389.)
            const s32 pause = slig.mFacingLeft ? slig.mPauseLeft : slig.mPauseRight;
            // (one that waits before it shoots longer than the last of it takes, the two cells and the margin into
            // cover, has only to come round after he is at the last open cell: there he doesn't come at it, so it
            // waits, Brain_SpottedEnemy)
            const s32 last2 = 2 * cell * 10 / 25 + 12;
            // (and what he stands there for, where the way ends out in the open: Scrabania's path 6, the lever at 1389
            // by the Slig's beat's end)
            const s32 stand = lastOpen + 1 >= path.size() ? mStand : 0;
            const s32 needNow = (slig.mSightDelay >= last2 ? need - last2 + cell * 10 / 25 + 4 : need) + stand;
            behind = away && (std::max(0, left) + cell) * 10 / 27 + pause + World::kSligTurnFaces >= needNow;
        }
        const bool safeHere = !open(here);
        // (one not about yet can't be watched: nothing to wait for)
        // (AE's are waited out for longer: two out of step come right only once in a while)
        if (!behind && safeHere && slig.mSeen && mHiding < (bot.IsAe() ? 4000 : 1500))
        {
            mHiding += 6;
            mSteps--;
            return TaskStep::Do(Prim::Wait(6));
        }
        // Caught in the open with it coming: back into a shadow on the side away from it, if one is near
        if (!behind && !safeHere && slig.mSeen && mRetreats < 6)
        {
            const s32 away = slig.mX < here.mX ? 1 : -1;
            // (the second cell of it, so whoever follows a cell behind is in it too)
            bool edge = false;
            // (under something low on the way there it is rolled, all of it: no standing up between)
            bool low = false;
            for (s32 k = 1; k <= 8; k++)
            {
                const s32 n = nav.NodeAt(here.mX + away * k * cell, here.mY, here.mHalf, 10);
                if (n < 0 || nav.Nodes()[n].mLine != here.mLine)
                {
                    break;
                }
                low = low || nav.Nodes()[n].mLow;
                if (nav.Nodes()[n].mHidden && (edge || nav.Nodes()[n].mLow))
                {
                    mRetreats++;
                    mSteps--;
                    return TaskStep::Do(Prim::MoveTo(nav.Nodes()[n].mX, low ? Gait::eRoll : Gait::eWalk));
                }
                edge = nav.Nodes()[n].mHidden;
            }
        }
        last = std::min(last, lastOpen + 1);
    }
    mHiding = 0;
    // No further than the cell before a Slurg
    for (std::size_t i = 1; i <= last && mSlurgWaits < 80 && !bot.GetWorld().mFleechesAsleep.empty() && !mFleechAwakeHere && !bot.GetWorld().mInvisible; i++)
    {
        const NavNode& cellAt = nav.Nodes()[nav.Edges()[path[i]].mTo];
        if (bot.GetWorld().SlurgBy(cellAt.mX, cellAt.mY, cellAt.mHalf))
        {
            last = i - 1;
            break;
        }
    }
    // No further than the cell before a motion detector's sweep, and walked in it: a step at a time there, each
    // one timed between its passes (Bot::BeamHolds, which only stops him standing or walking). AO's Stock
    // Yards path 6: run into from a screen off, the three over the floor of 233 had him at 4461 every time.
    bool beamWalk = false;
    for (std::size_t i = 0; i <= last && (!bot.GetWorld().mBeams.empty() || !bot.GetWorld().mBeamAreas.empty()); i++)
    {
        const NavNode& cellAt = nav.Nodes()[nav.Edges()[path[i]].mTo];
        if (!bot.GetWorld().BeamSwept(cellAt.mX, cellAt.mY, cellAt.mHalf))
        {
            continue;
        }
        if (i > 0 && !bot.GetWorld().BeamSwept(here.mX, here.mY, here.mHalf))
        {
            last = i - 1;
        }
        else
        {
            beamWalk = true;
        }
        break;
    }
    // AO: the first cell of the next screen is no place to stop: he comes onto it in the middle of a step
    // and is past it before he can, and turning back for it puts him on the last screen again (path
    // 18's fourth screen: to and fro between the two until the Slig came). One cell on.
    // Nor the last cell before it: a walk's stop slides him on over the edge, onto the other screen, and the stop
    // he was making for is then behind him (Stock Yards' path 6: stopped at 4336, out at 3687, and walked back
    // for it into the motion detectors). On over it, and so the cell after it too.
    const auto jump = [&](std::size_t i)
    {
        const NavEdge& e = nav.Edges()[path[i]];
        return e.mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[e.mTo].mX - nav.Nodes()[e.mFrom].mX) > 3 * NavGraph::GridStep(nav.Nodes()[cur].mHalf);
    };
    // (AO: nor on over the edge of the screen of a Slig in the background that shoots into the foreground (Domain::ZShotScreen)
    // where a cover is the first or second cell in: walked into it and stopped there (the rule below takes him one cell on),
    // and ZWatched times the open from there. Run in, he is on its screen before ZWatched sees one, and slides on past the
    // cover into the open. Scrabania's path 6, from the lift at 4611,1757 to the well of 3562: run in over 3687, he slid to
    // 3587 and was shot at 3645 by the Slig of 3603 going back for the cover of 3662, 30 deaths and stuck. Walked
    // in, the guide's "walk behind the rock".)
    if (!bot.IsAe() && !abe.mRiding && !Domain::ZShotScreen(nav, bot.GetWorld(), cur))
    {
        for (std::size_t i = 0; i < last && i + 1 < path.size(); i++)
        {
            const NavEdge& in = nav.Edges()[path[i]];
            const NavEdge& next = nav.Edges()[path[i + 1]];
            if (!jump(i) || in.mLeft != first.mLeft || !Domain::ZShotScreen(nav, bot.GetWorld(), in.mTo))
            {
                continue;
            }
            if (nav.Nodes()[in.mTo].mZCover || (next.mKind == EdgeKind::eWalk && next.mLeft == first.mLeft && nav.Nodes()[next.mTo].mZCover))
            {
                last = i;
            }
            break;
        }
    }
    if (!bot.IsAe() && last + 1 < path.size() && !jump(last) && jump(last + 1) && nav.Edges()[path[last + 1]].mLeft == first.mLeft)
    {
        last++;
    }
    // (and where the way goes on down off the end of the floor at that edge, onto the other screen: walked on off it, as
    // the fall it is. Monsaic Lines' path 1: stopped for at 6384,657, he slid over onto 5754,677 and walked back for it.)
    if (!bot.IsAe() && last + 1 < path.size())
    {
        const NavEdge& off = nav.Edges()[path[last + 1]];
        if (off.mKind == EdgeKind::eFall && off.mLeft == first.mLeft && std::abs(nav.Nodes()[off.mTo].mX - nav.Nodes()[off.mFrom].mX) > 3 * NavGraph::GridStep(nav.Nodes()[cur].mHalf))
        {
            mLastEdge = path[last + 1];
            return TaskStep::Do(Prim::WalkOff(first.mLeft));
        }
    }
    if (!bot.IsAe() && last + 1 < path.size())
    {
        const NavEdge& over = nav.Edges()[path[last]];
        const NavEdge& on = nav.Edges()[path[last + 1]];
        if (std::abs(nav.Nodes()[over.mTo].mX - nav.Nodes()[over.mFrom].mX) > 3 * NavGraph::GridStep(nav.Nodes()[cur].mHalf) && on.mKind == EdgeKind::eWalk && on.mLeft == first.mLeft)
        {
            last++;
        }
    }
    // (AE, saving them all: unseen for a while only, and a low stretch the same way where the walk ends: run to its mouth
    // and on down into the roll, with no stop there. FeeCo's path 3, the power of the lock of 1087,1880 (95 frames and
    // the fade): run to 999, rolled to 937 and stopped, 11 frames coming up out of it and a crouch before the roll on
    // under the fence at 912; the power out at 924 and he was shot at 837 by the Slig of 1037.)
    if (bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mInvisible && bot.UnseenMerged() && last == run && first.mKind == EdgeKind::eWalk && last + 1 < path.size() &&
        nav.Edges()[path[last + 1]].mKind == EdgeKind::eRoll && nav.Edges()[path[last + 1]].mLeft == first.mLeft)
    {
        std::size_t end = last + 1;
        while (end + 1 < path.size() && nav.Edges()[path[end + 1]].mKind == EdgeKind::eRoll && nav.Edges()[path[end + 1]].mLeft == first.mLeft)
        {
            end++;
        }
        const s32 mouth = nav.Nodes()[nav.Edges()[path[last]].mTo].mX;
        if (std::abs(mouth - here.mX) >= 2 * NavGraph::GridStep(here.mHalf))
        {
            Prim roll = Prim::MoveTo(nav.Nodes()[nav.Edges()[path[end]].mTo].mX, Gait::eRoll);
            roll.mRunUp = mouth;
            return TaskStep::Do(roll);
        }
    }
    const NavNode& to = nav.Nodes()[nav.Edges()[path[last]].mTo];
    Gait gait = bot.GaitFor(static_cast<s32>(last) + 1);
    if (gait == Gait::eRun && mTopGait != Gait::eRun)
    {
        gait = mTopGait;
    }
    if (beamWalk && gait == Gait::eRun)
    {
        gait = Gait::eWalk;
    }
    // A run is left for a walk a few cells short of its end (Kinematics::mRunLeave2), counted in the world's x: over
    // a screen's edge those cells aren't there to go, so a stop fewer than that past one is made from a full run
    // (Rupture Farms' path 16: run from 3562 onto the short floor that ends at 4424, stopped for at 4361, he slid
    // off its end). Walked.
    // (with a Slog after him on his floor, run still where the floor goes on past the stop as far as the run slides him:
    // at a walk they catch him. Scrabania's path 9: off the well at 3362 for the portal at 4561, the two from 1386 and 1571
    // after him, walked to the stop at 4336 over the screen's edge, and caught there.)
    bool slogAfter = false;
    for (const SlogAt& slog : bot.GetWorld().mSlogs)
    {
        slogAfter = slogAfter || (slog.mChasing && !slog.mAsleep && std::abs(slog.mY - here.mY) <= 30);
    }
    bool slides = true;
    if (slogAfter)
    {
        const NavNode& stopAt = nav.Nodes()[nav.Edges()[path[last]].mTo];
        const s32 cell = NavGraph::GridStep(stopAt.mHalf);
        const s32 ahead = nav.NodeAt(stopAt.mX + (first.mLeft ? -1 : 1) * (Kinematics{}.mRunLeave2 / 2 + 1) * cell, stopAt.mY, stopAt.mHalf);
        slides = ahead < 0 || nav.Nodes()[ahead].mLine != stopAt.mLine;
    }
    for (std::size_t i = 0; i <= last && gait == Gait::eRun && slides; i++)
    {
        if (jump(i) && static_cast<s32>(last - i) < Kinematics{}.mRunLeave2 / 2)
        {
            gait = Gait::eWalk;
        }
    }
    // A sleeping Fleech within earshot of where he is or is going (150, and a step's length more): quietly
    for (const RockAt& fleech : bot.GetWorld().mFleechesAsleep)
    {
        const s32 reach = (150 + 40) / (here.mHalf ? 2 : 1);
        bool hears = std::abs(fleech.mX - here.mX) <= reach;
        for (std::size_t i = 0; i <= last; i++)
        {
            hears = hears || std::abs(fleech.mX - nav.Nodes()[nav.Edges()[path[i]].mTo].mX) <= reach;
        }
        sneak = sneak || (hears && fleech.mHalf == here.mHalf && nav.CameraOf(fleech.mX, fleech.mY - 5) == nav.CameraOf(here.mX, here.mY - 5));
    }
    // A Slog asleep on the screen he is on or is going onto: quietly. It hears what is on its screen, on any
    // floor of it (Slog.cpp, Brain_1_Idle: a noise in range a frame adds to what wakes it), and comes down
    // to him. On a screen that is not loaded yet it is where the map has it. (Bonewerkz' first annex: "Walk
    // past there, sneaking to the next screen".)
    // (AO too, for the ones the map has asleep below: this was AE's only, and AO's were walked past and woke. The Rupture
    // Farms return's path 8: walked from 1289 past the Slog asleep at 1405, it woke at 1372 and had him, six times over;
    // sneaked past it and the one at 2428, both slept on.)
    {
        const auto onWay = [&](s32 x, s32 y)
        {
            const s32 cam = nav.CameraOf(x, y - 5);
            bool on = cam == nav.CameraOf(here.mX, here.mY - 5);
            for (std::size_t i = 0; i <= last; i++)
            {
                const NavNode& at = nav.Nodes()[nav.Edges()[path[i]].mTo];
                on = on || cam == nav.CameraOf(at.mX, at.mY - 5);
            }
            return on;
        };
        // (only one that wakes at the first noise, its TLV's wake-up anger: the others sleep through a
        // run past, and the Mines and the trials are run past them. Shown, it is the live one that says
        // whether it still sleeps.)
        for (const RockAt& at : bot.GetWorld().mSlogsAsleepAt)
        {
            if (!nav.Input().mIsAe || at.mMotion > kLightSleeper || at.mHalf != here.mHalf || !onWay(at.mX, at.mY))
            {
                continue;
            }
            const bool shown = nav.CameraOf(at.mX, at.mY - 5) == nav.CameraOf(here.mX, here.mY - 5);
            bool asleep = !shown;
            for (const SlogAt& slog : bot.GetWorld().mSlogs)
            {
                asleep = asleep || (shown && slog.mAsleep && std::abs(slog.mX - at.mX) <= 60 && std::abs(slog.mY - at.mY) <= 30);
            }
            sneak = sneak || asleep;
            slogSneak = slogSneak || asleep;
        }
        // (AO: any the map has asleep, each step he walks near one adds to what wakes it: Zulag 3's first path, "sneak to
        // your left so you don't wake the sleeping Slog", the one at 1555)
        for (const Entity& e : bot.GetWorld().mAoSlogsAsleep)
        {
            const s32 ex = e.CentreX();
            if (nav.Input().mIsAe || e.mHalf != here.mHalf || !onWay(ex, e.mY2))
            {
                continue;
            }
            const bool shown = nav.CameraOf(ex, e.mY2 - 5) == nav.CameraOf(here.mX, here.mY - 5);
            bool asleep = !shown;
            for (const SlogAt& slog : bot.GetWorld().mSlogs)
            {
                asleep = asleep || (shown && slog.mAsleep && std::abs(slog.mX - ex) <= 60 && std::abs(slog.mY - e.mY2) <= 30);
            }
            sneak = sneak || asleep;
            slogSneak = slogSneak || asleep;
        }
        // Slurgs on the way: trodden on they are heard however he goes, so the sneak is as far as the cell
        // short of the first, and from there it is a run ("Sneak as close to the Slurgs as you can get,
        // then start running").
        if (slogSneak)
        {
            const s32 way = first.mLeft ? -1 : 1;
            const s32 endX = nav.Nodes()[nav.Edges()[path[last]].mTo].mX;
            s32 nearest = 0;
            bool any = false;
            for (const SlurgAt& slurg : bot.GetWorld().mSlurgs)
            {
                if (slurg.mHalf == here.mHalf && std::abs(slurg.mY - here.mY) <= 14 && (slurg.mX - here.mX) * way > 0 && (endX - slurg.mX) * way > -34 && (!any || (slurg.mX - nearest) * way < 0))
                {
                    any = true;
                    nearest = slurg.mX;
                }
            }
            if (any)
            {
                // (the cell whose far edge is clear of it)
                const s32 stop = nearest - way * (34 + cell / 2 + cell);
                if ((stop - here.mX) * way <= cell / 2)
                {
                    slurgRun = true;
                }
                else
                {
                    slurgStop = stop;
                }
            }
        }
    }
    // (and one asleep on the next screen, which is not there to be seen until he is on it: by where the
    // level has it. The Mudomo vault's path 4: the run from 662,1000 to the lever under three of them at
    // 1012 was begun a screen away and woke them.)
    for (const Entity& e : bot.GetWorld().mEntities)
    {
        if (e.mKind != EntityKind::eFleech || e.mGone || e.mInputs[0] == 0 || e.mHalf != here.mHalf || bot.GetWorld().mFleechKilled.count(e.mId) != 0 ||
            nav.CameraOf(e.CentreX(), e.mY2 - 5) == nav.CameraOf(here.mX, here.mY - 5))
        {
            continue;
        }
        const s32 reach = (150 + 40) / (here.mHalf ? 2 : 1);
        for (std::size_t i = 0; i <= last; i++)
        {
            const NavNode& on = nav.Nodes()[nav.Edges()[path[i]].mTo];
            sneak = sneak || (std::abs(e.CentreX() - on.mX) <= reach && std::abs(e.mY2 - on.mY) <= 200 / (here.mHalf ? 2 : 1) && nav.CameraOf(e.CentreX(), e.mY2 - 5) == nav.CameraOf(on.mX, on.mY - 5));
        }
    }
    // (AO: and a Slig asleep, which a step heard within its TLV's wake distance wakes (Slig::Brain_Sleeping, a walk's
    // noise): Zulag 3's Door #3, path 7, walked past the one at 1453 on the way back to the door, woken, and shot there)
    for (const Entity& e : nav.Input().mIsAe ? NoneOf<Entity>() : bot.GetWorld().mEntities)
    {
        if (e.mKind != EntityKind::eSlig || e.mGone || e.mState != 1 || e.mHalf != here.mHalf || e.mSwitch > 1)
        {
            continue;
        }
        bool asleep = true;
        for (const SligAt& live : bot.GetWorld().mSligs)
        {
            asleep = asleep && !(live.mHalf == e.mHalf && !live.mAsleep && std::abs(live.mX - e.CentreX()) < 120 && std::abs(live.mY - e.mY2) <= 45);
        }
        const s32 reach = (std::max(1, static_cast<s32>(e.mInputs[2])) * NavGraph::GridStep(here.mHalf) + 40);
        for (std::size_t i = 0; asleep && i <= last; i++)
        {
            const NavNode& on = nav.Nodes()[nav.Edges()[path[i]].mTo];
            sneak = sneak || (std::abs(e.CentreX() - on.mX) <= reach && std::abs(e.mY2 - on.mY) <= 60 && nav.CameraOf(e.CentreX(), e.mY2 - 5) == nav.CameraOf(on.mX, on.mY - 5));
        }
    }
    // A flying Slig about and no shadow to stand in (the reflex takes him to one if there is): at a run
    bool flier = false;
    for (const FlierAt& f : bot.GetWorld().mFliers)
    {
        flier = flier || (f.mHalf == here.mHalf && std::abs(f.mY - here.mY) < 220 && std::abs(f.mX - here.mX) < 1000);
    }
    // A Fleech awake on his screen: it crawls faster than he walks and slower than he runs
    bool fleech = false;
    for (const RockAt& f : bot.GetWorld().mFleechesAwake)
    {
        fleech = fleech || (f.mHalf == here.mHalf && nav.CameraOf(f.mX, f.mY - 5) == nav.CameraOf(here.mX, here.mY - 5));
    }
    // (invisible, nothing hears or sees him and the clock is running)
    if (bot.GetWorld().mInvisible)
    {
        sneak = false;
        fleech = true;
    }
    if (mFleechAwakeHere)
    {
        sneak = false;
        fleech = true;
    }
    // AO: a Scrab on a ledge over his floor that is ahead of him, or not far enough behind: waited for where he is until it
    // is, then at a run (below). It stays up there while he is under its ledge, and comes down off it after him.
    // (The Scrabanian Temple's door 8: "The Scrab above won't jump off as long as you stay under the ledge. When the
    // Scrab is to the left then start running right with the Scrab in hot pursuit. Jump to the ledge and pull the
    // lever". Gone at once, it came down at his back as he climbed to the lever.)
    // (not in a hurry: a dash past one is the run without a wait, ScrabWellLureTask's, the nest's camera 10 with the Scrab of
    // its floor coming)
    if (!bot.IsAe() && mLedgeScrabWaits < 600 && !mHurry)
    {
        const s32 way = first.mLeft ? -1 : 1;
        for (const ScrabAt& scrab : bot.GetWorld().mScrabs)
        {
            const bool overHead = scrab.mY < here.mY - 30 && here.mY - scrab.mY <= 150 && nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30) >= 0;
            // (behind him is some 20 back and facing away: its beat there is 4386..4461 over him at 4411)
            const bool behind = (scrab.mX - here.mX) * way <= -20 && scrab.mFacesLeft == (way > 0);
            if (!scrab.mPossessed && scrab.mHalf == here.mHalf && overHead && std::abs(scrab.mX - here.mX) < 700 && !behind)
            {
                if (mLedgeScrabWaits++ == 0)
                {
                    bot.Log("a Scrab on the ledge over him at " + std::to_string(scrab.mX) + "," + std::to_string(scrab.mY) + " is not behind him yet: waiting under it");
                }
                return TaskStep::Do(Prim::Wait(2));
            }
        }
    }
    // A Scrab loose on his floor: there is only running
    bool chased = false;
    bool unseenChase = false;
    // (and unseen with a floor Sligs watch on the way: the power runs out, so it is run like a chase,
    // with no stop for a roll, a drop or a climb. Feeco's path 3 gives 235 frames for a way that takes
    // about that.)
    // (when it is a crossing the power is for: a thing used unseen keeps the pace it was timed at)
    for (std::size_t k = 0; bot.GetWorld().mInvisible && bot.InvisRun() && !chased && k < path.size(); k++)
    {
        const NavNode& ahead = nav.Nodes()[nav.Edges()[path[k]].mTo];
        if (Domain::SligWatched(nav, bot.GetWorld(), ahead.mX, ahead.mY, ahead.mHalf))
        {
            sneak = false;
            fleech = true;
            chased = true;
            unseenChase = true;
        }
    }
    for (const ScrabAt& scrab : bot.GetWorld().mScrabs)
    {
        // (or one in the air over his floor, on its way down to it: the Mudanchee trial's first, let in by
        // the plate that sends him there)
        const bool dropsIn = scrab.mY < here.mY - 30 && scrab.mY > here.mY - 260 && nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30) < 0 &&
                             nav.NodeAt(scrab.mX, here.mY, here.mHalf, 30) >= 0;
        // (AO: or on a ledge over his floor, which it comes down off to him as he goes by under it, and on after him: the
        // Scrabanian Temple's door 8, walked to the lever of 6002 under the one on the ledge at 694, it jumped down on him)
        const bool overHead = !bot.IsAe() && scrab.mY < here.mY - 30 && here.mY - scrab.mY <= 150 && nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30) >= 0;
        if (!scrab.mPossessed && scrab.mHalf == here.mHalf && (std::abs(scrab.mY - here.mY) <= 30 || dropsIn || overHead) && std::abs(scrab.mX - here.mX) < 700)
        {
            // (one shut in behind a gate is no reason to wake the Fleeches he is sneaking by: the
            // Mudanchee vault's path 4, where the run to the lock woke the four asleep round it)
            // (nor one behind a wall)
            if (Domain::GateBetween(nav, bot.GetWorld(), scrab.mX, here.mX, here.mY, here.mHalf) || Domain::WallBetween(nav, scrab.mX, here.mX, here.mY, here.mHalf))
            {
                continue;
            }
            sneak = false;
            fleech = true;
            chased = true;
        }
    }
    // A Slog up on his floor, or about to be, is the same
    for (const SlogAt& slog : bot.GetWorld().mSlogs)
    {
        const s32 slogNode = nav.NodeAt(slog.mX, slog.mY, here.mHalf, 30);
        if ((!slog.mAsleep || slog.mWaking) && std::abs(slog.mY - here.mY) <= 30 && std::abs(slog.mX - here.mX) < 700 && slogNode >= 0 && nav.Nodes()[slogNode].mLine == here.mLine &&
            !Domain::GateBetween(nav, bot.GetWorld(), slog.mX, here.mX, here.mY, here.mHalf) && !Domain::WallBetween(nav, slog.mX, here.mX, here.mY, here.mHalf))
        {
            sneak = false;
            fleech = true;
            chased = true;
        }
    }
    bool pack = false;
    // Paramites that are after him (Paramite.cpp, Brain_2_ChasingAbe: a team of them, or one that was
    // set on him) are the same again, and so are ones on their way down a web to be (brain 3, past its
    // wait: the Mudomo vault's path 3, where the first lock's slap lets two down behind him)
    for (const ParamiteAt& p : bot.GetWorld().mParamites)
    {
        if (!p.mPossessed && (p.mBrain == 2 || (p.mBrain == 3 && p.mSub >= 3)) && p.mHalf == here.mHalf && std::abs(p.mY - here.mY) <= 60 && std::abs(p.mX - here.mX) < 700 &&
            !Domain::GateBetween(nav, bot.GetWorld(), p.mX, here.mX, here.mY, here.mHalf) && !Domain::ParamiteWall(nav, p.mX, here.mX, here.mY, here.mHalf))
        {
            sneak = false;
            fleech = true;
            chased = true;
            pack = true;
        }
    }
    // (AO, saving them: a pack up and about on his floor within its sight, eating or not: no stopping to walk. After meat for a
    // pack he has 258 frames from its first bite before it is done and runs for him: the Paramonian Temple's path 2.)
    if (!bot.IsAe() && bot.SavesMudokons() && bot.AbeNode() >= 0 && Domain::PackAwakeNear(nav, bot.GetWorld(), bot.AbeNode()))
    {
        sneak = false;
        fleech = true;
        chased = true;
    }
    // And so is a crowd of Fleeches that is after him: one or two can be led about, three or more only
    // run from (the Mudomo trial: four let loose at its lever and more woken on every screen)
    {
        s32 after = 0;
        for (const RockAt& f : bot.GetWorld().mFleechesAwake)
        {
            // (not ones a wall keeps from him: Necrum's path 6, the three left behind the door of the room
            // before, 125 off through the wall, had him walk in under the two that sleep over the rings)
            after += f.mChasing && f.mHalf == here.mHalf && std::abs(f.mX - here.mX) < 500 && std::abs(f.mY - here.mY) < 200 && !Domain::ParamiteWall(nav, f.mX, here.mX, here.mY, here.mHalf) ? 1 : 0;
        }
        if (after >= 3)
        {
            sneak = false;
            fleech = true;
            chased = true;
            pack = true;
        }
    }
    // (and once chased in a path, in a hurry for the rest of it: Bot::RecentlyChased)
    // (a pack or a crowd, that is: a Scrab's chase is timed, and its crossings are their own steps)
    if (pack)
    {
        bot.NoteChased();
    }
    else if (bot.RecentlyChased() && !sneak)
    {
        fleech = true;
        chased = true;
    }
    // (and through something that shuts by itself, TimedDoorTask: the trap door of FeeCo's path 9 was
    // missed by ten frames, walked to and walked off)
    chased = chased || bot.TimedRunOn();
    // (or told to be: ScrabLureTask's way into the hang from a ledge web Paramites come down onto)
    if (mChased && !sneak)
    {
        fleech = true;
        chased = true;
    }
    // A pack of Paramites on this floor in the way, a few cells on: over them at a running jump, and on beyond.
    // (The second Mudomo vault: "Jump over the Paramites, go left and stop on the first pressure plate beside the
    // Ghost Lock". Walked or run at they had him, every time.) A running jump is some 16 frames in the air at 7.6 a
    // frame: five cells.
    if (bot.IsAe() && Domain::ParamitePack(nav, bot.GetWorld(), here.mX, here.mY, here.mHalf))
    {
        const s32 way = first.mLeft ? -1 : 1;
        const s32 cell = NavGraph::GridStep(here.mHalf);
        // (the floor on ahead that way, cells of it with nothing between: where the jump comes down, past where this
        // step ends if need be. The lock's plate at 1312 is the far side of the Paramites from the well.)
        s32 along = 0;
        for (s32 k = 1; k <= 7; k++)
        {
            const s32 n = nav.NodeAt(here.mX + way * k * cell, here.mY, here.mHalf, 8);
            if (n < 0 || nav.Nodes()[n].mLine != here.mLine || nav.Nodes()[n].mHazard || Domain::GateBetween(nav, bot.GetWorld(), here.mX, nav.Nodes()[n].mX, here.mY, here.mHalf) ||
                Domain::WallBetween(nav, here.mX, nav.Nodes()[n].mX, here.mY, here.mHalf))
            {
                break;
            }
            along = k;
        }
        s32 nearest = 100000;
        s32 farthest = 0;
        for (const ParamiteAt& p : bot.GetWorld().mParamites)
        {
            const s32 ahead = (p.mX - here.mX) * way;
            if (!p.mPossessed && !p.Hidden() && p.mHalf == here.mHalf && std::abs(p.mY - here.mY) <= 30 && ahead > 0 && !Domain::GateBetween(nav, bot.GetWorld(), p.mX, here.mX, here.mY, here.mHalf))
            {
                nearest = std::min(nearest, ahead);
                farthest = std::max(farthest, ahead);
            }
        }
        // (only a walk that takes him to them or past them: one that stops short leaves them be)
        const s32 reach = path.empty() ? 0 : (nav.Nodes()[nav.Edges()[path.back()].mTo].mX - here.mX) * way;
        const bool toThem = nearest < 100000 && reach >= nearest - cell;
        // (all of them inside the jump's first three and a half cells: it comes down past them. Jumped at from five
        // cells off, he came down on them.)
        if (toThem && along >= 6 && nearest >= cell && farthest <= cell * 7 / 2)
        {
            const s32 takeoff = here.mX + way * cell;
            bot.Log("Paramites " + std::to_string(nearest) + " on along this floor: over them at a running jump from " + std::to_string(takeoff));
            mLastEdge = -1;
            return TaskStep::Do(Prim::RunJump(takeoff, first.mLeft));
        }
        // (further off: on until they are that near, and looked at again there; a move further runs him into them)
        if (toThem && along >= 6 && nearest > cell * 3)
        {
            const s32 to = here.mX + way * std::max(cell, nearest - cell * 3);
            return TaskStep::Do(Prim::MoveTo(to, Gait::eWalk));
        }
    }
    // And no walking the last cells to stop on the right one (a run is left four cells early for that,
    // twenty frames a Scrab does not give): from the run into a roll, which stops where it is told
    if (chased)
    {
        const s32 way = first.mLeft ? -1 : 1;
        // Up a hoist at the end of the run: by the running jump into it from here, if there is one, and
        // not to a stop under it (the walkthrough of the Mudomo trial's last screen: "run right and jump
        // up to the next door". Stopped under the hoist, three Paramites were on him as he stood up.)
        if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eHoistUp)
        {
            const s32 top = nav.Edges()[path[last + 1]].mTo;
            const NavGraph::EdgeCost cost = bot.EdgeCostFn();
            for (s32 i = here.mFirstEdge; i < here.mFirstEdge + here.mEdgeCount; i++)
            {
                const NavEdge& e = nav.Edges()[i];
                if (e.mKind == EdgeKind::eRunJump && e.mTo == top && e.mLeft == first.mLeft && cost(e) >= 0)
                {
                    mLastEdge = i;
                    return TaskStep::Do(Prim::RunJump(e.mX, e.mLeft));
                }
            }
        }
        // Off the end of the floor at the end of the run, where the way goes on down: without stopping
        // for it (the Mudomo vault's path 3: stopped at the end of the 860 floor to walk off it, the two
        // Paramites behind him had him)
        // (with nothing after him, only where the way goes on the same way below: run off, he comes down a
        // cell or two further out, and back from there is time lost. The Mudanchee trial's last room,
        // off 1762,360 for the teleporter behind him: 33 frames, and the power was gone at the lock.)
        // (nor down onto a floor a Scrab can get at him on, from one it cannot, with the power to go unseen in
        // hand and not yet called on: stopped at the end, where it is chanted for before the drop. The Scrab
        // vault's path 2, off 2462,360 to the lock at 2569,460: run off, he chanted on the Scrab's floor
        // and it had him, eight times over.)
        bool chantFirst = false;
        if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eFall)
        {
            const NavNode& top = nav.Nodes()[nav.Edges()[path[last + 1]].mFrom];
            const NavNode& down = nav.Nodes()[nav.Edges()[path[last + 1]].mTo];
            const World& ww = bot.GetWorld();
            chantFirst = !ww.mInvisible && (ww.mInvisCharge || bot.InvisSaved()) && Domain::HuntedAt(nav, ww, down.mX, down.mY, down.mHalf) && !Domain::HuntedAt(nav, ww, top.mX, top.mY, top.mHalf);
        }
        // (a run off the end carries him a quarter of the drop past the walk's landing (measured: 160 down, 40 on; 100 down, 25 on):
        // with a wall there it is a knock-back, 24 frames and no better than a walk off. Mudanchee's Secret 13, off 837,980 down to
        // 912,1140 with the wall of 952 by the landing; the drop to 812,1240 with the wall of 772 is not far enough to reach it.)
        bool runIntoWall = false;
        if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eFall)
        {
            const NavNode& land = nav.Nodes()[nav.Edges()[path[last + 1]].mTo];
            runIntoWall = nav.Walled(land.mX, land.mX + way * ((land.mY - nav.Nodes()[nav.Edges()[path[last + 1]].mFrom].mY + 8) / 4), land.mY, land.mHalf);
            if (runIntoWall)
            {
                bot.Log("a wall by the landing: walked off, not run off");
            }
        }
        const bool onTheSameWay = last + 2 < path.size() && nav.Edges()[path[last + 2]].mLeft == first.mLeft && (nav.Edges()[path[last + 2]].mKind == EdgeKind::eWalk || nav.Edges()[path[last + 2]].mKind == EdgeKind::eRoll || nav.Edges()[path[last + 2]].mKind == EdgeKind::eRunJump);
        if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eFall && nav.Edges()[path[last + 1]].mLeft == first.mLeft && !nav.Edges()[path[last + 1]].mCrouched &&
            !first.mCrouched && first.mKind == EdgeKind::eWalk && (!unseenChase || onTheSameWay) && !chantFirst && runIntoWall && bot.SavesMudokons() && bot.IsAe())
        {
            // (the wall by the landing: not run off, but walked off at once from here, without the stop at the last cell, and out of the
            // landing with the walk held: the hand run of Secret 13 was in the air 13 frames sooner than the bot that stopped at 887)
            bot.Log("a wall by the landing: walked off from here without a stop");
            Prim off = Prim::WalkOff(first.mLeft);
            off.mWalkMax = std::abs(nav.Nodes()[nav.Edges()[path[last + 1]].mFrom].mX - here.mX) + 3 * cell;
            off.mAfter = WalkOutOfLanding(bot, nav, path, last + 1, mPlanSecond);
            mLastEdge = -1;
            return TaskStep::Do(off);
        }
        if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eFall && nav.Edges()[path[last + 1]].mLeft == first.mLeft && !nav.Edges()[path[last + 1]].mCrouched &&
            !first.mCrouched && first.mKind == EdgeKind::eWalk && (!unseenChase || onTheSameWay) && !chantFirst && !runIntoWall)
        {
            bot.Log(std::string("chased: off the end of the floor at a run") + (bot.TimedRunOn() ? " (a timed run)" : bot.RecentlyChased() ? " (chased in this path a while ago)" : ""));
            Prim run = Prim::WalkOff(first.mLeft);
            run.mRunOff = 1;
            run.mAfter = WalkOutOfLanding(bot, nav, path, last + 1, mPlanSecond);
            mLastEdge = -1;
            // (at a run he comes down further out than the walk off that the fall was drawn as: where
            // the fall's end is what he was making for, anywhere on its floor past it will do, and not
            // back to it with them behind him)
            const s32 end = nav.Edges()[path[last + 1]].mTo;
            if (mIsGoal(end))
            {
                const std::function<bool(s32)> was = mIsGoal;
                const NavGraph* g = &nav;
                const s32 line = nav.Nodes()[end].mLine;
                const s32 endX = nav.Nodes()[end].mX;
                mIsGoal = [was, g, line, endX, way](s32 n)
                {
                    return was(n) || (n >= 0 && g->Nodes()[n].mLine == line && (g->Nodes()[n].mX - endX) * way > 0 && (g->Nodes()[n].mX - endX) * way <= 150);
                };
            }
            return TaskStep::Do(run);
        }
        // Into a well at the end of the run without stopping (the walkthrough of the Mudanchee vault's path
        // 5: "jumping into the well without stopping to position yourself, you have to do it on the fly")
        if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eWell && nav.Edges()[path[last + 1]].mWell >= 0 && (to.mX - here.mX) * way >= 3 * cell)
        {
            const NavFeature& well = nav.Input().mFeatures[nav.Edges()[path[last + 1]].mWell];
            mLastEdge = path[last + 1];
            return TaskStep::Do(Prim::RunWell(way > 0 ? well.mX1 : well.mX2, way < 0));
        }
        // (on along the floor into a running jump a few cells on, where the stop the walk was cut at is short of it: one
        // move, the run into the jump. The Scrabanian Temple's door 8, the Scrab behind him: stopped at 6409, the first cell
        // past the screen's edge but one, short of the jump from 6434 up to the lever's ledge, he slid on to the hoist at
        // 6509 and was caught climbing.)
        {
            std::size_t k = last + 1;
            while (k < path.size() && k <= last + 4 && nav.Edges()[path[k]].mKind == EdgeKind::eWalk && nav.Edges()[path[k]].mLeft == first.mLeft &&
                   std::abs(nav.Nodes()[nav.Edges()[path[k]].mTo].mX - nav.Nodes()[nav.Edges()[path[k]].mFrom].mX) <= 3 * cell)
            {
                k++;
            }
            if (k > last + 1 && k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eRunJump && nav.Edges()[path[k]].mLeft == first.mLeft)
            {
                last = k - 1;
            }
        }
        // On under something low: from the run into the roll and through it (the Mudanchee trial's first
        // screen, where the Scrab that drops in behind him is stopped by the block he rolls under)
        std::size_t lowEnd = last;
        while (lowEnd + 1 < path.size() && nav.Edges()[path[lowEnd + 1]].mKind == EdgeKind::eRoll && nav.Edges()[path[lowEnd + 1]].mLeft == first.mLeft)
        {
            lowEnd++;
        }
        // (and on under the next low thing a few cells on, and the next: one roll under the lot. The
        // walkthrough of the Mudomo trial: "Duck under the series of rocks. Be sure to let go of the 'Run'
        // button so you don't stand back up between them")
        for (bool more = lowEnd > last; more;)
        {
            more = false;
            std::size_t j = lowEnd + 1;
            while (j < path.size() && j <= lowEnd + 3 && nav.Edges()[path[j]].mKind == EdgeKind::eWalk && nav.Edges()[path[j]].mLeft == first.mLeft)
            {
                j++;
            }
            if (j < path.size() && j > lowEnd + 1 && nav.Edges()[path[j]].mKind == EdgeKind::eRoll && nav.Edges()[path[j]].mLeft == first.mLeft)
            {
                lowEnd = j;
                while (lowEnd + 1 < path.size() && nav.Edges()[path[lowEnd + 1]].mKind == EdgeKind::eRoll && nav.Edges()[path[lowEnd + 1]].mLeft == first.mLeft)
                {
                    lowEnd++;
                }
                more = true;
            }
        }
        // (and on from there with a running jump the same way: the run-up, the roll under and the jump are
        // one move. The Mudomo trial: "quickly duck again on the next screen, then immediately jump to the
        // ledge above". Stood up at the end of the roll to take his run-up, the Paramites had him.)
        if (lowEnd + 1 < path.size() && nav.Edges()[path[lowEnd + 1]].mKind == EdgeKind::eRunJump && nav.Edges()[path[lowEnd + 1]].mLeft == first.mLeft)
        {
            const s32 takeoff = nav.Edges()[path[lowEnd + 1]].mX;
            // (down in the low part already, or nothing low before the jump: the jump's own run-up, which
            // is rolled where it has to be. Measured: from a stand at 2362 it rolled under and was off
            // at 2462. From a run it does not go down by itself: the run into the roll first, to the
            // first low cell.)
            if (lowEnd == last ? (takeoff - here.mX) * way >= 3 * cell : (abe.mMove == Move::eCrouch || abe.mMove == Move::eRoll || here.mLow))
            {
                mLastEdge = path[lowEnd + 1];
                Prim jump = Prim::RunJump(takeoff, first.mLeft);
                std::size_t on = lowEnd + 2;
                while (on < path.size() && nav.Edges()[path[on]].mKind == EdgeKind::eWalk && nav.Edges()[path[on]].mLeft == first.mLeft)
                {
                    on++;
                }
                jump.mRunOut = nav.Edges()[path[lowEnd + 1]].mFeature < 0 && on >= lowEnd + 8;
                // (in a hurry, on into the jumps after it too: the Scrabs' nest's camera 9, landed on the ledge between
                // its gaps and stopped there, the Scrab that jumped after him had him)
                if (mHurry)
                {
                    jump.mX2 = nav.Edges()[path[lowEnd + 1]].mX2;
                    jump.mX3 = nav.Edges()[path[lowEnd + 1]].mX3;
                    mLastEdge = path[ChainJumps(bot, path, lowEnd + 1, jump, true)];
                }
                // (told to run as if chased, with the way on from where it lands a walk to a hoist up: on from the landing
                // into the running jump that catches that hoist, where one sets off ahead of it (Prim mX2). The Paramonian
                // Temple's escape, cam 6: over the gap to 3512, the way on was the walk to the hoist of 3437; landed and
                // stopped, he slid on past the jump's take-off at 3487, turned back for it, and the Paramites had him.)
                if (mChased && jump.mX2 == 0)
                {
                    std::size_t k = lowEnd + 2;
                    while (k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eWalk && nav.Edges()[path[k]].mLeft == first.mLeft)
                    {
                        k++;
                    }
                    if (k < path.size() && nav.Edges()[path[k]].mKind == EdgeKind::eHoistUp)
                    {
                        const s32 upTo = nav.Edges()[path[k]].mTo;
                        const NavNode& land = nav.Nodes()[nav.Edges()[path[lowEnd + 1]].mTo];
                        const NavGraph::EdgeCost cost = bot.EdgeCostFn();
                        for (std::size_t i = 0; i < nav.Edges().size(); i++)
                        {
                            const NavEdge& c = nav.Edges()[i];
                            if (c.mKind == EdgeKind::eRunJump && c.mTo == upTo && c.mLeft == first.mLeft && c.mFeature >= 0 && nav.Input().mFeatures[c.mFeature].mKind == FeatureKind::eHoist &&
                                nav.Nodes()[c.mFrom].mLine == land.mLine && (c.mX - land.mX) * way >= 0 && cost(c) >= 0)
                            {
                                jump.mX2 = c.mX;
                                bot.Log("on from the landing at " + std::to_string(land.mX) + " into the running jump off " + std::to_string(c.mX) + " up to " + std::to_string(nav.Nodes()[upTo].mX) + "," +
                                        std::to_string(nav.Nodes()[upTo].mY));
                                break;
                            }
                        }
                    }
                }
                return TaskStep::Do(jump);
            }
            if (lowEnd > last && (to.mX - here.mX) * way >= 3 * cell)
            {
                // (to a stop an even number of cells before the take-off: a roll goes two cells at a
                // time and only comes up into the run at the end of one. Begun at 2387 for the take-off at
                // 2462 he rolled on off the end of the floor.)
                const s32 low = nav.Nodes()[nav.Edges()[path[last + 1]].mTo].mX;
                const s32 pairs = ((takeoff - low) * way + 2 * cell - 1) / (2 * cell);
                const s32 stop = takeoff - way * 2 * pairs * cell;
                if ((stop - here.mX) * way >= 3 * cell)
                {
                    // (and on through the roll into the jump, with no stop there: Pilot::StepRunJump)
                    Prim jump = Prim::RunJump(takeoff, first.mLeft);
                    jump.mRunUp = stop - way * 2 * cell;
                    mLastEdge = path[lowEnd + 1];
                    if (mHurry)
                    {
                        jump.mX2 = nav.Edges()[path[lowEnd + 1]].mX2;
                        jump.mX3 = nav.Edges()[path[lowEnd + 1]].mX3;
                        mLastEdge = path[ChainJumps(bot, path, lowEnd + 1, jump, true)];
                    }
                    return TaskStep::Do(jump);
                }
            }
        }
        // (through a gate only if it is one that stands open now: Feeco's path 3, the gap its fence is in)
        s32 gateSwitch = 0;
        s32 gateOpen = 0;
        const bool gated = nav.Condition(nav.Edges()[path[lowEnd]], &gateSwitch, &gateOpen);
        if (lowEnd > last && (to.mX - here.mX) * way >= 3 * cell && (!gated || bot.GetWorld().Switch(gateSwitch) == gateOpen))
        {
            Prim under = Prim::RunRoll(to.mX - way * cell, nav.Nodes()[nav.Edges()[path[lowEnd]].mTo].mX);
            // (and out of it at a run where the way goes on along the floor: no stop to stand up)
            // (with six cells of floor to run on at least: into a wall two cells on he is knocked down)
            std::size_t on = lowEnd + 1;
            while (on < path.size() && nav.Edges()[path[on]].mKind == EdgeKind::eWalk && nav.Edges()[path[on]].mLeft == first.mLeft)
            {
                on++;
            }
            under.mRunOut = on >= lowEnd + 7;
            under.mFaceLeft = first.mLeft;
            // (AO, in a hurry, a roll that ends at the edge of a drop the way goes on down: on off it rolling and run on
            // as he lands, no stop crouched at the edge. "Begin rolling on the next screen and falling to the floor": the
            // Scrabs' nest's camera 10, whose Scrab's lead over him decides the hoist of camera 11.)
            if (mHurry && (!bot.IsAe() || mRollOff) && lowEnd + 1 < path.size())
            {
                const NavEdge& off = nav.Edges()[path[lowEnd + 1]];
                // (on after it the same way along the floor, or the way ends with the landing: on from there)
                const bool on = lowEnd + 2 >= path.size() || (nav.Edges()[path[lowEnd + 2]].mLeft == first.mLeft &&
                    (nav.Edges()[path[lowEnd + 2]].mKind == EdgeKind::eWalk || nav.Edges()[path[lowEnd + 2]].mKind == EdgeKind::eRoll || nav.Edges()[path[lowEnd + 2]].mKind == EdgeKind::eRunJump));
                if (off.mKind == EdgeKind::eFall && off.mLeft == first.mLeft && on)
                {
                    under.mX = nav.Nodes()[off.mTo].mX;
                    under.mRunOut = false;
                    under.mAfter = static_cast<u32>(first.mLeft ? Btn::eLeft : Btn::eRight) | static_cast<u32>(Btn::eRun);
                    mLastEdge = path[lowEnd + 1];
                    bot.Log("in a hurry: rolled on off the edge at " + std::to_string(nav.Nodes()[off.mFrom].mX));
                }
            }
            return TaskStep::Do(under);
        }
        if ((to.mX - here.mX) * way >= 6 * cell)
        {
            return TaskStep::Do(Prim::RunRoll(to.mX - way * 3 * cell, to.mX));
        }
    }
    if (mQuiet && !dash && !bot.GetWorld().mInvisible)
    {
        // (AO: not to a cell in a screen's void past its edge, which the pilot takes as reached two cells short of it on
        // its own screen: on the way's way to the first cell out of the void. The Stock Yards' way back, path 2: a sneak to
        // 665 between 615 and 1264, stood at 615 with it done, and "too many steps".)
        s32 toX = to.mX;
        if (!bot.IsAe())
        {
            const auto inVoid = [](s32 x)
            {
                const s32 camX = (x >= 0 ? x / 1024 : (x - 1023) / 1024) * 1024;
                return x - camX < 256 || x - camX > 624;
            };
            // (the way itself on past it: the walks after that cell, the same way, to the first out of the void)
            for (std::size_t k = last + 1; inVoid(toX) && k < path.size() && k <= last + 8; k++)
            {
                const NavEdge& w = nav.Edges()[path[k]];
                if (w.mKind != EdgeKind::eWalk || w.mLeft != first.mLeft)
                {
                    break;
                }
                toX = nav.Nodes()[w.mTo].mX;
            }
            if (inVoid(toX))
            {
                toX = to.mX;
            }
        }
        return TaskStep::Do(Prim::MoveTo(toX, Gait::eSneak));
    }
    // (behind a Slig in the background: no nearer than a cell and a half behind it; in front of it: at a run)
    if (overhead && !zRun)
    {
        const s32 way = first.mLeft ? -1 : 1;
        if (zHold)
        {
            return TaskStep::Do(Prim::Wait(3));
        }
        std::size_t end = path.size();
        for (std::size_t k = 0; k <= last; k++)
        {
            if ((nav.Nodes()[nav.Edges()[path[k]].mTo].mX - trailX) * way <= 0)
            {
                end = k;
            }
        }
        if (end == path.size())
        {
            return TaskStep::Do(Prim::Wait(3));
        }
        const s32 x = nav.Nodes()[nav.Edges()[path[end]].mTo].mX;
        return TaskStep::Do(Prim::MoveTo(x, (x - here.mX) * way > 4 * cell ? Gait::eRun : Gait::eWalk));
    }
    if (!nav.Input().mIsAe && bot.SavesMudokons())
    {
        mWalkFlags = std::string("from ") + std::to_string(here.mX) + " to " + std::to_string(to.mX) + (sneak ? " sneak" : "") + (outrun ? " outrun" : "") + (overhead ? " overhead" : "") + (zHold ? " zHold" : "") +
                     (zRun ? " zRun" : "") + (mHurry ? " hurry" : "") + (pastItAny ? " pastIt" : "") + (nearsItAny ? " nearsIt" : "");
    }
    if (zRun)
    {
        return TaskStep::Do(Prim::MoveTo(to.mX, Gait::eRun));
    }
    if (outrun || mHurry || fleech || (flier && !sneak) || (dash && !sneak))
    {
        gait = Gait::eRun;
        // And if the way goes on under something low, from the run straight into the roll: stopping to
        // crouch there is where he was shot (the Mines' path 2, at 3287,1240)
        std::size_t rollEnd = last;
        while (rollEnd + 1 < path.size() && nav.Edges()[path[rollEnd + 1]].mKind == EdgeKind::eRoll && nav.Edges()[path[rollEnd + 1]].mLeft == first.mLeft)
        {
            rollEnd++;
        }
        const s32 dir = first.mLeft ? -1 : 1;
        if (rollEnd > last && (to.mX - here.mX) * dir >= 5 * cell && nav.Condition(nav.Edges()[path[rollEnd]], nullptr, nullptr) == false)
        {
            // (AO, in a hurry, a roll that ends at the edge of a drop the way goes on down: on off it rolling and run on as
            // he lands, no stop crouched at the edge. "Begin rolling on the next screen and falling to the floor": the
            // Scrabs' nest's camera 10, whose Scrab's lead over him decides the hoist of camera 11.)
            if (mHurry && (!bot.IsAe() || mRollOff) && rollEnd + 1 < path.size())
            {
                const NavEdge& off = nav.Edges()[path[rollEnd + 1]];
                // (on after it the same way along the floor, or the way ends with the landing: on from there)
                const bool on = rollEnd + 2 >= path.size() || (nav.Edges()[path[rollEnd + 2]].mLeft == first.mLeft &&
                    (nav.Edges()[path[rollEnd + 2]].mKind == EdgeKind::eWalk || nav.Edges()[path[rollEnd + 2]].mKind == EdgeKind::eRoll || nav.Edges()[path[rollEnd + 2]].mKind == EdgeKind::eRunJump));
                if (off.mKind == EdgeKind::eFall && off.mLeft == first.mLeft && on)
                {
                    Prim roll = Prim::RunRoll(to.mX - dir * cell, nav.Nodes()[off.mTo].mX);
                    roll.mAfter = static_cast<u32>(first.mLeft ? Btn::eLeft : Btn::eRight) | static_cast<u32>(Btn::eRun);
                    mLastEdge = path[rollEnd + 1];
                    bot.Log("in a hurry: rolled on off the edge at " + std::to_string(nav.Nodes()[off.mFrom].mX));
                    return TaskStep::Do(roll);
                }
            }
            return TaskStep::Do(Prim::RunRoll(to.mX - dir * cell, nav.Nodes()[nav.Edges()[path[rollEnd]].mTo].mX));
        }
        // Too short a run for that, with Fleeches led a way that is timed against them: crouched at once
        // and rolled the whole of it (a roll is as quick as a run; walked and then crouched, the 100 px
        // over the Mudanchee vault's path 2 lock took 72 frames)
        if (rollEnd > last && fleech && bot.KeepsTo() && nav.Condition(nav.Edges()[path[rollEnd]], nullptr, nullptr) == false)
        {
            // (with three cells to run in, from the run into the roll all the same: no stop to crouch)
            if ((to.mX - here.mX) * dir >= 3 * cell)
            {
                return TaskStep::Do(Prim::RunRoll(to.mX - dir * cell, nav.Nodes()[nav.Edges()[path[rollEnd]].mTo].mX));
            }
            // (not from over a hoist: down there is the way down it. A cell on first.)
            bool overHoist = false;
            for (s32 i = here.mFirstEdge; i < here.mFirstEdge + here.mEdgeCount; i++)
            {
                overHoist = overHoist || nav.Edges()[i].mKind == EdgeKind::eHoistDown;
            }
            if (overHoist)
            {
                return TaskStep::Do(Prim::MoveTo(nav.Nodes()[first.mTo].mX, Gait::eWalk));
            }
            return TaskStep::Do(Prim::MoveTo(nav.Nodes()[nav.Edges()[path[rollEnd]].mTo].mX, Gait::eRoll));
        }
    }
    else if (sneak)
    {
        gait = slurgRun ? Gait::eRun : Gait::eSneak;
    }
    else if (sweepWalk)
    {
        // (the pace the timing was worked out for)
        gait = Gait::eWalk;
    }
    // (AO, a diagnostic: the way he goes past a Slig asleep in reach of the way's end, Zulag 3's Door #2, path 5)
    if (!nav.Input().mIsAe)
    {
        for (const SligAt& slig : bot.GetWorld().Threats())
        {
            if (slig.mAsleep && !slig.mPossessed && nav.CameraOf(to.mX, to.mY - 5) == nav.CameraOf(slig.mX, slig.mY - 5) && std::abs(to.mX - slig.mX) <= 8 * cell)
            {
                bot.Log("by the Slig asleep at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + (slig.mSeen ? "" : " (unseen)") + ": to " + std::to_string(to.mX) + " at " +
                        (gait == Gait::eSneak ? "a sneak" : gait == Gait::eRun ? "a run" : gait == Gait::eRoll ? "a roll" : "a walk") + (sneak ? "" : ", no sneak called for"));
                break;
            }
        }
    }
    s32 moveX = to.mX;
    // (past a Slog asleep: a few cells at a time, and a look at what is ahead between. What is on the next
    // screen is not there to be seen from this one: the sneak that began a screen off went through the
    // Slurgs.)
    if (slogSneak && !slurgRun && std::abs(moveX - here.mX) > 3 * cell)
    {
        moveX = here.mX + (first.mLeft ? -1 : 1) * 3 * cell;
        // (AO: to the way's own cells, the furthest within the three, or the first over a screen's edge when the way
        // crosses it at once. Three cells on from the first cell of a screen are in the gap between the cameras, and a
        // move to there is no move at all: Zulag 3's path 13, from 1289 to 1214 on the way to 515 by the Slog asleep at
        // 1555, stood at 1289 for 400 frames at a time. Nor to a screen's first or last cell (the one that walks over the
        // edge): a move from 1289 to 1264 is none either (rfr/t1.txt). Over the edge it is the first cell past those.)
        if (!nav.Input().mIsAe)
        {
            s32 best = -1;
            for (std::size_t k = 0; k <= last; k++)
            {
                const s32 n = nav.Edges()[path[k]].mTo;
                const s32 x = nav.Nodes()[n].mX;
                if (std::abs(x - here.mX) > 3 * cell)
                {
                    if (best < 0)
                    {
                        best = x;
                        for (std::size_t j = k; j <= last; j++)
                        {
                            if (!nav.AtScreenEdge(nav.Edges()[path[j]].mTo))
                            {
                                best = nav.Nodes()[nav.Edges()[path[j]].mTo].mX;
                                break;
                            }
                        }
                    }
                    break;
                }
                best = nav.AtScreenEdge(n) ? best : x;
            }
            moveX = best < 0 ? moveX : best;
        }
    }
    if (sneak && !slurgRun && slurgStop >= 0)
    {
        const s32 stopNode = nav.NodeAt(slurgStop, here.mY, here.mHalf, cell);
        if (stopNode >= 0 && (to.mX - nav.Nodes()[stopNode].mX) * (first.mLeft ? -1 : 1) > 0)
        {
            moveX = nav.Nodes()[stopNode].mX;
        }
    }
    // (and on to the plate of a teleporter that is next, if it is the cell after: stopped for at the
    // edge of its box and walked onto it is 11 frames more)
    if (bot.GetWorld().mInvisible && last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eTeleport && nav.Edges()[path[last + 1]].mFeature >= 0)
    {
        const NavFeature& tele = nav.Input().mFeatures[nav.Edges()[path[last + 1]].mFeature];
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind == EntityKind::eFootSwitch && e.mHalf == tele.mHalf && tele.Contains(e.CentreX(), std::min(e.mY2 - 2, tele.mY2)) && e.mY2 <= tele.mY2 + 12 &&
                (e.CentreX() - to.mX) * (first.mLeft ? -1 : 1) > 0 && std::abs(e.CentreX() - to.mX) <= cell + 2 && nav.NodeAt(e.CentreX(), to.mY, to.mHalf, 5) >= 0)
            {
                moveX = nav.Nodes()[nav.NodeAt(e.CentreX(), to.mY, to.mHalf, 5)].mX;
            }
        }
    }
    // (out from under a thing that falls: at a run. "Pull the lever, and run back out.")
    if (mFallerUnder && bot.IsAe())
    {
        gait = Gait::eRun;
    }
    // (AO, saving them: with a pack of Paramites up and about on his floor, a walk to a cell a few before an open bird portal is not
    // stopped at: on from where he is in the run into the running jump, as PortalStep does from a stop. The Paramonian Temple's
    // path 2, from the chant at 7683 to 7583 and the stop there before the hop at 7508: 100 px in 40 frames of their 220.)
    if (!bot.IsAe() && bot.SavesMudokons() && abe.mOnGround && bot.AbeNode() >= 0 && Domain::PackAwakeNear(nav, bot.GetWorld(), bot.AbeNode()))
    {
        const s32 side = first.mLeft ? -1 : 1;
        for (s32 k = 0; k <= 4; k++)
        {
            const s32 pn = nav.NodeAt(to.mX + side * k * cell, to.mY, to.mHalf, 5);
            if (pn < 0 || nav.Nodes()[pn].mLine != to.mLine)
            {
                continue;
            }
            const NavNode& at = nav.Nodes()[pn];
            for (s32 i = at.mFirstEdge; i < at.mFirstEdge + at.mEdgeCount; i++)
            {
                const NavEdge& e = nav.Edges()[i];
                if (e.mKind != EdgeKind::ePortal || e.mFeature < 0 || e.mLeft != first.mLeft)
                {
                    continue;
                }
                const NavFeature& portal = nav.Input().mFeatures[e.mFeature];
                const s32 px = (portal.mX1 + portal.mX2) / 2;
                bool open = false;
                for (const RockAt& op : bot.GetWorld().mPortalsOpen)
                {
                    open = open || (std::abs(op.mX - px) <= 40 && std::abs(op.mY - portal.mY2) <= 120);
                }
                const s32 hopX = PortalHopX(nav, px, portal.mDir == 0 ? -1 : 1, abe.mY, at.mHalf);
                if (open && hopX >= 0 && (hopX - abe.mX) * side > 0 && std::abs(abe.mX - hopX) >= 2 * cell)
                {
                    if (!abe.Settled())
                    {
                        // (still at the end of the chant: the run starts when he can)
                        mSteps--;
                        return TaskStep::Do(Prim::Wait(2));
                    }
                    bot.Log("a pack is up on his floor: on from the walk to " + std::to_string(to.mX) + " in the run into the running jump at " + std::to_string(hopX));
                    mLastEdge = -1;
                    mRanOnThrough = true;
                    return TaskStep::Do(Prim::RunJump(hopX, first.mLeft));
                }
            }
        }
    }
    Prim move = Prim::MoveTo(moveX, gait);
    // (and into the run from the turn, Abe::Motion_2_StandingTurn's fifth frame with run held: five frames
    // sooner out than the whole turn and a step, which is what the crates of Bonewerkz' path 3 leave)
    const bool outFromUnder = mFallerUnder && bot.IsAe() && abe.mMove == Move::eIdle && abe.Settled() && abe.mFacingLeft != first.mLeft;

    // Unseen the clock is running: a stretch of four cells or six from a stand is run and slid to a stop
    {
        const s32 cells = std::abs(moveX - abe.mX) / cell;
        move.mSlide = outFromUnder || (gait == Gait::eRun && bot.GetWorld().mInvisible && abe.mMove == Move::eIdle && abe.Settled() && std::abs(abe.mX - here.mX) <= 2 && cells >= 4 && cells <= 8 && cells % 2 == 0);
    }
    return TaskStep::Do(move);
}

const Entity* GoToTask::StopFor(Bot& bot, const Entity& drill, s32 from)
{
    // One that runs while its switch is as it started, and stays put once it isn't
    if (drill.mInputs[0] != 1 || drill.mInputs[2] != 0)
    {
        return nullptr;
    }
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32 want = drill.mInputs[1] ? 1 : 0;
    const NavGraph::EdgeCost all = bot.EdgeCostFn();
    for (const Entity& e : world.mEntities)
    {
        if ((e.mKind != EntityKind::eLever && e.mKind != EntityKind::ePullRing) || e.mSwitch != drill.mSwitch || (e.mOp != 2 && e.mOp != (want ? 0 : 1)))
        {
            continue;
        }
        const s32 node = Domain::UseNode(nav, e, nullptr);
        std::vector<s32> path;
        if (node >= 0 && nav.FindPath(from, node, [&](const NavEdge& edge) -> s32
                                      { return SweepOver(nav, world, edge.mTo) ? -1 : all(edge); }, path))
        {
            return &e;
        }
    }
    return nullptr;
}

bool GoToTask::FollowMeClear(const World& world, s32 mudX, s32 floorY, s32 toX, bool half, s32 topY, s32 setOffMin, s32 setOffMax)
{
    // (it sets off setOffMin to setOffMax frames after the follow me, at 1.55 a frame half scale, and a crate's box hits it
    // within 10 of its x the last 3 frames before the crate lands, as the crate comes down on its height: #12015 crushed
    // at 1631 by the crates of 1613..1622, #11007 at 1995 by those of 1982..1991)
    const double speed = half ? 1.55 : 3.1;
    const s32 reach = half ? 10 : 20;
    const s32 dir = toX < mudX ? -1 : 1;
    for (const RockAt& r : world.mFallers)
    {
        if (r.mFallIn < 0 || r.mHalf != half || r.mBoxX2 <= r.mBoxX1 || r.mBoxX2 < std::min(mudX, toX) || r.mBoxX1 > std::max(mudX, toX) || r.mY >= floorY + 10 || floorY - r.mY >= 700)
        {
            continue;
        }
        const s32 top = r.mFallIn > 0 && r.mY < floorY - 10 ? r.mY : topY;
        const s32 first = FramesToSmash(r, top, floorY);
        RockAt up = r;
        up.mFallIn = r.mEvery;
        up.mY = top;
        const s32 cycle = FramesToSmash(up, top, floorY) + 1;
        for (s32 setOff = setOffMin; setOff <= setOffMax; setOff++)
        {
            for (s32 land = first; land < setOffMax + 300; land += cycle)
            {
                for (s32 t = land - 2; t <= land; t++)
                {
                    const double x = mudX + dir * speed * std::max(0, t - setOff);
                    if ((x - toX) * dir < 0 && x + reach >= r.mBoxX1 && x - reach <= r.mBoxX2)
                    {
                        return false;
                    }
                }
            }
        }
    }
    return true;
}

bool GoToTask::StandClear(const World& world, s32 x, s32 y, bool half, s32 frames)
{
    // (standing up and stood, full height: 60, as Bodies has him)
    const s32 tall = half ? 30 : 60;
    for (s32 t = 0; t <= frames; t++)
    {
        for (const SweepAt& sweep : world.mSweeps)
        {
            s32 x1 = 0;
            s32 y1 = 0;
            s32 x2 = 0;
            s32 y2 = 0;
            if (sweep.mHalf == half && sweep.At(t, x1, y1, x2, y2) && x + 3 + 4 >= x1 && x - 3 - 4 <= x2 && y >= y1 && y - tall <= y2)
            {
                return false;
            }
        }
    }
    return true;
}

s32 GoToTask::WalkFrames(const NavGraph& nav, s32 from, s32 to, bool run)
{
    // (some 2.8 pixels a frame walking at full scale, 6.2 running, and a few frames to turn, set off and stop)
    const s32 scale = nav.Nodes()[from].mHalf ? 2 : 1;
    const s32 dist = std::abs(nav.Nodes()[to].mX - nav.Nodes()[from].mX) * scale;
    return run ? dist * 10 / 62 + 20 : dist * 10 / 28 + 12;
}

bool GoToTask::CrouchedWaits(bool crouched, bool rolled)
{
    return crouched && rolled;
}

bool GoToTask::StandCellBy(const NavGraph& nav, s32 line, s32 mudX, s32 minHalfCells, s32 maxHalfCells, s32 half, s32 side, s32 mudCam)
{
    bool standFree = false;
    for (const NavNode& node : nav.Nodes())
    {
        const s32 dx = std::abs(node.mX - mudX);
        standFree = standFree || (node.mLine == line && dx >= minHalfCells * half && dx <= maxHalfCells * half && (node.mX - mudX) * side >= 0 && !node.mHazard && !node.mLow && (mudCam < 0 || nav.CameraOf(node.mX, node.mY - 5) == mudCam));
    }
    return standFree;
}

} // namespace BotAe
