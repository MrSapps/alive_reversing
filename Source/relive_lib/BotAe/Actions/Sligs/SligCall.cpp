#include <cmath>
#include "../TaskBase.hpp"
#include "ClearSlig.hpp"
#include "SligCall.hpp"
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

SligCallTask::~SligCallTask() = default;

bool SligCallTask::SligStaysOver(s32 sligY, s32 floorY, bool half, s32 waited, s32 rehangs)
{
    return std::abs(sligY - floorY) * (half ? 2 : 1) <= 10 && waited >= 300 && rehangs < 3;
}

bool SligCallTask::SligShotClearOfMudokons(const World& world, const SligAt& me, s32 targetX, s32 toEdge)
{
    // The bullet takes the nearest thing in a band 10 high at the gun, the whole screen that way (Bullet::ShootObject):
    // any Mudokon on that side with its top up in the band is hit first, or after the target is gone. Not one off the
    // screen (toEdge: from the Slig to its edge that way): #5001 down the floor on the next one held the shots in z18/runs/m3.
    const s32 scale = me.mHalf ? 2 : 1;
    const s32 bandBottom = me.mY - (kSligGunUp - 5) / scale;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && e.mLive && !e.mGone && e.mHalf == me.mHalf && std::abs(e.mLiveY - me.mY) * scale <= 45 && (e.mLiveX - me.mX) * (targetX - me.mX) > 0 &&
            std::abs(e.mLiveX - me.mX) <= toEdge && e.mLiveTop <= bandBottom + 2)
        {
            return false;
        }
    }
    return true;
}

TaskStep SligCallTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* lever = world.Find(mLever);
    if (!lever)
    {
        return TaskStep::Failed("no such entity");
    }
    if (mNode < 0)
    {
        mNode = Domain::SligCallLedge(nav, world, *lever, nullptr);
        if (mNode < 0)
        {
            return world.Switch(lever->mSwitch) != 0 ? TaskStep::Done() : TaskStep::Failed("no hoist up to the floor the Slig comes down on");
        }
    }
    if (++mFrames > (mKill.empty() ? 4000 : 8000))
    {
        return TaskStep::Failed("the Slig took too long");
    }
    s32 topNode = -1;
    bool hoistLeft = false;
    for (const NavEdge& e : nav.Edges())
    {
        if (e.mKind == EdgeKind::eHoistUp && e.mFrom == mNode)
        {
            topNode = e.mTo;
            hoistLeft = e.mLeft;
        }
    }
    const s32 by = Domain::UseNode(nav, *lever, nullptr);
    if (topNode < 0 || by < 0)
    {
        return TaskStep::Failed("no hoist up to the floor the Slig comes down on");
    }
    const NavNode& top = nav.Nodes()[topNode];
    const SligAt* me = nullptr;
    const SligAt* made = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (s.mPossessed)
        {
            me = &s;
        }
        else if (s.mHalf == top.mHalf && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(top.mX, top.mY - 5))
        {
            made = &s;
        }
    }
    const bool hanging = abe.mMove == Move::eHang;
    const bool onTop = abe.mMove == Move::eIdle && std::abs(abe.mY - top.mY) <= 5 && std::abs(abe.mX - top.mX) <= 8;
    // (AO: a "look out" is said only with its key held to the end of the Slig's speak motion: held while it is in it, the waits
    // after it counted down meanwhile)
    if (me && !bot.IsAe() && ClearSligTask::LookOutHeld(me->mMotion, static_cast<s32>(abe.mFrame), mLookOutAt))
    {
        mPullWait = std::max(0, mPullWait - 1);
        mLookOutWait = std::max(0, mLookOutWait - 1);
        return TaskStep::Do(Prim::Wait(1, Btn::eSpeak7));
    }
    switch (mPhase)
    {
        case 0:
        {
            if (!mGo && bot.AbeNode() != by)
            {
                mGo = GoToNode(by);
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
            mPhase = 1;
            return TaskStep::Do(Prim::Wait(1));
        }
        case 1:
        {
            if (world.Switch(lever->mSwitch) != 0 || made)
            {
                bot.Log("the lever is pulled: to the hoist at " + std::to_string(nav.Nodes()[mNode].mX) + "," + std::to_string(nav.Nodes()[mNode].mY) + " to hang under the Slig's floor until it has gone from it");
                mPhase = 2;
                mWaits = 0;
                mTries = 0;
                mGo.reset();
                return Next(bot, lastFailed);
            }
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (bot.AbeNode() != by)
            {
                mPhase = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            const bool left = lever->CentreX() < abe.mX;
            if (abe.mFacingLeft != left)
            {
                return TaskStep::Do(Prim::Face(left));
            }
            if (++mTries > 6)
            {
                return TaskStep::Failed("the lever would not be pulled");
            }
            return TaskStep::Do(Prim::Press(Btn::eAction));
        }
        case 2:
        {
            if (mDropping)
            {
                if (hanging)
                {
                    return TaskStep::Do(Prim::Wait(1));
                }
                mDropping = false;
            }
            if (hanging)
            {
                mPhase = 3;
                mWaits = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            // Off the end of his floor at a run, with the hoist on a floor under it: held from the lever on (the
            // pilot walks a stretch this short, and the Slig shoots 22 frames after it is made. Measured: walked,
            // he was at the end of the floor 26 frames after the lever and shot there.)
            const NavNode& foot = nav.Nodes()[mNode];
            const NavNode& from = nav.Nodes()[by];
            const s32 scale = foot.mHalf ? 2 : 1;
            if ((foot.mY - from.mY) * scale > 40 && (foot.mY - abe.mY) * scale > 20 && ++mWaits < 120)
            {
                const bool onFloor = abe.mOnGround && std::abs(abe.mY - from.mY) <= 5;
                return TaskStep::Do(Prim::Wait(1, onFloor ? ((foot.mX < from.mX ? Btn::eLeft : Btn::eRight) | Btn::eRun) : 0));
            }
            if (!mGo && bot.AbeNode() != mNode && abe.Settled())
            {
                mGo = GoToNode(mNode);
                mGo->SetHurry(true);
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
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (bot.AbeNode() != mNode)
            {
                if (++mTries > 8)
                {
                    return TaskStep::Failed("could not get to the hoist");
                }
                mGo = GoToNode(mNode);
                mGo->SetHurry(true);
                return TaskStep::Do(Prim::Wait(1));
            }
            if (abe.mFacingLeft != hoistLeft)
            {
                return TaskStep::Do(Prim::Face(hoistLeft));
            }
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        case 3:
        {
            // (off its floor: a cell's height under it at least. Or none came, or it is dead.)
            const bool off = made ? (made->mY - top.mY) * (top.mHalf ? 2 : 1) > 60 : mWaits > 120;
            mWaits++;
            if (!hanging)
            {
                return mWaits > 400 ? TaskStep::Failed("fell from the ledge") : TaskStep::Do(Prim::Wait(1));
            }
            // (the Brewery's Zulag 4 (path 18): one that stays on its floor over him, turning there, is not waited out: he lets
            // go and hoists up to hang again, and it comes down after that. "If he doesn't seem to want to drop down, drop to
            // the ground yourself and immediately jump up again to hang from the ledge again". Waited out, it was still there
            // 1500 frames on, and up onto its floor he was shot, every time it stayed.)
            if (!off && made && SligStaysOver(made->mY, top.mY, top.mHalf, mWaits, mRehangs) && !mKill.empty() && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 18)
            {
                mRehangs++;
                bot.Log("the Slig stays on its floor at " + std::to_string(made->mX) + "," + std::to_string(made->mY) + ": down off the ledge and up to hang again (" + std::to_string(mRehangs) + ")");
                mPhase = 2;
                mWaits = 0;
                mTries = 0;
                mDropping = true;
                mGo.reset();
                return TaskStep::Do(Prim::Press(Btn::eDown));
            }
            if (!off && mWaits < 1500)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log(made ? "the Slig is down at " + std::to_string(made->mX) + "," + std::to_string(made->mY) + ": up" : "no Slig on that floor: up");
            mPhase = 4;
            mWaits = 0;
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        case 4:
            if (onTop)
            {
                mPhase = made ? 5 : 8;
                mWaits = 0;
                mTries = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (hanging && ++mWaits > 40)
            {
                mWaits = 0;
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            return TaskStep::Do(Prim::Wait(1));
        case 5:
            if (me)
            {
                bot.Log("the Slig is his, at " + std::to_string(me->mX) + "," + std::to_string(me->mY));
                mPhase = 6;
                mWaits = 0;
                return TaskStep::Do(Prim::Wait(2));
            }
            if (!made && ++mWaits > 60)
            {
                return TaskStep::Done();
            }
            mTries += 2;
            if (mTries > 900)
            {
                return TaskStep::Failed("the Slig wouldn't be taken over");
            }
            // (two frames at a time: the chant held on after the Slig is his is the chant that bursts it)
            return TaskStep::Do(Prim::Wait(2, Btn::eChant));
        case 6:
        {
            if (!me)
            {
                mPhase = 8;
                return TaskStep::Do(Prim::Wait(2));
            }
            const Entity* pull = mPullLever ? world.Find(mPullLever) : nullptr;
            // The Greeters of its floor first: shot, a dozen bullets each ("Possess the Slig, shoot the Greeters
            // and blow yourself up"). One is where the middle of its beam's reach is.
            {
                const s32 scale = me->mHalf ? 2 : 1;
                const BeamAt* greeter = nullptr;
                for (const BeamAt& beam : world.mBeams)
                {
                    if (beam.mDrift256 != 0 && beam.mHalf == me->mHalf && std::abs(beam.mY2 - me->mY) * scale <= 60 && nav.CameraOf(beam.mX1, me->mY - 5) == nav.CameraOf(me->mX, me->mY - 5) &&
                        (!greeter || std::abs((beam.mMinX + beam.mMaxX) / 2 - me->mX) < std::abs((greeter->mMinX + greeter->mMaxX) / 2 - me->mX)))
                    {
                        greeter = &beam;
                    }
                }
                // (the Brewery, saving them: those of mKill off this screen too, walked to where the map has them)
                // (the Brewery's Zulag 4 (path 18): by where each is now. One with its beam off, after something, is not seen by
                // its beam, and by the map's place Greeter#1008 was the nearest: walked past #3005 to it, the Slig was lost by
                // #3005, nec/c54_full f=642,582)
                const bool zulag4 = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 18;
                const auto at = [zulag4](const Entity& e) { return zulag4 && e.mLive ? e.mLiveX : e.CentreX(); };
                const Entity* far = nullptr;
                for (u32 id : greeter ? std::vector<u32>() : mKill)
                {
                    const Entity* e = world.Find(id);
                    if (e && e->mKind == EntityKind::eGreeter && !e->mGone && e->mHalf == me->mHalf && std::abs((zulag4 && e->mLive ? e->mLiveY : e->mY2) - me->mY) * scale <= 60 &&
                        (!far || std::abs(at(*e) - me->mX) < std::abs(at(*far) - me->mX)))
                    {
                        far = e;
                    }
                }
                const bool held = mPullFirst && pull && world.Switch(pull->mSwitch) == 0 && mPulls <= 8;
                if ((greeter || far) && !held && mShootFrames < (mKill.empty() ? 2400 : 4800))
                {
                    if (mShootFrames == 0)
                    {
                        bot.Log("the Slig shoots the Greeters of its floor");
                    }
                    mShootFrames += 4;
                    const s32 x = greeter ? (greeter->mMinX + greeter->mMaxX) / 2 : at(*far);
                    if (!mKill.empty() && mShootFrames % 200 == 0)
                    {
                        bot.Log("the Slig at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + " motion " + std::to_string(me->mMotion) + (me->mFacingLeft ? " L" : " R") + " at the Greeter " +
                                (greeter ? "beam " + std::to_string(greeter->mX1) + ".." + std::to_string(greeter->mX2) + " sweep " + std::to_string(greeter->mMinX) + ".." + std::to_string(greeter->mMaxX)
                                         : "Greeter#" + std::to_string(far->mId) + " at " + std::to_string(at(*far))));
                    }
                    // (the Brewery, saving them: on the Greeter's own screen and near, a bullet off the screen does nothing;
                    // a beam that reaches onto the Slig's screen from the next one had it shoot at a Greeter 400 off)
                    if (!mKill.empty() && (nav.CameraOf(x, me->mY - 5) != nav.CameraOf(me->mX, me->mY - 5) || std::abs(x - me->mX) > 120))
                    {
                        return TaskStep::Do(Prim::Wait(4, x < me->mX ? Btn::eLeft : Btn::eRight));
                    }
                    return TaskStep::Do(Prim::Wait(4, ClearSligTask::AsSlig(*me, &x)));
                }
            }
            if (!pull || world.Switch(pull->mSwitch) != 0 || mPulls > 8 || ++mWaits > 1500)
            {
                mPhase = mKill.empty() ? 7 : 9;
                mWaits = 0;
                return TaskStep::Do(Prim::Wait(2));
            }
            if (mPullWait > 0)
            {
                mPullWait -= 2;
                return TaskStep::Do(Prim::Wait(2));
            }
            // Its lever is a cell in front of the Slig, on one side or the other
            const s32 grid = NavGraph::GridStep(me->mHalf);
            const s32 leverX = nav.SnapUp(pull->CentreX() - grid / 2, pull->mHalf);
            // (Zulag 4 (path 18), the Slogs let out by it: from its right, facing them as they come, as the guide has it:
            // "Position yourself to the right of the lever, shout 'Look out!', pull the lever and shoot". From its left
            // the Slig turned round first, and they were by the Mudokon before it shot, z18/runs/pd3.)
            bool slogsRight = false;
            for (u32 id : bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 18 ? mKill : std::vector<u32>())
            {
                const Entity* e = world.Find(id);
                slogsRight = slogsRight || (e && e->mKind == EntityKind::eSlog);
            }
            const s32 x = slogsRight ? leverX + grid : me->mX <= leverX ? leverX - grid : leverX + grid;
            if (std::abs(me->mY - pull->mY2) > 30 || std::abs(me->mX - x) > 6)
            {
                // Walking, it comes to a stop a cell or two after the key is let go: the last bit is single
                // steps, each a tap from standing (SligLockTask::StepTo). Off the end of a floor it walks by
                // itself.
                const s32 to = std::abs(me->mY - pull->mY2) > 30 ? pull->CentreX() : x;
                const bool left = to < me->mX;
                if (std::abs(to - me->mX) > 3 * grid)
                {
                    return TaskStep::Do(Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
                }
                if (me->mMotion != 0 || mTapped)
                {
                    mTapped = false;
                    return TaskStep::Do(Prim::Wait(1));
                }
                mTapped = true;
                return TaskStep::Do(Prim::Wait(1, left ? Btn::eLeft : Btn::eRight));
            }
            if (me->mMotion != 0)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            const bool faceLeft = (leverX < me->mX) != (mPulls % 2 == 1);
            if (me->mFacingLeft != faceLeft)
            {
                return TaskStep::Do(Prim::Wait(2, faceLeft ? Btn::eLeft : Btn::eRight));
            }
            // ("shout 'Look out!', pull the lever and shoot": the Mudokons by it duck)
            if (!mKill.empty() && !mWarned)
            {
                mWarned = true;
                // (Zulag 4's Slogs: just before the pull, so that the Mudokon is still down as they come by it. A Mudokon_Duck
                // is some 60 frames, and the Slogs are by it 40 after the pull: said 30 before, it was up again, and a Slog
                // ate it, z18/runs/k6)
                mPullWait = slogsRight ? 4 : 30;
                mLookOutAt = static_cast<s32>(abe.mFrame);
                bot.Log("the Slig says look out before the lever");
                return TaskStep::Do(Prim::Wait(2, Btn::eSpeak7));
            }
            mPulls++;
            mPullWait = 40;
            bot.Log("the Slig pulls Lever#" + std::to_string(pull->mId) + " from " + std::to_string(me->mX));
            return TaskStep::Do(Prim::Wait(3, Btn::eAction));
        }
        case 9:
        {
            // The Slogs of its floor (and the Sloggies a spawner let out), shot before the gassed Mudokons get to them
            if (!me)
            {
                mPhase = 8;
                return TaskStep::Do(Prim::Wait(2));
            }
            const s32 scale = me->mHalf ? 2 : 1;
            const SlogAt* slog = nullptr;
            for (const SlogAt& s : world.mSlogs)
            {
                if (std::abs(s.mY - me->mY) * scale <= 45 && std::abs(s.mX - me->mX) <= 700 && (!slog || std::abs(s.mX - me->mX) < std::abs(slog->mX - me->mX)))
                {
                    slog = &s;
                }
            }
            if (!slog || mSlogFrames >= 3000)
            {
                bot.Log(slog ? "the Slig gives up on the Slogs" : "no Slogs left on the Slig's floor");
                mSlogsLeft = slog != nullptr;
                mPhase = 7;
                mWaits = 0;
                return TaskStep::Do(Prim::Wait(2));
            }
            if (mSlogFrames == 0)
            {
                bot.Log("the Slig shoots the Slogs of its floor");
            }
            mSlogFrames += 2;
            const s32 x = slog->mX;
            if (mSlogFrames % 200 == 0)
            {
                bot.Log("the Slig at " + std::to_string(me->mX) + "," + std::to_string(me->mY) + " motion " + std::to_string(me->mMotion) + (me->mFacingLeft ? " L" : " R") + " after the Slog at " +
                        std::to_string(slog->mX) + "," + std::to_string(slog->mY) + " motion " + std::to_string(slog->mMotion));
            }
            // (AE, saving them, the Brewery's Zulag 4 (path 18): never a shot along the floor with a Mudokon standing in
            // the way, given up on or not; one ducked is under the shot (Slig_Shoot's gun is 24 up, the bullet 5 either
            // side of it; Mudokon_Duck's top is 11 to 14 up, z18/runs/pd2). Looked out for (it ducks), then shot. A
            // Mudokon given up on died here in nec/c54_full at 2093,719, as the Slogs came by it.)
            const s32 camW = nav.Input().mCamW;
            const s32 toEdge = x < me->mX ? me->mX - (me->mX / camW) * camW : (me->mX / camW + 1) * camW - me->mX;
            if (bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 18 && !SligShotClearOfMudokons(world, *me, x, toEdge))
            {
                if (mLookOutWait > 0)
                {
                    mLookOutWait -= 2;
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (mLookOuts < 12 && me->mMotion == 0)
                {
                    mLookOuts++;
                    mLookOutWait = 8;
                    mLookOutAt = static_cast<s32>(abe.mFrame);
                    bot.Log("a Mudokon in the Slig's line of fire: look out");
                    return TaskStep::Do(Prim::Wait(2, Btn::eSpeak7));
                }
                return TaskStep::Do(Prim::Wait(2));
            }
            if (std::abs(x - me->mX) <= 200 && !ClearSligTask::LevelShotClear(world, *me, x, 0))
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
                    mLookOutAt = static_cast<s32>(abe.mFrame);
                    return TaskStep::Do(Prim::Wait(2, Btn::eSpeak7));
                }
            }
            return TaskStep::Do(Prim::Wait(2, ClearSligTask::AsSlig(*me, &x)));
        }
        case 7:
            if (!me)
            {
                mPhase = 8;
                return TaskStep::Do(Prim::Wait(2));
            }
            if (++mWaits > 40)
            {
                return TaskStep::Failed("the Slig wouldn't burst");
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        default:
        {
            if (!abe.Settled() && ++mWaits < 200)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            const Entity* pull = mPullLever ? world.Find(mPullLever) : nullptr;
            if (pull && world.Switch(pull->mSwitch) == 0)
            {
                return TaskStep::Failed("the Slig was lost before it pulled the lever");
            }
            if (mSlogsLeft)
            {
                return TaskStep::Failed("Slogs it was to shoot are left");
            }
            // (Zulag 4 (path 18): the Slig lost with a Greeter it was to shoot still about is not done. Taken as done,
            // Greeter#1008 was left by 662,440 and Abe died there 12 times, on every way he went, nec/c54_full f=645,950)
            for (u32 id : bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 18 ? mKill : std::vector<u32>())
            {
                const Entity* e = world.Find(id);
                if (e && e->mKind == EntityKind::eGreeter && !e->mGone)
                {
                    return TaskStep::Failed("Greeter#" + std::to_string(id) + " it was to shoot is left");
                }
            }
            return TaskStep::Done();
        }
    }
}

} // namespace BotAe
