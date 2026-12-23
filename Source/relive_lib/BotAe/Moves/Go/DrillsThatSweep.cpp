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

// A drill sweeps the cells ahead: works out how far to go before it and whether to roll on (fills the sweep values).
std::optional<TaskStep> GoToTask::WorkOutHowFarPastTheDrills(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    std::vector<s32>& path = going.mPath;

    // A drill sweeps cells ahead: up to the last one it doesn't reach, then on when all of the way through fits
    // in before it is back
    going.mSweepStop = path.size();
    going.mSweepWalk = false;
    going.mSweepRoll = 0;
    std::size_t& sweepRoll = going.mSweepRoll;
    going.mWasDucked = mSweepDuck;
    mSweepDuck = false;
    // (on at a roll through the cells on foot that the roll that was timed went on into, past what came between:
    // looked at again from where he has landed, they were never clear to walk, and he stood in the drill's way.
    // The final Zulag: "run as soon as you hit the ground", down from 575,380 under the drill of 477..675,417.)
    going.mRollingOn = false;
    bool& rollingOn = going.mRollingOn;
    mRollAlongOn = mRollAlongOn && mRollTo >= 0;
    if (mRollTo >= 0)
    {
        // (where on the way it is, within the next few edges)
        std::size_t at = path.size();
        for (std::size_t k = 0; k < path.size() && k < 12 && at == path.size(); k++)
        {
            at = nav.Edges()[path[k]].mTo == mRollTo ? k : at;
        }
        // (up the hoist first, for the run after it: the climb isn't counted)
        if (at == path.size() || ((!mHoistRun || abe.Settled()) && mRollOn++ > 6))
        {
            mRollTo = -1;
        }
        else
        {
            rollingOn = true;
            // (the cells on foot to it from here at a roll; what comes first that isn't is done as it is)
            std::size_t k = 0;
            while (k <= at && (nav.Edges()[path[k]].mKind == EdgeKind::eWalk || nav.Edges()[path[k]].mKind == EdgeKind::eRoll))
            {
                k++;
            }
            if (k > at)
            {
                // (at a run from where he stands: down into a crouch for the roll is 9 frames, and the drill by the
                // final Zulag's door had set off by then. "run as soon as you hit the ground")
                mRunOn = abe.mMove != Move::eCrouch;
                bot.Log(std::string(mRunOn ? "on at a run" : "on at a roll") + " to " + std::to_string(nav.Nodes()[mRollTo].mX) + ", as timed");
                sweepRoll = k;
                mRollTo = -1;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
