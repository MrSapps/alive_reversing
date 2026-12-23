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

namespace Bot {

// Along the way, the first stretch that a lever shuts, that a lift left at another stop cuts, or where a drill that
// runs rises or falls.
std::optional<bool> RescueTask::FindWhatShutsTheWayOrRisesInIt(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    std::vector<s32>& way = leadingBlind.mWay;

    leadingBlind.mK = 0;
    std::size_t& k = leadingBlind.mK;
    leadingBlind.mShutBy = 0;
    s32& shutBy = leadingBlind.mShutBy;
    leadingBlind.mShutValue = 0;
    s32& shutValue = leadingBlind.mShutValue;
    leadingBlind.mLiftAway = false;
    bool& liftAway = leadingBlind.mLiftAway;
    leadingBlind.mLiveDrill = nullptr;
    const Entity*& liveDrill = leadingBlind.mLiveDrill;
    for (; k < way.size(); k++)
    {
        const NavEdge& e = nav.Edges()[way[k]];
        const NavNode& a = nav.Nodes()[e.mFrom];
        const bool drop = e.mKind == EdgeKind::eFall && a.mTrapDoor >= 0 && e.mFeature == a.mTrapDoor;
        s32 sw = 0;
        s32 value = 0;
        if (!drop && nav.Condition(e, &sw, &value) && world.Switch(sw) != value)
        {
            shutBy = sw;
            shutValue = value;
            break;
        }
        const std::vector<s32> one{way[k]};
        if (Domain::BlindLiftAway(nav, world, one) >= 0)
        {
            liftAway = true;
            break;
        }
        const Entity* drill = Domain::DrillAt(nav, world, e.mTo, false);
        const Entity* high = Domain::DrillAt(nav, world, e.mTo, true);
        if ((drill && world.SweepLive(*drill)) || (high && world.SweepLive(*high)))
        {
            liveDrill = drill && world.SweepLive(*drill) ? drill : high;
            break;
        }
    }
    return std::nullopt;
}// The Brewery: a drill that runs for good next on its way: a stretch of its own under it to the second cell clear
// past it, told from further on, the follow me timed for it as it rises.
std::optional<bool> RescueTask::LeadItUnderADrillThatRunsForGood(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const World& world = bot.GetWorld();
    std::size_t& k = leadingBlind.mK;
    const Entity*& liveDrill = leadingBlind.mLiveDrill;
    return std::nullopt;
}

// The open stretch is led; else a lift is fetched to its stop, or the lever of what shuts the way is pulled.
std::optional<bool> RescueTask::LeadItAlongTheOpenStretchOrOpenWhatShutsIt(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32& mudNode = leadingBlind.mMudNode;
    std::vector<s32>& way = leadingBlind.mWay;
    bool& led = leadingBlind.mLed;
    std::size_t& k = leadingBlind.mK;
    s32& shutBy = leadingBlind.mShutBy;
    s32& shutValue = leadingBlind.mShutValue;
    bool& liftAway = leadingBlind.mLiftAway;

    if (k > 0)
    {
        way.resize(k);
        led = true;
    }
    else if (liftAway && mLiftFetches < 3)
    {
        // (a lift on the way that is at another stop, as Abe left it: he brings it there first, riding it. The
        // lift of 1350..1426 ridden up to the levers of the drills at 1380 and left there, the gap at 1500 it
        // bridges in the blind Mudokons' way; the lift of 400..476 left at its middle stop, the blind Mudokon
        // at its bottom one.)
        const s32 bring = Domain::BlindLiftAway(nav, world, way);
        mLiftFetches++;
        bot.Log("bringing the lift to " + std::to_string(nav.Nodes()[bring].mX) + "," + std::to_string(nav.Nodes()[bring].mY) + " for the blind Mudokon");
        mGo = GoToNode(bring);
        mBlindPhase = eBlindBringingALift;
        return LeadBlind(bot, mud, portal, lastFailed, step);
    }
    else if (shutBy > 1 && mFlips < 16)
    {
        // (not a switch that would open a trap door under it as well)
        s32 leverSwitch = 0;
        const Entity* lever = Domain::SwitchLever(world, shutBy, mud.mHalf, &leverSwitch);
        const s32 under = nav.Nodes()[mudNode].mTrapDoor;
        s32 underLever = 0;
        const bool drops = under >= 0 && (nav.Input().mFeatures[under].mSwitch == shutBy || (Domain::SwitchLever(world, nav.Input().mFeatures[under].mSwitch, mud.mHalf, &underLever) && underLever == leverSwitch));
        if (lever && !drops)
        {
            mFlips++;
            bot.Log("switch " + std::to_string(shutBy) + " shuts the blind Mudokon's way at " + std::to_string(nav.Nodes()[nav.Edges()[way[0]].mTo].mX) + ": " + std::string(EntityKindName(lever->mKind)) + "#" + std::to_string(lever->mId) + " for it");
            mBlindFlip = std::make_unique<UseTask>(lever->mId, leverSwitch == shutBy ? shutValue : (world.Switch(leverSwitch) != 0 ? 0 : 1));
            mBlindWaits = 0;
            mBlindPhase = eBlindASwitchWasFlipped;
            return LeadBlind(bot, mud, portal, lastFailed, step);
        }
    }
    return std::nullopt;
}

} // namespace Bot
