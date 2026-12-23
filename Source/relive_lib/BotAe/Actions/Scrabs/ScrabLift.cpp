#include <cmath>
#include "../TaskBase.hpp"
#include "ScrabLift.hpp"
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

ScrabLiftTask::~ScrabLiftTask() = default;

TaskStep ScrabLiftTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity* lever = world.Find(mLever);
    if (!lever || mCell < 0)
    {
        return TaskStep::Failed("no such lever");
    }
    const NavNode& cell = nav.Nodes()[mCell];
    // (the lift at the Scrab's stop: a lift whose platform takes in that cell, at its height)
    bool there = false;
    for (const LiftAt& lift : world.mLifts)
    {
        there = there || (cell.mX >= lift.mX1 - 4 && cell.mX <= lift.mX2 + 4 && std::abs(lift.mY - cell.mY) <= 8);
    }
    bool scrabOn = false;
    // (on it for a while yet: standing or turning, or walking with most of the platform before it. Pulled as it walked
    // over it, the Scrabanian Temple's door 6, it walked off the lift going up and was still below.)
    bool scrabStays = false;
    bool scrabNear = false;
    for (const ScrabAt& scrab : world.mScrabs)
    {
        const bool on = !scrab.mPossessed && std::abs(scrab.mX - cell.mX) <= 40 && std::abs(scrab.mY - cell.mY) <= 30;
        scrabOn = scrabOn || on;
        const s32 ahead = scrab.mFacesLeft ? scrab.mX - (cell.mX - 37) : (cell.mX + 37) - scrab.mX;
        scrabStays = scrabStays || (on && (scrab.mMotion == 101 || scrab.mMotion == 104 || ahead >= 50));
        scrabNear = scrabNear || (!scrab.mPossessed && std::abs(scrab.mY - cell.mY) <= 30 && std::abs(scrab.mX - cell.mX) <= 600);
    }
    if (mLure && mPhase == 0 && scrabOn && !scrabStays && mRounds == 0)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // (none on it yet: at the lever, waited for one to step on it, Domain's AoScrabLifts. The Scrabanian Temple's door 6.)
    if (mLure && mPhase == 0 && !scrabOn && mRounds == 0)
    {
        const s32 use = Domain::UseNode(nav, *lever, nullptr);
        if (use < 0)
        {
            return TaskStep::Failed("no cell to use the lever from");
        }
        if (bot.AbeNode() != use && mLurePhase == 0)
        {
            if (!mGo)
            {
                mGo = GoToNode(use);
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
        }
        if (mLurePhase == 0)
        {
            mGo.reset();
        }
        if (++mWaits > 4000)
        {
            return TaskStep::Failed("no Scrab stepped on the lift");
        }
        // (none coming: out onto its screen to be seen, and back at a run, Abe's way up out of its reach. "Head right to
        // get the attention of the Scrab then run left and jump to the safety of the ledge.")
        bool near = false;
        for (const ScrabAt& scrab : world.mScrabs)
        {
            near = near || (!scrab.mPossessed && std::abs(scrab.mY - cell.mY) <= 30 && std::abs(scrab.mX - cell.mX) <= 300);
        }
        if (!near && mWaits > 150 && mLures < 3)
        {
            const Entity* far = nullptr;
            for (const Entity& en : world.mEntities)
            {
                if (en.mKind == EntityKind::eScrab && !en.mGone && en.mHalf == cell.mHalf && std::abs(en.mY2 - 10 - cell.mY) <= 30 &&
                    (!far || std::abs(en.CentreX() - cell.mX) < std::abs(far->CentreX() - cell.mX)))
                {
                    far = &en;
                }
            }
            const s32 at = far ? nav.NodeAt(far->CentreX(), far->mY2 - 10, far->mHalf, 30) : -1;
            std::vector<s32> walk;
            const NavGraph::EdgeCost walkOnly = [&nav](const NavEdge& e) -> s32
            {
                return e.mKind == EdgeKind::eWalk && !nav.Nodes()[e.mFrom].mRide ? e.mCost : -1;
            };
            if (at >= 0 && nav.FindPath(mCell, at, walkOnly, walk))
            {
                const s32 cam = nav.CameraOf(nav.Nodes()[at].mX, nav.Nodes()[at].mY - 5);
                for (const s32 e : walk)
                {
                    const NavNode& n = nav.Nodes()[nav.Edges()[e].mTo];
                    if (nav.CameraOf(n.mX, n.mY - 5) == cam)
                    {
                        mLureAt = nav.Edges()[e].mTo;
                        break;
                    }
                }
            }
            if (mLureAt >= 0)
            {
                mLures++;
                bot.Log("out to " + std::to_string(nav.Nodes()[mLureAt].mX) + " for the Scrab to see him, and back to the lever at a run");
                // (out walking: run there he slid on past the screen's first cell turning back, 4336 to 4434, and the
                // Scrab had him)
                mGo = GoToNode(mLureAt);
                mGo->SetPastScrabs(true);
                mLurePhase = 1;
                mWaits = 0;
            }
        }
        if (mLurePhase > 0)
        {
            // (out far enough once he is on its screen: walked on to the cell itself, he went past it and back, 4386
            // to 4336, slowly, and it had him)
            const AbeState& abe = bot.Abe();
            const bool seen = mLurePhase == 1 && mLureAt >= 0 && abe.mOnGround &&
                              nav.CameraOf(abe.mX, abe.mY - 5) == nav.CameraOf(nav.Nodes()[mLureAt].mX, nav.Nodes()[mLureAt].mY - 5);
            TaskStep step;
            if (!seen && !RunGo(mGo, bot, lastFailed, step))
            {
                return step;
            }
            if (!seen && step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            if (mLurePhase == 1)
            {
                mLurePhase = 2;
                mGo = GoToNode(use);
                mGo->SetHurry(true);
                mGo->SetPastScrabs(true);
                return TaskStep::Do(Prim::Wait(1));
            }
            mLurePhase = 0;
            mLureAt = -1;
            mGo.reset();
        }
        if (mWaits % 300 == 1)
        {
            bot.Log("at the lever, waiting for the Scrab to step on the lift at " + std::to_string(cell.mX) + "," + std::to_string(cell.mY));
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    if (mPhase == 0 && mWaits > 0 && mRounds == 0)
    {
        mWaits = 0;
    }
    if (mPhase == 0 || mPhase == 2)
    {
        if (!mUse)
        {
            mUse = std::make_unique<UseTask>(mLever, world.Switch(lever->mSwitch) ? 0 : 1);
        }
        const TaskStep step = mUse->Next(bot, lastFailed);
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return step;
        }
        mUse.reset();
        mPhase++;
        mWaits = 0;
        return TaskStep::Do(Prim::Wait(2));
    }
    if (++mWaits > 900)
    {
        return TaskStep::Failed("the lift didn't move");
    }
    if (mPhase == 1)
    {
        if (there)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        // (on down a while, for the Scrab to be gone with it)
        if (mWaits < 60)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        mPhase = 2;
        return TaskStep::Do(Prim::Wait(2));
    }
    if (!there)
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    if (scrabOn && ++mRounds < 3)
    {
        bot.Log("the Scrab is still on the lift: down with it again");
        mPhase = 0;
        return TaskStep::Do(Prim::Wait(2));
    }
    // (back empty with the Scrab still about on the floor below: it got off on the way. Waited for again.)
    if (mLure && !scrabOn && scrabNear && mAgain < 4)
    {
        mAgain++;
        bot.Log("the lift is back and the Scrab is still below: again");
        mPhase = 0;
        mRounds = 0;
        mWaits = 0;
        mLures = 0;
        return TaskStep::Do(Prim::Wait(2));
    }
    return scrabOn ? TaskStep::Failed("the Scrab stays on the lift") : TaskStep::Done();
}

} // namespace BotAe
