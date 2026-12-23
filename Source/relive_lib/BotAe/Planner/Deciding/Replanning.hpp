#pragma once

#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../Goap.hpp"
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace BotAe {

// What the rules of Bot::Replan hand on to each other: made in the order of the rules, read only by the rules behind the one that makes it
// (Planner/Deciding/Rules.cpp has the order, and each rule says what it is for).
struct Replanning final
{
    BaseMap& mMap;

    // What is known: made at the top, read to the end
    const PathKnowledge* mKnow{};   // what the bot knows of this path (the map, the nav graph) (made by FindWhereHeIsAndNoteGrenadeTargets)
    s32 mAbeNode{};   // the map cell he stands on (made by FindWhereHeIsAndNoteGrenadeTargets)
    s32 mMines{};   // how many mines are live (made by AllowThrowsAgainWhenAMineIsGone)
    Domain mDomain{};   // what exists on this path and what each action does (made by BuildWhatCanBeDone)
    std::vector<Goap::Action> mActions{};   // the actions he can use now (built again when ways are allowed again) (made by BuildWhatCanBeDone)

    // What he could want
    bool mFlierFirst{};   // a flying Slig let out on his screen that the plan has to take over (made by LookForAFlyingSligLetOutOnHisScreen)
    std::vector<GoalSpec> mGoals{};   // the goals: a Mudokon to save or kill, and their facts (made by ListTheMudokonsToSaveOrKill)
    std::vector<std::pair<s32, std::size_t>> mOrder{};   // the goals nearest first (cost, index into goals) (made by PutTheGoalsInOrderOfHowNearTheyLook)
    std::string mUnreachable{};   // the goals that have no way at all, for the log (made by PutTheGoalsInOrderOfHowNearTheyLook)
    bool mUnreachableSave{};   // one of them is a rescue (made by PutTheGoalsInOrderOfHowNearTheyLook)
    std::string mMisses{};   // why each goal without a plan has none, for the log (made by KeepThePlanInHandUnlessAMudokonIsFreeNow)
    std::set<u32> mWantedNow{};   // the Mudokons left as they are for something else (made by KeepThePlanInHandUnlessAMudokonIsFreeNow)

    // What was found: the ways out
    Goap::Plan mWithBones{};   // the way out with a bag of bones (made by LookForABagOfBonesWayOut)
    Goap::Plan mRideOut{};   // the way out riding (made by LookForAWayOutRiding)
    bool mLookFirst{};   // look on foot before leaving with the beast (made by DecideToLookRoundBeforeLeavingWithTheBeast)
    Goap::Plan mEndGame{};   // the way to the end of the game (made by LookForTheEndOfTheGame)
    Goap::Plan mSideTrip{};   // the way out by a side trip (made by LookForASideTripWayOut)
    Goap::Plan mLeave{};   // the way out that was chosen (made by ChooseTheWayOut)
    bool mWayOut{};   // there is one (made by ChooseTheWayOut)

    // What is decided: the plan and the goal it is for
    Goap::Plan mBest{};   // the plan so far: the one kept, then the best of the goals weighed (made by KeepThePlanInHandUnlessAMudokonIsFreeNow)
    std::string mBestGoal{};   // the name of the goal it is for (made by NoteWhatTheKeptPlanIs)
    GoalId mBestGoalId{};   // the goal's kind and subject (made by NoteWhatTheKeptPlanIs)
    std::vector<Goap::Fact> mBestFacts{};   // what the goal wants made true (made by FindTheGoalsOneSligsKillsAreWeighedAgainst)
    bool mMissedSave{};   // a rescue is among the goals with no plan (made by NoteWhatTheKeptPlanIs)
    bool mKeptOn{};   // the plan is the one kept from before (made by NoteWhatTheKeptPlanIs)
    std::size_t mOpenGoals{};   // how many goals are open (made by NoteWhatTheKeptPlanIs)
    s32 mPlansFound{};   // how many goals have a plan (made by FindTheGoalsOneSligsKillsAreWeighedAgainst)
    bool mSecretBest{};   // the plan is a rescue by a secret's flying Slig (made by NoteWhenThePlanIsASecretsFlyingSligRescue)
    std::vector<Goap::Fact> mErrandFacts{};   // what the grenade errand wants made true (made by FetchGrenadesForAnotherPath)
    bool mErrandOpen{};   // a switch a door of this path wants is still to be set (made by NoteWhetherADoorsSwitchIsStillToBeSet)

    // What the weighing of the goals needs
    std::vector<std::vector<Goap::Fact>> mAloneGoals{};   // the goals a Slig's kills are weighed against (made by FindTheGoalsOneSligsKillsAreWeighedAgainst)
    std::set<u32> mSligKeys{};   // the Sligs that are taken over (made by FindTheGoalsOneSligsKillsAreWeighedAgainst)
    std::map<u32, std::vector<Goap::Fact>> mGuessedWays{};   // the way to a goal by a guess of where the Sligs face (made by PlanAgainWithFarPairsOfSligsTrusted)
    std::vector<std::vector<Goap::Fact>> mGuessedSaves{};   // the rescues that only a guess has a way to (made by PlanAgainWithFarPairsOfSligsTrusted)
    std::vector<Goap::Action> mGuessActions{};   // the actions the guess allows (made by PlanAgainWithFarPairsOfSligsTrusted)
    bool mOnlyWhatWasUsed{};   // FeeCo: only the actions used before (made by LeaveOutActionsThatFailedBefore)
    std::vector<Goap::Action> mUnfailed{};   // the actions that did not fail before (made by LeaveOutActionsThatFailedBefore)
    bool mBrewSpare{};   // Brewery: the spare ones are left in (made by LeaveOutActionsThatFailedBefore)
    bool mTookFreed{};   // a freed Mudokon was weighed first (made by NoteWhatTheKeptPlanIs)
    bool mBestLetsOut{};   // the best plan so far lets Sligs out (made by NoteWhatTheKeptPlanIs)
    bool mBestWastesRing{};   // the best plan so far wastes a spirit ring (made by NoteWhatTheKeptPlanIs)
    bool mBestGainsShrykull{};   // the best plan so far gains the Shrykull (made by NoteWhatTheKeptPlanIs)
    bool mBestStrandsSaves{};   // the best plan so far strands rescues (made by NoteWhatTheKeptPlanIs)
    bool mBestLeavesAtHand{};   // the best plan so far leaves Mudokons at hand (made by NoteWhatTheKeptPlanIs)

    // What starts the task
    const Goap::Action* mFirst{};   // the plan's first action (made by NoteWhetherGivingTheGoalUpWouldLeaveSomething)
    const Goap::Action* mDoing{};   // the action the task is made for: the first, or the last of several joined (made by JoinTheCrossingsWhenACrowdIsAfterHim)
};

} // namespace BotAe
