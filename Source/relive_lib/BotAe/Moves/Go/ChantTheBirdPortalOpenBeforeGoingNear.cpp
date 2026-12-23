#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"


namespace BotAe {

// AO: a bird portal not open yet that the way passes within three cells: chant it open first.
std::optional<TaskStep> GoToTask::ChantTheBirdPortalOpenBeforeGoingNear(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // (AO: a bird portal of his not open yet, which the way goes within three cells of: chanted open first, from where he is,
    // three cells off or more on its screen. Come within three cells, its doves fly off and it is gone until its screen is come
    // back to (ExitTask). The Stock Yards' way back, path 3: walked up to it over the cells of the mines he had blown up, then
    // chanted at from back there, it never opened: "Chant to open the bird portal then throw a rock".)
    // (and on with the chant once begun, he is not settled in it: the way went on to 1539, 51 off the bird portal of 1590, as
    // the chant from 1514 began, and its doves flew off. The Stock Yards' way back, path 2.)
    // (and not with throwables in hand under a claw: its zap drops them live round him, ClawScattersThrowables)
    if (!bot.IsAe() && (abe.Settled() || (mNearPortalChants > 0 && abe.mMove == Move::eBusy)) && mNearPortalChants < 40 && !ClawScattersThrowables(bot.GetWorld(), nav, abe))
    {
        const NavNode& here = nav.Nodes()[first.mFrom];
        const NavNode& next = nav.Nodes()[first.mTo];
        const s32 cell = NavGraph::GridStep(next.mHalf);
        for (const NavFeature& portal : nav.Input().mFeatures)
        {
            const s32 px = (portal.mX1 + portal.mX2) / 2;
            // (a cell more than the three: the stop slides him on a cell. The walk to 4561, 99 off it, ended at 4586, 74 off,
            // and the doves were gone.)
            // (the nearest the way comes to it over the walks ahead on this floor, not the next cell only: a walk of several
            // cells is one move. And from three and a half cells off at least: the portal is a little short of its middle, and
            // stood at 1514, 76 off the middle of the one of 1590, its doves flew off. The Stock Yards' way back, path 2.)
            s32 nearest = std::abs(px - next.mX);
            for (std::size_t k = 1; k < path.size() && k < 8 && nav.Edges()[path[k]].mKind == EdgeKind::eWalk; k++)
            {
                const NavNode& on = nav.Nodes()[nav.Edges()[path[k]].mTo];
                nearest = on.mLine == next.mLine ? std::min(nearest, std::abs(px - on.mX)) : nearest;
            }
            if (portal.mKind != FeatureKind::ePortal || portal.mHalf != next.mHalf || std::abs(portal.mY2 - next.mY) > 30 || nearest >= 4 * cell ||
                std::abs(px - here.mX) < 3 * cell + cell / 2 || nav.CameraOf(px, portal.mY2 - 5) != nav.CameraOf(here.mX, here.mY - 5))
            {
                continue;
            }
            bool open = false;
            for (const RockAt& at : bot.GetWorld().mPortalsOpen)
            {
                open = open || (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 120);
            }
            if (open)
            {
                continue;
            }
            // (AO, saving them: its doves gone, nothing to chant at: its screen has to be come back to. The Stock Yards' path 2,
            // the portal of 3661: 40 chants and 126 "did not open" after, a11. And with a Slig awake on his screen the chant
            // sends them off: BirdPortal::IdlePortal_1, an Ohm with one about, "If an enemy is around the birds scatter".)
            if (bot.SavesMudokons())
            {
                if (DovesGone(bot.GetWorld(), nav, portal, abe))
                {
                    // (only where the way goes into it: one only gone by has nothing more to lose. The Rupture Farms return's path
                    // 15, camera 13: the Slig taken over shot there and the doves of the portal of 7471 flew; the way down the hoist
                    // at 7558 beside it failed for good, "doves gone", and he was stuck on that screen.)
                    bool into = false;
                    for (const s32 k : path)
                    {
                        into = into || (nav.Edges()[k].mKind == EdgeKind::ePortal && nav.Edges()[k].mFeature >= 0 && &nav.Input().mFeatures[nav.Edges()[k].mFeature] == &portal);
                    }
                    if (!into)
                    {
                        continue;
                    }
                    TaskStep off;
                    if (DovesOffStep(bot, portal, off))
                    {
                        return off;
                    }
                    return TaskStep::Failed("the bird portal's doves are gone: its screen has to be come back to");
                }
                bool sligHere = false;
                for (const SligAt& s : bot.GetWorld().mSligs)
                {
                    sligHere = sligHere || (!s.mAsleep && !s.mPossessed && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5));
                }
                if (sligHere && mPortalSligWaits < 600)
                {
                    if (mPortalSligWaits == 0)
                    {
                        bot.Log("a Slig on his screen: the chant for the portal waits (its doves fly from it)");
                    }
                    mPortalSligWaits += 2;
                    mSteps--;
                    return TaskStep::Do(Prim::Wait(2));
                }
            }
            if (mNearPortalChants++ == 0)
            {
                bot.Log("the bird portal at " + std::to_string(px) + " is not open yet: chanted open from " + std::to_string(here.mX) + " before the way goes near it");
            }
            mSteps--;
            if (abe.mFacingLeft != (px < abe.mX))
            {
                return TaskStep::Do(Prim::Face(px < abe.mX));
            }
            return TaskStep::Do(Prim::Wait(20, Btn::eChant));
        }
    }
    return std::nullopt;
}

} // namespace BotAe
