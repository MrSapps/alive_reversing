#include <cmath>
#include "../TaskBase.hpp"
#include "ClearSlig.hpp"
#include "../../Moves/GoTo.hpp"
#include "../Mudokons/Recruit.hpp"
#include "SligLock.hpp"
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

SligLockTask::~SligLockTask() = default;

u32 SligLockTask::Say(s32 lockState, const std::vector<s32>& code, bool standing, bool& hi, s32& said)
{
    static const u32 kButtons[] = {Btn::eSpeak1, Btn::eSpeak2, Btn::eSpeak3, Btn::eSpeak4, Btn::eSpeak5, Btn::eSpeak6, Btn::eSpeak7, Btn::eSpeak8};
    if (lockState == 1)
    {
        // It has said "Hi" and waits for one back (SecurityDoor.cpp: 150 frames)
        said = 0;
        if (!hi && standing)
        {
            hi = true;
            return Btn::eSpeak1;
        }
        return 0;
    }
    hi = false;
    if (lockState != 3)
    {
        // (idle, saying its code, open or saying no: nothing to say, and the next time round starts anew)
        said = 0;
        return 0;
    }
    // It has said its code and waits for it: one part after the other, each as soon as the Slig can speak again
    if (standing && said < static_cast<s32>(code.size()) && code[said] >= 1 && code[said] <= 8)
    {
        return kButtons[code[said++] - 1];
    }
    return 0;
}

bool SligLockTask::DropClear(const NavGraph& nav, const World& world, s32 x, s32 y, bool half, bool left, bool next, bool shortBeat)
{
    const s32 cam = nav.CameraOf(x, y - 5);
    // (AE, saving them: nor with a flying Slig over where it lands, or coming within some 40 frames of its flight: its
    // grenades kill it there. FeeCo Depot's path 3: down to 1612,1238 with the two of 1660..1700,1110..1165 over it;
    // it shot them and the near Slig and died of their grenades, s22/dfc e_66.)
    // (Their track there is 1642..1811, never 250 off: one near it, or flying its way, waits; one flying off beyond 120 lets
    // it go. The caller gives up on them after a while.)
    if (next)
    {
        for (const FlierAt& f : world.mFliers)
        {
            const bool toward = f.mVelX != 0 && (f.mVelX < 0) == (f.mX > x);
            if (f.mHalf == half && f.mY <= y && f.mY >= y - 250 && (std::abs(f.mX - x) <= 120 || (toward && std::abs(f.mX - x) <= 250)))
            {
                return false;
            }
        }
    }
    for (const SligAt& s : world.mSligs)
    {
        // (a Slig sees what is on its screen: one on the next screen is shot as it comes onto this one)
        if (s.mPossessed || s.mAsleep || s.mHalf != half || std::abs(s.mY - y) > 45 || nav.CameraOf(s.mX, s.mY - 5) != cam)
        {
            continue;
        }
        // Each has to be ahead of where it lands (it lands facing the way it walked off), a couple of cells off
        // at least, and walking away: one that stands is at the end of its beat and about to turn
        const bool ahead = left ? s.mX < x - 60 : s.mX > x + 60;
        // (or behind it, walking off with its back to it: turned round, it is shot before it has turned. A Slig
        // that sees it waits 30 frames before it shoots (Slig::RespondToEnemyOrPatrol). Zulag 14: the Slig at
        // 1587..1637,980 under the ledge it walks off at 1612,880 is never two cells off.)
        // (and still walking away as it comes down: one at the end of its beat turns as it lands, which it hears,
        // and shoots first. FeeCo Depot's path 3: down off 1562,1160 with the Slig below at 1579 walking to its end
        // at 1550; 30 frames at a Slig's walk of 2.77 a frame from the drop to standing below.)
        const s32 toEnd = s.mBeatMax > s.mBeatMin ? (s.mFacingLeft ? s.mX - s.mBeatMin : s.mBeatMax - s.mX) : 1000;
        bool behind = (left ? s.mX >= x : s.mX <= x) && s.mFacingLeft == (s.mX < x) && s.mMotion == kSligWalking && toEnd * 100 / 277 >= 30;
        // (AE, saving them, the Brewery: one at the near end of a beat too short for that, just turned away from where
        // it lands: it walks off, stands at the far end and turns back some 55 frames later, and waits 30 more before
        // it shoots; it is shot first. Zulag 14: the Slig of 1587..1637,980 behind where it lands off 1662,880 at
        // 1687, never 83 off its end; dropped at the 2400-frame give-up, as it faced it, it was shot (fx/smgho).)
        if (shortBeat && !behind && (left ? s.mX >= x : s.mX <= x) && s.mFacingLeft == (s.mX < x) && (s.mMotion == kSligWalking || s.mMotion == 0) &&
            std::abs(s.mX - x) <= 60)
        {
            behind = true;
        }
        if (!behind && (!ahead || s.mFacingLeft != left || s.mMotion != kSligWalking))
        {
            return false;
        }
    }
    return true;
}

bool SligLockTask::BeamAhead(const NavGraph& nav, s32 x, s32 y, bool half, bool left)
{
    // (the stop's cells, and the 45 its speaking stance or turn reaches ahead of it with the beam's 4: Domain::AtSligLock)
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        const s32 ahead = left ? x - f.mX1 : f.mX1 - x;
        if (f.mKind == FeatureKind::eBarrier && f.mBeam && f.mHalf == half && ahead >= 0 && ahead <= 3 * NavGraph::GridStep(half) + 45 && y >= f.mY1 && y <= f.mY2 + 5)
        {
            return true;
        }
    }
    return false;
}

TaskStep SligLockTask::StepTo(const SligAt& me, s32 x)
{
    // Walking, it comes to a stop a cell or two after the key is let go: the last bit is single steps, each a
    // tap from standing
    const s32 grid = NavGraph::GridStep(me.mHalf);
    const bool left = x < me.mX;
    if (std::abs(x - me.mX) > 3 * grid)
    {
        return TaskStep::Do(Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
    }
    if (me.mMotion != 0 || mTapped)
    {
        mTapped = false;
        return TaskStep::Do(Prim::Wait(1));
    }
    mTapped = true;
    return TaskStep::Do(Prim::Wait(1, left ? Btn::eLeft : Btn::eRight));
}

// (AE, saving them, the Barracks: a Slig called by a lever with a Mudokon beside it is called by the Mudokon, told to
// work it from the floor below, where the Slig that comes onto the lever's floor can't get at him, and he chants from
// there. Block 3, Suite D, path 15: pulled by him at 462,619, the Slig dropped in at 612 shot him, or the Mudokon by
// him, 494 times over (sbk52, STUCK). The walkthrough: "say Sorry to the angry Mudokon up top. Leave him in place, then
// go down to the lower level and have him Work the lever. Chant to possess the Slig". Told to wait, or sorried, it
// stands listening (Mudokon.cpp, Brain_4_ListeningToAbe's Idle_7), where a work is heard from anywhere on its screen
// and it pulls a lever a cell to either side (bk/runs/e2: the Slig taken over from 662,720).)
bool SligLockTask::MudCall(Bot& bot, const Entity& lever, const Entity& slig, const std::string& lastFailed, TaskStep& step)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (mWork < 0 || !bot.IsAe() || !bot.SavesMudokons() || !world.mBarracks || lever.mKind != EntityKind::eLever)
    {
        return false;
    }
    const s32 cell = NavGraph::GridStep(lever.mHalf);
    const s32 leverAt = nav.NodeAt(lever.CentreX(), lever.mY2, lever.mHalf, 30);
    if (mWork == 0)
    {
        mWork = -1;
        if (leverAt < 0)
        {
            return false;
        }
        const s32 cam = nav.CameraOf(lever.CentreX(), lever.mY2 - 5);
        for (const Entity& e : world.mEntities)
        {
            const s32 mx = e.mLive ? e.mLiveX : e.CentreX();
            const s32 my = e.mLive ? e.mLiveY : e.mY2;
            if (e.mKind == EntityKind::eMudokon && !e.mGone && !e.mBlind && e.mHalf == lever.mHalf && std::abs(my - lever.mY2) <= 30 &&
                ((mx + cell >= lever.mX1 && mx + cell <= lever.mX2) || (mx - cell >= lever.mX1 && mx - cell <= lever.mX2)))
            {
                mWorker = e.mId;
            }
        }
        // (down off the lever's floor by a drop or a hoist, on its screen: the cell furthest from where the Slig comes)
        s32 best = -1;
        for (const NavEdge& e : nav.Edges())
        {
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            const s32 drop = to.mY - from.mY;
            if ((e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistDown) && from.mLine == nav.Nodes()[leverAt].mLine && drop >= 50 && drop <= 150 && !to.mHazard &&
                nav.CameraOf(to.mX, to.mY - 5) == cam && !nav.Condition(e, nullptr, nullptr) &&
                (best < 0 || std::abs(to.mX - slig.CentreX()) > std::abs(nav.Nodes()[best].mX - slig.CentreX())))
            {
                best = e.mTo;
            }
        }
        if (mWorker == 0 || best < 0)
        {
            return false;
        }
        mWorkBelow = best;
        mWork = 1;
        bot.Log("Lever#" + std::to_string(lever.mId) + " to be worked by Mudokon#" + std::to_string(mWorker) + ", told from " + std::to_string(nav.Nodes()[best].mX) + "," +
                std::to_string(nav.Nodes()[best].mY) + " below, where the chant for the Slig is");
    }
    const Entity* mud = world.Find(mWorker);
    if (!mud || mud->mGone)
    {
        mWork = -1;
        return false;
    }
    const s32 mx = mud->mLive ? mud->mLiveX : mud->CentreX();
    const auto giveUp = [&](const std::string& why)
    {
        bot.Log("Lever#" + std::to_string(lever.mId) + " by Mudokon#" + std::to_string(mWorker) + ": " + why + ": pulled by him");
        mWork = -1;
        mWorkGo.reset();
        mWorkSorry.reset();
        return false;
    };
    if (mWork == 1)
    {
        // Up to it on its floor, sorry if it is angry, and told to wait where it is
        if (++mWorkFrames > 2400)
        {
            return giveUp("not got to wait at it");
        }
        if (mWorkSorry)
        {
            step = mWorkSorry->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::ePrim)
            {
                return true;
            }
            mWorkSorry.reset();
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return giveUp("the sorry failed (" + step.mWhy + ")");
            }
        }
        const s32 line = nav.Nodes()[leverAt].mLine;
        if (bot.AbeNode() < 0 || nav.Nodes()[bot.AbeNode()].mLine != line || std::abs(abe.mX - mx) > 2 * cell)
        {
            if (!mWorkGo)
            {
                const NavGraph* g = &nav;
                mWorkGo = std::make_unique<GoToTask>("to the Mudokon by the lever", [g, line, mx, cell](s32 n)
                                                     { return g->Nodes()[n].mLine == line && std::abs(g->Nodes()[n].mX - mx) <= 2 * cell; });
            }
            step = mWorkGo->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::ePrim)
            {
                return true;
            }
            mWorkGo.reset();
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return giveUp("no way to it (" + step.mWhy + ")");
            }
        }
        if (Domain::AngryWorker(*mud))
        {
            bot.Log("sorry to Mudokon#" + std::to_string(mWorker) + " at Lever#" + std::to_string(lever.mId) + ", left in place");
            mWorkSorry = std::make_unique<RecruitTask>(mWorker);
            mWorkSorry->SetSorryOnly(true);
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        if (!abe.Settled() || abe.mMove != Move::eIdle)
        {
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        // (listening and not following: it stays there, Idle_7)
        if (mud->mState / 100 == 4 && !mud->mFollowing && mud->mState % 100 == 7)
        {
            mWork = 2;
            mWorkFrames = 0;
            // (AE, saving them: the way to it, left once he was by it, is not the way below: the Barracks' Suite D, Lever#4004,
            // the walk from 437,619 to it taken for done below and the Slig called with him on its floor, 38 deaths, s22f41rb)
            if (bot.IsAe() && bot.SavesMudokons())
            {
                mWorkGo.reset();
            }
            bot.Log("Mudokon#" + std::to_string(mWorker) + " waits at Lever#" + std::to_string(lever.mId) + ": down below to tell it to work");
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        if (abe.mFacingLeft != (mx < abe.mX))
        {
            step = TaskStep::Do(Prim::Face(mx < abe.mX));
            return true;
        }
        if (mWorkSaid++ % 60 == 0)
        {
            bot.Log("wait, said to Mudokon#" + std::to_string(mWorker) + " by Lever#" + std::to_string(lever.mId) + " state " + std::to_string(mud->mState));
            step = TaskStep::Do(Prim::Press(mud->mState / 100 == 4 ? bot.SpeakWait() : bot.SpeakHello(), 6));
            return true;
        }
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    if (mWork == 2)
    {
        // (it stands listening for so long only: Idle_7's 540 frames)
        if (++mWorkFrames > 450 || mud->mFollowing || mud->mState / 100 != 4)
        {
            return giveUp("it stopped waiting");
        }
        if (bot.AbeNode() != mWorkBelow)
        {
            if (!mWorkGo)
            {
                // (by a bird portal whose doves that scares off, all the same, as for the drop off a called Slig's floor
                // above: Suite D's 662,720 by the portal of 675,700)
                bot.LetDovesDownTo(mWorkBelow);
                const s32 below = mWorkBelow;
                mWorkGo = std::make_unique<GoToTask>("below the lever", [below](s32 n)
                                                     { return n == below; });
            }
            step = mWorkGo->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::ePrim)
            {
                return true;
            }
            mWorkGo.reset();
            if (step.mKind == TaskStep::Kind::eFailed)
            {
                return giveUp("no way below (" + step.mWhy + ")");
            }
        }
        if (!abe.Settled() || abe.mMove != Move::eIdle)
        {
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        mWork = 3;
        mWorkSaid = 0;
        mWorkFrames = 0;
    }
    // Told to work it, from below: the chant once the Slig is there
    if (++mWorkFrames > 200 || mWorkSaid > 3)
    {
        return giveUp("it did not work the lever");
    }
    if (mWorkFrames % 60 == 1)
    {
        mWorkSaid++;
        bot.Log("work, said to Mudokon#" + std::to_string(mWorker) + " from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " below Lever#" + std::to_string(lever.mId));
        mPhase = 1;
        mDropped = true;
        step = TaskStep::Do(Prim::Press(bot.SpeakWork(), 6));
        return true;
    }
    step = TaskStep::Do(Prim::Wait(1));
    return true;
}

const Entity* SligLockTask::AoChantTakenByPortal(const NavGraph& nav, const World& world, s32 x, s32 y, s32 abeCam)
{
    const s32 cam = nav.CameraOf(x, y - 5);
    for (const Entity& portal : world.mEntities)
    {
        if (portal.mKind != EntityKind::eBirdPortal || portal.mGone || !portal.mRescuePortal || nav.CameraOf(portal.CentreX(), portal.mY2 - 5) != cam)
        {
            continue;
        }
        // (off its screen the portal isn't made yet: its doves are there till he comes and scares them off)
        bool doves = abeCam != cam;
        for (const RockAt& at : world.mAoPortalsIdle)
        {
            doves = doves || (std::abs(at.mX - portal.mX1) <= 40 && std::abs(at.mY - portal.mY2) <= 60);
        }
        for (const Entity& mud : doves ? world.mEntities : NoneOf<Entity>())
        {
            if (mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mLive && mud.mHalf == portal.mHalf && Domain::AoRunsToPortalAlone(mud.mLiveX, mud.mLiveY, portal.CentreX(), portal.mY2))
            {
                return &portal;
            }
        }
    }
    return nullptr;
}

TaskStep SligLockTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* lock = world.Find(mLock);
    const Entity* slig = world.Find(mSlig);
    const Entity* lever = world.Find(mLever);
    const auto code = world.mLockCodes.find(mLock);
    // (or a lever it pulls: Domain::SligLocks)
    const bool pulls = lock && lock->mKind == EntityKind::eLever;
    if (!lock || !slig || (!lever && mStand < 0) || (code == world.mLockCodes.end() && !pulls))
    {
        return TaskStep::Failed("no such entity");
    }
    bool pullLeft = false;
    const s32 pullAt = pulls ? Domain::UseNode(nav, *lock, &pullLeft) : -1;
    const SligAt* me = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (s.mPossessed)
        {
            me = &s;
        }
    }
    const bool open = world.Switch(lock->mSwitch) != 0;
    if (!me)
    {
        if (mPhase >= 2)
        {
            // It was his and is gone: burst, or shot
            if (!bot.Abe().Settled() && mWaits++ < 200)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            return open ? TaskStep::Done() : TaskStep::Failed("the Slig was lost before the lock opened");
        }
        if (open)
        {
            return TaskStep::Done();
        }
        if (mPull)
        {
            const TaskStep step = mPull->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mPull.reset();
            mPhase = 1;
            return TaskStep::Do(Prim::Wait(2));
        }
        // (AO: a Slig called that comes out after him, from near: off his floor before it is there, down a hoist or a
        // drop, and the chant from below, where it doesn't shoot. Zulag 2's path 2: the lever of 2513,694 sends one down
        // the lift beside it, which shot him on the ledge as it stopped; "run off as a Slig rides the elevator down".)
        // (AE, saving Mudokons too: the Barracks' Block 3, Suite B, path 15 cam 2: the lever of 575..651,99 drops a Slig in
        // at 475..500 onto that floor, which shot him at the lever 12 times; "pull the lever from the right side and
        // immediately lower yourself down the ledge. Possess the Slig")
        if ((!bot.IsAe() || bot.SavesMudokons()) && mPhase == 1 && !mDropped && slig->mInputs[0] == 1 && std::abs(slig->CentreX() - bot.Abe().mX) <= 300)
        {
            // (off already, at a run from the lever (UseTask): only waited for to land)
            if (!mDrop && (!bot.Abe().Settled() || bot.Abe().mMove != Move::eIdle))
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            // (AE, saving them, the Brewery: one that drops in past the end of his floor comes down onto the floor under
            // him, not onto his: he stays up and chants from there. Zulag 4's path 19: the spawner of 938,544 past the lever's
            // floor of 700..900 at 640; he went down onto the Slig's floor at 720 by it and was shot, over and over.)
            if (!mDrop && bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && bot.AbeNode() >= 0)
            {
                const s32 line = nav.Nodes()[bot.AbeNode()].mLine;
                s32 x1 = 1 << 30;
                s32 x2 = -(1 << 30);
                for (const NavNode& n : nav.Nodes())
                {
                    if (n.mLine == line)
                    {
                        x1 = std::min(x1, n.mX);
                        x2 = std::max(x2, n.mX);
                    }
                }
                const s32 margin = NavGraph::GridStep(slig->mHalf) / 2;
                if (slig->CentreX() < x1 - margin || slig->CentreX() > x2 + margin)
                {
                    bot.Log("the called Slig drops in past the end of his floor (" + std::to_string(x1) + ".." + std::to_string(x2) + "): he stays up there");
                    mDropped = true;
                    return TaskStep::Do(Prim::Wait(1));
                }
            }
            if (!mDrop)
            {
                const s32 at = bot.AbeNode();
                s32 down = -1;
                for (s32 k = 0; at >= 0 && k < nav.Nodes()[at].mEdgeCount; k++)
                {
                    const NavEdge& e = nav.Edges()[nav.Nodes()[at].mFirstEdge + k];
                    const s32 drop = nav.Nodes()[e.mTo].mY - nav.Nodes()[at].mY;
                    if ((e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eFall) && drop >= 50 && drop <= 150 && !nav.Condition(e, nullptr, nullptr) &&
                        (down < 0 || e.mKind == EdgeKind::eHoistDown))
                    {
                        down = e.mTo;
                    }
                }
                // (AE: or from a cell or two along his floor, the ledge's end beside the lever: Suite B's hoist at 637,100,
                // the lever's cell 612)
                for (s32 k = 0; bot.IsAe() && down < 0 && at >= 0 && k < static_cast<s32>(nav.Edges().size()); k++)
                {
                    const NavEdge& e = nav.Edges()[k];
                    const NavNode& from = nav.Nodes()[e.mFrom];
                    const s32 drop = nav.Nodes()[e.mTo].mY - from.mY;
                    if (e.mKind == EdgeKind::eHoistDown && from.mLine == nav.Nodes()[at].mLine && std::abs(from.mX - bot.Abe().mX) <= 2 * NavGraph::GridStep(from.mHalf) && drop >= 50 && drop <= 150 &&
                        !nav.Condition(e, nullptr, nullptr))
                    {
                        down = e.mTo;
                    }
                }
                if (down < 0)
                {
                    mDropped = true;
                    return TaskStep::Do(Prim::Wait(1));
                }
                bot.Log("off the floor the called Slig comes onto: down to " + std::to_string(nav.Nodes()[down].mX) + "," + std::to_string(nav.Nodes()[down].mY));
                // (AE: down by a bird portal whose doves that scares off, all the same: they are back once he is off its
                // screen. Suite B's hoist at 637,100 lands by the portal of 637,200; refused, he stayed at the lever and was shot.)
                if (bot.IsAe() && bot.SavesMudokons())
                {
                    bot.LetDovesDownTo(down);
                }
                mDrop = std::make_unique<GoToTask>("off the called Slig's floor", [down](s32 n)
                                                   { return n == down; });
            }
            const TaskStep step = mDrop->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mDrop.reset();
            mDropped = true;
            return TaskStep::Do(Prim::Wait(1));
        }
        // (AO, and down off its floor: the swap. "Jump to the ledge just as the Slig is coming down. Now that you've
        // switched places go ahead and possess him": by the hoist back up, and up it as the Slig comes down onto his floor
        // after him, chanted from there, where it can't get at him. The chant takes 100 frames, and chanted below it came
        // down and shot him first. Zulag 2's path 2, the hoist of 2488 up to the lever's ledge.)
        if (!bot.IsAe() && mPhase == 1 && mDropped && mSwapState < 3 && slig->mInputs[0] == 1 && lever && bot.Abe().Settled())
        {
            const s32 at = bot.AbeNode();
            const s32 stand = Domain::UseNode(nav, *lever, nullptr);
            if (mSwapState == 0)
            {
                mSwapState = 3;
                for (s32 k = 0; at >= 0 && stand >= 0 && k < static_cast<s32>(nav.Edges().size()); k++)
                {
                    const NavEdge& e = nav.Edges()[k];
                    if (e.mKind == EdgeKind::eHoistUp && nav.Nodes()[e.mFrom].mLine == nav.Nodes()[at].mLine && nav.Nodes()[e.mTo].mLine == nav.Nodes()[stand].mLine &&
                        std::abs(nav.Nodes()[e.mFrom].mX - bot.Abe().mX) <= 200)
                    {
                        mSwapEdge = k;
                        mSwapState = 1;
                        bot.Log("the swap: by the hoist at " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + ", up it as the Slig comes down");
                    }
                }
            }
            if (mSwapState == 1)
            {
                const s32 foot = nav.Edges()[mSwapEdge].mFrom;
                if (at != foot)
                {
                    if (!mSwapGo)
                    {
                        mSwapGo = std::make_unique<GoToTask>("to the foot of the hoist for the swap", [foot](s32 n)
                                                             { return n == foot; });
                    }
                    const TaskStep step = mSwapGo->Next(bot, lastFailed);
                    if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
                    {
                        return step;
                    }
                }
                mSwapGo.reset();
                mSwapState = 2;
            }
            if (mSwapState == 2)
            {
                // (it is coming down: off the ledge's floor, lower than it and over his)
                bool down = false;
                for (const SligAt& s : world.mSligs)
                {
                    down = down || (!s.mPossessed && s.mY > nav.Nodes()[stand].mY + 10 && std::abs(s.mX - bot.Abe().mX) <= 250);
                }
                if (!down && mSwapWaits++ < 400)
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                mSwapState = 3;
                const s32 top = nav.Edges()[mSwapEdge].mTo;
                mSwapGo = std::make_unique<GoToTask>("up for the swap", [top](s32 n)
                                                     { return n == top; });
                mSwapGo->SetHurry(true);
            }
        }
        if (mSwapGo && mSwapState == 3)
        {
            const TaskStep step = mSwapGo->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mSwapGo.reset();
            bot.Log("swapped: up, the Slig below");
        }
        // With an orb on the lever's screen: off to where it is taken over from, at a run along its floor so
        // that it comes after him
        if (mPhase == 1 && !mLured && world.Switch(slig->mSwitch, bot.IsAe() && bot.SavesMudokons() && world.mBrewery))
        {
            bool orb = false;
            for (const Entity& e : world.mEntities)
            {
                orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5));
            }
            const s32 perch = orb ? Domain::SligLockPerch(nav, world, *lock, *slig) : -1;
            mLured = true;
            if (perch >= 0)
            {
                bot.Log("an orb on this screen: to " + std::to_string(nav.Nodes()[perch].mX) + "," + std::to_string(nav.Nodes()[perch].mY) + " along the Slig's floor, to take it over from there when it has come after him");
                mPerch = perch;
                // (a ledge on another screen: it only comes after him there if it has seen him go. On its floor at
                // the edge of its screen nearest the ledge first, till it faces him, then off at a run: a Slig that
                // has spotted him and lost him off its screen runs after him (Slig::Brain_7_SpottedEnemy, ToChase).
                // Zulag 14: snuck by, the Slig at 1687..1787 kept to its beat and never came.)
                const s32 start = Domain::SligNode(nav, *slig);
                const s32 cam = nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5);
                if (start >= 0 && nav.CameraOf(nav.Nodes()[perch].mX, nav.Nodes()[perch].mY - 5) != cam)
                {
                    const NavNode& floor = nav.Nodes()[start];
                    for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
                    {
                        const NavNode& at = nav.Nodes()[n];
                        if (at.mLine == floor.mLine && at.mHalf == floor.mHalf && !at.mHazard && nav.CameraOf(at.mX, at.mY - 5) == cam &&
                            (mShow < 0 || std::abs(at.mX - nav.Nodes()[perch].mX) < std::abs(nav.Nodes()[mShow].mX - nav.Nodes()[perch].mX)))
                        {
                            mShow = n;
                        }
                    }
                }
                if (mShow < 0)
                {
                    mLure = std::make_unique<GoToTask>("to where the Slig is taken over from", [perch](s32 n)
                                                       { return n == perch; });
                    mLure->SetHurry(true);
                    mWaits = -900;
                }
                else
                {
                    bot.Log("first to " + std::to_string(nav.Nodes()[mShow].mX) + "," + std::to_string(nav.Nodes()[mShow].mY) + " on its floor, to be seen there");
                    mShowFirst = mShow;
                }
            }
        }
        if (mShow >= 0)
        {
            const AbeState& abe = bot.Abe();
            const s32 cam = nav.CameraOf(abe.mX, abe.mY - 5);
            // (seen: it says "Freeze!". Facing him is not enough: it was at the end of its beat, turning, and he
            // went before it had looked)
            bool seen = false;
            for (const SligAt& s : world.mSligs)
            {
                seen = seen || (!s.mPossessed && !s.mAsleep && s.mHalf == abe.mHalfScale && std::abs(s.mY - abe.mY) <= 45 && nav.CameraOf(s.mX, s.mY - 5) == cam && s.mFacingLeft == (s.mX > abe.mX) && s.mMotion == kSligFreeze);
            }
            // (or down on its floor behind it, with it to turn and see him there: on at once at a run, not to where
            // it sees him first and stood there in its sight till it has. The brewery's Zulag 4: "climb down behind
            // him and run left. He'll chase you"; walked to 762 first, he was shot there as he got to it.)
            const bool down = mShowDown && std::abs(abe.mY - nav.Nodes()[mShow].mY) <= 30 && abe.mHalfScale == nav.Nodes()[mShow].mHalf && abe.Settled();
            if (seen || down || mShowWaits > 900)
            {
                bot.Log(seen ? "the Slig has seen him: off to the ledge" : down ? "down on the Slig's floor: off to the ledge in its sight" : "the Slig never turned to him: off to the ledge");
                // (off its screen at once, at a run: it shoots 30 frames after it has said "Freeze!", and one
                // that has shot doesn't come after him. Zulag 14: the way to the ledge first waited 21 frames, then
                // walked, and he went off its screen as it fired.)
                mFleeCam = cam;
                mFleeRight = nav.Nodes()[mPerch].mX > abe.mX;
                mFleeFrames = 0;
                mFleeJumped = false;
                mShow = -1;
                mShowDown = false;
                mAtShow = false;
                mToShow.reset();
                const s32 perch = mPerch;
                mLure = std::make_unique<GoToTask>("to where the Slig is taken over from", [perch](s32 n)
                                                   { return n == perch; });
                mLure->SetHurry(true);
                mWaits = -900;
            }
            else if (bot.AbeNode() != mShow && !mAtShow)
            {
                // (not down onto its floor by it: as it comes it walks on past, and he goes down behind it. The
                // brewery's Zulag 4, the Slig of the lever at 837,640: "When he passes right, climb down behind him and
                // run left". Down at once, he landed beside it and was shot.)
                // (and the one called has to be out first: it is let out a while after the lever)
                const NavNode& showAt = nav.Nodes()[mShow];
                bool near = false;
                bool any = false;
                for (const SligAt& s : world.mSligs)
                {
                    const bool there = !s.mPossessed && !s.mAsleep && s.mHalf == showAt.mHalf && std::abs(s.mY - showAt.mY) <= 45;
                    any = any || there;
                    // (one that walks away from the way he is to go is behind him by the time he is down, with enough
                    // of its beat still ahead of it, by the stretch it has been seen to walk: under him or not yet, as
                    // he hangs from the ledge he is not on its floor. The brewery's Zulag 4: a beat of 837..937 under
                    // the ledge at 887, down as it passed at 892, and it had turned 50 from him as he landed.)
                    if (there && s.mMotion == kSligWalking)
                    {
                        mShowLo = mShowLo > mShowHi ? s.mX : std::min(mShowLo, s.mX);
                        mShowHi = std::max(mShowHi, s.mX);
                    }
                    const bool perchLeft = nav.Nodes()[mPerch].mX < abe.mX;
                    const s32 ahead = mShowLo > mShowHi ? kShowRoom : perchLeft ? mShowHi - s.mX : s.mX - mShowLo;
                    const bool passed = s.mMotion == kSligWalking && ahead >= kShowRoom && (perchLeft ? !s.mFacingLeft : s.mFacingLeft);
                    near = near || (there && !passed && std::abs(s.mX - abe.mX) < 200);
                }
                // (only while he stands up there: once on his way down, hung from the ledge, he is let go at once,
                // not held there in its sight. The brewery's Zulag 4: held hung under 887,640 for 48 frames as the
                // Slig turned at 937 and shot him.)
                if ((near || (!any && mShowNearWaits < 300)) && abe.mY < showAt.mY - 30 && abe.mMove == Move::eIdle && mShowNearWaits++ < 900)
                {
                    mToShow.reset();
                    mShowDown = false;
                    return TaskStep::Do(Prim::Wait(1));
                }
                // (on his way down onto its floor, and on along it to where it sees him: that is the way off it, not a
                // run from it instead. The brewery's Zulag 4: down behind it as it walked away, he turned back past it
                // as it turned and was shot.)
                // (not when shown again, the Brewery, mShowAgains: he comes onto its floor off its screen, by the well, and
                // is to be seen at the cell first. Down by the well at 637,720 he ran back up it at once, unseen.)
                mShowDown = mShowAgains == 0;
                if (!mToShow)
                {
                    const s32 show = mShow;
                    mToShow = std::make_unique<GoToTask>("to where the Slig sees him", [show](s32 n)
                                                         { return n == show; });
                    // (down when this says so, by the Slig's beat: held up there by the walk's own waits for the Slig
                    // to leave, which it never does, he went down when they ran out, as it turned)
                    mToShow->SetDropTimed();
                }
                const TaskStep step = mToShow->Next(bot, lastFailed);
                if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
                {
                    return step;
                }
                mToShow.reset();
                return TaskStep::Do(Prim::Wait(1));
            }
            else
            {
                mAtShow = true;
                mShowWaits++;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        if (mFleeCam >= 0)
        {
            // (and over a gap ahead on the way at a running jump from the run: the way to the ledge stopped short of
            // it to take a run up, and the Slig, after him, shot him. Zulag 14: the gap at 2000..2100.)
            const s32 at = bot.AbeNode();
            const NavEdge* jump = nullptr;
            for (const NavEdge& e : nav.Edges())
            {
                const s32 ahead = (e.mX - bot.Abe().mX) * (mFleeRight ? 1 : -1);
                if (!mFleeJumped && at >= 0 && e.mKind == EdgeKind::eRunJump && e.mLeft != mFleeRight && nav.Nodes()[e.mFrom].mLine == nav.Nodes()[at].mLine && ahead >= 0 && ahead <= 250 && (!jump || ahead < (jump->mX - bot.Abe().mX) * (mFleeRight ? 1 : -1)))
                {
                    jump = &e;
                }
            }
            if (jump)
            {
                mFleeJumped = true;
                mFleeCam = -1;
                return TaskStep::Do(Prim::RunJump(jump->mX, jump->mLeft));
            }
            if (nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5) == mFleeCam && mFleeFrames++ < 60)
            {
                return TaskStep::Do(Prim::Wait(1, static_cast<u32>(mFleeRight ? Btn::eRight : Btn::eLeft) | Btn::eRun));
            }
            mFleeCam = -1;
        }
        if (mLure)
        {
            const TaskStep step = mLure->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mLure.reset();
            return TaskStep::Do(Prim::Wait(2));
        }
        // (the chant takes one on his screen)
        // (AE, saving them, one a lever calls for a Slig lock: not one that has no way on foot to the lock, walled in where
        // it is. The Barracks' Block 3: at 337,99 for Suite A's Mudokons, the chant for Suite B's lock took Suite A's
        // patrolling Slig, and "the Slig has no way to the lock" for ever; the lever was never pulled. Path 7's, taken on its
        // own screen and walked two screens to its lock, is one with a way. The Barracks' only: a lock is answered from
        // another floor too, out of SligWay's reach. Zulag 4's path 19: Slig#2008 on the floor of 720 answers SligLock#1003
        // from 637,719; taken for walled in, it was never chanted for, "the Slig wouldn't be taken over", STUCK, nec/smg28.)
        const bool lockReach = lever && lock && lock->mKind == EntityKind::eSligLock && bot.IsAe() && bot.SavesMudokons() && world.mBarracks;
        bool about = false;
        for (const SligAt& s : world.mSligs)
        {
            if (s.mPossessed || s.mHalf != slig->mHalf || nav.CameraOf(s.mX, s.mY - 5) != nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5))
            {
                continue;
            }
            const s32 at = lockReach ? nav.NodeAt(s.mX, s.mY, s.mHalf, 20) : -1;
            const bool walledIn = at >= 0 && Domain::SligWay(nav, at, [&nav, lock](s32 n)
                                                             { return Domain::AtSligLock(nav, *lock, n); }, nullptr, &world)
                                                 .empty();
            about = about || !walledIn;
        }
        // (one the map puts there: to the place on its screen it is taken over from, first)
        if (!lever && mPhase == 0)
        {
            if (!mToStand)
            {
                const s32 stand = mStand;
                mToStand = std::make_unique<GoToTask>("to where the Slig is taken over from", [stand](s32 n)
                                                      { return n == stand; });
            }
            const TaskStep step = mToStand->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mToStand.reset();
            mPhase = 1;
            bot.Log("at " + std::to_string(bot.Abe().mX) + "," + std::to_string(bot.Abe().mY) + ": the chant for Slig#" + std::to_string(mSlig));
            return TaskStep::Do(Prim::Wait(2));
        }
        if (!about)
        {
            // (it isn't listed for a moment as it is taken: not given up on at once)
            if (mPhase == 1 && mFrames > 0 && mGone++ < 45)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            if (!lever)
            {
                return TaskStep::Failed("no Slig on this screen to take over");
            }
            // The lever makes a Slig while its switch is off (the spawner puts it back when its Slig dies)
            // (AE, saving them, the Brewery: the switch as the game has it, not as a gate it also opened for good says,
            // World::mGatesGone. Zulag 4's path 19: slam door #2001 of 164 gone once opened, and its Slig dead: taken for
            // on, the lever was never pulled again, "no Slig came" 30 times over.)
            if (!world.Switch(slig->mSwitch, bot.IsAe() && bot.SavesMudokons() && world.mBrewery))
            {
                {
                    TaskStep call;
                    if (MudCall(bot, *lever, *slig, lastFailed, call))
                    {
                        return call;
                    }
                }
                if (++mCalls > 6)
                {
                    return TaskStep::Failed("six Sligs called and none taken over");
                }
                // (AO, saving them: not with a portal on the lever's screen that the chant would open for a Mudokon by it: its
                // doves scared off first, from a cell within their reach)
                if (!bot.IsAe() && bot.SavesMudokons() && !mScattered)
                {
                    if (!mScatter)
                    {
                        const Entity* portal = AoChantTakenByPortal(nav, world, lever->CentreX(), lever->mY2, nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5));
                        if (!portal)
                        {
                            mScattered = true;
                        }
                        else
                        {
                            const NavGraph* g = &nav;
                            const s32 x1 = portal->mX1;
                            const s32 py = portal->mY2;
                            const bool half = portal->mHalf;
                            bot.Log("BirdPortal#" + std::to_string(portal->mId) + " on the lever's screen would take the chant for a Mudokon by it: its doves scared off first");
                            mScatter = std::make_unique<GoToTask>("to scare off the portal's doves", [g, x1, py, half](s32 n)
                                                                  { return Domain::AoDovesScared(g->Nodes()[n].mX, g->Nodes()[n].mY, x1, py, half); });
                        }
                    }
                    if (mScatter)
                    {
                        const TaskStep step = mScatter->Next(bot, lastFailed);
                        if (step.mKind == TaskStep::Kind::ePrim)
                        {
                            return step;
                        }
                        if (step.mKind == TaskStep::Kind::eFailed)
                        {
                            bot.Log("(the doves not scared off: " + step.mWhy + ")");
                        }
                        mScatter.reset();
                        mScattered = true;
                        return TaskStep::Do(Prim::Wait(4));
                    }
                }
                bot.Log("calling a Slig with Lever#" + std::to_string(lever->mId));
                mPull = std::make_unique<UseTask>(lever->mId, 1);
                // (AE, saving them: pulled from the side of a hoist down off its floor within a cell or two, to be down it at
                // once. Suite B, path 15: pulled from 587, the walk on to the hoist at 637 took 20 frames and the Slig dropped
                // in at 487 shot him at 637, 40 times. "Pull the lever from the right side and immediately lower yourself
                // down the ledge.")
                const s32 leverAt = bot.IsAe() && bot.SavesMudokons() ? nav.NodeAt(lever->CentreX(), lever->mY2, lever->mHalf, 30) : -1;
                s32 hoistSide = 0;
                s32 hoistOff = 1 << 30;
                for (s32 k = 0; leverAt >= 0 && k < static_cast<s32>(nav.Edges().size()); k++)
                {
                    const NavEdge& e = nav.Edges()[k];
                    const NavNode& from = nav.Nodes()[e.mFrom];
                    const s32 drop = nav.Nodes()[e.mTo].mY - from.mY;
                    const s32 off = from.mX - lever->CentreX();
                    if (e.mKind == EdgeKind::eHoistDown && from.mLine == nav.Nodes()[leverAt].mLine && std::abs(off) <= 3 * NavGraph::GridStep(from.mHalf) && drop >= 50 && drop <= 150 &&
                        !nav.Condition(e, nullptr, nullptr) && std::abs(off) < hoistOff)
                    {
                        hoistOff = std::abs(off);
                        hoistSide = off < 0 ? -1 : 1;
                    }
                }
                if (hoistSide != 0)
                {
                    bot.Log(std::string("pulled from its ") + (hoistSide < 0 ? "left" : "right") + ", the side of the hoist down off its floor");
                    mPull->FixSide(hoistSide);
                }
                mFrames = 0;
                mGone = 0;
                mWaits = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            mPhase = 1;
            // (AE, saving them, the Brewery: lured from where it never saw him go: back onto its screen at the cell it is shown
            // from, there till it has seen him, and off to where it is taken over from again. Zulag 4's path 19: down behind it
            // at 887,720 as it walked off to 937, he ran to the well unseen and it kept to its beat: "no Slig came".)
            if (mWaits >= 150 && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && mShowFirst >= 0 && mPerch >= 0 && mShowAgains < 3 && world.Switch(slig->mSwitch, true))
            {
                mShowAgains++;
                bot.Log("no Slig came: back onto its screen at " + std::to_string(nav.Nodes()[mShowFirst].mX) + "," + std::to_string(nav.Nodes()[mShowFirst].mY) + " to be seen, " + std::to_string(mShowAgains) + " of 3");
                mShow = mShowFirst;
                mShowDown = false;
                mAtShow = false;
                mToShow.reset();
                mShowWaits = 0;
                mShowNearWaits = 0;
                mWaits = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (++mWaits > 150)
            {
                return TaskStep::Failed("no Slig came");
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        mPhase = 1;
        mGone = 0;
        if (!bot.Abe().Settled() && mFrames == 0)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        // (two frames at a time: the chant held on after the Slig is his is the chant that bursts it)
        mFrames += 2;
        if (mFrames > 900)
        {
            return TaskStep::Failed("the Slig wouldn't be taken over");
        }
        return TaskStep::Do(Prim::Wait(2, Btn::eChant));
    }

    if (mPhase < 2)
    {
        bot.Log("the Slig is his, at " + std::to_string(me->mX) + "," + std::to_string(me->mY));
        mWaits = 0;
    }
    mPhase = 2;
    const std::vector<NavNode>& nodes = nav.Nodes();
    const std::vector<NavEdge>& edges = nav.Edges();
    if (mRide != 0)
    {
        if (std::abs(me->mY - mRideY) > 3 && mRideFrames < 600)
        {
            mRideFrames += 2;
            return TaskStep::Do(Prim::Wait(2, mRide));
        }
        mRide = 0;
    }
    if (mPullWait > 0)
    {
        mPullWait -= 2;
        return TaskStep::Do(Prim::Wait(2));
    }
    // Another Slig on its floor shoots it on sight: that one first, before the way to the lock and before it
    // is burst (the walkthrough of the Barracks' Slig bunks: "talk to the Slig Lock, then shoot the other
    // Sligs"). And the naked ones that crawl along its floor to a locker for a gun: shot before they get there.
    {
        // (nothing shut between them: a slam door stops the shot)
        const auto clear = [&](s32 x)
        {
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mHalf == me->mHalf && f.mX2 >= std::min(x, me->mX) && f.mX1 <= std::max(x, me->mX) && f.mY1 <= me->mY && f.mY2 >= me->mY - 40 &&
                    f.mSwitch > 1 && (world.Switch(f.mSwitch) != 0) != f.mStartClosed)
                {
                    return false;
                }
            }
            return true;
        };
        s32 targetX = 0;
        bool target = false;
        // (from as far as it would shoot from: measured there, one that had just come by its gun at 1087 shot
        // the one he had at 889 five frames after it stood)
        if (mShot < 1500 && ClearSligTask::Target(world, *me, nullptr, targetX, !mSpareSlogs) && std::abs(targetX - me->mX) <= 380 && clear(targetX))
        {
            target = true;
        }
        for (const RockAt& crawler : world.mCrawlers)
        {
            if (!target && mShot < 1500 && crawler.mHalf == me->mHalf && std::abs(crawler.mY - me->mY) <= 20 && std::abs(crawler.mX - me->mX) <= 300 && std::abs(crawler.mX - me->mX) >= 30 && clear(crawler.mX))
            {
                target = true;
                targetX = crawler.mX;
            }
        }
        if (target)
        {
            mShot += 2;
            const bool left = targetX < me->mX;
            // (AE, saving them, the Brewery's Zulag 10: not with a Mudokon to be saved in the way of the shot: "look out" to it,
            // and it ducks under it (Mudokon's Brain_1_Chisle); one that won't is not shot through. The top floor's Slig, gone
            // after with #7001 and #8001 at their work between them: "be sure to yell 'Look out!' if he's around Mudokons
            // when you shoot him".)
            if (bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 10 && me->mFacingLeft == left && !ClearSligTask::LevelShotClear(world, *me, targetX, 0))
            {
                if (mLookOutWait > 0)
                {
                    mLookOutWait -= 2;
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (mLookOuts < 4 && me->mMotion == 0)
                {
                    mLookOuts++;
                    mLookOutWait = 50;
                    bot.Log("the Slig says \"look out\" to the Mudokons in the way of its shot at " + std::to_string(targetX));
                    return TaskStep::Do(Prim::Wait(2, Btn::eSpeak7));
                }
                return TaskStep::Do(Prim::Wait(2));
            }
            mLookOuts = 0;
            return TaskStep::Do(Prim::Wait(2, me->mFacingLeft == left ? static_cast<u32>(Btn::eThrow) : static_cast<u32>(left ? Btn::eLeft : Btn::eRight)));
        }
        // The lock open: before it is burst, after the naked ones of its floor that are further off (they are on
        // their way to the locker, and he has to come along this floor after)
        for (const RockAt& crawler : world.mCrawlers)
        {
            if (open && mShot < 1500 && crawler.mHalf == me->mHalf && std::abs(crawler.mY - me->mY) <= 20 && std::abs(crawler.mX - me->mX) > 300 && std::abs(crawler.mX - me->mX) <= 700 && clear(crawler.mX))
            {
                mShot += 2;
                return TaskStep::Do(Prim::Wait(2, crawler.mX < me->mX ? Btn::eLeft : Btn::eRight));
            }
        }
    }
    const s32 node = nav.NodeAt(me->mX, me->mY, me->mHalf, 20);
    if (node < 0)
    {
        // In the air, or between cells
        return TaskStep::Do(Prim::Wait(2));
    }
    if (node != mLastNode)
    {
        mLastNode = node;
        mStuck = 0;
    }
    else if (++mStuck > 1500)
    {
        return TaskStep::Failed("the Slig got no further than " + std::to_string(me->mX) + "," + std::to_string(me->mY));
    }
    const auto goalOf = [&nav, pulls, pullAt](const Entity& which)
    {
        return [&nav, &which, pulls, pullAt](s32 n)
        {
            return pulls ? n == pullAt : Domain::AtSligLock(nav, which, n);
        };
    };
    // The lock open: the Sligs it is to kill after (mKill), one at a time, the first it can get to, before anything
    // else. Its way goes to that one's floor, and on that floor the Sligs are shot as below.
    const Entity* hunt = nullptr;
    s32 huntLine = -1;
    s32 huntCam = -1;
    for (u32 id : open ? mKill : std::vector<u32>{})
    {
        const Entity* e = world.Find(id);
        if (!e || e->mGone || world.mFleechKilled.count(id) != 0 || (e->mLive && (e->mLiveY - e->mY2) * (e->mHalf ? 2 : 1) > 60) || mKillSkip.count(id) != 0)
        {
            continue;
        }
        const s32 at = e->mLive ? nav.NodeAt(e->mLiveX, e->mLiveY, e->mHalf, 45) : Domain::SligNode(nav, *e);
        if (at < 0)
        {
            continue;
        }
        const s32 line = nav.Nodes()[at].mLine;
        const s32 cam = nav.CameraOf(nav.Nodes()[at].mX, nav.Nodes()[at].mY - 5);
        if (nav.Nodes()[node].mLine != line && Domain::SligWay(nav, node, [&](s32 n)
                                                               { return nav.Nodes()[n].mLine == line; }, nullptr, &world).empty())
        {
            // (not at once: the lift the lock sends for may be on its way. Zulag 14's at 1525 comes up as 40 opens.)
            if ((mNoWayFrames += 2) < 600)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            bot.Log("the Slig has no way to Slig#" + std::to_string(id) + ": left");
            mKillSkip.insert(id);
            mNoWayFrames = 0;
            continue;
        }
        hunt = e;
        huntLine = line;
        huntCam = cam;
        break;
    }
    if (hunt && hunt->mId != mHunted)
    {
        mHunted = hunt->mId;
        mStuck = 0;
        bot.Log("the Slig goes after Slig#" + std::to_string(hunt->mId));
    }
    // (AO: open, and a spawner on its screen that the lock sets going: its Slig waited for and shot as it comes onto
    // this floor, before it is burst. Zulag 2's start: "The electricity is shut down and a Slig drops down. When he
    // falls off the ledge shoot him then kill yourself"; burst at once, that Slig shot Abe at 340,694.)
    if (open && !hunt && !bot.IsAe() && mSpawnWait < 900)
    {
        const s32 cam = nav.CameraOf(me->mX, me->mY - 5);
        bool spawner = false;
        s32 spawnX = 0;
        for (const Entity& e : world.mEntities)
        {
            // (gone or not: one that has let its Slig out is marked gone)
            if (e.mKind == EntityKind::eSlig && e.mSwitch == lock->mSwitch && nav.CameraOf(e.CentreX(), e.mY2 - 5) == cam)
            {
                spawner = true;
                spawnX = e.CentreX();
            }
        }
        if (spawner)
        {
            if (mSpawnWait == 0)
            {
                bot.Log("the Slig waits for the one the lock lets out, to shoot it");
            }
            mSpawnWait += 2;
            mStuck = 0;
            for (const SligAt& s : world.mSligs)
            {
                if (!s.mPossessed && s.mHalf == me->mHalf && std::abs(s.mY - me->mY) <= 45 && nav.CameraOf(s.mX, s.mY - 5) == cam)
                {
                    const bool left = s.mX < me->mX;
                    return TaskStep::Do(Prim::Wait(2, me->mFacingLeft != left ? (left ? Btn::eLeft : Btn::eRight) : Btn::eThrow));
                }
            }
            // (one about and not yet down: waited for, facing where it comes from; gone: on)
            bool about = false;
            for (const SligAt& s : world.mSligs)
            {
                about = about || (!s.mPossessed && nav.CameraOf(s.mX, s.mY - 5) == cam);
            }
            if (about || mSpawnWait < 300)
            {
                const bool left = spawnX < me->mX;
                return TaskStep::Do(me->mFacingLeft != left && me->mMotion == 0 ? Prim::Wait(2, left ? Btn::eLeft : Btn::eRight) : Prim::Wait(2));
            }
            mSpawnWait = 900;
        }
    }
    if (open && !hunt)
    {
        // Another lock it can get to from here with what is open now: left to the step that opens that one
        for (const Entity& other : world.mEntities)
        {
            if (other.mKind == EntityKind::eSligLock && other.mId != mLock && other.mSwitch > 1 && world.Switch(other.mSwitch) == 0 && world.mLockCodes.count(other.mId) != 0 &&
                !Domain::SligWay(nav, node, goalOf(other), nullptr, &world).empty())
            {
                bot.Log("the Slig is kept for SligLock#" + std::to_string(other.mId));
                return TaskStep::Done();
            }
        }
        // (and so is one that a later step of the plan has go on to a lever or a lock: called anew, the next one
        // would find the lift it rode down left there. Zulag 10: levers 72, 74 and 62 one after another.)
        // (AE, saving them, the Brewery's Zulag 10: not one that has gone on to kill after its lever: it is where that took it,
        // the top floor, with no way back to the levers. Burst, and a new one called for the next.)
        const bool killedAfter = !mKill.empty() && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 10;
        if (!killedAfter && bot.PlanLater("with Slig#" + std::to_string(mSlig)) && mBurst == 0)
        {
            bot.Log("the Slig is kept for what the plan has it do next");
            return TaskStep::Done();
        }
        mBurst += 20;
        if (mBurst > 600)
        {
            return TaskStep::Failed("the Slig wouldn't burst");
        }
        return TaskStep::Do(Prim::Wait(20, Btn::eChant));
    }

    // Other Sligs on its floor. A shot takes the nearest thing in its line anywhere on the screen (Bullet.cpp),
    // and these shoot a Slig that is not their own as soon as they face it: so it does not go to them. It
    // stands where it came onto their floor, faces the way they come from and shoots each as it comes onto the
    // screen. (The walkthrough: "shoot the walking Sligs before they shoot you".)
    {
        const s32 cam = nav.CameraOf(me->mX, me->mY - 5);
        const SligAt* target = nullptr;
        for (const SligAt& s : world.mSligs)
        {
            if (s.mPossessed || s.mHalf != me->mHalf || std::abs(s.mY - me->mY) > 45 || nav.CameraOf(s.mX, s.mY - 5) != cam)
            {
                continue;
            }
            // (AO: not one it walks past, under a claw whose alarm a shot sets off: Domain::WalkedPast)
            const Entity* known = s.mId != 0 ? world.Find(s.mId) : nullptr;
            if (known && Domain::WalkedPast(nav, world, *known, s.mX, s.mY))
            {
                continue;
            }
            const s32 other = nav.NodeAt(s.mX, me->mY, me->mHalf, 45);
            if (other >= 0 && nodes[other].mLine == nodes[node].mLine && (!target || std::abs(s.mX - me->mX) < std::abs(target->mX - me->mX)))
            {
                target = &s;
            }
        }
        if (target)
        {
            const bool left = target->mX < me->mX;
            if (me->mFacingLeft != left)
            {
                return TaskStep::Do(Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
            }
            mShots++;
            return TaskStep::Do(Prim::Wait(2, Btn::eThrow));
        }
        const std::vector<u32> onFloor = Domain::SligsMet(nav, world, node, {}, mSlig);
        if (!onFloor.empty() && mHold < kHoldFrames)
        {
            if (mHold == 0)
            {
                bot.Log("the Slig holds " + std::to_string(me->mX) + "," + std::to_string(me->mY) + " until the " + std::to_string(onFloor.size()) + " Sligs of this floor have come to it");
            }
            mHold += 2;
            mStuck = 0;
            // (facing where they are)
            s32 sum = 0;
            for (u32 id : onFloor)
            {
                const Entity* e = world.Find(id);
                sum += e && e->CentreX() < me->mX ? -1 : 1;
            }
            // At the end of the floor away from them, so that they come from one side only (and it is out from
            // under the flying Sligs of Feeco's path 3, whose grenades got it three cells further in: the
            // walkthrough's "wait on the left side on the ground")
            s32 end = node;
            for (bool more = true; more;)
            {
                more = false;
                for (s32 k = 0; k < nodes[end].mEdgeCount; k++)
                {
                    const NavEdge& back = edges[nodes[end].mFirstEdge + k];
                    if (back.mKind == EdgeKind::eWalk && !nodes[back.mTo].mLow && !nodes[back.mTo].mHazard && nodes[back.mTo].mLine == nodes[end].mLine && (nodes[back.mTo].mX < nodes[end].mX) == (sum > 0) && !nav.Condition(back, nullptr, nullptr))
                    {
                        end = back.mTo;
                        more = true;
                        break;
                    }
                }
            }
            if (std::abs(nodes[end].mX - me->mX) > 3)
            {
                return StepTo(*me, nodes[end].mX);
            }
            if (me->mMotion == 0 && me->mFacingLeft != (sum < 0))
            {
                return TaskStep::Do(Prim::Wait(2, sum < 0 ? Btn::eLeft : Btn::eRight));
            }
            return TaskStep::Do(Prim::Wait(2));
        }
    }

    // At the lever: faced, and pulled (Slig::PullLever: the lever a grid ahead of it)
    if (!hunt && pulls && node == pullAt)
    {
        if (me->mMotion != 0)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        if (me->mFacingLeft != pullLeft)
        {
            return TaskStep::Do(Prim::Wait(2, pullLeft ? Btn::eLeft : Btn::eRight));
        }
        if (++mPullTries > 4)
        {
            return TaskStep::Failed("the Slig's pull of Lever#" + std::to_string(mLock) + " did nothing");
        }
        mPullWait = 40;
        bot.Log("the Slig pulls Lever#" + std::to_string(mLock));
        return TaskStep::Do(Prim::Wait(3, Btn::eAction));
    }
    if (!hunt && !pulls && Domain::AtSligLock(nav, *lock, node))
    {
        if (lock->mState == 5 && mLastState != 5 && ++mTries > 4)
        {
            return TaskStep::Failed("the lock said no five times");
        }
        if (lock->mState != mLastState)
        {
            bot.Log("SligLock#" + std::to_string(mLock) + ": " + (lock->mState == 1 ? "it says Hi" : lock->mState == 2 ? "it says its code" : lock->mState == 3 ? "it listens" : lock->mState == 4 ? "it opens" : lock->mState == 5 ? "it says no" : "it is quiet"));
        }
        mLastState = lock->mState;
        if (mLetGo)
        {
            mLetGo = false;
            return TaskStep::Do(Prim::Wait(2));
        }
        const u32 say = Say(lock->mState, code->second, me->mMotion == 0, mHi, mSaid);
        mLetGo = say != 0 && !bot.IsAe();
        // (AO: held through the Slig's speaking stance, which says the word only if its shoulder button is still held
        // at the stance's last frame, AO's Slig::Motion_18_GameSpeak; let go after 2, it said nothing. Zulag 2's lock.)
        return TaskStep::Do(Prim::Wait(say != 0 && !bot.IsAe() ? 12 : 2, say));
    }

    // (after one to kill: onto its floor, on its screen)
    const auto huntGoal = [&nav, huntLine, huntCam](s32 n)
    {
        return nav.Nodes()[n].mLine == huntLine && nav.CameraOf(nav.Nodes()[n].mX, nav.Nodes()[n].mY - 5) == huntCam;
    };
    std::vector<s32> way = hunt ? Domain::SligWay(nav, node, huntGoal, nullptr, &world) : Domain::SligWay(nav, node, goalOf(*lock), nullptr, &world);
    if (hunt && way.empty())
    {
        // (there, and it isn't in sight to be shot: waited for, as long as the hold above)
        if (mHuntWaits++ > 600)
        {
            bot.Log("Slig#" + std::to_string(hunt->mId) + " never came in sight: left");
            mKillSkip.insert(hunt->mId);
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    // (AO: none to what it was taken over for, and a shut lock it can get to: on to that instead, it is his and spent
    // either way. Zulag 2's path 2: come after him down off the lift's ledge, the Slig could not get back up to the lever
    // of 2427,231; "have him go to the left to the voice print machine".)
    for (const Entity& other : way.empty() && !hunt && !bot.IsAe() ? world.mEntities : NoneOf<Entity>())
    {
        if (other.mKind == EntityKind::eSligLock && other.mId != mLock && other.mSwitch > 1 && world.Switch(other.mSwitch) == 0 && world.mLockCodes.count(other.mId) != 0 &&
            !Domain::SligWay(nav, node, [&nav, &other](s32 n)
                                                                                                      { return Domain::AtSligLock(nav, other, n); }, nullptr, &world).empty())
        {
            bot.Log("the Slig can't get to #" + std::to_string(mLock) + ": on to SligLock#" + std::to_string(other.mId) + " instead");
            mLock = other.mId;
            mHi = false;
            mSaid = 0;
            mLastState = 0;
            mStuck = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    if (way.empty())
    {
        return TaskStep::Failed(std::string(pulls ? "the Slig has no way to the lever from " : "the Slig has no way to the lock from ") + std::to_string(me->mX) + "," + std::to_string(me->mY));
    }
    // Sligs on a floor of a screen ahead that it would walk in among: shot from the background over them, where it
    // gets to a cell there. A Slig it is in shoots into the foreground straight down the screen at what is within
    // 25 of it (Bullet.cpp, ePossessedSligZBullet_1; throw with down held, Slig::ShootOrShootZ), and one in the foreground that can't shoot back there is no
    // match for it. Not with a Mudokon in that line. (Zulag 10: "hop down and use the lower teleporter there.
    // Shoot the Sligs in the foreground, watching out for the Mudokon, teleport back and go left." Walked in among
    // the four of them, it was shot.)
    {
        // (the ones of the screen: in the foreground, not his)
        const auto below = [&](s32 cam, s32 floorY, std::vector<s32>* xs)
        {
            bool any = false;
            bool loaded = false;
            for (const SligAt& s : world.mSligs)
            {
                loaded = loaded || nav.CameraOf(s.mX, s.mY - 5) == cam;
                if (!s.mPossessed && !s.mHalf && nav.CameraOf(s.mX, s.mY - 5) == cam && (floorY < 0 || std::abs(s.mY - floorY) <= 45))
                {
                    any = true;
                    if (xs)
                    {
                        xs->push_back(s.mX);
                    }
                }
            }
            // (and on a screen not come to yet, the ones the path has there that are not dead)
            for (const Entity& e : world.mEntities)
            {
                if (!loaded && e.mKind == EntityKind::eSlig && e.mSwitch <= 1 && !e.mGone && !e.mHalf && nav.CameraOf(e.CentreX(), e.mY2 - 5) == cam && (floorY < 0 || std::abs(e.mY2 - floorY) <= 45))
                {
                    any = true;
                    if (xs)
                    {
                        xs->push_back(e.CentreX());
                    }
                }
            }
            return any;
        };
        const auto mudIn = [&](s32 x, s32 cam)
        {
            for (const Entity& m : world.mEntities)
            {
                if (m.mKind == EntityKind::eMudokon && !m.mGone && !m.mHalf && std::abs(m.CentreX() - x) <= 32 && nav.CameraOf(m.CentreX(), m.mY2 - 5) == cam)
                {
                    return true;
                }
            }
            return false;
        };
        // (the switches of what is shut on the way on: a teleporter's lever that is one of them is not pulled for
        // this, it would shut that again. Zulag 10's 72 works the teleporter at 2487 and the walls of 2262..2337.)
        std::set<s32> wayGates;
        for (s32 idx : way)
        {
            s32 sw = 0;
            if (nav.Condition(edges[idx], &sw, nullptr))
            {
                wayGates.insert(sw);
            }
        }
        const auto keepsGates = [&](const std::vector<s32>& route)
        {
            for (s32 idx : route)
            {
                if (edges[idx].mKind == EdgeKind::eTeleport && edges[idx].mFeature >= 0 && wayGates.count(nav.Input().mFeatures[edges[idx].mFeature].mSwitch) != 0)
                {
                    return false;
                }
            }
            return true;
        };
        if (mZCam < 0)
        {
            for (std::size_t i = 0; i < way.size() && mZCam < 0; i++)
            {
                const NavNode& n = nodes[edges[way[i]].mTo];
                const s32 cam = nav.CameraOf(n.mX, n.mY - 5);
                // (from the background already, over them: the screen it is on is one too)
                if (n.mHalf || (cam == nav.CameraOf(me->mX, me->mY - 5) && !me->mHalf) || !below(cam, n.mY, nullptr))
                {
                    continue;
                }
                std::vector<s32> xs;
                below(cam, n.mY, &xs);
                const std::vector<s32> over = Domain::SligWay(nav, node, [&](s32 k)
                                                              {
                                                                  const NavNode& b = nodes[k];
                                                                  if (!b.mHalf || nav.CameraOf(b.mX, b.mY - 5) != cam || mudIn(b.mX, cam))
                                                                  {
                                                                      return false;
                                                                  }
                                                                  for (s32 x : xs)
                                                                  {
                                                                      if (std::abs(b.mX - x) <= 20)
                                                                      {
                                                                          return true;
                                                                      }
                                                                  }
                                                                  return false;
                                                              }, nullptr, &world);
                if ((!over.empty() || (me->mHalf && nav.CameraOf(me->mX, me->mY - 5) == cam)) && over.size() <= i + 40 && keepsGates(over))
                {
                    mZCam = cam;
                    mZFrames = 0;
                    bot.Log("Sligs on the floor ahead at " + std::to_string(n.mX) + "," + std::to_string(n.mY) + ": shot from the background over them first");
                }
                break;
            }
        }
        if (mZCam >= 0)
        {
            std::vector<s32> xs;
            mZFrames += 2;
            if (!below(mZCam, -1, &xs) || mZFrames > 3000)
            {
                bot.Log(mZFrames > 3000 ? "the Sligs below are not all shot: on" : "the Sligs below are shot: on");
                mZCam = -1;
            }
            else if (me->mHalf && nav.CameraOf(me->mX, me->mY - 5) == mZCam)
            {
                // (over the nearest of them that has no Mudokon by it, and down the screen at it)
                s32 best = -1;
                for (s32 x : xs)
                {
                    if (!mudIn(x, mZCam) && (best < 0 || std::abs(x - me->mX) < std::abs(best - me->mX)))
                    {
                        best = x;
                    }
                }
                // (each of them by the Mudokon: waited for, up here out of their reach, until one walks off from it)
                if (best < 0)
                {
                    mStuck = 0;
                    return TaskStep::Do(Prim::Wait(2));
                }
                else if (std::abs(best - me->mX) > 12)
                {
                    mStuck = 0;
                    return StepTo(*me, best);
                }
                else
                {
                    mStuck = 0;
                    return TaskStep::Do(Prim::Wait(2, me->mMotion == 0 || me->mMotion == 42 ? static_cast<u32>(Btn::eThrow | Btn::eDown) : 0u));
                }
            }
            if (mZCam >= 0)
            {
                const s32 cam = mZCam;
                std::vector<s32> over = Domain::SligWay(nav, node, [&](s32 k)
                                                        {
                                                            const NavNode& b = nodes[k];
                                                            return b.mHalf && nav.CameraOf(b.mX, b.mY - 5) == cam;
                                                        }, nullptr, &world);
                if (over.empty() || !keepsGates(over))
                {
                    mZCam = -1;
                }
                else
                {
                    way = over;
                }
            }
        }
    }
    const NavEdge& e = edges[way[0]];
    const NavNode& from = nodes[node];
    const NavNode& to = nodes[e.mTo];
    if (e.mKind == EdgeKind::eLift)
    {
        if (std::abs(me->mX - from.mX) > 3)
        {
            return StepTo(*me, from.mX);
        }
        if (me->mMotion != 0)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        mRide = to.mY > from.mY ? Btn::eDown : Btn::eUp;
        mRideY = to.mY;
        mRideFrames = 0;
        bot.Log("the Slig rides the lift at " + std::to_string(from.mX) + " to " + std::to_string(to.mY));
        return TaskStep::Do(Prim::Wait(2, mRide));
    }
    if (e.mKind == EdgeKind::eTeleport)
    {
        if (std::abs(me->mX - from.mX) > 3)
        {
            return StepTo(*me, from.mX);
        }
        if (me->mMotion != 0)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        if (mPullTries >= 6)
        {
            return TaskStep::Failed("the teleporter at " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " didn't take the Slig");
        }
        // Its lever is a cell in front of the Slig, on one side or the other
        const s32 switchId = e.mFeature >= 0 ? nav.Input().mFeatures[e.mFeature].mSwitch : 0;
        bool faceLeft = me->mFacingLeft;
        for (const Entity& l : world.mEntities)
        {
            if (l.mKind == EntityKind::eLever && l.mSwitch == switchId && l.mHalf == me->mHalf && std::abs(l.mY2 - me->mY) <= 30)
            {
                faceLeft = l.CentreX() < me->mX;
            }
        }
        if (mPullTries % 2 == 1)
        {
            faceLeft = !faceLeft;
        }
        if (me->mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Wait(2, faceLeft ? Btn::eLeft : Btn::eRight));
        }
        mPullTries++;
        mPullWait = 60;
        bot.Log("the Slig pulls the lever of the teleporter at " + std::to_string(from.mX) + "," + std::to_string(from.mY));
        return TaskStep::Do(Prim::Wait(3, Btn::eAction));
    }
    mPullTries = 0;
    if (e.mKind == EdgeKind::eFall)
    {
        // Down onto a floor with Sligs on it: when none of them faces where it lands (the walkthrough: "shoot the
        // walking Sligs before they shoot you (wait until their backs are turned)")
        if (me->mMotion != 0)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (!DropClear(nav, world, to.mX, to.mY, to.mHalf, to.mX < me->mX, bot.IsAe() && bot.SavesMudokons() && mDropWaits < 900, bot.IsAe() && bot.SavesMudokons() && world.mBrewery) && mDropWaits < 2400)
        {
            mStuck = 0;
            if (mDropWaits++ == 0)
            {
                bot.Log("the Slig waits at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + " until no Slig below faces it");
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        if (mDropWaits > 0 && bot.IsAe() && bot.SavesMudokons() && world.mBrewery)
        {
            bot.Log("the Slig drops off " + std::to_string(me->mX) + "," + std::to_string(me->mY) + " after " + std::to_string(mDropWaits) + " waits");
        }
        return TaskStep::Do(Prim::Wait(2, to.mX < me->mX ? Btn::eLeft : Btn::eRight));
    }
    // A walk: on through the cells that follow the same way. Where it has to stand at the end of them (a lift, a
    // teleporter), the last of it is single steps.
    const bool left = to.mX < from.mX;
    s32 stopX = to.mX;
    // (and at the end of the way: the cell a lever is pulled from is the one cell)
    bool mustStop = false;
    std::size_t i = 1;
    for (; i < way.size(); i++)
    {
        const NavEdge& next = edges[way[i]];
        // (and before it walks off a floor's end: it may have to wait there)
        if (next.mKind == EdgeKind::eLift || next.mKind == EdgeKind::eTeleport || next.mKind == EdgeKind::eFall)
        {
            mustStop = true;
            break;
        }
        if ((next.mKind != EdgeKind::eWalk && next.mKind != EdgeKind::eRoll) || (nodes[next.mTo].mX < nodes[next.mFrom].mX) != left)
        {
            break;
        }
        stopX = nodes[next.mTo].mX;
    }
    // (and short of an electric wall it would walk on into, let go at the end: the stop's cell or two. Zulag 3's path 9, the
    // lock of 2375..2476 by the wall of 2478: walked to 2413 it stopped at 2438 and its turn back touched the beam.)
    if (mustStop || (pulls && i == way.size()) || (i == way.size() && BeamAhead(nav, stopX, me->mY, me->mHalf, left)))
    {
        return StepTo(*me, stopX);
    }
    return TaskStep::Do(Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
}

} // namespace Bot
