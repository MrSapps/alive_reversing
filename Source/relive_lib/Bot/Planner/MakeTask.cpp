#include "../Bot.hpp"
#include "../Actions/Items/Table.hpp"
#include "../Actions/Paramites/Table.hpp"
#include "../Actions/Use/Table.hpp"
#include "../Actions/Slogs/Table.hpp"
#include "../Actions/Mudokons/Table.hpp"
#include "../Actions/ActionTask.hpp"
#include "../Actions/Bridge.hpp"
#include "../BeatWay.hpp"
#include "../../logger.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include "../Actions/Use/AlarmHang.hpp"
#include "../Actions/Use/BackPull.hpp"
#include "../Actions/Slogs/BaitSlog.hpp"
#include "../Actions/Mudokons/BlindEscort.hpp"
#include "../Actions/Mudokons/BlindLedge.hpp"
#include "../Actions/Items/BlowMine.hpp"
#include "../Actions/Sligs/ClearSlig.hpp"
#include "../Actions/Use/CrawlerButton.hpp"
#include "../Actions/Items/Disarm.hpp"
#include "../Actions/Use/DoorDraw.hpp"
#include "../Actions/Items/Drink.hpp"
#include "../Actions/Sligs/FartBomb.hpp"
#include "../Actions/Slogs/FeedSlogs.hpp"
#include "../Actions/Fleeches/FleechDrop.hpp"
#include "../Actions/Fleeches/FleechLead.hpp"
#include "../Actions/Fleeches/FleechLure.hpp"
#include "../Actions/Fleeches/FleechPen.hpp"
#include "../Actions/Sligs/FlierBomb.hpp"
#include "../Actions/Items/GetRocks.hpp"
#include "../Moves/GoTo.hpp"
#include "../Actions/Mudokons/GreetOff.hpp"
#include "../Actions/Sligs/GreeterLure.hpp"
#include "../Actions/Items/SackHop.hpp"
#include "../Actions/Sligs/GrenadeSlig.hpp"
#include "../Actions/Sligs/HangDrillSlig.hpp"
#include "../Actions/Mudokons/Kill.hpp"
#include "../Actions/Mudokons/LeadBelow.hpp"
#include "../Actions/Paramites/MeatFeed.hpp"
#include "../Actions/Paramites/MeatLure.hpp"
#include "../Actions/Mudokons/MudAside.hpp"
#include "../Actions/Sligs/PantsSlig.hpp"
#include "../Actions/Paramites/ParamitePull.hpp"
#include "../Actions/Paramites/ParamiteTour.hpp"
#include "../Actions/Mudokons/Recruit.hpp"
#include "../Actions/Use/RideCar.hpp"
#include "../Actions/Items/RockBombs.hpp"
#include "../Actions/Scrabs/ScrabHunt.hpp"
#include "../Actions/Scrabs/ScrabKill.hpp"
#include "../Actions/Scrabs/ScrabLift.hpp"
#include "../Actions/Scrabs/ScrabLure.hpp"
#include "../Actions/Scrabs/ScrabPen.hpp"
#include "../Actions/Scrabs/ScrabRampage.hpp"
#include "../Actions/Scrabs/ScrabWary.hpp"
#include "../Actions/Mudokons/SendToWheel.hpp"
#include "../Actions/Use/Sequence.hpp"
#include "../Actions/Mudokons/SickGather.hpp"
#include "../Actions/Mudokons/SickGroup.hpp"
#include "../Actions/Sligs/SligCall.hpp"
#include "../Actions/Sligs/SligDrop.hpp"
#include "../Actions/Sligs/SligLever.hpp"
#include "../Actions/Sligs/SligLock.hpp"
#include "../Actions/Sligs/SligRollPast.hpp"
#include "../Actions/Slogs/SlogMine.hpp"
#include "../Actions/Slogs/SlogPen.hpp"
#include "../Actions/Slogs/SlogPortalDash.hpp"
#include "../Actions/Slogs/SlogRing.hpp"
#include "../Actions/Paramites/SmashParamite.hpp"
#include "../Actions/Use/SwapFloors.hpp"
#include "../Actions/Use/TimedDoor.hpp"
#include "../Actions/Mudokons/TrapGather.hpp"
#include "../Actions/Items/TrapGrenade.hpp"
#include "../Actions/Use/Use.hpp"
#include "../Actions/Sligs/VoiceLock.hpp"
#include "../Actions/Fleeches/WallFry.hpp"
#include "../Actions/Mudokons/WorkTogether.hpp"
#include "../Actions/Use/Zap.hpp"
#include "../Run/BotHelpers.hpp"
#include <array>
#include <cctype>
#include <cstdio>

namespace Bot {

// The task a planner step makes is the one of this table: one line a step, grouped by what he does. A step that needs more than its line has a function
// of its own: short ones are below, long ones are in Planner/Making. (No default: the compiler says when a step has no line.)
static std::unique_ptr<Task> AsTask(std::unique_ptr<Action> action)
{
    return std::make_unique<ActionTask>(std::move(action));
}

std::unique_ptr<Task> Bot::MakeTask(const Domain& domain, const Goap::Action& action)
{
    std::unique_ptr<Task> task = MakeStepTask(domain, action);
    // (AO, saving them: a take-over with floors swapped with the Slig first, Domain::SwapSpotOf)
    const DomainStep& step = domain.mSteps[action.mTag];
    if (task && step.mKind == StepKind::eBurstSlig && step.mSwap != 0)
    {
        // (its way to the run's start past Sligs whose beats go from screen to screen, as the take-over's own way to its
        // cell, below: BeatWayTask)
        const s32 start = SwapFloorsTask::StartOf(mKnow->mNav, step.mSwap - 1);
        std::unique_ptr<Task> way;
        if (BeatWayTask::Wanted(*this, start))
        {
            way = std::make_unique<BeatWayTask>(action.mName, start);
        }
        return std::make_unique<SequenceTask>(action.mName, std::make_unique<SwapFloorsTask>(step.mEntity, step.mSwap - 1, std::move(way)), std::move(task));
    }
    return task;
}


std::unique_ptr<Task> Bot::MakeStepTask(const Domain& domain, const Goap::Action& action)
{
    const DomainStep& step = domain.mSteps[action.mTag];
    switch (step.mKind)
    {
        // Getting about: crossing, running past, rolling past, leaving
        case StepKind::eCross:
            return CrossTheEdge(domain, action, step);
        case StepKind::eRunPast:
            return RunPastASligOverAScreensEdge(action, step);
        case StepKind::eDropPast:
        case StepKind::eRollPast:
            return RollPastASligWhoseScreenIsNotLoaded(action, step);
        case StepKind::eDoorDraw:
            return DrawSligsThroughADoorAndTakeOneOver(action, step);
        case StepKind::eExit:
            return WalkToTheExit(action, step);
        case StepKind::eRingFetch:
            NoteTheErrandForTheRing(step);
            return WalkToTheExit(action, step);
        case StepKind::eGrenadeFetch:
            NoteTheErrandForGrenades(step);
            return WalkToTheExit(action, step);
        case StepKind::eRide:
            return std::make_unique<RideCarTask>(step.mEntity, step.mEdge);
        case StepKind::eLiftCall:
            return Bridge::ForLiftCall(*this, step.mEntity, step.mEdge);
        case StepKind::eZone:
            return WalkIntoATriggerZone(action, step);

        // Levers, switches, plates and doors
        case StepKind::eUse:
            return PullALeverOrReadAStone(action, step);
        case StepKind::ePassword:
            return AsTask(MakePassword(step.mEntity, step.mEdge));
        case StepKind::eBells:
            return RingTheBells(action, step);
        case StepKind::eVoiceLock:
            return std::make_unique<VoiceLockTask>(step.mEntity, step.mEdge);
        case StepKind::eCrawlerButton:
            return std::make_unique<CrawlerButtonTask>(step.mEntity, step.mEdge);
        case StepKind::eTimedDoor:
            return std::make_unique<TimedDoorTask>(step.mEntity, static_cast<s32>(step.mOther), step.mEdge);
        case StepKind::eAlarmHang:
            return std::make_unique<AlarmHangTask>(step.mEdge, step.mEntity, static_cast<s32>(step.mOther));
        case StepKind::eBackPull:
            return std::make_unique<BackPullTask>(step.mEntity, action.mEffects[0].mValue, step.mOther, step.mEdge);
        case StepKind::eDrillSlogs:
            return Bridge::ForDrillSlogs(*this, step.mEntity);
        case StepKind::eHangDrillSlig:
            return std::make_unique<HangDrillSligTask>(step.mEntity, step.mOther, step.mEdge, static_cast<s32>(step.mTarget));
        case StepKind::eStepOn:
            return StepOnAPlate(domain, action, step);
        case StepKind::ePlateAmbush:
            return std::make_unique<PlateAmbushTask>(step.mEdge, static_cast<s32>(step.mOther & 0xFFFF), static_cast<s32>(step.mEntity), static_cast<s32>(step.mOther >> 16));
        case StepKind::ePlateLure:
            return std::make_unique<PlateLureTask>(step.mEntity, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eRollBall:
            return Bridge::ForRollBall(*this, step.mEntity, static_cast<s32>(step.mOther));
        case StepKind::eWallFry:
            return std::make_unique<WallFryTask>(step.mEntity);
        case StepKind::eZapWait:
            return std::make_unique<ZapWaitTask>(step.mEntity);

        // Mudokons: leading them, rescuing them, working with them
        case StepKind::eRescue:
            return RescueAMudokon(step);
        case StepKind::eSend:
            return std::make_unique<SendToWheelTask>(step.mEntity, step.mOther);
        case StepKind::eMudLever:
            return AsTask(MakeMudLever(step.mEntity, step.mOther, static_cast<LeverPlace>(step.mEdge)));
        case StepKind::eGreetOff:
            return std::make_unique<GreetOffTask>(step.mEntity, step.mEdge, step.mOther != 0 ? 1 : -1);
        case StepKind::eTogether:
            return std::make_unique<WorkTogetherTask>(step.mEntity);
        case StepKind::eKill:
            return SlapAMudokonDead(step);
        case StepKind::eLeadOff:
            return LeadABlindMudokonOutFromUnderADrill(step);
        case StepKind::eBlindEscort:
            return std::make_unique<BlindEscortTask>(step.mEntity, step.mEdge, step.mGroup);
        case StepKind::eSickGather:
            return std::make_unique<SickGatherTask>(step.mGroup, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eSickGroup:
            return std::make_unique<SickGroupTask>(step.mGroup, step.mEntity, step.mOther);
        case StepKind::eTrapGather:
            return std::make_unique<TrapGatherTask>(step.mGroup, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eMudAside:
            return std::make_unique<MudAsideTask>(step.mEntity, step.mEdge);
        case StepKind::eZapPulse:
            return std::make_unique<ZapPulseTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eBlindLedge:
            return std::make_unique<BlindLedgeTask>(step.mGroup, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eSorry:
            return SaySorryToAMudokon(step);
        case StepKind::eLeadBelow:
            return std::make_unique<LeadBelowTask>(step.mEntity, static_cast<s32>(step.mOther));
        case StepKind::eLeadBees:
            return AsTask(MakeLeadBees(WorldView(*this), step.mEntity, step.mEdge));
        case StepKind::eHealRing:
            return AsTask(MakeHealRing(step.mEntity, step.mEdge, 150)); // (offered only to a run that saves Mudokons: 150 frames for the hello and the ring)
        case StepKind::eRingMud:
            return AsTask(MakeRingMud(step.mEntity, step.mEdge));
        case StepKind::eShrykull:
            return AsTask(MakeChant(step.mEdge, Power::eShrykull));
        case StepKind::eRingBlast:
            return AsTask(MakeChant(step.mEdge, Power::eRing));

        // Sligs: taking them over, getting rid of them, getting past them
        case StepKind::eBurstSlig:
            return TakeOverASligAndBurstIt(domain, action, step);
        case StepKind::eLureSlig:
            return LureASligOffItsScreenToTakeItOver(action, step);
        case StepKind::eSmashSlig:
            return PullTheLeverThatDropsOnASlig(step);
        case StepKind::eSligLever:
            return std::make_unique<SligLeverTask>(step.mEntity, step.mEdge, step.mOther != 0 ? static_cast<s32>(step.mOther) - 1 : -1);
        case StepKind::eSligCall:
            return std::make_unique<SligCallTask>(step.mEntity, step.mOther, static_cast<u32>(step.mEdge), step.mKill, step.mTarget != 0);
        case StepKind::eSligLock:
            return OpenASligLockWithASlig(step);
        case StepKind::eSligDrop:
            return std::make_unique<SligDropTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::ePantsSlig:
            return std::make_unique<PantsSligTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eGrenade:
            return std::make_unique<GrenadeSligTask>(step.mEntity, step.mEdge);
        case StepKind::eFartBomb:
            return std::make_unique<FartBombTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eGreeterLure:
            return LureAGreeterOntoAUxb(step);
        case StepKind::eFlierBomb:
            return std::make_unique<FlierBombTask>(step.mEntity, step.mEdge);
        case StepKind::eFlierPull:
            return PullALeverOrBurstAnOrbWithAFlyingSlig(step);
        case StepKind::eFlierLock:
            return std::make_unique<FlierBombTask>(step.mEntity, step.mEdge, 0, step.mOther);

        // Slogs: leading them, feeding them, setting them on mines
        case StepKind::eSlogMine:
            return std::make_unique<SlogMineTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eSlogPortalDash:
            return std::make_unique<SlogPortalDashTask>(action.mName, step.mEntity, step.mEdge, static_cast<s32>(step.mOther), static_cast<s32>(step.mTarget) - 1, step.mRunIn - 1, step.mRunFrom - 1);
        case StepKind::eZoneSlog:
            return AsTask(MakeZoneSlog(step.mEntity, step.mEdge, static_cast<s32>(step.mOther)));
        case StepKind::eFeedSlogs:
            return std::make_unique<FeedSlogsTask>(step.mEntity, step.mEdge, step.mOther);
        case StepKind::eBaitSlog:
            return ThrowABoneUnderAFallingThing(step);
        case StepKind::eDrawSlogs:
            return AsTask(MakeDrawSlogs(step.mEntity, step.mEdge));
        case StepKind::eFeedAway:
            return ThrowBonesToDrawTheSlogsOffTheirStretch(step);
        case StepKind::eSlogPen:
            return std::make_unique<SlogPenTask>(step.mEntity, step.mOther);
        case StepKind::eSlogRing:
            return std::make_unique<SlogRingTask>(step.mEntity, step.mEdge, step.mOther == 1);

        // Scrabs: lured, led, killed with
        case StepKind::eScrabRampage:
            return std::make_unique<ScrabRampageTask>(step.mEntity, step.mEdge);
        case StepKind::eScrabKill:
            return std::make_unique<ScrabKillTask>(step.mEntity, step.mOther, static_cast<u32>(step.mEdge));
        case StepKind::eScrabHunt:
            return std::make_unique<ScrabHuntTask>(step.mEntity, step.mEdge);
        case StepKind::eScrabLure:
            return std::make_unique<ScrabLureTask>(step.mEdge);
        case StepKind::eScrabPen:
            return std::make_unique<ScrabPenTask>(step.mEntity, static_cast<s32>(step.mOther), step.mEdge != 0);
        case StepKind::eScrabLift:
            return std::make_unique<ScrabLiftTask>(step.mEntity, step.mEdge, step.mOther != 0);

        // Paramites and Fleeches: lured, led, fed
        case StepKind::eMeatUse:
            return std::make_unique<MeatLureTask>(step.mEntity, step.mOther, action.mEffects[0].mKey == Key::kInvis ? 1 : action.mEffects[0].mValue);
        case StepKind::eParamitePull:
            return std::make_unique<ParamitePullTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eParamiteTour:
            return std::make_unique<ParamiteTourTask>(step.mOther, step.mEdge);
        case StepKind::eParamiteOrders:
            return std::make_unique<ParamiteTourTask>(step.mOther, step.mEdge, false, true);
        case StepKind::eParamiteClear:
            return std::make_unique<ParamiteTourTask>(step.mOther, step.mEdge, true);
        case StepKind::eMeatFeed:
            return std::make_unique<MeatFeedTask>(step.mEdge);
        case StepKind::eSmashParamite:
            return std::make_unique<SmashParamiteTask>(step.mEntity, step.mOther >> 8, step.mEdge, step.mOther & 0xFF);
        case StepKind::eMeatCorner:
            return AsTask(MakeMeatCorner(step.mEntity, step.mEdge, (step.mOther & 1) != 0, static_cast<s32>((step.mOther & 0xFF) / 2), static_cast<s32>(step.mOther >> 8)));
        case StepKind::eMeatDash:
            return AsTask(MakeMeatDash(static_cast<s32>(step.mOther >> 8), step.mEdge, step.mOther & 0xFF));
        case StepKind::eFleechLure:
            return std::make_unique<FleechLureTask>(step.mEntity, 1);
        case StepKind::eFleechPen:
            return std::make_unique<FleechPenTask>(step.mEntity);
        case StepKind::eFleechLead:
            return std::make_unique<FleechLeadTask>(step.mEntity);
        case StepKind::eFleechDrop:
            return std::make_unique<FleechDropTask>(step.mEntity);

        // Throwing and carrying: rocks, grenades, bombs, bait
        case StepKind::eRocks:
            return RocksOrSackHop(step);
        case StepKind::ePickUp:
            return AsTask(MakePickUp(WorldView(*this), step.mEdge));
        case StepKind::eBlow:
            return std::make_unique<BlowMineTask>(step.mEntity, step.mEdge, step.mOther > 0 ? static_cast<s32>(step.mOther) - 1 : -1, step.mAlso);
        case StepKind::eKnockSack:
            return AsTask(MakeKnockSack(step.mEntity, step.mEdge, static_cast<s32>(step.mOther)));
        case StepKind::eGrenadeOrb:
            return AsTask(MakeGrenadeOrb(step.mEntity, step.mEdge));
        case StepKind::eTrapGrenade:
            return ThrowAGrenadeOntoATrapDoor(action, step);
        case StepKind::eRockBombs:
            return ThrowRocksAtTheFlyingMines(action, step);
        case StepKind::eDisarm:
            return SlapAUxbOffOrOn(step);
        case StepKind::eArmMine:
            return std::make_unique<ArmMineTask>(step.mEntity, step.mEdge, static_cast<s32>(step.mOther), step.mTarget != 0 ? step.mTarget - 1 : 0, step.mSetSlog != 0);
        case StepKind::eDrink:
            return std::make_unique<DrinkTask>(step.mEntity);
        case StepKind::eInvisAgain:
            return AsTask(MakeInvisAgain(step.mEdge));

        // Nothing to make: a switch that follows from others
        case StepKind::eLogic:
            break;
    }
    return nullptr;
}

// The short makers

// The bells rung from a cell, timed past a Scrab on the floor the way leads over.
std::unique_ptr<Task> Bot::RingTheBells(const Goap::Action& action, const DomainStep& step)
{
    // (to where they are rung from over a Scrab's floor timed against the Scrab, as a crossing is: the
    // Scrabanian Temple's door 8, the bells of 4001 past the floor at 797 the Scrab the lift took down is on)
    const s32 at = step.mEdge;
    std::string note;
    const bool wary = at >= 0 && ScrabWaryTask::Wanted(*this, at, 0, &note);
    if (!note.empty())
    {
        Log(note + (wary ? "" : ": not enough, so by the old way"));
    }
    if (wary)
    {
        return std::make_unique<SequenceTask>(action.mName, std::make_unique<ScrabWaryTask>(action.mName, at, 0, 0), std::make_unique<ActionTask>(MakeBells(step.mEntity, step.mEdge)));
    }
    return std::make_unique<ActionTask>(MakeBells(step.mEntity, step.mEdge));
}

// AO: a grenade thrown onto a trap door from by its lever, which is then pulled so that it drops on the Slig.
std::unique_ptr<Task> Bot::ThrowAGrenadeOntoATrapDoor(const Goap::Action& action, const DomainStep& step)
{
    const s32 at = step.mEdge;
    const NavFeature& trap = mKnow->mNav.Input().mFeatures[static_cast<std::size_t>(step.mTarget / 16)];
    return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [at](s32 n)
                                                                                   { return n == at; }),
                                          std::make_unique<TrapGrenadeTask>(step.mEntity, step.mOther, static_cast<s32>(step.mTarget % 16), trap.mX1, trap.mX2));
}

// Slap a Mudokon until it is dead, past the Sligs that watch it.
std::unique_ptr<Task> Bot::SlapAMudokonDead(const DomainStep& step)
{
    const u32 entity = step.mEntity;
    return std::make_unique<ClearSligTask>(entity, [entity]() -> std::unique_ptr<Task>
                                           { return std::make_unique<KillTask>(entity); }, true);
}

// A rock sack hopped into, or rocks picked up.
std::unique_ptr<Task> Bot::RocksOrSackHop(const DomainStep& step)
{
    if (step.mOther == 1)
    {
        return std::make_unique<SackHopTask>(step.mEdge);
    }
    if (step.mOther == 2)
    {
        return std::make_unique<SackHopTask>(step.mEdge, true);
    }
    return std::make_unique<GetRocksTask>(step.mEntity);
}

// Pull a lever so that what it drops lands on a Slig walking under it.
std::unique_ptr<Task> Bot::PullTheLeverThatDropsOnASlig(const DomainStep& step)
{
    const u32 lever = step.mEntity;
    const u32 slig = step.mOther;
    // (got to as any lever is, past the Sligs that watch it: ClearSligTask. Scrabania's path 1: "Wait in the
    // shadows until he leaves the area before climbing the left ledge.")
    return std::make_unique<ClearSligTask>(lever, [lever, slig]() -> std::unique_ptr<Task>
                                           {
                                               auto use = std::make_unique<UseTask>(lever, 1);
                                               use->SetWhen([lever, slig](const Bot& bot)
                                                            { return UseTask::DropLandsOn(bot, lever, slig); });
                                               use->SetWhenAhead([lever, slig](const Bot& bot, s32 ahead)
                                                                 { return UseTask::DropLandsOn(bot, lever, slig, ahead); });
                                               return use;
                                           });
}

// Turn a UXB off (or on, for a trap) with a slap, crouched beside it.
std::unique_ptr<Task> Bot::SlapAUxbOffOrOn(const DomainStep& step)
{
    const Entity* uxb = mWorld.Find(step.mEntity);
    const NavNode& stand = mKnow->mNav.Nodes()[step.mEdge];
    auto task = std::make_unique<DisarmTask>(uxb ? uxb->CentreX() : stand.mX, stand.mY, stand.mHalf, step.mEdge);
    if (step.mOther == 1)
    {
        task->Arm();
    }
    else if (step.mOther == 2)
    {
        task->ArmStay();
    }
    return task;
}

// Hang over a UXB until a Greeter's beam is on him.
std::unique_ptr<Task> Bot::LureAGreeterOntoAUxb(const DomainStep& step)
{
    const Entity* uxb = mWorld.Find(step.mEntity);
    return std::make_unique<GreeterLureTask>(step.mOther, step.mEdge, uxb ? uxb->CentreX() : 0);
}

// AE: rolled past a Slig whose screen is not loaded: off a ledge in front of it, or in behind its back.
std::unique_ptr<Task> Bot::RollPastASligWhoseScreenIsNotLoaded(const Goap::Action& action, const DomainStep& step)
{
    // (to the top of the drop, or to the cell off the Slig's screen to roll in from, then past it: SligRollPastTask)
    const NavGraph& nav = mKnow->mNav;
    const bool out = step.mKind == StepKind::eRollPast;
    const s32 start = out ? static_cast<s32>(step.mOther) : nav.Edges()[step.mEdge].mFrom;
    const s32 to = out ? nav.Edges()[step.mEdge].mTo : static_cast<s32>(step.mOther);
    const s32 wait = out ? static_cast<s32>(step.mTarget) - 1 : -1;
    return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [start](s32 n)
                                                                                   { return n == start; }),
                                          std::make_unique<SligRollPastTask>(action.mName, out, step.mEntity, step.mEdge, start, wait, to));
}

// Through a door onto the floor of Sligs, seen, back through it; the first that comes is taken over.
std::unique_ptr<Task> Bot::DrawSligsThroughADoorAndTakeOneOver(const Goap::Action& action, const DomainStep& step)
{
    // (to the door's near end, then DoorDrawTask)
    const s32 start = mKnow->mNav.Edges()[static_cast<std::size_t>(step.mEdge)].mFrom;
    std::vector<u32> sligs{step.mEntity};
    if (step.mOther != 0)
    {
        sligs.push_back(step.mOther - 1);
    }
    return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [start](s32 n)
                                                                                   { return n == start; }),
                                          std::make_unique<DoorDrawTask>(action.mName, step.mEdge, sligs));
}

// Say sorry to a Mudokon and nothing else.
std::unique_ptr<Task> Bot::SaySorryToAMudokon(const DomainStep& step)
{
    auto sorry = std::make_unique<RecruitTask>(step.mEntity);
    sorry->SetSorryOnly(true);
    return sorry;
}

// A bone thrown to lie under a thing that falls over and over, for the Slog after him.
std::unique_ptr<Task> Bot::ThrowABoneUnderAFallingThing(const DomainStep& step)
{
    // (the Slogs' floor: the one under the falling thing)
    const s32 fx = static_cast<s32>(step.mOther >> 8);
    s32 floorY = mKnow->mNav.Nodes()[step.mEdge].mY + 100;
    for (const SlogAt& slog : mWorld.mSlogs)
    {
        if (slog.mChasing && !slog.mAsleep)
        {
            floorY = slog.mY;
        }
    }
    return std::make_unique<BaitSlogTask>(step.mEdge, step.mOther & 255, fx, floorY);
}

// Take over a flying Slig and pull a lever with it; or burst a security orb, or the Slogs of a floor, with its bomb.
std::unique_ptr<Task> Bot::PullALeverOrBurstAnOrbWithAFlyingSlig(const DomainStep& step)
{
    // (or a security orb, to be burst by: Domain::Builder::Fliers)
    const Entity* other = mWorld.Find(step.mOther);
    if (other && other->mKind == EntityKind::eSecurityOrb)
    {
        return std::make_unique<FlierBombTask>(step.mEntity, step.mEdge, 0, 0, step.mOther);
    }
    // (or the Slogs of a stretch of floor to burst it over: Domain::Builder::Fliers, the Brewery's path 3)
    if (step.mOther == 0 && step.mGroup.size() == 2)
    {
        auto burst = std::make_unique<FlierBombTask>(step.mEntity, step.mEdge);
        burst->SetSlogBurst(static_cast<s32>(step.mGroup[0]), static_cast<s32>(step.mGroup[1]));
        return burst;
    }
    return std::make_unique<FlierBombTask>(step.mEntity, step.mEdge, step.mOther);
}

// Take over a Slig, walk it to a Slig lock and say the lock's code with it.
std::unique_ptr<Task> Bot::OpenASligLockWithASlig(const DomainStep& step)
{
    auto task = step.mEdge < 0 ? std::make_unique<SligLockTask>(step.mEntity, step.mOther, 0u, -1 - step.mEdge) : std::make_unique<SligLockTask>(step.mEntity, step.mOther, static_cast<u32>(step.mEdge));
    task->Kill(step.mKill);
    return task;
}

// AO: rocks thrown at the flying mines that leave no time for the way past them.
std::unique_ptr<Task> Bot::ThrowRocksAtTheFlyingMines(const Goap::Action& action, const DomainStep& step)
{
    std::vector<u32> bombs;
    for (const Goap::Fact& f : action.mEffects)
    {
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eMovingBomb && f.mKey == Key::Switch(e.mSwitch))
            {
                bombs.push_back(e.mId);
            }
        }
    }
    return std::make_unique<RockBombsTask>(step.mEdge, bombs);
}

// AO: out to the next path for its ring, and back: the errand is Bot's.
void Bot::NoteTheErrandForTheRing(const DomainStep& step)
{
    if (mRingErrand.mBack != mAbe.mPath || mRingErrand.mLevel != mAbe.mLevel)
    {
        mRingErrand = RingErrand{mAbe.mLevel, mAbe.mPath, static_cast<s32>(step.mOther), static_cast<s32>(mAbe.mFrame), false, WorldStateKey()};
        Log("out to path " + std::to_string(step.mOther) + " for the ring, and back to path " + std::to_string(mAbe.mPath));
    }
}

// AO: out through the level to a boom machine, and back with grenades: the errand is Bot's.
void Bot::NoteTheErrandForGrenades(const DomainStep& step)
{
    if (step.mKind == StepKind::eGrenadeFetch && (mGrenadeErrand.mBack != mAbe.mPath || mGrenadeErrand.mLevel != mAbe.mLevel))
    {
        mGrenadeErrand = GrenadeErrand{mAbe.mLevel, mAbe.mPath, static_cast<s32>(step.mOther), static_cast<s32>(mAbe.mFrame), false, WorldStateKey(), {}};
        // (the paths of the level he has been in by now: one he has not is gone into for the debt only)
        for (const auto& visited : mVisitedPaths)
        {
            if (visited.first == mAbe.mLevel)
            {
                mGrenadeErrand.mBeen.insert(visited.second);
            }
        }
        Log("out by path " + std::to_string(step.mOther) + " for grenades, and back to path " + std::to_string(mAbe.mPath));
    }
}

std::unique_ptr<Task> Bot::ZoneTask(const Goap::Action& action, const DomainStep& step)
{
    const auto walkIntoZone = [this, &step]()
    { return std::make_unique<ActionTask>(MakeSwitchZone(WorldView(*this), static_cast<s32>(step.mOther), step.mEdge)); };
    // (AO: the Slig the zone lets out, onto a floor under him, taken over as it comes and walked to the Sligs to shoot:
    // Domain's SpawnedSligTakeOvers)
    // (or, mEntity, the chaser it lets out onto his floor, taken over as it comes and burst: Domain's ChaserBurst)
    for (const Entity& spawner : (step.mTarget != 0 || step.mEntity != 0) ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (spawner.mKind == EntityKind::eSlig && spawner.mSwitch == static_cast<s32>(step.mOther) && !spawner.mLive && !spawner.mGone &&
            (step.mEntity == 0 || spawner.mId == step.mEntity))
        {
            Log("the zone of switch " + std::to_string(step.mOther) + " makes Slig#" + std::to_string(spawner.mId) + ": chanting at it as soon as it is out");
            std::unique_ptr<ClearSligTask> take = ClearSligTask::Ambush();
            take->Taking(spawner.mId);
            if (step.mTarget != 0)
            {
                take->ShootFirst(step.mTarget);
            }
            for (const u32 next : step.mTargetsAfter)
            {
                take->ShootNext(next);
            }
            // (a chaser: chanted at from the cell of its screen it can't come back to, gone to at once, Domain's ChaserBurst)
            if (step.mLure > 0 && mKnow)
            {
                const s32 chant = step.mLure - 1;
                Log("it comes onto his floor: chanted at from " + std::to_string(mKnow->mNav.Nodes()[chant].mX) + "," + std::to_string(mKnow->mNav.Nodes()[chant].mY) +
                    ", where it can't come back to");
                auto go = std::make_unique<GoToTask>(action.mName, [chant](s32 n) { return n == chant; });
                go->SetChased(true);
                auto then = std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(take));
                return std::make_unique<SequenceTask>(action.mName, walkIntoZone(), std::move(then));
            }
            return std::make_unique<SequenceTask>(action.mName, walkIntoZone(), std::move(take));
        }
    }
    return walkIntoZone();
}

} // namespace Bot
