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

namespace Bot {

// Lists the Mudokons this run saves (or kills), the cheapest first (fills goals).
std::optional<bool> Bot::ListTheMudokonsToSaveOrKill(Replanning& re)
{
    bool& flierFirst = re.mFlierFirst;

    // The goals in the order they matter: the Mudokons this ending rescues (the cheapest first), then the way out
    std::vector<GoalSpec>& goals = re.mGoals;
    u32 mudIndex = 0;
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon)
        {
            continue;
        }
        if (!e.mGone && mProfile.Rescues(mudIndex) && flierFirst)
        {
            mudIndex++;
            continue;
        }
        if (!e.mGone && mProfile.Rescues(mudIndex))
        {
            // (AE, saving them: not one given up on for setting out on it over and over with nothing saved)
            // (nor a sick one while he has no power to cure it: Domain::SickForNow. Necrum's path 3, till after the trials.)
            // (nor one in a secret area given up on: Bot::SecretFailed)
            if (SaveGoalSkipped(e))
            {
                mudIndex++;
                continue;
            }
            goals.push_back({"Save Mudokon#" + std::to_string(e.mId), {{Key::Mud(e.mId), 1}}, GoalId{GoalKind::eSaveMud, e.mId}});
        }
        // (AE, killing them: not one whose rescue sets a switch, a door's or a lift's: the way on can need it. The Mines' path 1,
        // #7005's rescue opens the slam door of sw101 at 2500: slapped dead, there was no way on, ka/k0)
        else if (!e.mGone && mProfile.Kills(mudIndex))
        {
            goals.push_back({"Kill Mudokon#" + std::to_string(e.mId), {{Key::Mud(e.mId), 2}}, GoalId{GoalKind::eKillMud, e.mId}});
        }
        mudIndex++;
    }
    return std::nullopt;
}

// AE, Barracks: ways banned for Sligs in the background open again once none is left on the screen.
std::optional<bool> Bot::OpenTheBannedWaysAgainOnceNoBackgroundSligIsLeft(Replanning& re)
{
    return std::nullopt;
}

// A Slig in the background on a screen where a task ran out of steps: burst it first, while that can be done.
std::optional<bool> Bot::BurstTheBackgroundSligsFirst(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::vector<GoalSpec>& goals = re.mGoals;

    // (AE, saving them, the Barracks: on a screen where a task ran out of steps under Sligs in the background, those Sligs
    // first, while that can be done: Bot::mZStalled. AO, saving them, anywhere: Domain's lone one in the background,
    // RuptureFarms' "chant and explode that tiny Slig in the background".)
    if (SavesMudokons() && mKnow)
    {
        std::vector<GoalSpec> bursts;
        for (const SligAt& slig : mWorld.mSligs)
        {
            const s32 cam = mKnow->mNav.CameraOf(slig.mX, slig.mY - 5);
            if (slig.mZShoot && !slig.mPossessed && slig.mId != 0 && mZStalled.count({mAbe.mLevel * 1000 + mAbe.mPath, cam}) != 0 &&
                Goap::Planner::Short(domain.mStart, {{Key::Mud(slig.mId), 2}}, actions) >= 0)
            {
                bursts.push_back({"Burst Slig#" + std::to_string(slig.mId), {{Key::Mud(slig.mId), 2}}, GoalId{}});
            }
        }
        if (!bursts.empty())
        {
            goals = bursts;
        }
    }
    return std::nullopt;
}

// AE, Barracks: with a flying Slig to take over, the orb over a rescue portal is burst first.
std::optional<bool> Bot::BurstTheOrbOverARescuePortalFirst(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    bool& flierFirst = re.mFlierFirst;
    std::vector<GoalSpec>& goals = re.mGoals;
    return std::nullopt;
}

// Estimates each goal and orders them nearest first (fills order, misses); a goal with no way is noted.
std::optional<bool> Bot::PutTheGoalsInOrderOfHowNearTheyLook(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::vector<GoalSpec>& goals = re.mGoals;

    // The ones that look nearest first: after a few that can be done the rest aren't worth the thinking
    std::vector<std::pair<s32, std::size_t>>& order = re.mOrder;
    std::string& unreachable = re.mUnreachable;
    re.mUnreachableSave = false;
    bool& unreachableSave = re.mUnreachableSave;
    mSaveMisses = 0;
    for (std::size_t i = 0; i < goals.size(); i++)
    {
        const s32 est = Goap::Planner::Short(domain.mStart, goals[i].second, actions);
        if (est < 0)
        {
            CantBeHadDiag(goals[i].first, goals[i].mId, actions, domain);
            unreachable += goals[i].first + ": can't be had from here; ";
            unreachableSave = unreachableSave || goals[i].mId.Is(GoalKind::eSaveMud);
            if (goals[i].mId.Is(GoalKind::eSaveMud))
            {
                mSaveMisses++;
            }
            continue;
        }
        order.push_back({est, i});
    }
    std::stable_sort(order.begin(), order.end());
    return std::nullopt;
}

// AE, Barracks: of the Mudokons saved at one bird portal, not the higher one first when another lies well below
// (lifts are ridden up).
std::optional<bool> Bot::NotTheHigherMudokonOfAPortalWhenAnotherLiesFarBelow(Replanning& re)
{
    std::vector<Goap::Action>& actions = re.mActions;
    std::vector<GoalSpec>& goals = re.mGoals;
    std::vector<std::pair<s32, std::size_t>>& order = re.mOrder;
    return std::nullopt;
}

} // namespace Bot
