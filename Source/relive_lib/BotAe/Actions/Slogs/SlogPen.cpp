#include <cmath>
#include "../TaskBase.hpp"
#include "SlogPen.hpp"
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

namespace BotAe {

SlogPenTask::~SlogPenTask() = default;

// A Slig of the background on the screen of the cell (or Abe's, node -1) that is about now, not taken over (facingOnly:
// and facing him)
static const SligAt* PenZSlig(Bot& bot, s32 node, bool facingOnly)
{
    const AbeState& abe = bot.Abe();
    const NavGraph& nav = bot.Nav();
    const s32 x = node >= 0 ? nav.Nodes()[node].mX : abe.mX;
    const s32 y = node >= 0 ? nav.Nodes()[node].mY : abe.mY;
    for (const SligAt& slig : bot.GetWorld().mSligs)
    {
        if (!slig.mHalf || slig.mPossessed || slig.mAsleep || !slig.mSeen || nav.CameraOf(slig.mX, slig.mY - 5) != nav.CameraOf(x, y - 5))
        {
            continue;
        }
        if (!facingOnly || slig.mFacingLeft == (x < slig.mX))
        {
            return &slig;
        }
    }
    return nullptr;
}

bool SlogPenTask::GoTo(Bot& bot, s32 node, const std::string& lastFailed, TaskStep& step)
{
    // Along the floors over the pen by hand, as it was worked out (GoToTask took him down onto the Slog's floor, and out
    // of cover into the Sligs' sight): a walk, a hop over a gap and up if he is caught hanging, and over the first gap a
    // running jump timed by the Slig of the background there, which shoots him across it unless it has just turned its
    // back on where he lands
    (void)lastFailed;
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (bot.AbeNode() == node && abe.Settled() && abe.mMove != Move::eHang)
    {
        return false;
    }
    // (the far cell: next to it is as good, the use cell of the last lever: from there it walked him back to the far cell
    // and the lever's walk back again, to and fro for good)
    if (node == mPen.mFarCell && abe.Settled() && bot.AbeNode() >= 0 && nav.Nodes()[bot.AbeNode()].mLine == nav.Nodes()[node].mLine && std::abs(abe.mX - nav.Nodes()[node].mX) <= 26)
    {
        return false;
    }
    // (in a trance, as the Slig he has taken over: it is burst from there, not walked off)
    for (const SligAt& slig : bot.GetWorld().mSligs)
    {
        if (slig.mPossessed)
        {
            return false;
        }
    }
    if (abe.mMove == Move::eHang)
    {
        step = TaskStep::Do(Prim::Press(Btn::eUp));
        return true;
    }
    if (!abe.Settled())
    {
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    if (++mGoes > 20000)
    {
        step = TaskStep::Failed("can't get about the floor over the pen");
        return true;
    }
    const s32 here = bot.AbeNode();
    if (here < 0)
    {
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    const NavNode& from = nav.Nodes()[here];
    const NavNode& to = nav.Nodes()[node];
    if (from.mLine == to.mLine)
    {
        step = TaskStep::Do(Prim::MoveTo(to.mX));
        return true;
    }
    const bool left = to.mX < from.mX;
    // The end of his floor that way, and the jump or hop from it to the next floor that way
    s32 end = from.mX;
    for (const NavNode& n : nav.Nodes())
    {
        end = n.mLine == from.mLine ? (left ? std::min(end, n.mX) : std::max(end, n.mX)) : end;
    }
    const NavEdge* hop = nullptr;
    const NavEdge* jump = nullptr;
    for (const NavEdge& e : nav.Edges())
    {
        const NavNode& f = nav.Nodes()[e.mFrom];
        const NavNode& t = nav.Nodes()[e.mTo];
        if (f.mLine != from.mLine || t.mY != from.mY || t.mLine == from.mLine || (t.mX < f.mX) != left)
        {
            continue;
        }
        if (e.mKind == EdgeKind::eHop && f.mX == end)
        {
            hop = &e;
        }
        if (e.mKind == EdgeKind::eRunJump && (!jump || std::abs(t.mX - f.mX) < std::abs(nav.Nodes()[jump->mTo].mX - nav.Nodes()[jump->mFrom].mX)))
        {
            jump = &e;
        }
    }
    // (the Slig of the background on this screen, if there is one: then the running jump, timed)
    // (AE, saving them: the one of the screen the jump lands on. From the lever of 3287 he stood at 3387, on the screen
    // of the Slig of 3175, and walked out to the hop at 3487 untimed: the Slig of cam 20 shot him there, 32 deaths in the
    // full run from the Mines)
    const SligAt* z = PenZSlig(bot, bot.IsAe() && bot.SavesMudokons() && jump && !left ? jump->mTo : -1, false);
    // (only over a gap that starts short of the end of its beat: past it, after the lever of 3287, he waited for this
    // timing out in the open at 3312 and was shot; by hand he walked on at once)
    const s32 zHi = z ? (z->mBeatMax > z->mBeatMin ? z->mBeatMax : z->mX) : 0;
    if (z && jump && !left && from.mX < zHi)
    {
        // (run at it from where he stands, in cover, not from its start out in the open, where the Slig shot him as he
        // waited: off as the Slig walks the last 25 to 37 of its beat facing right, as by hand, so that he lands beyond
        // it while it stands at the end of its beat with its back to him, before it turns)
        // (AE, saving them: from the jump's own start first when that is in cover too. Off the lever of 3287 he stood at
        // 3393 with the Slig of cam 20 walking right, 26 to go: the run from there, 19 short of 3412, came down at 3462 in
        // the open, and the Slig shot him at 3487, 32 deaths in the full run from the Mines)
        const NavNode& start = nav.Nodes()[jump->mFrom];
        if (bot.IsAe() && bot.SavesMudokons() && from.mX != start.mX && start.mLine == from.mLine && nav.ZCovered(start.mX, start.mY, -26, 26, 52) &&
            nav.ZCovered(abe.mX, abe.mY, -26, 26, 52))
        {
            step = TaskStep::Do(Prim::MoveTo(start.mX));
            return true;
        }
        const s32 hi = z->mBeatMax > z->mBeatMin ? z->mBeatMax : 3227;
        const bool goNow = !z->mFacingLeft && z->mPauseLeftNow == 0 && hi - z->mX >= 25 && hi - z->mX <= 37;
        if (!goNow && ++mZWaits < 2000)
        {
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        mZWaits = 0;
        bot.Log("over the gap by a running jump from " + std::to_string(from.mX) + ", the Slig of the background at " + std::to_string(z->mX) + (z->mFacingLeft ? " facing left" : " facing right"));
        step = TaskStep::Do(Prim::RunJump(jump->mX, false));
        return true;
    }
    if (hop)
    {
        if (from.mX != end)
        {
            step = TaskStep::Do(Prim::MoveTo(end));
            return true;
        }
        if (abe.mFacingLeft != left)
        {
            step = TaskStep::Do(Prim::Face(left));
            return true;
        }
        step = TaskStep::Do(Prim::Press(Btn::eHop));
        return true;
    }
    if (jump)
    {
        const s32 start = nav.Nodes()[jump->mFrom].mX;
        if (from.mX != start)
        {
            step = TaskStep::Do(Prim::MoveTo(start));
            return true;
        }
        step = TaskStep::Do(Prim::RunJump(jump->mX, left));
        return true;
    }
    step = TaskStep::Failed("no way along the floors over the pen");
    return true;
}

bool SlogPenTask::SetDoor(Bot& bot, s32 i, bool shut, const std::string& lastFailed, TaskStep& step)
{
    const World& world = bot.GetWorld();
    if (mUse)
    {
        step = mUse->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return true;
        }
        mUse.reset();
        mLeverGo = false;
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    if (mPen.Shut(world, i) == shut)
    {
        return false;
    }
    const Entity* lever = world.Find(mPen.mLever[i]);
    const s32 useAt = lever ? Domain::UseNode(bot.Nav(), *lever, nullptr, 1) : -1;
    // (with the Slig of the background on the lever's screen: out of cover to it only as the Slig has just turned its
    // back on it, walking, with some 50 frames before it turns again; it shot him at the lever of 3287 as he stepped out
    // while it faced him from the end of its beat)
    if (useAt >= 0 && bot.AbeNode() != useAt && !mLeverGo)
    {
        const SligAt* z = PenZSlig(bot, useAt, false);
        if (z)
        {
            const s32 useX = bot.Nav().Nodes()[useAt].mX;
            const bool away = z->mFacingLeft == (useX > z->mX);
            const s32 lo = z->mBeatMax > z->mBeatMin ? z->mBeatMin : z->mX;
            const s32 hi = z->mBeatMax > z->mBeatMin ? z->mBeatMax : z->mX;
            const s32 toGo = z->mBeatMax > z->mBeatMin ? (z->mFacingLeft ? z->mX - lo : hi - z->mX) : 100;
            const bool ok = away && z->mPauseLeftNow == 0 && toGo >= 30;
            const AbeState& abe = bot.Abe();
            const NavGraph& nav = bot.Nav();
            const bool near = std::abs(abe.mX - useX) <= 100;
            if (!ok && near && ++mZWaits < 2000)
            {
                // (in cover while it waits: after the lever of 3287 it stood by it for that of 3463, until the Slig had
                // turned back and shot him)
                const s32 here = bot.AbeNode();
                if (abe.Settled() && here >= 0 && !nav.ZCovered(abe.mX, abe.mY, -26, 26, 52))
                {
                    s32 best = -1;
                    for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
                    {
                        const NavNode& c = nav.Nodes()[n];
                        if (c.mLine == nav.Nodes()[here].mLine && nav.ZCovered(c.mX, c.mY, -26, 26, 52) && (best < 0 || std::abs(c.mX - abe.mX) < std::abs(nav.Nodes()[best].mX - abe.mX)))
                        {
                            best = n;
                        }
                    }
                    if (best >= 0)
                    {
                        step = TaskStep::Do(Prim::MoveTo(nav.Nodes()[best].mX));
                        return true;
                    }
                }
                step = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            if (!near)
            {
                z = nullptr;
            }
            else if (mZWaits > 0)
            {
                bot.Log("to the lever of the pen's door at " + std::to_string(mPen.mDoorX[i]) + ": the Slig of the background at " + std::to_string(z->mX) + " has its back to it, " + std::to_string(toGo) + " to go");
            }
            if (z)
            {
                mZWaits = 0;
                mLeverGo = true;
            }
        }
    }
    if (useAt >= 0 && GoTo(bot, useAt, lastFailed, step))
    {
        return true;
    }
    if (++mUses > 40)
    {
        step = TaskStep::Failed("the pen's doors would not do as wanted");
        return true;
    }
    bot.Log(std::string("the pen's door at ") + std::to_string(mPen.mDoorX[i]) + (shut ? " shut" : " opened") + " by its lever (Slog at " + std::to_string(mSlogX) + ", Mudokon at " + std::to_string(mMudX) + ")");
    // (the switch value that shuts it: the opposite of how it starts)
    const s32 want = shut ? (mPen.mStartClosed[i] ? 0 : 1) : (mPen.mStartClosed[i] ? 1 : 0);
    mUse = std::make_unique<UseTask>(mPen.mLever[i], want);
    // (from its right: the side of the cover over the pen, as it was pulled by hand)
    mUse->FixSide(1);
    step = TaskStep::Do(Prim::Wait(1));
    return true;
}

bool SlogPenTask::BurstSlig(Bot& bot, TaskStep& step)
{
    const AbeState& abe = bot.Abe();
    bool possessed = false;
    for (const SligAt& slig : bot.GetWorld().mSligs)
    {
        possessed = possessed || slig.mPossessed;
    }
    if (possessed)
    {
        // (a moment as the Slig first, then the chant that bursts it)
        if (++mPossessedFor < 30)
        {
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        if (mPossessedFor > 600)
        {
            step = TaskStep::Failed("the Slig he took over would not burst");
            return true;
        }
        step = TaskStep::Do(Prim::Wait(80, Btn::eChant));
        return true;
    }
    mPossessedFor = 0;
    if (!PenZSlig(bot, -1, false))
    {
        return false;
    }
    // (only before the first chant: between chants a wait without it let the chant go, and it never took)
    if (mPossessChants == 0 && !abe.Settled())
    {
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    if (++mPossessChants > 6)
    {
        step = TaskStep::Failed("the Slig over the portal's screen was never taken over");
        return true;
    }
    if (mPossessChants == 1)
    {
        bot.Log("taking over the Slig of the portal's screen to burst it: he chants for the portal there");
    }
    step = TaskStep::Do(Prim::Wait(170, Btn::eChant));
    return true;
}

TaskStep SlogPenTask::Call(Bot& bot)
{
    const AbeState& abe = bot.Abe();
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (PenZSlig(bot, -1, true) && ++mZWaits < 400)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    mZWaits = 0;
    if (++mCalls > 12)
    {
        return TaskStep::Failed("the Mudokon of the pen never followed");
    }
    bot.Log("calling the Mudokon of the pen from " + std::to_string(abe.mX) + " (Mudokon at " + std::to_string(mMudX) + ", Slog at " + std::to_string(mSlogX) + ")");
    mCallWait = 1;
    mMudStill = 0;
    return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
}

TaskStep SlogPenTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity* mud = world.Find(mMud);
    const Entity* portal = world.Find(mPortal);
    if (!mud || !portal)
    {
        return TaskStep::Failed("no such entity");
    }
    if (mud->mGone)
    {
        // (and a save from here, standing at the end of the pen with its Slog shut in under him: Bot::SaveSoon)
        if (mSaveWaits == 0)
        {
            bot.Log("the Mudokon of the pen is through the portal");
            bot.SaveSoon(60);
        }
        if (++mSaveWaits < 40)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        return TaskStep::Done();
    }
    if (!mFound)
    {
        if (!Domain::FindSlogPen(nav, world, *mud, *portal, mPen))
        {
            return TaskStep::Failed("not a Slog pen");
        }
        mFound = true;
        mMudX = mud->CentreX();
        mSlogX = mPen.mDoorX[1] - 50;
    }
    if (++mFrames > 30000)
    {
        return TaskStep::Failed("the Mudokon of the pen was never got through");
    }
    if (mud->mLive)
    {
        mMudX = mud->mLiveX;
    }
    mMudStill = std::abs(mMudX - mLastMudX) <= 1 ? mMudStill + 1 : 0;
    mLastMudX = mMudX;
    for (const SlogAt& slog : world.mSlogs)
    {
        if (std::abs(slog.mY - mPen.mFloorY) <= 30 && slog.mX > mPen.mDoorX[0] - 400 && slog.mX < mPen.mDoorX[3] + 300)
        {
            mSlogX = slog.mX;
        }
    }
    const s32* d = mPen.mDoorX;
    TaskStep step;
    // Under way: a lever, a walk
    if (mUse && SetDoor(bot, 0, false, lastFailed, step))
    {
        return step;
    }
    // A call under way: Hello, a moment, Follow me, then the Mudokon's walk waited for
    if (mCallWait > 0)
    {
        mCallWait++;
        if (mCallWait == 30)
        {
            return TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
        }
        if (mCallWait < 30 || (mCallWait < 400 && (mMudStill < 40 || mCallWait < 120)))
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        mCallWait = 0;
    }
    const s32 phase = mMudX < d[0] ? 0 : mMudX < d[1] ? 1 : 2;
    if (phase != mPhaseLogged)
    {
        mPhaseLogged = phase;
        bot.Log("the pen: Mudokon at " + std::to_string(mMudX) + ", Slog at " + std::to_string(mSlogX) + ", doors" + (mPen.Shut(world, 0) ? " shut" : " open") + (mPen.Shut(world, 1) ? " shut" : " open") + (mPen.Shut(world, 2) ? " shut" : " open") + (mPen.Shut(world, 3) ? " shut" : " open"));
    }
    const s32 call = mPen.mCallCell;
    const s32 far = mPen.mFarCell;
    if (phase == 0)
    {
        // 1. The Slog shut in between the second and third doors, under the cell he calls from
        const bool slogIn = mSlogX > d[1] + 10 && mSlogX < d[2] - 10;
        if (!slogIn)
        {
            if (mSlogX < d[1] && SetDoor(bot, 1, false, lastFailed, step))
            {
                return step;
            }
            if (mSlogX > d[2] && SetDoor(bot, 2, false, lastFailed, step))
            {
                return step;
            }
            if (GoTo(bot, call, lastFailed, step))
            {
                return step;
            }
            if (++mWaits > 1500)
            {
                return TaskStep::Failed("the Slog never came under the cell he calls from");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        mWaits = 0;
        if (SetDoor(bot, 1, true, lastFailed, step) || SetDoor(bot, 2, true, lastFailed, step))
        {
            return step;
        }
        // The Slig the chant at the portal would take over, burst, and the last door shut (the Mudokon's first step opens it)
        if (bot.AbeNode() == far && abe.Settled() && !PenZSlig(bot, -1, false))
        {
            mSligDone = true;
        }
        if (!mPen.Shut(world, 3) || !mSligDone)
        {
            if (GoTo(bot, far, lastFailed, step) || BurstSlig(bot, step) || SetDoor(bot, 3, true, lastFailed, step))
            {
                return step;
            }
        }
        // 2. Called to the second door
        if (GoTo(bot, call, lastFailed, step))
        {
            return step;
        }
        return Call(bot);
    }
    if (phase == 1)
    {
        // Still on its way to the second door
        if (mMudStill < 60 && bot.AbeNode() == call && mPen.Shut(world, 1))
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        // 3. The Slog to the last stretch, and the last door shut on it
        if (!(mSlogX > d[3] + 20 && mPen.Shut(world, 3)))
        {
            if (mSlogX < d[3] && (SetDoor(bot, 2, false, lastFailed, step) || SetDoor(bot, 3, false, lastFailed, step)))
            {
                return step;
            }
            if (GoTo(bot, far, lastFailed, step) || BurstSlig(bot, step))
            {
                return step;
            }
            if (mSlogX > d[3] + 20 && SetDoor(bot, 3, true, lastFailed, step))
            {
                return step;
            }
            if (++mWaits > 1500)
            {
                return TaskStep::Failed("the Slog never went through to the last stretch");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        mWaits = 0;
        // 4. Called on past the second door
        if (SetDoor(bot, 1, false, lastFailed, step) || SetDoor(bot, 2, false, lastFailed, step) || GoTo(bot, call, lastFailed, step))
        {
            return step;
        }
        return Call(bot);
    }
    // 5. From the far cell, with the way to the portal open: the chant
    if (GoTo(bot, far, lastFailed, step) || BurstSlig(bot, step) || SetDoor(bot, 2, false, lastFailed, step) || SetDoor(bot, 3, false, lastFailed, step))
    {
        return step;
    }
    if (mChants == 0 && !abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (++mChants > 25)
    {
        return TaskStep::Failed("chanting didn't send the Mudokon of the pen through");
    }
    if (mChants == 1)
    {
        bot.Log("chanting for the Mudokon of the pen at " + std::to_string(mMudX) + " from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
    }
    return TaskStep::Do(Prim::Wait(40, Btn::eChant));
}

} // namespace BotAe
