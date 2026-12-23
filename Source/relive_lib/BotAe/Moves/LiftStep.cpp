#include <cmath>
#include "../Actions/TaskBase.hpp"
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

// (AE, saving them, the Brewery: his way from node from to the foot switch at node plate and back, by walks and hops,
// onto no other foot switch: every door on the way open when he gets to it. steps: {x, 0 walk to x / 1 hop from x,
// left}. state: the switches as they are when he is back. Zulag 13 (path 20): from 2612 to the plate of 2412, walked
// over the plate of 2512, which shut the door of 2462 in front of him; hopped over, it is left as it is.)
bool GoToTask::PlateTrip(const NavGraph& nav, const World& world, s32 from, s32 plate, const Entity& target, std::map<s32, s32>& state, std::vector<std::array<s32, 3>>& steps)
{
    const auto onPlate = [&nav, &world](s32 node) -> bool
    {
        const NavNode& n = nav.Nodes()[node];
        const s32 cell = NavGraph::GridStep(n.mHalf);
        for (const Entity& p : world.mEntities)
        {
            if (p.mKind == EntityKind::eFootSwitch && !p.mGone && p.mHalf == n.mHalf && p.mSwitch > 1 && std::abs(p.mY2 - n.mY) <= 10 && std::abs(p.CentreX() - n.mX) < cell / 2)
            {
                return true;
            }
        }
        return false;
    };
    for (s32 leg = 0; leg < 2; leg++)
    {
        const s32 a = leg == 0 ? from : plate;
        const s32 b = leg == 0 ? plate : from;
        std::vector<s32> way;
        if (!nav.FindPath(a, b, [&nav, &world, &state, &onPlate, leg, plate](const NavEdge& e) -> s32
                          {
                              if ((e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eHop) || (onPlate(e.mTo) && !(leg == 0 && e.mTo == plate)))
                              {
                                  return -1;
                              }
                              s32 sw = 0;
                              s32 open = 0;
                              if (!nav.Condition(e, &sw, &open) || sw <= 1)
                              {
                                  return e.mCost;
                              }
                              const auto it = state.find(sw);
                              return (it != state.end() ? it->second : world.Switch(sw)) != open ? -1 : e.mCost;
                          },
                          way) || way.empty())
        {
            return false;
        }
        for (const s32 i : way)
        {
            const NavEdge& e = nav.Edges()[i];
            if (e.mKind == EdgeKind::eHop)
            {
                steps.push_back({nav.Nodes()[e.mFrom].mX, 1, e.mLeft ? 1 : 0});
            }
            else if (!steps.empty() && steps.back()[1] == 0)
            {
                steps.back()[0] = nav.Nodes()[e.mTo].mX;
            }
            else
            {
                steps.push_back({nav.Nodes()[e.mTo].mX, 0, 0});
            }
        }
        if (leg == 0)
        {
            const auto it = state.find(target.mSwitch);
            const s32 now = it != state.end() ? it->second : world.Switch(target.mSwitch);
            state[target.mSwitch] = target.mOp == 0 ? 1 : target.mOp == 1 ? 0 : (now != 0 ? 0 : 1);
            steps.push_back({-1, 2, 0});
        }
    }
    return true;
}

s32 GoToTask::OffLiftFarEnd(const Entity& e, const LiftAt& lift, bool walksOnCounts)
{
    // (one that still walks on to it has not stopped off it: the Barracks' Block 1 - Rifle Range (path 10), #6008 led to lift
    // 116 at 612,480 was at 567 walking and stopped at 587, on it; he stepped out of the pipe's cover to 637 for it, and the
    // Sligs in the background shot it, every time (#6028 too). Only there.)
    if (walksOnCounts && e.mLiveMoving)
    {
        return 0;
    }
    const bool off = e.mLiveX < lift.mX1 || e.mLiveX > lift.mX2 || std::abs(e.mLiveY - lift.mY) > 10;
    if (!off || std::abs(e.mLiveY - lift.mY) > 10 || std::abs(e.mLiveX - (lift.mX1 + lift.mX2) / 2) > 100)
    {
        return 0;
    }
    return e.mLiveX > lift.mX2 ? lift.mX1 + 14 : lift.mX2 - 14;
}

bool GoToTask::StepsToTheLiftsFarEnd(bool isAe, bool saves, bool barracksOrBrewery)
{
    return saves && (!isAe || barracksOrBrewery);
}

bool GoToTask::LeadLiftWaits(const NavGraph& nav, const World& world, const AbeState& abe, s32 cur)
{
    const NavNode& here = nav.Nodes()[cur];
    if (here.mLiftStop < 0)
    {
        return false;
    }
    const NavFeature& stop = nav.Input().mFeatures[here.mLiftStop];
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || !e.mLive || e.mGone || !e.mFollowing || std::abs(e.mLiveY - abe.mY) > 30 || std::abs(e.mLiveX - abe.mX) > 200)
        {
            continue;
        }
        if (e.mLiveX < stop.mX1 || e.mLiveX > stop.mX2)
        {
            return true;
        }
    }
    return false;
}

// AE, saving them, the Brewery's path 9 (Zulag 11): the Slig caged on the floor of 980 by the lift of 1175..1251 shoots him as
// the lift takes him past its floor (Slig::VOnSameYLevel) when it faces the shaft. Ridden from the stop at 1140 up, he died at
// 1212,880 every time; "Go down the lift bringing each pair of Mudokons aboard, going past the Slig when his back is turned.
// You can't get him because of the cage." On its screen (at 880, or cut short where the screens meet at 1012) he waits for it
// to turn its back, and goes as it has just turned, a whole pause of its back ahead.
// AO: Task.hpp
s32 GoToTask::AlarmEntry(const NavGraph& nav, const World& world, s32 cur, const std::vector<s32>& path, s32* frames)
{
    if (nav.Input().mIsAe || cur < 0)
    {
        return -1;
    }
    const s32 cam = nav.CameraOf(nav.Nodes()[cur].mX, nav.Nodes()[cur].mY - 5);
    for (std::size_t k = 0; k < path.size(); k++)
    {
        const NavEdge& e = nav.Edges()[path[k]];
        const NavNode& to = nav.Nodes()[e.mTo];
        const s32 toCam = nav.CameraOf(to.mX, to.mY - 5);
        if (toCam != cam)
        {
            return Domain::AlarmLetsOut(nav, world, toCam, frames) != 0 ? static_cast<s32>(k) : -1;
        }
        // (only along a floor up to it: what comes after a jump or a lift is looked at again from there)
        if (e.mKind != EdgeKind::eWalk)
        {
            return -1;
        }
    }
    return -1;
}

bool GoToTask::AlarmHold(Bot& bot, const NavGraph& nav, s32 cur, const std::vector<s32>& path, TaskStep& step)
{
    const AbeState& abe = bot.Abe();
    s32 frames = 0;
    const s32 k = mHurry || !abe.mOnGround ? -1 : AlarmEntry(nav, bot.GetWorld(), cur, path, &frames);
    if (k < 0 || mAlarmWaits > frames + 60)
    {
        mAlarmWaits = k < 0 ? 0 : mAlarmWaits;
        return false;
    }
    // (on a cell of the screen he is on, not in the gap past its edge: told to stop at 3312,774, the gap cell of the edge at
    // 3325, he went on over it into the alarm's screen, the Rupture Farms return's path 4. AO's cells are in 256..624 of a
    // camera's 1024, Bot::PastScreenGap)
    s32 at = k;
    const auto inView = [&nav](s32 n)
    {
        const s32 x = nav.Nodes()[n].mX;
        const s32 local = x - (x >= 0 ? x / 1024 : (x - 1023) / 1024) * 1024;
        return local >= 256 && local <= 624;
    };
    while (at > 0 && !inView(nav.Edges()[path[static_cast<std::size_t>(at)]].mFrom))
    {
        at--;
    }
    const NavNode& stop = nav.Nodes()[nav.Edges()[path[static_cast<std::size_t>(at)]].mFrom];
    if (mAlarmWaits == 0)
    {
        bot.Log("an alarm is on that lets out the Slig spawners of the next screen: waiting at " + std::to_string(stop.mX) + "," + std::to_string(stop.mY) + " till it ends");
    }
    if (at > 0 && std::abs(abe.mX - stop.mX) > 3)
    {
        step = TaskStep::Do(Prim::MoveTo(stop.mX, Gait::eSneak));
        return true;
    }
    mAlarmWaits += 2;
    mSteps--;
    step = TaskStep::Do(Prim::Wait(2));
    return true;
}

bool GoToTask::ShaftSligHold(Bot& bot, s32 fromY, s32 toY)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    if (!bot.IsAe() || !bot.SavesMudokons() || !world.mBrewery || nav.Input().mPath != 9 || world.mInvisible || mShaftWaits > 3000)
    {
        return false;
    }
    const s32 lo = std::min(fromY, toY) + 15;
    const s32 hi = std::max(fromY, toY) - 15;
    const SligAt* slig = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (!s.mAsleep && !s.mPossessed && s.mSeen && s.mHalf == abe.mHalfScale && s.mY > lo && s.mY < hi && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5))
        {
            slig = &s;
        }
    }
    if (!slig)
    {
        return false;
    }
    const s32 frame = static_cast<s32>(abe.mFrame);
    const bool back = slig->mMotion != 5 && slig->mFacingLeft == (slig->mX < abe.mX);
    if (mShaftWaits++ == 0)
    {
        bot.Log("the Slig at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + " between " + std::to_string(fromY) + " and " + std::to_string(toY) + " on the lift's way: on as it turns its back");
    }
    if (!back)
    {
        mShaftSawFace = true;
        mShaftBackSince = -1;
        return true;
    }
    if (!mShaftSawFace)
    {
        // (its back to it since before he saw: for how long yet is not known. Seen to turn first)
        return mShaftWaits < 1500;
    }
    if (mShaftBackSince < 0)
    {
        mShaftBackSince = frame;
    }
    if (frame - mShaftBackSince <= 12)
    {
        bot.Log("the Slig at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + " has turned its back: on with the lift after " + std::to_string(mShaftWaits) + " waits");
        mShaftWaits = 0;
        mShaftSawFace = false;
        mShaftBackSince = -1;
        return false;
    }
    mShaftSawFace = false;
    mShaftBackSince = -1;
    return true;
}

TaskStep GoToTask::RideLiftStep(Bot& bot, const Way& way)
{
    const AbeState& abe = way.mAbe;
    const NavGraph& nav = way.mNav;
    const NavEdge& lift = way.mFirst;
    const NavNode& to = nav.Nodes()[lift.mTo];
    mLastEdge = -1;
    // Got off on the platform: the lift taken down (or up) on foot; there, back on (MountStep's way)
    if (abe.mRiding)
    {
        if (std::abs(abe.mY - to.mY) <= 12)
        {
            // (there already, riding: done with it)
            mLastEdge = way.mPath[0];
            return TaskStep::Do(Prim::Wait(1));
        }
        if (abe.mMove != Move::eIdle)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        // (off, and on with it on foot from there: GoToTask::Next keeps to this edge till he is on again)
        mRideLiftEdge = way.mPath[0];
        mRideLiftOff = -1;
        mRideLiftSteps = 0;
        return TaskStep::Do(Prim::Press(Btn::eDown, 4));
    }
    if (std::abs(abe.mY - to.mY) > 12)
    {
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        return TaskStep::Do(Prim::Lift(to.mY));
    }
    // (at the stop: on again)
    return MountStep(bot, way);
}

TaskStep GoToTask::MountStep(Bot& bot, const Way& way)
{
    // Stood in its cell, up gets him on (Abe::TryMountElum: he turns to face its way first if he has to). It has to
    // stand still for that: while it walks up to him or scratches, he waits.
    const AbeState& abe = way.mAbe;
    const World::MountAt& mount = bot.GetWorld().mMount;
    // (waiting or calling it over is no try at the edge yet)
    mLastEdge = -1;
    if (abe.mRiding)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    const bool here = std::abs(mount.mX - abe.mX) <= 2 && std::abs(mount.mY - abe.mY) <= 2;
    if (abe.mMove != Move::eIdle || !mount.mLive || !mount.mReady)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (here)
    {
        mLastEdge = way.mPath[0];
        return TaskStep::Do(Prim::Press(Btn::eUp, 4));
    }
    // Called, it walks up to him and stops in his cell (Elum's Brain_0_WithoutAbe, follow me: to within half a cell)
    if (static_cast<s32>(abe.mFrame) - mCalledMount >= 60)
    {
        mCalledMount = static_cast<s32>(abe.mFrame);
        bot.Log("calling Elum over from " + std::to_string(mount.mX) + " to " + std::to_string(abe.mX));
        return TaskStep::Do(Prim::Press(bot.SpeakFollow()));
    }
    return TaskStep::Do(Prim::Wait(1));
}

TaskStep GoToTask::DismountStep(Bot& bot, const Way& way)
{
    // Down, with it stood still (Abe::Motion_103_ElumIdle: down the only button pressed)
    const AbeState& abe = way.mAbe;
    mLastEdge = -1;
    if (!abe.mRiding || abe.mMove != Move::eIdle)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    mLastEdge = way.mPath[0];
    return TaskStep::Do(Prim::Press(Btn::eDown, 4));
}

const Entity* GoToTask::SweepOver(const NavGraph& nav, const World& world, s32 node)
{
    if (node < 0 || nav.Nodes()[node].mSweep < 0)
    {
        return nullptr;
    }
    const NavNode& n = nav.Nodes()[node];
    return world.SweepOver(n.mX, n.mY, n.mHalf, n.mLow);
}

bool GoToTask::LiftThroughSweep(const NavGraph& nav, const NavEdge& ride)
{
    return LiftSweep(nav, ride) != nullptr;
}

bool GoToTask::RideClear(const World& world, s32 x, s32 y0, s32 y1, bool half, s32 late)
{
    const s32 tall = half ? 30 : 60;
    const s32 dir = y1 > y0 ? 1 : -1;
    const s32 frames = std::abs(y1 - y0) / 4 + 2 + std::max(0, late) + 12;
    for (s32 t = 0; t <= frames; t++)
    {
        const s32 y = dir > 0 ? std::min(y1, y0 + 4 * std::max(0, t - 2 - late)) : std::max(y1, y0 - 4 * std::max(0, t - 2 - late));
        for (const SweepAt& sweep : world.mSweeps)
        {
            s32 x1 = 0;
            s32 sy1 = 0;
            s32 x2 = 0;
            s32 sy2 = 0;
            if (sweep.mHalf == half && sweep.At(t, x1, sy1, x2, sy2) && x + 30 >= x1 && x - 30 <= x2 && y >= sy1 && y - tall <= sy2)
            {
                return false;
            }
        }
    }
    return true;
}

bool GoToTask::ShaftHoldStep(Bot& bot, TaskStep& out)
{
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (mShaftHold == 0 || mShaftHoldEdge < 0)
    {
        mShaftHold = 0;
        return false;
    }
    const NavEdge& ride = nav.Edges()[mShaftHoldEdge];
    const NavNode& to = nav.Nodes()[ride.mTo];
    if (mShaftHold == 1)
    {
        if (abe.mY < mShaftHoldY && mLiftDrillWaits++ < 400)
        {
            out = TaskStep::Do(Prim::Wait(1, Btn::eDown));
            return true;
        }
        mShaftHold = 2;
        mLiftDrillWaits = 0;
        mShaftHoldStill = 0;
        mShaftHoldLastY = abe.mY;
        bot.Log("held on the lift at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " short of the drill across its shaft");
    }
    // (stopped, and the drill there now: on as it leaves the time)
    mShaftHoldStill = abe.mY == mShaftHoldLastY ? mShaftHoldStill + 1 : 0;
    mShaftHoldLastY = abe.mY;
    bool clear = mShaftHoldStill >= 3 && !bot.GetWorld().mSweeps.empty();
    for (s32 late = 0; late <= 10 && clear; late += 2)
    {
        clear = RideClear(bot.GetWorld(), to.mX, abe.mY, to.mY, to.mHalf, late);
    }
    if (!clear && mLiftDrillWaits++ < 2000)
    {
        out = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    bot.Log(clear ? "on down past the drill as it leaves the time" : "the drill never left the time: on down all the same");
    mShaftHold = 0;
    mLiftDrillWaits = 0;
    mLastEdge = mShaftHoldEdge;
    out = TaskStep::Do(Prim::Lift(to.mY));
    return true;
}

const NavFeature* GoToTask::LiftSweep(const NavGraph& nav, const NavEdge& ride)
{
    if (ride.mKind != EdgeKind::eLift)
    {
        return nullptr;
    }
    const NavNode& a = nav.Nodes()[ride.mFrom];
    const NavNode& b = nav.Nodes()[ride.mTo];
    const s32 tall = a.mHalf ? 30 : 60;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        // (one that goes along: wider than tall, over the platform's middle, somewhere between his feet and head on the way)
        if (f.mKind == FeatureKind::eSweep && f.mHalf == a.mHalf && f.mX2 - f.mX1 > f.mY2 - f.mY1 && f.mX1 <= a.mX + 25 && f.mX2 >= a.mX - 25 &&
            f.mY2 >= std::min(a.mY, b.mY) - tall && f.mY1 <= std::max(a.mY, b.mY))
        {
            return &f;
        }
    }
    return nullptr;
}

const Entity* GoToTask::SweepHigh(const NavGraph& nav, const World& world, s32 node)
{
    if (node < 0 || nav.Nodes()[node].mSweepHigh < 0)
    {
        return nullptr;
    }
    const Entity* drill = world.Find(nav.Input().mFeatures[nav.Nodes()[node].mSweepHigh].mId);
    return drill && drill->mKind == EntityKind::eDrill && world.SweepLive(*drill) ? drill : nullptr;
}

bool GoToTask::TimedTrapSwitch(const NavGraph& nav, s32 sw)
{
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eTrapDoor && f.mCycles && f.mSwitch == sw)
        {
            return true;
        }
    }
    return false;
}

bool GoToTask::SweepsClear(const NavGraph& nav, const World& world, const std::vector<s32>& path, std::size_t count, s32 late, bool rolled, bool ran, s32 dwell, std::size_t upright, s32 slack9)
{
    // (where he is, give or take kSlack pixels; a run into a roll, whose frames were measured, 3)
    const s32 kSlack = slack9;
    std::vector<Body> bodies;
    Bodies(nav, path, 0, count, rolled, true, bodies, ran, dwell, false, upright);
    for (std::size_t k = 0; k < bodies.size(); k++)
    {
        const Body& body = bodies[k];
        const s32 t = static_cast<s32>(k) + late;
        // (where he stands still there is no guessing where he is: less to spare. The brewery's third Zulag: the
        // hoist at 637 is a cell from the drill at 600..625, and with the margin for a moving Abe the cell under
        // it was never clear to stop in.)
        const s32 slack = k > 0 && bodies[k - 1].mX == body.mX && bodies[k - 1].mY == body.mY ? 4 : kSlack;
        for (const SweepAt& sweep : world.mSweeps)
        {
            s32 x1 = 0;
            s32 y1 = 0;
            s32 x2 = 0;
            s32 y2 = 0;
            // (AO, saving them: a meat saw kills by his middle, MeatSaw::GrindUpObjects: no half width of his box. The
            // Rupture Farms return's path 18, left under the saw of 6471 that never rests: the 12 frames stood at 6459 past
            // it were under it by a pixel, 20 frames in a row wanted of a saw that is up for 12 of its 23; "the drill leaves
            // no time to get through", a7.)
            const s32 wide = !nav.Input().mIsAe && nav.Input().mSaves && sweep.mByMiddle ? 0 : 3;
            // (an open trap door is nothing to him in the air over it: the hop over the one of 1353 in the Rupture Farms'
            // path 20, "when the first grinder is going up, jump to get past it")
            if (!sweep.mShutAt.empty() && body.mAir)
            {
                continue;
            }
            if (sweep.mHalf == body.mHalf && sweep.At(t < 0 ? 0 : t, x1, y1, x2, y2) && body.mX + wide + slack >= x1 && body.mX - wide - slack <= x2 && body.mY >= y1 && body.mY - body.mTall <= y2)
            {
                return false;
            }
        }
    }
    return true;
}

void GoToTask::Ridden(const NavNode& n, Body& body)
{
    // (on Elum, what things meet is the two of them: 69 up, 31 behind and 50 before, measured in Scrabania's paths 1 to 3
    // standing and walking)
    if (n.mRide)
    {
        body.mUp = std::max(body.mUp, 69);
        body.mBack = std::max(body.mBack, 31);
        body.mFront = std::max(body.mFront, 50);
    }
}

bool GoToTask::LedOnLift(const World& world, s32 abeX, s32 abeY)
{
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && std::abs(e.mLiveY - abeY) <= 30 && std::abs(e.mLiveX - abeX) <= 100)
        {
            return true;
        }
    }
    return false;
}

} // namespace BotAe
