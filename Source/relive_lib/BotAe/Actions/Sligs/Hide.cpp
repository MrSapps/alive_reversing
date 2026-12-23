#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "Hide.hpp"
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

TaskStep HideTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    // The flying Slig of his screen and scale
    const auto flierHere = [&]() -> const FlierAt*
    {
        for (const FlierAt& f : bot.GetWorld().mFliers)
        {
            if (bot.AbeNode() >= 0 && f.mHalf == nav.Nodes()[bot.AbeNode()].mHalf && nav.CameraOf(f.mX, f.mY) == nav.CameraOf(abe.mX, abe.mY - 5))
            {
                return &f;
            }
        }
        return nullptr;
    };
    // Where a call has to stop it for the run to the well. What the game does (FlyingSlig.cpp), measured in the
    // Barracks' path 14:
    // - It keeps 80 from him along its track, within 15, and throws when it is there and has turned to him. A mine
    //   kills what is within 113 of it. At the well it comes to hang over the well's far side from the mine, 95
    //   to 120 from it: coming along from the mine's side it stops short or glides on a little (1648 at the most,
    //   the mine at 1537), coming from the other side it may stop anywhere in those 15 and the mine goes off
    //   without it. And it throws only at what it faces: going his way it faces him the whole way and throws when
    //   it likes (one in 16 a frame), and such a grenade sets the mine off early.
    // - So it has to come the long way round its track, away from him first: stopped over its upper run, and
    //   further along that than where it keeps from him as he comes down (80 short of where the well throws him
    //   out), it flies off from him along the upper run, down the far end and back along the lower run to the
    //   well, and he is there before it.
    // - It hears him speak (CanHearAbe) and stops to listen: 15 frames after the call, some 40 further on, for
    //   90 frames or more (measured: 91 to 117), and hears nothing else for as long.
    const s32 kKeeps = 80;
    const s32 kUpper = 110;
    const auto hungRight = [&](const FlierAt& f, s32 ahead)
    {
        const NavNode& well = nav.Nodes()[mDashWell];
        const NavNode& out = nav.Nodes()[mDashOut];
        const s32 side = out.mX > well.mX ? 1 : -1;
        const s32 along = (f.mX - (out.mX - side * kKeeps)) * side + ahead;
        return f.mY <= well.mY - kUpper && along >= 5 && along <= 45;
    };
    if (mDash == 5)
    {
        const TaskStep step = mGo->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mDash = 6;
        mCallFrames = 0;
    }
    if (mDash == 6)
    {
        const FlierAt* flier = flierHere();
        const NavNode& well = nav.Nodes()[mDashWell];
        const s32 side = nav.Nodes()[mDashOut].mX > well.mX ? 1 : -1;
        // (called when a stop some 40 further on is the right one; with none to be seen, or after three calls
        // that did not stop it there, he goes as he did)
        if (flier && mCalls < 3 && ++mCallFrames < 600 && !(flier->mVelX * side > 0 && hungRight(*flier, 40)))
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (flier && mCalls < 3 && mCallFrames < 600)
        {
            mCalls++;
            mDash = 7;
            mCallFrames = 0;
            mHung = 0;
            bot.Log("called to the flying Slig at " + std::to_string(flier->mX) + "," + std::to_string(flier->mY) + ": it stops to listen");
            return TaskStep::Do(Prim::Wait(3, Btn::eSpeak1));
        }
        mDash = 1;
    }
    if (mDash == 7)
    {
        const FlierAt* flier = flierHere();
        mHung = flier && flier->mVelX == 0 && flier->mVelY == 0 ? mHung + 1 : 0;
        mCallFrames++;
        if (flier && mHung >= 3 && hungRight(*flier, 0))
        {
            bot.Log("the flying Slig hangs at " + std::to_string(flier->mX) + "," + std::to_string(flier->mY) + ": to the well, where it comes the long way round");
            mDash = 1;
        }
        else if (!flier || (mHung == 0 && mCallFrames > 40))
        {
            // (not stopped where it had to be, and on its round again: called once more)
            mDash = 6;
            mCallFrames = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        else
        {
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    if (mDash == 1)
    {
        if (!mGo || mCallSpot >= 0)
        {
            const s32 well = mDashWell;
            mCallSpot = -1;
            mGo = std::make_unique<GoToTask>("to the well", [well](s32 n)
                                             { return n == well; });
            mGo->SetHurry(true);
        }
        const TaskStep step = mGo->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return TaskStep::Failed("not to the well: " + step.mWhy, step);
        }
        mDash = 8;
        mAtWell = 0;
    }
    if (mDash == 8)
    {
        // In "just as the flying Slig lobs a grenade" (the walkthrough): he can't be hurt from the jump in on,
        // and stands in the well's mouth for some 30 frames of it, the grenade 17 in the air. In before it is
        // thrown he is out of the well and off, and the flying Slig after him, by the time the mine goes off.
        bool thrown = false;
        for (const RockAt& rock : bot.GetWorld().mRocksFlying)
        {
            thrown = thrown || (std::abs(rock.mX - abe.mX) <= 250 && std::abs(rock.mY - abe.mY) <= 150);
        }
        if (!thrown && flierHere() && ++mAtWell < 200)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        mDash = 2;
    }
    if (mDash == 2)
    {
        mDash = 3;
        mDashFrames = 0;
        mDashPresses++;
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    if (mDash == 3)
    {
        const NavNode& well = nav.Nodes()[mDashWell];
        const bool out = abe.mOnGround && abe.Settled() && std::abs(abe.mX - well.mX) > NavGraph::GridStep(well.mHalf);
        if (!out && ++mDashFrames < 200)
        {
            // (still stood at it: the press did not take)
            if (mDashFrames > 12 && abe.mMove == Move::eIdle && bot.AbeNode() == mDashWell && mDashPresses < 4)
            {
                mDash = 2;
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        mDash = 4;
        mUse = std::make_unique<UseTask>(mDashEntity, 1);
        bot.Log("out of the well at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": now " + mUse->Name());
    }
    if (mDash == 4)
    {
        const TaskStep step = mUse->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        bot.FlierDash(true);
        return step.mKind == TaskStep::Kind::eFailed ? TaskStep::Failed(step) : TaskStep::Done();
    }
    // (clear for a little while, not for a frame: it turns round at the ends of its track)
    mClear = bot.FlierThreat() ? 0 : mClear + 1;
    mFrames += 10;
    // (AE, saving them: 2000 frames, some two rounds of it, and never clear for the way on after the next thing: that
    // thing is given up on from here for another order, or the second time only it is minded (Bot::FlierStuck). The
    // Mines' path 6: WorkWheel#6006 at 1812,880, with the way on to WorkWheel#2006 40 cells along its track; hidden at
    // 1287,880 for 280,000 frames.)
    if (mFrames == 2000 && mClear == 0 && bot.IsAe() && bot.SavesMudokons() && bot.FlierWayOn() && bot.FlierStuck())
    {
        return TaskStep::Failed("the way on after the next thing is never clear of the flying Slig");
    }
    // It is on his screen and stays there (its track is all on it): 300 frames of that, and the next thing to do
    // is on this screen with a well on its floor not six cells from it. The Barracks' path 14 (the bombing
    // range): the lever at 1612,1240, the well at 1562 that throws him out at 1712, and the flying Slig that
    // goes round over them. It takes some 25 frames from seeing him to its first grenade, which is 17 in the
    // air and comes down 93 in front of it: he is in the well by then, and out of it has until the next.
    if (mClear == 0 && mFrames >= 300 && mFrames % 50 == 0 && bot.AbeNode() >= 0)
    {
        const s32 thing = bot.PlanNode();
        const Entity* entity = bot.GetWorld().Find(bot.PlanEntity());
        s32 best = -1;
        s32 bestOut = -1;
        for (const NavEdge& e : nav.Edges())
        {
            if (thing < 0 || !entity || e.mKind != EdgeKind::eWell)
            {
                continue;
            }
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            const NavNode& at = nav.Nodes()[thing];
            s32 sw = 0;
            s32 value = 0;
            if (from.mLine != at.mLine || to.mLine != at.mLine || std::abs(from.mX - at.mX) > 6 * NavGraph::GridStep(at.mHalf) || nav.CameraOf(at.mX, at.mY - 5) != nav.CameraOf(abe.mX, abe.mY - 5) ||
                (nav.Condition(e, &sw, &value) && bot.GetWorld().Switch(sw) != value))
            {
                continue;
            }
            best = e.mFrom;
            bestOut = e.mTo;
        }
        std::vector<s32> way;
        if (best >= 0 && nav.FindPath(bot.AbeNode(), best, bot.EdgeCostFn(), way))
        {
            mDash = 5;
            mDashWell = best;
            mDashOut = bestOut;
            mDashEntity = entity->mId;
            // (first to the last cell of the way that is out of sight: the call holds it some 90 frames, and
            // from the far end of the shadow the way down is longer than that)
            s32 spot = bot.AbeNode();
            for (std::size_t k = 0; k < way.size() && nav.Nodes()[nav.Edges()[way[k]].mTo].mHidden && nav.Nodes()[nav.Edges()[way[k]].mTo].mY == nav.Nodes()[spot].mY; k++)
            {
                spot = nav.Edges()[way[k]].mTo;
            }
            mCallSpot = spot;
            mGo = std::make_unique<GoToTask>("to the edge of the shadow", [spot](s32 n)
                                             { return n == spot; });
            bot.Log("the flying Slig never leaves this screen: called to from " + std::to_string(nav.Nodes()[spot].mX) + "," + std::to_string(nav.Nodes()[spot].mY) + ", then out at a run to the well at " + std::to_string(nav.Nodes()[best].mX) + "," + std::to_string(nav.Nodes()[best].mY) + ", and from where it throws him out to the thing to do");
            return Next(bot, "");
        }
    }
    if (mClear >= 3)
    {
        bot.Log("the flying Slig has gone by after " + std::to_string(mFrames) + " frames");
        return TaskStep::Done();
    }
    if (mFrames % 500 == 0)
    {
        bot.Log("still out of the flying Slig's sight: " + bot.FlierWhy());
    }
    if (mFrames > 4000)
    {
        return TaskStep::Failed("the flying Slig never went by");
    }
    return TaskStep::Do(Prim::Wait(10));
}

} // namespace BotAe
