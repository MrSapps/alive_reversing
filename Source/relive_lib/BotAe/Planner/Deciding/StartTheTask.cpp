#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include "../../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../../ThrowArc.hpp"
#include "../../../BaseMap.hpp"
#include "../../../GameType.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Actions/Items/BlowMine.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Run/BotHelpers.hpp"

#include "Replanning.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// In a Glukkon, and the next thing is Abe's to do: wait until he is himself again (the Glukkon's last errand may be
// the end of it), then chant out of it.
std::optional<bool> Bot::WaitUntilHeIsHimselfAgainWhenHeIsInAGlukkon(Replanning& re)
{
    Domain& domain = re.mDomain;
    const Goap::Action& first = *re.mFirst;

    // In a Glukkon, and the next thing is Abe's to do: waited for until he is himself again (the Glukkon's last
    // errand may be the end of it: General Dripik, taken off after the last voice lock), then chanted out of
    {
        bool inGlukkon = false;
        for (const GlukkonAt& g : mWorld.mGlukkons)
        {
            inGlukkon = inGlukkon || g.mPossessed;
        }
        const StepKind kind = domain.mSteps[first.mTag].mKind;
        // (in a Glukkon, or just out of one: not chanting for anything else. The Scrab vault's path 2: begun as he
        // chanted, the leading off of its Fleeches was put off twelve times and then had no way.)
        // (a wall that is to get a Slig the Glukkon has by it is the Glukkon's to see to as well: "Kill 'em", ZapWaitTask)
        if (mIsAe && mAbe.mMotion == 112 && (inGlukkon || mInGlukkon) && kind != StepKind::eVoiceLock && kind != StepKind::eSligLever && !(kind == StepKind::eZapWait && inGlukkon) && mGlukkonWaits < 120)
        {
            mGlukkonWaits++;
            mTask.reset();
            mTaskAction.clear();
            // (let go of on purpose: no loss of it)
            // (what it was in is done with: taken off by the game after its last errand, or chanted out of. No loss.)
            mGlukkonLetGo = true;
            mPilot.Start(Prim::Wait(10, inGlukkon && mGlukkonWaits > 40 ? static_cast<u32>(Btn::eChant) : 0u), mAbe);
            mPilotActive = true;
            mPilotForTask = false;
            return true;
        }
        mGlukkonWaits = mAbe.mMotion == 112 ? mGlukkonWaits : 0;
    }
    return std::nullopt;
}

// The old task goes; the secret's Mudokons are called and led first where he is in a secret, else the task for the
// plan's first step is made.
std::optional<bool> Bot::MakeTheTaskForTheFirstStep(Replanning& re)
{
    Domain& domain = re.mDomain;
    const Goap::Action& first = *re.mFirst;

    // (the task before it gone first: what it held the route to is let go of before the next is looked for)
    mReflex.reset();
    mTask.reset();
    // (AE, saving them: in a secret gone into past a Scrab, its Mudokons called and led, and the Fleeches drawn off its
    // way out, before the plan's step: SecretMudsStep)
    if (std::unique_ptr<Task> secret = SecretMudsStep())
    {
        mTask = std::move(secret);
        return true;
    }
    mTask = MakeTask(domain, first);
    return std::nullopt;
}

// Crossings on foot that follow one another the same way along a floor are gone in one go, not a stop at each.
std::optional<bool> Bot::JoinTheWalksThatFollowOneAnother(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    const Goap::Action& first = *re.mFirst;

    // Crossings on foot that follow one another the same way along a floor are gone in one go, not a stop
    // at each
    if (mTask && domain.mSteps[first.mTag].mKind == StepKind::eCross && mKnow->mNav.Edges()[domain.mSteps[first.mTag].mEdge].mKind == EdgeKind::eWalk)
    {
        const NavGraph& nav = mKnow->mNav;
        const NavEdge& firstEdge = nav.Edges()[domain.mSteps[first.mTag].mEdge];
        s32 to = firstEdge.mTo;
        for (std::size_t i = 1; i < best.mSteps.size(); i++)
        {
            const DomainStep& next = domain.mSteps[actions[best.mSteps[i]].mTag];
            if (next.mKind == StepKind::eLogic)
            {
                // (what the game does by itself)
                continue;
            }
            if (next.mKind != StepKind::eCross)
            {
                break;
            }
            const NavEdge& e = nav.Edges()[next.mEdge];
            // (in AO a walk goes on from one screen's floor to the next's over the gap between cameras, and the
            // first cell past the gap is no place to stop: a step back from it is a step back over the gap.
            // Rupture Farms' path 15, to and fro between 7783 and 8437 for a thousand frames.)
            // (nor on past one that ends on a lift's platform: the ride is between. Zulag 3's path 7, onto the lift at
            // 440,1274 and off it at 390,694: gone for in one, the ride was kept off and there was no way.)
            if (e.mKind != EdgeKind::eWalk || e.mLeft != firstEdge.mLeft || (mIsAe && nav.Nodes()[e.mTo].mLine != nav.Nodes()[firstEdge.mTo].mLine) || nav.Nodes()[to].mLiftStop >= 0)
            {
                break;
            }
            to = e.mTo;
        }
        if (to != firstEdge.mTo)
        {
            // (and past the drills at work it would end under, as MakeTask has it)
            to = PastRunningDrills(to, nav.Nodes()[firstEdge.mFrom].mX);
            to = PastScreenGap(to, true);
            mTask = std::make_unique<GoToTask>(first.mName, [to](s32 node)
                                               { return node == to; });
        }
    }
    return std::nullopt;
}

// AO: walks that lead into a zone that lets out a Slig to take over: straight on to the take-over, so that it is
// taken over however soon the zone is set off.
std::optional<bool> Bot::GoStraightOnToTheZoneThatLetsASligOut(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    const Goap::Action& first = *re.mFirst;
    const Goap::Action*& doing = re.mDoing;

    // (AO: walks that lead to a walk into a zone that lets out a Slig to take over: straight on to that, so that it is taken
    // over however soon on the way he sets the zone off. The Rupture Farms return's path 2: the walk to 3437,233 stopped at
    // 3459, in the zone of 200 from 3448, which let Slig#5006 out with the step that was to take it over not begun; it came
    // under him, and he was shot on the drop to the floor of 333 eleven times.)
    if (mTask && doing == &first && !mIsAe)
    {
        const s32 zone = ZoneTakeOverAfterWalks(best, actions, domain, mKnow->mNav);
        if (zone >= 0)
        {
            doing = &actions[static_cast<std::size_t>(zone)];
            Log("the walks lead into a zone that lets out a Slig to take over: straight on to " + doing->mName);
            mTask = MakeTask(domain, *doing);
        }
    }
    return std::nullopt;
}

// Notes the task as begun: its action, since when, whether it is optional.
std::optional<bool> Bot::NoteTheTaskBegun(Replanning& re)
{
    Domain& domain = re.mDomain;
    const Goap::Action*& doing = re.mDoing;

    mTaskAction = doing->mName;
    mTaskTakeOver = !mIsAe && SavesMudokons() ? TakeOverKey(domain, *doing) : 0;
    mGoalStandFrames = 0;
    mSaveMissesAtTaskStart = mSaveMisses;
    mTaskBeganAt = static_cast<u32>(mAbe.mFrame);
    mTaskOptional = domain.mSteps[doing->mTag].mKind == StepKind::eRescue || domain.mSteps[doing->mTag].mKind == StepKind::eKill || domain.mSteps[doing->mTag].mKind == StepKind::eSickGather ||
                    domain.mSteps[doing->mTag].mKind == StepKind::eSickGroup || domain.mSteps[doing->mTag].mKind == StepKind::eTrapGather || domain.mSteps[doing->mTag].mKind == StepKind::eMudAside ||
                    domain.mSteps[doing->mTag].mKind == StepKind::eZapPulse || domain.mSteps[doing->mTag].mKind == StepKind::eBlindLedge;
    return std::nullopt;
}

// No task for the step (a switch that follows from others, a door a lock opens): wait for it, at the way out if that
// is the next step.
std::optional<bool> Bot::WaitWhenThereIsNoTask(Replanning& re)
{
    const s32& abeNode = re.mAbeNode;
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    const Goap::Action& first = *re.mFirst;

    if (!mTask)
    {
        // A switch that follows from others: it takes the game a moment
        if (++mLogicWaits > 40)
        {
            mFailedActions[first.mName] = 2;
            mLogicWaits = 0;
        }
        // (where the step after it is, if that is the way out: a door a slapped lock opens is waited for at the
        // door, got to quietly. Where he slapped it is where what guards it finds him.)
        s32 waitAt = -1;
        for (std::size_t i = 1; i < best.mSteps.size() && waitAt < 0; i++)
        {
            const DomainStep& next = domain.mSteps[actions[best.mSteps[i]].mTag];
            if (next.mKind == StepKind::eLogic)
            {
                continue;
            }
            if (next.mKind == StepKind::eExit && next.mEdge >= 0 && next.mEdge < static_cast<s32>(mKnow->mNav.Exits().size()))
            {
                waitAt = mKnow->mNav.Exits()[next.mEdge].mNode;
            }
            break;
        }
        if (waitAt >= 0 && waitAt != abeNode && !mWorld.mFleechesAwake.empty())
        {
            std::unique_ptr<GoToTask> go = std::make_unique<GoToTask>("wait for " + first.mName + " at the way out", [waitAt](s32 node)
                                                                      { return node == waitAt; });
            go->SetQuiet(true);
            mTask = std::move(go);
            return true;
        }
        mTask = std::make_unique<GoToTask>("wait for " + first.mName, [](s32)
                                           { return true; });
        mPilot.Start(Prim::Wait(15), mAbe);
        mPilotActive = true;
        mPilotForTask = true;
        return true;
    }
    return std::nullopt;
}

} // namespace BotAe
