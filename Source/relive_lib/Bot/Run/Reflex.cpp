#include "../Bot.hpp"
#include "../Actions/ActionTask.hpp"
#include "../Actions/Mudokons/Table.hpp"
#include "../OpenPiece.hpp"
#include "../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../ThrowArc.hpp"
#include "../../BaseMap.hpp"
#include "../../GameType.hpp"
#include "../../logger.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../Actions/Mudokons/BlindEscort.hpp"
#include "../Actions/Sligs/ClearSlig.hpp"
#include "../Actions/Use/DrillOff.hpp"
#include "../Actions/Use/DrillShelter.hpp"
#include "../Actions/Slogs/FeedSlogs.hpp"
#include "../Actions/Fleeches/FleechDrop.hpp"
#include "../Actions/Use/GateShepherd.hpp"
#include "../Moves/GoTo.hpp"
#include "../Actions/Sligs/HangDrillSlig.hpp"
#include "../Actions/Sligs/Hide.hpp"
#include "../Actions/Mudokons/Recruit.hpp"
#include "../Actions/Scrabs/ScrabPen.hpp"
#include "../Actions/Sligs/SligCall.hpp"
#include "../Actions/Sligs/SligLock.hpp"
#include "../Actions/Slogs/SlogGuard.hpp"
#include "../Actions/Slogs/SlogTrap.hpp"
#include "../Actions/Use/TimedDoor.hpp"
#include "../Actions/Mudokons/WorkTogether.hpp"
#include "BotHelpers.hpp"
#include "../../data_conversion/relive_tlvs.hpp"

namespace Bot {

bool Bot::FollowingEndangers() const
{
    if (!mKnow || !mWorld.mMount.mLive)
    {
        return false;
    }
    // (a moving bomb that waits for a switch, at its level: it walks along that, floor to floor, after him; or a Slig asleep
    // there, which its steps wake as it comes near (Slig::Brain_Sleeping, a noise in its wake-up distance). Scrabania's
    // path 8: "dismount after the last gap so you can sneak onto the next screen", the Slig asleep at 1539,319.)
    for (const Entity& e : mWorld.mEntities)
    {
        const bool bomb = e.mKind == EntityKind::eMovingBomb && e.mInputs[0] > 1 && !e.mHalf && mWorld.mMount.mY >= e.mY1 && mWorld.mMount.mY <= e.mY2 + 60;
        const bool sleeper = e.mKind == EntityKind::eSlig && e.mState == 1 && e.mSwitch <= 1 && !e.mHalf && std::abs(e.mY2 - mWorld.mMount.mY) <= 30;
        if (!e.mGone && (bomb || sleeper))
        {
            return true;
        }
    }
    return false;
}

void Bot::ZapFailed(u32 sligId)
{
    if (mKnow)
    {
        mKnow->mZapFailed.insert(sligId);
    }
}

void Bot::SligNeverTurns(u32 sligId)
{
    if (mKnow)
    {
        mKnow->mSligNeverTurns.insert(sligId);
        mWorld.mSligNeverTurns.insert(sligId);
    }
}

bool Bot::SwitchTurns(s32 sw) const
{
    if (sw <= 1)
    {
        return false;
    }
    return SwitchCycles(sw, nullptr) || WorkerTurns(sw);
}

bool Bot::ZoneCyclesHere(s32 sw) const
{
    return false;
}

std::array<bool, 256> Bot::ZonesOver(const NavInput& in, s32 x, s32 y)
{
    std::array<bool, 256> here{};
    for (const NavFeature& z : in.mFeatures)
    {
        if (z.mKind == FeatureKind::eSwitchZone && z.mA == 2 && z.mSwitch > 1 && z.mSwitch < 256 && x >= z.mX1 && x <= z.mX2 && y >= z.mY1 && y <= z.mY2 + 20)
        {
            here[static_cast<std::size_t>(z.mSwitch)] = true;
        }
    }
    return here;
}

bool Bot::WorkerTurns(s32 sw) const
{
    if (sw <= 1)
    {
        return false;
    }
    for (const Entity& lever : mWorld.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mSwitch != sw)
        {
            continue;
        }
        for (const Entity& mud : mWorld.mEntities)
        {
            if (Domain::AngryWorker(mud) && std::abs((mud.mLive ? mud.mLiveX : mud.CentreX()) - lever.CentreX()) < 60 && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - lever.mY2) < 40)
            {
                return true;
            }
        }
    }
    return false;
}

s32 Bot::QuietForWord(s32 y, bool half) const
{
    const NavGraph& nav = mKnow->mNav;
    const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
    s32 x1 = mAbe.mX;
    s32 x2 = mAbe.mX + 1;
    while (x1 > mAbe.mX - 2000 && nav.CameraOf(x1 - 25, mAbe.mY - 5) == cam)
    {
        x1 -= 25;
    }
    while (x2 < mAbe.mX + 2000 && nav.CameraOf(x2 + 25, mAbe.mY - 5) == cam)
    {
        x2 += 25;
    }
    return World::QuietForWord(mWorld.mSligs, mBeats, y, half, x1 - 25, x2 + 25);
}

bool Bot::SligAsleepNow(const World& world, u32 id)
{
    const Entity* e = world.Find(id);
    if (!e || e->mState != 1)
    {
        return false;
    }
    for (const SligAt& s : world.mSligs)
    {
        if (s.mId == id && !s.mAsleep && !s.mPossessed)
        {
            return false;
        }
    }
    return true;
}

bool Bot::ShadowNear(s32 node, s32 maxEdges, std::vector<s32>* way, s32* cost) const
{
    const NavGraph& nav = mKnow->mNav;
    const NavGraph* graph = &nav;
    const auto shadow = [graph](s32 n)
    {
        return graph->Nodes()[n].mHidden;
    };
    std::vector<s32> path;
    s32 total = 0;
    bool near = node >= 0 && nav.FindPath(node, shadow, EdgeCostFn(), path, &total) && static_cast<s32>(path.size()) <= maxEdges;
    for (s32 edge : path)
    {
        const EdgeKind kind = nav.Edges()[edge].mKind;
        near = near && (kind == EdgeKind::eWalk || kind == EdgeKind::eHoistDown || kind == EdgeKind::eHoistUp || kind == EdgeKind::eFall);
    }
    if (near && way)
    {
        *way = path;
    }
    if (near && cost)
    {
        *cost = total;
    }
    return near;
}

std::unique_ptr<Task> Bot::MakeReflex()
{
    // (AO: none while he runs past a Slig at a run held all the way, Domain's RunPasts: the run is the way from it. Stopped
    // by the reflex off its floor as he came onto its screen, the Rupture Farms return's path 4 at 2313, he was shot at
    // 2374 each time.)
    if ((mTaskAction.rfind("Run past Slig#", 0) == 0 || mTaskAction.rfind("Arm TimedMine#", 0) == 0))
    {
        return nullptr;
    }
    if (mTask && mTask->Name().rfind(BeatWayTask::Prefix(), 0) == 0)
    {
        return nullptr;
    }
    if (mAuto && !mAbe.mOnGround && !mAbe.mTransition)
    {
        return MakeSlogFlee();
    }
    if (!mAuto || !mAbe.mOnGround || mAbe.mTransition)
    {
        return nullptr;
    }
    if (SavesMudokons() && mWorld.mShrykull && AbeNode() >= 0 && mKnow && !(mTask && mTask->IsUsingUpAPower(AbeNode())))
    {
        const NavGraph& nav = mKnow->mNav;
        for (const SligAt& slig : mWorld.mSligs)
        {
            if (slig.mPossessed || slig.mAsleep || slig.mHalf != mAbe.mHalfScale || std::abs(slig.mY - mAbe.mY) > 40 || nav.CameraOf(slig.mX, slig.mY - 5) != nav.CameraOf(mAbe.mX, mAbe.mY - 5) ||
                slig.mFacingLeft != (mAbe.mX < slig.mX))
            {
                continue;
            }
            Log("a Slig at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + " faces him on his floor, and he has the Shrykull's power: zapped from here");
            return std::make_unique<ActionTask>(MakeChant(AbeNode(), Power::eShrykull));
        }
    }
    const bool speechShows = mKnow && GoToTask::ZShooterAbout(mKnow->mNav, mWorld, mAbe.mX, mAbe.mY) && GoToTask::SpeechShows(mKnow->mNav, mAbe.mX, mAbe.mY, mAbe.mFacingLeft);
    if (!mAbe.Settled())
    {
        // In mid step only what can't wait: a Slig that has just woken beside him
        const bool stepping = mAbe.mMove == Move::eWalk || mAbe.mMove == Move::eSneak || mAbe.mMove == Move::eRun;
        return stepping ? MakeFlee() : nullptr;
    }
    // Slogs after him, and walls on this floor to fry them with
    if (SlogTrapTask::AnyAwake(mWorld) && mSlogTraps < 6)
    {
        SlogTrapTask::Setup setup;
        if (SlogTrapTask::Find(mKnow->mNav, mWorld, mAbe.mY, mAbe.mHalfScale, setup) && mWorld.Switch(setup.mSwitch) == 0)
        {
            mSlogTraps++;
            Log("Slogs about and electric walls on switch " + std::to_string(setup.mSwitch) + " at " + std::to_string(setup.mX1) + ".." + std::to_string(setup.mX2) + ": luring them into those");
            return std::make_unique<SlogTrapTask>(setup);
        }
    }
    // Slogs gathering behind a gate on his floor, and a Slig that can be brought to it: that shoots them
    if (mSlogGuards < 3)
    {
        SlogGuardTask::Setup setup;
        if (SlogGuardTask::Find(*this, setup))
        {
            mSlogGuards++;
            Log("Slogs behind a gate on this floor, and a Slig at " + std::to_string(setup.mSligX) + "," + std::to_string(setup.mSligY) + " that a teleporter at " + std::to_string(setup.mPlateX) + " brings here: taking it over to shoot them");
            return std::make_unique<SlogGuardTask>(setup);
        }
    }
    // A flying Slig that is coming, or is where he has to go: into an invisible zone, if one is near on this
    // floor, and there until it has gone by and is behind him. (It only sees what is on its screen, in front of
    // it and not in such a zone: FlyingSlig::CanChase.)
    if (mFlierDash)
    {
        bool here = false;
        for (const FlierAt& flier : mWorld.mFliers)
        {
            here = here || mKnow->mNav.CameraOf(flier.mX, flier.mY) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5);
        }
        mFlierDash = here;
    }
    // (AE: not for Mudokons worked from under their floor, which keeps out of their sight itself, by what each one sees
    // from where it is: the Mines' path 7, where the two of camera 12 never leave and the way to the next thing is
    // under their track all along, so this held him in the shadow at 1812,640 for good)
    const WorkTogetherTask* together = dynamic_cast<const WorkTogetherTask*>(mTask.get());
    // (AE, saving them, Zulag 2: not from the flying Sligs a spawner let out, which chase him left to where he takes one over:
    // "pull the lever and run left from the flying Sligs, jumping over the mines". A hide in the shadows by the mines held him
    // at 2712 and 2737, their grenades set the mines off under them, and both were lost, or he was. On at a run instead.)
    const bool zulag2Run = Zulag2Chase();
    if (zulag2Run)
    {
        RunFor(20);
    }
    if (!zulag2Run && !mWorld.mFliers.empty() && !mFlierDash && AbeNode() != mFlierTimedNode && FlierThreat() && mFlierHides < 40)
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 node = AbeNode();
        // (AE, saving them: not where hides have ended three times with it never gone by: the plan is gone on with, and
        // what that comes to is dealt with as deaths are. The Barracks' path 14: in the zone at 1662,1500 with Lever#4002
        // to pull, a hide begun every 4000 frames for 3.2 million frames, never STUCK, nec/smg30.)
        if (node >= 0 && nav.Nodes()[node].mHidden)
        {
            return std::make_unique<HideTask>();
        }
        const NavGraph* graph = &nav;
        const auto shadow = [graph](s32 n)
        {
            return graph->Nodes()[n].mHidden;
        };
        std::vector<s32> way;
        if (ShadowNear(node, 40, &way, nullptr))
        {
            mFlierHides++;
            Log("a flying Slig is about at " + std::to_string(mWorld.mFliers[0].mX) + "," + std::to_string(mWorld.mFliers[0].mY) + " (" + mFlierWhy + "): into the invisible zone " + std::to_string(way.size()) + " cells off until it has gone by");
            return std::make_unique<GoToTask>("into an invisible zone", shadow);
        }
    }
    if (std::unique_ptr<Task> flee = MakeFlee())
    {
        // (AO: a stock-up turned back by a Slig awake on the way counts as one that killed him: after kStockDeaths it is
        // given up. The Rupture Farms return's hub: the way to lever 140's boom machine went past the Slig of 1364, the
        // reflex took him off its floor, and the stock-up sent him back, every 132 frames with no death to end it.)
        if (mStockGoal)
        {
            mStockDeaths[mAbe.mLevel * 1000 + mAbe.mPath]++;
        }
        // (AO: and any step of a plan the reflex has turned him back from kFleeTurns times in this path is given up, so
        // that the plan changes. The hub's "Cross walk 1264,316->615,319" was taken again after each run off the floor of
        // the Slig of 1364, with no death to end it.)
        NoteFleeTurn();
        return flee;
    }
    // Sligs awake on his screen, all of them on another level than his (they can't see him there), and no
    // security orb: one is taken over from where he stands, shoots the rest and bursts. Left alone they shoot
    // out of the screen at him as soon as he is in front of them at full size.
    // (not a Slig he has called for a lock: that one is the task's to take over and keep)
    s32& perchKills = mPerchKills;
    if (perchKills < 6 && !dynamic_cast<const SligLockTask*>(mTask.get()) && !dynamic_cast<const SligCallTask*>(mTask.get()))
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
        // (not with the power to go unseen in hand or on its way: the chant would spend that and take no Slig. Nor
        // unseen: that time is for what the plan has him do unseen.)
        // (AE only: in AO's Rupture Farms the chant took no Slig and he stood in it for 800 frames)
        bool can = false;
        // (AE, saving Mudokons: nor where the plan takes a Slig over to walk it onto a mine, Domain's take-over onto a mine:
        // burst from here, the mine stays, and what is behind it with it. The Mines' path 2, Secret 4, the Slig of 3637,1680.)
        can = can && !(SavesMudokons() && mPlanText.find("and walk it onto Mine#") != std::string::npos);
        // (AE, saving them, in FeeCo: nor at one lured into a drill, on its way to it: FeeCo's lobby, Secret 26, Slig#23005
        // came after him onto the screen of the drill of 1762 and stood under him at 1812; the chant turned it back off the
        // screen, not taken over, and the lure began again, for ever)
        can = can && !(SavesMudokons() && mWorld.mFeeco && mPlanText.find("into the drill") != std::string::npos);
        for (const Entity& e : mWorld.mEntities)
        {
            can = can && !(e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
        }
        s32 below = 0;
        for (const SligAt& slig : mWorld.mSligs)
        {
            if (slig.mPossessed || nav.CameraOf(slig.mX, slig.mY - 5) != cam)
            {
                continue;
            }
            if (slig.mHalf != mAbe.mHalfScale)
            {
                continue;
            }
            // (a chant wakes one that sleeps, and one on his own level sees him)
            can = can && !slig.mAsleep && std::abs(slig.mY - mAbe.mY) > (mAbe.mHalfScale ? 35 : 45);
            // (nor one on a beat that goes on off the screen, that panics: at the chant it runs, off the screen
            // and back, and is never on it long enough to be taken. The Barracks' path 7: three chants under the
            // Slig of 1012 to 1262, 200 frames each, and it ran its beat at 6 a frame for as long after. One
            // that has come after him off its beat is taken: the Mines' path 10, at 2683,599.)
            if (slig.mPanics && slig.mBeatMax > slig.mBeatMin && slig.mX >= slig.mBeatMin && slig.mX <= slig.mBeatMax)
            {
                const s32 cell = NavGraph::GridStep(slig.mHalf);
                can = can && nav.CameraOf(slig.mBeatMin + 2 * cell, slig.mY - 5) == cam && nav.CameraOf(slig.mBeatMax - 2 * cell, slig.mY - 5) == cam;
            }
            below++;
        }
        // (not with a Glukkon about: the chant takes that, and the Sligs are its to order. The Executive Office of
        // Bonewerkz: four hundred frames of chant for a Slig, in Director Phleg all the while.)
        if (can && below > 0 && mWorld.mGlukkons.empty())
        {
            perchKills++;
            Log(std::to_string(below) + " Slig(s) awake on this screen and none on Abe's level: taking one over from here");
            return ClearSligTask::Ambush();
        }
    }
    // Wired Mudokons follow on their own and laugh, which wakes Sligs: a slap sorts them out, where the gas that
    // did it isn't on the screen (it would wire them again) and no sleeping Slig is there to hear it
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind == EntityKind::eLaughingGas && e.mCamera == mAbe.mCamera && mWorld.Switch(e.mSwitch))
        {
            return nullptr;
        }
    }
    for (const SligAt& slig : mWorld.Threats())
    {
        if (slig.mAsleep && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5))
        {
            return nullptr;
        }
    }
    // (nor with a flying Slig about within two screens: the slaps are a second each stood still under it. The
    // Barracks' path 14: bombed at 1487,1500 sorting out the two the slam door at 1589 let through.)
    for (const FlierAt& f : mWorld.mFliers)
    {
        if (f.mHalf == mAbe.mHalfScale && std::abs(f.mX - mAbe.mX) < 750 && std::abs(f.mY - mAbe.mY) < 300)
        {
            return nullptr;
        }
    }
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && e.mMood == MudMood::eWired && e.mHalf == mAbe.mHalfScale && std::abs(e.mLiveY - mAbe.mY) < 20 && mReflexTries[e.mId] < 3)
        {
            // (the slap lands on the first of those stood together in the cell ahead (Abe::Motion_62_Punch), the same one every time:
            // RecruitTask steps on and lets them settle apart first, wherever it is: Zulag 13's five, Mines 1's two followers)
            // (AE, saving them: nor one he has no way to. The Barracks' path 14: #3006 on its ledge at 512,1380 behind the
            // trap door of 212, he at 487,1380: "no route" nine times in a frame, and the flying Slig's burst at orb #5001 was
            // never done; the four of portal #5002 were lost. nec/f_m3)
            if (SavesMudokons() && !WiredInReach(mKnow->mNav, AbeNode(), e.mLiveX, e.mLiveY, e.mHalf, EdgeCostFn()))
            {
                continue;
            }
            mReflexTries[e.mId]++;
            Log("a wired Mudokon is tagging along: Mudokon#" + std::to_string(e.mId));
            return std::make_unique<RecruitTask>(e.mId, true);
        }
    }
    return nullptr;
}

bool Bot::WiredInReach(const NavGraph& nav, s32 from, s32 mudX, s32 mudY, bool half, const NavGraph::EdgeCost& cost)
{
    if (from < 0)
    {
        return false;
    }
    // (its own cell: RecruitTask's goal cell is the Mudokon's, and the cell beside it with no edge to it is no way there)
    const s32 at = nav.NodeAt(mudX, mudY, half, 10);
    std::vector<s32> way;
    return at >= 0 && (at == from || nav.FindPath(from, at, cost, way));
}

} // namespace Bot
