#include <cmath>
#include "../TaskBase.hpp"
#include "GateShepherd.hpp"
#include "../../Moves/GoTo.hpp"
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

GateShepherdTask::~GateShepherdTask() = default;

const std::vector<GateShepherdTask::Gate>& GateShepherdTask::Zulag13()
{
    // (from its data: their floor's doors and anyone's plates at 1260, his plates (Abe's only) up at 1140)
    static const std::vector<Gate> gates = []()
    {
        std::vector<Gate> g(4);
        // The doors of 1612 (open at 149 = 0) and 1712 (open at 148 = 1); his plate of 1762 for 149 on his side, the
        // one of 1662 for 148 between his doors (1612 open at 148 = 1, 1712 at 149 = 0: his way in and out with 149 as
        // the Mudokons' first door has it). The Mudokons from 1037, past the doors of 862/962.
        g[0].mLowY = 1260;
        g[0].mTopY = 1140;
        g[0].mFromX = 1037;
        g[0].mDoor1X = 1612;
        g[0].mSw1 = 149;
        g[0].mOpen1 = 0;
        g[0].mDoor2X = 1712;
        g[0].mSw2 = 148;
        g[0].mOpen2 = 1;
        g[0].mPlate1X = 1762;
        g[0].mStand1X = 1787;
        g[0].mPlate2X = 1662;
        g[0].mZoneX1 = 1737;
        g[0].mZoneX2 = 1887;
        g[0].mLurePlateX = 1762;
        g[0].mLureX = 1712;
        // The doors of 2362 (open at 115 = 0) and 2462 (open at 150 = 1); his plate of 2512 for 115 on his side. His
        // plate of 2412 for 150 is between his doors of 2362 (open at 115 = 1) and 2462 (open at 150 = 0): set for
        // theirs, it shuts him in. So 150 from their floor, the plate of 2512 there. The Mudokons from 1737, past the
        // doors of 1612/1712.
        g[1].mLowY = 1260;
        g[1].mTopY = 1140;
        g[1].mFromX = 1737;
        g[1].mDoor1X = 2362;
        g[1].mSw1 = 115;
        g[1].mOpen1 = 0;
        g[1].mDoor2X = 2462;
        g[1].mSw2 = 150;
        g[1].mOpen2 = 1;
        g[1].mPlate1X = 2512;
        g[1].mStand1X = 2537;
        g[1].mHold2X = 2512;
        g[1].mHoldStandX = 2562;
        g[1].mZoneX1 = 2487;
        g[1].mZoneX2 = 2612;
        // The first door of 862 (open at 146 = 1), with his plate of 912 for 146 between his doors of 862 and 962: stood
        // by it, the Mudokons come to him from their start (412..487) over their plate of 812 for 146, each shutting the
        // door on those after it or opening it again. He opens it again until none is left before it. Gone on, the one
        // left at 837 was lost: his way back to his plate was shut by 146 = 0 (p20/runs/c43a, the full run nec/c43_full).
        g[2].mLowY = 1260;
        g[2].mTopY = 1140;
        g[2].mFromX = 400;
        g[2].mDoor1X = 862;
        g[2].mSw1 = 146;
        g[2].mOpen1 = 1;
        g[2].mDoor2X = 962;
        g[2].mSw2 = 147;
        g[2].mOpen2 = 0;
        g[2].mPlate1X = 912;
        g[2].mStand1X = 937;
        g[2].mZoneX1 = 887;
        g[2].mZoneX2 = 937;
        g[2].mFirstOnly = true;
        // (AE, saving them) The second door of 962 (open at 147 = 0), on its own: their plate of 912 between 862 and 962 turns 147
        // as each goes over it, so with five the door was shut on the last two at 937 as he went on; #1012 and #1015 were never
        // had again, nor the Shrykull for Secret 27: -5, nec/c67_full, z13/runs/base_s1. His plate for 147 on its far side is
        // the one of 1012 (FootSwitch#3006); he waits for them, or opens it again, from up to 1237, short of his door of 1275.
        g[3].mLowY = 1260;
        g[3].mTopY = 1140;
        g[3].mFromX = 875;
        g[3].mDoor1X = 962;
        g[3].mSw1 = 147;
        g[3].mOpen1 = 0;
        g[3].mDoor2X = 1612;
        g[3].mPlate1X = 1012;
        g[3].mStand1X = 1037;
        g[3].mZoneX1 = 987;
        g[3].mZoneX2 = 1237;
        g[3].mFirstOnly = true;
        return g;
    }();
    return gates;
}

std::vector<s32> GateShepherdTask::MudsOf(const Gate& gate, const World& world)
{
    std::vector<s32> xs;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && e.mLive && !e.mGone && !e.mHalf && std::abs(e.mLiveY - gate.mLowY) <= 20 && e.mLiveX >= gate.mFromX && e.mLiveX < gate.mDoor2X - 12)
        {
            xs.push_back(e.mLiveX);
        }
    }
    return xs;
}

bool GateShepherdTask::Lures(const Gate& gate, const std::vector<s32>& mudXs)
{
    bool before = false;
    bool past = false;
    for (const s32 x : mudXs)
    {
        before = before || (x >= gate.mFromX && x <= gate.mDoor1X + 12);
        past = past || (x > gate.mLurePlateX + 12 && x < gate.mLurePlateX + 150);
    }
    return gate.mLurePlateX != 0 && past && !before;
}

GateShepherdTask::Act GateShepherdTask::Decide(const Gate& gate, const std::vector<s32>& mudXs, s32 sw1, s32 sw2)
{
    s32 before = 0;
    s32 between = 0;
    s32 inDoor = 0;
    for (const s32 x : mudXs)
    {
        if (x < gate.mFromX || x >= gate.mDoor2X - 12)
        {
            continue;
        }
        if (x < gate.mDoor1X - 12)
        {
            before++;
        }
        else if (x > gate.mDoor1X + 12)
        {
            between++;
        }
        else
        {
            inDoor++;
        }
    }
    if (before + between + inDoor == 0 || (gate.mFirstOnly && before + inDoor == 0))
    {
        return Act::eDone;
    }
    if (inDoor > 0)
    {
        return Act::eWait;
    }
    const bool open1 = (sw1 != 0 ? 1 : 0) == gate.mOpen1;
    const bool open2 = (sw2 != 0 ? 1 : 0) == gate.mOpen2;
    // (the first door shut on some: open it. They go through it one or two at a time, each turning the second's switch
    // and then the first's again, and stop at the second door or go on through it as it is then)
    if (before > 0 && !open1)
    {
        return Act::eFlip1;
    }
    if (gate.mFirstOnly)
    {
        return Act::eWait;
    }
    // (all of them through the first door, or those before it standing at it open, which won't come: the second. His way to
    // his plate for it is through his door that the first door's switch works the other way round from theirs: shut while
    // theirs is, it is opened first. Zulag 13's 1712 up top, shut at 149 = 1: "no trip to his plate of 1662", p20/runs/r1_sw.)
    if (between > 0 && !open2)
    {
        return gate.mPlate2X == 0 ? Act::eHold2 : open1 ? Act::eTrip2 : Act::eFlip1;
    }
    return Act::eWait;
}

TaskStep GateShepherdTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Gate& g = Zulag13()[static_cast<std::size_t>(mGate)];
    if (mGo)
    {
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
    }
    // (up top between his doors, on the trip to his plate there: shut in by the Mudokons under him, who go to and fro
    // under him over the plate of their floor there that works his way out (1662, 149) even told to wait. He goes to and
    // fro too, until they have opened it again. Seed 2 from sv/saves/brewery_20, "blocked" at 1687 each time.)
    const bool inside = g.mPlate2X != 0 && std::abs(abe.mY - g.mTopY) <= 10 && abe.mX > g.mDoor1X + 12 && abe.mX < g.mDoor2X - 12;
    if (!mGo && !lastFailed.empty())
    {
        if (!inside)
        {
            return TaskStep::Failed(lastFailed);
        }
        mTrip.clear();
        mTripStep = 0;
        mPace = std::max(mPace, 1);
    }
    if (!abe.Settled() || abe.mMove != Move::eIdle)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mPace > 0 && mTrip.empty())
    {
        if (!inside)
        {
            mPace = 0;
        }
        else if ((world.Switch(g.mSw1) != 0 ? 1 : 0) == g.mOpen1)
        {
            bot.Log("his way out at " + std::to_string(g.mDoor2X) + " open again after " + std::to_string(mPace) + " goes to and fro");
            mPace = 0;
            mTrip = {{g.mDoor2X, 0, 0}, {g.mDoor2X, 1, 0}};
            mTripStep = 0;
            mWaited = 0;
        }
        else
        {
            if (++mPace > 16)
            {
                return TaskStep::Failed("shut in up top between the doors of " + std::to_string(g.mDoor1X) + "/" + std::to_string(g.mDoor2X));
            }
            if (mPace % 2 == 0)
            {
                return TaskStep::Do(Prim::Wait(30));
            }
            return TaskStep::Do(Prim::MoveTo(abe.mX < g.mPlate2X ? g.mDoor2X - 25 : g.mDoor1X + 25, Gait::eWalk));
        }
    }
    if (static_cast<s32>(abe.mFrame) - mSaidAt >= 0 && static_cast<s32>(abe.mFrame) - mSaidAt < 25)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (!mSay.empty())
    {
        const u32 word = mSay.front();
        mSay.erase(mSay.begin());
        mSaidAt = static_cast<s32>(abe.mFrame);
        return TaskStep::Do(Prim::Press(word, 6));
    }
    const std::vector<s32> xs = MudsOf(g, world);
    const bool top = std::abs(abe.mY - g.mTopY) <= 10;
    // His trip to his plate between his doors and back (steps as GoToTask's plate trip has them). They are told to wait
    // first, all of them, and to follow after: going after his x under him as he went to it, they stepped on the plate of
    // their floor between the doors (1662, 149) and shut his way back out at 1712, p20/runs/tr_c40.trace.
    if (!mTrip.empty())
    {
        if (mTripStep >= static_cast<s32>(mTrip.size()) || ++mWaited > 60)
        {
            mTrip.clear();
            mTripStep = 0;
            mWaited = 0;
            mStill = 0;
            mSay = {bot.SpeakAll(), bot.SpeakFollow()};
            return TaskStep::Do(Prim::Wait(2));
        }
        const std::array<s32, 3> step = mTrip[static_cast<std::size_t>(mTripStep)];
        if (step[1] == 2)
        {
            mTripStep++;
            return TaskStep::Do(Prim::Wait(2));
        }
        if (step[1] == 0)
        {
            mTripStep++;
            return TaskStep::Do(Prim::MoveTo(step[0], Gait::eWalk));
        }
        if (abe.mX != step[0])
        {
            return TaskStep::Do(Prim::MoveTo(step[0], Gait::eWalk));
        }
        if (abe.mFacingLeft != (step[2] != 0))
        {
            return TaskStep::Do(Prim::Face(step[2] != 0));
        }
        mTripStep++;
        return TaskStep::Do(Prim::Press(Btn::eHop));
    }
    // On the plate of their floor on his side, until those between the doors are out (or it was held by one of them
    // stood on it before him: off and on again)
    if (mHeld >= 0)
    {
        mHeld++;
        s32 between = 0;
        for (const s32 x : xs)
        {
            between += x > g.mDoor1X + 12 ? 1 : 0;
        }
        const bool open2 = (world.Switch(g.mSw2) != 0 ? 1 : 0) == g.mOpen2;
        if (between == 0 || mHeld > 600 || (!open2 && mHeld > 40))
        {
            bot.Log(std::string("on the plate of ") + std::to_string(g.mHold2X) + " " + std::to_string(mHeld) + " frames: " + std::to_string(between) + " left between the doors, switch " +
                    std::to_string(g.mSw2) + " is " + std::to_string(world.Switch(g.mSw2)));
            mHeld = -1;
            mStill = 0;
            mWaited = 0;
            if (between > 0)
            {
                return TaskStep::Do(Prim::MoveTo(g.mHoldStandX, Gait::eWalk));
            }
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mFlip == 2)
    {
        mFlip = 0;
        mStill = 0;
        mWaited = 0;
        return TaskStep::Do(Prim::MoveTo(g.mPlate1X, Gait::eWalk));
    }
    // Until they have stood still a while
    mStill = xs == mLastX ? mStill + 1 : 0;
    mLastX = xs;
    if (mStill < 40 && ++mWaited < 500)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    mStill = 0;
    mWaited = 0;
    const Act act = Decide(g, xs, world.Switch(g.mSw1), world.Switch(g.mSw2));
    std::string at;
    for (const s32 x : xs)
    {
        at += " " + std::to_string(x);
    }
    bot.Log("doors " + std::to_string(g.mDoor1X) + "/" + std::to_string(g.mDoor2X) + ": Mudokons at" + at + ", switches " + std::to_string(g.mSw1) + "=" + std::to_string(world.Switch(g.mSw1)) + " " +
            std::to_string(g.mSw2) + "=" + std::to_string(world.Switch(g.mSw2)) + ": " +
            (act == Act::eDone ? "all through" : act == Act::eWait ? "waiting" : act == Act::eFlip1 ? "his plate for the first door" : act == Act::eTrip2 ? "to his plate for the second door" : "onto their plate for the second door"));
    if (act == Act::eDone)
    {
        return TaskStep::Done();
    }
    // (the second door shut on some between the doors, one past it on his side going after him: not his trip to his plate
    // between his doors, as that one goes back over their plate of 1762 after him and turns it back, the door with it
    // (wired, they won't wait: "nuh-uh"). From his cell of 1712 instead: it stops on that plate, which opens the door and
    // holds it open as the others come through after him, back to his stand by a hop. Shut in up top, p20/full43.)
    if (g.mLurePlateX != 0 && top)
    {
        if (act == Act::eTrip2 && !mLured && abe.mX == g.mStand1X)
        {
            std::vector<s32> all;
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eMudokon && e.mLive && !e.mGone && !e.mHalf && std::abs(e.mLiveY - g.mLowY) <= 20)
                {
                    all.push_back(e.mLiveX);
                }
            }
            if (Lures(g, all))
            {
                bot.Log("a Mudokon past the doors of " + std::to_string(g.mDoor1X) + "/" + std::to_string(g.mDoor2X) + ": over to " + std::to_string(g.mLureX) + " for it to stop on their plate of " +
                        std::to_string(g.mLurePlateX));
                mLured = true;
                mTrip = {{g.mStand1X, 1, 1}};
                mTripStep = 0;
                mWaited = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        if (std::abs(abe.mX - g.mLureX) <= 5 && (world.Switch(g.mSw2) != 0 ? 1 : 0) == g.mOpen2)
        {
            mLured = false;
            mTrip = {{g.mLureX, 1, 0}};
            mTripStep = 0;
            mWaited = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    s32 left = 0;
    for (const s32 x : xs)
    {
        left += !g.mFirstOnly || x <= g.mDoor1X + 12 ? 1 : 0;
    }
    mNoGain = mLeft >= 0 && left >= mLeft ? mNoGain + 1 : 0;
    mLeft = left;
    if (++mActs > 30 || mNoGain > 8)
    {
        return TaskStep::Failed("the Mudokons under him did not all come through the doors of " + std::to_string(g.mDoor1X) + "/" + std::to_string(g.mDoor2X));
    }
    if (act == Act::eWait)
    {
        // (stood still with the way open: they no longer follow. Called again, facing them.)
        if (mCalls++ < 3)
        {
            mSay = {bot.SpeakAll(), bot.SpeakFollow()};
            return abe.mFacingLeft ? TaskStep::Do(Prim::Wait(1)) : TaskStep::Do(Prim::Face(true));
        }
        return TaskStep::Failed("the Mudokons under him stand at the open doors of " + std::to_string(g.mDoor1X) + "/" + std::to_string(g.mDoor2X));
    }
    const s32 half = abe.mHalfScale ? 1 : 0;
    if (act == Act::eFlip1 || act == Act::eTrip2)
    {
        if (!top || abe.mX < g.mZoneX1 - 30 || abe.mX > g.mZoneX2)
        {
            const s32 stand = nav.NodeAt(g.mStand1X, g.mTopY, half != 0, 10);
            if (stand < 0)
            {
                return TaskStep::Failed("no cell at " + std::to_string(g.mStand1X) + "," + std::to_string(g.mTopY));
            }
            mGo = GoToNode(stand);
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    if (act == Act::eFlip1)
    {
        if (std::abs(abe.mX - g.mPlate1X) < 13)
        {
            mFlip = 2;
            return TaskStep::Do(Prim::MoveTo(g.mStand1X, Gait::eWalk));
        }
        return TaskStep::Do(Prim::MoveTo(g.mPlate1X, Gait::eWalk));
    }
    if (act == Act::eTrip2)
    {
        // (from beside his plate for the first door, not on it: the trip is over no plate but the one it is to, and it
        // ends where it began. Stood on the plate of 1762 after it, "no trip to his plate of 1662", p20/runs/r2_c40.)
        if (std::abs(abe.mX - g.mPlate1X) < 13)
        {
            return TaskStep::Do(Prim::MoveTo(g.mStand1X, Gait::eWalk));
        }
        const s32 from = bot.AbeNode();
        const s32 plateNode = nav.NodeAt(g.mPlate2X, g.mTopY, half != 0, 10);
        const Entity* plate = nullptr;
        for (const Entity& e : world.mEntities)
        {
            plate = e.mKind == EntityKind::eFootSwitch && !e.mGone && e.CentreX() == g.mPlate2X && std::abs(e.mY2 - g.mTopY) <= 10 ? &e : plate;
        }
        std::map<s32, s32> state;
        std::vector<std::array<s32, 3>> steps;
        if (from < 0 || plateNode < 0 || !plate || !GoToTask::PlateTrip(nav, world, from, plateNode, *plate, state, steps))
        {
            return TaskStep::Failed("no trip to his plate of " + std::to_string(g.mPlate2X) + " and back over no other plate");
        }
        mTrip = steps;
        mTripStep = 0;
        mSay = {bot.SpeakAll(), bot.SpeakWait()};
        return TaskStep::Do(Prim::Wait(1));
    }
    // (Act::eHold2) down to their floor on his side, and onto the plate there from beside it
    if (top || std::abs(abe.mX - g.mHoldStandX) > 60)
    {
        const s32 stand = nav.NodeAt(g.mHoldStandX, g.mLowY, half != 0, 10);
        if (stand < 0)
        {
            return TaskStep::Failed("no cell at " + std::to_string(g.mHoldStandX) + "," + std::to_string(g.mLowY));
        }
        mGo = GoToNode(stand);
        return TaskStep::Do(Prim::Wait(1));
    }
    if (std::abs(abe.mX - g.mHold2X) < 13 || ++mHolds > 5)
    {
        return std::abs(abe.mX - g.mHold2X) < 13 ? TaskStep::Do(Prim::MoveTo(g.mHoldStandX, Gait::eWalk)) : TaskStep::Failed("their plate of " + std::to_string(g.mHold2X) + " did not open the door");
    }
    mHeld = 0;
    return TaskStep::Do(Prim::MoveTo(g.mHold2X, Gait::eWalk));
}

} // namespace BotAe
