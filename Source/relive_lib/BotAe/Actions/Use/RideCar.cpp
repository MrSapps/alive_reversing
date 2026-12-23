#include <cmath>
#include "../TaskBase.hpp"
#include "../Items/Disarm.hpp"
#include "../../Moves/GoTo.hpp"
#include "../Mudokons/Rescue.hpp"
#include "RideCar.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace BotAe {

RideCarTask::~RideCarTask() = default;

// AE, saving them: the floor the car is to get to is under the ceiling it hangs from (a car floor walled off for him on
// foot, that the car comes down onto from up there). Over a cell of it clear of the Mudokons there the car is stopped, and
// dropped (Action) onto the Slig that walks that floor as it comes under it; then out. The Mines' path 5, the floor of
// 1437..2012,460 under the ceiling of 320 with the three blind Mudokons of 1612..1812 and the Slig of 1537..1837 among them:
// "After you're attached to the ceiling, stop moving before you're over the blind Mudokons. Press square to drop down and
// crush the Slig when he's below you, then get out (press square again) and lead the Mudokons to the right". (Measured: let
// go of on the ceiling the car rolls on to the next cell and stops; stopped at 1537,360 the Slig stood under it for 40
// frames at the end of its beat, and dropped on it the car was down in 9 frames and smashed it, the Mudokon of 1612 not
// touched.) True with the step to do.
bool RideCarTask::DropStep(Bot& bot, const Entity& car, s32 x, s32 y, bool moved, s32 goingX, TaskStep& step)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const NavNode& dest = nav.Nodes()[mDest];
    const s32 cell = NavGraph::GridStep(car.mHalf);
    if (mDropDone)
    {
        return false;
    }
    if (mDropped)
    {
        // Down onto it, and out (off the end of a wall: on along it)
        if (moved || std::abs(y - dest.mY) > 12)
        {
            if (++mDropWaits > 60)
            {
                step = TaskStep::Failed("the car didn't come down onto the floor under it");
                return true;
            }
            step = TaskStep::Do(Prim::Wait(2));
            return true;
        }
        if (mDropFixed)
        {
            mDropped = false;
            mDropDone = true;
            mKey = 0;
            mStill = 0;
            mDud.clear();
            return false;
        }
        if (++mExits > 8)
        {
            step = TaskStep::Failed("couldn't get out of the car");
            return true;
        }
        bot.Log("out of the mine car at " + std::to_string(x) + "," + std::to_string(y));
        step = TaskStep::Do(Prim::Wait(8, Btn::eAction));
        return true;
    }
    // Hanging from the ceiling over the floor it is to get to (a cell he can walk to from where it is going)
    if (dest.mY - y < 60 || dest.mY - y > 160)
    {
        return false;
    }
    if (mDropCells.empty())
    {
        std::vector<s32> todo{mDest};
        std::set<s32> seen{mDest};
        while (!todo.empty())
        {
            const NavNode& n = nav.Nodes()[todo.back()];
            mDropCells.push_back(todo.back());
            todo.pop_back();
            for (s32 k = n.mFirstEdge; k < n.mFirstEdge + n.mEdgeCount; k++)
            {
                const NavEdge& e = nav.Edges()[k];
                if (e.mKind == EdgeKind::eWalk && nav.Nodes()[e.mTo].mLine == dest.mLine && seen.insert(e.mTo).second)
                {
                    todo.push_back(e.mTo);
                }
            }
        }
    }
    s32 lo = 1 << 30;
    s32 hi = -(1 << 30);
    for (const s32 c : mDropCells)
    {
        lo = std::min(lo, nav.Nodes()[c].mX);
        hi = std::max(hi, nav.Nodes()[c].mX);
    }
    if (x < lo - cell || x > hi + cell)
    {
        return false;
    }
    // (the Mudokons on that floor, any: the car comes down on whatever is under it)
    std::vector<s32> muds;
    for (const Entity& e : world.mEntities)
    {
        const s32 ey = e.mLive ? e.mLiveY : e.mY2;
        if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mHalf == car.mHalf && std::abs(ey - dest.mY) <= 25)
        {
            muds.push_back(e.mLive ? e.mLiveX : e.CentreX());
        }
    }
    // (the Slig that walks it: the one seen, or one of the map not seen yet, its camera not loaded)
    const SligAt* slig = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (!s.mPossessed && s.mHalf == car.mHalf && std::abs(s.mY - dest.mY) <= 25 && s.mX >= lo - cell && s.mX <= hi + cell && (!slig || std::abs(s.mX - x) < std::abs(slig->mX - x)))
        {
            slig = &s;
        }
    }
    s32 unseenX = -1;
    for (const Entity& e : slig ? NoneOf<Entity>() : world.mEntities)
    {
        if (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf == car.mHalf && std::abs(e.mY2 - dest.mY) <= 25 && e.CentreX() >= lo - cell && e.CentreX() <= hi + cell)
        {
            unseenX = e.CentreX();
        }
    }
    // The cell to drop from: clear of the Mudokons (the car is 40 wide), in the Slig's beat, the nearest
    const bool beat = slig && slig->mBeatMax > slig->mBeatMin;
    const s32 aimX = slig ? slig->mX : unseenX >= 0 ? unseenX : x;
    s32 best = -1;
    s32 bestScore = 1 << 30;
    for (const s32 c : mDropCells)
    {
        const NavNode& n = nav.Nodes()[c];
        bool clear = !n.mHazard;
        for (const s32 mx : muds)
        {
            clear = clear && std::abs(mx - n.mX) >= 45;
        }
        if (!clear || (beat && (n.mX < slig->mBeatMin - 5 || n.mX > slig->mBeatMax + 5)))
        {
            continue;
        }
        const s32 score = beat ? std::abs(n.mX - x) : std::abs(n.mX - aimX);
        if (score < bestScore)
        {
            best = c;
            bestScore = score;
        }
    }
    // (stuck where it is, at the bottom of a wall it went down that stops short of the floor: from there, and then on along
    // the floor. The Mines' path 5, the wall of 2050 down from the floor of the three Mudokons, ending at 580 over the floor of
    // 720 and its Slig: "Get back in the mine car and turn down the corner, then drop onto the Slig below".)
    if (mDropFixed)
    {
        bool clear = true;
        for (const s32 mx : muds)
        {
            clear = clear && std::abs(mx - x) >= 45;
        }
        if (!clear)
        {
            mDropDone = true;
            return false;
        }
        best = -2;
    }
    if (best == -1)
    {
        step = TaskStep::Failed("nowhere on the floor under the car clear of the Mudokons to drop it onto");
        return true;
    }
    const s32 bx = best >= 0 ? nav.Nodes()[best].mX : x;
    if (std::abs(x - bx) > 3 || moved)
    {
        // Over to it along the ceiling: let go of a cell short, it rolls on into it
        mDropWaits = 0;
        const s32 want = bx > x ? 1 : -1;
        if (moved && (goingX == -want || (goingX == want && std::abs(bx - x) < cell) || std::abs(x - bx) <= 3))
        {
            mKey = 0;
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        // (pushed that way and it doesn't go: it is on a wall)
        mDropPush = moved ? 0 : mDropPush + 1;
        if (mDropPush > 12)
        {
            bot.Log("the mine car goes no way along at " + std::to_string(x) + "," + std::to_string(y) + ": dropped from there");
            mDropFixed = true;
            mKey = 0;
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        mKey = want > 0 ? Btn::eRight : Btn::eLeft;
        step = TaskStep::Do(Prim::Wait(1, mKey));
        return true;
    }
    mSteps = 0;
    if (slig || unseenX >= 0)
    {
        // As the Slig comes under it: the fall takes 9 frames, so where it will be by then
        const s32 dx = slig && mDropSligX != (1 << 30) ? slig->mX - mDropSligX : 0;
        mDropSligX = slig ? slig->mX : (1 << 30);
        const bool under = slig && std::abs(slig->mX - bx) <= 25 && std::abs(slig->mX + dx * 9 - bx) <= 10;
        if (!under)
        {
            if (++mDropWaits > (slig ? 3000 : 300) || (mDropFixed && mDropWaits > 600))
            {
                if (mDropFixed)
                {
                    mDropWaits = 0;
                    mDropped = true;
                    step = TaskStep::Do(Prim::Wait(3, Btn::eAction));
                    return true;
                }
                step = TaskStep::Failed(slig ? "the Slig on the floor under the car never came under it" : "the Slig of the floor under the car is never seen");
                return true;
            }
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
    }
    bot.Log("dropping the mine car from " + std::to_string(x) + "," + std::to_string(y) + (slig ? " onto the Slig at " + std::to_string(slig->mX) : std::string()));
    mDropped = true;
    mDropWaits = 0;
    step = TaskStep::Do(Prim::Wait(3, Btn::eAction));
    return true;
}

// An alarm of a motion detector sounds now (the switch its beam sets is on)
static bool AlarmSounds(const World& world)
{
    for (const BeamArea& area : world.mBeamAreas)
    {
        if (area.mAlarm > 1 && world.Switch(area.mAlarm) != 0)
        {
            return true;
        }
    }
    return false;
}

bool RideCarTask::SligOfTrack(const Bot& bot, const Entity& car, s32 y, s32 lo, s32 hi)
{
    for (const SligAt& slig : bot.GetWorld().mSligs)
    {
        if (slig.mAsleep || slig.mPossessed || slig.mHalf != car.mHalf || std::abs(slig.mY - y) > 25)
        {
            continue;
        }
        s32 beatLo = 0;
        s32 beatHi = 0;
        bot.BeatOf(slig, beatLo, beatHi);
        if (beatHi <= beatLo)
        {
            beatLo = slig.mX;
            beatHi = slig.mX;
        }
        if (beatHi >= lo && beatLo <= hi)
        {
            return true;
        }
    }
    return false;
}

bool RideCarTask::PassBegin(const Bot& bot, const Entity& car, s32 x, s32 y, s32 dir)
{
    const World& world = bot.GetWorld();
    const s32 cell = NavGraph::GridStep(car.mHalf);
    // What lies behind the Sligs: the first Mudokon, UXB or beam on the floor ahead
    s32 nearest = 1 << 30;
    for (const Entity& e : world.mEntities)
    {
        const bool mud = e.mKind == EntityKind::eMudokon && e.mBlind;
        const bool uxb = e.mKind == EntityKind::eUxb;
        const s32 ex = mud ? (e.mLive ? e.mLiveX : e.CentreX()) : e.CentreX();
        const s32 ey = mud && e.mLive ? e.mLiveY : e.mY2;
        const s32 d = (ex - x) * dir;
        if ((mud || uxb) && !e.mGone && e.mHalf == car.mHalf && std::abs(ey - y) <= 25 && d > 0)
        {
            nearest = std::min(nearest, d);
        }
    }
    for (const BeamArea& area : world.mBeamAreas)
    {
        const s32 edge = dir > 0 ? area.mX1 : area.mX2;
        const s32 d = (edge - x) * dir;
        if (area.mHalf == car.mHalf && y >= area.mY1 - 40 && y <= area.mY2 + 40 && d > 0)
        {
            nearest = std::min(nearest, d);
        }
    }
    if (nearest >= (1 << 30))
    {
        return false;
    }
    // Let go four cells short of it: the car rolls on a cell, which leaves it three short
    const s32 holdTo = x + dir * (nearest - 4 * cell);
    if ((holdTo - x) * dir <= cell || !SligOfTrack(bot, car, y, std::min(x, holdTo) - cell, std::max(x, holdTo) + cell))
    {
        return false;
    }
    mPassDir = dir;
    mPassFrom = x;
    mPassHoldTo = holdTo;
    return true;
}

TaskStep RideCarTask::PassStep(Bot& bot, s32 x, s32 y, bool moved)
{
    const World& world = bot.GetWorld();
    const Entity* car = world.Find(mCar);
    const u32 key = mPassDir > 0 ? Btn::eRight : Btn::eLeft;
    const u32 back = mPassDir > 0 ? Btn::eLeft : Btn::eRight;
    switch (mPass)
    {
        case PassPhase::eAlarm:
            if (moved)
            {
                return TaskStep::Do(Prim::Wait(4));
            }
            // (in it, parked: he is safe in it under fire; the screen beyond is not loaded while an alarm sounds, a Slig asleep there wakes to it)
            if (AlarmSounds(world) && (mPassAlarmHeld += 4) < 900)
            {
                if (mPassAlarmHeld == 4)
                {
                    bot.Log("in the car at " + std::to_string(x) + ", Sligs of its track alive: the alarm waited out before the pass");
                }
                return TaskStep::Do(Prim::Wait(4));
            }
            bot.Log("the pass over the Sligs' beat from " + std::to_string(x) + " to " + std::to_string(mPassHoldTo));
            mPass = PassPhase::ePass;
            mKey = key;
            return TaskStep::Do(Prim::Wait(4, key));
        case PassPhase::ePass:
            if ((x - mPassHoldTo) * mPassDir >= 0)
            {
                mPass = PassPhase::eRoll;
                mPassStill = 0;
                mKey = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            // (a frame at a time: it goes 6 px a frame, and rolls some 20 on after the key is let go)
            mKey = key;
            return TaskStep::Do(Prim::Wait(1, key));
        case PassPhase::eRoll:
            // (still for a few looks: it comes to rest a cell on, and he is out of it only then)
            if (moved || ++mPassStill < 3)
            {
                if (moved)
                {
                    mPassStill = 0;
                }
                return TaskStep::Do(Prim::Wait(4));
            }
            // (not done till they are seen gone: back over the beat, and on again)
            if (car && SligOfTrack(bot, *car, y, std::min(mPassFrom, x) - 25, std::max(mPassFrom, x) + 25) && ++mPassTries < 3)
            {
                bot.Log("a Slig of the track lives after the pass: back over its beat");
                mPass = PassPhase::eBack;
                return TaskStep::Do(Prim::Wait(4, back));
            }
            bot.Log("the pass is over at " + std::to_string(x) + (mPassTries ? ", a Slig of the track still lives" : ""));
            mPass = PassPhase::eNone;
            mPassSpent = true;
            return TaskStep::Do(Prim::Wait(1));
        case PassPhase::eBack:
            if ((x - mPassFrom) * mPassDir <= 0)
            {
                mPass = PassPhase::eAlarm;
                mKey = 0;
                return TaskStep::Do(Prim::Wait(4));
            }
            return TaskStep::Do(Prim::Wait(4, back));
        case PassPhase::eNone:
            break;
    }
    return TaskStep::Do(Prim::Wait(1));
}

TaskStep RideCarTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const Entity* car = world.Find(mCar);
    if (!car || mDest < 0 || mDest >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Failed("no such entity");
    }
    // (saving them: only the steps in it. Out of it, a Mudokon led behind it and he waiting on the ledge of 2312,620 to be
    // let down as the Sligs turn, the Mines' path 5, the ride was given up twice, and the plan on foot past them killed him.)
    if (!mAhead && (!bot.SavesMudokons() || car->mState != 0) && ++mSteps > 900)
    {
        return TaskStep::Failed("the car didn't get there");
    }
    const NavNode& dest = nav.Nodes()[mDest];
    const s32 cell = NavGraph::GridStep(car->mHalf);
    // The Slig that never leaves the Mudokons' screen: the nearest awake one on their floor beyond the car
    const SligAt* lured = nullptr;
    if (mLurePhase > 0)
    {
        const s32 carX = car->mLive ? car->mLiveX : car->CentreX();
        for (const SligAt& slig : world.mSligs)
        {
            if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == car->mHalf && std::abs(slig.mY - mLureY) <= 45 && (slig.mX - carX) * mLureDir > 0 && (!lured || std::abs(slig.mX - carX) < std::abs(lured->mX - carX)))
            {
                lured = &slig;
            }
        }
        // (off its screen it isn't seen at all: gone only once the car has been at it)
        if ((!lured && mLurePhase == 3) || ++mLureFrames > 3000)
        {
            bot.Log(lured ? "the Slig never came after him" : "the Slig is gone: on");
            mLurePhase = 0;
            mAhead = 0;
            mAheadGroup.clear();
            mKey = 0;
            mDud.clear();
            mGo.reset();
            if (lured)
            {
                return TaskStep::Failed("the Slig on the Mudokons' floor never came after him");
            }
        }
    }
    if (car->mState == 0 && mLurePhase == 6)
    {
        mLurePhase = 1;
    }
    if (car->mState == 0 && (mLurePhase == 1 || mLurePhase == 2 || mLurePhase == 4))
    {
        const s32 carX = car->mLive ? car->mLiveX : car->CentreX();
        const s32 carY = car->mLive ? car->mLiveY : car->mY2;
        const s32 carNode = nav.NodeAt(carX, carY, car->mHalf, 30);
        const s32 sligCam = mLureCam;
        const bool seenBy = lured && nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5) == sligCam && lured->mFacingLeft == (lured->mX > bot.Abe().mX);
        // (an armed UXB on the Slig's floor among the Mudokons is turned off first: the Slig, running after him,
        // set it off and it killed them. "Sneak all the way over to the UXB. Crouch and deactivate it, and quickly
        // sneak back out the way you came before the Slig turns around.")
        // (AE, saving them: seen is back to the car at once, before the UXB too. Waited for on its screen as the Slig
        // stood there facing him, he was shot 60 frames after it turned, and the Mudokons between them with him: the
        // Mines' path 5, the Slig of 3637..3687, Abe at 3412.)
        const bool aeLure = bot.IsAe() && bot.SavesMudokons();
        if (aeLure && mLurePhase == 1 && seenBy && nav.CameraOf(carX, carY - 5) != sligCam)
        {
            bot.Log("the Slig at " + std::to_string(lured->mX) + " has seen him: back to the car" + (mLureDisarm ? std::string(", the UXB left") : std::string()));
            mLureDisarm.reset();
            mLurePhase = 2;
            mGo.reset();
        }
        if (mLurePhase == 1 && !mLureDisarm)
        {
            for (const Entity& uxb : world.mEntities)
            {
                if (uxb.mKind == EntityKind::eUxb && !uxb.mGone && uxb.mHalf == car->mHalf && std::abs(uxb.mY2 - mLureY) <= 25 && (uxb.CentreX() - carX) * mLureDir > 0 && nav.CameraOf(uxb.CentreX(), mLureY - 5) == sligCam)
                {
                    // (AE, saving them: as the Slig on its screen has its back to it, seen from a cell onto the screen; till
                    // then on to there. It never leaves the screen, so the frames till it sees the UXB are always few.)
                    if (aeLure)
                    {
                        const bool facing = lured && lured->mFacingLeft == (lured->mX > uxb.CentreX());
                        if ((!lured || facing) && (mUxbHeld += 2) < 6000)
                        {
                            break;
                        }
                    }
                    else if (SligSeesIn(bot, uxb.CentreX(), uxb.mY2, uxb.mHalf) < 110 && (mUxbHeld += 2) < 6000)
                    {
                        return TaskStep::Do(Prim::Wait(2));
                    }
                    bot.Log("the UXB at " + std::to_string(uxb.CentreX()) + " among the Mudokons first, before the Slig is got to come after him");
                    mLureDisarm = std::make_unique<DisarmTask>(uxb.CentreX(), uxb.mY2, uxb.mHalf, -1);
                    break;
                }
            }
        }
        if (mLureDisarm)
        {
            const TaskStep disarmStep = mLureDisarm->Next(bot, lastFailed);
            if (disarmStep.mKind == TaskStep::Kind::ePrim)
            {
                return disarmStep;
            }
            mLureDisarm.reset();
            mGo.reset();
            if (disarmStep.mKind == TaskStep::Kind::eFailed)
            {
                mLurePhase = 0;
                return TaskStep::Failed("couldn't turn off the UXB among the Mudokons: " + disarmStep.mWhy, disarmStep);
            }
        }
        if (mLurePhase == 1 && seenBy && nav.CameraOf(carX, carY - 5) != sligCam)
        {
            bot.Log("the Slig at " + std::to_string(lured->mX) + " has seen him: back to the car");
            mLurePhase = 2;
            mGo.reset();
        }
        if (mLurePhase == 1)
        {
            // (a cell onto its screen, at the edge nearest the car)
            const s32 camW = nav.Input().mCamW;
            const s32 mudEdgeX = carX + mLureDir * camW;
            s32 edge = mLureDir > 0 ? (mudEdgeX / camW) * camW : (mudEdgeX / camW + 1) * camW;
            // (the edge of the Mudokons' screen nearest the car)
            for (s32 ex = carX; std::abs(ex - carX) < 2 * camW; ex += mLureDir * 5)
            {
                if (nav.CameraOf(ex, mLureY - 5) == mLureCam)
                {
                    edge = ex;
                    break;
                }
            }
            const s32 spot = nav.NodeAt(edge + mLureDir * cell, mLureY, car->mHalf, 30);
            if (spot < 0)
            {
                mLurePhase = 0;
                return TaskStep::Failed("nowhere to be seen from on the Slig's screen");
            }
            if (!mGo)
            {
                mGo = GoToNode(spot);
            }
            const TaskStep goStep = mGo->Next(bot, lastFailed);
            if (goStep.mKind == TaskStep::Kind::ePrim)
            {
                return goStep;
            }
            mGo.reset();
            // (AE, saving them: facing the car, to be off at a run as soon as it turns to him)
            if (aeLure && bot.Abe().mFacingLeft != (mLureDir > 0))
            {
                return TaskStep::Do(Prim::Face(mLureDir > 0));
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        // Back in at a run: up, standing in its cell
        if (bot.AbeNode() != carNode)
        {
            if (!mGo)
            {
                mGo = GoToNode(carNode);
                mGo->SetHurry(true);
            }
            const TaskStep goStep = mGo->Next(bot, lastFailed);
            if (goStep.mKind == TaskStep::Kind::ePrim)
            {
                return goStep;
            }
            mGo.reset();
            if (bot.AbeNode() != carNode)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        return TaskStep::Do(Prim::Wait(14, Btn::eUp));
    }
    if (car->mState == 0 && mAhead)
    {
        // Out by the Mudokon ahead: the UXB by it off first, then it is led back behind the car
        const Entity* uxb = mAheadUxb ? world.Find(mAheadUxb) : nullptr;
        // (the UXB only with quiet enough to turn it off and be back up on the ledge before a Slig is in sight: done
        // with the Slig walking up, he was seen going back and shot at, the Mudokon with him. Till then off its
        // floor: the walkthrough's "when the Slig has come and gone, hop over the beam ... then quickly run and
        // jump back up to the ledge")
        if (!mAside && uxb && !uxb->mGone && SligSeesIn(bot, uxb->CentreX(), uxb->mY2, uxb->mHalf, bot.IsAe()) < 110 && (mUxbHeld += 6) < 6000)
        {
            const s32 abeNode = bot.AbeNode();
            const s32 floorY = uxb->mY2;
            const auto off = [&nav, floorY](s32 n)
            {
                return std::abs(nav.Nodes()[n].mY - floorY) > 45;
            };
            if (abeNode >= 0 && std::abs(nav.Nodes()[abeNode].mY - floorY) <= 45)
            {
                if (!mGo)
                {
                    mGo = std::make_unique<GoToTask>("off the Sligs' floor", off);
                }
                const TaskStep goStep = mGo->Next(bot, lastFailed);
                if (goStep.mKind == TaskStep::Kind::ePrim)
                {
                    return goStep;
                }
                mGo.reset();
            }
            // (all the way up: hanging from the ledge he is in plain sight of the floor below)
            if (bot.Abe().mMove == Move::eHang)
            {
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            return TaskStep::Do(Prim::Wait(6));
        }
        // (AE: not onto the next screen while an alarm sounds: a Slig asleep there that its loading makes wakes to it. The Mines'
        // path 5, the car past the beam of 2300..2527 and the Slig of 3137 that the Mudokons' screen loads.)
        bool alarm = false;
        for (const BeamArea& area : bot.IsAe() && !mAside ? world.mBeamAreas : NoneOf<BeamArea>())
        {
            alarm = alarm || (area.mAlarm > 1 && world.Switch(area.mAlarm) != 0);
        }
        if (alarm && (mAlarmHeld += 4) < 900)
        {
            return TaskStep::Do(Prim::Wait(4));
        }
        if (!mAside)
        {
            if (uxb && !uxb->mGone)
            {
                // (AE: from the cell by it on the car's side, gone to first: its screen may not be loaded, the car left on
                // the one before, and then it isn't in the world's live UXBs. The Mines' path 5: the car at 2237 for
                // UXB#9002 at 2437, "the UXB isn't there".)
                s32 stand = -1;
                if (bot.IsAe())
                {
                    const s32 carX = car->mLive ? car->mLiveX : car->CentreX();
                    const s32 side = carX < uxb->CentreX() ? -1 : 1;
                    stand = nav.NodeAt(uxb->CentreX() + side * NavGraph::GridStep(uxb->mHalf), uxb->mY2, uxb->mHalf, 12);
                }
                mAside = std::make_unique<DisarmTask>(uxb->CentreX(), uxb->mY2, uxb->mHalf, stand);
            }
            else
            {
                mAheadUxb = 0;
                auto lead = std::make_unique<RescueTask>(mAhead, mCar);
                lead->LeadOffDrill(mCar);
                lead->LeadBehindFor(bot.IsAe() ? mAheadDir : 0);
                lead->LeadGroup(static_cast<s32>(mAheadGroup.size()));
                mAside = std::move(lead);
            }
        }
        const TaskStep step = mAside->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mAside.reset();
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            const Entity* aheadMud = world.Find(mAhead);
            if (((step.mFlags & FailFlag::kNeverLeavesScreen) != 0) && aheadMud && mLureTries < 3)
            {
                const s32 carX = car->mLive ? car->mLiveX : car->CentreX();
                const s32 mudX = aheadMud->mLive ? aheadMud->mLiveX : aheadMud->CentreX();
                mLureDir = mudX > carX ? 1 : -1;
                mLureY = aheadMud->mLive ? aheadMud->mLiveY : aheadMud->mY2;
                mLureCam = nav.CameraOf(mudX, mLureY - 5);
                // (from off its screen: the car backed off it first, or the Slig shoots at him in the car across the
                // Mudokons)
                mLurePhase = nav.CameraOf(carX, mLureY - 5) == mLureCam ? 4 : 1;
                mLureFrames = 0;
                mLureTries++;
                mGo.reset();
                bot.Log("a Slig that never leaves the Mudokon's screen: to be got to come after him and run over with the car");
                return Next(bot, "");
            }
            return TaskStep::Failed("the Mudokon on the car's way: " + step.mWhy, step);
        }
        if (mAheadUxb)
        {
            mAheadUxb = 0;
            return Next(bot, "");
        }
        bot.Log("Mudokon#" + std::to_string(mAhead) + " is behind the mine car: on");
        mLed.push_back(mAhead);
        mSteps = 0;
        // (those that came along with it and are behind the car too: any still in its way is met again)
        const s32 carNow = car->mLive ? car->mLiveX : car->CentreX();
        const Entity* leader = world.Find(mAhead);
        for (u32 other : mAheadGroup)
        {
            const Entity* o = world.Find(other);
            if (o && leader && ((o->mLive ? o->mLiveX : o->CentreX()) - carNow) * ((leader->mLive ? leader->mLiveX : leader->CentreX()) - carNow) > 0)
            {
                mLed.push_back(other);
            }
        }
        mAheadGroup.clear();
        mAhead = 0;
        mEnters = 0;
        mKey = 0;
        mDud.clear();
        return Next(bot, "");
    }
    if (car->mState == 0)
    {
        if (mExits > 0)
        {
            return TaskStep::Done();
        }
        // To it and in: up, standing in its cell
        const s32 carX = car->mLive ? car->mLiveX : car->CentreX();
        const s32 carY = car->mLive ? car->mLiveY : car->mY2;
        const s32 at = nav.NodeAt(carX, carY, car->mHalf, 30);
        if (at < 0)
        {
            return TaskStep::Failed("the car isn't on a floor");
        }
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        if (bot.AbeNode() != at)
        {
            mGo = GoToNode(at);
            return Next(bot, "");
        }
        if (++mEnters > 6)
        {
            return TaskStep::Failed("couldn't get into the car");
        }
        bot.Log("getting into the mine car at " + std::to_string(carX) + "," + std::to_string(carY));
        return TaskStep::Do(Prim::Wait(14, Btn::eUp));
    }

    const s32 x = car->mLiveX;
    const s32 y = car->mLiveY;
    const bool moved = std::abs(x - mLastX) + std::abs(y - mLastY) > 2;
    // (the way it is actually going along a floor: up held, it follows its track round onto a ceiling or a floor
    // above and on along it)
    const s32 goingX = moved && std::abs(x - mLastX) > std::abs(y - mLastY) ? (x > mLastX ? 1 : -1) : 0;
    mLastX = x;
    mLastY = y;
    // AE, saving them: the floor it is to get to under the ceiling it hangs from, dropped onto (DropStep)
    if (bot.IsAe() && bot.SavesMudokons() && mLurePhase == 0 && !mAhead)
    {
        TaskStep drop;
        if (DropStep(bot, *car, x, y, moved, goingX, drop))
        {
            return drop;
        }
    }
    // A blind Mudokon to save on its floor ahead (or a UXB just short of one): stopped short of it, and out
    if (mLurePhase == 2)
    {
        mLurePhase = 3;
    }
    if (mLurePhase == 4)
    {
        mLurePhase = 5;
    }
    if (mLurePhase == 5 || mLurePhase == 6)
    {
        // Backed off the Mudokons' screen, a cell clear of it, and out
        if (mLurePhase == 5 && nav.CameraOf(x + mLureDir * cell, y - 5) == mLureCam)
        {
            mKey = mLureDir > 0 ? Btn::eLeft : Btn::eRight;
            return TaskStep::Do(Prim::Wait(4, mKey));
        }
        mLurePhase = 6;
        if (moved)
        {
            return TaskStep::Do(Prim::Wait(4));
        }
        return TaskStep::Do(Prim::Wait(8, Btn::eAction));
    }
    if (mLurePhase == 3 && lured)
    {
        // At it once it is near enough to be had before it turns back: its own screen, or coming. Only once it is
        // nearer than any blind Mudokon or UXB on the floor: driven over the UXB by the three on the top floor, the
        // car set it off and it killed them.
        const bool coming = lured->mFacingLeft == (lured->mX > x);
        s32 obstacle = 1 << 30;
        for (const Entity& e : world.mEntities)
        {
            const s32 ex = e.mLive ? e.mLiveX : e.CentreX();
            const s32 ey = e.mLive ? e.mLiveY : e.mY2;
            if (((e.mKind == EntityKind::eMudokon && e.mBlind) || e.mKind == EntityKind::eUxb) && !e.mGone && e.mHalf == car->mHalf && std::abs(ey - y) <= 25 && (ex - x) * mLureDir > 0)
            {
                obstacle = std::min(obstacle, std::abs(ex - x));
            }
        }
        const bool clear = std::abs(lured->mX - x) + 2 * cell < obstacle;
        if (clear && (std::abs(lured->mX - x) < 250 || (coming && nav.CameraOf(lured->mX, lured->mY - 5) == nav.CameraOf(x, y - 5))))
        {
            mKey = mLureDir > 0 ? Btn::eRight : Btn::eLeft;
            return TaskStep::Do(Prim::Wait(4, mKey));
        }
        return TaskStep::Do(Prim::Wait(4));
    }
    if (mPass != PassPhase::eNone)
    {
        return PassStep(bot, x, y, moved);
    }
    // (before it moves too: in again short of a UXB, the first push would set it off)
    if (!mAhead && bot.SavesMudokons() && (goingX != 0 || mKey == Btn::eRight || mKey == Btn::eLeft || (mKey == 0 && std::abs(dest.mY - y) <= 12) || (mKey == 0 && dest.mX != x)))
    {
        const s32 dir = goingX != 0 ? goingX : mKey == Btn::eRight ? 1 : mKey == Btn::eLeft ? -1 : (dest.mX >= x ? 1 : -1);
        const Entity* near = nullptr;
        s32 nearD = 32 * cell + 1;
        for (const Entity& mud : world.mEntities)
        {
            const s32 d = ((mud.mLive ? mud.mLiveX : mud.CentreX()) - x) * dir;
            // (nor one within the boxes of the car and the Mudokon behind it, a cell and a half: the car's box reaches a cell from its centre (the
            // car is 12 wide, MineCar.cpp mineCarWidthUnscaled, and a cell more to its ends), a Mudokon's half a cell; MineCar::RunThingsOver kills what
            // its box overlaps as it moves, at 25 behind and not at 50, the trace of the push. The car kills what its box touches as it moves. The Mines' path 5,
            // #10006 left waiting at 2737 by the car stopped at 2762: run over by the first push, 11 of the 64.)
            // (one led behind it before is no exception: the next "follow me" is heard by all on the screen, and the
            // Mines' path 5's top floor had one walk back to the car and be run over)
            if (mud.mKind == EntityKind::eMudokon && mud.mBlind && !mud.mGone && mud.mHalf == car->mHalf && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - y) <= 25 && d > -(3 * cell) / 2 && d < nearD)
            {
                near = &mud;
                nearD = d;
            }
        }
        s32 stopD = nearD;
        u32 uxbId = 0;
        for (const Entity& uxb : near ? world.mEntities : NoneOf<Entity>())
        {
            const s32 d = (uxb.CentreX() - x) * dir;
            if (uxb.mKind == EntityKind::eUxb && !uxb.mGone && std::abs(uxb.mY2 - y) <= 25 && d > 0 && d <= nearD && d < stopD)
            {
                stopD = d;
                uxbId = uxb.mId;
            }
        }
        // (stopped on the screen before its own, as the walkthrough leaves the car: driven onto its screen the car
        // wakes the Sligs there, and they shoot it. The Mines' path 5: "Get him behind the mine car on the left".)
        const s32 mudCam = near ? nav.CameraOf(x + nearD * dir, y - 5) : -1;
        // (and on its screen already, got back into after a retry: no further)
        // (AE: four cells on: a step of the car is 50 and let go of it rolls on to the next cell, so at two it came onto the
        // screen all the same. The Mines' path 5: stopped at 2618 for #10005, it rolled to 2643, and the Slig of 3137 that
        // its screen loads woke to the alarm the car had set off at the beam of 2300..2527, and walked by the Mudokons.)
        // (AE, saving them, with no alarm sounding: two, so that it stops a cell onto the Mudokon's screen. A blind Mudokon led
        // back past it from there stops as it leaves Abe's screen, not facing him (Mudokon::Brain_ListeningToAbe_State_5), some
        // 40 short of the screen's edge, and stopped on the screen before, the car stood over it and ran it over when set off
        // (MineCar::RunThingsOver: anything its box overlaps). The Mines' path 5: the car of 2237, #9000 led back from the ledge
        // of 2312,620 stood at 2210, killed by the car's first move right; "Get him behind the mine car on the left".)
        bool alarmOn = false;
        for (const BeamArea& area : bot.IsAe() ? world.mBeamAreas : NoneOf<BeamArea>())
        {
            alarmOn = alarmOn || (area.mAlarm > 1 && world.Switch(area.mAlarm) != 0);
        }
        const s32 ahead = (bot.IsAe() && alarmOn ? 4 : 2) * cell;
        const bool nextScreen = near && mudCam >= 0 && (nav.CameraOf(x, y - 5) == mudCam || nav.CameraOf(x + ahead * dir, y - 5) == mudCam);
        // (AE, saving them: with Sligs of the track alive the ride is not ended here: one pass over their beat first, PassBegin)
        if (near && (nextScreen || stopD <= 3 * cell) && !mPassSpent && bot.IsAe() && PassBegin(bot, *car, x, y, dir))
        {
            bot.Log("Mudokon#" + std::to_string(near->mId) + " on the mine car's way at " + std::to_string(x + nearD * dir) + ", Sligs of its track alive at " + std::to_string(x) + ": not stopped here, the pass first");
            mPass = PassPhase::eAlarm;
            mKey = 0;
            return TaskStep::Do(Prim::Wait(4));
        }
        if (near && (nextScreen || stopD <= 3 * cell))
        {
            // (and every other blind one on its floor and screen, either side of the car: a follow me is heard by
            // all of them there, and one led on its own had the others walk back into the car's way. The Mines'
            // path 5: the two at 2925 and 2950, and the top floor's three.)
            mAheadGroup.clear();
            const s32 nearX = near->mLive ? near->mLiveX : near->CentreX();
            const s32 nearCam = nav.CameraOf(nearX, y - 5);
            for (const Entity& other : world.mEntities)
            {
                const s32 ox = other.mLive ? other.mLiveX : other.CentreX();
                if (&other != near && other.mKind == EntityKind::eMudokon && other.mBlind && !other.mGone && other.mHalf == car->mHalf && std::abs((other.mLive ? other.mLiveY : other.mY2) - y) <= 25 && (nav.CameraOf(ox, y - 5) == nearCam || ((ox - nearX) * dir >= 0 && std::abs(ox - nearX) <= 3 * cell)))
                {
                    mAheadGroup.push_back(other.mId);
                }
            }
            mAhead = near->mId;
            mAheadDir = dir;
            mAheadUxb = uxbId;
            mAsideExits = 0;
            mSquishWaits = 0;
            bot.Log("Mudokon#" + std::to_string(near->mId) + " on the mine car's way at " + std::to_string(x + nearD * dir) + (uxbId ? " (a UXB short of it)" : "") + ": stopping the car");
        }
    }
    if (mAhead)
    {
        if (moved)
        {
            return TaskStep::Do(Prim::Wait(4));
        }
        // (AE, saving them: an awake Slig on its floor between it and where it stopped, waited for in it and run over as
        // it comes within a step, the alarm quiet: out by it, he was shot. The Mines' path 5: the car stopped at 2568 for
        // #10005 with Slig 10001 of 2587..2737 still about, and it shot him at the UXB of 2887 from 2637; "enter and use it
        // to squish the Sligs".)
        const Entity* aheadMud = bot.IsAe() && bot.SavesMudokons() && mSquishWaits < 3000 ? world.Find(mAhead) : nullptr;
        if (aheadMud)
        {
            const s32 mudX = aheadMud->mLive ? aheadMud->mLiveX : aheadMud->CentreX();
            const s32 dir = mudX > x ? 1 : -1;
            s32 stopD = std::abs(mudX - x);
            const Entity* aheadUxb = mAheadUxb ? world.Find(mAheadUxb) : nullptr;
            if (aheadUxb && !aheadUxb->mGone)
            {
                stopD = std::min(stopD, std::abs(aheadUxb->CentreX() - x));
            }
            const SligAt* slig = nullptr;
            for (const SligAt& s : world.mSligs)
            {
                const s32 d = (s.mX - x) * dir;
                if (!s.mAsleep && !s.mPossessed && s.mHalf == car->mHalf && std::abs(s.mY - y) <= 25 && d > -cell / 2 && d < stopD - 2 * cell && (!slig || d < (slig->mX - x) * dir))
                {
                    slig = &s;
                }
            }
            if (slig)
            {
                bool alarm = false;
                for (const BeamArea& area : world.mBeamAreas)
                {
                    alarm = alarm || (area.mAlarm > 1 && world.Switch(area.mAlarm) != 0);
                }
                if ((slig->mX - x) * dir <= 2 * cell + 5 && !alarm)
                {
                    bot.Log("the Slig at " + std::to_string(slig->mX) + " between the car and the Mudokon: run over");
                    mKey = dir > 0 ? Btn::eRight : Btn::eLeft;
                    mSquishWaits += 4;
                    return TaskStep::Do(Prim::Wait(4, mKey));
                }
                mSquishWaits += 2;
                return TaskStep::Do(Prim::Wait(2));
            }
        }
        if (++mAsideExits > 8)
        {
            return TaskStep::Failed("couldn't get out of the car short of the Mudokon");
        }
        return TaskStep::Do(Prim::Wait(8, Btn::eAction));
    }
    // (AE, saving them: on the floor of where it is going, let go of two cells short of it: it rolls on into the next cell and
    // stops, and out a cell short will do. Held on, a step of it is 50, and at a wall it goes up it: the Mines' path 5, ridden
    // to the portal of 3312 by the wall of 3325, it was gone up the wall before it was seen there.)
    const bool nearDest = bot.IsAe() && bot.SavesMudokons() && std::abs(y - dest.mY) <= 12 && std::abs(x - dest.mX) <= 2 * cell;
    if (nearDest && moved)
    {
        mKey = 0;
        return TaskStep::Do(Prim::Wait(1));
    }
    if ((std::abs(x - dest.mX) <= cell / 2 + 2 || (nearDest && std::abs(x - dest.mX) <= cell + 2)) && std::abs(y - dest.mY) <= 12)
    {
        if (moved)
        {
            return TaskStep::Do(Prim::Wait(6));
        }
        if (++mExits > 8)
        {
            return TaskStep::Failed("couldn't get out of the car");
        }
        bot.Log("out of the mine car at " + std::to_string(x) + "," + std::to_string(y));
        return TaskStep::Do(Prim::Wait(8, Btn::eAction));
    }
    if (moved)
    {
        mStill = 0;
        mDud.clear();
        mWent = mKey;
        return TaskStep::Do(Prim::Wait(8, mKey));
    }
    if (mKey && ++mStill < 3)
    {
        return TaskStep::Do(Prim::Wait(8, mKey));
    }
    // It does nothing here: the next way to try. Towards where it is going first, and back the way it came last.
    if (mKey)
    {
        mDud.push_back(mKey);
    }
    const u32 towardsX = dest.mX >= x ? Btn::eRight : Btn::eLeft;
    const u32 awayX = dest.mX >= x ? Btn::eLeft : Btn::eRight;
    const u32 towardsY = dest.mY >= y ? Btn::eDown : Btn::eUp;
    const u32 awayY = dest.mY >= y ? Btn::eUp : Btn::eDown;
    const auto opposite = [](u32 key) -> u32
    {
        return key == Btn::eLeft ? Btn::eRight : key == Btn::eRight ? Btn::eLeft : key == Btn::eUp ? Btn::eDown : key == Btn::eDown ? Btn::eUp : 0;
    };
    const u32 order[4] = {towardsX, towardsY, awayY, awayX};
    u32 next = 0;
    for (s32 pass = 0; pass < 2 && !next; pass++)
    {
        for (u32 key : order)
        {
            if (!next && std::find(mDud.begin(), mDud.end(), key) == mDud.end() && (pass == 1 || key != opposite(mWent)))
            {
                next = key;
            }
        }
    }
    if (!next)
    {
        return TaskStep::Failed("the car goes no way from " + std::to_string(x) + "," + std::to_string(y));
    }
    mKey = next;
    mStill = 0;
    for (const Entity& m : world.mEntities)
    {
        if (m.mKind == EntityKind::eMudokon && !m.mGone)
        {
            bot.Log("(at the push: Mudokon#" + std::to_string(m.mId) + " at " + std::to_string(m.mLive ? m.mLiveX : m.CentreX()) + "," + std::to_string(m.mLive ? m.mLiveY : m.mY2) + " state " + std::to_string(m.mState) + (m.mBlind ? " blind" : "") + (m.mFollowing ? " following" : "") + ")");
        }
    }
    bot.Log("mine car at " + std::to_string(x) + "," + std::to_string(y) + ": trying " + (next == Btn::eLeft ? "left" : next == Btn::eRight ? "right" : next == Btn::eUp ? "up" : "down"));
    return TaskStep::Do(Prim::Wait(8, mKey));
}

} // namespace BotAe
