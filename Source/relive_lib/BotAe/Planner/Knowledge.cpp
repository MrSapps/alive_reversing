#include "../Bot.hpp"
#include "../OpenPiece.hpp"
#include "../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../ThrowArc.hpp"
#include "../../BaseMap.hpp"
#include "../../GameType.hpp"
#include "../../logger.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../Run/BotHelpers.hpp"
#include "../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

u64 Bot::DoorsHash(const std::vector<s32>& switches) const
{
    u64 hash = 1469598103934665603ull;
    for (const s32 sw : switches)
    {
        hash = (hash ^ static_cast<u64>((sw << 8) | (mWorld.Switch(sw) & 0xff))) * 1099511628211ull;
    }
    return hash;
}

u64 Bot::WorldStateKey() const
{
    u64 hash = 1469598103934665603ull;
    for (const s8 sw : mWorld.mSwitches)
    {
        hash = (hash ^ static_cast<u64>(sw & 0xff)) * 1099511628211ull;
    }
    for (const Entity& e : mWorld.mEntities)
    {
        hash = (hash ^ ((static_cast<u64>(e.mId) << 1) | (e.mGone ? 1u : 0u))) * 1099511628211ull;
    }
    return hash;
}

bool Bot::ErrandOpenHere(const NavGraph& nav, const World& world, s32 errand, s32 level, const std::set<s32>& givenUp, bool saves)
{
    bool open = false;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        const s32 index = static_cast<s32>(&f - nav.Input().mFeatures.data());
        if (givenUp.count(index) != 0)
        {
            continue;
        }
        if (f.mKind == FeatureKind::eDoor && f.mDestPath == errand && (f.mDestLevel < 0 || f.mDestLevel == level))
        {
            open = open || f.mSwitch <= 1 || f.mSwitch >= 256 || world.Switch(f.mSwitch) == (f.mStartClosed ? 1 : 0);
        }
        else if (f.mDestPath == errand && (f.mDestLevel < 0 || f.mDestLevel == level))
        {
            bool leads = !saves;
            for (const NavExit& x : nav.Exits())
            {
                leads = leads || x.mFeature == index;
            }
            open = open || leads;
        }
    }
    return open;
}

void Bot::EnsureKnowledge(BaseMap& map)
{
    if (mLevel.Level() != mAbe.mLevel)
    {
        const std::vector<PathSummary> paths = GameView::ReadLevel(map, mIsAe && SavesMudokons());
        for (const PathSummary& p : paths)
        {
            for (const auto& exit : p.mExits)
            {
                if (std::find(mProfile.mBeen.begin(), mProfile.mBeen.end(), GameView::LevelName(exit.first)) != mProfile.mBeen.end())
                {
                    mLevelsBeen.insert(exit.first);
                }
            }
        }
        mLevel.Build(mAbe.mLevel, paths, mLevelsBeen);
        if (mLevelsBeen.insert(mAbe.mLevel).second)
        {
            mLevelBeenAt[mAbe.mLevel] = static_cast<u32>(mAbe.mFrame);
        }
        Log("level graph:\n" + mLevel.Text());
        // What a path of this level may still be allowed is per visit: FeeCo Depot is come to three times, and by
        // the third its path 9 had no backing out left in it, and that was the end
        for (auto* counts : {&mBackOuts, &mLastChances, &mNoPlanWaits, &mScrabFights})
        {
            for (auto it = counts->begin(); it != counts->end();)
            {
                it = it->first.first == mAbe.mLevel ? counts->erase(it) : std::next(it);
            }
        }
        // (and so is which switches were tried: the third time, the lever that lets him on from where the door from
        // path 2 puts him in path 9 was taken for tried, and never pulled)
        for (auto it = mExplored.begin(); it != mExplored.end();)
        {
            it = it->first / 1000 == mAbe.mLevel ? mExplored.erase(it) : std::next(it);
        }
        for (auto it = mExploreTries.begin(); it != mExploreTries.end();)
        {
            it = it->first.first / 1000 == mAbe.mLevel ? mExploreTries.erase(it) : std::next(it);
        }
    }
    if (mErrandPath != mAbe.mPath || mErrandLevel != mAbe.mLevel)
    {
        // What the path he has left could have set for a door elsewhere and has not: given up
        // (a path of this level: the level graph is this level's now)
        for (const s32 sw : mErrandPath >= 0 && mErrandLevel == mAbe.mLevel ? mLevel.Errands(mErrandPath) : std::vector<s32>())
        {
            if (mWorld.Switch(sw) == 0 && mErrandsLeft.insert({mAbe.mLevel * 1000 + mErrandPath, sw}).second)
            {
                Log("left path " + std::to_string(mErrandPath) + " with switch " + std::to_string(sw) + " not set");
            }
        }
        // (an edge of the path before is none of this one's: the jump a run from Slogs was sent to in the Executive
        // Office's path 14 made a jump of Phleg's office, 150 frames on, the way off a woken Slig's floor)
        mFleeEdge = -1;
        // (nor are the edges a task had him keep to: left in force by one that ended with the path, they are
        // numbers of the path before, and next to nothing of this one is among them. FeeCo's path 3 in the run
        // from the Mines: no way to its first door, by a walk and a hop nothing else speaks against.)
        if (!mOnlyEdges.empty())
        {
            Log("the " + std::to_string(mOnlyEdges.size()) + " edges kept to in the path before are let go");
            mOnlyEdges.clear();
        }
        // (AO, saving them: and back in from another path, a rescue given up here for killing him three times is tried once more:
        // what killed him, a Slig walking the floor the lead goes down onto, is elsewhere by now. The Rupture Farms return's path
        // 4 on seed 1: the lead of #5006 down off 2588,675 shot three times by the Slig of 2363..2538 turning back, given up,
        // and on the next visit "can't be had from here", c105t3_s1; on seed 2 the next visit's lead went through.)
        if (!mIsAe && SavesMudokons() && mErrandPath >= 0)
        {
            RetryGiveUpsHere();
        }
        mErrandPath = mAbe.mPath;
        mErrandLevel = mAbe.mLevel;
        // (a way out of the level planned is of the visit it was planned on, ShutGoesBack: let go in another path. Not here again:
        // a death's rewind puts back a blank memory, mErrandPath with it, and the Rupture Farms return's path 11 lost it so after
        // the Slig was got, its plan out kept from before, and was not gone back for.)
        if (mWayOutPlanned != mAbe.mLevel * 1000 + mAbe.mPath)
        {
            mWayOutPlanned = -1;
        }
        // Into a path again with nothing changed since he last came into it, a sixth time and with no death between (a
        // death puts him back and he comes in again as he did): back and forth between paths is all there is, and that is
        // the end, not more of it till the time runs out. Paramonia's path 2 with the beast at the honey and no plan: back
        // out to path 1, whose way out is into path 2, and so on 298 times.
        // (any death between starts the count over: put back to before he came in, he comes in again as he did, and that is
        // a try, not a going back and forth. Zulag 9, path 12 come into again after five deaths there, was taken for it.)
        if (mRestores != mPathEntryRestores)
        {
            mPathEntries.clear();
        }
        else
        {
            // (AE, saving them: a path come into anew starts with the budgets of the visit fresh, ForgetVisit. Zulag 11 (path 9)
            // entered a second time with its errand's budgets as the first visit left them: given up at the first pull, STUCK.)
            if (mIsAe && SavesMudokons())
            {
                ForgetVisit(mAbe.mLevel, mAbe.mPath);
            }
            const u64 seen = PathEntrySeen();
            const s32 times = ++mPathEntries[std::make_tuple(mAbe.mLevel, mAbe.mPath, seen)];
            // (AO: from the third time, what was given up and ruled out in it is tried again first: it was so in a path that
            // has been put back as it was on coming in. Zulag 3's Door #2, path 5: the lever's floor ruled out by the flying
            // mines in a few frames, switch 138 given up, and back and forth into path 13 till that was the end, with the
            // mines back at their start each time he came in.)
            if (!mIsAe && times >= 3 && times < 6 && mAuto && mState == BotState::eRunning)
            {
                const auto here = mKnowledge.find({mAbe.mLevel, mAbe.mPath});
                const std::size_t banned = here != mKnowledge.end() ? here->second.mBannedEdges.size() : 0;
                bool left = false;
                for (const s32 sw : mLevel.Errands(mAbe.mPath))
                {
                    left = mErrandsLeft.erase({mAbe.mLevel * 1000 + mAbe.mPath, sw}) != 0 || left;
                }
                // (AO, saving them: and the ways its flying mines left no time for. Those are only let go where there is no plan at all, and
                // a path with a way back out always has one: the Rupture Farms return's path 5 on seed 2, its running jumps past the mines
                // of 415..565,693 kept out, "Save Mudokon#2010: can't be had from here" 50 frames after each entry, back to path 13, and the
                // end at the 4th, a26s2. The run before came through on the rewinds of its deaths there.)
                bool mines = false;
                if (ReentryForgivesMineBlocks(mIsAe, SavesMudokons(), times) && here != mKnowledge.end() && !here->second.mMineBlocked.empty())
                {
                    mines = true;
                    Log("into path " + std::to_string(mAbe.mPath) + " again with nothing changed: the " + std::to_string(here->second.mMineBlocked.size()) + " ways its flying mines left no time for are tried again");
                    here->second.mMineBlocked.clear();
                    if (mKnow == &here->second)
                    {
                        mWorld.mMineBlocked.clear();
                    }
                }
                // (and what was "left until something does" there: that is only let go where there is no plan at all, four times a path,
                // and a path with a way back out always has a plan. The Rupture Farms return's path 5: "Cross runjump 415,693->565,694:
                // failed 4 times from here with nothing changed: left until something does", and from then on "Save Mudokon#2010: can't be
                // had from here" 50 frames after each entry, with 0 ways ruled out and 0 things given up, a30 and a30s2.)
                if (ReentryForgivesMineBlocks(mIsAe, SavesMudokons(), times))
                {
                    const s32 spots = ForgetSpotFailsOf(mSpotFails, mAbe.mLevel * 1000 + mAbe.mPath);
                    if (spots > 0)
                    {
                        mines = true;
                        Log("into path " + std::to_string(mAbe.mPath) + " again with nothing changed: the " + std::to_string(spots) + " things left until something changes are tried again");
                    }
                }
                // (and what was ruled out there for good: ForgetRuledOut)
                const s32 ruled = ForgetRuledOut(mRuledOut, mAbe.mLevel * 1000 + mAbe.mPath);
                if (ruled > 0)
                {
                    Log("into path " + std::to_string(mAbe.mPath) + " again with nothing changed: the " + std::to_string(ruled) + " things ruled out in it for good are tried again");
                }
                if (banned > 0 || left || !mFailedActions.empty() || mines || ruled > 0)
                {
                    Log("into path " + std::to_string(mAbe.mPath) + " again with nothing changed: its " + std::to_string(banned) + " ways ruled out, " + std::to_string(mFailedActions.size()) +
                        " things given up" + (left ? " and its errand" : "") + " are tried again");
                    if (here != mKnowledge.end())
                    {
                        here->second.mBannedEdges.clear();
                    }
                    const std::map<std::string, s32> kept = FailuresKept(mFailedActions, mActionDeaths, mFailedTotal);
                    mFailedActions.clear();
                    mActionDeaths.clear();
                    mFailedTotal = kept;
                }
            }
            if (times >= PathEntryLimit(mIsAe, SavesMudokons()) && mAuto && mState == BotState::eRunning)
            {
                Stuck(StuckWhy::eOther, "back and forth between paths: into path " + std::to_string(mAbe.mPath) + " a " + std::to_string(times) + "th time with nothing changed");
            }
        }
        mPathEntryRestores = mRestores;
        // (a path he looks ahead in, or the first that he does not: the saves so far were made the other way
        // and are not gone back to)
        // (not where looking ahead was given up: those saves are what the play without it goes back to)
        if (LookNow() != mLooked && mAuto && mLookGivenUp.count(mAbe.mLevel * 1000 + mAbe.mPath) == 0)
        {
            Log(std::string(LookNow() ? "looking ahead" : "no more looking ahead") + " from here: the " + std::to_string(mCheckpoints.size()) + " saves so far are let go");
            mCheckpoints.clear();
        }
        mLooked = LookNow();
    }
    const std::pair<s32, s32> key{mAbe.mLevel, mAbe.mPath};
    auto it = mKnowledge.find(key);
    if (it == mKnowledge.end())
    {
        PathKnowledge know;
        NavInput input = GameView::BuildNavInput(map, SavesMudokons());
        input.mSaves = SavesMudokons();
        input.mFeeco = key.first == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) || key.first == static_cast<s32>(EReliveLevelIds::eFeeCoDepot_Ender);
        input.mBarracks = key.first == static_cast<s32>(EReliveLevelIds::eBarracks) || key.first == static_cast<s32>(EReliveLevelIds::eBarracks_Ender);
        input.mZulag7 = key.first == static_cast<s32>(EReliveLevelIds::eBrewery) && key.second == 6;
        input.mZulag2 = key.first == static_cast<s32>(EReliveLevelIds::eBrewery) && key.second == 2;
        know.mNav.Build(input);
        it = mKnowledge.emplace(key, std::move(know)).first;
        mVisitedPaths.insert(key);
        Log("nav graph for " + GameView::LevelName(mAbe.mLevel) + " " + std::to_string(mAbe.mPath) + ": " + std::to_string(it->second.mNav.Nodes().size()) + " cells, " + std::to_string(it->second.mNav.Edges().size()) + " edges");
    }
    if (mKnow && mKnow != &it->second && mPilotActive && mAuto)
    {
        // In another path: whatever was held to get here (the way on through an exit) is let go of
        mPilot.Start(Prim::Wait(1), mAbe);
    }
    if (mKnow && mKnow != &it->second)
    {
        mKnow->mNav.DropGrenades();
    }
    // (every entry into a path, the first one too, is a line of its own: the logs' readers take the path from it, as "nav graph for" is
    // only written when the path is built the first time)
    if (mKnow != &it->second)
    {
        Log("in path " + GameView::LevelName(mAbe.mLevel) + " " + std::to_string(mAbe.mPath));
    }
    mKnow = &it->second;
}

// Whether the goal has a plan with one of the actions left out
bool Bot::PlanWithout(const Goap::State& start, const std::vector<Goap::Fact>& goal, const std::vector<Goap::Action>& actions, std::size_t skip)
{
    std::vector<Goap::Action> rest;
    rest.reserve(actions.size());
    for (std::size_t i = 0; i < actions.size(); i++)
    {
        if (i != skip)
        {
            rest.push_back(actions[i]);
        }
    }
    return Goap::Planner::Find(start, goal, rest, 1500).mFound;
}

// The plan in hand, if it still holds from here: what is left of it, or a way that is much cheaper by now
// (openGoals: how many Mudokons can be got at now)
Goap::Plan Bot::KeptPlan(const Domain& domain, const std::vector<Goap::Action>& actions, std::size_t openGoals)
{
    // The plan in hand still holds from here (what is left of it can be done as things are and gets its goal):
    // on with it, without thinking it all out again
    // (not when a Mudokon can be got at that couldn't be when it was made, and the plan is for something else)
    // (nor a plan that only tries what a switch does, once there is a way out: FeeCo's path 4, where the bones
    // he had gone for made the way on, and he went back past the Sligs to try a mine with one)
    bool keep = mKeptForMudokon || openGoals <= mKeptOpen;
    if (keep && !mKeptPlan.empty() && mKeptGoalId.Is(GoalKind::eTrySwitch) && Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, actions).mFound)
    {
        Log("there is a way out now: no more of " + mKeptGoalName);
        keep = false;
    }
    // (AO: nor a plan out of the path with no rocks in hand, where a sack of rocks is hopped into: the stock-up before
    // leaving is looked at first (PlanAndAct). The Stock Yards' way back, path 4: the plan out kept on past the last of the
    // flying mines, and he left for path 3 with none.)
    // (nor with fewer than that sack gives, while a round of throwing one down for it is left: the Stock Yards' way back,
    // path 4, the last flying mine took one of two and he left for path 3 with one)
    if (keep && !mIsAe && (mWorld.mRocks == 0 || mStockRounds < kStockRounds) && std::find(mKeptGoal.begin(), mKeptGoal.end(), Goap::Fact{Key::kExited, 1}) != mKeptGoal.end())
    {
        for (const Goap::Action& a : actions)
        {
            const DomainStep& st = domain.mSteps[a.mTag];
            s32 gives = 1;
            for (const Goap::Fact& f : a.mEffects)
            {
                gives = f.mKey == Key::kRocks ? f.mValue : gives;
            }
            if (st.mKind == StepKind::eRocks && st.mOther == 1 && mWorld.mRocks < gives)
            {
                keep = false;
                break;
            }
        }
        // (nor, with none in hand, where a plain sack of rocks is or a rock lies about: the stock-up looks at those. The
        // Stock Yards' way back, path 3: the plan out kept on past the last rock, spent on Mine#2004, and he left for path
        // 2 with none, back past RockSack#6010.)
        bool plain = false;
        for (const Goap::Action& a : mWorld.mRocks == 0 ? actions : NoneOf<Goap::Action>())
        {
            const DomainStep& st = domain.mSteps[a.mTag];
            plain = plain || (st.mKind == StepKind::eRocks && st.mOther == 0 && std::find_if(a.mEffects.begin(), a.mEffects.end(), [](const Goap::Fact& f) { return f.mKey == Key::kRocks; }) != a.mEffects.end());
        }
        if (keep && mWorld.mRocks == 0 && (plain || !mWorld.mLooseRocks.empty()) && RockSackHere(mWorld))
        {
            keep = false;
        }
        // (nor, with none in hand, where a boom machine of the path gives one: the stock-up looks at it. The Rupture Farms
        // return's path 4: the plan out [Throw a grenade at Slig#6004, Exit to path 8] was made with the grenade for 6004 in
        // hand, which the stock-up took for its stock; kept on past the throw, he went into path 8 with none for the Slog its
        // door's zone wakes.)
        for (std::size_t i = 0; keep && mWorld.mRocks == 0 && i < actions.size(); i++)
        {
            const DomainStep& st = domain.mSteps[actions[i].mTag];
            if (st.mKind != StepKind::eRocks || st.mOther != 0)
            {
                continue;
            }
            for (std::size_t k = 0; k < mWorld.mEntities.size() && k < mWorld.mTlvs.size(); k++)
            {
                // (one on his screen or the next only: not the hub's behind lever 140 among its Sligs, which the stock-up then
                // went for over and over, "Leave it alone and keep going")
                const Entity& machine = mWorld.mEntities[k];
                if (machine.mId == st.mEntity && static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType == ReliveTypes::eBoomMachine &&
                    std::abs(machine.CentreX() - mAbe.mX) <= 1024 && std::abs(machine.mY2 - mAbe.mY) <= 240)
                {
                    keep = false;
                }
            }
        }
    }
    Goap::Plan best;
    for (std::size_t skip = 0; keep && skip < mKeptPlan.size() && !best.mFound; skip++)
    {
        Goap::Plan kept;
        Goap::State state = domain.mStart;
        // (a step had only to spare a Slig, Key::kSparing, was planned that way and holds as one)
        state.Set(Key::kSparing, 1);
        bool holds = true;
        for (std::size_t i = skip; i < mKeptPlan.size() && holds; i++)
        {
            holds = false;
            for (std::size_t a = 0; a < actions.size(); a++)
            {
                if (actions[a].mName == mKeptPlan[i] && Goap::Planner::Can(state, actions[a]))
                {
                    const Goap::State before = state;
                    Goap::Planner::Do(state, actions[a]);
                    // (a step that gives nothing it does not have already is one that is done: a bone thrown to
                    // Slogs, with the bone lying there, still spends a bone)
                    holds = !(state == before) && !before.HasAll(actions[a].mEffects);
                    kept.mSteps.push_back(static_cast<s32>(a));
                    kept.mCost += std::max(1, actions[a].mCost);
                    break;
                }
            }
        }
        if (holds && !domain.mStart.HasAll(mKeptGoal) && state.HasAll(mKeptGoal))
        {
            kept.mFound = true;
            best = kept;
            // (a plan with something dear left in it, made when there was no other way: looked at again, and
            // the way that is 400 cheaper by now is taken. The Barracks' path 14: planned at its door, where no
            // flying Slig is to be had, the lever under one was his to pull; kept, he went for it when the
            // flying Slig the lever before it lets out could have.)
            if (kept.mCost >= 1500)
            {
                Goap::Plan fresh = Goap::Planner::Find(domain.mStart, mKeptGoal, actions);
                // (AO, saving them: with the Sligs another goal needs as they are spared here too, as when the goal was planned,
                // K4: the grenade's cheaper plan of a few frames later undid the lure and take-over. The Rupture Farms return's path 10.)
                if (!mIsAe && SavesMudokons() && fresh.mFound)
                {
                    std::vector<std::vector<Goap::Fact>> others;
                    std::set<u32> sligKeys;
                    for (const s32 sw : mLevel.Wanted(mAbe.mPath))
                    {
                        if (mWorld.Switch(sw) == 0)
                        {
                            others.push_back({{Key::Switch(sw), 1}});
                        }
                    }
                    for (const Entity& e : mWorld.mEntities)
                    {
                        if (e.mKind == EntityKind::eSlig && !e.mGone)
                        {
                            sligKeys.insert(Key::Mud(e.mId));
                        }
                    }
                    fresh = PlanSparingWantedSligs(domain.mStart, mKeptGoal, actions, fresh, others, sligKeys, nullptr);
                }
                // (AE, saving them: not from a path off the way worth the detour (mSideTripExits) to another way out. Bonewerkz'
                // path 2: the plan for path 3's ten by the mine car became the door back to path 1 at 924 for 2463 once out of
                // the car, the side trip was dropped, and the car ride back left him stuck in its shaft three times.)
                const bool keepTrip = mIsAe && SavesMudokons() && !kept.mSteps.empty() && !fresh.mSteps.empty() &&
                                      mSideTripExits.count(actions[static_cast<std::size_t>(kept.mSteps.back())].mName) != 0 &&
                                      mSideTripExits.count(actions[static_cast<std::size_t>(fresh.mSteps.back())].mName) == 0;
                // (AO, saving them: nor one with no way out after it where the plan in hand has one: a rescue planned with its way
                // out, Rupture Farms' path 15's #15016 with the kill of Slig#2002 for the hoist back up, was replaced after its
                // first step by the plain cheaper one, the kill left out, which has none)
                const bool losesWayOut = !mIsAe && SavesMudokons() && fresh.mFound && Goap::Planner::Find(state, {{Key::kExited, 1}}, actions).mFound &&
                                         !Goap::Planner::Find(Goap::Planner::Apply(domain.mStart, fresh, actions), {{Key::kExited, 1}}, actions).mFound;
                if (fresh.mFound && !fresh.mSteps.empty() && fresh.mCost + 400 < kept.mCost && !keepTrip && !losesWayOut)
                {
                    Log("the plan in hand has a cheaper way by now (" + std::to_string(fresh.mCost) + " for " + std::to_string(kept.mCost) + "): that one");
                    best = fresh;
                }
            }
        }
    }
    return best;
}

// The planning problem of the path as it is now
Domain Bot::BuildDomain(const PathKnowledge* know, s32 abeNode)
{
    const auto allowed = [know, this](s32 edge)
    {
        if (know->mBannedEdges.count(edge) != 0)
        {
            return false;
        }
        // (not through a door shut for good: the final Zulag's at 1386,830, which shut as he came out of it, was
        // planned through over and over, the ban on it lifted each time nothing else was found)
        const NavEdge& e = know->mNav.Edges()[edge];
        // (nor off the beast by a screen's edge, EdgeCostFn)
        if (e.mKind == EdgeKind::eDismount && know->mNav.AtScreenEdge(e.mTo))
        {
            return false;
        }
        // (nor down near a bird portal not open yet, FallScaresPortal)
        if (FallScaresPortal(know->mNav, mWorld, e, &know->mDovesLet))
        {
            return false;
        }
        if (e.mKind == EdgeKind::eDoor && e.mFeature >= 0)
        {
            const NavFeature& door = know->mNav.Input().mFeatures[e.mFeature];
            for (const std::pair<s32, s32>& shut : mWorld.mShutDoors)
            {
                if (door.mKind == FeatureKind::eDoor && door.mX1 == shut.first && door.mY2 == shut.second)
                {
                    return false;
                }
            }
        }
        // (running jumps taken together are for the way there, with a flying Slig about: to the plan they are
        // the same crossings as the jumps one by one)
        if (know->mNav.Edges()[edge].mX2 != 0 && !know->mNav.Nodes()[know->mNav.Edges()[edge].mFrom].mRide)
        {
            return false;
        }
        // (onto the beast he rides only where it is, or comes: Domain::MountFrom)
        if (e.mKind == EdgeKind::eMount && Domain::MountFrom(know->mNav, mWorld, e.mFrom) < 0)
        {
            return false;
        }
        // (onto a floor a loose Scrab can get at him on: Domain::Build wants him unseen for it)
        return true;
    };
    mWorld.mExitUses = mKnow->mExitUses;
    mWorld.mMineBlocked = mKnow->mMineBlocked;
    mWorld.mGroupThrowsSeen = mKnow->mGroupThrowsSeen;
    mWorld.mTakeOverAcross = mKnow->mAcrossScales;
    mWorld.mCallLifts = mKnow->mCallLifts;
    mWorld.mZapFailed = mKnow->mZapFailed;
    mWorld.mSligNeverTurns = mKnow->mSligNeverTurns;
    mWorld.mBarracks = mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBarracks) || mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBarracks_Ender);
    mWorld.mBrewery = mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) || mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery_Ender);
    mWorld.mFeeco = mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) || mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot_Ender);
    mWorld.mFeecoLobby = mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) && mAbe.mPath == 2;
    // (AO: the paths this one leads into that have a ring giver, for Domain's ring fetches)
    mWorld.mRingPaths.clear();
    mWorld.mRingLevel = mAbe.mLevel;
    for (const NavExit& exit : !mIsAe && mLevel.Level() == mAbe.mLevel ? mKnow->mNav.Exits() : NoneOf<NavExit>())
    {
        const PathSummary* next = mLevel.Summary(mKnow->mNav.Input().mFeatures[exit.mFeature].mDestPath);
        // (and only one whose giver is by the way in, so that the ring and the way back are known before he sets out: Scrabania's
        // path 4, the giver of path 6 two wells and a hop from its way in, "no way to the ring and back to path 4", in and out of
        // path 6 to STUCK, batch 14)
        if (next && next->mRingGivers > 0 && next->mPath != mAbe.mPath && next->RingByTheWayIn(mAbe.mPath))
        {
            mWorld.mRingPaths.insert(next->mPath);
        }
    }
    mWorld.mLevelWants = mLevel.AllWants();
    // (AO, saving them, with no grenade: the paths this one leads into from which a boom machine is had, for Domain's grenade
    // fetches. Not on an errand already, nor with one given up from here with nothing changed: RingErrandSpent.)
    mWorld.mGrenadePaths.clear();
    if (!mIsAe)
    {
        mGrenadeBeen.insert(mAbe.mLevel * 1000 + mAbe.mPath);
    }
    mWorld.mGrenadeBackCameras.clear();
    if (!mIsAe && SavesMudokons() && mWorld.mRocks == 0 && mGrenadeErrand.mBack < 0 && mRingErrand.mBack < 0 && mLevel.Level() == mAbe.mLevel)
    {
        std::vector<s32> exitPaths;
        for (const NavExit& exit : mKnow->mNav.Exits())
        {
            const NavFeature& f = mKnow->mNav.Input().mFeatures[exit.mFeature];
            if (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel)
            {
                exitPaths.push_back(f.mDestPath);
            }
        }
        const u64 stateKey = WorldStateKey();
        for (const auto& via : GrenadePaths(mLevel, mAbe.mPath, exitPaths, GrenadeDry()))
        {
            if (!RingErrandSpent(mGrenadeErrandsGivenUp, RingErrandKey(mAbe.mLevel, mAbe.mPath, via.first), stateKey))
            {
                mWorld.mGrenadePaths.insert(via);
                mWorld.mGrenadeBackCameras[via.first] = mLevel.GrenadeBackCameras(mAbe.mPath, via.first, GrenadeDry());
            }
        }
    }
    mWorld.mPackBusy = static_cast<s32>(mAbe.mFrame) - mPackFedFrame >= 0 && static_cast<s32>(mAbe.mFrame) - mPackFedFrame < 400;
    Domain domain = Domain::Build(mKnow->mNav, mWorld, abeNode, allowed, mProfile.mEnding == Ending::eKillAll, SavesMudokons());
    // A flying Slig that was to be got rid of before its stretch is gone into (FeatureKind::eDanger), with no fart
    // that can be got flown at it: got by as it is after all. The Mines' path 2 has a Brew machine and a flying
    // Slig, and the machine is past the Slig.
    bool passed = false;
    for (Entity& e : mWorld.mEntities)
    {
        if (e.mKind != EntityKind::eFlier || e.mInputs[0] != 1 || mWorld.Switch(e.mSwitch))
        {
            continue;
        }
        // (no way to get one flown at it from where he is, that is: the plan for just that)
        bool fart = false;
        for (const DomainStep& s : domain.mSteps)
        {
            fart = fart || (s.mKind == StepKind::eFartBomb && s.mEntity == e.mId);
        }
        // (or it is to be taken over and burst: Terminal 5's, under the Chant Protector a fart is for)
        for (const Goap::Action& a : domain.mActions)
        {
            const StepKind kind = domain.mSteps[a.mTag].mKind;
            fart = fart || ((kind == StepKind::eFlierBomb || kind == StepKind::eFlierPull) && std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(e.mSwitch), 1}) != a.mEffects.end());
        }
        fart = fart && Goap::Planner::Find(domain.mStart, {{Key::Switch(e.mSwitch), 1}}, domain.mActions).mFound;
        // (nor is one under a security orb, with a Brew to be had: the Brew is for the orb and the flying Slig is
        // taken over then, from a place that may not be in reach yet)
        bool underOrb = false;
        bool brew = false;
        for (const Entity& o : mWorld.mEntities)
        {
            underOrb = underOrb || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && o.mCamera == e.mCamera);
            brew = brew || (o.mKind == EntityKind::eBrew && !o.mGone);
        }
        fart = fart || (underOrb && brew);
        if (!fart)
        {
            Log("no fart can be flown at FlyingSlig#" + std::to_string(e.mId) + ": got by as it is");
            e.mInputs[0] = 0;
            passed = true;
        }
    }
    if (passed)
    {
        domain = Domain::Build(mKnow->mNav, mWorld, abeNode, allowed, mProfile.mEnding == Ending::eKillAll, SavesMudokons());
    }
    // (AE, saving them, the Brewery's Zulag 7: a blind Mudokon whose lead to the lift down to the Slogs' floors has failed
    // twice (not gone back to, ActionsToPlan) is no part of the escort of the others: wanted led down still, the escort of
    // #1000 and #3003 was had by no plan, and all three were given up, p6/r10.)
    if (mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 6)
    {
        Domain::DropFailedFromEscorts(domain, mFailedTotal);
    }
    return domain;
}

// The actions of the domain that are to be planned with: not ones that keep failing, nor ways out that lead back
std::vector<Goap::Action> Bot::UsableActions(BaseMap& map, const Domain& domain)
{
    // Actions that keep failing are left out, and so are ways out that lead back to where the run has been
    std::vector<Goap::Action> actions;
    mSideTripExits.clear();
    if (mArrivedKey != std::pair<s32, s32>{mAbe.mLevel, mAbe.mPath})
    {
        // Back out of a path there was no way on in: the way out of this one that led there is a dead end, and
        // is not taken again while another leads to that path. (Feeco's lobby has three ways up into path 9,
        // which is three places with nothing between them: two open, the third behind a Slig, and that is the
        // one to the Bonewerkz.)
        if (mBackFor == mArrivedKey.second && mArrivedKey.first == mAbe.mLevel && mKnow)
        {
            for (const NavExit& x : mKnow->mNav.Exits())
            {
                const NavFeature& f = mKnow->mNav.Input().mFeatures[x.mFeature];
                if (std::abs((f.mX1 + f.mX2) / 2 - mAbe.mX) <= 40 && std::abs(f.mY2 - mAbe.mY) <= 40 && mDeadExits.insert({mAbe.mLevel, mAbe.mPath, x.mFeature}).second)
                {
                    Log("the way out at " + std::to_string((f.mX1 + f.mX2) / 2) + "," + std::to_string(f.mY2) + " led nowhere: another one to path " + std::to_string(f.mDestPath) + " first");
                }
            }
        }
        mArrivedKey = {mAbe.mLevel, mAbe.mPath};
        mArrivedX = mAbe.mX;
        mArrivedY = mAbe.mY;
        // (out of the path he backed out of: it may be come into again, by another way, and backed out of again)
        if (mBackFor != mAbe.mPath)
        {
            mBackFor = -1;
        }
    }
    const u64 stateNow = WorldStateKey();
    for (const Goap::Action& a : domain.mActions)
    {
        // (AO: a ring errand given up from here, with nothing changed since: GiveUpRingErrand)
        if (RingFetchGivenUp(domain, a, mRingErrandsGivenUp, mAbe.mLevel, mAbe.mPath, stateNow))
        {
            continue;
        }
        // (AO: and a grenade fetch while one is under way, which an errand's own planning leaves to its ways out)
        if (mGrenadeErrand.mBack >= 0 && domain.mSteps[a.mTag].mKind == StepKind::eGrenadeFetch)
        {
            continue;
        }
        // (AE, saving them: left out after a flying Slig kept the way on after it shut, FlierStuck: until another use
        // is done, for 6000 frames at the most)
        const auto held = mFlierHeld.find(a.mName);
        if (held != mFlierHeld.end() && static_cast<s32>(mAbe.mFrame) - held->second >= 0 && static_cast<s32>(mAbe.mFrame) - held->second < 6000)
        {
            continue;
        }
        // (AE, saving them, in the brewery: one given up for the deaths at it stays given up, past the rewinds that
        // forget what failed. Zulag 9's third executive office: "Have the Slig under it pull Lever#9006" given up at
        // eight deaths, taken up again after each rewind, eleven deaths and on.)
        // (where another action gives what it gives: given up for good, the only way to a switch leaves no plan. Brewery
        // path 1, nec/smg26: "Answer VoiceLock#1006" and "Use Lever#6010 sw153 on", each the one way to its switch, out
        // for good at eight deaths each, and STUCK at 2012,460. Zulag 9's has "Use Lever#9006" for the same switch.)
        const auto died = mIsAe && SavesMudokons() && mWorld.mBrewery ? mBreweryActionDeaths.find(a.mName) : mBreweryActionDeaths.end();
        if (died != mBreweryActionDeaths.end() && died->second >= 8)
        {
            bool other = false;
            for (const Goap::Action& b : domain.mActions)
            {
                const auto bDied = mBreweryActionDeaths.find(b.mName);
                if (b.mName == a.mName || (bDied != mBreweryActionDeaths.end() && bDied->second >= 8))
                {
                    continue;
                }
                bool all = true;
                for (const Goap::Fact& f : a.mEffects)
                {
                    all = all && (f.mKey == Key::kRegion || std::find(b.mEffects.begin(), b.mEffects.end(), f) != b.mEffects.end());
                }
                other = other || all;
            }
            if (other)
            {
                continue;
            }
        }
        // (AE, saving them, the Brewery's Zulag 7: a blind Mudokon's lead failed twice is not gone back to in the path, nor
        // allowed again with the rounds before leaving. #11000, left at 887,720 past Drill#11002, was "no way" from 1337,460 as
        // well, and its third failure gave up the goal it led, Save Mudokon#1000, which then went to the escort of #1000 and
        // #3003 short of their rescue: 222 for the 224 without it, p6/r8; under Drill#11003 "no time found" for good, p6/r9.)
        if (mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 6 && a.mName.rfind("Lead Mudokon#", 0) == 0)
        {
            const auto total = mFailedTotal.find(a.mName);
            if (total != mFailedTotal.end() && total->second >= 2)
            {
                continue;
            }
        }
        if (!mIsAe && SavesMudokons())
        {
            const auto spot = mSpotFails.find({mAbe.mLevel * 1000 + mAbe.mPath, Domain::FailKey(a.mName)});
            if (spot != mSpotFails.end() && SpotBanned(spot->second, stateNow))
            {
                // (the only action that gives what it gives is gone for once more, twice at most: left alone, the errand's switch was
                // "given up" and the way out of the level with it, where the run of `any` gets through on its luck of fail counts)
                const bool other = GivenByAnother(domain.mActions, a);
                s32& allowed = mSpotAllowed[{mAbe.mLevel * 1000 + mAbe.mPath, Domain::FailKey(a.mName)}];
                if (other || allowed >= 2)
                {
                    continue;
                }
                if (allowed++ == 0)
                {
                    Log(a.mName + " is the only way to what it gives: gone for once more");
                }
            }
        }
        if (!mIsAe && SavesMudokons() && mRuledOut.count({mAbe.mLevel * 1000 + mAbe.mPath, a.mName}) != 0)
        {
            continue;
        }
        if (!mIsAe && SavesMudokons() && domain.mSteps[a.mTag].mRunIn > 0 && mRunInDeadEnds.count({mAbe.mLevel * 1000 + mAbe.mPath, domain.mSteps[a.mTag].mRunIn}) != 0)
        {
            continue;
        }
        // (AO, saving them: nor a pull and through at once of a thing whose door was shut again each time he got to it, TimedPullMissed)
        bool timedOut = false;
        for (const auto& missed : !mIsAe && SavesMudokons() ? mTimedMissed : std::map<std::pair<s32, std::string>, s32>())
        {
            timedOut = timedOut || (missed.first.first == mAbe.mLevel * 1000 + mAbe.mPath && missed.second >= kTimedMissesMax && TimedPullOf(a.mName, missed.first.second));
        }
        for (const auto& dead : !mIsAe && SavesMudokons() ? mTimedDeadEnds : std::set<std::pair<s32, std::string>>())
        {
            timedOut = timedOut || (dead.first == mAbe.mLevel * 1000 + mAbe.mPath && TimedPullOf(a.mName, dead.second));
        }
        if (timedOut)
        {
            continue;
        }
        // (AO, saving them: a take-over that has killed him kTakeOverDeaths times, by any of its names)
        const u64 takeOver = !mIsAe && SavesMudokons() ? TakeOverKey(domain, a) : 0;
        const auto takeOverDeaths = takeOver != 0 ? mTakeOverDeaths.find({mAbe.mLevel * 1000 + mAbe.mPath, takeOver}) : mTakeOverDeaths.end();
        if (takeOverDeaths != mTakeOverDeaths.end() && takeOverDeaths->second >= kTakeOverDeaths)
        {
            continue;
        }
        const auto failed = mFailedActions.find(a.mName);
        if (failed != mFailedActions.end() && failed->second >= 2)
        {
            // For good if it killed Abe; else until he is somewhere else (no route from one place says
            // nothing about another)
            const auto deaths = mActionDeaths.find(a.mName);
            const auto where = mFailedWhere.find(a.mName);
            const bool moved = where != mFailedWhere.end() && (std::abs(where->second.first - mAbe.mX) > 400 || std::abs(where->second.second - mAbe.mY) > 150);
            const auto liftHeld = mLiftAwayFails.find(a.mName);
            if (liftHeld != mLiftAwayFails.end() && liftHeld->second == LiftsKey())
            {
                continue;
            }
            // (and not for ever: what has failed six times over is left alone)
            const auto total = mFailedTotal.find(a.mName);
            if ((deaths != mActionDeaths.end() && deaths->second >= 3) || !moved || (total != mFailedTotal.end() && total->second >= 6))
            {
                continue;
            }
            mFailedActions.erase(failed);
        }
        const DomainStep& step = domain.mSteps[a.mTag];
        if (step.mKind == StepKind::eExit)
        {
            const NavFeature& f = mKnow->mNav.Input().mFeatures[mKnow->mNav.Exits()[step.mEdge].mFeature];
            if (mExitsNowhere.count({mAbe.mLevel, mAbe.mPath, mKnow->mNav.Exits()[step.mEdge].mFeature}) != 0)
            {
                continue;
            }
            // The way he came in, with another way out to the same place: that other one is the one meant
            if (mBackFor != mAbe.mPath && mKnow->mNav.Exits()[step.mEdge].mNode >= 0 && std::abs((f.mX1 + f.mX2) / 2 - mArrivedX) <= 40 && std::abs(f.mY2 - mArrivedY) <= 40)
            {
                bool twin = false;
                for (const NavExit& other : mKnow->mNav.Exits())
                {
                    const NavFeature& g = mKnow->mNav.Input().mFeatures[other.mFeature];
                    twin = twin || (other.mFeature != mKnow->mNav.Exits()[step.mEdge].mFeature && g.mDestLevel == f.mDestLevel && g.mDestPath == f.mDestPath);
                }
                if (twin)
                {
                    continue;
                }
            }
            // (backing out: the way he came in, wherever in the level it leads)
            if (mBackFor == mAbe.mPath && mKnow->mNav.Exits()[step.mEdge].mNode >= 0 && std::abs((f.mX1 + f.mX2) / 2 - mArrivedX) <= 40 && std::abs(f.mY2 - mArrivedY) <= 40)
            {
                actions.push_back(a);
                continue;
            }
            // (AO, saving them: not into a path whose way in from here was found a pocket with no way on, DeadEndGoesBack)
            if (mPocketExits.count({mAbe.mLevel, mAbe.mPath, f.mDestPath}) != 0 && (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel))
            {
                continue;
            }
            if (mDeadExits.count({mAbe.mLevel, mAbe.mPath, mKnow->mNav.Exits()[step.mEdge].mFeature}) != 0)
            {
                bool other = false;
                for (const NavExit& x : mKnow->mNav.Exits())
                {
                    const NavFeature& g = mKnow->mNav.Input().mFeatures[x.mFeature];
                    // (one not gone for yet: once each of the others has been tried the dead one is a way again. What
                    // shut the place it leads to may have been opened from one of the others: FeeCo's hub, the
                    // door to the floor of its path 9 whose electric wall is worked from the ledge another of
                    // its doors leads to.)
                    const s32 idx = static_cast<s32>(&x - mKnow->mNav.Exits().data());
                    const bool tried = mKnow->mExitUses.count(idx) != 0 && mKnow->mExitUses.at(idx) > 0;
                    other = other || (g.mDestLevel == f.mDestLevel && g.mDestPath == f.mDestPath && mDeadExits.count({mAbe.mLevel, mAbe.mPath, x.mFeature}) == 0 && !tried);
                }
                if (other)
                {
                    continue;
                }
            }
            // (AO: out on a ring errand, the way back into the path it is for, whatever the level's map makes of going back: Domain's
            // eRingFetch. The Rupture Farms return's path 18, the ring got by the way in from path 16 and back out by it.)
            if (mRingErrand.mBack >= 0 && mRingErrand.mLevel == mAbe.mLevel && mRingErrand.mBack != mAbe.mPath && f.mDestPath == mRingErrand.mBack &&
                (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel))
            {
                actions.push_back(a);
                continue;
            }
            // (AO: out on a grenade errand, the way on towards the boom machine, or back towards the path it is for: GrenadeErrandHop.
            // The Rupture Farms return's path 19, the way into path 20, a dead end with no Mudokon, for its boom machine.)
            if (mGrenadeErrand.mBack >= 0 && mGrenadeErrand.mLevel == mAbe.mLevel && (mGrenadeErrand.mBack != mAbe.mPath || mGrenadeErrand.mLeft) && (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel) &&
                (f.mDestPath == GrenadeErrandHop(mLevel, mAbe.mPath, mGrenadeErrand.mBack, mWorld.mRocks > 0, false, GrenadeDry()) || f.mDestPath == mLevel.NextHop(mAbe.mPath, mGrenadeErrand.mBack)))
            {
                actions.push_back(a);
                continue;
            }
            bool sideTrip = false;
            if (!ExitAllowed(map, f, &sideTrip))
            {
                continue;
            }
            if (sideTrip)
            {
                // Before the way on, which may not lead back
                actions.push_back(a);
                actions.back().mCost = 1;
                mSideTripExits.insert(a.mName);
                continue;
            }
        }
        actions.push_back(a);
    }

    return actions;
}

void Bot::LetDovesDownTo(s32 node)
{
    if (!mIsAe || !SavesMudokons() || !mKnow || node < 0 || node >= static_cast<s32>(mKnow->mNav.Nodes().size()))
    {
        return;
    }
    const NavGraph& nav = mKnow->mNav;
    const s32 line = nav.Nodes()[node].mLine;
    for (const NavEdge& e : nav.Edges())
    {
        // (every way down onto it, not only those refused now: the portal and its doves are only there once its screen is,
        // World::mPortalsIdle, and he sets off from the screen before. Secret 14: from 862,1140 for the lever at 1439,1240.)
        const s32 from = nav.Nodes()[e.mFrom].mLine;
        const s32 scale = nav.Nodes()[e.mTo].mHalf ? 2 : 1;
        if (nav.Nodes()[e.mTo].mLine == line && from != line && (nav.Nodes()[e.mTo].mY - nav.Nodes()[e.mFrom].mY) * scale > 30 && mKnow->mDovesLet.insert(from).second)
        {
            Log("down to " + std::to_string(nav.Nodes()[node].mX) + "," + std::to_string(nav.Nodes()[node].mY) + " from the floor of " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + " by a bird portal, which scares its doves off: let, they are back once he is off its screen");
        }
    }
}

// AE, saving Mudokons: the ways down from the floor he is on (or one walked on to from it at about its height) that are
// refused for a bird portal's doves they scare off (FallScaresPortal), let for the rest of the visit. True if any were new.
bool Bot::LetDovesFromHere()
{
    if (mIsAe && SavesMudokons() && mKnow && !mWorld.mPortalsIdle.empty() && AbeNode() >= 0)
    {
        const NavGraph& nav = mKnow->mNav;
        // (from his floor or one walked on to from it at about its height: the stop of a lift and the floor beside it are
        // two floors. The Barracks' Block 2, path 5: off lift 122 at 4037,1158 onto 3937..3987,1160, whose hop down to
        // 3837,1240 lands by the portal of 3787; refused there, the plan made from the top of the lift (the portal's
        // screen not yet seen) took it again, up and down the lift for good)
        std::set<s32> lines{nav.Nodes()[AbeNode()].mLine};
        for (bool grew = true; grew;)
        {
            grew = false;
            for (const NavEdge& e : nav.Edges())
            {
                if (e.mKind == EdgeKind::eWalk && lines.count(nav.Nodes()[e.mFrom].mLine) != 0 && std::abs(nav.Nodes()[e.mTo].mY - nav.Nodes()[e.mFrom].mY) <= 5 &&
                    lines.insert(nav.Nodes()[e.mTo].mLine).second)
                {
                    grew = true;
                }
            }
        }
        std::set<s32> refusedFrom;
        for (const NavEdge& e : nav.Edges())
        {
            if (lines.count(nav.Nodes()[e.mFrom].mLine) != 0 && FallScaresPortal(nav, mWorld, e, &mKnow->mDovesLet))
            {
                refusedFrom.insert(nav.Nodes()[e.mFrom].mLine);
            }
        }
        bool let = false;
        for (const s32 line : refusedFrom)
        {
            let = mKnow->mDovesLet.insert(line).second || let;
        }
        return let;
    }
    return false;
}

s32 Bot::ErrandHangOf(const NavGraph& nav, s32 crossEdge, const DomainStep* next)
{
    if (crossEdge < 0 || crossEdge >= static_cast<s32>(nav.Edges().size()) || !next || next->mKind != StepKind::eGreetOff || next->mEdge < 0)
    {
        return -1;
    }
    const NavEdge& up = nav.Edges()[crossEdge];
    if (up.mKind != EdgeKind::eHoistUp || next->mEdge != up.mTo)
    {
        return -1;
    }
    // (the greeting's home is where the hoist down from its cell ends: it must be where this one starts)
    s32 home = -1;
    for (const NavEdge& e : nav.Edges())
    {
        if (e.mFrom == next->mEdge && e.mKind == EdgeKind::eHoistDown)
        {
            home = e.mTo;
        }
    }
    return home == up.mFrom ? up.mFrom : -1;
}

s32 Bot::ZoneTakeOverAfterWalks(const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const Domain& domain, const NavGraph& nav)
{
    bool walked = false;
    for (const s32 k : plan.mFound ? plan.mSteps : NoneOf<s32>())
    {
        const DomainStep& st = domain.mSteps[actions[static_cast<std::size_t>(k)].mTag];
        if (st.mKind == StepKind::eLogic)
        {
            continue;
        }
        if (st.mKind == StepKind::eCross && st.mOther == 0 && st.mEdge >= 0 && nav.Edges()[st.mEdge].mKind == EdgeKind::eWalk)
        {
            walked = true;
            continue;
        }
        return walked && st.mKind == StepKind::eZone && st.mTarget != 0 ? k : -1;
    }
    return -1;
}

bool BotMemory::RingErrandSpent(const std::map<s32, u64>& givenUp, s32 key, u64 stateNow)
{
    const auto it = givenUp.find(key);
    return it != givenUp.end() && it->second == stateNow;
}

bool BotMemory::RingFetchGivenUp(const Domain& domain, const Goap::Action& a, const std::map<s32, u64>& givenUp, s32 level, s32 back, u64 stateNow)
{
    return a.mTag >= 0 && a.mTag < static_cast<s32>(domain.mSteps.size()) && domain.mSteps[a.mTag].mKind == StepKind::eRingFetch &&
           RingErrandSpent(givenUp, RingErrandKey(level, back, static_cast<s32>(domain.mSteps[a.mTag].mOther)), stateNow);
}

std::vector<s32> Bot::PlanLiftStops(const std::vector<s32>& steps, const std::vector<Goap::Action>& actions, const Domain& domain, const NavGraph* nav, bool isAe, bool saves)
{
    std::vector<s32> stops;
    for (const s32 stepIdx : steps)
    {
        // (AO, saving them: not what a rescue wants of a lift for the Mudokon's way (Domain's Key::LiftAt for it): the lead rides it.
        // Kept, the lift was never ridden by the lead, "no way the ones following him can come by", the Rupture Farms return's path
        // 7, #8007 led from 1539,1172 to the portal of 10001 by the lift's bottom stop.)
        const bool rescueLift = !isAe && saves && domain.mSteps[actions[stepIdx].mTag].mKind == StepKind::eRescue;
        for (const Goap::Fact& need : rescueLift ? NoneOf<Goap::Fact>() : actions[stepIdx].mPre)
        {
            if (need.mKey >= Key::LiftAt(0) && need.mKey < Key::LiftAt(0) + 1000000 && need.mValue == 1)
            {
                stops.push_back(static_cast<s32>(need.mKey - Key::LiftAt(0)));
            }
        }
        // (and a crossing onto a lift's stop from off it: it needs no Key::LiftAt once the lift is there, which is when
        // it gets ridden away. Scrabania's path 6, the beast's fall onto the lift of 4576 at 1281.)
        const DomainStep& planned = domain.mSteps[actions[stepIdx].mTag];
        if (nav && planned.mKind == StepKind::eCross && planned.mEdge >= 0 && planned.mEdge < static_cast<s32>(nav->Edges().size()))
        {
            const NavEdge& onto = nav->Edges()[planned.mEdge];
            const s32 stop = nav->Nodes()[onto.mTo].mLiftStop;
            if (onto.mKind != EdgeKind::eLift && stop >= 0 && nav->Nodes()[onto.mFrom].mLiftStop < 0)
            {
                stops.push_back(stop);
            }
        }
    }
    return stops;
}

bool Bot::PlanGainsShrykull(const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const Domain& domain)
{
    if (!plan.mFound || domain.mStart.Get(Key::kShrykull) == 1)
    {
        return false;
    }
    for (const s32 k : plan.mSteps)
    {
        const Goap::Action& a = actions[static_cast<std::size_t>(k)];
        if (std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::kShrykull, 1}) != a.mEffects.end())
        {
            return true;
        }
    }
    return false;
}

bool Bot::PlanWastesRing(const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const Domain& domain)
{
    if (!plan.mFound || domain.mStart.Get(Key::kRing) != 1)
    {
        return false;
    }
    for (const s32 k : plan.mSteps)
    {
        const Goap::Action& a = actions[static_cast<std::size_t>(k)];
        if (a.mTag >= 0 && a.mTag < static_cast<s32>(domain.mSteps.size()) && domain.mSteps[a.mTag].mKind == StepKind::eRingBlast)
        {
            return false;
        }
    }
    return Goap::Planner::Apply(domain.mStart, plan, actions).Get(Key::kRing) == 0;
}

bool Bot::SaveGoalBefore(const SaveGoalTiers& a, const SaveGoalTiers& b)
{
    if (a.mStrandsSaves != b.mStrandsSaves)
    {
        return !a.mStrandsSaves;
    }
    if (a.mLeavesAtHand != b.mLeavesAtHand)
    {
        return !a.mLeavesAtHand;
    }
    if (a.mWastesRing != b.mWastesRing)
    {
        return !a.mWastesRing;
    }
    if (a.mGainsShrykull != b.mGainsShrykull)
    {
        return a.mGainsShrykull;
    }
    if (a.mLetsOut != b.mLetsOut)
    {
        return !a.mLetsOut;
    }
    if (a.mFreed != b.mFreed)
    {
        return a.mFreed;
    }
    return a.mCost < b.mCost;
}

bool Bot::PlanLetsOutSligs(const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const World& world)
{
    for (const s32 step : plan.mSteps)
    {
        for (const Goap::Fact& fact : actions[step].mEffects)
        {
            for (const Entity& e : world.mEntities)
            {
                // (not one the same step takes over and is rid of: the Slig a lever or zone lets out, taken over as it comes,
                // SpawnedSligTakeOvers. The Rupture Farms return's path 15: the zone of 181's Slig#5008 for the two of 317, put
                // last, after the way down past those two that killed him 169 times on the way back up to the zone.)
                const std::vector<Goap::Fact>& effects = actions[step].mEffects;
                const bool rid = std::find(effects.begin(), effects.end(), Goap::Fact{Key::Mud(e.mId), 2}) != effects.end();
                if (e.mKind == EntityKind::eSlig && !e.mGone && e.mSwitch > 1 && fact.mKey == Key::Switch(e.mSwitch) && fact.mValue != 0 && world.Switch(e.mSwitch) == 0 && !rid)
                {
                    return true;
                }
            }
        }
    }
    return false;
}

std::string Bot::LiftsKey() const
{
    std::string key;
    for (const LiftAt& lift : mWorld.mLifts)
    {
        key += std::to_string(lift.mX1) + "," + std::to_string(lift.mY) + ";";
    }
    return key;
}

// Whether some other action gives all of what `a` gives (but where it is: the regions)
bool Bot::GivenByAnother(const std::vector<Goap::Action>& actions, const Goap::Action& a)
{
    for (const Goap::Action& b : actions)
    {
        bool all = b.mName != a.mName && !a.mEffects.empty();
        for (const Goap::Fact& f : a.mEffects)
        {
            all = all && (f.mKey == Key::kRegion || std::find(b.mEffects.begin(), b.mEffects.end(), f) != b.mEffects.end());
        }
        if (all)
        {
            return true;
        }
    }
    return false;
}

// How many entries into a path with nothing changed are the end: AO saving them has had "what was given up is tried again" at the 3rd, so
// a 4th with it no different is all there is to try (the Rupture Farms return's paths 1 and 10: six entries, 150 frames each)
// The last six goals set out on are two by turns, each from its own cell, with the path's state the same throughout
bool Bot::GoalsPingPong(const std::vector<GoalStart>& starts)
{
    const std::size_t n = starts.size();
    if (n < 6)
    {
        return false;
    }
    const GoalStart& a = starts[n - 1];
    const GoalStart& b = starts[n - 2];
    if (a.mGoal == b.mGoal || a.mNode < 0 || b.mNode < 0)
    {
        return false;
    }
    for (std::size_t k = 1; k <= 6; k++)
    {
        const GoalStart& s = starts[n - k];
        const GoalStart& like = k % 2 == 1 ? a : b;
        if (s.mGoal != like.mGoal || s.mNode != like.mNode || s.mSeen != a.mSeen)
        {
            return false;
        }
    }
    return true;
}

// Of two goals that undo each other, the one to hold back: a Mudokon's, the other one before the one set out on now. None if
// neither is a Mudokon's.
std::string Bot::GoalToHold(const std::string& other, GoalId otherId, const std::string& current, GoalId currentId)
{
    if (otherId.Is(GoalKind::eSaveMud))
    {
        return other;
    }
    return currentId.Is(GoalKind::eSaveMud) ? current : std::string();
}

bool Bot::TimedThroughDeadEnd(bool ae, bool saves, s32 key, const std::tuple<s32, std::string, s32>& through, s32 abeY, StuckWhy why, s32 leftAt, s32 now)
{
    // (seen out of there since: the Rupture Farms return's path 15, down through ring #6000's door to 8757,694, #14000 rescued under
    // it, up and out to 7758,312 and through the door of 4686 to the far end of the path; stuck there at 1564,797 some 13,000 frames
    // on, lower than the ledge of 694, the ring's door was taken for the dead end and #14000 could not be had again)
    const bool left = leftAt >= 0 && leftAt <= now;
    return !ae && saves && why == StuckWhy::eNoPlan && std::get<0>(through) == key && !std::get<1>(through).empty() && abeY >= std::get<2>(through) - 10 && !left;
}

s32 Bot::TimedThroughLeftAt(s32 key, const std::tuple<s32, std::string, s32>& through, s32 abeY, s32 now, s32 leftAt)
{
    if (std::get<0>(through) != key || std::get<1>(through).empty() || abeY >= std::get<2>(through) - 10)
    {
        return leftAt;
    }
    return leftAt < 0 || now < leftAt ? now : leftAt;
}

bool Bot::MovingBombsFirstFor(bool ae, const std::string& goal, GoalId id)
{
    return !ae && (id.Is(GoalKind::eSetSwitch) || id.Is(GoalKind::eSaveMud));
}

bool Bot::KeptWayOutStale(bool ae, bool saves, bool leftSaves, u32 madeAt, u32 backTo)
{
    return !ae && saves && leftSaves && madeAt > backTo;
}

bool Bot::SaveGoalSkipped(const Entity& e) const
{
    const bool givenUp = mGoalsGivenUp.count({mAbe.mLevel * 1000 + mAbe.mPath, "Save Mudokon#" + std::to_string(e.mId)}) != 0 ||
                         mGoalsHeld.count({mAbe.mLevel * 1000 + mAbe.mPath, "Save Mudokon#" + std::to_string(e.mId)}) != 0;
    if (!SavesMudokons())
    {
        return false;
    }
    if (!mIsAe)
    {
        return givenUp;
    }
    return e.mRingGiver || mWorld.CantCure(e) || givenUp || mSecretsGivenUp.count({mAbe.mLevel * 1000 + mAbe.mPath, e.mId}) != 0;
}

} // namespace BotAe
