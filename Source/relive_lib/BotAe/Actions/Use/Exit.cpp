#include <cmath>
#include "../TaskBase.hpp"
#include "Exit.hpp"
#include "../../Moves/GoTo.hpp"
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

TaskStep ExitTask::Next(Bot& bot, const std::string& lastFailed)
{
    const AbeState& abe = bot.Abe();
    if (mStartPath < 0)
    {
        mStartPath = abe.mPath;
        mStartLevel = abe.mLevel;
        bot.ExitTaken(mExit);
    }
    if (abe.mPath != mStartPath || abe.mLevel != mStartLevel)
    {
        return TaskStep::Done();
    }
    NavGraph& nav = bot.Nav();
    if (mExit < 0 || mExit >= static_cast<s32>(nav.Exits().size()))
    {
        return TaskStep::Failed("no such exit");
    }
    const NavExit& exit = nav.Exits()[mExit];
    if (exit.mNode < 0)
    {
        // The game does it
        if (++mTries > 40)
        {
            return TaskStep::Failed("the level loader didn't go off");
        }
        return TaskStep::Do(Prim::Wait(15));
    }
    // A bird portal of his own that leads out of the path: chanted open from four cells off or more on its
    // screen, before he comes any nearer (within three cells its doves fly off and it is gone until the screen
    // is come back to), and not from a floor Paramites hunt him on. The Mudomo vaults' path 7: "from on the
    // first ledge, chant to open the bird portal, or else you'll scare the birds away when you climb up".
    const NavFeature& way = nav.Input().mFeatures[exit.mFeature];
    if (way.mKind == FeatureKind::ePortal)
    {
        const s32 px = (way.mX1 + way.mX2) / 2;
        bool open = false;
        for (const RockAt& at : bot.GetWorld().mPortalsOpen)
        {
            open = open || (std::abs(at.mX - px) <= 40 && std::abs(at.mY - way.mY2) <= 120);
        }
        if (!open && !mArrived)
        {
            if (!mAtChant)
            {
                if (!mPortalGo)
                {
                    const NavGraph* g = &nav;
                    const World* w = &bot.GetWorld();
                    const s32 cam = nav.CameraOf(px, way.mY2 - 5);
                    const bool half = way.mHalf;
                    // (AO: not the cell at the screen's edge, in its void: walked to, he goes on through onto the screen
                    // before, and back, and stops there. Monsaic Lines' path 6 after the Shrykull, the portal to the
                    // Stock Yards at 4642: to 4341 and back to 3694, then nothing.)
                    mPortalGo = std::make_unique<GoToTask>("to where the bird portal is chanted open from", [g, w, cam, half, px](s32 n)
                                                           {
                                                               const NavNode& at = g->Nodes()[n];
                                                               const s32 cell = NavGraph::GridStep(half);
                                                               return at.mHalf == half && !at.mLow && !at.mHazard && g->CameraOf(at.mX, at.mY - 5) == cam && std::abs(at.mX - px) >= 4 * cell &&
                                                                      !Domain::ParamitePack(*g, *w, at.mX, at.mY, at.mHalf) && (g->Input().mIsAe || !g->AtScreenEdge(n));
                                                           });
                }
                TaskStep step;
                if (!RunGo(mPortalGo, bot, lastFailed, step))
                {
                    return step;
                }
                if (step.mKind == TaskStep::Kind::eFailed)
                {
                    return step;
                }
                mAtChant = true;
                bot.Log("chanting the bird portal at " + std::to_string(px) + "," + std::to_string(way.mY2) + " open from here");
            }
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (abe.mFacingLeft != (px < abe.mX))
            {
                return TaskStep::Do(Prim::Face(px < abe.mX));
            }
            if (++mPortalChants > 40)
            {
                return TaskStep::Failed("the bird portal did not open", FailWhy::ePortalShut);
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        }
    }
    // (AO: a way out of the path past a screen's edge, its cell in the screen's void: as near as he stops to it on his floor,
    // and on through it from there. The pilot takes a stop by the void as there, so the walk to the cell itself never ends.
    // Paramonia's path 5, the way to path 6 at 240,302: stopped at 265 on the beast, "walk to 240" done every frame, and
    // after 400 steps the exit was given up and the plan went back east.)
    if (!mArrived && !bot.IsAe() && way.mKind == FeatureKind::ePathExit && abe.Settled() && bot.AbeNode() >= 0)
    {
        const NavNode& cell = nav.Nodes()[exit.mNode];
        const s32 camX = (cell.mX >= 0 ? cell.mX / 1024 : (cell.mX - 1023) / 1024) * 1024;
        const bool inVoid = cell.mX - camX < 256 || cell.mX - camX > 624;
        if (inVoid && nav.Nodes()[bot.AbeNode()].mLine == cell.mLine && std::abs(abe.mX - cell.mX) <= abe.Grid2())
        {
            mArrived = true;
        }
    }
    if (!mArrived)
    {
        // (AO: a Slig level with him on his screen, and the exit a few cells along his floor the other way from it
        // (Domain::ExitAway): rolled out at once. Rupture Farms' path 20: down at 340,715 by the Slig asleep at 590, which
        // the landing woke; sneaked to 290, 31 frames, and run from back to the hoist, he was shot. By hand, crouched and
        // rolled left as he landed, he was in the Stock Yards: "roll left off of this screen".)
        for (const SligAt& slig : !bot.IsAe() && bot.AbeNode() >= 0 ? bot.GetWorld().mSligs : NoneOf<SligAt>())
        {
            if (slig.mPossessed || slig.mHalf != abe.mHalfScale || std::abs(slig.mY - abe.mY) > 45 || nav.CameraOf(slig.mX, slig.mY - 5) != nav.CameraOf(abe.mX, abe.mY - 5) ||
                Domain::ExitAway(nav, bot.AbeNode(), slig.mX) != mExit)
            {
                continue;
            }
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            mGo.reset();
            bot.Log("the exit at " + std::to_string(nav.Nodes()[exit.mNode].mX) + " is a few cells from him, away from the Slig at " + std::to_string(slig.mX) + ": rolled out");
            return TaskStep::Do(Prim::MoveTo(nav.Nodes()[exit.mNode].mX, Gait::eRoll));
        }
        if (!mGo)
        {
            mGo = GoToNode(exit.mNode);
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
        mArrived = true;
    }
    const NavFeature& f = nav.Input().mFeatures[exit.mFeature];
    // (a door a slapped lock opens: until its ghost is at its tomb)
    if (f.mKind == FeatureKind::eDoor && f.mStartClosed && f.mSwitch > 1 && bot.GetWorld().Switch(f.mSwitch, true) == 0 && bot.GetWorld().Switch(f.mSwitch) != 0 && mGhostWaits < 150)
    {
        mGhostWaits++;
        return TaskStep::Do(Prim::Wait(6));
    }
    if (++mTries > 5)
    {
        return TaskStep::Failed("the exit didn't lead out of the path", FailWhy::eOther, FailFlag::kExitLedNowhere);
    }
    if (f.mKind == FeatureKind::ePathExit)
    {
        // Walking on through it does it (one under the end of his floor: off that end)
        if (f.mY1 > abe.mY + 20 && bot.AbeNode() >= 0)
        {
            bool floorLeft = false;
            bool floorRight = false;
            const NavNode& at = nav.Nodes()[bot.AbeNode()];
            for (s32 i = at.mFirstEdge; i < at.mFirstEdge + at.mEdgeCount; i++)
            {
                const NavEdge& e = nav.Edges()[i];
                if (e.mKind == EdgeKind::eWalk)
                {
                    (e.mLeft ? floorLeft : floorRight) = true;
                }
            }
            if (floorLeft != floorRight)
            {
                return TaskStep::Do(Prim::Wait(40, floorRight ? Btn::eLeft : Btn::eRight));
            }
        }
        // (one that lies to a side of him: that way)
        if (abe.mX < f.mX1 || abe.mX > f.mX2)
        {
            return TaskStep::Do(Prim::Wait(40, abe.mX > f.mX2 ? Btn::eLeft : Btn::eRight));
        }
        return TaskStep::Do(Prim::Wait(40, abe.mFacingLeft ? Btn::eLeft : Btn::eRight));
    }
    if (f.mKind == FeatureKind::ePortal && !bot.IsAe())
    {
        // (AO: from three cells off, at a running jump: a step back for its run up first, where the cell behind is clear,
        // and the jump pressed within three cells of it, which the game takes into it (NavGraph's portal exits))
        const s32 px = (f.mX1 + f.mX2) / 2;
        const NavNode& at = nav.Nodes()[exit.mNode];
        const s32 cell = NavGraph::GridStep(at.mHalf);
        const s32 dir = f.mDir != 0 ? -1 : 1;
        if ((std::abs(px - at.mX) + cell / 2) / cell >= 3)
        {
            if (!abe.Settled())
            {
                mTries--;
                return TaskStep::Do(Prim::Wait(2));
            }
            if (!mPortalRunUp)
            {
                mPortalRunUp = true;
                const s32 back = nav.NodeAt(at.mX - dir * cell, at.mY, at.mHalf, 12);
                if (back >= 0 && nav.Nodes()[back].mLine == at.mLine && !nav.Nodes()[back].mHazard && std::abs(nav.Nodes()[back].mX - (at.mX - dir * cell)) <= cell / 2)
                {
                    mTries--;
                    bot.Log("a cell back from " + std::to_string(at.mX) + " for a running jump into the bird portal");
                    return TaskStep::Do(Prim::MoveTo(nav.Nodes()[back].mX, Gait::eWalk));
                }
            }
            bot.Log("a running jump into the bird portal at " + std::to_string(px));
            return TaskStep::Do(Prim::RunJump(px - dir * (3 * cell - 12), dir < 0));
        }
    }
    if (f.mKind == FeatureKind::ePortal)
    {
        // (hopped into from two cells off, facing it: it takes the hop itself)
        if (!abe.Settled())
        {
            mTries--;
            return TaskStep::Do(Prim::Wait(2));
        }
        if (abe.mFacingLeft != (f.mDir != 0))
        {
            mTries--;
            return TaskStep::Do(Prim::Face(f.mDir != 0));
        }
        return TaskStep::Do(Prim::Press(Btn::eHop));
    }
    return TaskStep::Do(Prim::Press(Btn::eUp));
}

} // namespace BotAe
