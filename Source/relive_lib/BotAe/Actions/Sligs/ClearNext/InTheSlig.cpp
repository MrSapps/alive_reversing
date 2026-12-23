#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../SligLock.hpp"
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

namespace BotAe {

// He is in the Slig now: the chant is let go of first (a wait), and the task notes whether a raid is on, a Slig sent
// round by teleporters to shoot another.
std::optional<TaskStep> ClearSligTask::LetGoOfTheChantWhenInTheSlig(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = clearing.mMe;

    // In the Slig: let go of the chant first
    if (mPhase != Phase::eInTheSlig)
    {
        mPhase = Phase::eInTheSlig;
        mFrames = 0;
        mShootFrames = 0;
        mLookOuts = 0;
        mLookOutWait = 0;
        mGo.reset();
        bot.Log("in the Slig at " + std::to_string(me->mX) + "," + std::to_string(me->mY));
        // (AE, with every Mudokon to save: one taken where it woke, with teleporters on its floor, is sent round by them
        // to the Slig that keeps a Mudokon for good under an orb, as a raid is (RaidStep). The Mines' path 1: the Slig of
        // 812,1140 woke as he came out of the well onto the ledge of 1062,1240 and was burst there, and #33006 under the
        // Slig of 3012..3287 was given up. The walkthrough: "possess that Slig in the foreground. Have him go through the
        // same teleporter ... try to shoot the Slig in the foreground (down + O)".)
        if (mAmbush && !mMine && bot.IsAe() && bot.SavesMudokons() && RaidFromHere(nav, world, *me))
        {
            mRaid = true;
            mRaidLines.clear();
            mRaidLine = -1;
            bot.Log("it has teleporters on its floor, and a Slig keeps a Mudokon for good: sent round to shoot it");
        }
        return TaskStep::Do(Prim::Wait(45));
    }
    return std::nullopt;
}

// A raid is on: the Slig is taken round by teleporters, its steps are the raid's.
std::optional<TaskStep> ClearSligTask::FollowTheRaidWhenTheSligIsSentRound(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const SligAt*& me = clearing.mMe;

    if (mRaid)
    {
        return RaidStep(bot, *me);
    }
    return std::nullopt;
}

} // namespace BotAe
