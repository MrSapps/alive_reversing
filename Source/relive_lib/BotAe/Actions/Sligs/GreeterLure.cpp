#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "GreeterLure.hpp"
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

GreeterLureTask::~GreeterLureTask() = default;

TaskStep GreeterLureTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const World& world = bot.GetWorld();
    const Entity* greeter = world.Find(mGreeter);
    if (!greeter || greeter->mGone)
    {
        if (abe.mMove == Move::eHang)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp, 12));
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        bot.Log("Greeter#" + std::to_string(mGreeter) + " is gone");
        return TaskStep::Done();
    }
    if (mLedge < 0 || mLedge >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Failed("no ledge");
    }
    const NavNode& ledge = nav.Nodes()[mLedge];
    // (is the beam on him: the laser's box about his x)
    bool beamOn = false;
    for (const BeamAt& beam : world.mBeams)
    {
        beamOn = beamOn || (beam.mHalf == abe.mHalfScale && abe.mX >= beam.mX1 - 6 && abe.mX <= beam.mX2 + 6);
    }
    if (abe.mMove == Move::eHang)
    {
        if (!mHung)
        {
            mHung = true;
            mWaits = 0;
            bot.Log("hangs over the UXB at " + std::to_string(mUxbX) + " till Greeter#" + std::to_string(mGreeter) + "'s beam is on him");
        }
        if (beamOn || ++mWaits > 1500)
        {
            bot.Log(beamOn ? "the beam is on him: up, and the Greeter comes after him" : "no beam on him: up");
            mAfter = 0;
            return TaskStep::Do(Prim::Press(Btn::eUp, 12));
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mHung)
    {
        // Up again: the Greeter comes, onto the bomb
        if (!abe.Settled() || ++mAfter < 150)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        mHung = false;
    }
    if (bot.AbeNode() != mLedge)
    {
        TaskStep step;
        if (!mGo)
        {
            const s32 at = mLedge;
            mGo = std::make_unique<GoToTask>("to the ledge over the UXB", [at](s32 n)
                                             { return n == at; });
        }
        if (!RunGo(mGo, bot, lastFailed, step) || step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // Down to hang from the ledge (down at the top of a hoist), from standing: crouched, down again is no hang. Pressed
    // only for a moment: held on into the hang, it lets go of the ledge onto the bomb.
    (void) ledge;
    if (abe.mMove == Move::eCrouch)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp, 12));
    }
    // (not with the Greeter by the bomb already: hung there in its reach (60 from it) as it came by, he was zapped)
    for (const BeamAt& beam : world.mBeams)
    {
        if (std::abs((beam.mX1 + beam.mX2) / 2 - mUxbX) < 120 && ++mWaits < 2000)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    // (a press that doesn't get him hung, and he's asked again: counted only when he isn't hung after it)
    if (++mHangs > 40)
    {
        return TaskStep::Failed("the Greeter never came onto the UXB");
    }
    return TaskStep::Do(Prim::Press(Btn::eDown, 3));
}

} // namespace BotAe
