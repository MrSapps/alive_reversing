#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
#include "../../Use/Use.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Calling.hpp"

namespace BotAe {

// Called over an edge: waits for it, faces it, and tells it to step off.
std::optional<TaskStep> RescueTask::TellItToStepOffTheEdge(Rescuing& r, Calling& calling)
{
    Stepping& stepping = *calling.mStepping;
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;
    const Entity*& mud = r.mMud;
    const AbeState& abe = *r.mAbe;
    const NavGraph& g = *stepping.mG;

    if (mDropEdge >= 0)
    {
        TaskStep go;
        if (!RunGo(mDropGo, bot, lastFailed, go))
        {
            return go;
        }
        if (go.mKind == TaskStep::Kind::eFailed || (bot.AbeNode() != mDropCall && abe.Settled()))
        {
            bot.Log("(to call Mudokon#" + std::to_string(mMud) + " off its floor's end: " + (go.mKind == TaskStep::Kind::eFailed ? go.mWhy : std::string("not at the cell")) + ")");
            mDropEdge = -1;
            return mDropGoes > 3 ? Next(bot, "") : TaskStep::Do(Prim::Wait(1));
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        // (at its x, as it comes on to him at the end: left facing the way he does, back at where it came from)
        const bool faceLeft = mud->mLiveX < abe.mX;
        if (mud->mLiveX != abe.mX && abe.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Face(faceLeft));
        }
        // (once it stands at the end: not while it still walks there. Called from the end itself, wherever it stood
        // still near him: it stops two cells short of him, and a "Follow me" takes it a step on)
        const NavNode& end = g.Nodes()[g.Edges()[mDropEdge].mFrom];
        const s32 near = (mDropCall == g.Edges()[mDropEdge].mFrom ? 3 : 1) * NavGraph::GridStep(mud->mHalf);
        const bool atEnd = std::abs(mud->mLiveX - end.mX) <= near && std::abs(mud->mLiveY - end.mY) <= 10 && mud->mLiveX == mDropMudX;
        mDropMudX = mud->mLiveX;
        if (!atEnd && mDropWaits < 300)
        {
            mDropWaits += 4;
            return TaskStep::Do(Prim::Wait(4));
        }
        if (static_cast<s32>(abe.mFrame) - mDropAt < 70)
        {
            return TaskStep::Do(Prim::Wait(4));
        }
        // (not down into a drill or saw that runs over its way down or where it lands: it steps off some 40 frames on
        // (Brain_10's sub-state 10, its "Okay", then the step), and stands where it lands, two cells from his x. Said
        // as that is clear for a while; RuptureFarms' path 16, the saw of 3573..3595 over the landing of 9008's drop.)
        const NavNode& land = g.Nodes()[g.Edges()[mDropEdge].mTo];
        bool swept = false;
        for (const SweepAt& sweep : bot.GetWorld().mSweeps)
        {
            swept = swept || (sweep.mHalf == mud->mHalf && DropSwept(sweep, end.mX, end.mY, land.mX, land.mY, mud->mHalf));
        }
        if (swept)
        {
            if ((mDropSweepWaits += 4) <= 600)
            {
                return TaskStep::Do(Prim::Wait(4));
            }
            bot.Log("(Mudokon#" + std::to_string(mMud) + "'s way off its floor's end at " + std::to_string(end.mX) + " goes down into a drill that is never out of the way long enough)");
            mDropGoes = 99;
            mDropEdge = -1;
            return TaskStep::Do(Prim::Wait(1));
        }
        mDropSweepWaits = 0;
        mDropAt = static_cast<s32>(abe.mFrame);
        mDropCalls++;
        mDropWaits = 0;
        bot.Log("follow me: Mudokon#" + std::to_string(mMud) + " stands at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) + (mud->mFollowing ? "" : " (not following)") + ", to step off its floor's end onto the screen below");
        return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
    }
    return std::nullopt;
}

} // namespace BotAe
