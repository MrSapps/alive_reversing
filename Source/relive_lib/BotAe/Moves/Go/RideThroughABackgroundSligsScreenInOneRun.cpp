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

// AO: riding over the screen of a Slig in the background: the walks and jumps taken in one run, not stopped.
std::optional<TaskStep> GoToTask::RideThroughABackgroundSligsScreenInOneRun(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // AO, riding onto or over the screen of a Slig in the background that shoots into the foreground (Domain::ZShotScreen):
    // the ridden walks and jumps that follow one way are taken in one, at a run held all the way, a hop at each take-off
    // and on at a run from each landing (Prim::RunJump's mX2.., mRunOut), not step by step: each step's end let go, and
    // the beast slid to a stop. Paramonia's path 2, camera 7: stopped at 4433 short of the gap, or at 4661 past it, he was
    // shot over and over; held at a run from 3412 with a hop at 3437 and at 4461, the beast was on camera 8 and he alive
    // (measured). "Don't stop or even pause or you will be dead. Keep running and jumping".
    if (!bot.IsAe() && abe.mRiding && nav.Nodes()[first.mFrom].mRide &&
        (first.mKind == EdgeKind::eWalk || first.mKind == EdgeKind::eRunJump || first.mKind == EdgeKind::eHop))
    {
        std::vector<s32> takeoffs;
        bool shot = false;
        for (std::size_t k = 0; k < path.size() && takeoffs.size() < 4; k++)
        {
            const NavEdge& e = nav.Edges()[path[k]];
            if (!nav.Nodes()[e.mFrom].mRide || !nav.Nodes()[e.mTo].mRide || e.mLeft != first.mLeft ||
                (e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRunJump && e.mKind != EdgeKind::eHop))
            {
                break;
            }
            if (e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop)
            {
                takeoffs.push_back(e.mKind == EdgeKind::eRunJump && e.mX != 0 ? e.mX : nav.Nodes()[e.mFrom].mX);
                // (and the jumps a ridden one is taken on into from where it comes down, NavGraph's mX2 and mX3: Paramonia's path
                // 5, the jump of 3437 west comes down on the floor of 3166..3376 too short to run out on and is taken on into the
                // next; done as one jump only, the beast slid to a stop over the screen's edge at 2590 and he went back)
                for (const s32 more : {e.mX2, e.mX3})
                {
                    if (e.mKind == EdgeKind::eRunJump && more != 0)
                    {
                        takeoffs.push_back(more);
                    }
                }
            }
            shot = shot || Domain::ZShotScreen(nav, bot.GetWorld(), e.mTo);
        }
        // (and with bees after him: stopped between the steps they sting him. Paramonia's path 5, the ride west from the
        // top of the tower with the swarm of the nest of 7594 behind: "The bees will be in hot pursuit until you reach the
        // safety of the tent", and he died at 6759,301 stopped before the jump over 6547..6674.)
        // (AO: but not blind over a flying mine going round where the ride goes before it comes to such a screen, with none of
        // them on his own: that is timed step by step first, BombStep. Scrabania's path 7: from the beast at 265 the jumps of
        // 1414, 2463 and 3387 in one run for the Slig in the background at 3513, and the first went into the mine the lever
        // of 34 had set going round over the gap of 1414..1539, 6 deaths. "Wait until the mine is on the right then jump
        // the gap and continue to the right.")
        // (and the same for a long run-up to a jump with no such screen on the way, which is blind too: from the beast at 265, the
        // run to the jump of 1414 with the mine of 34 about died 10 times where the timed one got over)
        bool minesFirst = false;
        if ((shot || !takeoffs.empty()) && bot.GetWorld().mBeesAfter.empty() && !Domain::ZShotScreen(nav, bot.GetWorld(), first.mFrom))
        {
            const World& world = bot.GetWorld();
            const std::vector<BombCycle::Track> tracks = BombCycle::Tracks(nav.Input());
            for (std::size_t k = 0; k < path.size() && !minesFirst; k++)
            {
                const NavEdge& e = nav.Edges()[path[k]];
                const NavNode& to = nav.Nodes()[e.mTo];
                if (!nav.Nodes()[e.mFrom].mRide || !to.mRide || e.mLeft != first.mLeft || Domain::ZShotScreen(nav, world, e.mTo) ||
                    (e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRunJump && e.mKind != EdgeKind::eHop))
                {
                    break;
                }
                for (const BombCycle::Track& track : tracks)
                {
                    bool gone = false;
                    for (const Entity& bomb : world.mEntities)
                    {
                        gone = gone || (bomb.mKind == EntityKind::eMovingBomb && bomb.mId == track.mId && bomb.mGone);
                    }
                    // (one still waiting for its switch is no matter here: it comes after him once he sets it going; nor one that
                    // doesn't come round, after him along its track: that is run from, "the mine is still after you, so keep
                    // running and jump the gap". Only the round of one that goes round.)
                    if (gone || track.mHalf || track.mLoopFrom < 0 || (track.mWakeSwitch > 1 && world.Switch(track.mWakeSwitch, true) == 0))
                    {
                        continue;
                    }
                    const std::vector<s32> xs = BombCycle::Track::Round(track.mXs, track.mLoopFrom);
                    const std::vector<s32> ys = BombCycle::Track::Round(track.mYs, track.mLoopFrom);
                    if (xs.empty())
                    {
                        continue;
                    }
                    const s32 x1 = *std::min_element(xs.begin(), xs.end()) - 50;
                    const s32 x2 = *std::max_element(xs.begin(), xs.end()) + 50;
                    const s32 y1 = *std::min_element(ys.begin(), ys.end()) - 25;
                    const s32 y2 = *std::max_element(ys.begin(), ys.end()) + 5;
                    minesFirst = minesFirst || (to.mX >= x1 && to.mX <= x2 && y2 >= to.mY - 69 && y1 <= to.mY);
                }
            }
            if (minesFirst && mMinesFirstSaid != cur)
            {
                mMinesFirstSaid = cur;
                bot.Log("a flying mine goes round on the ride ahead: timed step by step there, not ridden blind");
            }
        }
        shot = (shot && !minesFirst) || !bot.GetWorld().mBeesAfter.empty();
        // (and any ridden run-up to a running jump that is two cells or more off, at a run held through from where he is:
        // run to its back cell as a step of its own, the beast stops there and its slide takes it on over the floor's end.
        // Paramonia's path 5, the jump of 5710 west over 5599..5676: run from 6484, let go at 5722 for the back cell, it slid
        // from 5710 off 5676 and down at 5607,464, three deaths; held at a run over the screen's edge it is over.)
        const s32 dir = first.mLeft ? -1 : 1;
        bool runUp = !takeoffs.empty() && (takeoffs[0] - abe.mX) * dir >= 2 * NavGraph::GridStep(false);
        // (not a run-up past flying mines that go round where he goes, not woken by him nor after him: one long run is
        // no step BombStep can time, and it went on the frame he came onto their screen. Scrabania's path 3, in from path 2
        // at 245,322 under the three that go round over 360..611: run into at once, dead at 340, and the way back from
        // the rewind lost in path 2. "Get the timing down then run across the screen". Step by step, BombStep times them.)
        const BombCycle& cycle = bot.GetBombCycle();
        if (runUp && !shot && cycle.Sleepers().empty() && !cycle.Chasing())
        {
            const s32 lo = std::min(abe.mX, takeoffs.back()) - 100;
            const s32 hi = std::max(abe.mX, takeoffs.back()) + 100;
            for (const BombCycle::Seen& b : bot.GetWorld().mBombs)
            {
                runUp = runUp && !(b.mX / 256 >= lo && b.mX / 256 <= hi && std::abs(b.mY / 256 - abe.mY) <= 150);
            }
        }
        if ((shot || (runUp && !minesFirst)) && !takeoffs.empty())
        {
            bot.Log(std::string(shot ? "riding over the screen of the Slig in the background, or with bees after him," : "riding at a run") + " without a stop: " + std::to_string(takeoffs.size()) + " jumps, the first at " +
                    std::to_string(takeoffs[0]));
            Prim ride = Prim::RunJump(takeoffs[0], first.mLeft);
            ride.mX2 = takeoffs.size() > 1 ? takeoffs[1] : 0;
            ride.mX3 = takeoffs.size() > 2 ? takeoffs[2] : 0;
            ride.mX4 = takeoffs.size() > 3 ? takeoffs[3] : 0;
            ride.mRunOut = true;
            mLastEdge = -1;
            // (and the walks after the last jump while they are on such a screen: run on to the first cell past it, GoToTask::Next)
            mRunOnTo = 0;
            if (shot && !bot.IsAe())
            {
                s32 jumps = 0;
                bool over = false;
                for (std::size_t k = 0; k < path.size(); k++)
                {
                    const NavEdge& e = nav.Edges()[path[k]];
                    if (!nav.Nodes()[e.mFrom].mRide || !nav.Nodes()[e.mTo].mRide || e.mLeft != first.mLeft)
                    {
                        break;
                    }
                    if (e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop)
                    {
                        jumps++;
                        continue;
                    }
                    if (e.mKind != EdgeKind::eWalk || jumps > 4)
                    {
                        break;
                    }
                    const bool zShot = Domain::ZShotScreen(nav, bot.GetWorld(), e.mTo);
                    if (jumps == static_cast<s32>(takeoffs.size()) && (zShot || over))
                    {
                        mRunOnTo = nav.Nodes()[e.mTo].mX;
                        over = true;
                        // (not a cell at a screen's edge come to over it: past the stop there he comes back onto
                        // it and over the edge again, below)
                        if (!zShot && !nav.AtScreenEdge(e.mTo))
                        {
                            break;
                        }
                    }
                }
            }
            return TaskStep::Do(ride);
        }
        // (and over such a screen with no jump on the way: at a run held from here to the first cell past it. Scrabania's
        // path 6, the floor of 3312..3687 under the two Sligs at 1690, its circling mine blown up: ridden at a run from 2588
        // to 4386 and not shot (measured, build-bot/sc6/h6.txt); walked on to its cover and stopped there, he was.)
        if (first.mKind == EdgeKind::eWalk && takeoffs.empty())
        {
            s32 runTo = -1;
            bool over = false;
            for (std::size_t k = 0; k < path.size(); k++)
            {
                const NavEdge& e = nav.Edges()[path[k]];
                if (e.mKind != EdgeKind::eWalk || !nav.Nodes()[e.mFrom].mRide || !nav.Nodes()[e.mTo].mRide || e.mLeft != first.mLeft)
                {
                    break;
                }
                const bool zShot = Domain::ZShotScreen(nav, bot.GetWorld(), e.mTo);
                runTo = nav.Nodes()[e.mTo].mX;
                // (nor to a cell at a screen's edge, the first cell past such a screen over its edge: the run's slide took
                // him on past it and he walked back onto it, over the edge and back onto the Slig's screen. Scrabania's path
                // 6, to 2288 from 1539: slid to 2388, back to 2288 and over to 1639, and off the beast there. On to the
                // next cell, 2313.)
                if (over && !zShot && !nav.AtScreenEdge(e.mTo))
                {
                    break;
                }
                over = over || zShot;
            }
            if (over && !minesFirst && runTo >= 0 && runTo != abe.mX)
            {
                bot.Log("riding over the screen of the Slig in the background without a stop: at a run to " + std::to_string(runTo));
                mLastEdge = -1;
                return TaskStep::Do(Prim::MoveTo(runTo, Gait::eRun));
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
