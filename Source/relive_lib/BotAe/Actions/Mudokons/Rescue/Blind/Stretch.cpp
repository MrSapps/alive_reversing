#include <cmath>
#include "../../../TaskBase.hpp"
#include "../../../../Moves/GoTo.hpp"
#include "../../Recruit.hpp"
#include "../../Rescue.hpp"
#include "../../../Use/Use.hpp"
#include "../../../../BeatWay.hpp"
#include "../../../../ZWindow.hpp"
#include "../../../../Bot.hpp"
#include "../../../../Domain.hpp"
#include "../../../../ThrowArc.hpp"
#include "../../../../FartFlight.hpp"
#include "../../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../TaskHelpers.hpp"

namespace BotAe {

// The first straight stretch of the way: where it is to stop, the way it goes, and the trap door it falls through or
// the lift it rides at the end of it.
std::optional<bool> RescueTask::FindTheFirstStraightStretchOfTheWay(LeadingBlind& leadingBlind)
{
    const Entity& mud = leadingBlind.mMud;
    Bot& bot = leadingBlind.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    std::vector<s32>& way = leadingBlind.mWay;

    const s32 found = nav.Edges()[way.back()].mTo;
    // The first straight stretch of it
    mBlindDir = 0;
    mBlindTrap = -1;
    mBlindRide = -1;
    mBlindStop = found;
    const Entity* offDrill = mOffDrill ? world.Find(mOffDrill) : nullptr;
    for (s32 idx : way)
    {
        const NavEdge& e = nav.Edges()[idx];
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        // (to the first cell clear of the drill: told to wait there)
        if (offDrill && !Domain::UnderDrill(*offDrill, mud, to.mX, to.mY))
        {
            mBlindStop = e.mTo;
            break;
        }
        if (e.mKind == EdgeKind::eFall && from.mTrapDoor >= 0 && e.mFeature == from.mTrapDoor)
        {
            mBlindStop = e.mFrom;
            mBlindTrap = from.mTrapDoor;
            break;
        }
        if (e.mKind == EdgeKind::eLift)
        {
            // It stands on the lift, and comes along when Abe works it
            mBlindStop = e.mFrom;
            mBlindRide = e.mTo;
            break;
        }
        const s32 dir = to.mX > from.mX ? 1 : (to.mX < from.mX ? -1 : 0);
        if (mBlindDir != 0 && dir != 0 && dir != mBlindDir)
        {
            mBlindStop = e.mFrom;
            break;
        }
        mBlindDir = mBlindDir ? mBlindDir : dir;
    }
    return std::nullopt;
}

// It stands where it is to fall through: on to opening the trap door.
std::optional<bool> RescueTask::DropItAtOnceWhenItStandsOnTheTrapDoor(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;
    const s32& mudNode = leadingBlind.mMudNode;

    if (mBlindStop == mudNode && mBlindTrap >= 0)
    {
        mBlindPhase = eBlindOnTheTrapDoor;
        return LeadBlind(bot, mud, portal, lastFailed, step);
    }
    return std::nullopt;
}

} // namespace BotAe
