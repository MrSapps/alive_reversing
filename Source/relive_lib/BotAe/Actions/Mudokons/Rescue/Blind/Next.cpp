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

// Led only out from under a drill: it stands clear of it now, and the lead is done; or it is not on any floor the way
// can start from, and the lead fails.
std::optional<bool> RescueTask::StopWhenItIsOutFromUnderTheDrillOrIsNotOnAFloor(LeadingBlind& leadingBlind)
{
    TaskStep& step = leadingBlind.mStep;
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const World& world = bot.GetWorld();
    const s32& mudNode = leadingBlind.mMudNode;
    const s32& mudX = leadingBlind.mMudX;

    // (led only out from under a drill: it stands clear of it now)
    if (mOffDrill)
    {
        const Entity* drill = world.Find(mOffDrill);
        if (!drill || OffDone(*drill, mud, mudX, mud.mLive ? mud.mLiveY : mud.mY2, bot.IsAe() && bot.SavesMudokons()))
        {
            bot.Log("the blind Mudokon is out from under Drill#" + std::to_string(mOffDrill) + " at " + std::to_string(mudX));
            step = TaskStep::Done();
            return false;
        }
    }
    if (mudNode < 0)
    {
        step = TaskStep::Failed("the blind Mudokon isn't on a floor");
        return false;
    }
    return std::nullopt;
}

// Where to next: out from under a drill, back past a mine car, or along the way to the portal as far as it goes
// straight (or is open); and where it is told from.
bool RescueTask::WorkOutWhereToLeadItNext(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;
    const World& world = bot.GetWorld();

    if (const std::optional<bool> outcome = StopWhenItIsOutFromUnderTheDrillOrIsNotOnAFloor(leadingBlind))
    {
        return *outcome;
    }
    leadingBlind.mWay = {};
    // (behind a mine car: back along its floor to two cells past the car)
    leadingBlind.mCar = mOffDrill ? world.Find(mOffDrill) : nullptr;
    if (const std::optional<bool> outcome = LeadItBackPastTheMineCar(leadingBlind))
    {
        return *outcome;
    }
    // (out from under a drill it is led by the way it will go once all is open, only as far as is clear)
    leadingBlind.mAeSaves = bot.IsAe() && bot.SavesMudokons();
    if (const std::optional<bool> outcome = WorkOutTheWayToThePortal(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = WorkOutHowManyStretchesAreLeftToLead(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = FindTheFirstStraightStretchOfTheWay(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = DropItAtOnceWhenItStandsOnTheTrapDoor(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = TakeItAlongOnTheLift(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = WorkOutWhereItIsToldFromWhenNoCellAheadOfItIsFree(leadingBlind))
    {
        return *outcome;
    }
    // (AE, with Mudokons to save: by the edge of its screen the way it is to go, it is first led back off it, three
    // cells the other way: he has to stand that side of it, on its screen, as it doesn't hear him from the next. The
    // Mines' path 5: #9000 left behind the car at 2237 and #10005 at 2587, the screens parting at 2250 and 2625,
    // their portal at 3312 to the right.)
    leadingBlind.mMudY = mud.mLive ? mud.mLiveY : mud.mY2;
    if (const std::optional<bool> outcome = LeadItBackFromTheEdgeOfItsScreenFirst(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = SetOffToWhereItIsToldFromFirst(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = WaitForTheGroupBeforeTheFollowMe(leadingBlind))
    {
        return *outcome;
    }
    mRecruit = std::make_unique<RecruitTask>(mMud);
    mRecruit->SetSide(mBlindDir);
    mBlindPhase = eBlindBeingTold;
    mBlindAhead = false;
    return LeadBlind(bot, mud, portal, lastFailed, step);
}

} // namespace BotAe
