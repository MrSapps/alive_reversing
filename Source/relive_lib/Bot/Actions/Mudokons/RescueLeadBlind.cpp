#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "Recruit.hpp"
#include "Rescue.hpp"
#include "../Use/Use.hpp"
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

namespace Bot {

bool RescueTask::ZulagSevenGroupRide(const Bot& bot) const
{
    return bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && bot.Nav().Input().mPath == 6 && mAllHear && mLeadTo < 0 && mBlindRide >= 0 && mBlindStop >= 0 &&
           bot.Nav().Nodes()[mBlindStop].mLiftStop >= 0;
}

std::vector<const Entity*> RescueTask::BlindGroupBy(const World& world, const Entity& mud, s32 reach)
{
    std::vector<const Entity*> group;
    const s32 x = mud.mLive ? mud.mLiveX : mud.CentreX();
    const s32 y = mud.mLive ? mud.mLiveY : mud.mY2;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && e.mBlind && e.mLive && !e.mGone && e.mHalf == mud.mHalf && std::abs(e.mLiveY - y) <= 10 && std::abs(e.mLiveX - x) <= reach)
        {
            group.push_back(&e);
        }
    }
    return group;
}

const Entity* RescueTask::AoLeftOnFloor(const World& world, const NavGraph& nav, const Entity& mud, s32 endNode, s32 backFrom, const NavGraph::EdgeCost& abeCost)
{
    if (endNode < 0 || backFrom < 0)
    {
        return nullptr;
    }
    std::vector<s32> back;
    if (nav.FindPath(backFrom, endNode, abeCost, back) && Domain::NearWay(nav, back))
    {
        return nullptr;
    }
    const auto walks = [](const NavEdge& e) -> s32
    { return e.mKind == EdgeKind::eWalk ? e.mCost : -1; };
    const Entity* best = nullptr;
    s32 bestDist = 0;
    for (const Entity& e : world.mEntities)
    {
        if (e.mId == mud.mId || e.mKind != EntityKind::eMudokon || e.mGone || e.mRingGiver || e.mFollowing || e.mBlind || e.mMood != MudMood::eNormal || e.mHalf != mud.mHalf)
        {
            continue;
        }
        // (off his screen: where it was last seen, else where it was put)
        const bool seen = e.mLive || e.mLiveX != 0 || e.mLiveY != 0;
        const s32 ex = seen ? e.mLiveX : e.CentreX();
        const s32 ey = seen ? e.mLiveY : e.mY2;
        const s32 at = nav.NodeAt(ex, ey, e.mHalf, 10);
        std::vector<s32> way;
        if (at < 0 || (at != endNode && !nav.FindPath(endNode, at, walks, way)))
        {
            continue;
        }
        const s32 dist = std::abs(ex - nav.Nodes()[static_cast<std::size_t>(endNode)].mX);
        if (!best || dist < bestDist)
        {
            best = &e;
            bestDist = dist;
        }
    }
    return best;
}

const Entity* RescueTask::StragglerBy(const World& world, const Entity& mud, s32 x, s32 y, s32 reach)
{
    const Entity* best = nullptr;
    for (const Entity& e : world.mEntities)
    {
        if (&e == &mud || e.mKind != EntityKind::eMudokon || !e.mLive || e.mGone || e.mRingGiver || e.mFollowing || e.mHalf != mud.mHalf || std::abs(e.mLiveY - y) > 10 ||
            std::abs(e.mLiveX - x) > reach)
        {
            continue;
        }
        if (!best || std::abs(e.mLiveX - x) < std::abs(best->mLiveX - x))
        {
            best = &e;
        }
    }
    return best;
}

bool RescueTask::BlindWalkClearOfSweep(const SweepAt& sweep, s32 mudX, s32 mudY, s32 stopX)
{
    // (measured, Zulag 7's drills of 200 and Drill#11002: from the follow me decided on to the wait said a cell and a half
    // short of the stop, 68 frames for 38 (twice) and 59 for 13: off 54 frames on, at 25/9 a frame, Mudokon::Motion_1_WalkLoop)
    const s32 dir = stopX > mudX ? 1 : -1;
    const s32 dist = std::abs(stopX - mudX);
    const s32 early = 48;
    const s32 late = 62;
    const s32 last = late + dist * 10 / 24 + 4;
    for (s32 t = early; t <= last; t++)
    {
        // (its middle: as far as it may be by now, and as little)
        const s32 fast = std::min(dist, (t - early) * 3);
        const s32 slow = std::min(dist, std::max(0, (t - late) * 24 / 10));
        const s32 lo = std::min(mudX + dir * slow, mudX + dir * fast);
        const s32 hi = std::max(mudX + dir * slow, mudX + dir * fast);
        s32 x1 = 0;
        s32 y1 = 0;
        s32 x2 = 0;
        s32 y2 = 0;
        if (sweep.At(t, x1, y1, x2, y2) && hi >= x1 - 5 && lo <= x2 + 5 && y2 >= mudY - 60 && y1 <= mudY + 5)
        {
            return false;
        }
    }
    return true;
}

const Entity* RescueTask::BlindAheadOf(const World& world, const Entity& mud, s32 y, s32 dir)
{
    const Entity* front = nullptr;
    s32 frontX = mud.mLive ? mud.mLiveX : mud.CentreX();
    for (const Entity& e : world.mEntities)
    {
        if (&e != &mud && e.mKind == EntityKind::eMudokon && e.mBlind && e.mLive && !e.mGone && e.mFollowing && e.mHalf == mud.mHalf && std::abs(e.mLiveY - y) <= 10 &&
            (e.mLiveX - frontX) * dir > 0)
        {
            front = &e;
            frontX = e.mLiveX;
        }
    }
    return front;
}

bool RescueTask::LeadBlind(Bot& bot, const Entity& mud, const Entity& portal, const std::string& lastFailed, TaskStep& step)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32 cell = NavGraph::GridStep(mud.mHalf);
    if (mUse)
    {
        step = mUse->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return false;
        }
        mUse.reset();
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            step = TaskStep::Failed("couldn't open the trap door under the Mudokon: " + step.mWhy, step);
            return false;
        }
        mBlindPhase = 5;
        mBlindWaits = 0;
    }
    if (mRecruit)
    {
        // (every blind one of its screen led with it: BlindEscortTask)
        if (mAllHear)
        {
            mRecruit->SetAll(true);
        }
        step = mRecruit->Next(bot, lastFailed);
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return false;
        }
        mRecruit.reset();
        mBlindPhase = 2;
        mBlindWaits = 0;
        // (the all o' ya said to a group before its follow me: on to wait for them all to face their way, ZulagSevenGroupRide)
        if (mBlindFaceHelloing)
        {
            mBlindFaceHelloing = false;
            mBlindPhase = 10;
        }
        // (it listens to the hello said from elsewhere: the follow me from where it was to be told from)
        if (mBlindHelloing)
        {
            mBlindHelloing = false;
            mBlindHello = -1;
            mGo = GoToNode(mBlindTalk);
            mBlindPhase = 8;
        }
    }
    const s32 mudNode = Domain::UseNode(nav, mud, nullptr);
    const s32 mudX = mud.mLive ? mud.mLiveX : mud.CentreX();

    switch (mBlindPhase)
    {
        case 0: // where to next
        {
            // (led only out from under a drill: it stands clear of it now)
            if (mOffDrill)
            {
                const Entity* drill = world.Find(mOffDrill);
                if (!drill || OffDone(*drill, mud, mudX, mud.mLive ? mud.mLiveY : mud.mY2, bot.IsAe() && bot.SavesMudokons()))
                {
                    bot.Log("the blind Mudokon is out from under Drill#" + std::to_string(mOffDrill) + " at " + std::to_string(mudX));
                    step = TaskStep::Done();
                    return false;
                }
            }
            if (mudNode < 0)
            {
                step = TaskStep::Failed("the blind Mudokon isn't on a floor");
                return false;
            }
            std::vector<s32> way;
            // (behind a mine car: back along its floor to two cells past the car)
            const Entity* car = mOffDrill ? world.Find(mOffDrill) : nullptr;
            if (car && car->mKind == EntityKind::eMineCar)
            {
                const s32 carX = car->mLive ? car->mLiveX : car->CentreX();
                if (mBehindDir == 0)
                {
                    mBehindDir = mudX > carX ? 1 : -1;
                }
                mBlindDir = -mBehindDir;
                mBlindTrap = -1;
                mBlindRide = -1;
                // (begun only with quiet enough for all of it: hello, its answer, follow me, and its walk back past the
                // car. Off the Slig's floor till then. The Mines' path 5: a Slig comes onto the screen at 2587.)
                // (up to a ledge over its floor on its screen first, where there is one: led from there he is never in
                // the Sligs' sight)
                {
                    const s32 mudY = mud.mLive ? mud.mLiveY : mud.mY2;
                    const s32 mudCam = nav.CameraOf(mudX, mudY - 5);
                    const NavGraph* graph = &nav;
                    const auto ledge = [graph, mudY, mudCam](s32 n)
                    {
                        const NavNode& node = graph->Nodes()[n];
                        return node.mY < mudY - 45 && node.mY > mudY - 200 && graph->CameraOf(node.mX, node.mY - 5) == mudCam;
                    };
                    const s32 abeNode = bot.AbeNode();
                    std::vector<s32> up;
                    if (mBlindTries == 0 && !mLedgeGone && abeNode >= 0 && std::abs(bot.Abe().mY - mudY) <= 45 && nav.FindPath(abeNode, ledge, bot.EdgeCostFn(), up) && up.size() <= 12)
                    {
                        if (!mLedgeGo)
                        {
                            mLedgeGo = std::make_unique<GoToTask>("up over the Mudokon", ledge);
                        }
                        const TaskStep upStep = mLedgeGo->Next(bot, lastFailed);
                        if (upStep.mKind == TaskStep::Kind::ePrim)
                        {
                            step = upStep;
                            return false;
                        }
                        mLedgeGo.reset();
                        mLedgeGone = true;
                    }
                    if (bot.Abe().mMove == Move::eHang)
                    {
                        step = TaskStep::Do(Prim::Press(Btn::eUp));
                        return false;
                    }
                }
                // (AE, saving them: with a motion detector's beam between it and the car, told from the cell of its screen
                // furthest from it on the car's side that is out of the beam, see BeamTalkSpot. Said from a cell or two by
                // it, in the beam, the hello is a motion the beam sees (MotionDetector::IsInLaser: only standing still is
                // safe), and the alarm woke the Slig asleep at 3137 beside him. The Mines' path 5, #10005 and #10006 at
                // 2937/2962 past the beam of 2825..2927, talked to from 2887: run from to the ledge of 2312,620 and back
                // 943 times in a full run. It walks through the beam all the same, and the alarm wakes that Slig: "Get them
                // past the Motion Detector, then past the mine car ... take the car and squish the last Slig", Abe on ahead
                // of it off the screen by then.)
                if (mBlindTries == 0 && bot.IsAe() && bot.SavesMudokons() && std::abs(bot.Abe().mY - (mud.mLive ? mud.mLiveY : mud.mY2)) <= 45)
                {
                    const s32 spot = Domain::BeamTalkSpot(nav, world, mudNode, mudX, carX, mBlindDir);
                    if (spot >= 0)
                    {
                        const s32 behind = 3 + mGroup;
                        mBlindStop = nav.NodeAt(carX - mBehindDir * behind * cell, mud.mLive ? mud.mLiveY : mud.mY2, mud.mHalf, 12);
                        if (mBlindStop >= 0)
                        {
                            ++mBlindTries;
                            mBlindTalk = spot;
                            mBlindTalkAll = mGroup > 0;
                            bot.Log("leading the blind Mudokon from " + std::to_string(mudX) + " back past the mine car at " + std::to_string(carX) + " to " + std::to_string(nav.Nodes()[mBlindStop].mX) +
                                    ", told from " + std::to_string(nav.Nodes()[spot].mX) + " out of the motion detector's beam");
                            mGo = GoToNode(spot);
                            mBlindPhase = 8;
                            return LeadBlind(bot, mud, portal, lastFailed, step);
                        }
                    }
                }
                if (mBlindTries == 0)
                {
                    const s32 mudY = mud.mLive ? mud.mLiveY : mud.mY2;
                    // (up on a ledge HoldForSlig leaves him be: he waits there)
                    // (AE, saving them: quiet only for a line and its answer, some 30 frames (RecruitTask waits for each line),
                    // looked at every other frame. A Slig shoots a Mudokon that speaks on Abe's screen when it faces it, from anywhere on
                    // its floor, and turns to speech on its screen (Slig::Brain_Walking), but one that walks it doesn't see. The
                    // Mines' path 5: Slig 8000 walks 2587..2737 at near 3 a frame, never 330 quiet, and the 6,000 frames waited
                    // out on the ledge of 2312,620 ran out at any time; #9000's answer to the follow me had it shoot it from 2587.)
                    const bool aeTalk = bot.IsAe() && bot.SavesMudokons();
                    if (std::abs(bot.Abe().mY - mudY) > 45 && (aeTalk ? bot.QuietForWord(mudY, mud.mHalf) < 95 : bot.QuietFrames(mudX, mudY, mud.mHalf) < 330) && (!aeTalk || mCarHeld < 4000) && (mCarHeld += aeTalk ? 2 : 6) < 6000)
                    {
                        step = TaskStep::Do(Prim::Wait(aeTalk ? 2 : 6));
                        return false;
                    }
                    if (aeTalk && std::abs(bot.Abe().mY - mudY) > 45 && bot.QuietForWord(mudY, mud.mHalf) < 95)
                    {
                        step = TaskStep::Failed("no quiet for a word to the blind Mudokon: the Sligs never away for " + std::to_string(mCarHeld) + " frames", FailWhy::eOther, FailFlag::kNoWindow);
                        return false;
                    }
                    if (HoldForSlig(bot, mud, 330, mGo, mCarHeld, step))
                    {
                        return false;
                    }
                }
                // (AE, saving them: a cell further, as it stops some 12 short of where wait is said for, and two cells behind the car is
                // what it must be. The Mines' path 5: for 2187 it stopped at 2212, a cell behind the car of 2237.)
                const s32 behind = (bot.IsAe() && bot.SavesMudokons() ? 3 : 2) + mGroup;
                mBlindStop = nav.NodeAt(carX - mBehindDir * behind * cell, mud.mLive ? mud.mLiveY : mud.mY2, mud.mHalf, 12);
                if (mBlindStop < 0 || ++mBlindTries > 8)
                {
                    step = TaskStep::Failed("nowhere behind the mine car for the blind Mudokon");
                    return false;
                }
                // (from the ledge over it, where he is out of the Sligs' sight: it hears him anywhere on its screen.
                // Hello, follow me and wait all from up there, as it walks back past the car below him.)
                const s32 mudY = mud.mLive ? mud.mLiveY : mud.mY2;
                const bool fromLedge = std::abs(bot.Abe().mY - mudY) > 45 && nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5) == nav.CameraOf(mudX, mudY - 5);
                bot.Log("leading the blind Mudokon from " + std::to_string(mudX) + " back past the mine car at " + std::to_string(carX) + " to " + std::to_string(nav.Nodes()[mBlindStop].mX) + (fromLedge ? ", from the ledge" : ""));
                mRecruit = std::make_unique<RecruitTask>(mMud);
                mRecruit->SetSide(mBlindDir);
                mRecruit->SetRemote(fromLedge);
                mRecruit->SetAll(mGroup > 0);
                mBlindPhase = 1;
                mBlindAhead = fromLedge;
                return LeadBlind(bot, mud, portal, lastFailed, step);
            }
            // (out from under a drill it is led by the way it will go once all is open, only as far as is clear)
            const bool aeSaves = bot.IsAe() && bot.SavesMudokons();
            if (!Domain::BlindWay(nav, world, mudNode, portal, mOffDrill == 0, way))
            {
                // (AE, saving them: a lift on the way that is at another stop, as Abe left it: he brings it there first,
                // riding it. The Mines' path 4: the lift of 1350..1426 ridden up to the levers of the drills at 1380 and
                // left there, the gap at 1500 it bridges in the blind Mudokons' way; the lift of 400..476 left at its
                // middle stop, the blind Mudokon at its bottom one.)
                // (AE, saving them: else the way as it will be, led as far as it is open now; at what shuts it, that is opened
                // with its lever first. The Mines' path 4, secret 6: "Wait before he falls in the next gap. Pull the lever to
                // switch the trapdoors, then make him 'Follow me'", the two trap doors of 171 open by turns.)
                bool led = false;
                if (aeSaves && !mOffDrill && Domain::BlindWay(nav, world, mudNode, portal, false, way, true))
                {
                    std::size_t k = 0;
                    s32 shutBy = 0;
                    s32 shutValue = 0;
                    bool liftAway = false;
                    const Entity* liveDrill = nullptr;
                    for (; k < way.size(); k++)
                    {
                        const NavEdge& e = nav.Edges()[way[k]];
                        const NavNode& a = nav.Nodes()[e.mFrom];
                        const bool drop = e.mKind == EdgeKind::eFall && a.mTrapDoor >= 0 && e.mFeature == a.mTrapDoor;
                        s32 sw = 0;
                        s32 value = 0;
                        if (!drop && nav.Condition(e, &sw, &value) && world.Switch(sw) != value)
                        {
                            shutBy = sw;
                            shutValue = value;
                            break;
                        }
                        const std::vector<s32> one{way[k]};
                        if (Domain::BlindLiftAway(nav, world, one) >= 0)
                        {
                            liftAway = true;
                            break;
                        }
                        const Entity* drill = Domain::DrillAt(nav, world, e.mTo, false);
                        const Entity* high = Domain::DrillAt(nav, world, e.mTo, true);
                        if ((drill && world.SweepLive(*drill)) || (high && world.SweepLive(*high)))
                        {
                            liveDrill = drill && world.SweepLive(*drill) ? drill : high;
                            break;
                        }
                    }
                    // (the Brewery: a drill that runs for good next on its way: a stretch of its own under it to the second cell
                    // clear past it, told from further on, the follow me timed for it as it rises (case 8). Zulag 7: "lead the
                    // blind Mudokon under each drill as it rises. Make sure to say 'Wait' early enough for him to stop
                    // somewhere other than under the drill.")
                    if (k == 0 && liveDrill && world.mBrewery && liveDrill->mSwitch <= 1 && liveDrill->mInputs[0] == 0 && ++mBlindTries <= (mLeadTo >= 0 ? 24 : 12))
                    {
                        const auto underLive = [&nav, &world](s32 n)
                        {
                            const Entity* d1 = Domain::DrillAt(nav, world, n, false);
                            const Entity* d2 = Domain::DrillAt(nav, world, n, true);
                            return (d1 && world.SweepLive(*d1)) || (d2 && world.SweepLive(*d2));
                        };
                        s32 stopNode = -1;
                        s32 clearCount = 0;
                        std::size_t j = 0;
                        for (; j < way.size(); j++)
                        {
                            const NavEdge& e = nav.Edges()[way[j]];
                            // (or off its ledge into a drill's reach first: Zulag 7's #11000, 837,660 down to 862,720 under
                            // Drill#11002, the Brewery only)
                            if (e.mKind != EdgeKind::eWalk && !(j == 0 && e.mKind == EdgeKind::eFall && world.mBrewery))
                            {
                                break;
                            }
                            if (underLive(e.mTo))
                            {
                                if (clearCount > 0)
                                {
                                    break;
                                }
                                continue;
                            }
                            stopNode = e.mTo;
                            if (++clearCount >= 2)
                            {
                                j++;
                                break;
                            }
                        }
                        s32 talk = -1;
                        if (stopNode >= 0 && bot.AbeNode() >= 0)
                        {
                            const s32 stopX = nav.Nodes()[stopNode].mX;
                            const s32 dir = stopX > mudX ? 1 : -1;
                            std::vector<s32> path;
                            for (std::size_t m = j; m < way.size() && talk < 0; m++)
                            {
                                const s32 n = nav.Edges()[way[m]].mTo;
                                const NavNode& node = nav.Nodes()[n];
                                const s32 off = (node.mX - stopX) * dir;
                                if (node.mLine == nav.Nodes()[stopNode].mLine && off >= 2 * cell && (node.mX - mudX) * dir <= 9 * cell && !underLive(n) && !node.mHazard &&
                                    nav.FindPath(bot.AbeNode(), n, bot.EdgeCostFn(), path))
                                {
                                    talk = n;
                                }
                            }
                            // (AE, saving them, the Brewery's Zulag 7: else from any cell of that floor's height on past the stop,
                            // two cells on or one, off its way: #11000 from 887,720 under Drill#11003, its way up the lift of
                            // 950..1025 at once, no cell of it two on past the stop: "no way for the blind Mudokon", and with it
                            // #1000 and #3003 given up, z7/runs/r1_s1. The guide: "At the bottom, again have the blind Mudokon
                            // walk under each drill in turn. Stop on the lift".)
                            for (s32 want = 2; talk < 0 && want >= 1 && nav.Input().mZulag7 && bot.IsAe() && bot.SavesMudokons(); want--)
                            {
                                const NavNode& stopAt = nav.Nodes()[stopNode];
                                s32 best = -1;
                                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                                {
                                    const NavNode& node = nav.Nodes()[n];
                                    const s32 off = (node.mX - stopX) * dir;
                                    if (node.mHalf == stopAt.mHalf && std::abs(node.mY - stopAt.mY) <= 5 && off >= want * cell && off <= 4 * cell && (best < 0 || off < (nav.Nodes()[best].mX - stopX) * dir) &&
                                        !underLive(static_cast<s32>(n)) && !node.mHazard && !node.mLow && nav.FindPath(bot.AbeNode(), static_cast<s32>(n), bot.EdgeCostFn(), path))
                                    {
                                        best = static_cast<s32>(n);
                                    }
                                }
                                talk = best;
                            }
                            if (talk >= 0)
                            {
                                mBlindDir = dir;
                                mBlindStop = stopNode;
                                mBlindTrap = -1;
                                mBlindRide = -1;
                                mBlindTalk = talk;
                                mBlindTalkAll = false;
                                mBlindHello = -1;
                                mBlindHelloing = false;
                                mBlindHelloChecked = true;
                                mBlindDrill = liveDrill->mId;
                                mBlindDrillWaits = 0;
                                mBlindDrillHellos = 0;
                                bot.Log("leading the blind Mudokon from " + std::to_string(mudX) + " under Drill#" + std::to_string(liveDrill->mId) + " to " + std::to_string(stopX) + "," + std::to_string(nav.Nodes()[stopNode].mY) +
                                        ", told from " + std::to_string(nav.Nodes()[talk].mX) + "," + std::to_string(nav.Nodes()[talk].mY) + " as the drill rises");
                                mGo = GoToNode(talk);
                                mBlindPhase = 8;
                                return LeadBlind(bot, mud, portal, lastFailed, step);
                            }
                        }
                    }
                    if (k > 0)
                    {
                        way.resize(k);
                        led = true;
                    }
                    else if (liftAway && mLiftFetches < 3)
                    {
                        // (a lift on the way that is at another stop, as Abe left it: he brings it there first, riding it. The
                        // lift of 1350..1426 ridden up to the levers of the drills at 1380 and left there, the gap at 1500 it
                        // bridges in the blind Mudokons' way; the lift of 400..476 left at its middle stop, the blind Mudokon
                        // at its bottom one.)
                        const s32 bring = Domain::BlindLiftAway(nav, world, way);
                        mLiftFetches++;
                        bot.Log("bringing the lift to " + std::to_string(nav.Nodes()[bring].mX) + "," + std::to_string(nav.Nodes()[bring].mY) + " for the blind Mudokon");
                        mGo = GoToNode(bring);
                        mBlindPhase = 7;
                        return LeadBlind(bot, mud, portal, lastFailed, step);
                    }
                    else if (shutBy > 1 && mFlips < 16)
                    {
                        // (not a switch that would open a trap door under it as well)
                        s32 leverSwitch = 0;
                        const Entity* lever = Domain::SwitchLever(world, shutBy, mud.mHalf, &leverSwitch);
                        const s32 under = nav.Nodes()[mudNode].mTrapDoor;
                        s32 underLever = 0;
                        const bool drops = under >= 0 && (nav.Input().mFeatures[under].mSwitch == shutBy || (Domain::SwitchLever(world, nav.Input().mFeatures[under].mSwitch, mud.mHalf, &underLever) && underLever == leverSwitch));
                        if (lever && !drops)
                        {
                            mFlips++;
                            bot.Log("switch " + std::to_string(shutBy) + " shuts the blind Mudokon's way at " + std::to_string(nav.Nodes()[nav.Edges()[way[0]].mTo].mX) + ": " + std::string(EntityKindName(lever->mKind)) + "#" + std::to_string(lever->mId) + " for it");
                            mBlindFlip = std::make_unique<UseTask>(lever->mId, leverSwitch == shutBy ? shutValue : (world.Switch(leverSwitch) != 0 ? 0 : 1));
                            mBlindWaits = 0;
                            mBlindPhase = 9;
                            return LeadBlind(bot, mud, portal, lastFailed, step);
                        }
                    }
                }
                if (!led)
                {
                    step = TaskStep::Failed("no way for the blind Mudokon to the portal's floor");
                    return false;
                }
            }
            // (AE save_all, the Brewery: to the cell it is gathered at only, Domain's BlindSlogEscorts: there, a cell either way
            // on its floor, or the way cut where it gets there)
            if (mLeadTo >= 0)
            {
                const NavNode& to = nav.Nodes()[mLeadTo];
                const NavNode& at = nav.Nodes()[mudNode];
                if (mudNode == mLeadTo || (at.mLine == to.mLine && std::abs(at.mX - to.mX) <= cell))
                {
                    way.clear();
                }
                for (std::size_t m = 0; m < way.size(); m++)
                {
                    if (nav.Edges()[way[m]].mFrom == mLeadTo)
                    {
                        way.resize(m);
                        break;
                    }
                }
            }
            if (way.empty())
            {
                return true;
            }
            // (gathered from far off, as Zulag 7's #1000: under two drills, down two lifts and along to a third, a dozen stretches)
            if (++mBlindTries > (mLeadTo >= 0 ? 24 : 8))
            {
                step = TaskStep::Failed("the blind Mudokon doesn't get to the portal");
                return false;
            }
            const s32 found = nav.Edges()[way.back()].mTo;
            // The first straight stretch of it
            mBlindDir = 0;
            mBlindTrap = -1;
            mBlindRide = -1;
            mBlindStop = found;
            const Entity* offDrill = mOffDrill ? world.Find(mOffDrill) : nullptr;
            for (s32 idx : way)
            {
                const NavEdge& e = nav.Edges()[idx];
                const NavNode& from = nav.Nodes()[e.mFrom];
                const NavNode& to = nav.Nodes()[e.mTo];
                // (to the first cell clear of the drill: told to wait there)
                if (offDrill && !Domain::UnderDrill(*offDrill, mud, to.mX, to.mY))
                {
                    mBlindStop = e.mTo;
                    break;
                }
                if (e.mKind == EdgeKind::eFall && from.mTrapDoor >= 0 && e.mFeature == from.mTrapDoor)
                {
                    mBlindStop = e.mFrom;
                    mBlindTrap = from.mTrapDoor;
                    break;
                }
                if (e.mKind == EdgeKind::eLift)
                {
                    // It stands on the lift, and comes along when Abe works it
                    mBlindStop = e.mFrom;
                    mBlindRide = e.mTo;
                    break;
                }
                const s32 dir = to.mX > from.mX ? 1 : (to.mX < from.mX ? -1 : 0);
                if (mBlindDir != 0 && dir != 0 && dir != mBlindDir)
                {
                    mBlindStop = e.mFrom;
                    break;
                }
                mBlindDir = mBlindDir ? mBlindDir : dir;
            }
            if (mBlindStop == mudNode && mBlindTrap >= 0)
            {
                mBlindPhase = 4;
                return LeadBlind(bot, mud, portal, lastFailed, step);
            }
            // (AE, saving them: or on another cell of that lift, where it stopped at the wait)
            const bool onLift = aeSaves && mBlindRide >= 0 && nav.Nodes()[mudNode].mLiftStop >= 0 && nav.Nodes()[mudNode].mLiftStop == nav.Nodes()[mBlindStop].mLiftStop && nav.Nodes()[mudNode].mY == nav.Nodes()[mBlindStop].mY;
            if ((mBlindStop == mudNode || onLift) && mBlindRide >= 0)
            {
                // (AE, saving them, the Brewery: any other blind one by the lift on its floor, on the lift too, or it isn't
                // ridden (led with it by the escort, or one at a time after it, z7Llift: "Lead 1 blind Mudokons" rode it again): one left behind on the floor below follows the next "follow me" off the edge and down the
                // shaft. Zulag 7's last lift, 1625..1701,1500: #3003 came 100 behind #1000, heard the wait at 1562, and was
                // left there; told on from 1737,1420, it fell to the Slogs of 1760, a death every way back, z7L34)
                if (aeSaves && nav.Nodes()[mBlindStop].mLiftStop >= 0)
                {
                    const NavFeature& stop = nav.Input().mFeatures[nav.Nodes()[mBlindStop].mLiftStop];
                    const s32 y = nav.Nodes()[mBlindStop].mY;
                    const Entity* behind = nullptr;
                    for (const Entity& e : world.mEntities)
                    {
                        // (one listening to him, as led with it (brain 4): not one left at its work to be fetched after, as
                        // Zulag 7's #3003 at 912,380 while #1000 rides the lift of 950..1025, z7lift2)
                        if (e.mKind == EntityKind::eMudokon && e.mBlind && !e.mGone && e.mLive && e.mId != mud.mId && e.mHalf == mud.mHalf && e.mState / 100 == 4 && std::abs(e.mLiveY - y) <= 10 &&
                            std::abs(e.mLiveX - (stop.mX1 + stop.mX2) / 2) <= 250 && (e.mLiveX < stop.mX1 || e.mLiveX > stop.mX2))
                        {
                            behind = &e;
                        }
                    }
                    if (behind && mBlindLiftWaits < 12)
                    {
                        mBlindLiftWaits++;
                        // (Zulag 7: these waits aren't tries, the 8 of them were used up by the 12 waits)
                        if (ZulagSevenGroupRide(bot))
                        {
                            mBlindTries--;
                        }
                        step = TaskStep::Do(Prim::Wait(10));
                        return false;
                    }
                    if (behind)
                    {
                        step = TaskStep::Failed("blind Mudokon#" + std::to_string(behind->mId) + " is at " + std::to_string(behind->mLiveX) + ", not on the lift at " + std::to_string(stop.mX1) + ".." +
                                                std::to_string(stop.mX2) + " with the other: not ridden without it");
                        return false;
                    }
                }
                mBlindLiftWaits = 0;
                bot.Log("taking the blind Mudokon along on the lift");
                mBlindPhase = 6;
                mGo = GoToNode(mBlindRide);
                return LeadBlind(bot, mud, portal, lastFailed, step);
            }
            // (AE, saving them: no cell of its floor a cell or two ahead of it for him to talk from, that floor ending there:
            // from further on along its way, on its screen, where it hears him (RecruitTask::SetRemote). The Mines' path 4:
            // the two blind Mudokons of the ledge of 312..787,1400 are told to follow from the floor at 1500 below, and
            // walk off its end down to him ("have the 2 blind Mudokons 'Follow me' right until they drop down to your
            // level"); the one of 517,2020 from the lift beside it.)
            mBlindTalk = -1;
            mBlindTalkAll = false;
            if (aeSaves && mBlindDir != 0 && bot.AbeNode() >= 0)
            {
                const s32 line = nav.Nodes()[mudNode].mLine;
                const s32 dir = mBlindDir;
                std::vector<s32> path;
                // (as RecruitTask looks for one: on its screen too, GoNearMud)
                const s32 mudY = mud.mLive ? mud.mLiveY : mud.mY2;
                const s32 ownCam = nav.CameraOf(mudX, mudY - 5);
                const bool spot = nav.FindPath(bot.AbeNode(), [&nav, line, mudX, dir, cell, ownCam](s32 n)
                                               {
                                                   const NavNode& node = nav.Nodes()[n];
                                                   const s32 off = (node.mX - mudX) * dir;
                                                   return node.mLine == line && off * 2 >= 3 * cell && off * 2 <= 5 * cell && nav.CameraOf(node.mX, node.mY - 5) == ownCam;
                                               }, bot.EdgeCostFn(), path);
                // (within a cell of the edge of its screen it hears him from the next one too, measured: the one of 737,1400
                // led out from under the drill, told from 787,1500)
                const s32 cam = nav.CameraOf(mudX + dir * cell, mudY - 5);
                for (s32 want = 3; !spot && want >= 2 && mBlindTalk < 0; want--)
                {
                    for (const s32 idx : way)
                    {
                        const s32 n = nav.Edges()[idx].mTo;
                        const NavNode& node = nav.Nodes()[n];
                        const s32 off = (node.mX - mudX) * dir;
                        const s32 nodeCam = nav.CameraOf(node.mX, node.mY - 5);
                        if (off >= want * cell && off <= 6 * cell && !node.mHazard && (nodeCam == cam || nodeCam == ownCam) && nav.FindPath(bot.AbeNode(), n, bot.EdgeCostFn(), path))
                        {
                            mBlindTalk = n;
                            break;
                        }
                    }
                }
                // (or, with none of its way to be got to, from any floor of its screen on that side of it: secret 6, the
                // three on the ledge at 580 told from the floor at 720 under it, where the levers are)
                if (!spot && mBlindTalk < 0)
                {
                    std::vector<char> got(nav.Nodes().size(), 0);
                    nav.FindPath(bot.AbeNode(), [&got](s32 n)
                                 {
                                     got[n] = 1;
                                     return false;
                                 }, bot.EdgeCostFn(), path);
                    s32 best = 0;
                    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                    {
                        const NavNode& node = nav.Nodes()[n];
                        const s32 off = (node.mX - mudX) * dir;
                        const s32 miss = std::abs(off - 3 * cell);
                        if (got[n] && off >= 2 * cell && off <= 8 * cell && !node.mHazard && !node.mLow && node.mTrapDoor < 0 && node.mHalf == mud.mHalf && (nav.CameraOf(node.mX, node.mY - 5) == cam || nav.CameraOf(node.mX, node.mY - 5) == ownCam) && (mBlindTalk < 0 || miss < best))
                        {
                            mBlindTalk = static_cast<s32>(n);
                            best = miss;
                        }
                    }
                }
            }
            // (AE, with Mudokons to save: by the edge of its screen the way it is to go, it is first led back off it, three
            // cells the other way: he has to stand that side of it, on its screen, as it doesn't hear him from the next. The
            // Mines' path 5: #9000 left behind the car at 2237 and #10005 at 2587, the screens parting at 2250 and 2625,
            // their portal at 3312 to the right.)
            const s32 mudY = mud.mLive ? mud.mLiveY : mud.mY2;
            if (bot.IsAe() && bot.SavesMudokons() && mBlindDir != 0 && mBlindTrap < 0 && mBlindRide < 0 && nav.CameraOf(mudX + mBlindDir * 2 * cell, mudY - 5) != nav.CameraOf(mudX, mudY - 5))
            {
                const s32 back = nav.NodeAt(mudX - mBlindDir * 3 * cell, nav.Nodes()[mudNode].mY, mud.mHalf, 12);
                if (back >= 0 && nav.Nodes()[back].mLine == nav.Nodes()[mudNode].mLine && !nav.Nodes()[back].mHazard)
                {
                    mBlindDir = -mBlindDir;
                    mBlindStop = back;
                    mBlindTalk = -1; // picked for the other way
                    bot.Log("the blind Mudokon is by the edge of its screen: first back from it");
                }
            }
            mBlindHello = -1;
            mBlindHelloing = false;
            mBlindHelloChecked = false;
            mBlindFaceHellos = 0;
            mBlindFaceWaits = 0;
            bot.Log("leading the blind Mudokon from " + std::to_string(mudX) + (mBlindDir < 0 ? " left" : " right") + " to " + std::to_string(nav.Nodes()[mBlindStop].mX) + "," + std::to_string(nav.Nodes()[mBlindStop].mY) + (mBlindTrap >= 0 ? ", a trap door" : "") +
                    (mBlindTalk >= 0 ? ", told from " + std::to_string(nav.Nodes()[mBlindTalk].mX) + "," + std::to_string(nav.Nodes()[mBlindTalk].mY) : ""));
            if (mBlindTalk >= 0)
            {
                mGo = GoToNode(mBlindHello >= 0 ? mBlindHello : mBlindTalk);
                mBlindPhase = 8;
                return LeadBlind(bot, mud, portal, lastFailed, step);
            }
            if (ZulagSevenGroupRide(bot) && BlindGroupBy(world, mud, 4 * cell).size() >= 2)
            {
                mBlindPhase = 10;
                return LeadBlind(bot, mud, portal, lastFailed, step);
            }
            mRecruit = std::make_unique<RecruitTask>(mMud);
            mRecruit->SetSide(mBlindDir);
            mBlindPhase = 1;
            mBlindAhead = false;
            return LeadBlind(bot, mud, portal, lastFailed, step);
        }

        case 10: // (AE, saving them, the Brewery's Zulag 7) a group to ride a lift together: all listening and facing their way first
        {
            // (c46: #1000 and #3003 both at 1537,1500, #3003 facing away; it turned at the follow me and set off 60 frames
            // after #1000, the wait said as #1000 came onto the lift of 1625..1701 left it at 1562, and each follow me after
            // that walked the one on the lift back off it towards him: the two swapped places until they were given up)
            const std::vector<const Entity*> group = BlindGroupBy(world, mud, 4 * cell);
            bool deaf = false;
            bool ready = true;
            for (const Entity* e : group)
            {
                deaf = deaf || e->mState / 100 != 4;
                ready = ready && e->mState / 100 == 4 && !e->mLiveMoving && e->mLiveFacingLeft == (mBlindDir < 0);
            }
            if (deaf && mBlindFaceHellos < 3)
            {
                mBlindFaceHellos++;
                bot.Log("all o' ya, said to the " + std::to_string(group.size()) + " blind Mudokons by the lift before the follow me");
                mRecruit = std::make_unique<RecruitTask>(mMud);
                mRecruit->SetSide(mBlindDir);
                mRecruit->SetAll(true);
                mRecruit->SetHelloOnly(true);
                mBlindFaceHelloing = true;
                mBlindPhase = 1;
                mBlindAhead = false;
                return LeadBlind(bot, mud, portal, lastFailed, step);
            }
            if (!ready && ++mBlindFaceWaits < 150)
            {
                step = TaskStep::Do(Prim::Wait(1));
                return false;
            }
            bot.Log("the " + std::to_string(group.size()) + " blind Mudokons by the lift " + (ready ? "listen, facing their way" : "not all facing their way") + ": follow me (" + std::to_string(mBlindFaceWaits) + " frames waited)");
            mRecruit = std::make_unique<RecruitTask>(mMud);
            mRecruit->SetSide(mBlindDir);
            mBlindPhase = 1;
            mBlindAhead = false;
            return LeadBlind(bot, mud, portal, lastFailed, step);
        }

        case 9: // a switch on its way flipped
        {
            if (mBlindFlip)
            {
                step = mBlindFlip->Next(bot, lastFailed);
                if (step.mKind == TaskStep::Kind::ePrim)
                {
                    return false;
                }
                mBlindFlip.reset();
                if (step.mKind == TaskStep::Kind::eFailed)
                {
                    step = TaskStep::Failed("couldn't open the blind Mudokon's way: " + step.mWhy, step);
                    return false;
                }
            }
            // (what the switch sets through a timer comes a moment after it)
            if (++mBlindWaits < 12)
            {
                step = TaskStep::Do(Prim::Wait(1));
                return false;
            }
            mBlindWaits = 0;
            mBlindPhase = 0;
            return LeadBlind(bot, mud, portal, lastFailed, step);
        }

        case 7: // bringing a lift on its way to its stop
        case 8: // to where it is told to follow from
        {
            if (mGo)
            {
                step = mGo->Next(bot, lastFailed);
                if (step.mKind == TaskStep::Kind::ePrim)
                {
                    return false;
                }
                mGo.reset();
                if (step.mKind == TaskStep::Kind::eFailed)
                {
                    return false;
                }
            }
            if (mBlindPhase == 7)
            {
                mBlindPhase = 0;
                return LeadBlind(bot, mud, portal, lastFailed, step);
            }
            // (AE, saving them: where another Mudokon of its screen would answer a hello said from here, the nearest he faces
            // that isn't listening to him yet (Domain::HelloReaches), the hello is said from a cell where it answers, and the
            // follow me from here after it: every one that listens follows. Seen once he is here, its screen loaded. The
            // Mines' path 4, the three blind ones of the ledge of 3412..3462,580: told from 3512,720, #17003 of 3437 and the
            // one beside it at 3462 both followed, and that one walked on into the gap at 3487 and the drill under it.)
            if (bot.IsAe() && bot.SavesMudokons() && !mBlindHelloChecked && mBlindHello < 0 && mBlindTalk >= 0 && !mBlindTalkAll && mud.mLive && !mud.mFollowing && mud.mState / 100 != 4)
            {
                const Domain::Hearer me{mud.mLiveX, mud.mLiveY, mud.mLiveFacingLeft};
                const s32 mudCam = nav.CameraOf(mudX, mud.mLiveY - 5);
                const auto heard = [&nav, &world, &mud, &me](s32 n)
                {
                    const NavNode& node = nav.Nodes()[n];
                    const s32 cam = nav.CameraOf(node.mX, node.mY - 5);
                    std::vector<Domain::Hearer> others;
                    for (const Entity& e : world.mEntities)
                    {
                        if (e.mKind == EntityKind::eMudokon && e.mId != mud.mId && e.mLive && !e.mGone && e.mHalf == mud.mHalf && e.mState / 100 != 4 && nav.CameraOf(e.mLiveX, e.mLiveY - 5) == cam)
                        {
                            others.push_back(Domain::Hearer{e.mLiveX, e.mLiveY, e.mLiveFacingLeft});
                        }
                    }
                    return Domain::HelloReaches(node.mX, node.mY, Domain::FaceForHello(node.mX, me), me, others);
                };
                if (!heard(mBlindTalk))
                {
                    std::vector<char> got(nav.Nodes().size(), 0);
                    std::vector<s32> path;
                    nav.FindPath(bot.AbeNode(), [&got](s32 n)
                                 {
                                     got[n] = 1;
                                     return false;
                                 }, bot.EdgeCostFn(), path);
                    const NavNode& talk = nav.Nodes()[mBlindTalk];
                    s32 best = 0;
                    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                    {
                        const NavNode& node = nav.Nodes()[n];
                        const s32 miss = std::abs(node.mX - talk.mX) + std::abs(node.mY - talk.mY);
                        if (got[n] && !node.mHazard && !node.mLow && node.mHalf == mud.mHalf && nav.CameraOf(node.mX, node.mY - 5) == mudCam && (mBlindHello < 0 || miss < best) && heard(static_cast<s32>(n)))
                        {
                            mBlindHello = static_cast<s32>(n);
                            best = miss;
                        }
                    }
                    if (mBlindHello >= 0)
                    {
                        mGo = GoToNode(mBlindHello);
                        bot.Log("another Mudokon would answer a hello from " + std::to_string(talk.mX) + "," + std::to_string(talk.mY) + ": said from " + std::to_string(nav.Nodes()[mBlindHello].mX) + "," + std::to_string(nav.Nodes()[mBlindHello].mY));
                    }
                }
            }

            mBlindHelloChecked = true;
            if (mGo)
            {
                return LeadBlind(bot, mud, portal, lastFailed, step);
            }
            // (the Brewery: under a drill that runs for good, the follow me only once the drill stays up over the whole stretch
            // for as long as the walk may take: from the earliest it may set off to the latest it may be through, as it is
            // listening already or not)
            if (mBlindDrill && world.mBrewery && mBlindStop >= 0)
            {
                const SweepAt* sweep = world.SweepOf(mBlindDrill);
                const bool listening = mud.mState / 100 == 4;
                // (listening first, from here, untimed: then the follow me alone is timed. Timed with the hello in it, the
                // stretch had to be clear for 110 frames, longer than the drill of 550 stays up: "no time found", s22/brew/z7b3)
                if (sweep && !listening && mBlindDrillHellos < 6)
                {
                    mBlindDrillHellos++;
                    mRecruit = std::make_unique<RecruitTask>(mMud);
                    mRecruit->SetSide(mBlindDir);
                    mRecruit->SetRemote(true);
                    mRecruit->SetHelloOnly(true);
                    mBlindHelloing = true;
                    mBlindPhase = 1;
                    mBlindAhead = false;
                    return LeadBlind(bot, mud, portal, lastFailed, step);
                }
                if (sweep)
                {
                    const s32 mudY = mud.mLive ? mud.mLiveY : mud.mY2;
                    const s32 stopX = nav.Nodes()[mBlindStop].mX;
                    const s32 dir = stopX > mudX ? 1 : -1;
                    const s32 dist = std::abs(stopX - mudX);
                    // (and down to where it stops, off a ledge on the way: as it falls and lands it is as low as that. Zulag 7's
                    // #11000 off 837,660 to 862,720 under Drill#11002: timed for the ledge's height only, the drill low over the
                    // floor of 720 was taken as clear, and it came down on it at 855,665, p6/runs/r6)
                    const s32 lowY = nav.Input().mZulag7 ? std::max(mudY, nav.Nodes()[mBlindStop].mY) : mudY;
                    // (where it may be t frames after the follow me: off 8 to 30 frames after it, at 2 to 3 a frame)
                    const s32 first = 8;
                    const s32 last = listening ? 30 + dist / 2 + 4 : 70 + dist * 10 / 20 + 12;
                    bool safe = true;
                    // (AE, saving them, the Brewery's Zulag 7, along a floor: timed as it walks, BlindWalkClearOfSweep. #11000
                    // from 887,720 under Drill#11003 to the lift's stop of 962: the drill clear of its head for some 46 frames
                    // a stroke, the whole stretch with 14 to spare from 8 to 54 frames on wanted 47: "no time found", p6/r10.)
                    const bool walked = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && bot.Abe().mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && nav.Input().mPath == 6 && listening && std::abs(lowY - mudY) <= 5;
                    if (walked)
                    {
                        safe = BlindWalkClearOfSweep(*sweep, mudX, mudY, stopX);
                    }
                    for (s32 t = first; t <= last && safe && !walked; t++)
                    {
                        s32 lo = std::min(mudX, stopX) - 14;
                        s32 hi = std::max(mudX, stopX) + 14;
                        if (listening)
                        {
                            const s32 slow = std::min(dist, std::max(0, (t - 30) * 2));
                            const s32 fast = std::min(dist, std::max(0, (t - 8) * 3));
                            lo = std::min(mudX + dir * slow, mudX + dir * fast) - 14;
                            hi = std::max(mudX + dir * slow, mudX + dir * fast) + 14;
                        }
                        s32 x1 = 0;
                        s32 y1 = 0;
                        s32 x2 = 0;
                        s32 y2 = 0;
                        if (sweep->At(t, x1, y1, x2, y2) && x2 >= lo && x1 <= hi && y2 >= mudY - 60 && y1 <= lowY + 5)
                        {
                            safe = false;
                        }
                    }
                    if (!safe && ++mBlindDrillWaits < 3000)
                    {
                        step = TaskStep::Do(Prim::Wait(1));
                        return false;
                    }
                    if (!safe)
                    {
                        mBlindDrill = 0;
                        step = TaskStep::Failed("no time found for the blind Mudokon to walk under Drill#" + std::to_string(sweep->mId));
                        return false;
                    }
                    bot.Log("Drill#" + std::to_string(mBlindDrill) + " stays up over the blind Mudokon's way: follow me (" + std::to_string(mBlindDrillWaits) + " frames waited" + (listening ? ", it listens" : "") + ")");
                }
                mBlindDrill = 0;
            }
            // (AE, saving them, the Brewery's Zulag 7: all o' ya led onto a lift to be ridden together, the follow me only once
            // every blind one by it listens and faces the way they go, so that they set off together. c46: #1000 and #3003
            // both at 1537,1500, #3003 facing away; it turned at the follow me and set off 60 frames behind, the wait said as
            // #1000 came onto the lift of 1625..1701 left it at 1562, and each follow me after that walked the one on the
            // lift back off it towards him, the two swapping places until they were given up)
            if (ZulagSevenGroupRide(bot) && BlindGroupBy(world, mud, 4 * cell).size() >= 2)
            {
                std::vector<const Entity*> group = BlindGroupBy(world, mud, 4 * cell);
                bool deaf = false;
                bool ready = true;
                for (const Entity* e : group)
                {
                    deaf = deaf || e->mState / 100 != 4;
                    ready = ready && e->mState / 100 == 4 && !e->mLiveMoving && e->mLiveFacingLeft == (mBlindDir < 0);
                }
                if (deaf && mBlindFaceHellos < 3)
                {
                    mBlindFaceHellos++;
                    bot.Log("all o' ya, said to the " + std::to_string(group.size()) + " blind Mudokons by the lift before the follow me");
                    mRecruit = std::make_unique<RecruitTask>(mMud);
                    mRecruit->SetSide(mBlindDir);
                    mRecruit->SetRemote(true);
                    mRecruit->SetAll(true);
                    mRecruit->SetHelloOnly(true);
                    mBlindHelloing = true;
                    mBlindPhase = 1;
                    mBlindAhead = false;
                    return LeadBlind(bot, mud, portal, lastFailed, step);
                }
                if (!ready && ++mBlindFaceWaits < 150)
                {
                    step = TaskStep::Do(Prim::Wait(1));
                    return false;
                }
                bot.Log("the " + std::to_string(group.size()) + " blind Mudokons by the lift " + (ready ? "listen, facing their way" : "not all facing their way") + ": follow me (" + std::to_string(mBlindFaceWaits) + " frames waited)");
            }
            mRecruit = std::make_unique<RecruitTask>(mMud);
            mRecruit->SetSide(mBlindDir);
            mRecruit->SetRemote(true);
            mRecruit->SetAll(mBlindTalkAll);
            if (mBlindHello >= 0)
            {
                mRecruit->SetHelloOnly(true);
                mBlindHelloing = true;
            }
            mBlindPhase = 1;
            mBlindAhead = false;
            return LeadBlind(bot, mud, portal, lastFailed, step);
        }

        case 2: // walking: wait is said a cell before where it is to stop
        {
            if (!mud.mLive)
            {
                step = TaskStep::Failed("lost the blind Mudokon");
                return false;
            }
            // It stops when it walks off the screen with its back to Abe: so on ahead of it, if it has far to go
            const NavNode& stop = nav.Nodes()[mBlindStop];
            if (!mBlindAhead)
            {
                mBlindAhead = true;
                if (std::abs(stop.mX - bot.Abe().mX) > 150 && (stop.mX - bot.Abe().mX) * mBlindDir > 0)
                {
                    s32 to = mBlindStop;
                    for (s32 cells = 1; cells <= 3; cells++)
                    {
                        const s32 next = nav.NodeAt(nav.StepX(nav.Nodes()[to].mX, mBlindDir, stop.mHalf), stop.mY, stop.mHalf, 8);
                        if (next < 0 || nav.Nodes()[next].mHazard || nav.Nodes()[next].mTrapDoor >= 0 || nav.Nodes()[next].mLine != stop.mLine)
                        {
                            break;
                        }
                        to = next;
                    }
                    mGo = GoToNode(to);
                }
            }
            if (mGo)
            {
                step = mGo->Next(bot, lastFailed);
                if (step.mKind == TaskStep::Kind::ePrim)
                {
                    return false;
                }
                mGo.reset();
            }
            // (AE, saving them, FeeCo's path 5: one in front of it on the floor where it is to stop, the other of two that follow,
            // is the one led from here on. The ledge pair #2006 #2007, called down to 1912,720 and led on to the portal's floor
            // at 1987,880: the one not talked to set off first, fell onto that floor and walked on off its end at 2005 into the
            // pit to 980, the wait said by the other at 1950, too late; a Mudokon died and #2007 was given up (c48 from ender
            // 14, seed 2, fe/d5))
            // (3.11 left gated: ungated it swaps the led one in Zulag 7, where the blind ones keep within a cell or two of each other)
            if (bot.IsAe() && bot.SavesMudokons() && world.mFeeco && bot.Abe().mLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) && bot.Abe().mPath == 5)
            {
                const Entity* front = BlindAheadOf(world, mud, stop.mY, mBlindDir);
                // (and one ahead of it on its own floor, before that one is off it: from 2112,720 the wait isn't heard on the
                // floor under him. Seed 5 from c58's ender 14 save: #2007 set off first from 1912,720 as #2006 was talked to,
                // fell onto the portal's floor and walked on off it into the pit 12 frames on; the wait, said then, stopped
                // #2006 on his floor, and a Mudokon died 31 times (fe3/d5).)
                front = front ? front : BlindAheadOf(world, mud, mud.mLive ? mud.mLiveY : stop.mY, mBlindDir);
                // (not again once the one behind has been gone back to: the lower pair, both at 1987,720 by the stop, were
                // switched between back and forth)
                if (front && !mBlindBackTo)
                {
                    bot.Log("the blind Mudokon#" + std::to_string(front->mId) + " at " + std::to_string(front->mLiveX) + "," + std::to_string(front->mLiveY) + " is ahead of #" + std::to_string(mud.mId) +
                            " on the floor it stops on: leading that one");
                    mBlindBehind = mud.mId;
                    mMud = front->mId;
                    step = TaskStep::Do(Prim::Wait(1));
                    return false;
                }
            }
            const s32 ahead = (stop.mX - mudX) * mBlindDir;
            // (AE, saving them: to stop on a trap door, wait is said half a cell short of its cell, not a cell and a half: it
            // takes about half a cell to stop, and the Mines' trap door of 3900..3951 was stopped short of)
            const s32 sayAt = bot.IsAe() && bot.SavesMudokons() && mBlindTrap >= 0 ? cell / 2 : cell + cell / 2;
            if (mud.mFollowing && ahead > sayAt && ++mBlindWaits < 900)
            {
                step = TaskStep::Do(Prim::Wait(1));
                return false;
            }
            mBlindPhase = 3;
            mBlindWaits = 0;
            mBlindStill = 0;
            mBlindLastX = mudX;
            if (mud.mFollowing)
            {
                bot.Log("wait, said to the blind Mudokon at " + std::to_string(mudX));
                step = TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
                return false;
            }
            return LeadBlind(bot, mud, portal, lastFailed, step);
        }

        case 3: // until it stands
        case 5: // until it has fallen through and stands
        {
            // (AE, saving them, FeeCo's path 5: the one behind, if it still follows, is told to wait as well, once it is a cell
            // and a half from the stop. The ledge pair, seed 5 from c58's ender 14 save: both followed, #2007 fell onto the
            // portal's floor first and was told to wait, #2006 followed on after him to the shaft by 2112 and fell to its death,
            // 31 times, and the pair was given up.)
            if (mBlindBehind != 0 && mBlindPhase == 3)
            {
                const Entity* behind = world.Find(mBlindBehind);
                mBlindBehind = 0;
                if (behind && behind->mLive && behind->mFollowing && bot.IsAe() && bot.SavesMudokons() && world.mFeeco)
                {
                    bot.Log("the blind Mudokon#" + std::to_string(behind->mId) + " behind still follows: wait is said to it too");
                    mMud = behind->mId;
                    mBlindBackTo = true;
                    mBlindPhase = 2;
                    mBlindAhead = true;
                    mBlindWaits = 0;
                    step = TaskStep::Do(Prim::Wait(1));
                    return false;
                }
            }
            mBlindStill = mudX == mBlindLastX && !mud.mFollowing ? mBlindStill + 1 : 0;
            mBlindLastX = mudX;
            const bool fallen = mudNode >= 0 && nav.Nodes()[mudNode].mTrapDoor != mBlindTrap;
            if ((mBlindStill < 20 || (mBlindPhase == 5 && !fallen)) && ++mBlindWaits < 300)
            {
                step = TaskStep::Do(Prim::Wait(1));
                return false;
            }
            bot.Log("the blind Mudokon stands at " + std::to_string(mudX) + "," + std::to_string(mud.mLiveY));
            // (AE, saving them: on it is anywhere over the trap door, whichever cell it is nearest)
            const bool overTrap = mBlindTrap >= 0 && bot.IsAe() && bot.SavesMudokons() && mudX >= nav.Input().mFeatures[mBlindTrap].mX1 + 4 && mudX <= nav.Input().mFeatures[mBlindTrap].mX2 - 4;
            if (mBlindPhase == 3 && mBlindTrap >= 0 && ((mudNode >= 0 && nav.Nodes()[mudNode].mTrapDoor == mBlindTrap) || overTrap))
            {
                mBlindPhase = 4;
            }
            else
            {
                mBlindPhase = 0;
            }
            return LeadBlind(bot, mud, portal, lastFailed, step);
        }

        case 6: // on the lift with it
        {
            if (mGo)
            {
                step = mGo->Next(bot, lastFailed);
                if (step.mKind == TaskStep::Kind::ePrim)
                {
                    return false;
                }
                mGo.reset();
                if (step.mKind == TaskStep::Kind::eFailed)
                {
                    return false;
                }
            }
            mBlindPhase = 0;
            return LeadBlind(bot, mud, portal, lastFailed, step);
        }

        case 4: // on the trap door: open it
        {
            const NavFeature& trap = nav.Input().mFeatures[mBlindTrap];
            for (const Entity& e : world.mEntities)
            {
                if ((e.mKind == EntityKind::eLever || e.mKind == EntityKind::ePullRing) && e.mSwitch == trap.mSwitch && e.mHalf == mud.mHalf)
                {
                    const s32 node = Domain::UseNode(nav, e, nullptr);
                    if (node >= 0 && nav.Nodes()[node].mTrapDoor < 0)
                    {
                        bot.Log("opening the trap door under the blind Mudokon with #" + std::to_string(e.mId));
                        mUse = std::make_unique<UseTask>(e.mId, trap.mStartClosed ? 1 : 0);
                        return LeadBlind(bot, mud, portal, lastFailed, step);
                    }
                }
            }
            // (AE, saving them: or a lever whose switch a timer passes on to it: secret 6's trap door 17007 of 172, by
            // Lever#17002 of 170)
            s32 leverSwitch = 0;
            const Entity* relay = bot.IsAe() && bot.SavesMudokons() ? Domain::SwitchLever(world, trap.mSwitch, mud.mHalf, &leverSwitch) : nullptr;
            if (relay && leverSwitch != trap.mSwitch)
            {
                const s32 node = Domain::UseNode(nav, *relay, nullptr);
                if (node >= 0 && nav.Nodes()[node].mTrapDoor < 0)
                {
                    bot.Log("opening the trap door under the blind Mudokon with #" + std::to_string(relay->mId) + " (switch " + std::to_string(leverSwitch) + ")");
                    mUse = std::make_unique<UseTask>(relay->mId, world.Switch(leverSwitch) != 0 ? 0 : 1);
                    return LeadBlind(bot, mud, portal, lastFailed, step);
                }
            }
            step = TaskStep::Failed("nothing opens the trap door under the Mudokon");
            return false;
        }

        default:
            step = TaskStep::Failed("lost track of the blind Mudokon");
            return false;
    }
}

} // namespace Bot
