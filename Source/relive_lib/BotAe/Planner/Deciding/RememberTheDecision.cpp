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

// Not trying a switch any more: exploring is over.
std::optional<bool> Bot::StopExploringWhenTheGoalIsNotASwitch(Replanning& re)
{
    GoalId& bestGoalId = re.mBestGoalId;

    if (!bestGoalId.Is(GoalKind::eTrySwitch))
    {
        mExploring = 0;
    }
    return std::nullopt;
}

// A new goal (not the plan kept from before): remember it, its name, its facts, and since when.
std::optional<bool> Bot::RememberTheGoalWhenItIsNew(Replanning& re)
{
    std::set<u32>& wantedNow = re.mWantedNow;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;
    bool& missedSave = re.mMissedSave;
    const bool& keptOn = re.mKeptOn;
    const std::size_t& openGoals = re.mOpenGoals;

    mPlanText.clear();
    if (!keptOn)
    {
        mKeptGoal = bestFacts;
        mKeptGoalName = bestGoal;
        mKeptGoalId = bestGoalId;
        mKeptForMudokon = !bestFacts.empty() && bestFacts[0].mKey >= 1000000;
        mKeptOpen = openGoals;
        mKeptWanted = wantedNow;
        mKeptMadeAt = mAbe.mFrame;
        mKeptLeftSaves = std::find(bestFacts.begin(), bestFacts.end(), Goap::Fact{Key::kExited, 1}) != bestFacts.end() && missedSave;
    }
    return std::nullopt;
}

// The power to go invisible is kept for a step ahead that wants him unseen, and chanted as late as can be (not in a
// path with security orbs: there it is used where it is got).
std::optional<bool> Bot::KeepTheInvisibilityForTheStepThatWantsHimUnseen(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;

    // The power to go invisible, and a step ahead that wants him unseen: kept for that, and used as late as can
    // be (it lasts some 390 frames and the way from there to safety is about that long): before that step or
    // the one that leads into it. Not in a path with security orbs: there it is used where it is got (the
    // screens after have an orb each, the walkthrough's "chant on this screen").
    mInvisSaved = false;
    mInvisChantNow = false;
    mInvisChantSoon = false;
    mInvisAtOnce = false;
    mInvisCross = false;
    mUnseenUse = 0;
    {
        bool orbs = false;
        for (const Entity& e : mWorld.mEntities)
        {
            orbs = orbs || (e.mKind == EntityKind::eSecurityOrb && !e.mGone);
        }
        std::size_t done = 0;
        // (the step at hand, if it is a crossing that ends where a Scrab gets at him: that one leads into it)
        bool leadsIn = false;
        for (std::size_t i = 0; !orbs && i < best.mSteps.size(); i++)
        {
            const Goap::Action& a = actions[best.mSteps[i]];
            if (done == 0 && domain.mSteps[a.mTag].mKind == StepKind::eCross && mKnow)
            {
                const NavNode& to = mKnow->mNav.Nodes()[mKnow->mNav.Edges()[domain.mSteps[a.mTag].mEdge].mTo];
                leadsIn = Domain::HuntedAt(mKnow->mNav, mWorld, to.mX, to.mY, to.mHalf);
            }
            bool unseen = false;
            for (const Goap::Fact& f : a.mPre)
            {
                unseen = unseen || (f.mKey == Key::kInvisNow && f.mValue == 1);
            }
            if (unseen)
            {
                mInvisSaved = true;
                // (a crossing: when it is the step at hand, and then where the way goes onto the Scrab's floor,
                // see GoToTask. Anything else: from the step before it as well, if that one ends on the Scrab's
                // floor. One that only leads over another Scrab's floor on its way does not: that floor is
                // crossed by its Scrab's beat, and the power kept for the thing itself.)
                const bool cross = domain.mSteps[a.mTag].mKind == StepKind::eCross;
                mInvisChantNow = done == 0 || (!cross && done == 1 && leadsIn);
                mInvisChantSoon = done <= 1;
                mUnseenUse = cross ? 0 : domain.mSteps[a.mTag].mEntity;
                mInvisCross = cross;
                break;
            }
            // (what the game does by itself is no step of his)
            done += domain.mSteps[a.mTag].mKind == StepKind::eLogic ? 0 : 1;
        }
    }
    return std::nullopt;
}

// A bone for Slogs is eaten in a couple of seconds: thrown just before the step that wants them fed, later by as many
// steps as do nothing to where he is.
std::optional<bool> Bot::ThrowTheBoneJustBeforeTheStepThatWantsTheSlogsFed(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;

    // A bone for Slogs is eaten in a couple of seconds: thrown just before the step that wants them fed, not where
    // the search happened to put it. Later by as many steps as do nothing to where he is and want nothing of it.
    // (Terminal 4: thrown first, with two levers a few floors up to pull before the way down to the Slogs.)
    for (std::size_t i = best.mSteps.size(); i-- > 0;)
    {
        const StepKind kind = domain.mSteps[actions[best.mSteps[i]].mTag].mKind;
        if (kind != StepKind::eFeedSlogs && kind != StepKind::eFeedAway)
        {
            continue;
        }
        const std::vector<Goap::Fact>& gives = actions[best.mSteps[i]].mEffects;
        std::size_t to = i;
        for (std::size_t j = i + 1; j < best.mSteps.size(); j++)
        {
            const Goap::Action& next = actions[best.mSteps[j]];
            bool stops = false;
            for (const Goap::Fact& pre : next.mPre)
            {
                for (const Goap::Fact& give : gives)
                {
                    stops = stops || pre.mKey == give.mKey;
                }
            }
            for (const Goap::Fact& effect : next.mEffects)
            {
                stops = stops || effect.mKey == Key::kRegion || effect.mKey == Key::kRocks;
            }
            stops = stops || next.mSpend.mKey == Key::kRocks;
            if (stops)
            {
                break;
            }
            to = j;
        }
        if (to != i)
        {
            std::rotate(best.mSteps.begin() + static_cast<std::ptrdiff_t>(i), best.mSteps.begin() + static_cast<std::ptrdiff_t>(i) + 1, best.mSteps.begin() + static_cast<std::ptrdiff_t>(to) + 1);
        }
    }
    return std::nullopt;
}

// AE, Brewery: a lever that has a Slig made is pulled after the farts the plan flies, where the plan can still be
// done that way.
std::optional<bool> Bot::PutTheBreweryLeversAfterTheFartsTheSligWalksInto(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;

    // (AE, saving them, in the brewery: a lever that has a Slig made pulled after the farts the plan flies, where the
    // plan is still done that way: the Slig walks the floor he goes back along from the machine. Zulag 9's third
    // executive office: Lever#9015 pulled, then the orb's fart from Brew#13005, and back up to the Glukkon by the
    // floor of 980 into the beat the made Slig walks, 1612..1762: shot at 1587, s22/brew/z9o65. The guide: "Fart and
    // possess it, then fly right and blow up the Chant Protector. Run and climb to the right upper ledge, jump the gap
    // on the right and pull the upper lever.")
    if (mIsAe && SavesMudokons() && mWorld.mBrewery && best.mFound && best.mSteps.size() > 1)
    {
        const auto valid = [&](const std::vector<s32>& steps)
        {
            Goap::State state = domain.mStart;
            for (s32 step : steps)
            {
                if (!Goap::Planner::Can(state, actions[step]))
                {
                    return false;
                }
                Goap::Planner::Do(state, actions[step]);
            }
            return state.HasAll(bestFacts);
        };
        for (std::size_t i = 0; i + 1 < best.mSteps.size(); i++)
        {
            const DomainStep& use = domain.mSteps[actions[best.mSteps[i]].mTag];
            const Entity* lever = use.mKind == StepKind::eUse ? mWorld.Find(use.mEntity) : nullptr;
            bool spawns = false;
            for (const Entity& e : lever && lever->mKind == EntityKind::eLever && lever->mSwitch > 1 ? mWorld.mEntities : NoneOf<Entity>())
            {
                spawns = spawns || (e.mKind == EntityKind::eSlig && !e.mGone && e.mSwitch == lever->mSwitch);
            }
            for (std::size_t j = best.mSteps.size(); spawns && j-- > i + 1;)
            {
                if (domain.mSteps[actions[best.mSteps[j]].mTag].mKind != StepKind::eFartBomb)
                {
                    continue;
                }
                std::vector<s32> moved = best.mSteps;
                std::rotate(moved.begin() + static_cast<std::ptrdiff_t>(i), moved.begin() + static_cast<std::ptrdiff_t>(i) + 1, moved.begin() + static_cast<std::ptrdiff_t>(j) + 1);
                if (valid(moved))
                {
                    if (actions[best.mSteps[0]].mName != mTaskAction)
                    {
                        Log(actions[best.mSteps[i]].mName + " after " + actions[best.mSteps[j]].mName + ": it has a Slig made");
                    }
                    best.mSteps = moved;
                    spawns = false;
                }
            }
        }
    }
    return std::nullopt;
}

// Writes down the plan's steps, its lift stops, and where the next two things to do are (what the walk and the tasks
// look at).
std::optional<bool> Bot::WriteDownThePlan(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;

    mKeptPlan.clear();
    mPlanLiftStops.clear();
    for (s32 stepIdx : best.mSteps)
    {
        mPlanText += (mPlanText.empty() ? "" : ", ") + actions[stepIdx].mName;
        mKeptPlan.push_back(actions[stepIdx].mName);
    }
    mPlanLiftStops = PlanLiftStops(best.mSteps, actions, domain, mKnow ? &mKnow->mNav : nullptr, mIsAe, SavesMudokons());
    // Where the next two things to do are (the crossings on the way to them don't count)
    mPlanNodes.clear();
    mPlanEntity = 0;
    mPlanThing.clear();
    for (s32 stepIdx : best.mSteps)
    {
        const DomainStep& planStep = domain.mSteps[actions[stepIdx].mTag];
        if (planStep.mKind == StepKind::eCross || planStep.mKind == StepKind::eLogic)
        {
            continue;
        }
        if (planStep.mKind == StepKind::eExit && planStep.mEdge >= 0 && planStep.mEdge < static_cast<s32>(mKnow->mNav.Exits().size()))
        {
            mPlanNodes.push_back(mKnow->mNav.Exits()[planStep.mEdge].mNode);
        }
        else if (const Entity* target = mWorld.Find(planStep.mEntity))
        {
            if (mPlanNodes.empty() && (planStep.mKind == StepKind::eUse || planStep.mKind == StepKind::eTimedDoor))
            {
                mPlanEntity = target->mId;
            }
            if (mPlanNodes.empty())
            {
                mPlanThing = actions[stepIdx].mName;
            }
            mPlanNodes.push_back(Domain::UseNode(mKnow->mNav, *target, nullptr));
        }
        else
        {
            mPlanNodes.push_back(-1);
        }
        if (mPlanNodes.size() >= 2)
        {
            break;
        }
    }
    return std::nullopt;
}

// Takes the plan's first action (fills first); notes whether giving the goal up would leave something to do, and
// whether the plan lost a flying Slig and cost Mudokons (then rewinds).
std::optional<bool> Bot::NoteWhetherGivingTheGoalUpWouldLeaveSomething(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;
    s32& plansFound = re.mPlansFound;

    mStockGoal = bestGoalId.Is(GoalKind::eStockUp);
    re.mFirst = &actions[best.mSteps[0]];
    const Goap::Action& first = *re.mFirst;
    // (AE, saving them: whether giving this plan's goal up would leave something to do, MayGiveUp: another goal has a plan, or
    // leaving does)
    if (mIsAe && SavesMudokons())
    {
        mOthersHavePlans = plansFound >= 2 || Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, actions).mFound;
        // (and, for an action Abe has died doing, whether the goal still has a plan without it: its deaths give it up only then)
        mAltFor.clear();
        if (mDiedDoing.count(first.mName) != 0)
        {
            mAltHas = PlanWithout(domain.mStart, bestFacts, actions, static_cast<std::size_t>(best.mSteps[0]));
            mAltFor = first.mName;
        }
    }
    // (AE, saving them: a flying Slig lost with its spawner off, and the plan made after it has Mudokons less to save than the plan
    // before: nothing of his sets the spawner on again, so the loss is taken back, not accepted. Zulag 2's #2005: both flying Sligs
    // gone, the five Mudokons of the path "can't be had from here" and the path left, nec/f_m11)
    if (mFlierLossAt != 0)
    {
        const s32 used = mLossRewinds[LossRewindKey(SavesMudokons(), mAbe.mLevel, mAbe.mPath, mFlierLossAction)];
        const u32 lossAt = mFlierLossAt;
        mFlierLossAt = 0;
        if (SavesMudokons() && LossCostsMudokons(mFlierLossMisses, mSaveMisses, used, 8))
        {
            const std::string keep = mTaskAction;
            mTaskAction = mFlierLossAction;
            WantLossRewind(lossAt, mFlierLossTaskBegan);
            mTaskAction = keep;
            Log("the flying Slig's loss costs " + std::to_string(mSaveMisses - mFlierLossMisses) + " Mudokons: rewound");
        }
    }
    return std::nullopt;
}

} // namespace BotAe
