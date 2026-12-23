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
        else if (!e.mGone && mProfile.Kills(mudIndex) && !(mIsAe && e.mSwitch > 1))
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
    // (AE, saving them, the Barracks: the ways banned for the Sligs in the background of a screen open again once none of
    // those is left. Block 1: the fall 987,340 -> 1012,420 banned under #5009 and the other, which a take-over then burst;
    // the way #5016 had to follow him down to the portal stayed shut, "no way the ones following him can come by".)
    if (mIsAe && SavesMudokons() && mWorld.mBarracks && mKnow)
    {
        for (auto it = mZBans.begin(); it != mZBans.end();)
        {
            if (it->first.first != mAbe.mLevel * 1000 + mAbe.mPath)
            {
                ++it;
                continue;
            }
            bool left = false;
            for (const SligAt& slig : mWorld.mSligs)
            {
                left = left || (slig.mZShoot && !slig.mPossessed && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == it->first.second);
            }
            if (left)
            {
                ++it;
                continue;
            }
            for (const s32 edge : it->second)
            {
                mKnow->mBannedEdges.erase(edge);
            }
            Log("the Sligs in the background of camera " + std::to_string(it->first.second) + " are gone: " + std::to_string(it->second.size()) + " ways banned for them open again");
            it = mZBans.erase(it);
        }
    }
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
    if (SavesMudokons() && (!mIsAe || mWorld.mBarracks) && mKnow)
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

    // (AE, saving them, the Barracks: a flying Slig let out on his screen for the plan, and an orb over a rescue portal it
    // can burst by: that first, while the screen on the way to it has no other flying Slig. The Barracks' path 14: let out
    // by the lever of 210, it went to pull the lever of 214 first, which lets out another on that lever's screen; on to the
    // orb #5001 after, it met that one and the one of the orb's screen, and was shot every time. Guide: "Fly the Slig to
    // the right and blow up the other Sligs you encounter, then ... pull the lever".)
    if (flierFirst && mIsAe && SavesMudokons() && mWorld.mBarracks && mKnow)
    {
        std::vector<GoalSpec> orbs;
        for (const Entity& orb : mWorld.mEntities)
        {
            if (orb.mKind != EntityKind::eSecurityOrb || orb.mGone)
            {
                continue;
            }
            const std::vector<Goap::Fact> gone{{Key::Switch(World::HazardSwitch(orb.mId)), 1}};
            if (Goap::Planner::Short(domain.mStart, gone, actions) >= 0)
            {
                orbs.push_back({"Burst SecurityOrb#" + std::to_string(orb.mId) + " with the flying Slig first", gone, GoalId{}});
            }
        }
        if (!orbs.empty())
        {
            goals = orbs;
        }
    }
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

    // (AE, saving them, the Barracks: of the Mudokons saved at the bird portal of the cheapest one, not that one where another
    // lies well below it: the Barracks' lifts are ridden up, their rides down are shot. Block 2: #14000 at 937,720 was saved
    // first and #10008/#10009 on the floor at 837,1500 were left behind lift 33, whose ride down the Sligs in the background
    // shoot. "Slap some sense into the Mudokons. Bring them right to the lift. Ride the lift up ... Take the Mudokons left to
    // meet another Mudokon, and rescue all 3 at once".)
    if (mIsAe && SavesMudokons() && mWorld.mBarracks && !order.empty())
    {
        const auto portalOf = [&](std::size_t gi) -> std::string
        {
            if (!goals[gi].mId.Is(GoalKind::eSaveMud))
            {
                return "";
            }
            const std::string head = "Rescue " + goals[gi].first.substr(5) + " via BirdPortal#";
            for (const Goap::Action& a : actions)
            {
                if (a.mName.rfind(head, 0) == 0)
                {
                    const std::size_t end = a.mName.find_first_not_of("0123456789", head.size());
                    return a.mName.substr(head.size(), end == std::string::npos ? std::string::npos : end - head.size());
                }
            }
            return "";
        };
        const auto lyingAt = [&](std::size_t gi) -> s32
        {
            const Entity* mud = mWorld.Find(goals[gi].second[0].mKey - Key::Mud(0));
            return !mud ? -1 : mud->mLive ? mud->mLiveY : mud->mY2;
        };
        const std::string portal = portalOf(order[0].second);
        const s32 topY = lyingAt(order[0].second);
        std::size_t lowest = 0;
        for (std::size_t k = 1; k < order.size() && !portal.empty() && topY >= 0; k++)
        {
            if (portalOf(order[k].second) == portal && lyingAt(order[k].second) > std::max(topY + 200, lyingAt(order[lowest].second)))
            {
                lowest = k;
            }
        }
        // (the higher one is left out of this think, not the lower put first: the other plans are still weighed. With
        // #10008 put first and only its plan made, #25004 by Abe was left, and he died at 3212,2300 over and over.)
        if (lowest != 0)
        {
            Log(goals[order[0].second].first + " left for later, lying at " + std::to_string(topY) + " above " + goals[order[lowest].second].first + " at " + std::to_string(lyingAt(order[lowest].second)) +
                ", both saved at BirdPortal#" + portal + ": the lifts are ridden up");
            order.erase(order.begin());
        }
    }
    return std::nullopt;
}

} // namespace BotAe
