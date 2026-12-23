#include <cmath>
#include "../TaskBase.hpp"
#include "SligRollPast.hpp"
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

TaskStep SligRollPastTask::Next(Bot& bot, const std::string& lastFailed)
{
    const AbeState& abe = bot.Abe();
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const Entity* slig = world.Find(mSlig);
    if (!slig || mEdge < 0 || mEdge >= static_cast<s32>(nav.Edges().size()) || mTo < 0 || mTo >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Failed("no such Slig or cell");
    }
    if (++mSteps > 60)
    {
        return TaskStep::Failed("too many steps", FailWhy::eTooManySteps);
    }
    if (!lastFailed.empty() && mPhase > 0)
    {
        return TaskStep::Failed(lastFailed);
    }
    const NavEdge& edge = nav.Edges()[mEdge];
    const NavNode& to = nav.Nodes()[mTo];
    const s32 sx = slig->CentreX();
    const s32 sy = slig->mY2;
    if (abe.mOnGround && abe.Settled() && std::abs(abe.mY - to.mY) <= 10 && std::abs(abe.mX - to.mX) <= 12)
    {
        return TaskStep::Done();
    }
    if (!mOut)
    {
        const NavNode& top = nav.Nodes()[edge.mFrom];
        if (mPhase == 0)
        {
            // (made already, it is not where and how the map has it: what was measured does not hold)
            if (slig->mLive)
            {
                return TaskStep::Failed("Slig#" + std::to_string(mSlig) + " is about already");
            }
            if (std::abs(abe.mY - top.mY) > 10 || std::abs(abe.mX - top.mX) > 12 || !abe.mOnGround)
            {
                return TaskStep::Failed("not at the top of the drop");
            }
            // (it gets two shots of its three in: at full health only. AE heals him all at once a while after a hurt.)
            if (abe.mHealthFp < 0x10000)
            {
                if ((mRest += 10) > 900)
                {
                    return TaskStep::Failed("never healed");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(10));
            }
            mPhase = 1;
            bot.Log("off the ledge in front of Slig#" + std::to_string(mSlig) + " at " + std::to_string(sx) + "," + std::to_string(sy) + ", to roll past it to " + std::to_string(to.mX) + "," + std::to_string(to.mY));
            return TaskStep::Do(Prim::WalkOff(edge.mLeft));
        }
        if (!abe.mOnGround || std::abs(abe.mY - sy) > 10)
        {
            return TaskStep::Failed("not down on the Slig's floor");
        }
        // (crouched, turned crouched, and the roll: a turn stood up and a walk is shot down at once, Bullet's knockback)
        const bool left = to.mX < abe.mX;
        if (abe.mMove != Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eDown));
        }
        if (abe.mFacingLeft != left)
        {
            return TaskStep::Do(Prim::Press(left ? Btn::eLeft : Btn::eRight));
        }
        return TaskStep::Do(Prim::MoveTo(to.mX, Gait::eRoll));
    }
    // Out
    const NavNode& foot = nav.Nodes()[edge.mFrom];
    const s32 cam = nav.CameraOf(sx, sy - 5);
    if (mPhase == 0)
    {
        const NavNode& from = nav.Nodes()[mFrom];
        if (slig->mLive || nav.CameraOf(abe.mX, abe.mY - 5) == cam)
        {
            return TaskStep::Failed("Slig#" + std::to_string(mSlig) + " is about already");
        }
        if (std::abs(abe.mY - from.mY) > 10 || std::abs(abe.mX - from.mX) > 12 || !abe.mOnGround)
        {
            return TaskStep::Failed("not at the cell to roll in from");
        }
        mPhase = 1;
        bot.Log("rolling in behind Slig#" + std::to_string(mSlig) + " at " + std::to_string(sx) + "," + std::to_string(sy) + ", to go past it up the hoist at " + std::to_string(foot.mX) + "," + std::to_string(foot.mY));
        return TaskStep::Do(Prim::MoveTo(nav.Nodes()[mWait].mX, Gait::eRoll));
    }
    if (mPhase == 1)
    {
        // (stopped in the first cell of its screen: it is made now; a few frames for it to settle)
        if (std::abs(abe.mX - nav.Nodes()[mWait].mX) > 12 || std::abs(abe.mY - sy) > 10)
        {
            return TaskStep::Failed("not at the cell to wait in");
        }
        mPhase = 2;
        mRest = static_cast<s32>(abe.mFrame);
        return TaskStep::Do(Prim::Wait(2));
    }
    if (mPhase == 2)
    {
        // (counted in game frames: a wait's frames run on through the screen's load. Measured: on 1 frame after the stop
        // it shot him; 5 to 70 after, it never did. After a 10 frame wait, 4 game frames with the screen loading, it shot.)
        if (static_cast<s32>(abe.mFrame) - mRest < 20)
        {
            mSteps--;
            return TaskStep::Do(Prim::Wait(2));
        }
        mPhase = 3;
        return TaskStep::Do(Prim::MoveTo(foot.mX, Gait::eRoll));
    }
    // At the foot of the hoist: stood up, and up it (it waits before it shoots at him there)
    if (std::abs(abe.mX - foot.mX) > 12)
    {
        return TaskStep::Failed("not at the foot of the hoist");
    }
    return TaskStep::Do(Prim::Press(Btn::eUp, 30));
}

} // namespace BotAe
