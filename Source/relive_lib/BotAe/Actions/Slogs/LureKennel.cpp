#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "LureKennel.hpp"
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

TaskStep LureKennelTask::Next(Bot& bot, const std::string& lastFailed)
{
    // As by hand (rf/exp/br_k8.txt): down off the ledge by its hoist, a walk into the zone as far as the cell the jump back
    // goes from, a turn there, run with jump within the first frames, and up from hanging. Left to GoToTask, the way down
    // was a jump off the ledge to 3462, deeper in, and the turn and run after it too late: the Slog had him at 3423 each time.
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (mTrigger < 0 || mLedge < 0 || mTrigger >= static_cast<s32>(nav.Nodes().size()) || mLedge >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Failed("no such cells");
    }
    const NavNode& t = nav.Nodes()[mTrigger];
    const NavNode& l = nav.Nodes()[mLedge];
    const bool left = l.mX < t.mX;
    const u32 dir = left ? Btn::eLeft : Btn::eRight;
    // (the zone's own danger let through on the way in: the kennel is what this is for)
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eDanger && f.mA == 1 && f.mSwitch > 1 && t.mX >= f.mX1 && t.mX <= f.mX2 && t.mY >= f.mY1 && t.mY <= f.mY2)
        {
            bot.LetDanger(f.mSwitch, abe.mFrame + 3);
        }
    }
    // (the cells to go to, in turn: under the ledge by its hoist down, then the trigger cell)
    const auto goTo = [&](s32 node, bool hurry) -> TaskStep
    {
        if (!mGo)
        {
            mGo = std::make_unique<GoToTask>(Name(), [node](s32 n)
                                             { return n == node; });
            mGo->SetHurry(hurry);
        }
        const TaskStep step = mGo->Next(bot, lastFailed);
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return step;
        }
        mGo.reset();
        return TaskStep::Do(Prim::Wait(1));
    };
    if (mPhase == 0)
    {
        s32 under = -1;
        for (const NavEdge& e : nav.Edges())
        {
            under = e.mFrom == mLedge && e.mKind == EdgeKind::eHoistDown ? e.mTo : under;
        }
        if (under < 0 || bot.AbeNode() == under)
        {
            mGo.reset();
            mPhase = 1;
        }
        else
        {
            return goTo(under, false);
        }
    }
    if (mPhase == 1)
    {
        // (the walk in held by hand, let go 23 short of the cell: he comes to a stand in it, as in br_k8 (let go at 3414, stood
        // at 3437). A GoToTask there turned him to face the Slog the zone let out and walked him on to 3462 into it.)
        const s32 toward = t.mX > abe.mX ? 1 : -1;
        const u32 walkDir = toward > 0 ? Btn::eRight : Btn::eLeft;
        if (abe.mMove == Move::eIdle && abe.Settled() && std::abs(abe.mX - t.mX) <= 6)
        {
            mPhase = 2;
            bot.Log("the kennel's zone walked into at " + std::to_string(t.mX) + ": back up to " + std::to_string(l.mX) + "," + std::to_string(l.mY) + " by a running jump at once");
        }
        else if ((t.mX - abe.mX) * toward > 23)
        {
            return TaskStep::Do(Prim::Wait(1, walkDir));
        }
        else
        {
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    if (mPhase == 2)
    {
        if (abe.mFacingLeft != left)
        {
            return TaskStep::Do(Prim::Face(left));
        }
        mPhase = 3;
        return TaskStep::Do(Prim::Wait(3, dir | Btn::eRun));
    }
    if (mPhase == 3)
    {
        mPhase = 4;
        return TaskStep::Do(Prim::Wait(2, dir | Btn::eRun | Btn::eHop));
    }
    // (hung from the ledge, or on it: up)
    if (bot.AbeNode() == mLedge && abe.Settled() && abe.mMove == Move::eIdle)
    {
        return TaskStep::Done();
    }
    if (abe.mMove == Move::eHang)
    {
        return TaskStep::Do(Prim::Wait(6, Btn::eUp));
    }
    if (!abe.mOnGround || !abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    return goTo(mLedge, true);
}

} // namespace BotAe
