#include <cmath>
#include "../TaskBase.hpp"
#include "../Items/BlowMine.hpp"
#include "MeatDash.hpp"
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

MeatDashTask::~MeatDashTask() = default;

TaskStep MeatDashTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    if (mUp < 0 || mUp >= static_cast<s32>(nav.Edges().size()) || mAt < 0 || mAt >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Failed("no such cells");
    }
    const NavEdge& up = nav.Edges()[mUp];
    const NavNode& foot = nav.Nodes()[up.mFrom];
    const NavNode& top = nav.Nodes()[up.mTo];
    const ThrowSpot::Kind kind = static_cast<ThrowSpot::Kind>(mThrow / 2);
    const bool faceLeft = (mThrow & 1) != 0;
    if (mPhase == 0)
    {
        if (world.mRocks <= 0)
        {
            return TaskStep::Failed("no meat");
        }
        if (bot.AbeNode() != mAt)
        {
            if (!mGo)
            {
                mGo = GoToNode(mAt);
            }
            TaskStep step;
            if (!RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (step.mKind == TaskStep::Kind::eFailed || bot.AbeNode() != mAt)
            {
                return TaskStep::Failed("not at the cell the meat is thrown from");
            }
        }
        if (abe.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Face(faceLeft));
        }
        // (stood up: thrown crouched, it goes a cell or two. Measured, from 2488,1760 in the Paramonian Temple's path 4.)
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp, 12));
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        // (it comes to hand over a few frames, and goes when a direction is held as well, as MeatCornerTask's)
        mPhase = 1;
        bot.Log("meat over to the Paramites by " + std::to_string(foot.mX) + " from " + std::to_string(abe.mX) + ", throw " + std::to_string(static_cast<s32>(kind)));
        return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
    }
    if (mPhase == 1)
    {
        mPhase = 2;
        mWaits = 0;
        return TaskStep::Do(Prim::Wait(6, Btn::eThrow | BlowMineTask::AimBits(kind, abe.mFacingLeft)));
    }
    if (mPhase == 2)
    {
        // (the throw played out)
        if (abe.mMove != Move::eIdle && ++mWaits < 60)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        // At a run to the hoist's foot, let go to slide to a stop there, and up held as he stands (Pilot's slide, as
        // RollBallTask's)
        mPhase = 3;
        mWaits = 0;
        bot.Log("at a run to " + std::to_string(foot.mX) + " and up the hoist as they eat");
        Prim run = Prim::MoveTo(foot.mX, Gait::eRun);
        run.mSlide = true;
        run.mAfter = Btn::eUp;
        return TaskStep::Do(run);
    }
    if (abe.mY <= top.mY + 5 && abe.Settled() && abe.mMove != Move::eHang)
    {
        return TaskStep::Done();
    }
    if (abe.mMove == Move::eHang)
    {
        // (hung from the ledge: up again to climb onto it)
        return TaskStep::Do(Prim::Press(Btn::eUp, 12));
    }
    if (abe.mY > foot.mY - 5 && abe.Settled() && ++mWaits > 4)
    {
        // (stood at its foot without going up: up again)
        mWaits = 0;
        return TaskStep::Do(Prim::Press(Btn::eUp, 12));
    }
    if (++mWaits > 200)
    {
        return TaskStep::Failed("not up the hoist");
    }
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace Bot
