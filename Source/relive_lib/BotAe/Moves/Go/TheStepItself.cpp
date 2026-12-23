#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Moves/Table.hpp"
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

// Gathers what the step along the edge is worked out from (fills the way values).
std::optional<TaskStep> GoToTask::GatherWhatTheStepIsWorkedOutFrom(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;
    bool& led = going.mLed;
    bool& zOther = going.mZOther;
    std::size_t& sweepStop = going.mSweepStop;
    bool& sweepWalk = going.mSweepWalk;
    std::size_t& sweepRoll = going.mSweepRoll;
    const bool& wasDucked = going.mWasDucked;
    const NavEdge& first = *going.mFirst;
    const bool& overGap = going.mOverGap;

    // (what the step for the edge in hand is worked out from)
    going.mWay.emplace(Way{abe, nav, cur, path, atGoal, led, zOther, sweepStop, sweepWalk, sweepRoll, wasDucked, first, overGap});
    return std::nullopt;
}

// Riding the beast with a mine after him: hop at a run, as the beast's running jump.
std::optional<TaskStep> GoToTask::HopAsARunningJumpWithAMineAfterHim(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // On the beast with a mine on the move after him: a hop at a run, which is the beast's running jump (Elum's
    // Motion_33_RunJumpBegin, 200 on), where that comes down on a floor. Stood for a hop, the mine is on him. Scrabania's
    // path 7: the gap of 4474..4575 with the mine of 98 behind.
    if (first.mKind == EdgeKind::eHop && abe.mRiding && bot.GetBombCycle().Chasing())
    {
        const NavNode& from = nav.Nodes()[first.mFrom];
        const s32 dir = first.mLeft ? -1 : 1;
        const s32 land = nav.NodeAt(from.mX + dir * 200, from.mY, false, 20);
        if (land >= 0 && !nav.Nodes()[land].mHazard && std::abs(nav.Nodes()[land].mY - from.mY) <= 20)
        {
            bot.Log("a flying mine after him: the hop at " + std::to_string(from.mX) + " at a run, a running jump to " + std::to_string(nav.Nodes()[land].mX));
            Prim jump = Prim::RunJump(from.mX, first.mLeft);
            jump.mRunOut = true;
            mLastEdge = path[0];
            return TaskStep::Do(jump);
        }
    }
    return std::nullopt;
}

// AO: down onto the floor of a bird portal, into its scare reach: chant it open from up here first.
std::optional<TaskStep> GoToTask::ChantTheBirdPortalOpenBeforeDroppingToIt(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // (AO: down onto the floor of a bird portal gone into next, landing in the reach that scares it (AO
    // BirdPortal::IsScaredAway: under 75 from its TLV's left edge, within 30 of its floor; its doves fly and it is gone
    // until the screen is come back to): chanted open from up here first, out of that reach (the chant is heard anywhere).
    // The Stock Yards' path 4, camera 7: the hoist down at 1489 onto the floor of the portal of 1554..1578, a wall at 1478
    // behind it, no cell out of its reach; he landed, it was gone, and he pushed at the wall to get back from it for
    // seven thousand frames. Hand checked (build-bot/sy4/pt2.txt): chanted from 1464,683 it opened, then down at 1489 and a
    // hop took him in.)
    if (!nav.Input().mIsAe && (first.mKind == EdgeKind::eHoistDown || first.mKind == EdgeKind::eFall) && path.size() >= 2 && abe.mMove != Move::eHang)
    {
        const NavEdge& then = nav.Edges()[path[1]];
        if (then.mKind == EdgeKind::ePortal && then.mFeature >= 0 && then.mFeature < static_cast<s32>(nav.Input().mFeatures.size()))
        {
            const NavFeature& portal = nav.Input().mFeatures[then.mFeature];
            const NavNode& land = nav.Nodes()[first.mTo];
            const s32 scale = land.mHalf ? 2 : 1;
            const s32 px = (portal.mX1 + portal.mX2) / 2;
            bool open = false;
            for (const RockAt& at : bot.GetWorld().mPortalsOpen)
            {
                open = open || (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 120);
            }
            if (!open && std::abs(land.mX - portal.mX1) * scale < 75 && std::abs(land.mY - portal.mY2) * scale <= 30 && std::abs(abe.mY - portal.mY2) * scale >= 40)
            {
                // (the chant played out first: down pressed as it ended was no hoist, and the hoist was banned)
                if (!abe.Settled())
                {
                    mSteps--;
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (bot.SavesMudokons() && DovesGone(bot.GetWorld(), nav, portal, abe))
                {
                    TaskStep off;
                    if (DovesOffStep(bot, portal, off))
                    {
                        return off;
                    }
                    return TaskStep::Failed("the bird portal's doves are gone: its screen has to be come back to");
                }
                if (++mPortalChants > 40)
                {
                    return TaskStep::Failed("the bird portal did not open", FailWhy::ePortalShut);
                }
                if (mPortalChants == 1)
                {
                    bot.Log("the bird portal of " + std::to_string(portal.mX1) + " chanted open from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ", before down into its reach");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(20, Btn::eChant));
            }
        }
    }
    return std::nullopt;
}

// AE: run on from a teleporter onto a Slig's floor: run off its end without a stop.
std::optional<TaskStep> GoToTask::RunOnFromTheTeleporterOntoASligFloor(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // AE, saving them, run on from a teleporter onto a Slig's floor: what is walked to the end of that floor and off it is run
    // off it without a stop. Secret 22's top floor: "run right off the screen. Don't stop, just keep running and you'll land
    // on the pressure-plate-activated teleporter." Stopped at the edge of 787 to wait for the Slig under it, the one of the
    // floor of 359 on the next screen shot him.
    if (bot.IsAe() && bot.SavesMudokons() && (mTeleRunOff || (bot.TeleRunning() && abe.mOnGround && (first.mKind == EdgeKind::eWalk || first.mKind == EdgeKind::eFall || first.mKind == EdgeKind::eHop || first.mKind == EdgeKind::eHoistDown))))
    {
        if (!mTeleRunOff)
        {
            const bool left = nav.Nodes()[first.mTo].mX < nav.Nodes()[first.mFrom].mX;
            bool off = false;
            for (std::size_t i = 0; i < path.size(); i++)
            {
                const NavEdge& e = nav.Edges()[path[i]];
                const bool eLeft = nav.Nodes()[e.mTo].mX < nav.Nodes()[e.mFrom].mX;
                if (e.mKind == EdgeKind::eWalk && eLeft == left)
                {
                    continue;
                }
                off = (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eHoistDown) && (eLeft == left || e.mKind == EdgeKind::eHoistDown) &&
                      nav.Nodes()[e.mTo].mY > nav.Nodes()[e.mFrom].mY + 30;
                break;
            }
            if (off)
            {
                bot.Log("off the end of the floor at a run to the " + std::string(left ? "left" : "right") + " from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
                mTeleRunOff = MakeRunOffTask(left);
            }
        }
        if (mTeleRunOff)
        {
            return TeleRunOffStep(bot, lastFailed);
        }
    }
    return std::nullopt;
}

// AO: a Slig that has heard one noise listens: no hop, running jump or roll until it has turned its back.
std::optional<TaskStep> GoToTask::NoSecondNoiseWhileASligListens(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const NavEdge& first = *going.mFirst;

    // (AO, saving them: one noise per listen. A Slig that has heard one turns to it and listens (Brain_GetAlerted); the next noise of his, on its
    // level and screen, is the shot, in an invisible zone or not. So a hop, a running jump or a roll is not begun while a Slig of his level
    // on his screen listens: he stands still until it has turned its back again, at 600 frames at most. The Stock Yards' path 3: the roll out of
    // the tunnel turns the Slig of the mine field, and a hop landed within its 120 frames of listening was shot the frame after.)
    if (!bot.IsAe() && bot.SavesMudokons() && (first.mKind == EdgeKind::eHop || first.mKind == EdgeKind::eRunJump || first.mKind == EdgeKind::eRoll) &&
        ListeningSligOnLevel(nav, bot.GetWorld().mSligs, nav.Nodes()[first.mFrom]))
    {
        if (mListenWaits++ < kListenWaitMax)
        {
            if (mListenWaits == 1)
            {
                bot.Log("a Slig of his level and screen listens to the noise he made: no second one, still until it has turned its back");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    else
    {
        mListenWaits = 0;
    }
    return std::nullopt;
}

} // namespace BotAe
