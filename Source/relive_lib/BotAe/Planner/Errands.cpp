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

// What Sligs the grenades to be had in this path are for (World::mNoGrenadeFor), for the planning to come
void Bot::NoteGrenadeTargets(const PathKnowledge* know, s32 abeNode)
{
    // A Slig a grenade is to be thrown at, and no grenade to be had yet: none on him, none had in this path so
    // far, and no way to its machine as things are. Its floor is then a floor like any other, got by as
    // such Sligs are elsewhere. (The Barracks' path 1 from its first screen: the machine is twelve screens on,
    // behind the Slig that stands guard at 2137,1739, and with that Slig's floor shut until it was blown up
    // there was no plan at all. The walkthrough: "roll off the edge to land hanging below the Slig. Once he
    // turns away from you again, hoist up and quickly run and jump up to the next ledge above him".)
    if (mIsAe && know)
    {
        mWorld.mNoGrenadeFor.clear();
        const Entity* machine = nullptr;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eRockSack && e.mInputs[1] == 2 && !e.mGone && (!machine || std::abs(e.CentreX() - mAbe.mX) + std::abs(e.mY2 - mAbe.mY) < std::abs(machine->CentreX() - mAbe.mX) + std::abs(machine->mY2 - mAbe.mY)))
            {
                machine = &e;
            }
        }
        mWorld.mBoomReached = mWorld.mBoomReached || (machine && mWorld.mRocks > 0);
        if (machine && !mWorld.mBoomReached)
        {
            std::set<u32> flown;
            for (const Entity& spawner : mWorld.mEntities)
            {
                if (spawner.mKind == EntityKind::eFlierSpawner)
                {
                    for (const Domain::FlierTarget& target : Domain::FlierTargets(know->mNav.Input(), mWorld, spawner))
                    {
                        flown.insert(target.mSlig);
                    }
                }
            }
            // (a machine there is a way to as things are, with those floors kept off, is one to go to first: the
            // boom machine's rooms of that path, where the machine is a screen further off than the Sligs the
            // grenades are for)
            bool reached = false;
            {
                const NavGraph& nav = know->mNav;
                std::set<s32> machines;
                for (const Entity& e : mWorld.mEntities)
                {
                    if (e.mKind == EntityKind::eRockSack && e.mInputs[1] == 2 && !e.mGone)
                    {
                        machines.insert(Domain::UseNode(nav, e, nullptr));
                    }
                }
                std::vector<char> seen(nav.Nodes().size(), 0);
                std::vector<s32> open;
                if (abeNode >= 0)
                {
                    open.push_back(abeNode);
                    seen[abeNode] = 1;
                }
                while (!open.empty() && !reached)
                {
                    const s32 cur = open.back();
                    open.pop_back();
                    reached = machines.count(cur) != 0;
                    for (s32 k = 0; k < nav.Nodes()[cur].mEdgeCount; k++)
                    {
                        const NavEdge& e = nav.Edges()[nav.Nodes()[cur].mFirstEdge + k];
                        s32 switchId = 0;
                        s32 openValue = 0;
                        if (seen[e.mTo] || (nav.Condition(e, &switchId, &openValue) && mWorld.Switch(switchId) != openValue) ||
                            (e.mClear >= 0 && nav.Input().mFeatures[e.mClear].mKind == FeatureKind::eDanger && nav.Input().mFeatures[e.mClear].mSwitch > 1 && mWorld.Switch(nav.Input().mFeatures[e.mClear].mSwitch) == 0))
                        {
                            continue;
                        }
                        seen[e.mTo] = 1;
                        open.push_back(e.mTo);
                    }
                }
            }
            for (const Domain::GrenadeTarget& target : Domain::GrenadeTargets(know->mNav.Input(), mWorld, &know->mNav))
            {
                const Entity* slig = mWorld.Find(target.mSlig);
                if (!reached && slig && slig->mKind == EntityKind::eSlig && flown.count(target.mSlig) == 0)
                {
                    mWorld.mNoGrenadeFor.insert(World::HazardSwitch(target.mSlig));
                }
            }
        }
    }
}

bool Bot::RockReserve(const Domain& domain, std::vector<Goap::Action>& actions)
{
    // (AO: a rock kept for the path the way out leads into, where it has mines and nothing to be had there to throw at them:
    // the plan out made with that way out wanting one, and the way to more put in where the plan would spend the last. The
    // Stock Yards' way back, path 3: the throw at the mines by its bird portal sets off only some of them as the game has
    // them in its list, the second rock went on Mine#2004, and he came into path 2 with none for its Mine#4010, stuck.
    // "make sure to go back and reload your rock supply. You'll want 2 rocks before you continue")
    // (not where stocking up has killed him over and over: done without, as the stock-up before leaving is)
    const s32 pathKey = mAbe.mLevel * 1000 + mAbe.mPath;
    if (mIsAe || !mKnow || mWorld.ThrowablesAreMeat() || mLevel.Level() != mAbe.mLevel || mStockDeaths[pathKey] >= kStockDeaths)
    {
        return false;
    }
    // (and only where this path has a sack of rocks and no boom machine: what is thrown is rocks, not grenades, and there is a
    // way to more. AO's boom machines are rock sacks to the bot, told apart by the TLV: the Rupture Farms return's path 8,
    // a grenade kept for path 11 sent him back past the Sligs to its boom machine, 13 more deaths there.)
    bool sack = false;
    bool machine = false;
    for (std::size_t k = 0; k < mWorld.mEntities.size() && k < mWorld.mTlvs.size(); k++)
    {
        const Entity& e = mWorld.mEntities[k];
        const ReliveTypes type = static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType;
        sack = sack || (e.mKind == EntityKind::eRockSack && type == ReliveTypes::eRockSack && !e.mGone);
        machine = machine || type == ReliveTypes::eBoomMachine;
    }
    if (!sack || machine)
    {
        return false;
    }
    const NavGraph& nav = mKnow->mNav;
    std::vector<Goap::Action> kept = actions;
    std::set<s32> into;
    for (Goap::Action& a : kept)
    {
        const DomainStep& st = domain.mSteps[a.mTag];
        if (st.mKind != StepKind::eExit || st.mEdge < 0 || st.mEdge >= static_cast<s32>(nav.Exits().size()) || a.mSpend.mKey != 0)
        {
            continue;
        }
        const NavFeature& f = nav.Input().mFeatures[nav.Exits()[st.mEdge].mFeature];
        if (f.mDestPath < 0 || f.mDestPath == mAbe.mPath || (f.mDestLevel >= 0 && f.mDestLevel != mAbe.mLevel) || mVisitedPaths.count({mAbe.mLevel, f.mDestPath}) != 0)
        {
            continue;
        }
        const PathSummary* next = mLevel.Summary(f.mDestPath);
        if (!next || next->mMines == 0 || next->mRockSacks > 0)
        {
            continue;
        }
        a.mSpend = {Key::kRocks, 1};
        into.insert(f.mDestPath);
    }
    if (into.empty())
    {
        return false;
    }
    // (only where the plan out as things are would leave him none, by one of those ways: what he would keep anyway sends
    // him nowhere he would not go)
    const Goap::Plan plain = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, actions);
    if (!plain.mFound || plain.mSteps.empty() || Goap::Planner::Apply(domain.mStart, plain, actions).Get(Key::kRocks) > 0)
    {
        return false;
    }
    const DomainStep& last = domain.mSteps[actions[static_cast<std::size_t>(plain.mSteps.back())].mTag];
    if (last.mKind != StepKind::eExit || last.mEdge < 0 || last.mEdge >= static_cast<s32>(nav.Exits().size()) ||
        into.count(nav.Input().mFeatures[nav.Exits()[last.mEdge].mFeature].mDestPath) == 0)
    {
        return false;
    }
    const s32 dest = nav.Input().mFeatures[nav.Exits()[last.mEdge].mFeature].mDestPath;
    const Goap::Plan keep = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, kept);
    if (!keep.mFound)
    {
        // (a rock still out of his hands keeps a sack from giving, and its way is not offered until it is gone: waited for
        // a while before he leaves with none. The rock that set off the last mine by the bird portal was still falling as
        // he walked into it.)
        if (mWorld.mThrowablesOut > 0 && mWorld.mRocks == 0 && mRockReserveWaits[pathKey] < 30)
        {
            if (mRockReserveWaits[pathKey]++ == 0)
            {
                Log("a rock is out of his hands: waiting for it before leaving for path " + std::to_string(dest) + " with none");
            }
            return true;
        }
        return false;
    }
    mRockReserveWaits[pathKey] = 0;
    if (mRockReserveLogged.insert(pathKey).second)
    {
        Log("a rock kept for path " + std::to_string(dest) + ", which has mines and nothing to throw at them");
    }
    actions = std::move(kept);
    mRockReserveOn = true;
    return false;
}

bool Bot::PlanRingErrand(const Domain& domain, const std::vector<Goap::Action>& actions, Goap::Plan& best)
{
    if (mRingErrand.mBack < 0 || !mKnow)
    {
        return false;
    }
    if (mRingErrand.mLevel != mAbe.mLevel || static_cast<s32>(mAbe.mFrame) - mRingErrand.mSince > kRingErrandFrames || static_cast<s32>(mAbe.mFrame) < mRingErrand.mSince)
    {
        Log("the ring errand for path " + std::to_string(mRingErrand.mBack) + " given up");
        GiveUpRingErrand();
        return false;
    }
    if (mAbe.mPath == mRingErrand.mBack)
    {
        if (mRingErrand.mLeft)
        {
            Log(std::string("back in path ") + std::to_string(mAbe.mPath) + (mWorld.mRing ? " with the ring" : " without the ring"));
            // (without it: given up, as one with no way to it)
            if (mWorld.mRing)
            {
                mRingErrand = RingErrand{};
            }
            else
            {
                GiveUpRingErrand();
            }
        }
        return false;
    }
    mRingErrand.mLeft = true;
    // (only the ways out back into that path: the others can't be taken)
    std::vector<Goap::Action> back = actions;
    for (Goap::Action& a : back)
    {
        const DomainStep& st = domain.mSteps[a.mTag];
        if ((st.mKind == StepKind::eExit || st.mKind == StepKind::eRingFetch) && !RingErrandExit(mKnow->mNav, st.mEdge, mRingErrand.mBack, st.mKind))
        {
            a.mPre.push_back({Key::kGameEnded, 7});
        }
    }
    const std::vector<Goap::Fact> facts = mWorld.mRing ? std::vector<Goap::Fact>{{Key::kExited, 1}} : std::vector<Goap::Fact>{{Key::kRing, 1}, {Key::kExited, 1}};
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, facts, back);
    if (!plan.mFound || plan.mSteps.empty())
    {
        Log("no way to the ring and back to path " + std::to_string(mRingErrand.mBack) + ": the errand given up (" + plan.mMiss + ")");
        GiveUpRingErrand();
        return false;
    }
    best = plan;
    return true;
}

// (AO: given up, it is not set out on again from that path with nothing changed there: Scrabania's path 4, "Fetch the ring from
// path 6 by the exit at 4711,1280", and on path 6 "no way to the ring and back to path 4: the errand given up", six times and
// STUCK "back and forth between paths", batch 14)
void Bot::GiveUpRingErrand()
{
    if (mRingErrand.mBack >= 0 && mRingErrand.mVia >= 0)
    {
        mRingErrandsGivenUp[RingErrandKey(mRingErrand.mLevel, mRingErrand.mBack, mRingErrand.mVia)] = mRingErrand.mKey;
    }
    mRingErrand = RingErrand{};
}

std::map<s32, s32> Bot::GrenadePaths(const LevelGraph& level, s32 path, const std::vector<s32>& exitPaths, const std::set<s32>& dry)
{
    std::map<s32, s32> out;
    for (const s32 via : exitPaths)
    {
        const s32 hops = via >= 0 && via != path ? level.GrenadeHops(path, via, dry) : -1;
        if (hops > 0 && (out.count(via) == 0 || hops < out[via]))
        {
            out[via] = hops;
        }
    }
    return out;
}

s32 Bot::GrenadeErrandHop(const LevelGraph& level, s32 path, s32 back, bool have, bool machineHere, const std::set<s32>& dry)
{
    if (back < 0)
    {
        return -1;
    }
    if (have)
    {
        return level.NextHop(path, back);
    }
    if (machineHere && dry.count(path) == 0)
    {
        return -1;
    }
    std::set<s32> skip = dry;
    skip.insert(path);
    // (and not the path it is for, though it is gone through: its own machine was left out of the errand's plan, GrenadePaths. The Rupture
    // Farms return's path 16, out by its east exit into path 18 for path 20's, seed 2: from 18 back into 16 for its own, below the ledge of
    // 695, which there was no way to, then given up with none)
    const s32 to = level.NearestGrenades(path, skip, {back});
    return to >= 0 ? level.NextHop(path, to) : -1;
}

bool Bot::PlanGrenadeErrand(const Domain& domain, const std::vector<Goap::Action>& actions, Goap::Plan& best, std::vector<Goap::Fact>& facts)
{
    if (mGrenadeErrand.mBack < 0 || !mKnow)
    {
        return false;
    }
    if (mGrenadeErrand.mLevel != mAbe.mLevel || static_cast<s32>(mAbe.mFrame) - mGrenadeErrand.mSince > kGrenadeErrandFrames || static_cast<s32>(mAbe.mFrame) < mGrenadeErrand.mSince)
    {
        Log("the grenade errand for path " + std::to_string(mGrenadeErrand.mBack) + " given up");
        GiveUpGrenadeErrand();
        return false;
    }
    // (back without any, by way of a path whose boom machine was no use, with another left: on through here to that one. The Rupture
    // Farms return's path 16: path 15's two are past its Slig spawners, path 20's three paths off the other way.)
    const bool onThrough = mAbe.mPath == mGrenadeErrand.mBack && mGrenadeErrand.mLeft && mWorld.mRocks == 0 &&
                           GrenadeErrandHop(mLevel, mAbe.mPath, mGrenadeErrand.mBack, false, false, GrenadeDry()) >= 0;
    if (mAbe.mPath == mGrenadeErrand.mBack && !onThrough)
    {
        if (mGrenadeErrand.mLeft)
        {
            Log(std::string("back in path ") + std::to_string(mAbe.mPath) + (mWorld.mRocks > 0 ? " with grenades" : " without grenades"));
            if (mWorld.mRocks > 0)
            {
                mGrenadeErrand = GrenadeErrand{};
            }
            else
            {
                GiveUpGrenadeErrand();
            }
        }
        return false;
    }
    mGrenadeErrand.mLeft = true;
    const bool have = mWorld.mRocks > 0;
    // Only the ways out into `hop`: the others can't be taken
    const auto onlyInto = [&](s32 hop)
    {
        std::vector<Goap::Action> way = actions;
        for (Goap::Action& a : way)
        {
            const DomainStep& st = domain.mSteps[a.mTag];
            const bool out = st.mKind == StepKind::eExit || st.mKind == StepKind::eRingFetch || st.mKind == StepKind::eGrenadeFetch;
            if (out && !(st.mKind == StepKind::eExit && RingErrandExit(mKnow->mNav, st.mEdge, hop, st.mKind)))
            {
                a.mPre.push_back({Key::kGameEnded, 7});
            }
        }
        return way;
    };
    // (with none, a boom machine here: stocked up from it and out on the way back, with as many as are left by then, the most
    // first: the way back from it may spend some. Rupture Farms return's path 20: one on the flying mine and one on the Slig on
    // the ledge, "Now you can head back to the right and take the elevator back up". One with no way back from it is no use.)
    s32 gives = 0;
    for (const Goap::Action& a : have || GrenadeDry().count(mAbe.mPath) != 0 ? NoneOf<Goap::Action>() : actions)
    {
        const DomainStep& st = domain.mSteps[a.mTag];
        const Entity* machine = st.mKind == StepKind::eRocks && st.mOther != 2 ? mWorld.Find(st.mEntity) : nullptr;
        bool boom = false;
        for (std::size_t k = 0; machine && k < mWorld.mEntities.size() && k < mWorld.mTlvs.size(); k++)
        {
            boom = boom || (&mWorld.mEntities[k] == machine && mWorld.mTlvs[k] && static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType == ReliveTypes::eBoomMachine);
        }
        for (const Goap::Fact& f : boom ? a.mEffects : NoneOf<Goap::Fact>())
        {
            gives = f.mKey == Key::kRocks ? std::max(gives, f.mValue) : gives;
        }
    }
    if (gives > 0)
    {
        const s32 backHop = mLevel.NextHop(mAbe.mPath, mGrenadeErrand.mBack);
        const std::vector<Goap::Action> way = onlyInto(backHop);
        // (the stock-up alone, with a way out from where it leaves him: planned together, the exit, which leaves no place behind, came
        // first and he went out with none)
        const std::vector<Goap::Fact> want{{Key::kRocks, gives}};
        const Goap::Plan got = backHop >= 0 ? Goap::Planner::Find(domain.mStart, want, way) : Goap::Plan{};
        if (got.mFound && !got.mSteps.empty())
        {
            const Goap::State after = Goap::Planner::Apply(domain.mStart, got, way);
            bool back = false;
            for (s32 v = gives; v >= 1 && !back; v--)
            {
                back = Goap::Planner::Find(after, {{Key::kRocks, v}, {Key::kExited, 1}}, way).mFound;
            }
            if (back)
            {
                best = got;
                facts = want;
                return true;
            }
        }
        // (none to be had here and brought back: on to the next one)
        Log("no way to the boom machine of path " + std::to_string(mAbe.mPath) + " and back for the grenade errand: on to the next");
        mGrenadeErrand.mDry.insert(mAbe.mPath);
        mGrenadeDryPaths.insert(mAbe.mLevel * 1000 + mAbe.mPath);
    }
    const s32 hop = GrenadeErrandHop(mLevel, mAbe.mPath, mGrenadeErrand.mBack, have, false, GrenadeDry());
    if (hop < 0)
    {
        Log("no boom machine left for the grenade errand for path " + std::to_string(mGrenadeErrand.mBack) + ": given up");
        GiveUpGrenadeErrand();
        return false;
    }
    const Goap::Plan plan = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, onlyInto(hop));
    if (!plan.mFound || plan.mSteps.empty())
    {
        Log("no way on to path " + std::to_string(hop) + " on the grenade errand for path " + std::to_string(mGrenadeErrand.mBack) + ": given up (" + plan.mMiss + ")");
        GiveUpGrenadeErrand();
        return false;
    }
    best = plan;
    facts = {{Key::kExited, 1}};
    return true;
}

std::set<s32> Bot::GrenadeDry() const
{
    std::set<s32> dry = mGrenadeErrand.mDry;
    std::set<s32> been;
    for (const s32 key : mGrenadeDryPaths)
    {
        if (key / 1000 == mAbe.mLevel)
        {
            dry.insert(key % 1000);
        }
    }
    for (const s32 key : mGrenadeBeen)
    {
        if (key / 1000 == mAbe.mLevel)
        {
            been.insert(key % 1000);
        }
    }
    // (the profile's been=<level>/<path>: paths of this level the run had been in before it was started here, as a path test's save is)
    for (const s32 path : BeenPaths(mProfile, GameView::LevelName(mAbe.mLevel)))
    {
        been.insert(path);
    }
    for (const s32 path : GrenadeNoStock(mLevel.WithMudokons(), been, mAbe.mPath, mGrenadeErrand.mBack))
    {
        dry.insert(path);
    }
    return dry;
}

bool Bot::OnErrandBackTo(s32 level, s32 path) const
{
    return (mGrenadeErrand.mLevel == level && mGrenadeErrand.mBack == path) || (mRingErrand.mLevel == level && mRingErrand.mBack == path);
}

std::set<s32> Bot::GrenadeNoStock(const std::set<s32>& withMudokons, const std::set<s32>& been, s32 here, s32 back)
{
    std::set<s32> out;
    for (const s32 path : withMudokons)
    {
        if (been.count(path) == 0 && path != here && path != back)
        {
            out.insert(path);
        }
    }
    return out;
}

void Bot::GiveUpGrenadeErrand()
{
    if (mGrenadeErrand.mBack >= 0 && mGrenadeErrand.mVia >= 0)
    {
        mGrenadeErrandsGivenUp[RingErrandKey(mGrenadeErrand.mLevel, mGrenadeErrand.mBack, mGrenadeErrand.mVia)] = mGrenadeErrand.mKey;
    }
    mGrenadeErrand = GrenadeErrand{};
}

bool Bot::RingErrandExit(const NavGraph& nav, s32 exit, s32 backPath, StepKind kind)
{
    return kind == StepKind::eExit && exit >= 0 && exit < static_cast<s32>(nav.Exits().size()) && nav.Input().mFeatures[nav.Exits()[exit].mFeature].mDestPath == backPath;
}

} // namespace BotAe
