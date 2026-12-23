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

// A walk of more than 400 steps is given up.
std::optional<TaskStep> GoToTask::GiveUpAfter400Steps(Going& going)
{
    Bot& bot = going.mBot;

    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();

    if (++mSteps > 400)
    {
        return TaskStep::Failed("too many steps", FailWhy::eTooManySteps);
    }
    return std::nullopt;
}

// AO: he keeps turning back between the same two cells: the way is given up after a few turns.
std::optional<TaskStep> GoToTask::GiveUpWhenTurningBackAndForth(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();

    // (AO, saving them: turned back at the same two cells over and over, with nothing said between: a way given up after a few
    // turns, where it took the 400 steps, 12,000 frames. Stock Yards' path 6, 2315 and 1639; Rupture Farms' path 18, 7783 and 8457.)
    const s32 turnedBefore = mTurnBacks;
    if (!bot.IsAe() && bot.SavesMudokons() && abe.Settled() && bot.AbeNode() >= 0 && TurnedBack(bot.AbeNode()))
    {
        const NavNode& a = nav.Nodes()[mTurnPrev];
        const NavNode& b = nav.Nodes()[mTurnCell];
        return TaskStep::Failed("turned back " + std::to_string(mTurnBacks) + " times between " + std::to_string(a.mX) + "," + std::to_string(a.mY) + " and " + std::to_string(b.mX) + "," + std::to_string(b.mY) + " (" + mWalkFlags + ")");
    }
    if (mTurnBacks == 2 && turnedBefore != 2 && !bot.IsAe())
    {
        // (the second return: what the walk was by, for whoever reads the log)
        const NavNode& a = nav.Nodes()[mTurnPrev];
        const NavNode& b = nav.Nodes()[mTurnCell];
        std::string edge;
        if (mLastEdge >= 0 && mLastEdge < static_cast<s32>(nav.Edges().size()))
        {
            edge = std::string(", last edge ") + EdgeKindName(nav.Edges()[mLastEdge].mKind) + " to " + std::to_string(nav.Nodes()[nav.Edges()[mLastEdge].mTo].mX) + "," + std::to_string(nav.Nodes()[nav.Edges()[mLastEdge].mTo].mY);
        }
        bot.Log("turned back twice between " + std::to_string(a.mX) + "," + std::to_string(a.mY) + " and " + std::to_string(b.mX) + "," + std::to_string(b.mY) + edge + " (" + mWalkFlags + ")");
    }
    return std::nullopt;
}

// A try after a death waits a little first: most of what kills is on a timer or a patrol.
std::optional<TaskStep> GoToTask::WaitABitAfterADeath(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();

    // A try after a death holds back a little first: most of what kills is on a timer or a patrol
    if (!mWaited)
    {
        mWaited = true;
        // (not with a bone out for Slogs: that is eaten meanwhile; nor with a mine on the move after him, which a stop lets
        // catch him: Scrabania's path 7, come down off the running jumps past 4436 with the mine of 98 behind)
        // (AO: nor in a hurry, off the floor of a Slig about to shoot: Zulag 2's path 2, held back 17 frames and shot)
        s32 delay = bot.GetWorld().mBones.empty() && !bot.GetBombCycle().Chasing() && !(mHurry && !bot.IsAe()) ? bot.RetryDelay() : 0;
        // (AO: nor on the beast at a run, which let go slides on, nor with bees after him or on the screen of a Slig in the
        // background that shoots into the foreground: Paramonia's path 5, held back as the beast came down on the floor of
        // 3450..3548 it slid off the end of, six times; and held back at 4411 as the Slig of camera 5 shot him)
        if (!bot.IsAe() && abe.mRiding && (!abe.Settled() || !bot.GetWorld().mBeesAfter.empty() || (bot.AbeNode() >= 0 && Domain::ZShotScreen(nav, bot.GetWorld(), bot.AbeNode()))))
        {
            delay = 0;
        }
        // (nor longer than where he stands is clear of the mines going round, with time over to get out of their way
        // after: Scrabania's path 9, the ring Mudokon's room, held back at 1614 as the mine came down onto him there)
        // (AO, saving them: not stood in the line of an awake Slig, which shoots him where he stands: held hung after the hop instead, where the
        // Sligs do not reach him. The Stock Yards' path 1, held back 23 frames on landing in front of Slig#8007 of 4711, shot in the air of the
        // hop that followed, six times. The delay is what makes one try differ from the last, so it is kept, not dropped.)
        // (only where a hop that hangs him is on the way: else there is no hang to spend it in and it would be dropped, and the try after a death would be
        // the last one again. Scrabania's path 1, the walk to the hoist of Slig#7000 in front of its beat: shot at the same cell on every try.)
        std::vector<s32> wayAhead;
        if (delay > 0 && !bot.IsAe() && bot.SavesMudokons() && SligHasHimInLine(nav, bot.GetWorld(), abe.mX, abe.mY, abe.mHalfScale) && bot.AbeNode() >= 0 &&
            nav.FindPath(bot.AbeNode(), mIsGoal, bot.EdgeCostFn(), wayAhead) && WayHangs(nav, wayAhead))
        {
            mHangDelay = delay;
            delay = 0;
        }
        const s32 at = bot.AbeNode();
        if (delay > 0 && at >= 0 && bot.GetBombCycle().Any())
        {
            static const s32 kMineMargin = 30;
            delay = std::min(delay, MinesClearFor(nav, bot.GetBombCycle(), at, 0, delay + kMineMargin) - kMineMargin);
        }
        if (delay > 0)
        {
            return TaskStep::Do(Prim::Wait(delay));
        }
    }
    return std::nullopt;
}

} // namespace BotAe
