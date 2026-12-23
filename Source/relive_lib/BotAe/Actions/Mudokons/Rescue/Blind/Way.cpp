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

// AE, saving them: a lift on the way that is at another stop is brought there first; else the way as it will be, led
// as far as it is open now; at what shuts it, that is opened with its lever first.
std::optional<bool> RescueTask::LeadItAsFarAsTheWayIsOpenNow(LeadingBlind& leadingBlind)
{
    const Entity& portal = leadingBlind.mPortal;
    Bot& bot = leadingBlind.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32& mudNode = leadingBlind.mMudNode;
    std::vector<s32>& way = leadingBlind.mWay;
    const bool& aeSaves = leadingBlind.mAeSaves;

    // (AE, saving them: a lift on the way that is at another stop, as Abe left it: he brings it there first,
    // riding it. The Mines' path 4: the lift of 1350..1426 ridden up to the levers of the drills at 1380 and
    // left there, the gap at 1500 it bridges in the blind Mudokons' way; the lift of 400..476 left at its
    // middle stop, the blind Mudokon at its bottom one.)
    // (AE, saving them: else the way as it will be, led as far as it is open now; at what shuts it, that is opened
    // with its lever first. The Mines' path 4, secret 6: "Wait before he falls in the next gap. Pull the lever to
    // switch the trapdoors, then make him 'Follow me'", the two trap doors of 171 open by turns.)
    leadingBlind.mLed = false;
    if (aeSaves && !mOffDrill && Domain::BlindWay(nav, world, mudNode, portal, false, way, true))
    {
        if (const std::optional<bool> outcome = FindWhatShutsTheWayOrRisesInIt(leadingBlind))
        {
            return *outcome;
        }
        if (const std::optional<bool> outcome = LeadItUnderADrillThatRunsForGood(leadingBlind))
        {
            return *outcome;
        }
        if (const std::optional<bool> outcome = LeadItAlongTheOpenStretchOrOpenWhatShutsIt(leadingBlind))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

// No way for it to the portal's floor.
std::optional<bool> RescueTask::FailWhenNoWayIsLeft(LeadingBlind& leadingBlind)
{
    TaskStep& step = leadingBlind.mStep;
    bool& led = leadingBlind.mLed;

    if (!led)
    {
        step = TaskStep::Failed("no way for the blind Mudokon to the portal's floor");
        return false;
    }
    return std::nullopt;
}

// The way to the portal as it is now is not open: AE, saving them, the way as it will be, led as far as it is open (a
// lift fetched, a lever pulled, a drill passed); else the lead fails.
std::optional<bool> RescueTask::WorkOutTheWayToThePortal(LeadingBlind& leadingBlind)
{
    const Entity& portal = leadingBlind.mPortal;
    Bot& bot = leadingBlind.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32& mudNode = leadingBlind.mMudNode;
    std::vector<s32>& way = leadingBlind.mWay;

    if (!Domain::BlindWay(nav, world, mudNode, portal, mOffDrill == 0, way))
    {
        if (const std::optional<bool> outcome = LeadItAsFarAsTheWayIsOpenNow(leadingBlind))
        {
            return *outcome;
        }
        if (const std::optional<bool> outcome = FailWhenNoWayIsLeft(leadingBlind))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

// AE save_all, the Brewery: led to the cell it is gathered at only (there, a cell either way on its floor, or the way
// cut where it gets there); with no stretch left it is led to the end; after too many, the lead fails.
std::optional<bool> RescueTask::WorkOutHowManyStretchesAreLeftToLead(LeadingBlind& leadingBlind)
{
    TaskStep& step = leadingBlind.mStep;
    Bot& bot = leadingBlind.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& cell = leadingBlind.mCell;
    const s32& mudNode = leadingBlind.mMudNode;
    std::vector<s32>& way = leadingBlind.mWay;

    // (AE save_all, the Brewery: to the cell it is gathered at only, Domain's BlindSlogEscorts: there, a cell either way
    // on its floor, or the way cut where it gets there)
    if (mLeadTo >= 0)
    {
        const NavNode& to = nav.Nodes()[mLeadTo];
        const NavNode& at = nav.Nodes()[mudNode];
        if (mudNode == mLeadTo || (at.mLine == to.mLine && std::abs(at.mX - to.mX) <= cell))
        {
            way.clear();
        }
        for (std::size_t m = 0; m < way.size(); m++)
        {
            if (nav.Edges()[way[m]].mFrom == mLeadTo)
            {
                way.resize(m);
                break;
            }
        }
    }
    if (way.empty())
    {
        return true;
    }
    // (gathered from far off, as Zulag 7's #1000: under two drills, down two lifts and along to a third, a dozen stretches)
    if (++mBlindTries > (mLeadTo >= 0 ? 24 : 8))
    {
        step = TaskStep::Failed("the blind Mudokon doesn't get to the portal");
        return false;
    }
    return std::nullopt;
}

} // namespace BotAe
