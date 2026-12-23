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

// At the goal, crouched under a flying mine's track: stay down.
std::optional<TaskStep> GoToTask::StayCrouchedUnderAFlyingMinesTrack(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    const s32& cur = going.mCur;
    const bool& atGoal = going.mAtGoal;

    // (nor where he has come to is under a flying mine's track, clear of it only crouched: he stays down, and
    // what comes next starts from a crouch. The Barracks' path 5, by the UXB at 537,720.)
    if (atGoal && abe.mMove == Move::eCrouch && MinesOverhead(bot, cur))
    {
        return TaskStep::Done();
    }
    return std::nullopt;
}

// Crouched after a roll: stand up, unless there is more to roll or no room to stand.
std::optional<TaskStep> GoToTask::StandUpAfterARoll(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;

    // Crouched after a roll: up again, unless there's more to roll or no room to stand, or what comes next is done
    // crouched (SetStayDown)
    // (up from under a mine's track is for BombStep, which times it)
    // (nor with a roll on to come that BombStep timed rolled through (mRollAlongOn): up and on at a run, he was killed by the
    // Barracks' path 5 mine #10900 at 2153,1760)
    if (abe.mMove == Move::eCrouch && !mSwingDuck && !(atGoal && mStayDown) && !nav.Nodes()[cur].mLow && !((mSweepDuck || mBombDuck) && !atGoal) && !MinesOverhead(bot, cur) && !(mRollAlongOn && mRollTo >= 0 && !atGoal) &&
        (atGoal || (nav.Edges()[path[0]].mKind != EdgeKind::eRoll && !nav.Edges()[path[0]].mCrouched)))
    {
        // (not up into a drill: rolled under it as it rose, he is clear only crouched until it is up out of reach of
        // him standing. Where the way ends he stays down, and what comes next starts from a crouch. The final
        // Zulag's UXBs at 1662..1762,980, each under a drill that comes down to the floor: rolled to where each is
        // slapped from, he stood up into the drill.)
        if (!StandClear(bot.GetWorld(), abe.mX, abe.mY, abe.mHalfScale, 24))
        {
            return atGoal ? TaskStep::Done() : TaskStep::Do(Prim::Wait(1));
        }
        // (in a cover from Sligs in the background: for ZStance's count of ups and downs there. The Barracks' Block 1, path
        // 10: crouched at 2212,460 ZWatched let the way go (its cells all cover), up here, and stood the way was another, out
        // in the open, crouched for again)
        if (!atGoal && (nav.Nodes()[cur].mZCover || nav.Nodes()[cur].mZLow) && ZShooterAbout(nav, bot.GetWorld(), nav.Nodes()[cur].mX, nav.Nodes()[cur].mY))
        {
            ZStance(bot, nav, cur, true, path[0], "after a roll");
        }
        else if (bot.IsAe() && bot.SavesMudokons())
        {
            const std::string said = "up after a roll at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + (atGoal ? " (at the goal)" : "") + " for " + EdgeKindName(nav.Edges()[path.empty() ? 0 : path[0]].mKind);
            if (said != mZStanceSaid)
            {
                mZStanceSaid = said;
                bot.Log(said);
            }
        }
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    return std::nullopt;
}

// At the goal: the step is done.
std::optional<TaskStep> GoToTask::FinishAtTheGoal(Going& going)
{
    Bot& bot = going.mBot;
    const bool& atGoal = going.mAtGoal;

    if (atGoal)
    {
        return TaskStep::Done();
    }
    return std::nullopt;
}

// A Slig is awake on the floor the way leads along and a drill over it can be dropped: do that first.
std::optional<TaskStep> GoToTask::DropADrillOnTheSligFirst(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    std::vector<s32>& path = going.mPath;

    // A Slig awake on a floor the way leads along, and a drill over it that a ring drops: that first
    if (!mTrapTried)
    {
        for (const SligAt& slig : bot.GetWorld().mSligs)
        {
            bool onWay = false;
            for (std::size_t i = 0; i < path.size() && i < 60; i++)
            {
                const NavNode& n = nav.Nodes()[nav.Edges()[path[i]].mTo];
                onWay = onWay || (n.mHalf == slig.mHalf && std::abs(n.mY - slig.mY) <= 45 && std::abs(n.mX - slig.mX) < 700);
            }
            u32 ring = 0;
            u32 drill = 0;
            if (onWay && !slig.mAsleep && !slig.mPossessed && TrapSligTask::Find(nav, bot.GetWorld(), slig, ring, drill))
            {
                // (not with a Mudokon to be saved under it too, unless it is blind: that one is called out from
                // under it first, TrapSligTask::CallMudOff. The Mines' path 4, the ring at 487,1920.)
                const Entity* drillEntity = bot.GetWorld().Find(drill);
                bool mudUnder = false;
                for (const Entity& mud : bot.GetWorld().mEntities)
                {
                    mudUnder = mudUnder || (bot.SavesMudokons() && drillEntity && mud.mKind == EntityKind::eMudokon && !mud.mGone && !mud.mBlind && Domain::UnderDrill(*drillEntity, mud, mud.mLive ? mud.mLiveX : mud.CentreX(), mud.mLive ? mud.mLiveY : mud.mY2));
                }
                if (mudUnder)
                {
                    continue;
                }
                mTrapTried = true;
                bot.Log("a Slig at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + " walks under Drill#" + std::to_string(drill) + ": dropping that on it first");
                mStop = std::make_unique<TrapSligTask>(ring, drill);
                return Next(bot, "");
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
