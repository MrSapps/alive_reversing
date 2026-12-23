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

#include "Farting.hpp"

namespace BotAe {

// Walks to where it stands by its wheel and farts at it, to make it step off.
std::optional<TaskStep> RescueTask::FartItOffTheWheel(Rescuing& r, Farting& farting)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;
    const AbeState& abe = *r.mAbe;
    const NavGraph& nav = *farting.mNav;
    const s32& mudNode = farting.mMudNode;
    const s32& portalNode = farting.mPortalNode;

    const bool pushing = mPushLine >= 0;
    if ((pushing || (static_cast<s32>(abe.mFrame) - mPushSince >= 150 && mud->mLiveY < abe.mY - 30)) && abe.Settled() && mudNode >= 0 && portalNode >= 0)
    {
        const s32 line = nav.Nodes()[mudNode].mLine;
        const s32 portalLine = nav.Nodes()[portalNode].mLine;
        const NavGraph::EdgeCost all = bot.EdgeCostFn();
        std::vector<s32> way;
        s32 dir = 0;
        s32 dropTo = -1;
        if (nav.FindPath(mudNode, [&nav, portalLine](s32 n)
                         { return nav.Nodes()[n].mLine == portalLine; }, [&all](const NavEdge& e) -> s32
                         { return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eRoll ? all(e) : -1; }, way))
        {
            for (const s32 e : way)
            {
                const NavEdge& edge = nav.Edges()[e];
                if (dir == 0 && edge.mKind == EdgeKind::eFall && nav.Nodes()[edge.mFrom].mLine == line)
                {
                    dir = nav.Nodes()[edge.mTo].mX < nav.Nodes()[edge.mFrom].mX ? -1 : 1;
                    dropTo = edge.mTo;
                }
            }
        }
        if (dir != 0)
        {
            const s32 cell = NavGraph::GridStep(mud->mHalf);
            s32 behind = nav.NodeAt(nav.Nodes()[mudNode].mX - dir * cell, nav.Nodes()[mudNode].mY, mud->mHalf, 8);
            if (behind < 0 || nav.Nodes()[behind].mLine != line)
            {
                behind = mudNode;
            }
            // (AE, saving them all, the Brewery: where nothing gets him up beside it, and it stands within two cells of him
            // across, where it stops following (Brain_4_ListeningToAbe's FollowingIdle_4): follow me, and it walks on to
            // within a cell of him (CrazyFollowMe_2), out onto the drop. Else on along his own floor the way of the drop,
            // three cells past it. Zulag 9's path 17, #2011 at 637,1398 by the open trap door of 650..700 on the third
            // level, him under it at 687,1499 by the shaft's wall at 700: it stopped two cells off him, and was left there,
            // s22/brew/z9b74.)
            // (and the Barracks: the Bombing Range, path 14, wired #3006 left up at 487,1380 as he ran off the end to 437,1500
            // by the portal of 513: a cell or two across from him it stays where it is (Brain_ListeningToAbe_State_4, Abe
            // nearby), and the way up beside it to fart it off goes by the well his doves keep him off. Came down with him once
            // in five, "chanting didn't send the Mudokon through" the other times.)
            std::vector<s32> upWay;
            const s32 abeNode = bot.AbeNode();
            if ((bot.GetWorld().mBrewery || (bot.GetWorld().mBarracks && bot.IsAe() && bot.SavesMudokons())) && abeNode >= 0 && abeNode != behind && !nav.FindPath(abeNode, [behind](s32 n)
                                                                                              { return n == behind; }, all, upWay))
            {
                const s32 mudX = mud->mLiveX;
                // (where it stops, a cell short of him, is out over the drop: as far on as where the drop lands, less a cell)
                const s32 landX = dropTo >= 0 ? nav.Nodes()[dropTo].mX : mudX + dir * 2 * cell;
                if (std::abs(abe.mX - mudX) <= 2 * cell && (abe.mX - mudX) * dir > 0 && (abe.mX - dir * cell - (landX - dir * cell)) * dir >= 0 && mPushes < 4)
                {
                    if (abe.mMove == Move::eCrouch)
                    {
                        return TaskStep::Do(Prim::Press(Btn::eUp));
                    }
                    mPushes++;
                    mPushWait = 60;
                    bot.Log("Mudokon#" + std::to_string(mMud) + " stays up on its floor at " + std::to_string(mudX) + "," + std::to_string(mud->mLiveY) + ", two cells or less across from him, and he can't get up there: follow me, for it to come on off the " +
                            (dir < 0 ? "left" : "right") + " end");
                    return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
                }
                const s32 abeLine = nav.Nodes()[abeNode].mLine;
                s32 on = -1;
                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                {
                    const NavNode& node = nav.Nodes()[n];
                    if (node.mLine == abeLine && !node.mHazard && (node.mX - mudX) * dir >= 3 * cell && (node.mX - landX) * dir >= 2 * cell &&
                        (on < 0 || std::abs(node.mX - mudX) < std::abs(nav.Nodes()[on].mX - mudX)))
                    {
                        on = static_cast<s32>(n);
                    }
                }
                if (on >= 0 && abeNode != on && ++mPushGoes <= 4)
                {
                    bot.Log("Mudokon#" + std::to_string(mMud) + " stays up on its floor at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) + ", and he can't get up there: on to " +
                            std::to_string(nav.Nodes()[on].mX) + " on his floor, for it to come on off the " + (dir < 0 ? "left" : "right") + " end after him");
                    mPushGo = GoToNode(on);
                    mPushSince = static_cast<s32>(abe.mFrame);
                    return Next(bot, "");
                }
            }
            if (bot.AbeNode() != behind)
            {
                if (++mPushGoes > 4)
                {
                    mPushes = 99;
                    return Next(bot, "");
                }
                bot.Log("Mudokon#" + std::to_string(mMud) + " stays up on its floor at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) + ": up beside it at " + std::to_string(nav.Nodes()[behind].mX) + " to fart it off the " + (dir < 0 ? "left" : "right") + " end");
                mPushGo = GoToNode(behind);
                mPushLine = line;
                return Next(bot, "");
            }
            mPushLine = line;
            if (abe.mMove == Move::eCrouch)
            {
                return TaskStep::Do(Prim::Press(Btn::eUp));
            }
            if (abe.mFacingLeft != (dir < 0))
            {
                return TaskStep::Do(Prim::Face(dir < 0));
            }
            mPushes++;
            mPushWait = 60;
            bot.Log("farted at Mudokon#" + std::to_string(mMud) + " from " + std::to_string(abe.mX) + ": it steps away, to the edge");
            return TaskStep::Do(Prim::Wait(2, Btn::eFartOrRoll));
        }
    }
    return std::nullopt;
}

} // namespace BotAe
