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

// AE, Barracks: the plan is a rescue by the secret's flying Slig: a door's errand that can be done goes before it
// (fills secretBest).
std::optional<bool> Bot::NoteWhenThePlanIsASecretsFlyingSligRescue(Replanning& re)
{
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;

    // (AE, saving them, the Barracks' path 14: a rescue by Secret 20's flying Slig, Domain::Builder::SecretFlierPulls, is not
    // to be had before a door's errand that can be: that, and the rest of the path it opens, first. Gone for first, the
    // flying Slig over the secret threw at him on his way down into it, and the blast scared off its bird portal's doves,
    // s20/runs/n5s1. "Don't leave yet, though, because there's a secret".)
    re.mSecretBest = false;
    bool& secretBest = re.mSecretBest;
    if (mIsAe && SavesMudokons() && mWorld.mBarracks && mAbe.mPath == 14 && best.mFound)
    {
        for (const s32 k : best.mSteps)
        {
            secretBest = secretBest || actions[static_cast<std::size_t>(k)].mName.find("(the map's flying Slig)") != std::string::npos;
        }
    }
    return std::nullopt;
}

// AO: out for a spirit ring for another path: got here, and back with it.
std::optional<bool> Bot::FetchTheRingForAnotherPath(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;

    // (AO: out for a ring for another path, eRingFetch: got here, and back with it)
    if (PlanRingErrand(domain, actions, best))
    {
        bestGoal = mWorld.mRing ? "Back to path " + std::to_string(mRingErrand.mBack) + " with the ring" : "Get the ring for path " + std::to_string(mRingErrand.mBack);
        bestGoalId = GoalId{};
        bestFacts = mWorld.mRing ? std::vector<Goap::Fact>{{Key::kExited, 1}} : std::vector<Goap::Fact>{{Key::kRing, 1}, {Key::kExited, 1}};
    }
    return std::nullopt;
}

// AO: out for grenades for another path: on to a boom machine, stocked up there, and back with them.
std::optional<bool> Bot::FetchGrenadesForAnotherPath(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;

    // (AO: out for grenades for another path, eGrenadeFetch: on to a boom machine, stocked up there, and back with them)
    std::vector<Goap::Fact>& errandFacts = re.mErrandFacts;
    if (PlanGrenadeErrand(domain, actions, best, errandFacts))
    {
        bestGoal = mWorld.mRocks > 0 ? "Back to path " + std::to_string(mGrenadeErrand.mBack) + " with grenades" : "Get grenades for path " + std::to_string(mGrenadeErrand.mBack);
        bestGoalId = GoalId{};
        bestFacts = errandFacts;
    }
    return std::nullopt;
}

// What a door of another path wants and can be set here is what he is in this path for: the switch is planned for,
// and taken if cheaper than the plan found.
std::optional<bool> Bot::SetTheSwitchADoorOfAnotherPathWants(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;
    bool& secretBest = re.mSecretBest;
    std::vector<Goap::Fact>& errandFacts = re.mErrandFacts;
    std::vector<std::vector<Goap::Fact>>& aloneGoals = re.mAloneGoals;
    std::set<u32>& sligKeys = re.mSligKeys;

    // What a door of another path wants and can be set here: that is what he is in this path for
    for (const s32 sw : best.mFound && !secretBest ? std::vector<s32>() : mLevel.Wanted(mAbe.mPath))
    {
        const std::vector<Goap::Fact> facts{{Key::Switch(sw), 1}};
        if (mWorld.Switch(sw) != 0)
        {
            continue;
        }
        // (one given up on for want of a way is taken up again when there is one: the Scrabanian Temple's path 4, the
        // torch's lever on the ledge of camera 6, given up below and got to by the well up to the ledge next to it. AO
        // only: the AE run's errands given up stay so, its Brewery is gone through that way.)
        const bool givenUp = mErrandsLeft.count({mAbe.mLevel * 1000 + mAbe.mPath, sw}) != 0;
        if (givenUp && mIsAe)
        {
            continue;
        }
        Goap::Plan plan = Goap::Planner::Find(domain.mStart, facts, actions);
        if (!mIsAe && SavesMudokons() && plan.mFound)
        {
            std::string why;
            plan = PlanSparingWantedSligs(domain.mStart, facts, actions, plan, aloneGoals, sligKeys, &why);
            if (!why.empty())
            {
                Log("Set switch " + std::to_string(sw) + " for a door of another path: " + why);
            }
        }
        if (plan.mFound && mErrandsLeft.erase({mAbe.mLevel * 1000 + mAbe.mPath, sw}) != 0)
        {
            Log("a way to set switch " + std::to_string(sw) + " for the door of another path after all");
        }
        const std::vector<Goap::Fact>& errandFacts = facts;
        if (plan.mFound && !plan.mSteps.empty() && (!best.mFound || secretBest || plan.mCost < best.mCost))
        {
            if (secretBest)
            {
                Log("the door's errand of switch " + std::to_string(sw) + " before " + bestGoal + ", by Secret 20's flying Slig");
            }
            secretBest = false;
            best = plan;
            bestGoal = "Set switch " + std::to_string(sw) + " for a door of another path";
            bestGoalId = GoalId{GoalKind::eSetSwitch, static_cast<u32>(sw)};
            bestFacts = errandFacts;
        }
    }
    return std::nullopt;
}

// AO: a Bell Song to learn here, nearer than the door's errand, goes first: the way out is by its bells.
std::optional<bool> Bot::LearnTheBellSongFirst(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;

    // (AO: the Bell Song first, where there is one to learn here nearer than the door's errand: the way out is by its
    // bells, and the errand may be past what is not to be gone back over. The Scrabanian Temple's path 5: the stone by the
    // door he came in at, fetched after the torch back over the floor of the Scrab lured down for it. Not one further
    // on: path 2's is past the torch, and the torch first is the way back out by the door he came in at.)
    for (const Entity& stone : best.mFound && bestGoalId.Is(GoalKind::eSetSwitch) && !mIsAe ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (stone.mKind != EntityKind::eHandStone || stone.mSwitch <= 1 || mWorld.Switch(stone.mSwitch) != 0)
        {
            continue;
        }
        const std::vector<Goap::Fact> facts{{Key::Switch(stone.mSwitch), 1}};
        const Goap::Plan plan = Goap::Planner::Find(domain.mStart, facts, actions);
        if (plan.mFound && !plan.mSteps.empty() && plan.mCost < best.mCost)
        {
            best = plan;
            bestGoal = "Learn the Bell Song of switch " + std::to_string(stone.mSwitch) + " first";
            bestGoalId = GoalId{};
            bestFacts = facts;
        }
    }
    return std::nullopt;
}

// AO: the moving bombs a grenade can get at their stoppers are got first, one at a time, the cheapest first, where
// the door's errand is still to come.
std::optional<bool> Bot::BlowUpTheMovingBombsBeforeTheErrand(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;

    // (AO: the moving bombs a grenade can get at their stoppers, got first where the door's errand is still to be had after
    // it: Zulag 3's Door #2, path 5, "throw a grenade to blow up a mine ... When both mines are gone, continue to the right".
    // Timed past them instead, the mine of the left gap (#1008, always going) killed him on every way up and down by the
    // lever, and the one the lever sets going (#1006) on the jump over the right gap; the bans that left gave the errand up,
    // and he went back and forth into path 13 till that was the end. From the ledge he comes in on, the left one is got
    // before the lever, and the right one after it, from there too.)
    // (and so for a rescue: the same door's Mudokon, #2010 at 1339, is got to over the gap the right one flies in and led back
    // over it, "jump the gap and have the Mudokon drop down and follow you". Timed past them, the jumps to 565 killed him up to
    // 70 times and were given up, and he left without it: saved in 4 of path 5's 32 cases (with their grenades), 32 with this.)
    for (s32 once = 0; once < 1 && best.mFound && MovingBombsFirstFor(mIsAe, bestGoal, bestGoalId); once++)
    {
        std::vector<Goap::Fact> gone;
        for (const Goap::Action& a : actions)
        {
            if (domain.mSteps[a.mTag].mKind != StepKind::eGrenadeOrb || a.mName.rfind("Burst a grenade by the moving bomb #", 0) != 0)
            {
                continue;
            }
            for (const Goap::Fact& f : a.mEffects)
            {
                if (!domain.mStart.Has(f) && std::find(gone.begin(), gone.end(), f) == gone.end())
                {
                    gone.push_back(f);
                }
            }
        }
        // (one at a time, the one with the cheapest plan first: the left one, got from where he stands, before the lever.
        // Planned for both at once, the lever came first, and the way down to it by the left one killed him 12 times.)
        Goap::Plan cheapest;
        std::vector<Goap::Fact> cheapestFacts;
        for (const Goap::Fact& f : gone)
        {
            const std::vector<Goap::Fact> want{f};
            const Goap::Plan blowUp = Goap::Planner::Find(domain.mStart, want, actions);
            // (and not by a way timed past one of them: that is what it is to spare him)
            bool past = false;
            for (const s32 a : blowUp.mFound ? blowUp.mSteps : NoneOf<s32>())
            {
                past = past || actions[static_cast<std::size_t>(a)].mName.find("past the moving bomb") != std::string::npos;
            }
            if (!blowUp.mFound || blowUp.mSteps.empty() || past || (cheapest.mFound && blowUp.mCost >= cheapest.mCost) ||
                !Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, blowUp, actions), bestFacts, actions).mFound)
            {
                continue;
            }
            cheapest = blowUp;
            cheapestFacts = want;
        }
        if (cheapest.mFound)
        {
            best = cheapest;
            bestGoal = "Blow up the moving bombs first";
            bestGoalId = GoalId{};
            bestFacts = cheapestFacts;
        }
    }
    return std::nullopt;
}

// While a switch that a door of this path wants is still to be set, the way out is not what he wants: he looks for a
// way to the switch (fills errandOpen).
std::optional<bool> Bot::NoteWhetherADoorsSwitchIsStillToBeSet(Replanning& re)
{
    // (and while one of them is still to be set here, the way out is not what he wants: he looks for a way to it)
    re.mErrandOpen = false;
    bool& errandOpen = re.mErrandOpen;
    for (const s32 sw : mLevel.Errands(mAbe.mPath))
    {
        // (not one a tasks door here sets by itself once its hubs are on: the way out through that door is the way
        // to it, and nothing else is. The Scrab vault's path 8: 176 is its door's own, its hubs two slap locks;
        // kept from the way out for it, he went trying levers over the Scrab's floor instead.)
        bool doorsOwn = false;
        for (const Entity& e : mWorld.mEntities)
        {
            doorsOwn = doorsOwn || (e.mKind == EntityKind::eSwitchLogic && e.mSwitch >= 256 && e.mState == sw);
        }
        errandOpen = errandOpen || (!doorsOwn && mWorld.Switch(sw) == 0 && mErrandsLeft.count({mAbe.mLevel * 1000 + mAbe.mPath, sw}) == 0);
    }
    return std::nullopt;
}

// Electric walls are on across a floor of Sligs they have not got yet: waiting for that comes first, whatever else
// there is to do.
std::optional<bool> Bot::LetTheElectricWallsGetTheSligsFirst(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;

    // Electric walls on across the floor of Sligs they have not got yet: that first, whatever else there is to do.
    // What turned them on may be turned back by the next thing done (Bonewerkz' first annex: "When both Sligs
    // are vaporized, chant to free him. This will also turn the electric walls back off.")
    if (!best.mFound)
    {
        for (std::size_t i = 0; i < actions.size(); i++)
        {
            if (domain.mSteps[actions[i].mTag].mKind == StepKind::eZapWait && Goap::Planner::Can(domain.mStart, actions[i]))
            {
                best.mFound = true;
                best.mSteps = {static_cast<s32>(i)};
                best.mCost = actions[i].mCost;
                bestGoal = "Let the walls get the Sligs";
                bestGoalId = GoalId{};
                bestFacts = actions[i].mEffects;
                break;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
