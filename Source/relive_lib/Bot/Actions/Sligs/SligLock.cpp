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

} // namespace Bot
