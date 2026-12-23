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

#include "Leaving.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// AO, saving them: a way out planned on this visit whose last step is an exit into another level is noted
// (ShutGoesBack).
std::optional<bool> Bot::NoteThatAWayOutOfTheLevelWasPlanned(Replanning& re, Leaving& leaving)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const Goap::Plan& plan = *leaving.mPlan;

    // (AO, saving them: a way out of the level planned on this visit, its last step an exit into another level: ShutGoesBack)
    const DomainStep& last = domain.mSteps[actions[static_cast<std::size_t>(plan.mSteps.back())].mTag];
    if (!mIsAe && SavesMudokons() && mKnow && last.mKind == StepKind::eExit && last.mEdge >= 0 && mLevel.Distance(mAbe.mPath) == 0)
    {
        const NavFeature& f = mKnow->mNav.Input().mFeatures[mKnow->mNav.Exits()[static_cast<std::size_t>(last.mEdge)].mFeature];
        if (f.mDestLevel >= 0 && f.mDestLevel != mAbe.mLevel)
        {
            mWayOutPlanned = mAbe.mLevel * 1000 + mAbe.mPath;
        }
    }
    return std::nullopt;
}

// The way out is the plan: to end the game, to leave riding, or to leave the path.
std::optional<bool> Bot::TakeTheWayOutAsThePlan(Replanning& re, Leaving& leaving)
{
    Goap::Plan& rideOut = re.mRideOut;
    const Goap::Plan& endGame = re.mEndGame;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;
    const Goap::Plan& plan = *leaving.mPlan;

    best = plan;
    bestGoal = endGame.mFound ? "End the game" : rideOut.mFound ? "Leave the path riding" : "Leave the path";
    bestGoalId = !endGame.mFound && !rideOut.mFound ? GoalId{GoalKind::eLeavePath, 0} : GoalId{};
    bestFacts = endGame.mFound ? std::vector<Goap::Fact>{{Key::kGameEnded, 1}} : rideOut.mFound ? std::vector<Goap::Fact>{{Key::kExited, 1}, {Key::kRodeOut, 1}} : std::vector<Goap::Fact>{{Key::kExited, 1}};
    return std::nullopt;
}

// Notes this path, forgets the stock-up of another, and whether stocking up here has killed him often.
std::optional<bool> Bot::NoteWhereStockingUpHasKilledHim(Replanning& re, Leaving& leaving)
{
    leaving.mPathKey = mAbe.mLevel * 1000 + mAbe.mPath;
    const s32& pathKey = leaving.mPathKey;
    if (mStockPath != pathKey)
    {
        mStockPath = pathKey;
        mStockRounds = 0;
        mSackHops = 0;
        mStockWaitOut = false;
    }
    // (not one that has killed him over and over on the way: done without. The Rupture Farms return's Zulag 4, the hub's
    // boom machine behind the lever of 140 among the Sligs of its upper floors, a hundred deaths: "a BOOM MACHINE that
    // spits out 9 grenades at a time. Big Deal! Leave it alone and keep going")
    leaving.mStockKills = mStockDeaths[pathKey] >= kStockDeaths;
    const bool& stockKills = leaving.mStockKills;
    if (stockKills && mStockGoal)
    {
        Log("stocking up here has killed him " + std::to_string(mStockDeaths[pathKey]) + " times: on without it");
    }
    return std::nullopt;
}

// AO: with no grenades, a boom machine kept from by a Slig asleep by it: the Slig is got rid of first, and the
// stock-up comes after that.
std::optional<bool> Bot::TakeOverTheSligAsleepByABoomMachineBeforeLeaving(Replanning& re, Leaving& leaving)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;
    const bool& stockKills = leaving.mStockKills;

    // (AO: with no grenades, a boom machine of the path kept from by a Slig asleep by it (Domain's RockSackThing: the
    // grenade coming out wakes it) got rid of first, and stocked up from after that. The Rupture Farms return's path 7,
    // Zulag 3's Door #3: its two grenades went on the orbs of 2007 and 3000, the Slig asleep at 1453 by the boom
    // machine of 1404 was never taken over, and he left for Door #2, path 5, with none for its two moving bombs:
    // stuck there timing them, "throw a grenade to blow up a mine ... When both mines are gone, continue to the right")
    for (std::size_t k = 0; !mIsAe && !stockKills && mWorld.mRocks == 0 && !mWorld.ThrowablesAreMeat() && !bestGoalId.Is(GoalKind::eStockUp) && k < mWorld.mEntities.size() && k < mWorld.mTlvs.size(); k++)
    {
        const Entity& machine = mWorld.mEntities[k];
        if (machine.mKind != EntityKind::eRockSack || machine.mGone || static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType != ReliveTypes::eBoomMachine)
        {
            continue;
        }
        bool offered = false;
        for (const Goap::Action& a : actions)
        {
            offered = offered || (domain.mSteps[a.mTag].mKind == StepKind::eRocks && domain.mSteps[a.mTag].mEntity == machine.mId);
        }
        if (offered)
        {
            continue;
        }
        bool done = false;
        for (const Entity& slig : mWorld.mEntities)
        {
            const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
            const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState != 1 || slig.mSwitch > 1 || slig.mHalf != machine.mHalf || std::abs(sy - machine.mY2) > 40 ||
                std::abs(sx - machine.CentreX()) > 200 || domain.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                continue;
            }
            const std::vector<Goap::Fact> rid{{Key::Mud(slig.mId), 2}};
            const Goap::Plan first = Goap::Planner::Find(domain.mStart, rid, actions);
            if (first.mFound && !first.mSteps.empty())
            {
                best = first;
                bestGoal = "Get rid of the Slig asleep by the boom machine, to stock up";
                bestGoalId = GoalId{};
                bestFacts = rid;
                done = true;
                break;
            }
        }
        if (done)
        {
            break;
        }
    }
    return std::nullopt;
}

// AO: with no rocks, where a sack of rocks is: a rock lying about on his screen or the next is picked up first.
std::optional<bool> Bot::PickUpALooseRockBeforeLeavingWhereASackIs(Replanning& re, Leaving& leaving)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;
    const bool& stockKills = leaving.mStockKills;

    // (AO: with none in hand, where a sack of rocks is: one lying about picked up first, the one thrown last as like
    // as not, which keeps the sack from giving while it lies there. The Stock Yards' way back, path 3: the last rock
    // went on Mine#2004 by the bird portal, and he left for path 2 with none for its Mine#4010.)
    // (only one on his screen or the next: not one back across the path past its Slog and Slig. The Stock Yards' way
    // back, path 3: the rock at 466,698 from 4611,798, killed six times on the way.)
    bool near = false;
    for (const RockAt& r : mWorld.mLooseRocks)
    {
        near = near || (r.mHalf == mAbe.mHalfScale && std::abs(r.mX - mAbe.mX) <= 1024 && std::abs(r.mY - mAbe.mY) <= 240);
    }
    if (!mIsAe && !stockKills && mWorld.mRocks == 0 && near && !bestGoalId.Is(GoalKind::eStockUp) && RockSackHere(mWorld))
    {
        const std::vector<Goap::Fact> pick{{Key::kRocks, 1}};
        const Goap::Plan got = Goap::Planner::Find(domain.mStart, pick, actions);
        if (got.mFound && !got.mSteps.empty())
        {
            best = got;
            bestGoal = "Stock up on rocks before leaving";
            bestGoalId = GoalId{GoalKind::eStockUp, 0};
            bestFacts = pick;
        }
    }
    return std::nullopt;
}

// AO: with a rock in hand, a flying mine round the screen of the sack hopped into is blown up first.
std::optional<bool> Bot::BlowUpTheFlyingMineByTheRockSackFirst(Replanning& re, Leaving& leaving)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;

    // (AO: with a rock in hand, a flying mine going round the screen of the sack hopped into here blown up first, from
    // as far off it as that floor goes: Domain's FlyingMineRocks. The hops into the sack and the ways to and from it are
    // safe from then on. The Stock Yards' way back, path 4: timed against it, he died at the sack, at 3362 and 3512
    // again and again, gave the stock-up up and left with one rock: "throw the rock and take out the hovering mine")
    for (std::size_t i = 0; !mIsAe && mWorld.mRocks > 0 && !mWorld.ThrowablesAreMeat() && i < actions.size(); i++)
    {
        const DomainStep& st = domain.mSteps[actions[i].mTag];
        if (st.mKind != StepKind::eRockBombs || st.mOther != 3)
        {
            continue;
        }
        const Goap::Plan first = Goap::Planner::Find(domain.mStart, actions[i].mEffects, actions);
        if (first.mFound && !first.mSteps.empty())
        {
            best = first;
            bestGoal = "Blow up the flying mine by the rock sack first";
            bestGoalId = GoalId{};
            bestFacts = actions[i].mEffects;
            break;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
