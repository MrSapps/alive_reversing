#include <cmath>
#include "../TaskBase.hpp"
#include "../Sligs/ClearSlig.hpp"
#include "DoorDraw.hpp"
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

TaskStep DoorDrawTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (mEdge < 0 || mEdge >= static_cast<s32>(nav.Edges().size()))
    {
        return TaskStep::Failed("no such door");
    }
    const NavEdge& door = nav.Edges()[static_cast<std::size_t>(mEdge)];
    const NavNode& out = nav.Nodes()[door.mFrom];
    const NavNode& in = nav.Nodes()[door.mTo];
    const s32 cam = nav.CameraOf(in.mX, in.mY - 5);
    // (the one taken over: its run, till it is gone)
    if (mTake)
    {
        const TaskStep step = mTake->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        bot.Log(step.mKind == TaskStep::Kind::eDone ? std::string("the Slig drawn to the door is gone") : "the Slig drawn to the door was not taken over: " + step.mWhy);
        mTake.reset();
        mPhase = 0;
        mFrames = 0;
        mRounds++;
        return TaskStep::Do(Prim::Wait(2));
    }
    const Entity* first = nullptr;
    for (const u32 id : mSligs)
    {
        const Entity* e = world.Find(id);
        if (e && !e->mGone && !first)
        {
            first = e;
        }
    }
    if (!first)
    {
        return TaskStep::Done();
    }
    if (mRounds >= 3)
    {
        return TaskStep::Failed("the Sligs drawn to the door are still about after three goes");
    }
    // (one of them after him on the door's screen, on their floor)
    const SligAt* here = nullptr;
    const SligAt* near = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (s.mPossessed || std::find(mSligs.begin(), mSligs.end(), s.mId) == mSligs.end() || s.mHalf != in.mHalf || std::abs(s.mY - in.mY) > 30)
        {
            continue;
        }
        if (nav.CameraOf(s.mX, s.mY - 5) == cam)
        {
            here = &s;
        }
        // (and one that has seen him: near, and facing him. One that faces away walks on and never comes.)
        if (std::abs(s.mX - abe.mX) <= 300 && s.mFacingLeft == (abe.mX < s.mX))
        {
            near = &s;
        }
    }
    const auto atNode = [&abe](const NavNode& n)
    {
        return abe.mHalfScale == n.mHalf && std::abs(abe.mX - n.mX) <= 12 && std::abs(abe.mY - n.mY) <= 10 && abe.mOnGround && abe.Settled();
    };
    if (mPhase == 0)
    {
        if (!atNode(out))
        {
            return TaskStep::Failed("not at the door");
        }
        mFrames = 0;
        if (here)
        {
            mPhase = 6;
            return TaskStep::Do(Prim::Wait(2));
        }
        bot.Log("through the door at " + std::to_string(out.mX) + "," + std::to_string(out.mY) + " to draw the Sligs of its far side to it, go " + std::to_string(mRounds + 1));
        mPhase = 1;
        return TaskStep::Do(Prim::Press(Btn::eUp, 40));
    }
    if (mPhase == 1)
    {
        if (!atNode(in))
        {
            if ((mFrames += 2) > 200)
            {
                return TaskStep::Failed("not through the door");
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        // (the last cell of their floor on the door's screen towards them)
        const s32 sx = first->mLive ? first->mLiveX : first->CentreX();
        const s32 dir = sx < in.mX ? -1 : 1;
        s32 edge = door.mTo;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            if (c.mLine == in.mLine && !c.mHazard && nav.CameraOf(c.mX, c.mY - 5) == cam && (c.mX - nav.Nodes()[edge].mX) * dir > 0)
            {
                edge = static_cast<s32>(n);
            }
        }
        mPhase = 2;
        return TaskStep::Do(Prim::MoveTo(nav.Nodes()[edge].mX, Gait::eRun));
    }
    if (mPhase == 2)
    {
        mPhase = 3;
        mFrames = 0;
        mSeenFor = 0;
        return TaskStep::Do(Prim::Wait(2));
    }
    if (mPhase == 3)
    {
        // (stood there till one of them has seen him: about 14 frames from when it is about)
        mFrames += 2;
        mSeenFor += near ? 2 : 0;
        if (mSeenFor < 16 && mFrames < 600)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        bot.Log(near ? "seen by the Slig at " + std::to_string(near->mX) + "," + std::to_string(near->mY) + ": back through the door" : std::string("no Slig came: back through the door"));
        mPhase = 4;
        return TaskStep::Do(Prim::MoveTo(in.mX, Gait::eRun));
    }
    if (mPhase == 4)
    {
        if (!atNode(in))
        {
            return TaskStep::Failed("not back at the door");
        }
        mPhase = 5;
        mFrames = 0;
        return TaskStep::Do(Prim::Press(Btn::eUp, 40));
    }
    if (mPhase == 5)
    {
        if (!atNode(out))
        {
            if ((mFrames += 2) > 200)
            {
                return TaskStep::Failed("not back through the door");
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        mPhase = 6;
        mFrames = 0;
    }
    // Waited for at the door's near end: the first that comes onto its screen taken over
    if (here)
    {
        bot.Log("Slig#" + std::to_string(here->mId) + " has come after him to " + std::to_string(here->mX) + "," + std::to_string(here->mY) + ": taken over from the door");
        mTake = ClearSligTask::Ambush();
        mTake->Taking(here->mId);
        // (the other of them shot first, walked to: off the door's screen it is not among the Sligs seen, and the ambush
        // alone, with nothing in sight to shoot, burst it at once)
        for (const u32 id : mSligs)
        {
            const Entity* other = world.Find(id);
            if (id != here->mId && other && !other->mGone)
            {
                mTake->ShootFirst(id + 1);
            }
        }
        return mTake->Next(bot, "");
    }
    mFrames += 6;
    if (mFrames > 600)
    {
        bot.Log("no Slig came after him to the door");
        mPhase = 0;
        mFrames = 0;
        mRounds++;
    }
    return TaskStep::Do(Prim::Wait(6));
}

} // namespace BotAe
