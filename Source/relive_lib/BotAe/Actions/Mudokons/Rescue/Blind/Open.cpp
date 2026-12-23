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
}

// Whether a drill that runs for good is over the cell (the drill at it, or the one above).
bool RescueTask::IsUnderADrillThatRunsForGood(LeadingBlind& leadingBlind, s32 n)
{
    Bot& bot = leadingBlind.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();

    const Entity* d1 = Domain::DrillAt(nav, world, n, false);
    const Entity* d2 = Domain::DrillAt(nav, world, n, true);
    return (d1 && world.SweepLive(*d1)) || (d2 && world.SweepLive(*d2));
}

// The stretch of the way under the drill, to the second cell clear past it: where it stops.
std::optional<bool> RescueTask::FindTheStretchUnderTheDrill(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    std::vector<s32>& way = leadingBlind.mWay;

    leadingBlind.mStopNode = -1;
    s32& stopNode = leadingBlind.mStopNode;
    s32 clearCount = 0;
    leadingBlind.mJ = 0;
    std::size_t& j = leadingBlind.mJ;
    for (; j < way.size(); j++)
    {
        const NavEdge& e = nav.Edges()[way[j]];
        // (or off its ledge into a drill's reach first: Zulag 7's #11000, 837,660 down to 862,720 under
        // Drill#11002, the Brewery only)
        if (e.mKind != EdgeKind::eWalk && !(j == 0 && e.mKind == EdgeKind::eFall && world.mBrewery))
        {
            break;
        }
        if (IsUnderADrillThatRunsForGood(leadingBlind, e.mTo))
        {
            if (clearCount > 0)
            {
                break;
            }
            continue;
        }
        stopNode = e.mTo;
        if (++clearCount >= 2)
        {
            j++;
            break;
        }
    }
    return std::nullopt;
}

// Where Abe tells it from, further on, that is on its screen, off the drill and not under any: its way there.
std::optional<bool> RescueTask::FindWhereItIsToldFromForTheDrill(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;
    const NavGraph& nav = bot.Nav();
    const s32& cell = leadingBlind.mCell;
    const s32& mudX = leadingBlind.mMudX;
    std::vector<s32>& way = leadingBlind.mWay;
    const Entity*& liveDrill = leadingBlind.mLiveDrill;
    s32& stopNode = leadingBlind.mStopNode;
    std::size_t& j = leadingBlind.mJ;

    s32 talk = -1;
    if (stopNode >= 0 && bot.AbeNode() >= 0)
    {
        const s32 stopX = nav.Nodes()[stopNode].mX;
        const s32 dir = stopX > mudX ? 1 : -1;
        std::vector<s32> path;
        for (std::size_t m = j; m < way.size() && talk < 0; m++)
        {
            const s32 n = nav.Edges()[way[m]].mTo;
            const NavNode& node = nav.Nodes()[n];
            const s32 off = (node.mX - stopX) * dir;
            if (node.mLine == nav.Nodes()[stopNode].mLine && off >= 2 * cell && (node.mX - mudX) * dir <= 9 * cell && !IsUnderADrillThatRunsForGood(leadingBlind, n) && !node.mHazard &&
                nav.FindPath(bot.AbeNode(), n, bot.EdgeCostFn(), path))
            {
                talk = n;
            }
        }
        // (AE, saving them, the Brewery's Zulag 7: else from any cell of that floor's height on past the stop,
        // two cells on or one, off its way: #11000 from 887,720 under Drill#11003, its way up the lift of
        // 950..1025 at once, no cell of it two on past the stop: "no way for the blind Mudokon", and with it
        // #1000 and #3003 given up, z7/runs/r1_s1. The guide: "At the bottom, again have the blind Mudokon
        // walk under each drill in turn. Stop on the lift".)
        for (s32 want = 2; talk < 0 && want >= 1 && nav.Input().mZulag7 && bot.IsAe() && bot.SavesMudokons(); want--)
        {
            const NavNode& stopAt = nav.Nodes()[stopNode];
            s32 best = -1;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                const s32 off = (node.mX - stopX) * dir;
                if (node.mHalf == stopAt.mHalf && std::abs(node.mY - stopAt.mY) <= 5 && off >= want * cell && off <= 4 * cell && (best < 0 || off < (nav.Nodes()[best].mX - stopX) * dir) &&
                    !IsUnderADrillThatRunsForGood(leadingBlind, static_cast<s32>(n)) && !node.mHazard && !node.mLow && nav.FindPath(bot.AbeNode(), static_cast<s32>(n), bot.EdgeCostFn(), path))
                {
                    best = static_cast<s32>(n);
                }
            }
            talk = best;
        }
        if (talk >= 0)
        {
            mBlindDir = dir;
            mBlindStop = stopNode;
            mBlindTrap = -1;
            mBlindRide = -1;
            mBlindTalk = talk;
            mBlindTalkAll = false;
            mBlindHello = -1;
            mBlindHelloing = false;
            mBlindHelloChecked = true;
            mBlindDrill = liveDrill->mId;
            mBlindDrillWaits = 0;
            mBlindDrillHellos = 0;
            bot.Log("leading the blind Mudokon from " + std::to_string(mudX) + " under Drill#" + std::to_string(liveDrill->mId) + " to " + std::to_string(stopX) + "," + std::to_string(nav.Nodes()[stopNode].mY) +
                    ", told from " + std::to_string(nav.Nodes()[talk].mX) + "," + std::to_string(nav.Nodes()[talk].mY) + " as the drill rises");
            mGo = GoToNode(talk);
            mBlindPhase = eBlindToWhereItIsToldFrom;
            return LeadBlind(bot, mud, portal, lastFailed, step);
        }
    }
    return std::nullopt;
}

// The Brewery: a drill that runs for good next on its way: a stretch of its own under it to the second cell clear
// past it, told from further on, the follow me timed for it as it rises.
std::optional<bool> RescueTask::LeadItUnderADrillThatRunsForGood(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const World& world = bot.GetWorld();
    std::size_t& k = leadingBlind.mK;
    const Entity*& liveDrill = leadingBlind.mLiveDrill;

    // (the Brewery: a drill that runs for good next on its way: a stretch of its own under it to the second cell
    // clear past it, told from further on, the follow me timed for it as it rises (case 8). Zulag 7: "lead the
    // blind Mudokon under each drill as it rises. Make sure to say 'Wait' early enough for him to stop
    // somewhere other than under the drill.")
    if (k == 0 && liveDrill && world.mBrewery && liveDrill->mSwitch <= 1 && liveDrill->mInputs[0] == 0 && ++mBlindTries <= (mLeadTo >= 0 ? 24 : 12))
    {
        if (const std::optional<bool> outcome = FindTheStretchUnderTheDrill(leadingBlind))
        {
            return *outcome;
        }
        if (const std::optional<bool> outcome = FindWhereItIsToldFromForTheDrill(leadingBlind))
        {
            return *outcome;
        }
    }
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

} // namespace BotAe
