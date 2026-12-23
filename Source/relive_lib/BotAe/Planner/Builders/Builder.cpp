#include "../../Domain.hpp"
#include "../../Actions/TaskBase.hpp"
#include "../../BeatWay.hpp"
#include "../../FollowBelow.hpp"
#include "../../FartFlight.hpp"
#include "../../ZCrossing.hpp"
#include "../../ThrowArc.hpp"
#include "../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../DomainHelpers.hpp"

namespace BotAe {

void Domain::Builder::add(std::string name, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects, s32 cost, const DomainStep& step)
{
    const World& world = mWorld;
    Domain& d = mD;
    std::vector<std::pair<s32, s32>>& follows = mFollows;
        // (a switch as it is when the action is done: what the action itself wants of it, or of the output of a
        // logic it is an input of, which is on with its inputs on; else as it is now. An action that is planned
        // for later is planned in the state the ones before it leave.)
        const auto stateOf = [&pre, &world](s32 sw)
        {
            for (const Goap::Fact& p : pre)
            {
                if (p.mKey == Key::Switch(sw))
                {
                    return p.mValue;
                }
            }
            for (const Entity& logic : world.mEntities)
            {
                if (logic.mKind == EntityKind::eSwitchLogic && logic.mState > 0 && logic.mOp == 2 && std::find(std::begin(logic.mInputs), std::end(logic.mInputs), sw) != std::end(logic.mInputs))
                {
                    for (const Goap::Fact& p : pre)
                    {
                        if (p.mKey == Key::Switch(logic.mSwitch))
                        {
                            return p.mValue;
                        }
                    }
                }
            }
            return world.Switch(sw);
        };
        for (std::size_t i = 0; i < effects.size() && !follows.empty(); i++)
        {
            for (const std::pair<s32, s32>& f : follows)
            {
                // (a timer trigger toggles its outputs when its input changes, TimerTrigger.cpp: as the switches are
                // now, the output turned over if the input ends otherwise than it is now. One that is on already goes
                // off: Bonewerkz' first annex, the Mudokon's rescue switch toggles the two levers' switches, which are
                // on by then. And one that came on with its lever goes off with it: the Mudanchee vault's path 4,
                // the lever of 166 and the slam doors of 167 and 168, planned as off for both ways of the lever, the
                // lever was pulled to and fro for ever.)
                // (AE, saving them: as the game has it, for a gate's switch taken for on for good once the gate went,
                // World::mGatesGone: the trigger follows the switch, not the gate. The Mudanchee hub's slam door #9017
                // and Lever#9005: pulled, its sw144 counted on still, so pulling it again looked to stop the drills
                // of 151..171 it had stopped, and the plan in hand kept it, done at once six times.)
                const bool goneGate = mSaves && mNav.Input().mIsAe && world.mGatesGone.count(f.first) != 0;
                const s32 inNow = world.Switch(f.first, goneGate) != 0 ? 1 : 0;
                // (AE, saving them: the output as the action finds it, stateOf: Bonewerkz' first annex, the rescue of #5000
                // wants the walls of 107 on, so the levers' 105 and 106 are on then and its switch turns them off, and the
                // walls with them. Taken as they are now (off), the rescue left the walls on for good across the floor of
                // the lever of 128, the way out needed #5000 as it was, and the plan went for Secret 23 past the Sligs.)
                const s32 outNow = (mSaves && mNav.Input().mIsAe ? stateOf(f.second) : world.Switch(f.second)) != 0 ? 1 : 0;
                const s32 inAfter = effects[i].mValue != 0 ? 1 : 0;
                const Goap::Fact with{Key::Switch(f.second), inAfter != inNow ? 1 - outNow : outNow};
                bool have = false;
                for (const Goap::Fact& e : effects)
                {
                    have = have || e.mKey == with.mKey;
                }
                if (effects[i].mKey == Key::Switch(f.first) && !have)
                {
                    effects.push_back(with);
                }
            }
        }
        // And a switch logic that toggles its output when its inputs all come on, or all go off, within its delay
        // (MultiSwitchController): one thing that sets them all off at once turns its output back.
        for (const Entity& logic : world.mEntities)
        {
            if (logic.mKind != EntityKind::eSwitchLogic || logic.mState <= 0 || logic.mOp != 2 || logic.mSwitch <= 1 || stateOf(logic.mSwitch) == 0)
            {
                continue;
            }
            bool all = true;
            s32 inputs = 0;
            for (const s32 input : logic.mInputs)
            {
                if (input > 1)
                {
                    inputs++;
                    all = all && std::find(effects.begin(), effects.end(), Goap::Fact{Key::Switch(input), 0}) != effects.end();
                }
            }
            bool have = false;
            for (const Goap::Fact& e : effects)
            {
                have = have || e.mKey == Key::Switch(logic.mSwitch);
            }
            if (all && inputs >= 2 && !have)
            {
                effects.push_back({Key::Switch(logic.mSwitch), 0});
            }
        }
        // (AE, saving them: a gate taken away for good once it opened (World::mGatesGone) is open whatever its switch
        // does after, as World counts it: what sets that switch otherwise leaves it as it is. The Mudanchee hub's
        // slam door #9017 (sw144): Lever#9005 sets 144 off to stop the drills that Lever#9018 started with it, and
        // the rescue it is pulled for walks through where the door was.)
        if (mSaves && mNav.Input().mIsAe && !world.mGatesGone.empty())
        {
            for (std::size_t i = effects.size(); i-- > 0;)
            {
                const bool isSwitch = effects[i].mKey >= Key::Switch(0) && effects[i].mKey < Key::Switch(256);
                if (isSwitch && world.mGatesGone.count(static_cast<s32>(effects[i].mKey - Key::Switch(0))) != 0)
                {
                    effects.erase(effects.begin() + static_cast<std::ptrdiff_t>(i));
                }
            }
        }
        Goap::Action a;
        a.mName = std::move(name);
        a.mPre = std::move(pre);
        a.mEffects = std::move(effects);
        a.mCost = cost;
        a.mTag = static_cast<s32>(d.mSteps.size());
        d.mSteps.push_back(step);
        d.mActions.push_back(std::move(a));
}

bool Domain::Builder::packBars(s32 target) const
{
    const NavGraph& nav = mNav;
    const s32 abeNode = mAbeNode;
    const Domain& d = mD;
    const std::vector<char>& packAt = mPackAt;
        if (packAt.empty())
        {
            return false;
        }
        const s32 region = d.mRegions[target];
        std::vector<char> ok(nav.Nodes().size(), 0);
        ok[target] = 1;
        for (bool changed = true; changed;)
        {
            changed = false;
            for (const NavEdge& e : nav.Edges())
            {
                if (ok[e.mTo] && !ok[e.mFrom] && !packAt[e.mFrom] && d.mRegions[e.mFrom] == region)
                {
                    ok[e.mFrom] = 1;
                    changed = true;
                }
            }
        }
        if (abeNode >= 0 && d.mRegions[abeNode] == region)
        {
            return !ok[abeNode];
        }
        bool entries = false;
        bool open = false;
        for (const NavEdge& e : nav.Edges())
        {
            if (d.mRegions[e.mTo] == region && d.mRegions[e.mFrom] != region)
            {
                entries = true;
                open = open || ok[e.mTo];
            }
        }
        return entries && !open;
}

void Domain::DropFailedFromEscorts(Domain& d, const std::map<std::string, s32>& failedTotal)
{
    std::set<u32> dropped;
    for (const Goap::Action& a : d.mActions)
    {
        const auto total = failedTotal.find(a.mName);
        if (a.mTag >= 0 && a.mTag < static_cast<s32>(d.mSteps.size()) && d.mSteps[a.mTag].mKind == StepKind::eLeadOff && a.mName.rfind("Lead Mudokon#", 0) == 0 &&
            a.mName.find(" down to the Slogs' floors") != std::string::npos && total != failedTotal.end() && total->second >= 2)
        {
            dropped.insert(d.mSteps[a.mTag].mEntity);
        }
    }
    if (dropped.empty())
    {
        return;
    }
    const auto gone = [&dropped](const Goap::Fact& f)
    {
        for (const u32 id : dropped)
        {
            if (f.mKey == Key::LedDown(id) || f.mKey == Key::Mud(id))
            {
                return true;
            }
        }
        return false;
    };
    for (Goap::Action& a : d.mActions)
    {
        if (a.mTag < 0 || a.mTag >= static_cast<s32>(d.mSteps.size()) || d.mSteps[a.mTag].mKind != StepKind::eBlindEscort)
        {
            continue;
        }
        std::vector<u32>& group = d.mSteps[a.mTag].mGroup;
        group.erase(std::remove_if(group.begin(), group.end(), [&dropped](u32 id)
                                   { return dropped.count(id) != 0; }),
                    group.end());
        a.mPre.erase(std::remove_if(a.mPre.begin(), a.mPre.end(), gone), a.mPre.end());
        a.mEffects.erase(std::remove_if(a.mEffects.begin(), a.mEffects.end(), gone), a.mEffects.end());
    }
    // (an escort left with no one is no step)
    d.mActions.erase(std::remove_if(d.mActions.begin(), d.mActions.end(), [&d](const Goap::Action& a)
                                    { return a.mTag >= 0 && a.mTag < static_cast<s32>(d.mSteps.size()) && d.mSteps[a.mTag].mKind == StepKind::eBlindEscort && d.mSteps[a.mTag].mGroup.empty(); }),
                     d.mActions.end());
}

Domain Domain::Build(const NavGraph& nav, const World& world, s32 abeNode, const std::function<bool(s32 edge)>& edgeUsable, bool kills, bool saves)
{
    Builder b(nav, world, abeNode, edgeUsable, kills, saves);
    return b.Run();
}

// A crossing given a Slig farted dead first (BrewMachines) where the only farts at it are flown from past that crossing:
// wanted first, it is never crossed. Let go of where nothing known gets the Slig dead without it. (Zulag 9's first
// executive office: its door lands 250 from Slig#8008, which a fart only gets from inside the office, and which the
// guide has the Glukkon back into the electric fence. The door was never gone through.)
void Domain::Builder::FartsFirstToHand()
{
    Domain& d = mD;
    for (const std::pair<std::size_t, Goap::Fact>& first : mFartFirst)
    {
        std::vector<Goap::Action> without = d.mActions;
        without.erase(without.begin() + static_cast<std::ptrdiff_t>(first.first));
        if (Goap::Planner::Short(d.mStart, {first.second}, without) >= 0)
        {
            continue;
        }
        std::vector<Goap::Fact>& pre = d.mActions[first.first].mPre;
        const auto it = std::find(pre.begin(), pre.end(), first.second);
        if (it != pre.end())
        {
            pre.erase(it);
        }
    }
}

Domain Domain::Builder::Run()
{
    Start();
    Crossings();
    FleechLocks();
    FleechScrabs();
    Entities();
    ParamitePacks();
    ParamiteOrderSteps();
    Exits();
    TrapDoorSligs();
    Farts();
    Grenades();
    NakedSligButtons();
    VoiceLocks();
    TimedTrapDoors();
    SlogPens();
    GlukkonCalls();
    DrillSlogs();
    Orbs();
    Fliers();
    SligLocks();
    BrewMachines();
    PantsSligs();
    Zones();
    FootSwitchGates();
    ParamiteFleeches();
    WallFries();
    FleechDropRescues();
    Scrabs();
    DrillsOverMudokons();
    TrapDoorsUnderMudokons();
    BlindWheelCrews();
    MudLevers();
    SligBursts();
    GreetOffs();
    SligBurstsDeadFirst();
    CarStopSligs();
    SpawnedSligTakeOvers();
    RunPasts();
    SligRollPasts();
    DoorDraws();
    ZoneSlogs();
    TimedMines();
    SligSmashes();
    HangDrillSligs();
    RingMuds();
    FlyingMineRocks();
    AlarmSligs();
    LeadBees();
    ParamiteCorners();
    PlateLures();
    PlateAmbushes();
    RollingBalls();
    ParamiteSmashes();
    MeatDashes();
    PickUps();
    SlogMineLures();
    AwakeSlogDashes();
    Sentries();
    ChimeLocks();
    GuardedLevers();
    PenGates();
    FollowersBelow();
    LiftCalls();
    ShrykullZaps();
    // (AE, saving them, the Brewery: with the Shrykull's power and a zap planned, no chant for a rescue first: a chant turns
    // him into it (Abe::Motion_0_Idle_44EEB0), and the zap is gone. Zulag 7: the power from the three blind ones is for
    // the Slogs of 1760, then the five past them are chanted for.)
    if (mNav.Input().mIsAe && mNav.Input().mSaves && mWorld.mShrykull)
    {
        bool zap = false;
        for (const Goap::Action& a : mD.mActions)
        {
            zap = zap || (a.mTag >= 0 && a.mTag < static_cast<s32>(mD.mSteps.size()) && mD.mSteps[a.mTag].mKind == StepKind::eShrykull);
        }
        for (Goap::Action& a : mD.mActions)
        {
            if (!zap)
            {
                break;
            }
            const StepKind kind = a.mTag >= 0 && a.mTag < static_cast<s32>(mD.mSteps.size()) ? mD.mSteps[a.mTag].mKind : StepKind::eCross;
            if (kind == StepKind::eRescue || kind == StepKind::eBlindEscort || a.mName.rfind("Rescue ", 0) == 0)
            {
                a.mPre.push_back({Key::kShrykull, 0});
            }
        }
    }
    SligsDeadBeforeRescues();
    ShrykullGroups();
    FartsFirstToHand();
    PortalScreenChants();
    ChaseKillsOpenItsFloors();
    ChaseZoneGuardsWithNoWay();
    // Mudokons led to work wheels together past a Slog that a ring can drop: with it dead, not fed. A bone keeps it
    // a short while, which does for Abe on his own but not for leading a group by. (Zulag 5: the big Slog by the
    // bone sack, fed, was taken as out of the way of the wheels' Mudokons.) Only once no Slogs by a ring are left:
    // before that it reordered what comes first, and the Sloggies' drop failed.
    // A Slog let out to be dropped by a ring (TrapDoorSligs): the drop straight after the barrier that kept it is
    // opened, with only ways and levers between. Anything longer and it wanders off out of reach (Zulag 5's big
    // Slog: the plan went for bones in between). "pull the lever to open the right gate. Quickly climb back up
    // again. Go right across the top. The Slog will chase you."
    // (and over the top, off its floor: "Quickly climb back up again. Go right across the top." Walked along its
    // floor, it caught him.)
    for (const Release& release : mReleases)
    {
        const Goap::Fact released{Key::Released(release.mSlog), 1};
        if (mD.mStart.Has(release.mOpen))
        {
            mD.mStart.Set(released.mKey, 1);
        }
        for (Goap::Action& a : mD.mActions)
        {
            if (std::find(a.mEffects.begin(), a.mEffects.end(), release.mOpen) != a.mEffects.end())
            {
                a.mEffects.push_back(released);
                continue;
            }
            const DomainStep* step = a.mTag >= 0 && a.mTag < static_cast<s32>(mD.mSteps.size()) ? &mD.mSteps[a.mTag] : nullptr;
            bool keeps = step && step->mKind == StepKind::eUse;
            if (step && step->mKind == StepKind::eCross && step->mEdge >= 0 && step->mEdge < static_cast<s32>(mEdges.size()))
            {
                const NavNode& to = mNav.Nodes()[mEdges[step->mEdge].mTo];
                keeps = to.mHalf != release.mHalf || std::abs(to.mY - release.mFloorY) > 30;
            }
            if (!keeps && std::find(a.mPre.begin(), a.mPre.end(), released) == a.mPre.end())
            {
                a.mEffects.push_back({released.mKey, 0});
            }
        }
    }
    bool ringSlogsLeft = false;
    for (const Goap::Action& a : mD.mActions)
    {
        ringSlogsLeft = ringSlogsLeft || a.mName.rfind("Drop the Slogs through", 0) == 0;
    }
    for (const Entity& slog : ringSlogsLeft ? NoneOf<Entity>() : mWorld.mEntities)
    {
        if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mSwitch <= 1)
        {
            continue;
        }
        const Goap::Fact dead{Key::Mud(slog.mId), 2};
        bool kills = false;
        for (const Goap::Action& a : mD.mActions)
        {
            kills = kills || std::find(a.mEffects.begin(), a.mEffects.end(), dead) != a.mEffects.end();
        }
        if (!kills)
        {
            continue;
        }
        for (Goap::Action& a : mD.mActions)
        {
            if (a.mName.rfind("Work together", 0) != 0)
            {
                continue;
            }
            for (Goap::Fact& f : a.mPre)
            {
                if (f.mKey == Key::Switch(slog.mSwitch) && f.mValue == 1)
                {
                    f = dead;
                }
            }
        }
    }
    // (AO: a Slig taken over and walked over a kennel's invisible switch shoots the Slogs it lets out (ClearSligTask holds
    // facing it): the kennel's floor is open after, GameView's MarkAoKennels. The Rupture Farms return's path 18.)
    if (!mNav.Input().mIsAe)
    {
        for (std::size_t ai = 0; ai < mD.mActions.size() && ai < mD.mSteps.size(); ai++)
        {
            Goap::Action& a = mD.mActions[ai];
            const DomainStep& st = mD.mSteps[a.mTag];
            if (st.mKind != StepKind::eBurstSlig || (st.mOther == 0 && st.mTarget == 0))
            {
                continue;
            }
            const Entity* slig = mWorld.Find(st.mEntity);
            const s32 from = slig ? SligNode(mNav, *slig) : -1;
            // (with a lever to pull: the cells it walks by to it, and on to the second, KennelZonesWalked)
            std::vector<s32> walked;
            const bool walkKnown = from >= 0 && LeverWalkOfSlig(mNav, mWorld, st, from, walked);
            for (std::size_t i = 0; from >= 0 && i < mWorld.mSlogSpawners.size(); i++)
            {
                const NavFeature* zone = nullptr;
                for (const NavFeature& f : mNav.Input().mFeatures)
                {
                    zone = f.mKind == FeatureKind::eSwitchZone && f.mSwitch == mWorld.mSlogSpawners[i][2] && f.mA == 0 ? &f : zone;
                }
                const auto inZone = [&](s32 n)
                {
                    const NavNode& c = mNav.Nodes()[n];
                    return c.mX >= zone->mX1 && c.mX <= zone->mX2 && std::abs(c.mY - zone->mY2) <= 40;
                };
                // (a lever pull: only where its way to the lever goes over the zone, not wherever it could get to it. The Rupture
                // Farms return's path 8: Slig#4003 of the upper floor walked down and along the lower one to Lever#2007 (85), the
                // kennel of 81 on the upper one was never set going, and the plan had taken its floor for open after it: Lever#3003
                // (46) was Abe's to pull there, and the Slig the only way to it was spent. b91.)
                std::vector<s32> way;
                if (zone && (walkKnown ? std::any_of(walked.begin(), walked.end(), inZone) : mNav.FindPath(from, inZone, SligWays(mNav, mWorld, false), way)))
                {
                    a.mEffects.push_back({Key::Switch(World::KennelSwitch(i)), 1});
                }
            }
        }
    }
    // (AO: what kills a Slig sets its hazard switch too, which stands for it dead on the way out of a tunnel into its beat,
    // GameView's MarkAoTunnelSligs)
    if (!mNav.Input().mIsAe)
    {
        for (Goap::Action& a : mD.mActions)
        {
            std::vector<Goap::Fact> more;
            for (const Goap::Fact& f : a.mEffects)
            {
                const bool mud = f.mValue == 2 && f.mKey >= Key::Mud(0) && f.mKey < Key::Mud(1000000);
                const Entity* e = mud ? mWorld.Find(static_cast<u32>(f.mKey - Key::Mud(0))) : nullptr;
                if (e && e->mKind == EntityKind::eSlig)
                {
                    more.push_back({Key::Switch(World::HazardSwitch(e->mId)), 1});
                }
            }
            a.mEffects.insert(a.mEffects.end(), more.begin(), more.end());
        }
    }
    // AO: what sets switch 70 ends the game. GameEnderController (made by the first Slig that comes in paused, as the
    // ones of the lever's spawners do) waits for it, then plays the ending's movie. The Boardroom's last screen: "pull
    // the lever to add a few more Sligs to the party". The path has no way out but back, so the goal is this.
    if (!mNav.Input().mIsAe)
    {
        static const s32 kAoEndingSwitch = 70;
        for (Goap::Action& a : mD.mActions)
        {
            if (std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::Switch(kAoEndingSwitch), 1}) != a.mEffects.end())
            {
                a.mEffects.push_back({Key::kGameEnded, 1});
                // (and it is the way out of the path, as AE's Final Exit wheel is: a rescue whose way out is the ending, not the
                // door back, is one with a way out after it. The Boardroom: #6003 led to the portal past the 3 UXBs, below
                // falls with no way back to the door, was "no way out after 11 steps" and the game ended without him.)
                if (std::find(a.mEffects.begin(), a.mEffects.end(), Goap::Fact{Key::kExited, 1}) == a.mEffects.end())
                {
                    a.mEffects.push_back({Key::kExited, 1});
                }
            }
        }
    }
    BlindSlogEscorts();
    BreweryHealRings();
    SickGathers();
    TrapGathers();
    PenDrops();
    FeecoBlindLedge();
    GasHazards();
    if (!mNav.Input().mIsAe)
    {
        ChantsSpendRing(mD);
    }
    return mD;
}

void Domain::ChantsSpendRing(Domain& d)
{
    // (AO: Abe::Motion_150_Chant's first state: with the ring's power and no Shrykull's, a chant lets the ring go and the power is
    // gone, whatever the chant is for. The Rupture Farms return's path 16: come in with the ring for the mine by #6002, the
    // take-over of Slig#7012 on the way spent it, and the mine stayed.)
    for (Goap::Action& a : d.mActions)
    {
        const StepKind kind = a.mTag >= 0 && a.mTag < static_cast<s32>(d.mSteps.size()) ? d.mSteps[a.mTag].mKind : StepKind::eCross;
        if (kind == StepKind::eRingBlast || !ShrykullChantWaits(kind, a.mName))
        {
            continue;
        }
        bool has = false;
        for (const Goap::Fact& f : a.mEffects)
        {
            has = has || f.mKey == Key::kRing;
        }
        if (!has)
        {
            a.mEffects.push_back({Key::kRing, 0});
        }
    }
}

bool Domain::PenDrops(Domain& d, const World& world, PenGroup& group)
{
    group = PenGroup{};
    std::vector<std::size_t> drops;
    std::set<u32> muds;
    for (std::size_t i = 0; i < d.mActions.size(); i++)
    {
        const DomainStep& st = d.mSteps[d.mActions[i].mTag];
        // (or one dropped already, on the floor under the pens: led with the rest, past the Slogs once they are burst. Left
        // to their own rescues, Abe waited on the ledge of 1062 for the Slogs below to leap, for good.)
        const Entity* mud = st.mKind == StepKind::eRescue ? world.Find(st.mEntity) : nullptr;
        const s32 mudX = mud && mud->mLive ? mud->mLiveX : mud ? mud->CentreX() : 0;
        const s32 mudY = mud && mud->mLive ? mud->mLiveY : mud ? mud->mY2 : 0;
        const bool dropped = mud && mudY >= 700 && mudY <= 745 && mudX >= 850 && mudX <= 2150;
        if (!mud || (d.mActions[i].mName.find(", dropped through its trap door first") == std::string::npos && !dropped) || d.mStart.Has({Key::Mud(st.mEntity), 1}))
        {
            continue;
        }
        muds.insert(st.mEntity);
        // (in the group only where each switch it wants that is not so yet is one a flying Slig sets: Zulag 8's pen of
        // switch 19, whose lever is past the motion detector's tunnel, is left)
        bool pulled = true;
        for (const Goap::Fact& f : d.mActions[i].mPre)
        {
            if (f.mKey < Key::Switch(0) || f.mKey >= Key::Switch(256) || d.mStart.Has(f))
            {
                continue;
            }
            bool given = false;
            for (const Goap::Action& a : d.mActions)
            {
                given = given || (d.mSteps[a.mTag].mKind == StepKind::eFlierPull && std::find(a.mEffects.begin(), a.mEffects.end(), f) != a.mEffects.end());
            }
            pulled = pulled && given;
        }
        if (pulled)
        {
            drops.push_back(i);
        }
    }
    const Goap::Fact never{Key::Switch(255), 7};
    for (Goap::Action& a : d.mActions)
    {
        const DomainStep& st = d.mSteps[a.mTag];
        if ((st.mKind == StepKind::eRescue && muds.count(st.mEntity) != 0) || a.mName.rfind("Have Mudokon#", 0) == 0)
        {
            a.mPre.push_back(never);
        }
    }
    // (the Slogs of the floor they are led over, and the Sloggie of 2534 by the ledge he comes down from: woken as he went by
    // it, it ran along the floor after him and he died six times there, the group given up on)
    const std::vector<std::pair<s32, s32>> slogs = PenSlogs(world);
    const auto slogsFor = [&](s32, std::vector<Goap::Fact>& pre)
    {
        for (std::size_t i = 0; i < slogs.size(); i++)
        {
            pre.push_back({Key::PenSlogs(static_cast<s32>(i)), 1});
        }
    };
    if (drops.size() < 2)
    {
        // (one left: its own rescue, once the Slogs are burst)
        if (drops.size() == 1)
        {
            Goap::Action& a = d.mActions[drops.front()];
            a.mPre.erase(std::remove(a.mPre.begin(), a.mPre.end(), never), a.mPre.end());
            slogsFor(world.Find(d.mSteps[a.mTag].mEntity)->CentreX(), a.mPre);
        }
        return false;
    }
    // (the one furthest right first, and the one nearest the portal leads)
    std::sort(drops.begin(), drops.end(), [&](std::size_t a, std::size_t b)
              { return world.Find(d.mSteps[d.mActions[a].mTag].mEntity)->CentreX() > world.Find(d.mSteps[d.mActions[b].mTag].mEntity)->CentreX(); });
    for (const std::size_t i : drops)
    {
        const Goap::Action& a = d.mActions[i];
        for (const Goap::Fact& f : a.mPre)
        {
            if (f == never || (f.mKey == Key::kRegion && i != drops.front()) || std::find(group.mPre.begin(), group.mPre.end(), f) != group.mPre.end())
            {
                continue;
            }
            group.mPre.push_back(f);
        }
        for (const Goap::Fact& f : a.mEffects)
        {
            if (std::find(group.mGives.begin(), group.mGives.end(), f) == group.mGives.end())
            {
                group.mGives.push_back(f);
            }
        }
        group.mMuds.push_back(d.mSteps[a.mTag].mEntity);
    }
    slogsFor(world.Find(group.mMuds.front())->CentreX(), group.mPre);
    const DomainStep& lead = d.mSteps[d.mActions[drops.back()].mTag];
    group.mLead = lead.mEntity;
    group.mPortal = lead.mOther;
    return true;
}

// AE, saving them, the Brewery's path 5 (Zulag 6): the five of 525..699,880, whose only way to their portal (#8002, 1375,620)
// is up the lift, past the electric wall of switch 36 at 900,460 (off) and down through its trap doors at 925..1026 (open):
// switch 36 both ways at once, "can't be had from here" for good. The guide's way: "bring the Mudokons to the right edge of
// the trapdoors ... Go back through the well and pull the lever under them to drop them down. Take them right and free
// them." Led there and left with a wait (TrapGatherTask, Key::LedDown); then the lever (a plain use), and once they stand
// on the doors their rescues are the ones dropped through them first (MudokonThing).
bool Domain::FeecoOnLedge(s32 x, s32 y)
{
    return x >= 1975 && x <= 2250 && y >= 600 && y <= 640;
}

// The start state: the regions, the switches, where he is, what he has
void Domain::Builder::Start()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    Domain& d = mD;
    s32& regionCount = mRegionCount;
    std::vector<std::pair<s32, s32>>& follows = mFollows;
    // (a drop into the short beat of a Slig awake there is a way of its own: Crossings has it need that Slig dead; so is
    // one down in front of a Slig that faces it, LandsBySlig, which GoToTask keeps off)
    // (and getting on the beast he rides is a way of its own, there only where it is: MountFrom)
    mZSights = ZSights(nav, world);
    mShutZones = mSaves && !nav.Input().mIsAe ? ShuttingZones(nav, world) : std::vector<s32>{};
    const std::vector<s32>& shutZones = mShutZones;
    const std::vector<AoScrabLift> scrabLifts = AoScrabLifts(nav, world);
    mDoorDraws = nav.Input().mIsAe && mSaves ? FindDoorDraws(nav, world) : std::vector<DoorDraw>{};
    const std::vector<DoorDraw>& doorDraws = mDoorDraws;
    d.mRegions = nav.Regions(&regionCount, [&](s32 edge)
                             { return OntoDoorDrawFloor(nav, doorDraws, nav.Edges()[edge]) || NarrowBeatLanding(nav, world, nav.Edges()[edge]) != 0 || LandsBySlig(nav, world, nav.Edges()[edge], nullptr, true) || nav.Edges()[edge].mKind == EdgeKind::eMount ||
                                      RideOntoSlig(nav, world, nav.Edges()[edge]) != 0 || OntoLiftAway(nav, world, nav.Edges()[edge]) || IntoZSight(nav, mZSights, nav.Edges()[edge]) ||
                                      (SleeperWoken(nav, world, nav.Edges()[edge].mTo) != 0 && SleeperWoken(nav, world, nav.Edges()[edge].mFrom) == 0) ||
                                      SleeperWokenLanding(nav, world, nav.Edges()[edge]) != 0 ||
                                      // (AO, saving them: and one down or along onto the floor of spawners' Sligs that walk no chase,
                                      // SpawnGuards: Crossings has it need them dead)
                                      !SpawnGuards(nav, world, nav.Edges()[edge]).empty() ||
                                      OntoIdleAoSlogFloor(nav, world, nav.Edges()[edge]) || (mSaves && OntoChasingAoSlogFloor(nav, world, nav.Edges()[edge])) || OntoAoScrabFloor(nav, world, nav.Edges()[edge], scrabLifts) ||
                                      Domain::ParamiteWebHoist(nav, world, nav.Edges()[edge]) || OntoCorneredParamite(nav, world, nav.Edges()[edge]) ||
                                      world.mMineBlocked.count(edge) != 0 ||
                                      // (AE, saving them: a hop over a scrap of floor, a way only once its landing's Mudokons are saved)
                                      (nav.Input().mIsAe && mSaves && nav.Edges()[edge].mOverScrap) ||
                                      // (AO: and a hoist up where bats fly, dear, so that the plan weighs it against another way
                                      // (NavGraph::BatHung): taken as part of a walk about a region, it was never weighed. The
                                      // Stock Yards' way back, path 3: up past the bats to 3687,216 before the portal past the mines.)
                                      (nav.Edges()[edge].mKind == EdgeKind::eHoistUp && nav.BatHung(nav.Edges()[edge].mTo)) ||
                                      IntoShuttingZone(nav, shutZones, nav.Edges()[edge]) != 0 ||
                                      LiftPastSligs(nav, world, nav.Edges()[edge], nullptr); },
                             // (AO: and the way onto a chase spawner's floor from its side with its Slig dead, its switch off or the
                             // Shrykull's power in hand (GameView::MarkChaseSpawnEntries): nothing in a plan turns that back, and
                             // as a region apart, the walk back off it took the name of a crossing, which an early give-up kept
                             // shut for good. The Rupture Farms return's path 16: 5360,314->4711,313, given up at the start with
                             // Sligs about, and #1003, #4005 and #10000 beyond it never gone for.)
                             [&](s32 sw)
                             { return world.GoneForGood(sw) || (sw >= World::ChaseSpawnSwitch(0) && sw < World::DoorSwitch(0) && world.Switch(sw) != 0); });

    // Switches that go on and off with another (a timer trigger's outputs): whatever sets the one sets them
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSwitchLogic && e.mHoldOnly && e.mInputs[0] > 1 && e.mSwitch > 1)
        {
            follows.push_back({e.mInputs[0], e.mSwitch});
        }
    }

    for (s32 i = 0; i < 256; i++)
    {
        if (world.mSwitches[i] || world.mGatesGone.count(static_cast<s32>(i)) != 0 ? world.Switch(static_cast<s32>(i), world.mGatesGone.count(static_cast<s32>(i)) == 0) != 0 : false)
        {
            d.mStart.Set(Key::Switch(i), 1);
        }
    }
    // (AO: a Slog kennel's floor open, GameView's MarkAoKennels)
    for (std::size_t i = 0; !nav.Input().mIsAe && i < world.mSlogSpawners.size(); i++)
    {
        if (world.Switch(World::KennelSwitch(i)) != 0)
        {
            d.mStart.Set(Key::Switch(World::KennelSwitch(i)), 1);
        }
    }
    // (AO: a Slig spawner that starts out after him, its Slig dead or its switch off: the way onto its floor of its screen from
    // another, GameView::MarkChaseSpawnEntries)
    for (const Entity& e : !nav.Input().mIsAe ? world.mEntities : NoneOf<Entity>())
    {
        if (e.mKind == EntityKind::eSlig && e.mSwitch > 1 && e.mInputs[0] == 1 && world.Switch(World::ChaseSpawnSwitch(e.mId)) != 0)
        {
            d.mStart.Set(Key::Switch(World::ChaseSpawnSwitch(e.mId)), 1);
        }
        if (e.mKind == EntityKind::eSlig && e.mSwitch > 1 && e.mInputs[0] == 1 && world.Switch(World::ChaseZoneSwitch(e.mId)) != 0)
        {
            d.mStart.Set(Key::Switch(World::ChaseZoneSwitch(e.mId)), 1);
        }
    }
    // (AO: a Slog the map has asleep, dead: its hazard switch, which the zone that wakes it (GameView's MarkZoneSlogs) and the
    // take-overs on its screen wait on. Without it the Rupture Farms return's path 8 kept the zone by the door of 390 shut after
    // the Slog of 291 was dead, and there was no way back out.)
    for (std::size_t i = 0; !nav.Input().mIsAe && i < world.mAoSlogsAsleep.size(); i++)
    {
        if (world.mAoSlogsAsleep[i].mGone)
        {
            d.mStart.Set(Key::Switch(World::HazardSwitch(world.mAoSlogsAsleep[i].mId)), 1);
        }
    }
    if (abeNode >= 0)
    {
        d.mStart.Set(Key::kRegion, d.mRegions[abeNode] + 1);
    }
    d.mStart.Set(world.ThrowablesAreMeat() ? Key::kMeat : Key::kRocks, world.mRocks);
    d.mStart.Set(Key::kInvis, world.mInvisEver ? 1 : 0);
    d.mStart.Set(Key::kInvisNow, world.mInvisCharge || world.mInvisible || world.mInvisComing ? 1 : 0);
    // (AE, saving them all: on, and nearly run out, with none held: as good as none for what is planned now. The Mudomo
    // vault's path 12: the power of the lock of 1380, used on the Fleeches of 1500, ran out on the way up to the Paramites
    // it was planned for; the lock of 612,1160 on the way gives it again)
    if (mSaves && nav.Input().mIsAe && world.mInvisible && !world.mInvisCharge && !world.mInvisComing && world.mInvisLeft < 150)
    {
        d.mStart.Set(Key::kInvisNow, 0);
    }
    d.mStart.Set(Key::kShrykull, world.mShrykull ? 1 : 0);
    if (world.mRing)
    {
        d.mStart.Set(Key::kRing, 1);
    }
    // (AO, saving them, where a lift stays where it is ridden to (NavInput::mLiftsStay): the stop it is at, Key::LiftAt, for the
    // Mudokons' ways onto it (MudokonThing) and the ways off another stop that take it away)
    for (s32 f = 0; mSaves && nav.Input().mLiftsStay && f < static_cast<s32>(nav.Input().mFeatures.size()); f++)
    {
        const NavFeature& stop = nav.Input().mFeatures[static_cast<std::size_t>(f)];
        if (stop.mKind == FeatureKind::eLiftStop && world.LiftAtStop(stop.mX1, stop.mX2, stop.mY1, stop.mA != 0))
        {
            d.mStart.Set(Key::LiftAt(f), 1);
        }
    }
}

// From region to region: the crossings of the nav graph, with what each needs
// What the ways between two regions are told apart by, of which the cheapest of each is kept: the gate or trap door it waits
// on, the lift it waits for. (AE, saving them, the Brewery: and the mine it waits on, apart from a way that waits on none.
// Zulag 2, back left over the mines of 2775..2849: the running jump from 2912,1240 runs onto the mine of 2825 and the one
// from 2937 clears it; only the first was kept, and the way back to the pair waited on mines only a flying Slig let out from
// that side can get at.)
s32 Domain::Builder::CheapestApart(const NavEdge& e, bool barrier) const
{
    if (barrier && e.mFeature < 0 && mSaves && mNav.Input().mIsAe && mWorld.mBrewery && mNav.Input().mZulag2)
    {
        s32 sw = 0;
        s32 value = 0;
        mNav.Condition(e, &sw, &value);
        return -100000 - sw * 2 - value;
    }
    return barrier ? e.mFeature : (OntoLiftAway(mNav, mWorld, e) ? -2 - mNav.Nodes()[e.mTo].mLiftStop : -1);
}

// What can be done with each thing of the path: levers, locks, wheels, Mudokons, mines...
void Domain::Builder::Entities()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    bool& kills = mKills;
    Domain& d = mD;
    std::vector<std::pair<s32, s32>>& follows = mFollows;
    std::map<u32, FleechLure>& lures = mLures;
    std::set<s32>& letOut = mLetOut;
    std::set<u32>& huntable = mHuntable;
    std::set<s32>& huntGates = mHuntGates;
    for (const Entity& entity : world.mEntities)
    {
        DomainStep step;
        step.mEntity = entity.mId;
        const std::string name = std::string(EntityKindName(entity.mKind)) + "#" + std::to_string(entity.mId);
        switch (entity.mKind)
        {
            case EntityKind::eLever:
            case EntityKind::ePullRing:
            case EntityKind::eWorkWheel:
            case EntityKind::eHandStone:
            case EntityKind::eSlapLock:
                UseThing(entity, name, step);
                break;
            case EntityKind::eScrab:
                ScrabThing(entity, name, step);
                break;
            case EntityKind::eFleech:
                FleechThing(entity, name, step);
                break;
            case EntityKind::eSwitchLogic:
                SwitchLogicThing(entity, name, step);
                break;
            case EntityKind::eMineCar:
                MineCarThing(entity, name, step);
                break;
            case EntityKind::eRockSack:
                RockSackThing(entity, name, step);
                break;
            case EntityKind::ePantsLocker:
                PantsLockerThing(entity, name, step);
                break;
            case EntityKind::eUxb:
                UxbThing(entity, name, step);
                break;
            case EntityKind::eMine:
                MineThing(entity, name, step);
                break;
            case EntityKind::eMudokon:
                MudokonThing(entity, name, step);
                break;
            default:
                break;
        }
    }
}

// The ways out of the path
void Domain::Builder::Exits()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::set<u32>& huntable = mHuntable;
    // The end of the game: the brewery's "Final Exit" wheel, turned ("Climb up and turn the wheel marked 'Final
    // Exit'"). The game takes it from there, to whichever ending he has earned.
    for (const Entity& wheel : world.mGameEnds ? world.mEntities : NoneOf<Entity>())
    {
        const s32 node = wheel.mKind == EntityKind::eWorkWheel && wheel.mSwitch == 100 ? UseNode(nav, wheel, nullptr) : -1;
        if (node >= 0 && world.Switch(100) == 0)
        {
            DomainStep step;
            step.mKind = StepKind::eUse;
            step.mEntity = wheel.mId;
            add("Turn the Final Exit, WorkWheel#" + std::to_string(wheel.mId) + " sw100", {regionFact(node), {Key::Switch(100), 0}}, {{Key::Switch(100), 1}, {Key::kExited, 1}}, 150, step);
        }
    }
    for (std::size_t i = 0; i < nav.Exits().size(); i++)
    {
        DomainStep step;
        step.mKind = StepKind::eExit;
        step.mEdge = static_cast<s32>(i);
        const NavExit& x = nav.Exits()[i];
        const NavFeature& f = nav.Input().mFeatures[x.mFeature];
        if (x.mNode < 0)
        {
            add("Exit by switch " + std::to_string(f.mSwitch) + " to path " + std::to_string(f.mDestPath), {{Key::Switch(f.mSwitch), 1}}, {{Key::kExited, 1}}, 50, step);
            continue;
        }
        std::vector<Goap::Fact> pre{regionFact(x.mNode)};
        // A lock in the path that makes him invisible, and Fleeches in it: that is how they are meant to be got
        // past, so not out without it
        bool lock = false;
        bool fleeches = false;
        for (const Entity& e : world.mEntities)
        {
            // (a lock that gives the power and nothing else: one with a ghost is on the way to a door anyhow)
            lock = lock || (e.mKind == EntityKind::eSlapLock && e.mInputs[0] > 0 && e.mSwitch <= 1);
            fleeches = fleeches || e.mKind == EntityKind::eFleech;
        }
        if (lock && fleeches)
        {
            pre.push_back({Key::kInvis, 1});
        }
        if (f.mKind == FeatureKind::eDoor && f.mStartClosed && f.mSwitch > 0)
        {
            pre.push_back({Key::Switch(f.mSwitch), 1});
        }
        // (and one that starts open shuts once its switch is on, Door.cpp: Hub 2's doors to the Zulags it has done,
        // gone for again and again in the run through the brewery)
        // (a door's own switch, not a tasks door's "all on", which the door acts on only while it is shown: the
        // Mudomo hub's door to path 7 was gone through with it so)
        if (f.mKind == FeatureKind::eDoor && !f.mStartClosed && f.mSwitch > 1 && f.mSwitch < 256)
        {
            pre.push_back({Key::Switch(f.mSwitch), 0});
        }
        // (a well that leads out only with its switch on)
        if (f.mKind == FeatureKind::eWellExpress && f.mSwitch > 1 && f.mDestPath < 0 && f.mOnDestPath >= 0)
        {
            pre.push_back({Key::Switch(f.mSwitch), 1});
        }
        // (one under a drill that a switch sets going: with that off. He stands there a while going in.)
        for (const Entity& drill : world.mEntities)
        {
            const NavNode& at = nav.Nodes()[x.mNode];
            if (x.mNode >= 0 && drill.mKind == EntityKind::eDrill && drill.mInputs[0] == 1 && drill.mSwitch > 1 && drill.mHalf == at.mHalf && at.mX >= drill.mX1 - 14 && at.mX <= drill.mX2 + 14 && at.mY >= drill.mY1 &&
                at.mY <= drill.mY2 + 10)
            {
                pre.push_back({Key::Switch(drill.mSwitch), drill.mInputs[1] ? 1 : 0});
            }
        }
        // AE, saving them all: a way out on the floor of a Paramite on its own, with too little of that floor behind it
        // for it to back off from him (ParamiteCornered, from where it is or where the map puts it while it is not
        // about yet): only unseen. The Mudomo vault's path 12, door #8007 to the secret of path 15 at 787,1120, up the
        // hoist at 912 by the Paramite of 887 with the floor ending at 750: he died there over 400 times. The
        // walkthrough parks it first; the lock of 612,1160 makes him invisible, and that does as well.
        if (mSaves && nav.Input().mIsAe && x.mNode >= 0 && nav.Nodes()[x.mNode].mLine >= 0)
        {
            const NavNode& at = nav.Nodes()[x.mNode];
            const NavLine& line = nav.Input().mLines[at.mLine];
            const s32 lo = std::min(line.mX1, line.mX2);
            const s32 hi = std::max(line.mX1, line.mX2);
            bool cornered = false;
            for (const Entity& para : world.mEntities)
            {
                if (para.mKind != EntityKind::eParamite || para.mGone || para.mHalf != at.mHalf)
                {
                    continue;
                }
                s32 px = para.CentreX();
                s32 py = para.mY2;
                bool taken = false;
                for (const ParamiteAt& p : world.mParamites)
                {
                    if (p.mId == para.mId)
                    {
                        px = p.mX;
                        py = p.mY;
                        taken = p.mPossessed || p.Hidden();
                    }
                }
                const s32 on = nav.NodeAt(px, py, at.mHalf, 30);
                if (taken || on < 0 || nav.Nodes()[on].mLine != at.mLine || WallBetween(nav, px, at.mX, at.mY, at.mHalf) || GateBetween(nav, world, px, at.mX, at.mY, at.mHalf))
                {
                    continue;
                }
                const s32 room = px >= at.mX ? hi - at.mX : at.mX - lo;
                cornered = cornered || room < 8 * NavGraph::GridStep(at.mHalf);
            }
            if (cornered && std::find(pre.begin(), pre.end(), Goap::Fact{Key::kInvisNow, 1}) == pre.end())
            {
                pre.push_back({Key::kInvisNow, 1});
            }
        }
        // Fleeches asleep by the way out that a Scrab can be had to kill: dead first (they wake as he comes up)
        for (const Entity& fl : world.mEntities)
        {
            const NavNode& at = nav.Nodes()[x.mNode];
            if (fl.mKind == EntityKind::eFleech && huntable.count(fl.mId) != 0 && fl.mHalf == at.mHalf && std::abs(fl.mY2 - at.mY) * (at.mHalf ? 2 : 1) <= 30 && std::abs(fl.CentreX() - at.mX) * (at.mHalf ? 2 : 1) <= 100)
            {
                pre.push_back({Key::Mud(fl.mId), 2});
            }
        }
        // AO: a Slig awake that stands on the way out, a door: dead first (it doesn't make way). The Rupture Farms return's
        // path 4, the Slig on the door of 4636 to path 8: gone for with it there, Abe was shot twelve times over.
        for (const Entity& guard : world.mEntities)
        {
            const NavNode& at = nav.Nodes()[x.mNode];
            if (!nav.Input().mIsAe && f.mKind == FeatureKind::eDoor && guard.mKind == EntityKind::eSlig && !guard.mGone && guard.mState != 1 && guard.mSwitch <= 1 && guard.mHalf == at.mHalf &&
                std::abs(guard.CentreX() - at.mX) <= NavGraph::GridStep(at.mHalf) && std::abs(guard.mY2 - at.mY) <= 20 && !d.mStart.Has({Key::Mud(guard.mId), 2}))
            {
                pre.push_back({Key::Mud(guard.mId), 2});
            }
        }
        // AO: a bird portal on a floor a Slig is awake on, on its screen: dead first. It is chanted open, and he stands there
        // the while. Paramonia's path 9, the portal of 1482 to the temple with the Slig of 1425: shot as he chanted.
        if (!nav.Input().mIsAe && f.mKind == FeatureKind::ePortal && x.mNode >= 0)
        {
            const NavNode& at = nav.Nodes()[x.mNode];
            // (from the map's Sligs too, as LiftPastSligs: one on a screen not loaded yet is there all the same)
            for (const Entity& slig : world.mEntities)
            {
                if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState == 1 || slig.mSwitch > 1 || slig.mHalf != at.mHalf || world.mFleechKilled.count(slig.mId) != 0 ||
                    d.mStart.Has({Key::Mud(slig.mId), 2}))
                {
                    continue;
                }
                const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
                const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
                bool taken = false;
                for (const SligAt& live : world.mSligs)
                {
                    taken = taken || (live.mId == slig.mId && (live.mPossessed || live.mAsleep));
                }
                if (!taken && std::abs(sy - at.mY) <= 20 && std::abs(sx - at.mX) <= 250 && nav.CameraOf(sx, sy - 5) == nav.CameraOf(at.mX, at.mY - 5))
                {
                    pre.push_back({Key::Mud(slig.mId), 2});
                }
            }
        }
        if (packBars(x.mNode))
        {
            pre.push_back({Key::kPackFed, 1});
            DomainStep feed;
            feed.mKind = StepKind::eMeatFeed;
            feed.mEdge = x.mNode;
            add("Throw meat for the Paramites on the way to the exit at " + std::to_string(nav.Nodes()[x.mNode].mX) + "," + std::to_string(nav.Nodes()[x.mNode].mY), {regionFact(x.mNode), {Key::kMeat, 1}}, {{Key::kPackFed, 1}}, 300, feed);
            d.mActions.back().mSpend = {Key::kMeat, 1};
        }
        std::vector<Goap::Fact> exited{{Key::kExited, 1}};
        if (nav.Nodes()[x.mNode].mRide)
        {
            exited.push_back({Key::kRodeOut, 1});
        }
        add(ExitName(nav, x), pre, exited,
            // (one that says it leads to this very path, in another level: dear, the last of the ways out to be tried.
            // Bonewerkz' Executive Office, the door Abe comes out of: it leads back in.)
            // (and dearer each time it has been gone for: of the ways to one path the one not tried yet is next.
            // FeeCo's hub has three doors to its path 9, which are three places: back from Bonewerkz he went
            // by the one to the ledge with the lever again and again, never by the one to the Barracks' floor.)
            200 + (f.mDestPath >= 0 && f.mDestPath == nav.Input().mPath ? 2000 : 0) + 700 * std::min(5, world.mExitUses.count(static_cast<s32>(i)) ? world.mExitUses.at(static_cast<s32>(i)) : 0), step);
    }
}

// A zone that sets a switch when he is in it
void Domain::Builder::Zones()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    // A zone that sets a switch when he is in it (an invisible switch): being there is a thing to do like pulling
    // a lever. The Barracks' path 14: the trap door at 1700,1420 is opened by the zone over it.
    {
        std::set<s32> done;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind != FeatureKind::eSwitchZone || f.mA != 0 || f.mSwitch <= 1 || world.Switch(f.mSwitch) != 0 || done.count(f.mSwitch) != 0)
            {
                continue;
            }
            // (AO, saving them: not one that lets out spawners' Sligs which walk no chase, ZoneLetsOut: they drop by him there and
            // shoot at once. It is a Slig taken over that is walked in, SligBursts. The Rupture Farms return's path 15, the zone of
            // switch 60 at 5573..5745,1175: "Four other Sligs fall from the sky and kill you".)
            bool letsOut = false;
            for (std::size_t i = 0; i < world.mEntities.size() && !letsOut; i++)
            {
                letsOut = world.mEntities[i].mSwitch == f.mSwitch && ZoneLetsOut(nav.Input(), world, i);
            }
            if (letsOut)
            {
                continue;
            }
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if ((f.mAnyScale || f.mHalf == node.mHalf) && !node.mHazard && node.mX >= f.mX1 && node.mX <= f.mX2 && node.mY - 5 >= f.mY1 && node.mY - 5 <= f.mY2)
                {
                    DomainStep zone;
                    zone.mKind = StepKind::eZone;
                    zone.mEdge = static_cast<s32>(n);
                    zone.mOther = static_cast<u32>(f.mSwitch);
                    add("Walk into the zone of switch " + std::to_string(f.mSwitch) + " at " + std::to_string(node.mX) + "," + std::to_string(node.mY), {regionFact(static_cast<s32>(n)), {Key::Switch(f.mSwitch), 0}}, {{Key::Switch(f.mSwitch), 1}}, 150, zone);
                    done.insert(f.mSwitch);
                    break;
                }
            }
        }
    }
}

} // namespace BotAe
