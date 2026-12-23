#include <cmath>
#include "../TaskBase.hpp"
#include "HangDrillSlig.hpp"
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

HangDrillSligTask::~HangDrillSligTask() = default;

TaskStep HangDrillSligTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (mHop < 0 || mHoist < 0 || static_cast<std::size_t>(mHop) >= nav.Edges().size() || static_cast<std::size_t>(mHoist) >= nav.Edges().size())
    {
        return TaskStep::Failed("no such edge");
    }
    const NavEdge& hop = nav.Edges()[static_cast<std::size_t>(mHop)];
    const NavEdge& up = nav.Edges()[static_cast<std::size_t>(mHoist)];
    const NavNode& land = nav.Nodes()[hop.mTo];
    const NavNode& ledge = nav.Nodes()[hop.mFrom];
    const bool hopLeft = land.mX < ledge.mX;
    // (the Slig: by its id, or the one awake where the map has it)
    const Entity* sligEntity = world.Find(mSlig);
    const SligAt* slig = nullptr;
    for (const SligAt& s : world.mSligs)
    {
        if (!s.mPossessed && !s.mAsleep && (s.mId == mSlig || (!slig && s.mId == 0 && sligEntity && s.mHalf == sligEntity->mHalf && std::abs(s.mY - land.mY) <= 30 && std::abs(s.mX - (sligEntity->mLive ? sligEntity->mLiveX : sligEntity->CentreX())) <= 40)))
        {
            slig = &s;
        }
    }
    // About to turn its back on him (he is on the hop's side of it, beyond where it lands): facing him, standing, with
    // that few frames left of its stand; or turning already
    const auto aboutToTurn = [&](s32 lead)
    {
        // (he is on the far side of where the hop lands: a hop to the left has him on its right, which it faces facing right)
        const bool facesHim = slig->mFacingLeft != hopLeft;
        return facesHim && ((slig->mMotion == 0 && slig->mIdleLeftNow > 0 && slig->mIdleLeftNow <= lead) || slig->mMotion == 5);
    };
    if (mPhase >= 2 && !slig)
    {
        if (mPhase >= 7)
        {
            bot.Log("the drill got the Slig");
            return TaskStep::Done();
        }
        return TaskStep::Failed("the Slig isn't about");
    }
    switch (mPhase)
    {
        case 0: // to the foot of the ledge
        {
            if (bot.AbeNode() != up.mFrom)
            {
                if (!mGo)
                {
                    mGo = GoToNode(up.mFrom);
                }
                TaskStep step;
                if (!RunGo(mGo, bot, lastFailed, step))
                {
                    return step;
                }
                if (step.mKind == TaskStep::Kind::eFailed || bot.AbeNode() != up.mFrom)
                {
                    return TaskStep::Failed("not at the foot of the ledge");
                }
            }
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (!slig)
            {
                return TaskStep::Failed("the Slig isn't about");
            }
            mPhase = 1;
            mWaits = 0;
            bot.Log("up to hang from the ledge at " + std::to_string(ledge.mX) + "," + std::to_string(ledge.mY) + " by the Slig at " + std::to_string(slig->mX));
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }

        case 1: // until he hangs there
            if (abe.mMove == Move::eHang)
            {
                mPhase = 2;
                mWaits = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (++mWaits > 90)
            {
                return TaskStep::Failed("didn't get to hang from the ledge");
            }
            return TaskStep::Do(Prim::Wait(1));

        case 2: // hung there until it is about to turn its back
            if (aboutToTurn(10))
            {
                bot.Log("up from the ledge as the Slig turns its back (" + std::to_string(slig->mIdleLeftNow) + " left, motion " + std::to_string(slig->mMotion) + ")");
                mPhase = 3;
                mWaits = 0;
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            if (++mWaits > 600)
            {
                return TaskStep::Failed("the Slig never turned its back");
            }
            return TaskStep::Do(Prim::Wait(1));

        case 3: // up, turned the hop's way, and the hop
            if (abe.mMove == Move::eIdle)
            {
                if (abe.mFacingLeft != hopLeft)
                {
                    return TaskStep::Do(Prim::Face(hopLeft));
                }
                mPhase = 4;
                mWaits = 0;
                return TaskStep::Do(Prim::Press(Btn::eHop));
            }
            if (++mWaits > 120)
            {
                return TaskStep::Failed("didn't get up onto the ledge");
            }
            return TaskStep::Do(Prim::Wait(1));

        case 4: // until he hangs from the end of its floor (or stands on it)
        {
            const bool there = std::abs(abe.mX - land.mX) <= 15 && std::abs(abe.mY - land.mY) <= 5;
            if (there && abe.mMove == Move::eHang)
            {
                bot.Log("hung from the end of the Slig's floor at " + std::to_string(abe.mX));
                mPhase = 5;
                mWaits = 0;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (there && abe.mMove == Move::eIdle)
            {
                // (stood on it: the lever at once)
                bot.Log("on the Slig's floor at " + std::to_string(abe.mX) + ": the lever at once");
                mPhase = 7;
                mWaits = 0;
                return TaskStep::Do(Prim::Press(Btn::eAction));
            }
            if (++mWaits > 90)
            {
                return TaskStep::Failed("the hop didn't get to the Slig's floor");
            }
            return TaskStep::Do(Prim::Wait(1));
        }

        case 5: // hung there until it is about to turn its back again
            if (aboutToTurn(2))
            {
                bot.Log("up onto the Slig's floor as it turns its back (" + std::to_string(slig->mIdleLeftNow) + " left, motion " + std::to_string(slig->mMotion) + ")");
                mPhase = 6;
                mWaits = 0;
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            if (++mWaits > 600)
            {
                return TaskStep::Failed("the Slig never turned its back");
            }
            return TaskStep::Do(Prim::Wait(1));

        case 6: // up, and the lever
            if (abe.mMove == Move::eIdle)
            {
                if (abe.mFacingLeft != hopLeft)
                {
                    return TaskStep::Do(Prim::Face(hopLeft));
                }
                bot.Log("the lever, the Slig at " + std::to_string(slig->mX) + " motion " + std::to_string(slig->mMotion));
                mPhase = 7;
                mWaits = 0;
                return TaskStep::Do(Prim::Press(Btn::eAction));
            }
            if (++mWaits > 120)
            {
                return TaskStep::Failed("didn't get up onto the Slig's floor");
            }
            return TaskStep::Do(Prim::Wait(1));

        default: // until the drill has got it
            if (++mWaits > 60)
            {
                return TaskStep::Failed("the drill missed the Slig");
            }
            return TaskStep::Do(Prim::Wait(1));
    }
}

} // namespace BotAe
