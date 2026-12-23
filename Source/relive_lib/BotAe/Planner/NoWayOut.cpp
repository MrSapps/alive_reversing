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

// No way out of the path is known: a switch to try, a path of the level not been in, somewhere new in this one,
// and when none of that has a plan, NoPlanAtAll. 1 or 0 for Replan to return, or -1 with best (bestGoal,
// bestFacts) the plan to follow. plan: the one for the way out, for its miss.
s32 Bot::NoWayOut(const Domain& domain, const std::vector<Goap::Action>& actions, const Goap::Plan& plan, bool errandOpen, s32& plansFound, Goap::Plan& best, std::string& bestGoal, GoalId& bestGoalId,
                  std::vector<Goap::Fact>& bestFacts, std::string& misses, bool& missedSave)
{
    // (AE, killing them: nothing else to do here but the kills held back for sad hands: let after all, KillWaitsForHand)
    if (mGriefWaited && KillsLed() && mGriefLet != mAbe.mLevel * 1000 + mAbe.mPath)
    {
        mGriefLet = mAbe.mLevel * 1000 + mAbe.mPath;
        mGriefWaited = false;
        Log("nothing else to do here: the kills held back for the sad hands are let");
        return ThinkAgain() ? 1 : 0;
    }
    // (AE, saving Mudokons: with a way down from the floor he is on refused for a bird portal's doves it scares off
    // (FallScaresPortal): that way let first, from this floor, for the rest of the visit)
    if (LetDovesFromHere())
    {
        Log("no way on from here but down by a bird portal, which scares its doves off: down that way after all");
        return ThinkAgain() ? 1 : 0;
    }
    // A shut door of this path into one of the level not yet been in, with every switch it wants on now: that
    // path before anything is tried here (Zulag 9: the tasks door to path 21 opened by the three executive
    // offices, and the security orbs farted at instead). With an errand open too: the wheel of 131 that path 24's
    // door wants is beyond path 21.
    if (mNewPathFor != mAbe.mPath && mKnow)
    {
        for (const NavExit& x : mKnow->mNav.Exits())
        {
            const NavFeature& f = mKnow->mNav.Input().mFeatures[x.mFeature];
            if (f.mDestPath >= 0 && (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel) && mVisitedPaths.count({mAbe.mLevel, f.mDestPath}) == 0 && mLevel.Distance(f.mDestPath) >= 0 &&
                mLevel.WantsMet(mAbe.mPath, f.mDestPath, [this](s32 sw) { return mWorld.Switch(sw) != 0; }))
            {
                mNewPathFor = mAbe.mPath;
                mNewPathWanted = mAbe.mPath;
                Log("the door to path " + std::to_string(f.mDestPath) + " has all it wants: on into it");
                return ThinkAgain() ? 1 : 0;
            }
        }
    }
    // No way out is known yet: change what can be changed, a door it opens may show one. Switches the
    // run has already set once are left alone, so it can't go round in circles.
    // (the nearest looking first, and the first two that can be done are enough to choose from)
    s32 others = 0;
    for (const Goap::Action& a : actions)
    {
        others += a.mName.rfind("Cross ", 0) == 0 ? 0 : 1;
    }
    // (AO, saving them: a pocket where he came in, IsPocket, DeadEndGoesBack. What else the path has to do is all out of reach:
    // Scrabania's path 7 from path 8's left end, its levers, lifts and Sligs listed and none of them in the 6 cells.)
    {
        const std::vector<s32> reach = domain.ReachableRegions();
        s32 cells = 0;
        for (s32 region : domain.mRegions)
        {
            cells += std::find(reach.begin(), reach.end(), region + 1) != reach.end() ? 1 : 0;
        }
        mPocketKey = !mIsAe && IsPocket(static_cast<s32>(reach.size()), cells, static_cast<s32>(domain.mRegions.size()), mAbe.mX, mAbe.mY, mArrivedX, mArrivedY) ? mAbe.mLevel * 1000 + mAbe.mPath : -1;
    }
    if (mWhyNoWayOut != mAbe.mPath || mWhyCount != others)
    {
        mWhyNoWayOut = mAbe.mPath;
        mWhyCount = others;
        // (with what can be done here other than cross, to see which need nothing gives)
        std::string can;
        for (const Goap::Action& a : actions)
        {
            if (a.mName.rfind("Cross ", 0) == 0)
            {
                continue;
            }
            can += "\n  " + a.mName + " needs";
            for (const Goap::Fact& f : a.mPre)
            {
                can += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
            }
            can += " gives";
            for (const Goap::Fact& f : a.mEffects)
            {
                can += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
            }
        }
        Log("no way out known: " + plan.mMiss + ". " + domain.Frontier() + can);
    }
    std::vector<std::pair<s32, Goap::Fact>> tries;
    // (and a switch that brings a Glukkon in, which nothing known waits for: what it can be made to do is found once
    // it is there. Zulag 1's lever at 2400.)
    std::vector<Goap::Fact> worth = domain.Reachable();
    for (const GlukkonSpawn& spawn : mWorld.mGlukkonSpawn)
    {
        if (mWorld.Switch(spawn.mSwitch) == 0)
        {
            worth.push_back({Key::Switch(spawn.mSwitch), 1});
        }
    }
    // (and a Slig got rid of that something else waits on: a lever it guards, a floor not to be come onto while it
    // is about. Zulag 9: "fly your farts up the shaft to destroy all of the Sligs".)
    std::vector<Goap::Fact> deaths;
    std::set<s32> wayDeaths;
    // (AE, saving them, in the brewery: a switch that has a Slig made, tried after the rest: the Slig walks the floor
    // he may have to cross again for what is still to be done. Zulag 9's third executive office: Lever#9015 pulled
    // first, the orb's fart from Brew#13005 after, and the way back up to the Glukkon past the Slig it made went
    // into that Slig's beat at 1612..1762,980, eleven deaths and on. The guide: "When the Slig leaves, go down and
    // drink a Brew ... blow up the Chant Protector. Run and climb to the right upper ledge, jump the gap on the right
    // and pull the upper lever.")
    constexpr s32 kSpawnLast = 3000;
    const auto BrewerySpawnFact = [&](const Goap::Fact& f)
    {
        bool spawns = false;
        for (const Entity& e : mIsAe && SavesMudokons() && mWorld.mBrewery && f.mValue == 1 ? mWorld.mEntities : NoneOf<Entity>())
        {
            spawns = spawns || (e.mKind == EntityKind::eSlig && !e.mGone && e.mSwitch > 1 && Key::Switch(e.mSwitch) == f.mKey);
        }
        return spawns;
    };
    // (where there are Brews to spend on them: elsewhere a Slig is got by on the way, and the level's other paths are
    // looked to first. FeeCo's lobby, its way out shut: it went for a Slig of its own instead, and stayed.)
    bool brews = false;
    for (const Entity& e : mWorld.mEntities)
    {
        brews = brews || (e.mKind == EntityKind::eBrew && !e.mGone);
    }
    // (not one on the floor and screen of a lever a Glukkon's errand waits on, whatever wants it gone: the Slig is
    // what pulls that lever for the Glukkon, which can't. The lever of 196 had it wanted gone for the fall onto its
    // floor. Zulag 9: "destroy all of the Sligs EXCEPT THE ONE ON LEVEL 3", whose lever of 196 opens the way down
    // for the Glukkon of the third executive office.)
    const auto forGlukkon = [&](const Entity& slig)
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
        const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
        for (const Entity& lever : mWorld.mEntities)
        {
            if (lever.mKind != EntityKind::eLever || lever.mSwitch <= 1 || lever.mHalf != slig.mHalf || std::abs(lever.mY2 - sy) > 40 ||
                nav.CameraOf(lever.CentreX(), lever.mY2 - 5) != nav.CameraOf(sx, sy - 5))
            {
                continue;
            }
            for (const Goap::Action& other : actions)
            {
                if (domain.mSteps[other.mTag].mKind != StepKind::eVoiceLock)
                {
                    continue;
                }
                for (const Goap::Fact& f : other.mPre)
                {
                    if (f.mKey == Key::Switch(lever.mSwitch))
                    {
                        return true;
                    }
                }
            }
        }
        return false;
    };
    // (and not while there is a path of the level not yet been in that it goes on from: that first, as below.
    // Zulag 9: the tasks door open with the three executive offices done, and the Sligs gone for instead.)
    if (brews && mNewPathFor != mAbe.mPath && mKnow)
    {
        for (const NavExit& x : mKnow->mNav.Exits())
        {
            const NavFeature& f = mKnow->mNav.Input().mFeatures[x.mFeature];
            // (one whose door wants nothing still off: a door that is open by the switches that it waits on)
            brews = brews && !(f.mDestPath >= 0 && (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel) && mVisitedPaths.count({mAbe.mLevel, f.mDestPath}) == 0 && mLevel.Distance(f.mDestPath) >= 0 &&
                               mLevel.WantsMet(mAbe.mPath, f.mDestPath, [this](s32 sw) { return mWorld.Switch(sw) != 0; }));
        }
    }
    for (const Goap::Action& a : brews ? actions : NoneOf<Goap::Action>())
    {
        // (not for a lever whose switch is on already: that one is done with. Zulag 9's second executive office, the
        // Slig that pulled the lever of 191 for the Glukkon, gone for next instead of the first office.)
        const DomainStep& use = domain.mSteps[a.mTag];
        const Entity* lever = use.mKind == StepKind::eUse ? mWorld.Find(use.mEntity) : nullptr;
        if (lever && lever->mKind == EntityKind::eLever && lever->mSwitch > 1 && mWorld.Switch(lever->mSwitch) != 0)
        {
            continue;
        }
        for (const Goap::Fact& f : a.mPre)
        {
            const Entity* slig = f.mKey >= Key::Mud(0) && f.mKey < Key::Mud(0) + 1000000 && f.mValue == 2 ? mWorld.Find(static_cast<u32>(f.mKey - Key::Mud(0))) : nullptr;
            if (slig && slig->mKind == EntityKind::eSlig && !domain.mStart.Has(f) && std::find(deaths.begin(), deaths.end(), f) == deaths.end() && !forGlukkon(*slig) &&
                mExplored.count({mAbe.mLevel * 1000 + mAbe.mPath, f.mKey}) == 0)
            {
                deaths.push_back(f);
            }
            // (one a way across needs gone, not a thing to use: that before anything, while the Brews are to hand.
            // Zulag 9: level 4's Slig by the tunnel down the left side, not to be got at with a fart from above)
            if (slig && slig->mKind == EntityKind::eSlig && domain.mSteps[a.mTag].mKind == StepKind::eCross)
            {
                wayDeaths.insert(f.mKey);
            }
        }
    }
    for (const Goap::Fact& f : deaths)
    {
        const s32 est = Goap::Planner::Short(domain.mStart, {f}, actions);
        if (est >= 0)
        {
            // (before the switches of the same cost: a Slig gone is what a Brew's farts are for first, the orbs
            // after. Zulag 9: two farts on an orb out of reach, and the Slig of the floor below the top left.)
            tries.push_back({wayDeaths.count(f.mKey) ? est / 4 : est / 2, f});
        }
    }
    for (const Goap::Fact& fact : worth)
    {
        if (fact.mKey < 1000 || fact.mKey >= 1000000 || mExplored.count({mAbe.mLevel * 1000 + mAbe.mPath, fact.mKey}))
        {
            continue;
        }
        // (AO: nor a Paramite's corner, World::ParamiteCornerSwitch: it is not a switch of the game, meat draws it off for a
        // while and that is all, and it is never done with. The Paramonian Temple's path 4: its corners tried in turn for
        // 13,000 frames, and the bells of 203, the way out, not gone for.)
        if (fact.mKey >= Key::Switch(World::ParamiteCornerSwitch(0, 0)) && fact.mKey < Key::Switch(800000))
        {
            continue;
        }
        // (a UXB is turned off where the way goes through it, not to see what that does: it does nothing else)
        bool uxb = false;
        for (const Entity& e : mWorld.mEntities)
        {
            uxb = uxb || (e.mKind == EntityKind::eUxb && Key::Switch(e.mSwitch) == fact.mKey);
            // (nor is a mine blown up to see what that does: it is a noise, and it wakes what sleeps. Bonewerkz'
            // path 2: the two Sligs of the background slept until a mine went off.)
            uxb = uxb || (mIsAe && e.mKind == EntityKind::eMine && Key::Switch(e.mSwitch) == fact.mKey);
            // (nor is a bone thrown to Slogs to see what that does: it is eaten, and there are four)
            uxb = uxb || (e.mKind == EntityKind::eSlog && Key::Switch(e.mSwitch) == fact.mKey);
        }
        // (nor is a gate opened to see what that does, with Sligs awake on its floor on the far side of it
        // from him: FeeCo's Executive Offices, where the gate shut on its two Sligs was opened again for want
        // of anything else to try, and he was shot through it)
        for (const NavFeature& f : mKnow->mNav.Input().mFeatures)
        {
            if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mBeam || f.mSwitch <= 1 || Key::Switch(f.mSwitch) != fact.mKey || fact.mValue != (f.mStartClosed ? 1 : 0) ||
                mWorld.Switch(f.mSwitch) == fact.mValue || std::abs(mAbe.mY - f.mY2) > 60)
            {
                continue;
            }
            const s32 gateX = (f.mX1 + f.mX2) / 2;
            for (const SligAt& slig : mWorld.mSligs)
            {
                uxb = uxb || (!slig.mAsleep && !slig.mPossessed && slig.mHalf == f.mHalf && std::abs(slig.mY - f.mY2) <= 30 && std::abs(slig.mX - gateX) < 400 && (slig.mX - gateX) * (mAbe.mX - gateX) < 0);
            }
        }
        // (nor is a Slig called to see what that does when it is called for a Slig lock or a lever: called on its
        // own it is out on its floor by the time that is done, not where it is taken over from. Brewery path 19:
        // Lever#2002 pulled to see, its Slig walked the floor under the lock's ledge, and shot him there.)
        for (const Goap::Action& a : actions)
        {
            const DomainStep& st = domain.mSteps[a.mTag];
            const Entity* lever = st.mKind == StepKind::eSligLock ? mWorld.Find(static_cast<u32>(st.mEdge)) : nullptr;
            uxb = uxb || (lever && lever->mSwitch > 1 && Key::Switch(lever->mSwitch) == fact.mKey);
        }
        if (uxb)
        {
            continue;
        }
        const s32 est = Goap::Planner::Short(domain.mStart, {fact}, actions);
        // (an orb blown up is for chanting under it only: after the Sligs got rid of, which come first)
        bool orbFact = false;
        for (const Entity& e : mWorld.mEntities)
        {
            orbFact = orbFact || (e.mKind == EntityKind::eSecurityOrb && Key::Switch(World::HazardSwitch(e.mId)) == fact.mKey);
        }
        if (est >= 0)
        {
            tries.push_back({est + (orbFact ? 1000 : 0) + (BrewerySpawnFact(fact) ? kSpawnLast : 0), fact});
        }
    }
    std::stable_sort(tries.begin(), tries.end(), [](const std::pair<s32, Goap::Fact>& a, const std::pair<s32, Goap::Fact>& b)
                     { return a.first < b.first; });
    s32 bestWeighed = best.mFound ? best.mCost : 0;
    for (const auto& entry : tries)
    {
        // (one more looked at while the best so far goes by Slogs that sleep)
        if (plansFound >= (best.mFound && best.mCost >= 100000 ? 4 : 2))
        {
            break;
        }
        const Goap::Fact fact = entry.second;
        Goap::Plan sub = Goap::Planner::Find(domain.mStart, {fact}, actions);
        // (a way that goes by Slogs that sleep is the last to be tried: what it wakes is there for all that
        // comes after. Bonewerkz' boilers 3 and 4: the fourth's wheel, past the two Slogs on the
        // platforms, was turned before the third's, and the door out of its room wants both; the way
        // back to the third was the floor the Slogs were then loose on.)
        if (sub.mFound && mIsAe)
        {
            bool wakes = false;
            // (AE, saving them: and a lever or ring pulled along the floor of Slogs asleep from where he comes into its region:
            // the walk to it goes by them. Bonewerkz' path 4, Try switch 131: in by the door to 1612,1660 and down onto the
            // floor of the three asleep at 1551..1625,1760 on the way to PullRing#10002; they woke, 15 deaths a run. Not
            // wanted for the way on: the guide never pulls it.)
            s32 fromX = mAbe.mX;
            s32 fromY = mAbe.mY;
            for (s32 step : sub.mSteps)
            {
                const DomainStep& st = domain.mSteps[actions[step].mTag];
                if (SavesMudokons() && st.mKind == StepKind::eUse)
                {
                    const Entity* used = mWorld.Find(st.mEntity);
                    for (const RockAt& slog : used ? mWorld.mSlogsAsleepAt : NoneOf<RockAt>())
                    {
                        wakes = wakes || (slog.mHalf == mAbe.mHalfScale && std::abs(slog.mY - fromY) <= 120 && slog.mX >= std::min(fromX, used->CentreX()) - 150 &&
                                          slog.mX <= std::max(fromX, used->CentreX()) + 150);
                    }
                }
                if (st.mKind != StepKind::eCross || st.mEdge < 0 || st.mEdge >= static_cast<s32>(mKnow->mNav.Edges().size()))
                {
                    continue;
                }
                fromX = mKnow->mNav.Nodes()[mKnow->mNav.Edges()[st.mEdge].mTo].mX;
                fromY = mKnow->mNav.Nodes()[mKnow->mNav.Edges()[st.mEdge].mTo].mY;
                const NavNode& to = mKnow->mNav.Nodes()[mKnow->mNav.Edges()[st.mEdge].mTo];
                for (const RockAt& slog : mWorld.mSlogsAsleepAt)
                {
                    wakes = wakes || (slog.mHalf == to.mHalf && std::abs(slog.mX - to.mX) <= 150 && std::abs(slog.mY - to.mY) <= 60);
                }
            }
            if (wakes)
            {
                sub.mCost += 100000;
            }
        }
        // (by the same weighing as the order they are looked at in: a Slig got rid of before an orb, see above)
        const bool deathFact = fact.mKey >= Key::Mud(0);
        bool orbFact = false;
        for (const Entity& e : deathFact ? NoneOf<Entity>() : mWorld.mEntities)
        {
            orbFact = orbFact || (e.mKind == EntityKind::eSecurityOrb && Key::Switch(World::HazardSwitch(e.mId)) == fact.mKey);
        }
        s32 weighed = deathFact ? sub.mCost / (wayDeaths.count(fact.mKey) ? 4 : 2) : sub.mCost + (orbFact ? 1000 : 0) + (BrewerySpawnFact(fact) ? kSpawnLast : 0);
        // (one that leaves him where nothing known takes him back to where he is now comes after all that do: what
        // is still to be done here may be behind him. Zulag 9: the invisible switch at 1512,880 walked into through
        // the door of the third office, whose way back wants its voice lock, and that the lever of the second.)
        const bool noWayBack = sub.mFound && Goap::Planner::Short(Goap::Planner::Apply(domain.mStart, sub, actions), {{Key::kRegion, domain.mStart.Get(Key::kRegion)}}, actions) < 0;
        if (noWayBack)
        {
            weighed += kNoWayBackCost;
        }
        // (and one that leaves him with no way back and no way out of the path either is not tried at all: what is
        // still to be done is all behind him then, and nothing known gets him to it. The Mines' path 4, killing them:
        // the lever of 210 in the pocket of 3687..3737,2520, jumped into while a rock was in the air and no sack
        // was to be had; its ways out want two mines blown that are thrown at from outside. ka/k3.)
        std::vector<Goap::Fact> others;
        for (const auto& other : tries)
        {
            if (other.second.mKey != fact.mKey)
            {
                others.push_back(other.second);
            }
        }
        // (only for the profiles that keep Mudokons alive: under `any` the old no-way-back cost stands, rf/plan_any.md)
        if (SavesMudokons() && Domain::Strands(domain.mStart, sub, actions, others))
        {
            misses += (fact.mKey >= Key::Mud(0) ? "Slig " + std::to_string(fact.mKey - Key::Mud(0)) : "switch " + std::to_string(fact.mKey - 1000)) +
                      ": leaves him with no way back; ";
            continue;
        }
        if (sub.mFound && !sub.mSteps.empty() && (!best.mFound || weighed < bestWeighed))
        {
            bestWeighed = weighed;
            best = sub;
            bestGoal = fact.mKey >= Key::Mud(0) ? "Get rid of Slig#" + std::to_string(fact.mKey - Key::Mud(0)) : "Try switch " + std::to_string(fact.mKey - 1000) + "=" + std::to_string(fact.mValue);
            bestGoalId = fact.mKey >= Key::Mud(0) ? GoalId{} : GoalId{GoalKind::eTrySwitch, static_cast<u32>(fact.mKey - 1000)};
            bestFacts = {fact};
            mExploring = fact.mKey;
            // (and the looking goes on past it for one that does)
            plansFound += noWayBack ? 0 : 1;
            // (planned for forty times over and still not so: it does not come of what is done for it. No
            // more of that one here. Bonewerkz' first annex with its Mudokon gone: two levers that count
            // only pulled together, pulled in turn by him alone for a million frames.)
            if (++mExploreTries[{mAbe.mLevel * 1000 + mAbe.mPath, fact.mKey}] >= 40)
            {
                Log("switch " + std::to_string(fact.mKey - 1000) + " does not come of what is done for it: no more of it in this path");
                mExplored.insert({mAbe.mLevel * 1000 + mAbe.mPath, fact.mKey});
            }
        }
        else if (!sub.mFound)
        {
            misses += "switch " + std::to_string(fact.mKey - 1000) + ": " + sub.mMiss + "; ";
        }
    }
    // Nothing left to switch, and the way out of the level this path has is not to be had: the level
    // goes on through its other paths (Feeco's lobby, whose own way out is behind gates that the ends
    // of two other paths open)
    // (AO, saving them: but shut on a visit that had planned it, by what was done here since: back to the visit's first save
    // instead, ShutGoesBack. The Rupture Farms return's path 11 on seed 3: the Slig taken over to pull the kennel levers of 114
    // and 113 was got by a Slog of 114's, and with both levers pulled and the Slogs loose there was no way to the level's end;
    // on through path 14, whose only other ways were shut, it was STUCK there for good, aosa/bn3.)
    const s32 shutKey = mAbe.mLevel * 1000 + mAbe.mPath;
    std::vector<s32> saveKeys;
    for (const Saved& s : mCheckpoints)
    {
        saveKeys.push_back(s.mPathKey);
    }
    if (!best.mFound && !errandOpen && mAuto && mStuckRewinds[shutKey] < 12 &&
        ShutGoesBack(mIsAe, SavesMudokons(), mLevel, mAbe.mPath, mWayOutPlanned == shutKey, saveKeys, shutKey, mShutRewinds[shutKey]))
    {
        mShutRewinds[shutKey]++;
        Log("the way out of the level from this path, planned on coming in, is shut now: back to before this visit");
        Stuck(StuckWhy::eLevelShut, "level shut: the way out of the level from path " + std::to_string(mAbe.mPath) + " shut on this visit");
        return 0;
    }
    if (!best.mFound && !errandOpen && mLevel.Shut(mAbe.mPath))
    {
        Log("the way out of the level from this path is shut: on through the level's other paths (" + std::to_string(mLevel.Distance(mAbe.mPath)) + " away)");
        return ThinkAgain() ? 1 : 0;
    }
    // Nothing left to switch, and a way out of this path into one of the level he has not been in, from
    // which the level goes on: that before any wandering here (the Mudomo vaults' path 7: its way on, a
    // bird portal, is only got to by coming back into it through path 10)
    if (!best.mFound && !errandOpen && mNewPathFor != mAbe.mPath && mKnow)
    {
        bool onward = false;
        for (const NavExit& x : mKnow->mNav.Exits())
        {
            const NavFeature& f = mKnow->mNav.Input().mFeatures[x.mFeature];
            onward = onward || (mExitsNowhere.count({mAbe.mLevel, mAbe.mPath, x.mFeature}) == 0 && f.mDestPath >= 0 && (f.mDestLevel < 0 || f.mDestLevel == mAbe.mLevel) && mVisitedPaths.count({mAbe.mLevel, f.mDestPath}) == 0 && mLevel.Distance(f.mDestPath) >= 0);
        }
        if (onward)
        {
            mNewPathFor = mAbe.mPath;
            Log("no way on from here: any path of this level not yet been in will do (" + plan.mMiss + ". " + domain.Frontier() + ")");
            return ThinkAgain() ? 1 : 0;
        }
    }
    // Nothing left to switch: somewhere he has not been yet (through a door that is open now, say). The
    // way out may show from there.
    // (by level and path: by the path alone, the regions of the Barracks' war room, barracks_ender 11, were
    // taken for been in at FeeCo's Executive Offices, feeco_depot_ender 11, and Aslik never gone for)
    const s32 pathKey = mAbe.mLevel * 1000 + mAbe.mPath;
    mRegionsBeen.insert({pathKey, domain.mStart.Get(Key::kRegion)});
    for (auto it = mCellsBeen.lower_bound({mAbe.mLevel * 1000 + mAbe.mPath, 0}); it != mCellsBeen.end() && it->first == mAbe.mLevel * 1000 + mAbe.mPath; ++it)
    {
        if (it->second < static_cast<s32>(domain.mRegions.size()))
        {
            mRegionsBeen.insert({pathKey, domain.mRegions[it->second] + 1});
        }
    }
    // (not with a gas countdown running: there is no time to look about, and any way out of the path will
    // do. Bonewerkz' Executive Office: with 400 frames of the gas left he set off back through the door
    // he had come out of, to the floor he began on.)
    if (!best.mFound && !mWorld.mGasClock)
    {
        for (s32 pass = 0; pass < 2 && !best.mFound; pass++)
        {
        const bool doorPass = pass == 0;
        for (s32 region : domain.ReachableRegions())
        {
            const std::pair<s32, s32> key{pathKey, region};
            if (mRegionsBeen.count(key) || mRegionTries[key] >= 3 || plansFound >= 2)
            {
                continue;
            }
            // (a cell or two with nothing leading on is no place to look for a way out: the cell a lock
            // stands in, beyond the trap door it is slapped from)
            {
                s32 cells = 0;
                for (s32 r : domain.mRegions)
                {
                    cells += r + 1 == region ? 1 : 0;
                }
                // (unless something is done there besides crossing it: Zulag 9's sixth level, the two cells by the
                // Brew machine beyond the trap door)
                bool something = false;
                for (const Goap::Action& a : domain.mActions)
                {
                    const DomainStep& st = domain.mSteps[a.mTag];
                    something = something || (st.mKind != StepKind::eCross && std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kRegion, region}) != a.mPre.end());
                }
                if (cells <= 2 && !something)
                {
                    continue;
                }
                // (AO: nor a pocket, with nothing done there and every way out of it back into where he has been: there
                // is nothing to find there, and getting back out may be the hard part. The Scrabs' nest, camera 11: the
                // ledge of 7697..7758 over the Scrab's floor, gone to as somewhere new once the race up to the lever
                // ledge had been given up on. Its one way on is back past that Scrab, and 400 deaths came of that walk
                // back instead of the race, which a sweep can find the moment for, SweepInstead.)
                if (!mIsAe && !something)
                {
                    bool out = false;
                    bool onward = false;
                    for (const Goap::Action& a : domain.mActions)
                    {
                        if (domain.mSteps[a.mTag].mKind != StepKind::eCross || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kRegion, region}) == a.mPre.end())
                        {
                            continue;
                        }
                        for (const Goap::Fact& e : a.mEffects)
                        {
                            if (e.mKey == Key::kRegion && e.mValue != region)
                            {
                                out = true;
                                onward = onward || mRegionsBeen.count({pathKey, e.mValue}) == 0;
                            }
                        }
                    }
                    if (out && !onward)
                    {
                        continue;
                    }
                }
                // (AO: nor a trap, a region no known way leads out of, by a crossing or an exit: there he can only be stuck.
                // The Scrabanian Temple's path 6: the bird portal at 3437,308 into its secret area, whose way out is timed
                // by a mine the graph knows nothing of. Gone to as somewhere new while the door under the bells waited
                // for its Scrab, he stood at 1339,213 until the bot went back past the newest save to the path's start.)
                if (!mIsAe)
                {
                    bool leaves = false;
                    for (const Goap::Action& a : domain.mActions)
                    {
                        const StepKind kind = domain.mSteps[a.mTag].mKind;
                        if ((kind != StepKind::eCross && kind != StepKind::eExit) || std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kRegion, region}) == a.mPre.end())
                        {
                            continue;
                        }
                        for (const Goap::Fact& e : a.mEffects)
                        {
                            leaves = leaves || kind == StepKind::eExit || (e.mKey == Key::kRegion && e.mValue != region);
                        }
                    }
                    if (!leaves)
                    {
                        continue;
                    }
                }
            }
            const Goap::Fact fact{Key::kRegion, region};
            const Goap::Plan sub = Goap::Planner::Find(domain.mStart, {fact}, actions);
            // Through a door or a well first: along a floor nothing has led him onto is where what the
            // doors were shut against lives (Fleeches, in the Mudanchee vault)
            bool byDoor = false;
            for (s32 stepIdx : sub.mSteps)
            {
                const DomainStep& st = domain.mSteps[actions[stepIdx].mTag];
                const EdgeKind kind = st.mKind == StepKind::eCross ? mKnow->mNav.Edges()[st.mEdge].mKind : EdgeKind::eWalk;
                byDoor = byDoor || kind == EdgeKind::eDoor || kind == EdgeKind::eWell || kind == EdgeKind::ePortal;
            }
            if (sub.mFound && !sub.mSteps.empty() && byDoor != doorPass)
            {
                continue;
            }
            // (AE, saving them, in the brewery: nor one that leaves him where nothing known takes him back to where he is:
            // looked about in, it is a trap. Zulag 3's path 9, the falls of 1337,1140 and 1287,1240 into the pocket of
            // 1262,1440, whose way out wants the Sligs bombed first: gone to as somewhere new after each rewind to the path's
            // start, stuck there twelve times, STUCK, nec/smg29 f=860665.)
            // (one with a known way out of the path from there is not a trap)
            if (sub.mFound && !sub.mSteps.empty() && mIsAe && SavesMudokons() && mWorld.mBrewery)
            {
                const Goap::State there = Goap::Planner::Apply(domain.mStart, sub, actions);
                if (Goap::Planner::Short(there, {{Key::kRegion, domain.mStart.Get(Key::kRegion)}}, actions) < 0 && Goap::Planner::Short(there, {{Key::kExited, 1}}, actions) < 0)
                {
                    continue;
                }
            }
            if (sub.mFound && !sub.mSteps.empty() && (!best.mFound || sub.mCost < best.mCost))
            {
                best = sub;
                bestGoal = "Go somewhere new (region " + std::to_string(region) + ")";
                bestGoalId = GoalId{GoalKind::eSomewhereNew, static_cast<u32>(region)};
                bestFacts = {fact};
                mRegionGoal = key;
                plansFound++;
            }
        }
        }
        if (best.mFound)
        {
            mRegionTries[mRegionGoal]++;
        }
    }
    // (AO: the ways ruled out here allowed again first: what killed him may be gone. Zulag 2's path 2: the ledge of
    // the lever 2513 ruled out with the deaths to the Slig of the lift, and that Slig dead, switch 11's lever by the lift
    // was given up on.)
    // (and what killed him given up on, the step onto that lift with it: that Slig is dead)
    if (!best.mFound && errandOpen && !mIsAe && mKnow && (!mKnow->mBannedEdges.empty() || !mFailedActions.empty()) && mAbe.mFrame - mForgaveFrame > 900)
    {
        mForgaveFrame = mAbe.mFrame;
        Log("no way to the errand: " + std::to_string(mKnow->mBannedEdges.size()) + " ways ruled out and " + std::to_string(mFailedActions.size()) + " things given up here are allowed again");
        const std::map<std::string, s32> kept = FailuresKept(mFailedActions, mActionDeaths, mFailedTotal);
        mKnow->mBannedEdges.clear();
        mFailedActions.clear();
        mActionDeaths.clear();
        mFailedTotal = kept;
        // (and the plan in hand let go: it was made for somewhere new for want of a way to the errand, and with what was
        // given up allowed again the errand is planned for first. Zulag 4's path 8: kept on for region 14 by the cheaper way
        // the allowed roll at Slog#4002 made, it took over Slig#4003 and burst it, the one Slig that can pull lever 46's
        // lever, and the errand was gone for good.)
        mKeptPlan.clear();
        return ThinkAgain() ? 1 : 0;
    }
    // (AO: not for an action given up once only for want of a moment, with no death (ScrabWaryTask::kNoMoment): that was
    // to try what else there is first, and there is nothing else. Allowed again with its count kept, it is gone for
    // anyway. The Scrabanian Temple's path 9, the lever of 1007 past the Scrab at 1425,716: given up at once and left.)
    if (!best.mFound && errandOpen && !mIsAe)
    {
        bool again = false;
        for (const auto& kept : FailuresKept(mFailedActions, mActionDeaths, mFailedTotal))
        {
            if (kept.second == 1 && mFailedActions.erase(kept.first) != 0)
            {
                again = true;
                Log("no way to the errand but " + kept.first + ", given up for want of a moment: that anyway");
            }
        }
        if (again)
        {
            return ThinkAgain() ? 1 : 0;
        }
    }
    if (!best.mFound && errandOpen)
    {
        // No way to what the door elsewhere wants: that is given up, and the path is left like any other
        for (const s32 sw : mLevel.Errands(mAbe.mPath))
        {
            if (mWorld.Switch(sw) == 0 && mErrandsLeft.insert({mAbe.mLevel * 1000 + mAbe.mPath, sw}).second)
            {
                Log("no way to set switch " + std::to_string(sw) + " for the door of another path: given up (" + misses + ")");
            }
        }
        return ThinkAgain() ? 1 : 0;
    }
    if (!best.mFound)
    {
        return NoPlanAtAll(domain, plan, misses) ? 1 : 0;
    }
    return -1;
}

// No plan for anything at all: what is left to try before it is the end, one rung a time (each sets a task, or
// is passed over for the next), and then the end
bool Bot::NoPlanAtAll(const Domain& domain, const Goap::Plan& plan, const std::string& misses)
{
    // What failed from somewhere else may work from here: once in a while everything but what
    // killed Abe gets another go
    // (AO, saving them: not for ever from one spot with nothing changed. The Rupture Farms return's path 18, a7: the way
    // out under the saw of 6471 failed after its 900 frames' wait, which is this rung's own interval: forgiven and gone
    // for again 1,872 times, and what comes after this rung never did.)
    const bool forgiveDue = !mFailedActions.empty() && mAbe.mFrame - mForgaveFrame > 900;
    const bool forgiveSpent = forgiveDue && !mIsAe && SavesMudokons() && !ForgiveAgain(mForgaveSpot, mAbe.mX, mAbe.mY, WorldStateKey());
    if (forgiveSpent && mForgaveSpot.mCount == kSpotFails + 1)
    {
        Log("no plan: what failed here was tried again " + std::to_string(kSpotFails) + " times with nothing changed: no more of that");
    }
    if (forgiveDue && !forgiveSpent)
    {
        mForgaveFrame = mAbe.mFrame;
        for (auto it = mFailedActions.begin(); it != mFailedActions.end();)
        {
            const auto deaths = mActionDeaths.find(it->first);
            const auto total = mFailedTotal.find(it->first);
            // (a way out of the path is never ruled out for good: there is no going on without one. What
            // ends that is the same cell killing him twenty times. The second Mudomo vault in the run
            // from the Mines: both its exits given up on with its Paramites after him, and he stood
            // at one of them with no plan.)
            const bool forGood = it->first.rfind("Exit ", 0) != 0 && ((deaths != mActionDeaths.end() && deaths->second >= 3) || (total != mFailedTotal.end() && total->second >= 6));
            it = forGood ? std::next(it) : mFailedActions.erase(it);
        }
        // (and the ways ruled out in this path: one of them may be the only way there is. Bonewerkz' path
        // 2 in the run from the Mines: a hop over its mines ruled out after two deaths by the flying
        // Slig's grenades, with another way known then that was no way a moment later.)
        if (mKnow && !mKnow->mBannedEdges.empty())
        {
            Log("no plan: " + std::to_string(mKnow->mBannedEdges.size()) + " ways ruled out here are allowed again");
            mKnow->mBannedEdges.clear();
        KeepDeadly();
        }
        Log("no plan: trying again what failed before");
        return ThinkAgain();
    }
    // The way on shut by switches nothing here sets (a hub whose door wants its side paths done): into
    // a path of this level he has not been in yet
    if (mNewPathFor != mAbe.mPath)
    {
        mNewPathFor = mAbe.mPath;
        Log("no way on from here: any path of this level not yet been in will do");
        return ThinkAgain();
    }
    // Nothing at all, with the beast left out of the ways out: they are let be ways again (Replan's lookFirst)
    if (mKnow && mWorld.mMount.mLive && (mWorld.mMount.mRidden || mWorld.mMount.mPath == mKnow->mNav.Input().mPath) && mLookedForMount.insert(mAbe.mLevel * 1000 + mAbe.mPath).second)
    {
        Log("nothing more to look into here: the ways out without the beast too");
        return ThinkAgain();
    }
    // Nothing at all: back out the way he came in
    // (three times at most from one path: he can come into it again by another door)
    if (mBackFor != mAbe.mPath && mBackOuts[{mAbe.mLevel, mAbe.mPath}] < 3)
    {
        mBackOuts[{mAbe.mLevel, mAbe.mPath}]++;
        mBackFor = mAbe.mPath;
        Log("no way on from here: back out the way he came in");
        return ThinkAgain();
    }
    // Before that is the end: all that failed here and every way ruled out here once more, four times
    // at most in a path. What failed did so in a state that is gone: a Slig that watched then, a way
    // that was blocked then. (Bonewerkz' path 2 come into from the annex: a walk ruled out while a
    // Slig stood in it, the lever beyond it given up on, and the end at a door that does nothing.)
    // (AO, saving them: and the ways the flying mines left no time for: their laps are not alike, and what was seen of them then is not
    // all there is to see. The Stock Yards' path 6 come into 4,000 frames later than the run before: "the flying mines never leave the
    // time for that" at 4486,236 on the only way out, no rocks to be had for them, and that was the end, a19; the run before walked it.)
    const bool minesForgiven = ForgiveMineBlocks();
    if (mKnow && mLastChances[{mAbe.mLevel, mAbe.mPath}] < 4 && (!mFailedActions.empty() || !mKnow->mBannedEdges.empty() || minesForgiven))
    {
        mLastChances[{mAbe.mLevel, mAbe.mPath}]++;
        Log("no plan at all: the " + std::to_string(mFailedActions.size()) + " things that failed and the " + std::to_string(mKnow->mBannedEdges.size()) + " ways ruled out here once more");
        mFailedActions.clear();
        const s32 spotPath = mAbe.mLevel * 1000 + mAbe.mPath;
        for (auto it = mSpotFails.begin(); it != mSpotFails.end();)
        {
            it = it->first.first == spotPath ? mSpotFails.erase(it) : std::next(it);
        }
        mKnow->mBannedEdges.clear();
        mBackFor = -1;
        KeepDeadly();
        mForgaveFrame = mAbe.mFrame;
        return ThinkAgain();
    }
    // (with Slogs awake on his floor it is theirs to move: a run from them is what comes next, MakeFlee,
    // as soon as nothing is between them and him. Bonewerkz' Executive Office: through the sensor
    // that lets three out behind him there is no plan, the floors ahead being theirs, and that was
    // the end, before the slam door they were behind was up.)
    if (mIsAe && (mSlogStuckWaits == 0 || mAbe.mFrame - mSlogStuckFrame < 200))
    {
        for (const SlogAt& slog : mWorld.mSlogs)
        {
            if ((!slog.mAsleep || slog.mWaking) && std::abs(slog.mY - mAbe.mY) <= 30 && std::abs(slog.mX - mAbe.mX) < 800)
            {
                if (mSlogStuckWaits++ == 0)
                {
                    mSlogStuckFrame = mAbe.mFrame;
                    Log("no plan, and Slogs awake on this floor: theirs to move");
                }
                if (std::unique_ptr<Task> flee = MakeSlogFlee())
                {
                    mTask = std::move(flee);
                    mTaskAction.clear();
                    return true;
                }
                return ThinkAgain();
            }
        }
    }
    // And a while longer where he stands, a dozen times in a path: what was just done may not have
    // done all it does yet. (Bonewerkz' fourth boiler come to from the annex: its wheel sets a clock
    // of 55 frames going that lets the Slogs out, the run from them by the well is what follows, and
    // it was the end a frame before they were after him.)
    // (thirty of them, a minute in all: Sligs that watch the only way on walk their beats. FeeCo's path 3
    // in the run from the Mines: no way to its first door as he came in, and the end 900 frames on.)
    if (mNoPlanWaits[{mAbe.mLevel, mAbe.mPath}] < 30)
    {
        if (mNoPlanWaits[{mAbe.mLevel, mAbe.mPath}]++ == 0)
        {
            Log("no plan at all: a while here before that is the end");
        }
        mHold = 60;
        return ThinkAgain();
    }
    // Sligs that can only be taken over from a floor of the other scale: that is a way as well (Scrabania's path 1,
    // "you are now in the background and can possess the Slig in the foreground"). The last thing tried: the plans of the paths
    // that have one without it stand as they are.
    if (mKnow && !mKnow->mAcrossScales)
    {
        mKnow->mAcrossScales = true;
        Log("no plan: Sligs taken over from the other scale too");
        return ThinkAgain();
    }
    // (what there was to plan with, for whoever reads the log)
    Log("the actions there were:\n" + domain.Text());
    if (!mIsAe && SavesMudokons())
    {
        NoteStuckOpeners(mStuckOpeners[mAbe.mLevel * 1000 + mAbe.mPath], domain);
    }
    Stuck(StuckWhy::eNoPlan, "no_plan: Leave the path: " + plan.mMiss + ". " + domain.Frontier() + (misses.empty() ? "" : " Also no plan for: " + misses));
    return false;
}

// (AO, saving them: stuck with no plan and back at the path's first save: the Mudokons of the path not saved by then are given
// up for the tries after, and the path is done again for the ones that were and for its way out. What was planned for them led
// to where there is no plan. The Stock Yards' path 2: #9006 and #10007 behind the bird portal of 3661 that never opened, the
// floor before it with no other way out; ten rewinds, the same plan each time, a11.)
// (AE, saving them: not one given up on for setting out on it over and over with nothing saved)
// (nor a sick one while he has no power to cure it: Domain::SickForNow. Necrum's path 3, till after the trials.)
// (nor one in a secret area given up on: Bot::SecretFailed)
// (AO, saving them: only the one given up on. Stock Yards 2's #9006/#10007 were goals again 11 times after "given up on this path")
Goap::Plan Bot::PlanWithWayOut(const Goap::State& start, const std::vector<Goap::Fact>& facts, const std::vector<Goap::Action>& actions, bool outAfterGoal)
{
    std::vector<Goap::Fact> withOut = facts;
    withOut.push_back({Key::kExited, 1});
    // (the way out after the rescue, not before it: what leaves the path needs the goal had. Left first, "exited" stayed so in the
    // plan and the rest of it was for a path he was no longer in. The Rupture Farms return's path 7, #7002: "Exit 315,314 to path
    // 13" as the first of 7 steps, out by it, back by paths 5 and 13, the same plan again: "back and forth between paths", a22.)
    // (AO only: in AE an exit that leaves before the goal can still be the plan's last step for another path of the level, and
    // tying every exit to the goal lost FeeCo's #2008/#2009, whose way out is Lever#2016 pulled by the flying Slig first)
    std::vector<Goap::Action> after = actions;
    for (Goap::Action& a : after)
    {
        if (!outAfterGoal)
        {
            break;
        }
        if (std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::kExited, 1}) != a.mEffects.end())
        {
            for (const Goap::Fact& f : facts)
            {
                if (std::find(a.mPre.begin(), a.mPre.end(), f) == a.mPre.end() && std::find(a.mEffects.begin(), a.mEffects.end(), f) == a.mEffects.end())
                {
                    a.mPre.push_back(f);
                }
            }
        }
    }
    const Goap::Plan both = Goap::Planner::Find(start, withOut, after);
    // (the steps up to the rescue only: the way out itself is planned once it is done)
    Goap::Plan upTo = both;
    upTo.mSteps.clear();
    for (const s32 a : both.mFound ? both.mSteps : std::vector<s32>{})
    {
        upTo.mSteps.push_back(a);
        if (Goap::Planner::Apply(start, upTo, actions).HasAll(facts))
        {
            break;
        }
    }
    upTo.mFound = both.mFound && !upTo.mSteps.empty() && Goap::Planner::Find(Goap::Planner::Apply(start, upTo, actions), {{Key::kExited, 1}}, actions).mFound;
    return upTo;
}

// The facts (not where he is) that actions out of the places he can be in from s lack, to get him to some place he can't otherwise be
std::vector<Goap::Fact> Bot::FrontierLacks(const Goap::State& s, const std::vector<Goap::Action>& actions)
{
    std::set<std::pair<u32, s32>> got;
    for (const Goap::Fact& f : s.Facts())
    {
        got.insert({f.mKey, f.mValue});
    }
    const auto has = [&got, &s](const Goap::Fact& f)
    {
        return got.count({f.mKey, f.mValue}) != 0 || (f.mValue == 0 && s.Get(f.mKey) == 0);
    };
    for (bool more = true; more;)
    {
        more = false;
        for (const Goap::Action& a : actions)
        {
            bool can = true;
            for (const Goap::Fact& f : a.mPre)
            {
                can = can && has(f);
            }
            for (const Goap::Fact& f : a.mEffects)
            {
                if (can && !has(f))
                {
                    got.insert({f.mKey, f.mValue});
                    more = true;
                }
            }
        }
    }
    std::vector<Goap::Fact> lacks;
    for (const Goap::Action& a : actions)
    {
        bool there = true;
        for (const Goap::Fact& f : a.mPre)
        {
            there = there && (f.mKey != Key::kRegion || has(f));
        }
        bool into = false;
        for (const Goap::Fact& e : a.mEffects)
        {
            into = into || (e.mKey == Key::kRegion && !has(e));
        }
        if (!there || !into)
        {
            continue;
        }
        for (const Goap::Fact& f : a.mPre)
        {
            if (f.mKey != Key::kRegion && f.mKey != Key::kExited && !has(f) && std::find(lacks.begin(), lacks.end(), f) == lacks.end())
            {
                lacks.push_back(f);
            }
        }
    }
    return lacks;
}

// A plan for the facts that leaves no way out: for each fact the places beyond lack that can be had alone, a plan for it first, then
// for the facts, kept if there is a way out after both (not found otherwise)
Goap::Plan Bot::PlanLackedFirst(const Goap::State& start, const std::vector<Goap::Fact>& facts, const Goap::Plan& plain, const std::vector<Goap::Action>& actions)
{
    Goap::Plan none;
    if (!plain.mFound)
    {
        return none;
    }
    for (const Goap::Fact& lack : FrontierLacks(Goap::Planner::Apply(start, plain, actions), actions))
    {
        if (start.Has(lack))
        {
            continue;
        }
        const Goap::Plan first = Goap::Planner::Find(start, {lack}, actions);
        none.mMiss += " [" + std::to_string(lack.mKey) + "=" + std::to_string(lack.mValue) + " alone: " + (first.mFound ? "found" : first.mMiss) + "]";
        if (!first.mFound || first.mSteps.empty())
        {
            continue;
        }
        const Goap::State mid = Goap::Planner::Apply(start, first, actions);
        const Goap::Plan then = Goap::Planner::Find(mid, facts, actions);
        if (!then.mFound || then.mSteps.empty() || !Goap::Planner::Find(Goap::Planner::Apply(mid, then, actions), {{Key::kExited, 1}}, actions).mFound)
        {
            none.mMiss += " [then: " + (then.mFound ? std::string("no way out, after:") + FrontierDiag(Goap::Planner::Apply(mid, then, actions), actions) : then.mMiss) + "]";
            continue;
        }
        Goap::Plan both = first;
        both.mSteps.insert(both.mSteps.end(), then.mSteps.begin(), then.mSteps.end());
        both.mCost = first.mCost + then.mCost;
        both.mExpanded = first.mExpanded + then.mExpanded;
        return both;
    }
    return none;
}

// AO, saving them: a Slig that another goal's plan needs as it is (taken over for a lever or a kennel) is not killed by this goal's plan: the
// plan again with the actions that kill it left out, or none. The Rupture Farms return's path 10: "Set switch 13" threw a grenade at
// Slig#5004, which the rescue of #5002 and #5019 needs taken over for the kennel's floor; the kennel stayed shut for good.
Goap::Plan Bot::PlanSparingWantedSligs(const Goap::State& start, const std::vector<Goap::Fact>& facts, const std::vector<Goap::Action>& actions, const Goap::Plan& plan,
                                       const std::vector<std::vector<Goap::Fact>>& others, const std::set<u32>& sligKeys, std::string* spared)
{
    std::vector<Goap::Fact> kills;
    for (const s32 k : plan.mFound ? plan.mSteps : std::vector<s32>{})
    {
        for (const Goap::Fact& f : actions[static_cast<std::size_t>(k)].mEffects)
        {
            if (f.mValue == 2 && sligKeys.count(f.mKey) != 0 && !start.Has(f) && std::find(kills.begin(), kills.end(), f) == kills.end())
            {
                kills.push_back(f);
            }
        }
    }
    if (kills.empty())
    {
        return plan;
    }
    const Goap::State after = Goap::Planner::Apply(start, plan, actions);
    std::vector<Goap::Fact> wanted;
    std::vector<Goap::Fact> wantedFor;
    bool ordered = false;
    // (the actions with those that kill what the plan kills left out, a take-over's burst aside: it is what the other goal wants)
    const auto withoutKills = [&actions](const std::vector<Goap::Fact>& gone)
    {
        std::vector<Goap::Action> blocked = actions;
        for (Goap::Action& a : blocked)
        {
            if (a.mName.find("ake over") != std::string::npos || a.mName.find("ake it over") != std::string::npos)
            {
                continue;
            }
            for (const Goap::Fact& f : a.mEffects)
            {
                if (std::find(gone.begin(), gone.end(), f) != gone.end())
                {
                    a.mPre.push_back({Key::kRegion, -1});
                    break;
                }
            }
        }
        return blocked;
    };
    for (const std::vector<Goap::Fact>& other : others)
    {
        if (other == facts || after.HasAll(other))
        {
            continue;
        }
        if (Goap::Planner::Find(start, other, actions).mFound && !Goap::Planner::Find(after, other, actions).mFound)
        {
            // (a kill is blamed only when it is the cause: the other goal has its plan back with the plan's kills put back. If it has none
            // either way something else of the plan took it, the way back along a floor it is one way along, say: the two are ordered, the
            // goal's plan kept and the other goal's after it. The Rupture Farms return's path 16: #1003's plan west takes Slig#3005 over,
            // which only that plan can do, and "not without killing a Slig another goal needs" refused it, and all three of the path's goals.)
            Goap::State restored = after;
            for (const Goap::Fact& k : kills)
            {
                restored.Set(k.mKey, start.Get(k.mKey));
            }
            const bool cause = restored.HasAll(other) || Goap::Planner::Find(restored, other, actions).mFound;
            if (cause)
            {
                wanted = kills;
                wantedFor = other;
                break;
            }
            ordered = true;
        }
    }
    if (wanted.empty())
    {
        if (ordered && spared)
        {
            *spared = "its plan kills a Slig and leaves another goal no plan, which giving the kill back would not give: ordered, not refused";
        }
        return plan;
    }
    const std::vector<Goap::Action> blocked = withoutKills(wanted);
    Goap::Plan again = Goap::Planner::Find(start, facts, blocked);
    // (nor by a take-over that ends with it dead and gives nothing of what the other goal wants, when the plan without the other kills
    // is one of those: the take-over that does give it stays. The Rupture Farms return's path 10: Slig#5004 lured off its screen, the
    // rescue of #5002 went by "Take over Slig#5004 and burst it", and Lever#5001 of 12, past the kennel, which only that Slig pulls,
    // was never pulled: "no way to set switch 12 for the door of another path", r9a10.)
    if (again.mFound && !Goap::Planner::Find(Goap::Planner::Apply(start, again, blocked), wantedFor, blocked).mFound &&
        !Goap::Planner::Apply(start, again, blocked).HasAll(wantedFor))
    {
        // (and the actions had only for this, Key::kSparing, with that need taken away: AO's take-over that pulls the lever
        // the other goal wants as well as this one's. The Rupture Farms return's path 8: Slig#4003 pulled Lever#2007 (85) for
        // Mudokon#2006's rescue, and Lever#3003 (46, path 14's door), which only it gets to, was out of reach for good, b91.)
        std::vector<Goap::Action> useful = blocked;
        for (Goap::Action& a : useful)
        {
            a.mPre.erase(std::remove(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kSparing, 1}), a.mPre.end());
        }
        for (Goap::Action& a : useful)
        {
            bool killsIt = false;
            bool gives = false;
            for (const Goap::Fact& f : a.mEffects)
            {
                killsIt = killsIt || std::find(wanted.begin(), wanted.end(), f) != wanted.end();
                gives = gives || std::find(wantedFor.begin(), wantedFor.end(), f) != wantedFor.end();
            }
            if (killsIt && !gives && (a.mPre.empty() || !(a.mPre.back() == Goap::Fact{Key::kRegion, -1})))
            {
                a.mPre.push_back({Key::kRegion, -1});
            }
        }
        const Goap::Plan both = Goap::Planner::Find(start, facts, useful);
        if (both.mFound)
        {
            again = both;
        }
    }
    if (spared)
    {
        std::string which;
        for (const Goap::Fact& f : wanted)
        {
            which += " " + std::to_string(f.mKey);
        }
        which += " for";
        for (const Goap::Fact& f : wantedFor)
        {
            which += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
        }
        *spared = (again.mFound ? "planned again without killing a Slig another goal needs as it is (" : "not without killing a Slig another goal needs as it is (") + which + ")";
    }
    return again;
}

// (diag: from s, ignoring what actions undo, the actions that would take him somewhere he can't otherwise be, and what they lack)
std::string Bot::FrontierDiag(const Goap::State& s, const std::vector<Goap::Action>& actions)
{
    std::set<std::pair<u32, s32>> got;
    for (const Goap::Fact& f : s.Facts())
    {
        got.insert({f.mKey, f.mValue});
    }
    const auto has = [&got, &s](const Goap::Fact& f)
    {
        return got.count({f.mKey, f.mValue}) != 0 || (f.mValue == 0 && s.Get(f.mKey) == 0);
    };
    for (bool more = true; more;)
    {
        more = false;
        for (const Goap::Action& a : actions)
        {
            bool can = true;
            for (const Goap::Fact& f : a.mPre)
            {
                can = can && has(f);
            }
            for (const Goap::Fact& f : a.mEffects)
            {
                if (can && !has(f))
                {
                    got.insert({f.mKey, f.mValue});
                    more = true;
                }
            }
        }
    }
    std::string front;
    s32 listed = 0;
    for (const Goap::Action& a : actions)
    {
        bool there = true;
        std::string lack;
        for (const Goap::Fact& f : a.mPre)
        {
            there = there && (f.mKey != 1 || has(f));
            lack += has(f) ? "" : " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
        }
        bool into = false;
        for (const Goap::Fact& e : a.mEffects)
        {
            into = into || (e.mKey == 1 && !has(e));
        }
        if (there && into && listed++ < 16)
        {
            front += " [" + a.mName + " lacks" + lack + "]";
            // (and what gives each of those, and what that lacks)
            for (const Goap::Fact& f : a.mPre)
            {
                s32 givers = 0;
                for (const Goap::Action& g : actions)
                {
                    if (has(f) || std::find(g.mEffects.begin(), g.mEffects.end(), f) == g.mEffects.end() || givers++ >= 6)
                    {
                        continue;
                    }
                    front += " {" + std::to_string(f.mKey) + " by " + g.mName + " lacks";
                    for (const Goap::Fact& p : g.mPre)
                    {
                        front += has(p) ? "" : " " + std::to_string(p.mKey) + "=" + std::to_string(p.mValue);
                    }
                    front += "}";
                }
                if (!has(f) && givers == 0)
                {
                    front += " {" + std::to_string(f.mKey) + " by nothing}";
                }
            }
        }
    }
    return front;
}

// (diag, saving them, AE's Barracks and AO: what its rescue actions need, and how that stands now, once a path)
void Bot::CantBeHadDiag(const std::string& goal, GoalId goalId, const std::vector<Goap::Action>& actions, const Domain& domain)
{
    if (!SavesMudokons() || (mIsAe && !mWorld.mBarracks) || !goalId.Is(GoalKind::eSaveMud) ||
        !mCantBeHadSaid.insert({mAbe.mLevel * 1000 + mAbe.mPath, goal + " from " + std::to_string(domain.mStart.Get(1))}).second)
    {
        return;
    }
    // What can be had at all from here, ignoring what actions undo (rocks not counted): to say which of a rescue's needs
    // nothing gets, and what the actions that would give them lack
    std::set<std::pair<u32, s32>> got;
    for (const Goap::Fact& f : domain.mStart.Facts())
    {
        got.insert({f.mKey, f.mValue});
    }
    const auto has = [&got, &domain](const Goap::Fact& f)
    {
        return got.count({f.mKey, f.mValue}) != 0 || (f.mValue == 0 && domain.mStart.Get(f.mKey) == 0);
    };
    for (bool more = true; more;)
    {
        more = false;
        for (const Goap::Action& a : actions)
        {
            bool can = true;
            for (const Goap::Fact& f : a.mPre)
            {
                can = can && has(f);
            }
            for (const Goap::Fact& f : a.mEffects)
            {
                if (can && !has(f))
                {
                    got.insert({f.mKey, f.mValue});
                    more = true;
                }
            }
        }
    }
    const auto lacks = [&has, &actions](const Goap::Fact& need)
    {
        std::string d;
        s32 givers = 0;
        s32 listed = 0;
        // (those he can be where they start first: what else they lack is the cause)
        for (s32 pass = 0; pass < 2; pass++)
        {
            for (const Goap::Action& a : actions)
            {
                bool gives = false;
                bool there = true;
                for (const Goap::Fact& e : a.mEffects)
                {
                    gives = gives || e == need;
                }
                for (const Goap::Fact& f : a.mPre)
                {
                    there = there && (f.mKey != 1 || has(f));
                }
                if (!gives || there != (pass == 0))
                {
                    continue;
                }
                givers += pass == 0 ? 1 : 0;
                if (listed++ >= 8)
                {
                    continue;
                }
                d += " [" + a.mName + " lacks";
                for (const Goap::Fact& f : a.mPre)
                {
                    d += has(f) ? "" : " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
                }
                d += "]";
            }
        }
        return " " + std::to_string(need.mKey) + "=" + std::to_string(need.mValue) + " (" + std::to_string(givers) + " from where he can be)" + d;
    };
    const std::string id = goal.substr(5);
    s32 had = 0;
    for (const Goap::Action& a : actions)
    {
        if (a.mName.rfind("Rescue " + id + " ", 0) != 0)
        {
            continue;
        }
        had++;
        std::string d = "(diag) " + a.mName + " needs";
        std::string why;
        for (const Goap::Fact& f : a.mPre)
        {
            d += " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue) + "(now " + std::to_string(domain.mStart.Get(f.mKey)) + ")";
            why += has(f) ? "" : ";" + lacks(f);
        }
        Log(d + (why.empty() ? "" : " | unreachable:" + why));
    }
    // (the frontier: what he can be where it starts, and into a place he can't otherwise be, lacks)
    if (had != 0)
    {
        std::string front;
        s32 listed = 0;
        for (const Goap::Action& a : actions)
        {
            bool there = true;
            std::string lack;
            for (const Goap::Fact& f : a.mPre)
            {
                there = there && (f.mKey != 1 || has(f));
                lack += has(f) ? "" : " " + std::to_string(f.mKey) + "=" + std::to_string(f.mValue);
            }
            bool into = false;
            for (const Goap::Fact& e : a.mEffects)
            {
                into = into || (e.mKey == 1 && !has(e));
            }
            if (there && into && listed++ < 16)
            {
                front += " [" + a.mName + " lacks" + lack + "]";
            }
        }
        Log("(diag) frontier for " + id + ":" + front);
    }
    if (had == 0)
    {
        Log("(diag) no usable action rescues " + id + " (of " + std::to_string(domain.mActions.size()) + " in the domain)");
    }
}

} // namespace BotAe
