#include <cmath>
#include "../TaskBase.hpp"
#include "SlogPortalDash.hpp"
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

SlogPortalDashTask::~SlogPortalDashTask() = default;

TaskStep SlogPortalDashTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    if (++mFrames > 3000 || mPortalEdge < 0 || mHopEdge < 0 || mPortalEdge >= static_cast<s32>(nav.Edges().size()) || mHopEdge >= static_cast<s32>(nav.Edges().size()))
    {
        return TaskStep::Failed("the dash past the Slog took too long");
    }
    const NavEdge& hop = nav.Edges()[static_cast<std::size_t>(mHopEdge)];
    const NavEdge& pe = nav.Edges()[static_cast<std::size_t>(mPortalEdge)];
    const NavNode& lip = nav.Nodes()[static_cast<std::size_t>(hop.mFrom)];
    const NavNode& land = nav.Nodes()[static_cast<std::size_t>(hop.mTo)];
    const NavFeature& portal = nav.Input().mFeatures[static_cast<std::size_t>(pe.mFeature)];
    const s32 featureX = (portal.mX1 + portal.mX2) / 2;
    const bool left = featureX < land.mX;
    const s32 dirBit = left ? Btn::eLeft : Btn::eRight;
    const s32 at = bot.AbeNode();
    // (the Slog, where it is: the one nearest where the map put it)
    const Entity* slogE = world.Find(mSlog);
    const s32 slogX0 = slogE ? (slogE->mLive ? slogE->mLiveX : slogE->CentreX()) : land.mX;
    const SlogAt* slog = nullptr;
    for (const SlogAt& s : world.mSlogs)
    {
        if (std::abs(s.mY - land.mY) <= 30 && (!slog || std::abs(s.mX - slogX0) < std::abs(slog->mX - slogX0)))
        {
            slog = &s;
        }
    }
    bool open = false;
    for (const RockAt& p : world.mPortalsOpen)
    {
        if (std::abs(p.mX - featureX) <= 80 && std::abs(p.mY - portal.mY2) <= 120)
        {
            open = true;
            mPortalX = p.mX;
        }
    }
    // Past the landing: on the run, or in the air, or gone
    if (mPhase >= 4)
    {
        // (through the portal: the jump pressed and he is on another screen than the portal's. Not before: the Slog's floor runs on over
        // screen edges, the Stock Yards' path 4 from the landing on the screen of 2313 to the portal on the screen of 365)
        if (mPhase >= 6 && nav.CameraOf(abe.mX, abe.mY - 5) != nav.CameraOf(featureX, portal.mY2 - 5))
        {
            return TaskStep::Done();
        }
        if (mPhase == 4)
        {
            // (held through the landing: the stun is 2..4 frames, not 12..16)
            if (!abe.mOnGround || std::abs(abe.mY - land.mY) > 10)
            {
                return TaskStep::Do(Prim::Wait(1, Btn::eRun | static_cast<u32>(dirBit)));
            }
            if (abe.mFacingLeft != left || abe.mMove != Move::eRun)
            {
                if (++mSteady > 60)
                {
                    return TaskStep::Failed("did not get running toward the portal");
                }
                return TaskStep::Do(Prim::Wait(1, Btn::eRun | static_cast<u32>(dirBit)));
            }
            mPhase = 5;
            bot.Log("running toward the portal at " + std::to_string(mPortalX) + ": the jump from " + std::to_string((mPortalX != 0 ? mPortalX : featureX) + (left ? 1 : -1) * kTakeoffBefore));
        }
        if (mPhase == 5)
        {
            // (run held on from the landing, the jump pressed as he reaches the take-off: no run-up back, the run is on already)
            const s32 takeoff = (mPortalX != 0 ? mPortalX : featureX) + (left ? 1 : -1) * kTakeoffBefore;
            const s32 remaining = left ? abe.mX - takeoff : takeoff - abe.mX;
            if (remaining <= 3)
            {
                mPhase = 6;
                mSteady = 0;
                return TaskStep::Do(Prim::Press(Btn::eHop | Btn::eRun | static_cast<u32>(dirBit), 4));
            }
            return TaskStep::Do(Prim::Wait(1, Btn::eRun | static_cast<u32>(dirBit)));
        }
        if (!abe.Settled() && abe.mMove != Move::eRun)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (++mSteady > 400)
        {
            return TaskStep::Failed("missed the bird portal at " + std::to_string(mPortalX));
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mPhase == 0)
    {
        // (the far end of the ledge from the lip, as far as walks go on that line: where the Slog is to park, the farthest from the dash)
        if (mFar < 0 && mChant >= 0)
        {
            mFar = mChant;
        }
        if (mFar < 0)
        {
            std::vector<s32> open2{hop.mFrom};
            std::set<s32> seen{hop.mFrom};
            mFar = hop.mFrom;
            while (!open2.empty())
            {
                const s32 n = open2.back();
                open2.pop_back();
                const NavNode& from = nav.Nodes()[static_cast<std::size_t>(n)];
                if (std::abs(from.mX - land.mX) > std::abs(nav.Nodes()[static_cast<std::size_t>(mFar)].mX - land.mX))
                {
                    mFar = n;
                }
                for (s32 k = 0; k < from.mEdgeCount; k++)
                {
                    const NavEdge& e = nav.Edges()[static_cast<std::size_t>(from.mFirstEdge + k)];
                    if (e.mKind == EdgeKind::eWalk && nav.Nodes()[static_cast<std::size_t>(e.mTo)].mLine == lip.mLine && seen.insert(e.mTo).second)
                    {
                        open2.push_back(e.mTo);
                    }
                }
            }
        }
        if (at != mFar)
        {
            if (!mGo)
            {
                mGo = GoToNode(mFar);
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
            if (bot.AbeNode() != mFar)
            {
                return TaskStep::Failed("not at the far end of the ledge over the Slog's floor");
            }
        }
        mPhase = 1;
        mGo.reset();
        bot.Log("at the far end of the ledge at " + std::to_string(nav.Nodes()[static_cast<std::size_t>(mFar)].mX) + "," + std::to_string(nav.Nodes()[static_cast<std::size_t>(mFar)].mY) +
                ": the portal chanted open, the Slog waited for to park under him, then the hop from " + std::to_string(lip.mX) + " and a run into the portal");
    }
    if (mPhase == 1)
    {
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        if (abe.mFacingLeft != left)
        {
            return TaskStep::Do(Prim::Face(left));
        }
        if (!open)
        {
            if (++mChants > 40)
            {
                return TaskStep::Failed("the bird portal did not open", FailWhy::ePortalShut);
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        }
        mPhase = 2;
    }
    if (mPhase == 2)
    {
        // (parked: not moved for 10 frames, or given up after 150)
        const s32 x = slog ? slog->mX : mLastSlogX;
        mSteady = x == mLastSlogX ? mSteady + 1 : 0;
        mLastSlogX = x;
        // (and calm again: measured, 62 frames after the chant the Slog took no notice of him dropping onto its floor, 34 after it
        // was after him at once; the wait is from the chant's end)
        if (++mParkWaits < 220 && (mParkWaits < kCalmAfterChant || mSteady < 10))
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        bot.Log("the Slog parked at " + std::to_string(mLastSlogX) + " after " + std::to_string(mParkWaits) + " frames: to the lip");
        mPhase = mDrawDown >= 0 && mDrawUp >= 0 ? -1 : 3;
        mSteady = 0;
        mParkWaits = 0;
    }
    if (mPhase == -1)
    {
        // (the Slog drawn to the other perch: off the lip of this one in a running jump onto its floor, on at a run, and up in another onto the
        // other, run held through the landing; the Slog after him all the way)
        const NavEdge& down = nav.Edges()[static_cast<std::size_t>(mDrawDown)];
        const NavEdge& up = nav.Edges()[static_cast<std::size_t>(mDrawUp)];
        if (!abe.Settled() && abe.mMove != Move::eHang)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (abe.mMove == Move::eHang)
        {
            return TaskStep::Do(Prim::Wait(6, Btn::eUp));
        }
        if (mSteady++ == 0)
        {
            bot.Log("drawing the Slog: a running jump from " + std::to_string(nav.Nodes()[static_cast<std::size_t>(down.mFrom)].mX) + " and up from " + std::to_string(up.mX));
            Prim jump = Prim::RunJump(nav.Nodes()[static_cast<std::size_t>(down.mFrom)].mX, down.mLeft);
            jump.mX2 = up.mX;
            return TaskStep::Do(jump);
        }
        if (at == up.mTo || mSteady > 300)
        {
            mPhase = -2;
            mSteady = 0;
            mLastSlogX = -100000;
        }
        else
        {
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    if (mPhase == -2)
    {
        // (the Slog parked under him on the perch he is on now)
        const s32 x = slog ? slog->mX : mLastSlogX;
        mSteady = x == mLastSlogX ? mSteady + 1 : 0;
        mLastSlogX = x;
        // (under him, not where it stood still before it set off: it starts 9 frames after he lands)
        // (not come after 60 frames: it did not take him for its business. A chant from here, as from the ledge it woke from: it comes at once
        // and parks under him, and is let calm down again as after the first.)
        if (mParkWaits >= 60 && !mReChanted && std::abs(x - abe.mX) > 60 && abe.Settled())
        {
            mReChanted = true;
            mParkWaits = 0;
            bot.Log("the Slog did not come: a chant from here to draw it");
            return TaskStep::Do(Prim::Wait(30, Btn::eChant));
        }
        if (++mParkWaits < 200 && (mSteady < 10 || std::abs(x - abe.mX) > 60 || (mReChanted && mParkWaits < kCalmAfterChant)))
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        bot.Log("the Slog drawn to " + std::to_string(mLastSlogX) + " after " + std::to_string(mParkWaits) + " frames: to the lip");
        mPhase = 3;
        mSteady = 0;
    }
    if (mPhase == 3)
    {
        if (at != hop.mFrom)
        {
            if (!mGo)
            {
                mGo = GoToNode(hop.mFrom);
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
            if (bot.AbeNode() != hop.mFrom)
            {
                return TaskStep::Failed("not at the lip");
            }
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        if (abe.mFacingLeft != hop.mLeft)
        {
            return TaskStep::Do(Prim::Face(hop.mLeft));
        }
        mPhase = 4;
        mSteady = 0;
        bot.Log("down off the lip at " + std::to_string(lip.mX) + " onto the Slog's floor");
        // (the hop held 3 frames, then run and the way held on at once through the flight and the landing: the stun is 2..4 frames,
        // not 12..16, and he runs on as he lands. A Press waits for the hop to be done.)
        return TaskStep::Do(Prim::Wait(2, Btn::eHop));
    }
    return TaskStep::Failed("no phase");
}

} // namespace BotAe
