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

#include "Weighing.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// Three goals have plans: the rest are not looked at.
std::optional<WeighingVerdict> Bot::StopWhenThreeGoalsHavePlans(Replanning& re, Weighing& weighing)
{
    s32& plansFound = re.mPlansFound;

    if (plansFound >= 3)
    {
        return WeighingVerdict::eStopWeighing;
    }
    return std::nullopt;
}

// The goal to weigh next, nearest first.
std::optional<WeighingVerdict> Bot::TakeTheNextGoal(Replanning& re, Weighing& weighing)
{
    std::vector<GoalSpec>& goals = re.mGoals;
    const std::pair<s32, std::size_t>& entry = *weighing.mEntry;

    weighing.mGoal = &goals[entry.second];
    return std::nullopt;
}

// AE, killing them: not while its death would take a sad Mudokon's hand with it.
std::optional<WeighingVerdict> Bot::SkipAKillWhoseDeathWouldBeHeardByASadMudokon(Replanning& re, Weighing& weighing)
{
    std::string& misses = re.mMisses;
    std::set<u32>& wantedNow = re.mWantedNow;
    bool& missedSave = re.mMissedSave;
    const GoalSpec& goal = *weighing.mGoal;

    // (AE, killing them: not while its death would take a sad hand with it, KillWaitsForHand)
    if (KillsLed() && mKnow && goal.second[0].mValue == 2 && goal.second[0].mKey > Key::Mud(0) && mGriefLet != mAbe.mLevel * 1000 + mAbe.mPath)
    {
        const Entity* victim = mWorld.Find(goal.second[0].mKey - Key::Mud(0));
        u32 hand = 0;
        for (const u32 key : victim && victim->mKind == EntityKind::eMudokon ? wantedNow : std::set<u32>{})
        {
            const Entity* h = mWorld.Find(key - Key::Mud(0));
            if (!h || h == victim || h->mKind != EntityKind::eMudokon || h->mGone)
            {
                continue;
            }
            const auto cam = [&](const Entity& e) { return mKnow->mNav.CameraOf(e.mLive ? e.mLiveX : e.CentreX(), (e.mLive ? e.mLiveY : e.mY2) - 5); };
            if (KillWaitsForHand(true, wantedNow.count(goal.second[0].mKey) != 0, h->mSad || (h->mLive && h->mMood == MudMood::eUpset), h->mHalf == victim->mHalf, cam(*victim), cam(*h)))
            {
                hand = h->mId;
                break;
            }
        }
        if (hand != 0)
        {
            misses += goal.first + ": its death would be heard by sad Mudokon#" + std::to_string(hand) + ", needed as it is; ";
            missedSave = missedSave || goal.mId.Is(GoalKind::eSaveMud);
            mGriefWaited = true;
            return WeighingVerdict::eSkipThisGoal;
        }
    }
    return std::nullopt;
}

// Something else has a use for this Mudokon as it is (its rescue sets a switch, or it is a hand for wheels): it is
// left for that.
std::optional<WeighingVerdict> Bot::SkipAMudokonSomethingElseNeedsAsItIs(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::string& misses = re.mMisses;
    bool& missedSave = re.mMissedSave;
    const bool& onlyWhatWasUsed = re.mOnlyWhatWasUsed;
    std::vector<Goap::Action>& unfailed = re.mUnfailed;
    const bool& brewSpare = re.mBrewSpare;
    const GoalSpec& goal = *weighing.mGoal;

    // Something else has a use for this Mudokon as it is (its rescue sets a switch, or it is one of the hands
    // for a set of wheels): it is left for that, whether or not the whole way out is known yet
    // (AE, with every Mudokon to save: only for what can't be had another way once it is saved, Domain::WantedAsItIs)
    const bool wanted = Domain::WantedAsItIs(domain.mStart, goal.second[0], actions, mIsAe && SavesMudokons(), brewSpare ? &unfailed : nullptr, onlyWhatWasUsed) || HandForExit(domain, goal.second[0]);
    if (wanted)
    {
        misses += goal.first + ": something else needs it as it is; ";
        missedSave = missedSave || goal.mId.Is(GoalKind::eSaveMud);
        return WeighingVerdict::eSkipThisGoal;
    }
    return std::nullopt;
}

// Looks for the plan that makes the goal true.
std::optional<WeighingVerdict> Bot::FindThePlanForTheGoal(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const GoalSpec& goal = *weighing.mGoal;

    weighing.mPlan = Goap::Planner::Find(domain.mStart, goal.second, actions);
    return std::nullopt;
}

// AO, saving them: a goal with no plan and a guessed way: planned by the guess, after any plan of its own.
std::optional<WeighingVerdict> Bot::PlanByTheGuessWhereTheGoalHasNoWay(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::map<u32, std::vector<Goap::Fact>>& guessedWays = re.mGuessedWays;
    const GoalSpec& goal = *weighing.mGoal;
    Goap::Plan& plan = weighing.mPlan;

    // (AO, saving them: none, and a guessed one: its way there, above)
    weighing.mGuessedWay = plan.mFound ? guessedWays.end() : guessedWays.find(goal.second[0].mKey);
    const std::map<u32, std::vector<Goap::Fact>>::iterator& guessedWay = weighing.mGuessedWay;
    if (guessedWay != guessedWays.end())
    {
        plan = Goap::Planner::Find(domain.mStart, guessedWay->second, actions);
        // (after any save with a plan of its own that strands nothing: a guess is for when the rest would leave it behind. The
        // Stock Yards' path 2: #10007's guessed way, cheaper than #8011's real plan, went first and he was shot past the portal)
        plan.mCost += kGuessedWayCost;
        Log(goal.first + ": no plan from here; by its guess, as the map has the Sligs there face, first to region " + std::to_string(guessedWay->second[0].mValue - 1) +
            (plan.mFound ? " (" + std::to_string(plan.mSteps.size()) + " steps)" : ": no way"));
    }
    return std::nullopt;
}

// AO, saving them: the plan is made again so that it does not kill Sligs that other goals need alive.
std::optional<WeighingVerdict> Bot::SpareTheSligsOtherGoalsWantAlive(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::vector<std::vector<Goap::Fact>>& aloneGoals = re.mAloneGoals;
    std::set<u32>& sligKeys = re.mSligKeys;
    std::map<u32, std::vector<Goap::Fact>>& guessedWays = re.mGuessedWays;
    const GoalSpec& goal = *weighing.mGoal;
    Goap::Plan& plan = weighing.mPlan;
    const std::map<u32, std::vector<Goap::Fact>>::iterator& guessedWay = weighing.mGuessedWay;

    weighing.mLeftNoPlan = false;
    bool& leftNoPlan = weighing.mLeftNoPlan;
    if (!mIsAe && SavesMudokons() && plan.mFound)
    {
        std::string why;
        plan = PlanSparingWantedSligs(domain.mStart, guessedWay != guessedWays.end() ? guessedWay->second : goal.second, actions, plan, aloneGoals, sligKeys, &why);
        if (!why.empty())
        {
            Log(goal.first + ": " + why);
            leftNoPlan = true;
        }
    }
    return std::nullopt;
}

// AE, saving them, where the search gave up after 5,000 states: looked for again in 200,000, not again for a while if
// that failed too.
std::optional<WeighingVerdict> Bot::SearchLongerWhereTheFirstSearchGaveUp(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const GoalSpec& goal = *weighing.mGoal;
    Goap::Plan& plan = weighing.mPlan;

    // (AE, saving them, the Brewery's path 20, Zulag 13: a Mudokon's rescue that 5,000 states don't find is looked for
    // again in 200,000, as the way off to path 15 is (longTrip). Seed 2 with the path 2 work: after a death on the way
    // to FootSwitch#5005, #1014 and #1017 got "search gave up after 5000 states" for the rest of the visit, were left,
    // and with them the Shrykull that opens path 15 (Secret 27): -5. Not again for a while once that failed too.)
    if (!plan.mFound && mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 20 &&
        plan.mGaveUp)
    {
        const u32 key = goal.second[0].mKey;
        const auto failed = mLongSearchFailed.find(key);
        if (failed == mLongSearchFailed.end() || mAbe.mFrame < failed->second || mAbe.mFrame - failed->second > 1500)
        {
            plan = Goap::Planner::Find(domain.mStart, goal.second, actions, 200000);
            Log(goal.first + ": the longer search " + (plan.mFound ? "found it, " + std::to_string(plan.mSteps.size()) + " steps" : "didn't find it either: " + plan.mMiss));
            if (plan.mFound)
            {
                mLongSearchFailed.erase(key);
            }
            else
            {
                mLongSearchFailed[key] = mAbe.mFrame;
            }
        }
    }
    return std::nullopt;
}

// AE, saving them: a plan that goes down where there is no coming back from is made again with the way back in its
// goal.
std::optional<WeighingVerdict> Bot::NotDownWhereThereIsNoComingBackUnlessTheWayBackIsPlanned(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::string& misses = re.mMisses;
    bool& missedSave = re.mMissedSave;
    std::map<u32, std::vector<Goap::Fact>>& guessedWays = re.mGuessedWays;
    const GoalSpec& goal = *weighing.mGoal;
    Goap::Plan& plan = weighing.mPlan;
    const std::map<u32, std::vector<Goap::Fact>>::iterator& guessedWay = weighing.mGuessedWay;

    // AE, a run that saves Mudokons: not down where there is no coming back from, unless the way back is planned with it.
    // The Mines' path 4: off 1612,460 into Secret 6 by the hop that hangs and lets go (NavInput::mSaves), whose way back
    // is the well up to the mine of 1812,460, there still: shut in. ("Blow up the mines ... then jump across the gap so
    // that you hang from the far edge.") Back to where the hop was from, with the rest of the goal.
    weighing.mFacts = guessedWay != guessedWays.end() ? guessedWay->second : goal.second;
    std::vector<Goap::Fact>& facts = weighing.mFacts;
    for (std::size_t k = 0; mIsAe && SavesMudokons() && mKnow && plan.mFound && k < plan.mSteps.size(); k++)
    {
        const Goap::Action& a = actions[plan.mSteps[k]];
        const DomainStep& st = domain.mSteps[a.mTag];
        if (st.mKind != StepKind::eCross || st.mEdge < 0)
        {
            continue;
        }
        const NavEdge& e = mKnow->mNav.Edges()[st.mEdge];
        const NavNode& from = mKnow->mNav.Nodes()[e.mFrom];
        if (e.mKind != EdgeKind::eHop || !e.mHung || mKnow->mNav.Nodes()[e.mTo].mY <= from.mY + 30)
        {
            continue;
        }
        s32 region = -1;
        for (const Goap::Fact& p : a.mPre)
        {
            region = p.mKey == Key::kRegion ? p.mValue : region;
        }
        if (region < 0 || Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, plan, actions), {{Key::kRegion, region}}, actions).mFound)
        {
            break;
        }
        facts.push_back({Key::kRegion, region});
        plan = Goap::Planner::Find(domain.mStart, facts, actions);
        if (!plan.mFound)
        {
            misses += goal.first + ": no coming back from it; ";
            missedSave = missedSave || goal.mId.Is(GoalKind::eSaveMud);
        }
        break;
    }
    if (!plan.mFound && facts.size() > goal.second.size())
    {
        return WeighingVerdict::eSkipThisGoal;
    }
    return std::nullopt;
}

// AE, saving them: with a Slog loose, a rescue that leaves no way out is planned again with the Slog seen to first.
std::optional<WeighingVerdict> Bot::SeeToTheLooseSlogBeforeARescueThatLeavesNoWayOut(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const bool& wayOut = re.mWayOut;
    const GoalSpec& goal = *weighing.mGoal;
    Goap::Plan& plan = weighing.mPlan;
    std::vector<Goap::Fact>& facts = weighing.mFacts;

    // (AE, saving them: with a Slog loose after him, a rescue that leaves him with no way out is planned again with the
    // Slog seen to first. Bonewerkz' Secret 23: up on the ledge at 2412,1141 with the Slog of 1562 under him, the plan
    // was the running jump in and the chant, with no coming back down onto its floor after; the bone under the crates
    // of 2525 first, as the walkthrough does, was never looked at, and all five were left.)
    if (mIsAe && SavesMudokons() && wayOut && plan.mFound && !plan.mSteps.empty() && domain.mStart.Has({Key::kSlogLoose, 1}) &&
        !Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, plan, actions), {{Key::kExited, 1}}, actions).mFound)
    {
        std::vector<Goap::Fact> withSlog = facts;
        withSlog.push_back({Key::kSlogLoose, 0});
        const Goap::Plan again = Goap::Planner::Find(domain.mStart, withSlog, actions);
        if (again.mFound && Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, again, actions), {{Key::kExited, 1}}, actions).mFound)
        {
            Log(goal.first + ": with the Slog seen to first, so that there is a way out after");
            plan = again;
            facts = withSlog;
        }
    }
    return std::nullopt;
}

// A rescue that leaves him with no way out is planned again with the way out in its goal, so that what the way out
// needs is done on the way.
std::optional<WeighingVerdict> Bot::PlanWithTheWayOutWhereARescueLeavesNone(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const bool& wayOut = re.mWayOut;
    std::map<u32, std::vector<Goap::Fact>>& guessedWays = re.mGuessedWays;
    const GoalSpec& goal = *weighing.mGoal;
    Goap::Plan& plan = weighing.mPlan;
    const std::map<u32, std::vector<Goap::Fact>>::iterator& guessedWay = weighing.mGuessedWay;
    std::vector<Goap::Fact>& facts = weighing.mFacts;

    // (AE, saving them: a rescue that leaves him with no way out is planned again with the way out in its goal, so that
    // what the way out needs is done on the way. FeeCo's path 5: #2008/#2009's portal floor at 880 is below falls with
    // no way back up, and the way on from there, 912,1240, needs Lever#2016 (sw154), up at 2162,460: pulled first, as
    // the run from the Mines did, the rescue has a way out; planned alone it was dropped, "no way out after 11 steps".)
    // (AO too: the Rupture Farms return's and Stock Yards' rescues that "the way out needs as it is", 8 of them)
    // (a guessed one's way out is the guess's, above)
    weighing.mByGuess = guessedWay != guessedWays.end();
    const bool& byGuess = weighing.mByGuess;
    if (SavesMudokons() && wayOut && !byGuess && plan.mFound && !plan.mSteps.empty() &&
        !Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, plan, actions), {{Key::kExited, 1}}, actions).mFound)
    {
        const Goap::Plan upTo = PlanWithWayOut(domain.mStart, facts, actions, !mIsAe);
        if (upTo.mFound)
        {
            Log(goal.first + ": planned with the way out, so that there is one after (" + std::to_string(upTo.mSteps.size()) + " steps)");
            plan = upTo;
        }
        else if (!mIsAe)
        {
            Log(goal.first + ": not planned with the way out either: " + upTo.mMiss + " (" + std::to_string(upTo.mExpanded) + " states)");
            // (AO, saving them: what the way out lacks, done as a goal of its own first, then the rescue: RuptureFarms' path 15,
            // #15016 and #15005 in Secret A: the way back up the hoist at 1564,693 needs Slig#2002 dead, which is plannable
            // alone; with both in one search the planner gave up at 5000 states)
            const Goap::Plan staged = PlanLackedFirst(domain.mStart, facts, plan, actions);
            if (staged.mFound)
            {
                Log(goal.first + ": planned in stages, what the way out lacks first (" + std::to_string(staged.mSteps.size()) + " steps)");
                plan = staged;
            }
            else
            {
                Log(goal.first + ": not planned in stages either:" + staged.mMiss);
            }
        }
    }
    return std::nullopt;
}

// Notes what the plan does: the goal came free, gains the Shrykull's power, lets Sligs out, wastes a spirit ring.
std::optional<WeighingVerdict> Bot::NoteWhatThePlanDoesToTheRest(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const GoalSpec& goal = *weighing.mGoal;
    Goap::Plan& plan = weighing.mPlan;

    weighing.mFreedGoal = mFreed.count(goal.second[0].mKey) != 0;
    // (saving them: a plan that sets off a Slig spawner, after any that doesn't: what it lets out is on the way to the rest.
    // The Rupture Farms return's path 16: #8005's rescue sets the switch of three chasing Sligs on the only floor west,
    // and the five there and path 15's thirteen were never had. PlanLetsOutSligs)
    // (AO, saving them: but a plan that has the Shrykull's power of a bird portal's group, before any that doesn't, and what it
    // lets out no matter: the Shrykull is for what comes. The Rupture Farms return's path 16, #6002 led to #8005 at the portal
    // of 2: "Three Sligs come running in from nowhere so quickly chant to kill them all"; gone west first for #1003, he
    // never came back for them.)
    weighing.mGainsShrykull = !mIsAe && SavesMudokons() && plan.mFound && PlanGainsShrykull(plan, actions, domain);
    const bool& gainsShrykull = weighing.mGainsShrykull;
    weighing.mLetsOut = SavesMudokons() && plan.mFound && !gainsShrykull && PlanLetsOutSligs(plan, actions, mWorld);
    // (AO, saving them: and a plan that lets a held ring go on a chant for something else, after any that doesn't: it is had
    // for what only it does. The Rupture Farms return's path 16: brought in for Mine#6022 by #6002, it went on the take-over of
    // Slig#7012 on the way west, and #6002 and #8005's Shrykull were never had.)
    weighing.mWastesRing = !mIsAe && SavesMudokons() && plan.mFound && PlanWastesRing(plan, actions, domain);
    return std::nullopt;
}

// AO, saving them: the other rescues that have a plan, which this plan must not leave with no way to them.
std::optional<WeighingVerdict> Bot::ListTheOtherRescuesThePlanMustNotStrand(Replanning& re, Weighing& weighing)
{
    std::vector<GoalSpec>& goals = re.mGoals;
    const GoalSpec& goal = *weighing.mGoal;
    Goap::Plan& plan = weighing.mPlan;

    // (AO, saving them: and a plan after which another save goal with a plan now has none comes after every plan that strands
    // nothing: what is left behind it can't be come back for. The Rupture Farms return's path 15: #1003's rescue in the far
    // west sets the switch of door 9001, the only way back east, and HEAD's first goal there was that one, with ten to save
    // behind the door. Domain::StrandsSaves)
    std::vector<std::vector<Goap::Fact>>& otherSaves = weighing.mOtherSaves;
    for (const auto& g : !mIsAe && SavesMudokons() && plan.mFound && goal.mId.Is(GoalKind::eSaveMud) ? goals : NoneOf<GoalSpec>())
    {
        if (&g != &goal && g.mId.Is(GoalKind::eSaveMud))
        {
            otherSaves.push_back(g.second);
        }
    }
    return std::nullopt;
}

// AO, saving them: the rescues planned only by a guess.
std::optional<WeighingVerdict> Bot::ListTheOtherRescuesOnlyAGuessHasAWayTo(Replanning& re, Weighing& weighing)
{
    std::vector<std::vector<Goap::Fact>>& guessedSaves = re.mGuessedSaves;
    const GoalSpec& goal = *weighing.mGoal;
    std::vector<std::vector<Goap::Fact>>& otherSaves = weighing.mOtherSaves;

    // (and the saves planned only by a guess, by the guessed domain's actions)
    std::vector<std::vector<Goap::Fact>>& otherGuessed = weighing.mOtherGuessed;
    for (const std::vector<Goap::Fact>& g : !otherSaves.empty() ? guessedSaves : NoneOf<std::vector<Goap::Fact>>())
    {
        if (g != goal.second)
        {
            otherGuessed.push_back(g);
        }
    }
    return std::nullopt;
}

// AO, saving them: a plan after which another rescue has no way to it comes after every plan that strands nothing.
std::optional<WeighingVerdict> Bot::PutAPlanAfterTheOthersWhenItLeavesARescueWithNoWay(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::vector<Goap::Action>& guessActions = re.mGuessActions;
    const GoalSpec& goal = *weighing.mGoal;
    Goap::Plan& plan = weighing.mPlan;
    std::vector<std::vector<Goap::Fact>>& otherSaves = weighing.mOtherSaves;
    std::vector<std::vector<Goap::Fact>>& otherGuessed = weighing.mOtherGuessed;

    // (AO, saving them: a grenade errand to another path is not a way a plan may count on to leave another save to be had after it:
    // the ways the others are got to are those without. The Rupture Farms return's path 15, #1003's plan west shuts the door of
    // 2462 behind him and #15001's rocks are in the sack on this side: with the errand counted, #1003 first stranded nothing,
    // and the errand out by path 18 died at 276,317 and was given up, with #15000 and #15001 left, all four seeds.)
    weighing.mStrandsSaves = !otherSaves.empty() && (Domain::StrandsSavesWithoutErrands(domain.mStart, plan, actions, domain.mSteps, otherSaves) ||
                                                (!otherGuessed.empty() && Domain::StrandsSaves(domain.mStart, plan, actions, otherGuessed, &guessActions)));
    bool& strandsSaves = weighing.mStrandsSaves;
    if (strandsSaves)
    {
        Log(goal.first + ": its plan leaves another save with no way to it: after the others");
    }
    return std::nullopt;
}

// AO, saving them: the same where it is the way a guessed rescue starts by that is gone.
std::optional<WeighingVerdict> Bot::PutAPlanAfterTheOthersWhenItLeavesAGuessedWayWithNoWay(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::map<u32, std::vector<Goap::Fact>>& guessedWays = re.mGuessedWays;
    const GoalSpec& goal = *weighing.mGoal;
    Goap::Plan& plan = weighing.mPlan;
    const bool& byGuess = weighing.mByGuess;
    std::vector<std::vector<Goap::Fact>>& otherSaves = weighing.mOtherSaves;
    bool& strandsSaves = weighing.mStrandsSaves;

    // (and a plan of its own after which the way a guessed save starts by, there now, is gone: the guess has no plan to
    // lose, only that way. The Rupture Farms return's path 15, #12009 and #12010 rescued and Slig#3009 dead: #1003's plan
    // west sets the switch that shuts door 9001 behind him, the guess for #13011 and #14006 in the east was "first to
    // region 21", and both were left: 42 of 44.)
    if (!strandsSaves && !byGuess && !otherSaves.empty())
    {
        const Goap::State then = Goap::Planner::Apply(domain.mStart, plan, actions);
        for (const std::pair<const u32, std::vector<Goap::Fact>>& way : guessedWays)
        {
            if (way.first != goal.second[0].mKey && !way.second.empty() && !then.HasAll(way.second) && Goap::Planner::Short(then, way.second, actions) < 0 &&
                Goap::Planner::Short(domain.mStart, way.second, actions) >= 0)
            {
                strandsSaves = true;
                Log(goal.first + ": its plan leaves a guessed save's way with no way to it: after the others");
                break;
            }
        }
    }
    return std::nullopt;
}

// AO, saving them: the same where the plan kills a Slig and another rescue's plan is gone after it.
std::optional<WeighingVerdict> Bot::PutAPlanThatKillsASligAfterTheOthersWhenItLeavesARescueWithNoPlan(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const GoalSpec& goal = *weighing.mGoal;
    Goap::Plan& plan = weighing.mPlan;
    bool& leftNoPlan = weighing.mLeftNoPlan;
    const bool& byGuess = weighing.mByGuess;
    std::vector<std::vector<Goap::Fact>>& otherSaves = weighing.mOtherSaves;
    bool& strandsSaves = weighing.mStrandsSaves;

    // (and one that kills a Slig and after which another save's plan from here is gone all the same, by a search and not
    // the estimate, whatever took it: the Slig-sparing plan could not spare it. The Rupture Farms return's path 15, seed 1
    // with Slig#3009 out and seen: #1003's plan west has to take Slig#3009 over to get by it and shuts door 9001 behind
    // him; #18022 and #18023, which had a plan, "can't be had from here" from then on, 80 of 82.)
    if (!strandsSaves && leftNoPlan && !byGuess && !otherSaves.empty())
    {
        const Goap::State then = Goap::Planner::Apply(domain.mStart, plan, actions);
        for (const std::vector<Goap::Fact>& other : otherSaves)
        {
            if (!other.empty() && !then.HasAll(other) && Goap::Planner::Find(domain.mStart, other, actions).mFound && !Goap::Planner::Find(then, other, actions).mFound)
            {
                strandsSaves = true;
                Log(goal.first + ": its plan kills a Slig and leaves another save no plan: after the others");
                break;
            }
        }
    }
    return std::nullopt;
}

// AO, saving them: a plan that goes one way only, away from a rescue that is one step from here, comes after the
// plans that do not.
std::optional<WeighingVerdict> Bot::PutAPlanThatGoesAwayFromANearbySaveAfterTheOthers(Replanning& re, Weighing& weighing)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const GoalSpec& goal = *weighing.mGoal;
    Goap::Plan& plan = weighing.mPlan;
    std::vector<std::vector<Goap::Fact>>& otherSaves = weighing.mOtherSaves;
    bool& strandsSaves = weighing.mStrandsSaves;

    // (AO, saving them: and below that, a plan that goes one way only away from a save that is one step from here now, after the
    // plans that don't: that save first. The Rupture Farms return's path 15: past the way in, #4004 and #4005 free to be led to
    // the portal by the lift, and the west taken first for #1005 at 1640 against 2077, by the walk 4336,213->3687,216 that
    // only comes back east past the Slig placed facing that edge; both never had on any seed, c104a. "Now go to the right
    // where you can lead Mudokons 66-67 to the Bird Portal back by the elevator before returning to this area".)
    weighing.mLeavesAtHand = !strandsSaves && !otherSaves.empty() && Domain::LeavesAtHand(domain.mStart, plan, actions, otherSaves);
    const bool& leavesAtHand = weighing.mLeavesAtHand;
    if (leavesAtHand)
    {
        Log(goal.first + ": its plan goes one way away from a save that is one step from here: after the others");
    }
    return std::nullopt;
}

} // namespace BotAe
