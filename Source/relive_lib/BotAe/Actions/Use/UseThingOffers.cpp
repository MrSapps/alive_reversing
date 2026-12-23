#include "../../Domain.hpp"
#include "../TaskBase.hpp"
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
#include "../../Planner/DomainHelpers.hpp"

namespace BotAe {

void Domain::Builder::UseThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    Domain& d = mD;
    std::map<u32, FleechLure>& lures = mLures;
    std::set<s32>& letOut = mLetOut;
    std::set<u32>& huntable = mHuntable;
    std::set<s32>& huntGates = mHuntGates;
    // (a lock that has been slapped is done: its switch is as good as on)
    if (entity.mKind == EntityKind::eSlapLock && world.mLocksSlapped.count(entity.mId) != 0)
    {
        if (entity.mSwitch > 1)
        {
            d.mStart.Set(Key::Switch(entity.mSwitch), 1);
        }
        return;
    }
    const s32 node = UseNode(nav, entity, nullptr);
    // A Fleech hanging over a lock bites whoever slaps it: it has to be dead first (the walkthrough has
    // a Scrab do it)
    std::vector<Goap::Fact> guards;
    // (the ones of them that are Paramites loose on its floor: see the last resort at the plain use)
    std::vector<Goap::Fact> packGuards;
    // (the gates that shut those Paramites out of where he works it, and whether every one of them has one)
    std::vector<Goap::Fact> packShut;
    bool packGated = true;
    // (the shut gates that keep Paramites out of where he works it now, and how many they keep out)
    std::vector<Goap::Fact> packKept;
    s32 shutOutNow = 0;
    s32 paramitesNear = 0;
    if (entity.mKind == EntityKind::eSlapLock)
    {
        for (const Entity& f : world.mEntities)
        {
            if (f.mKind == EntityKind::eFleech && f.mHalf == entity.mHalf && std::abs(f.CentreX() - entity.CentreX()) <= 40 && std::abs(f.mY2 - entity.mY2) <= 120)
            {
                // (nor one asleep on the floor by a lock that gives the power to go unseen: the slap
                // wakes it, and he is off and unseen before it strikes. The walkthrough's way with
                // the fifth of the Mudanchee vaults: "sneak up to the Ghost Lock and slap it. Run
                // back to the right and climb up. Turn invisible")
                // (unless a Scrab can be had to kill it first: then that is the way, and the power is
                // kept for something else)
                if (f.mInputs[0] != 0 && f.mInputs[1] == 0 && entity.mInputs[0] > 0 && huntable.count(f.mId) == 0)
                {
                    continue;
                }
                // (nor one that is under the lock's floor altogether: on the floor below, or hung
                // from the underside of this one. The Mudomo vault's path 12)
                if (node >= 0 && f.mY1 >= nav.Nodes()[node].mY - 5)
                {
                    continue;
                }
                // (not one with a floor between it and the lock: it hangs over that floor)
                bool floorBetween = false;
                for (const NavNode& n : nav.Nodes())
                {
                    floorBetween = floorBetween || (n.mHalf == f.mHalf && std::abs(n.mX - f.CentreX()) <= 13 && n.mY >= f.mY2 && n.mY < entity.mY2 - 20);
                }
                if (!floorBetween)
                {
                    guards.push_back({Key::Mud(f.mId), 2});
                }
            }
        }
    }
    // Paramites on the floor it is used from, with no wall between. Two or more hunt him along it: only
    // unseen then (the Mudomo vaults' path 10: "turn invisible and run past the Paramites ... quickly
    // go down and slap the Ghost Lock, then get back up before the invisibility wears off"). One alone
    // keeps off him until it is cornered, and near it he corners it: that one is drawn off with meat
    // ("throw some meat behind you to get rid of the Paramite, then slap the Ghost Lock").
    u32 shy = 0;
    Goap::Fact shyFact{0, 0};
    if ((entity.mKind == EntityKind::eSlapLock || entity.mKind == EntityKind::eLever) && node >= 0)
    {
        const NavNode& at = nav.Nodes()[node];
        std::vector<u32> pack;
        s32 nearest = 100000;
        for (const Entity& para : world.mEntities)
        {
            // (one that came down its web counts as well, once it is down: the second Mudomo vault's #3000, let go
            // at the right end of the locks' floor, was left out, and the plan went on to the second lock with no
            // gate shut behind him. Saving runs only)
            bool webDown = false;
            for (const ParamiteAt& live : world.mParamites)
            {
                webDown = webDown || (live.mId == para.mId && !live.Hidden() && !live.mPossessed);
            }
            if (para.mKind != EntityKind::eParamite || para.mGone || para.mHalf != at.mHalf || (para.mInputs[0] != 0 && !(nav.Input().mSaves && webDown)) || !nav.Input().mIsAe)
            {
                continue;
            }
            s32 px = para.CentreX();
            s32 py = para.mY2;
            for (const ParamiteAt& live : world.mParamites)
            {
                if (live.mId == para.mId)
                {
                    px = live.mX;
                    py = live.mY;
                }
            }
            const s32 on = nav.NodeAt(px, py, para.mHalf, 30);
            // (of the gates between, the one nearest the lock: shut now, it is the one kept shut; open, with another
            // shut further off, that further one is no matter, as this one may be shut instead. The second Mudomo
            // vault: #3000 behind the first lock's gate 106, kept by it for the second lock, which can't be got to
            // with 106 shut, where the second lock's own gate 107 would do. Saving runs only)
            const NavFeature* nearGate = nullptr;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                const s32 gx = (f.mX1 + f.mX2) / 2;
                if (nav.Input().mSaves && f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == at.mHalf && std::abs(f.mY2 - at.mY) * (at.mHalf ? 2 : 1) <= 30 && gx > std::min(px, at.mX) && gx < std::max(px, at.mX) &&
                    (!nearGate || std::abs(gx - at.mX) < std::abs((nearGate->mX1 + nearGate->mX2) / 2 - at.mX)))
                {
                    nearGate = &f;
                }
            }
            const bool nearOpen = nearGate && world.Switch(nearGate->mSwitch) == (nearGate->mStartClosed ? 1 : 0);
            // (one shut out now behind a gate: that gate kept shut while it is worked. The second Mudomo vault's
            // locks: shut in with the lock by the plate, the plan stepped on the other plate first, which let the
            // Paramites back in on him.)
            if (on >= 0 && nav.Nodes()[on].mLine == at.mLine && !WallBetween(nav, px, at.mX, at.mY, at.mHalf) && GateBetween(nav, world, px, at.mX, at.mY, at.mHalf) && !nearOpen)
            {
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    const s32 gx = (f.mX1 + f.mX2) / 2;
                    const bool shutNow = f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && world.Switch(f.mSwitch) != (f.mStartClosed ? 1 : 0);
                    if (shutNow && (!nearGate || &f == nearGate) && f.mHalf == at.mHalf && std::abs(f.mY2 - at.mY) * (at.mHalf ? 2 : 1) <= 30 && gx > std::min(px, at.mX) && gx < std::max(px, at.mX))
                    {
                        const Goap::Fact keepIt{Key::Switch(f.mSwitch), f.mStartClosed ? 0 : 1};
                        if (std::find(packKept.begin(), packKept.end(), keepIt) == packKept.end())
                        {
                            packKept.push_back(keepIt);
                        }
                        shutOutNow++;
                    }
                }
            }
            if (on >= 0 && nav.Nodes()[on].mLine == at.mLine && !WallBetween(nav, px, at.mX, at.mY, at.mHalf) && (!GateBetween(nav, world, px, at.mX, at.mY, at.mHalf) || nearOpen))
            {
                pack.push_back(para.mId);
                nearest = std::min(nearest, std::abs(px - at.mX));
                // (and the gate between, open now, that shuts it out: the one nearest him)
                const NavFeature* gate = nullptr;
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    const s32 gx = (f.mX1 + f.mX2) / 2;
                    // (one in the gateway counts as beyond it: the gate comes down between)
                    const s32 slack = NavGraph::GridStep(at.mHalf) / 2;
                    if (f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == at.mHalf && std::abs(f.mY2 - at.mY) * (at.mHalf ? 2 : 1) <= 30 && (gx - at.mX) * (px - at.mX) > 0 &&
                        std::abs(gx - at.mX) < std::abs(px - at.mX) + slack &&
                        (!gate || std::abs(gx - at.mX) < std::abs((gate->mX1 + gate->mX2) / 2 - at.mX)))
                    {
                        gate = &f;
                    }
                }
                const Goap::Fact shutIt = gate ? Goap::Fact{Key::Switch(gate->mSwitch), gate->mStartClosed ? 0 : 1} : Goap::Fact{};
                packGated = packGated && gate;
                if (gate && std::find(packShut.begin(), packShut.end(), shutIt) == packShut.end())
                {
                    packShut.push_back(shutIt);
                }
            }
        }
        paramitesNear = static_cast<s32>(pack.size()) + shutOutNow;
        if (pack.size() >= 2 || (pack.size() == 1 && nearest <= 250))
        {
            for (u32 id : pack)
            {
                guards.push_back({Key::Mud(id), 2});
                packGuards.push_back({Key::Mud(id), 2});
            }
            if (pack.size() == 1)
            {
                shy = pack[0];
                shyFact = {Key::Mud(shy), 2};
            }
        }
    }
    // (what it takes with the meat thrown: everything but that Paramite out of the way)
    const auto withMeat = [&shyFact](std::vector<Goap::Fact> pre)
    {
        pre.erase(std::remove(pre.begin(), pre.end(), shyFact), pre.end());
        return pre;
    };
    DomainStep meatStep;
    meatStep.mKind = StepKind::eMeatUse;
    meatStep.mEntity = entity.mId;
    meatStep.mOther = shy;
    // Or led off: got to follow him away from it and come back to by another way (the walkthrough's
    // way with the first of the Mudanchee vaults)
    const FleechLure lure = lures.count(entity.mId) ? lures[entity.mId] : FleechLure();
    if (entity.mKind == EntityKind::eSlapLock && entity.mInputs[0] > 0 && node >= 0 && !world.mInvisEver && entity.mSwitch <= 1)
    {
        step.mKind = StepKind::eUse;
        std::vector<Goap::Fact> pre{regionFact(node), {Key::kInvis, 0}};
        pre.insert(pre.end(), guards.begin(), guards.end());
        add("Get invisibility from " + name, pre, {{Key::kInvis, 1}, {Key::kInvisNow, 1}}, 150, step);
        if (shy)
        {
            add("Throw meat for Paramite#" + std::to_string(shy) + " and get invisibility from " + name, withMeat(pre), {{Key::kInvis, 1}, {Key::kInvisNow, 1}}, 300, meatStep);
            d.mActions.back().mSpend = {Key::kMeat, 1};
        }
    }
    // One that has given it already gives it again when its screen comes back (InvisAgain): off it and back.
    // FeeCo's Executive Offices (path 11): given at 932,376 for the way past the luggage, the power ran out, and the
    // drop to the Sligs' floor at 873,389 had no way: "Slap it, turn invisible and drop to the bottom level".
    // (AE, saving them all: a tomb's lock too, once slapped: it gives it again the same way, SlapLock.cpp's state 4 when
    // its screen comes back. The Mudomo vault's path 12 on the way back from path 11: the lock of 612,1160, slapped on the
    // way to path 15, on the way up to the Paramite of the ledge of 612,940; the guide's "slap the Ghost Lock to get the
    // invisibility ring. Chant, then climb past the Paramite")
    if (entity.mKind == EntityKind::eSlapLock && entity.mInputs[0] > 0 && node >= 0 && world.mInvisEver && (entity.mSwitch <= 1 || (mSaves && nav.Input().mIsAe && world.Switch(entity.mSwitch) == 1)))
    {
        DomainStep again;
        again.mKind = StepKind::eInvisAgain;
        again.mEntity = entity.mId;
        again.mEdge = node;
        std::vector<Goap::Fact> pre{regionFact(node), {Key::kInvisNow, 0}};
        pre.insert(pre.end(), guards.begin(), guards.end());
        add("Get invisibility again from " + name + ", off its screen and back", pre, {{Key::kInvisNow, 1}}, 400, again);
    }
    // A wheel on only while it is turned that calls a Glukkon in: turned till that is out (Zulag 14: "climb up
    // to the right and turn the wheel to summon a Glukkon. Possess him."). Its switch is planned as on: the
    // Glukkon out is planned with as if it were (addForGlukkon).
    if (node >= 0 && entity.mHoldOnly && entity.mKind == EntityKind::eWorkWheel && entity.mSwitch > 1)
    {
        bool calls = false;
        for (const GlukkonSpawn& spawn : world.mGlukkonSpawn)
        {
            calls = calls || spawn.mSwitch == entity.mSwitch;
        }
        bool out = false;
        for (const GlukkonAt& glukkon : world.mGlukkons)
        {
            out = out || (glukkon.mSpawnSwitch == entity.mSwitch && glukkon.mOut);
        }
        if (calls && !out)
        {
            step.mKind = StepKind::eUse;
            std::vector<Goap::Fact> pre{regionFact(node), {Key::Switch(entity.mSwitch), 0}};
            pre.insert(pre.end(), guards.begin(), guards.end());
            add("Call the Glukkon with " + name, pre, {{Key::Switch(entity.mSwitch), 1}}, 150, step);
        }
    }
    if (node < 0 || entity.mHoldOnly || entity.mSwitch <= 1)
    {
        return;
    }
    const u32 key = Key::Switch(entity.mSwitch);
    if (entity.mKind == EntityKind::eWorkWheel)
    {
        // A blind Mudokon on the wheel's floor can be called to it from anywhere on its screen that
        // is on the wheel's side of it: it walks until the wheel stops it
        for (const Entity& mud : world.mEntities)
        {
            if (mud.mKind != EntityKind::eMudokon || !mud.mBlind || mud.mGone || mud.mHalf != entity.mHalf)
            {
                continue;
            }
            const s32 mudNode = UseNode(nav, mud, nullptr);
            bool gets = mudNode >= 0 && nav.Nodes()[mudNode].mLine == nav.Nodes()[node].mLine;
            for (s32 cur = mudNode; gets && cur != node;)
            {
                const NavNode& n = nav.Nodes()[cur];
                s32 next = -1;
                for (s32 i = n.mFirstEdge; i < n.mFirstEdge + n.mEdgeCount && next < 0; i++)
                {
                    const NavEdge& e = nav.Edges()[i];
                    const NavNode& to = nav.Nodes()[e.mTo];
                    if (e.mKind == EdgeKind::eWalk && to.mLine == n.mLine && (to.mX - n.mX) * (nav.Nodes()[node].mX - n.mX) > 0 && !to.mHazard && to.mSweep < 0 && to.mSweepHigh < 0 && !nav.Condition(e, nullptr, nullptr))
                    {
                        next = e.mTo;
                    }
                }
                gets = next >= 0;
                cur = next;
            }
            if (!gets || mudNode == node)
            {
                continue;
            }
            std::set<s32> from;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                if (CallSpot(nav, mud, entity, static_cast<s32>(n)) && from.insert(d.mRegions[n]).second)
                {
                    DomainStep send;
                    send.mKind = StepKind::eSend;
                    send.mEntity = mud.mId;
                    send.mOther = entity.mId;
                    add("Send Mudokon#" + std::to_string(mud.mId) + " to " + name + " from " + std::to_string(nav.Nodes()[n].mX) + "," + std::to_string(nav.Nodes()[n].mY), {regionFact(static_cast<s32>(n)), {Key::Mud(mud.mId), 0}, {key, 0}}, {{key, 1}}, 250, send);
                }
            }
        }
    }
    step.mKind = StepKind::eUse;
    // A gate with a Scrab behind it is only opened with the power to go invisible in hand (the
    // walkthrough's way past the vault's second screen): it is there to keep the Scrab in. Shutting
    // one is fine.
    bool freesOn = false;
    bool freesOff = false;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        // (not a gate a Scrab is to be walked through to Fleeches: that one is opened for it)
        if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mSwitch != entity.mSwitch || huntGates.count(f.mSwitch) != 0)
        {
            continue;
        }
        for (const Entity& scrab : world.mEntities)
        {
            if (scrab.mKind == EntityKind::eScrab && !scrab.mGone && scrab.mHalf == f.mHalf && std::abs(scrab.mY2 - f.mY2) <= 30 && std::abs(scrab.CentreX() - (f.mX1 + f.mX2) / 2) <= 300)
            {
                freesOn = freesOn || f.mStartClosed;
                freesOff = freesOff || !f.mStartClosed;
            }
        }
    }
    // A Slig awake on its floor and screen whose beat never leaves that screen, with a security orb there so that it is
    // no Slig to take over (no chanting under an orb): sooner dead first, which only another can do. ClearSligTask finds it
    // so as it goes there and may give up, unless it raids from elsewhere: the plain use stays, dearer. (The Scrabanian
    // Temple's path 3, the hand stone of 3019 under the orb at 1603 with the Slig that walks 1308..1490: "Now go right and
    // kill the lone Slig then end your own miserable life".)
    std::vector<Goap::Fact> sligGuards;
    bool wakes = false;
    {
        const NavNode& at = nav.Nodes()[node];
        const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
        bool orb = false;
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
        }
        for (const Entity& slig : orb && !world.mInvisCharge ? world.mEntities : NoneOf<Entity>())
        {
            const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
            if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && slig.mState != 1 && slig.mHalf == at.mHalf && std::abs(sy - at.mY) <= 30 && slig.mBeatMax > slig.mBeatMin &&
                nav.CameraOf(slig.mBeatMin, sy - 5) == cam && nav.CameraOf(slig.mBeatMax, sy - 5) == cam && !d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                sligGuards.push_back({Key::Mud(slig.mId), 2});
            }
            // (AO: one asleep right by it, which the pull wakes, and it shoots him where he stands: dead first, and no plain
            // use at all. Zulag 2's path 3, the lever of 2500 with the Slig asleep at 2531 on it, under the claw of 2327.)
            const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
            if (!nav.Input().mIsAe && slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && slig.mState == 1 && slig.mHalf == at.mHalf && std::abs(sy - at.mY) <= 30 &&
                std::abs(sx - at.mX) <= 3 * NavGraph::GridStep(at.mHalf) && !d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                sligGuards.push_back({Key::Mud(slig.mId), 2});
                wakes = true;
            }
        }
        // (AO: switch 120 on wakes every Slig asleep, each as its screen comes up: Slig::Brain_Sleeping. Dead first, and
        // no plain use. Paramonia's path 1: the lever of 3376 pulled first, the Slig asleep at 2513 was awake as he came
        // onto its screen, by the rock sack and the bomb the walkthrough has kill it, and shot him; with the plain use
        // only dearer, it was still the one taken.)
        for (const Entity& slig : !nav.Input().mIsAe && entity.mSwitch == 120 ? world.mEntities : NoneOf<Entity>())
        {
            if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && slig.mState == 1 && !d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                if (std::find(sligGuards.begin(), sligGuards.end(), Goap::Fact{Key::Mud(slig.mId), 2}) == sligGuards.end())
                {
                    sligGuards.push_back({Key::Mud(slig.mId), 2});
                }
                wakes = true;
            }
        }
        // (AE, saving them, in FeeCo: an awake Slig whose beat is on its floor and screen, with another Slig on that screen:
        // gone first, and no plain use. The lobby's Secret 26, Lever#22014 at 1637,460 under the Slig of 1562..1712,460 and
        // the one of 1587..1712,360: pulled first from the shadows, shot at 1653..1800,460 eighteen times. "With both Sligs
        // on the ground, you can safely possess them each in turn and kill them. Go down to the ground and pull the lever.")
        for (const Entity& slig : mSaves && nav.Input().mIsAe && world.mFeeco ? world.mEntities : NoneOf<Entity>())
        {
            const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
            if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch <= 1 && slig.mState != 1 && slig.mHalf == at.mHalf && std::abs(sy - at.mY) <= 30 && slig.mBeatMax > slig.mBeatMin &&
                nav.CameraOf(slig.mBeatMin, sy - 5) == cam && nav.CameraOf(slig.mBeatMax, sy - 5) == cam && !d.mStart.Has({Key::Mud(slig.mId), 2}) && FeecoScreenMate(nav, world, mSaves, slig))
            {
                if (std::find(sligGuards.begin(), sligGuards.end(), Goap::Fact{Key::Mud(slig.mId), 2}) == sligGuards.end())
                {
                    sligGuards.push_back({Key::Mud(slig.mId), 2});
                }
                wakes = true;
            }
        }
    }
    if (entity.mOp == 0 || entity.mOp == 2)
    {
        std::vector<Goap::Fact> pre{regionFact(node), {key, 0}};
        pre.insert(pre.end(), guards.begin(), guards.end());
        // (AO, saving them: nor pulled by him where its self-closing trap door drops the Sligs over it alive onto his floor
        // (AoLeverDropsAlive): they land and shoot. Those are dead first, the drops of a Slig taken over that shoots them as
        // they land. The Rupture Farms return's path 12 from a save with none to take over: pulled by him, the Slig let down
        // shot him on the way to the hoist, 20 times.)
        if (entity.mKind == EntityKind::eLever && entity.mOp == 0)
        {
            for (const u32 id : AoLeverDropsAlive(nav, world, entity, node, nullptr))
            {
                const Goap::Fact dead{Key::Mud(id), 2};
                if (!d.mStart.Has(dead) && std::find(pre.begin(), pre.end(), dead) == pre.end())
                {
                    pre.push_back(dead);
                }
            }
        }
        // Nor is a gate opened onto a Fleech that sleeps just behind it: that one is killed first
        // (one that is awake there is led off, where that is what the gate is opened for: see the locks.
        // And one asleep on the floor sleeps on: a gate makes no noise, and he sneaks by it.)
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mSwitch != entity.mSwitch || !f.mStartClosed)
            {
                continue;
            }
            // (pulled from the other layer than its gate is in, what the gate lets out does not
            // get at him: the second Mudomo vault, whose levers are in the background)
            if (node >= 0 && nav.Nodes()[node].mHalf != f.mHalf)
            {
                continue;
            }
            for (const Entity& fl : world.mEntities)
            {
                const Goap::Fact dead{Key::Mud(fl.mId), 2};
                if (fl.mKind == EntityKind::eFleech && (fl.mInputs[1] != 0 || (fl.mInputs[0] == 0 && letOut.count(entity.mSwitch) == 0)) && fl.mHalf == f.mHalf && std::abs(fl.CentreX() - (f.mX1 + f.mX2) / 2) <= 80 && fl.mY2 <= f.mY2 + 10 && fl.mY2 >= f.mY2 - 120 && std::find(pre.begin(), pre.end(), dead) == pre.end())
                {
                    // (unless this lever is the one the Scrab is let through by)
                    bool scrabGate = false;
                    for (const Entity& scrab : world.mEntities)
                    {
                        scrabGate = scrabGate || (scrab.mKind == EntityKind::eScrab && std::abs(scrab.mY2 - f.mY2) <= 30 && std::abs(scrab.CentreX() - (f.mX1 + f.mX2) / 2) <= 300);
                    }
                    if (!scrabGate)
                    {
                        pre.push_back(dead);
                    }
                }
            }
        }
        if (freesOn)
        {
            pre.push_back({Key::kInvisNow, 1});
        }
        // On the floor of a Scrab that no gate can be shut on (there is none along that floor), in reach
        // of it, and got to from cells it does not get to with no crossing between that would ask for
        // it (a ledge over its floor):
        // unseen (the walkthrough's sixth Mudanchee vault: "use your invisibility power to slap that
        // other Ghost Lock, then jump back into the well")
        std::vector<Goap::Fact> scrabGates;
        // On a floor with a gate, a Scrab that can get to him where he works the thing, even one that waits before
        // it strikes: run from on the way, it gets him as he stands there. Its gate shut first, or unseen.
        // (Mudanchee vault path 4: the ghost lock at 1792,319, slapped with Scrab#3002 out on its floor past the
        // open slam door of lever 4003; he was killed there twelve times.)
        if (node >= 0)
        {
            const NavNode& at = nav.Nodes()[node];
            bool gated = false;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                const s32 by = f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == at.mHalf ? nav.NodeAt((f.mX1 + f.mX2) / 2, f.mY2, f.mHalf, 30) : -1;
                gated = gated || (by >= 0 && nav.Nodes()[by].mLine == at.mLine);
            }
            std::vector<Goap::Fact> shut;
            bool canShut = true;
            if (gated && ScrabReaches(nav, world, at.mX, at.mY, at.mHalf, false, nullptr, &shut, &canShut, true) && canShut && !shut.empty())
            {
                scrabGates = shut;
            }
        }
        if (!freesOn && node >= 0)
        {
            const NavNode& at = nav.Nodes()[node];
            bool canShut = true;
            std::vector<Goap::Fact> shut;
            // (not on a floor with a gate anywhere along it: there the Scrabs are shut in behind it
            // first, or lured off, and the steps for that say so)
            bool gated = false;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                const s32 by = f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == at.mHalf ? nav.NodeAt((f.mX1 + f.mX2) / 2, f.mY2, f.mHalf, 30) : -1;
                gated = gated || (by >= 0 && nav.Nodes()[by].mLine == at.mLine);
            }
            if (!gated && ScrabReaches(nav, world, at.mX, at.mY, at.mHalf, false, nullptr, &shut, &canShut) && !canShut)
            {
                bool mixed = false;
                for (std::size_t n = 0; n < nav.Nodes().size() && !mixed; n++)
                {
                    const NavNode& other = nav.Nodes()[n];
                    mixed = d.mRegions[n] == d.mRegions[node] && !ScrabReaches(nav, world, other.mX, other.mY, other.mHalf, false);
                }
                // (AE: AO has no power to go unseen, and its Scrab floors are crossed timed, ScrabWaryTask. The
                // Scrabanian Temple's path 9, the lever of 33 on the floor of the Scrab in the background.)
                if (mixed && nav.Input().mIsAe)
                {
                    pre.push_back({Key::kInvisNow, 1});
                }
            }
        }
        bool watchedOrb = false;
        // At a place a Slig watches, a security orb on its screen (no chant there, so it is not taken
        // over): unseen (the Mudanchee trial: "turn invisible and climb up. Go right and slap the 2
        // Ghost Locks")
        if (node >= 0 && std::find(pre.begin(), pre.end(), Goap::Fact{Key::kInvisNow, 1}) == pre.end() && !(entity.mKind == EntityKind::eSlapLock && entity.mInputs[0] > 0))
        {
            const NavNode& at = nav.Nodes()[node];
            bool watched = false;
            std::set<u32> orbs;
            std::vector<std::pair<s32, s32>> watchers;
            for (const SligAt& slig : world.Threats())
            {
                if (slig.mAsleep || slig.mPossessed || slig.mHalf != at.mHalf || std::abs(slig.mY - at.mY) > 45 || std::abs(slig.mX - at.mX) >= 450)
                {
                    continue;
                }
                watchers.push_back({slig.mX, slig.mY});
                for (const Entity& orb : world.mEntities)
                {
                    if (orb.mKind == EntityKind::eSecurityOrb && !orb.mGone &&
                        (nav.CameraOf(orb.mX1, orb.mY1) == nav.CameraOf(slig.mX, slig.mY - 5) || nav.CameraOf(orb.mX1, orb.mY1) == nav.CameraOf(at.mX, at.mY - 5)))
                    {
                        orbs.insert(orb.mId);
                    }
                    // (its screen or the thing's: its beat may cross both)
                    watched = watched || (orb.mKind == EntityKind::eSecurityOrb && !orb.mGone &&
                                          (nav.CameraOf(orb.mX1, orb.mY1) == nav.CameraOf(slig.mX, slig.mY - 5) || nav.CameraOf(orb.mX1, orb.mY1) == nav.CameraOf(at.mX, at.mY - 5)));
                }
            }
            // (taking it over from the next screen, which has no orb, was tried: its beat has it
            // there some 50 frames at a time, and a chant needs more)
            // (only where the power to go unseen is to be had: in a path with no lock that gives it
            // there is nothing to wait for, and the thing is used as it always was. The Mines' path
            // 10: the Slig by the well at 1404,339 wakes as he lands, and with this asked for the
            // levers there were never pulled.)
            bool power = world.mInvisCharge || world.mInvisible || world.mInvisComing;
            for (const Entity& lock : world.mEntities)
            {
                // (one there is a way to from where he is, shut or not: FeeCo's Executive Offices, whose one
                // lock is a well back from the lever a Slig watches under an orb, and wells go one way)
                if (lock.mKind != EntityKind::eSlapLock || lock.mInputs[0] <= 0 || power)
                {
                    continue;
                }
                const s32 lockNode = UseNode(nav, lock, nullptr);
                if (abeNode < 0 || lockNode < 0)
                {
                    power = true;
                    continue;
                }
                std::vector<char> seen(nav.Nodes().size(), 0);
                std::vector<s32> open{abeNode};
                seen[abeNode] = 1;
                while (!open.empty() && !power)
                {
                    const s32 cur = open.back();
                    open.pop_back();
                    power = cur == lockNode;
                    for (s32 k = 0; k < nav.Nodes()[cur].mEdgeCount; k++)
                    {
                        const s32 to = nav.Edges()[nav.Nodes()[cur].mFirstEdge + k].mTo;
                        if (!seen[to])
                        {
                            seen[to] = 1;
                            open.push_back(to);
                        }
                    }
                }
            }
            // (or, in a path with a boom machine, with that orb blown up first: then the Sligs are taken
            // over as anywhere. The walkthrough of the Barracks' Slig bunks: "throw the grenade forward on
            // the fifth beep to blow up the Chant Protector along with the Slig. Possess and kill the
            // bottom Sligs, then go down to pull the lever".)
            bool boom = false;
            for (const Entity& machine : world.mEntities)
            {
                // (one he can get to as things are, or from the thing: the Barracks' path 1 has its
                // machine behind the gate this very lever opens, and the lever was never pulled)
                const s32 machineNode = machine.mKind == EntityKind::eRockSack && machine.mInputs[1] == 2 && !machine.mGone ? UseNode(nav, machine, nullptr) : -1;
                boom = boom || (machineNode >= 0 && (d.mRegions[machineNode] == d.mRegions[node] || (abeNode >= 0 && d.mRegions[machineNode] == d.mRegions[abeNode]) || world.mRocks > 0));
            }
            if (watched && power)
            {
                pre.push_back({Key::kInvisNow, 1});
                watchedOrb = true;
            }
            else if (watched && boom)
            {
                // (or, where each of those Sligs is one a grenade is thrown at, with them dead: that is
                // what the grenades are for, and the orb is nothing to him then. The Barracks' path 1:
                // the wheel at the top, watched by the Slig the second grenade is for, had the plan
                // throw a third at the orb, which missed every time.)
                std::vector<Goap::Fact> dead;
                const std::vector<GrenadeTarget> targets = GrenadeTargets(nav.Input(), world, &nav);
                for (const auto& w : watchers)
                {
                    const GrenadeTarget* is = nullptr;
                    for (const GrenadeTarget& t : targets)
                    {
                        if (!is && std::abs(t.mFloorY - w.second) <= 10 && w.first >= t.mLineX1 - 30 && w.first <= t.mLineX2 + 30)
                        {
                            is = &t;
                        }
                    }
                    if (!is)
                    {
                        dead.clear();
                        break;
                    }
                    dead.push_back({Key::Switch(World::HazardSwitch(is->mSlig)), 1});
                }
                if (!dead.empty())
                {
                    pre.insert(pre.end(), dead.begin(), dead.end());
                }
                for (u32 orb : orbs)
                {
                    if (dead.empty())
                    {
                        pre.push_back({Key::Switch(World::HazardSwitch(orb)), 1});
                    }
                }
            }
        }
        // (one that opens such a gate by way of something else, a timer in the Mudanchee vault's path 4,
        // is not held back: the crossings onto that Scrab's floor want its gate shut or him unseen)
        for (s32 first : PulledFirst(nav, world, entity))
        {
            pre.push_back({Key::Switch(first), 1});
        }
        std::vector<Goap::Fact> gives{{key, 1}};
        if (entity.mKind == EntityKind::eSlapLock && entity.mInputs[0] > 0)
        {
            gives.push_back({Key::kInvis, 1});
            gives.push_back({Key::kInvisNow, 1});
        }
        // (dear on a floor a Glukkon stands on with Sligs awake on its screen: that lever is the Glukkon's to
        // have pulled, by one of them. The Executive Office of Bonewerkz: gone for by Abe, he was shot.)
        s32 useCost = 150;
        if (node >= 0)
        {
            const NavNode& at = nav.Nodes()[node];
            bool glukkon = false;
            bool sligs = false;
            for (const GlukkonAt& g : world.mGlukkons)
            {
                glukkon = glukkon || (g.mHalf == at.mHalf && std::abs(g.mY - at.mY) <= 30 && nav.CameraOf(g.mX, g.mY - 5) == nav.CameraOf(at.mX, at.mY - 5));
            }
            for (const SligAt& slig : world.mSligs)
            {
                sligs = sligs || (!slig.mAsleep && !slig.mPossessed && slig.mHalf == at.mHalf && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(at.mX, at.mY - 5));
            }
            // (or with Sligs the map puts on that screen: they drop in as he comes)
            for (const Entity& e : world.mEntities)
            {
                sligs = sligs || (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf == at.mHalf && nav.CameraOf(e.CentreX(), e.mY2 - 5) == nav.CameraOf(at.mX, at.mY - 5));
            }
            useCost += glukkon && sligs ? 2000 : 0;
        }
        // (AO: dear, a lever that sets a Slog kennel going by it: that is for a Slig taken over to pull, and shoot what
        // comes out, Builder::SligBursts' pull. Not never: there may be no Slig for it.)
        if (!nav.Input().mIsAe && SetsKennel(world, entity))
        {
            useCost += 3000;
        }
        // A lever that makes a Slig level with him on a floor of its own: pulled, then at a run off his
        // floor to the hoist up to the Slig's and up to hang from it, unseen, until the Slig has walked
        // off that floor; then it is taken over from above, has a lever of the floor it went down to
        // pulled if one is wanted, and is burst. Pulled and stood by, it shoots 22 frames after it is made. (The brewery's fourth Zulag: "pull the next lever up top on
        // the right, immediately running forward as the Slig appears. Pull up to the ledge as he walks
        // off of it ... Possess the Slig. Position yourself to the right of the lever ... pull the lever".)
        u32 called = 0;
        const s32 ledge = entity.mKind == EntityKind::eLever && world.Switch(entity.mSwitch) == 0 ? SligCallLedge(nav, world, entity, &called) : -1;
        if (ledge >= 0)
        {
            const Entity* made = world.Find(called);
            const s32 lands = SligNode(nav, *made);
            DomainStep call;
            call.mKind = StepKind::eSligCall;
            call.mEntity = entity.mId;
            call.mOther = called;
            call.mEdge = 0;
            std::vector<Goap::Fact> callGives = gives;
            callGives.push_back({Key::Mud(called), 2});
            add("Call Slig#" + std::to_string(called) + " with " + name + " sw" + std::to_string(entity.mSwitch) + " hung under its floor until it walks off, take it over and burst it", pre, callGives, 700, call);
            for (const Entity& other : world.mEntities)
            {
                if (other.mKind != EntityKind::eLever || other.mId == entity.mId || other.mSwitch <= 1 || other.mHalf != entity.mHalf || world.Switch(other.mSwitch) != 0 || std::abs(other.mY2 - entity.mY2) <= 45)
                {
                    continue;
                }
                const s32 by = UseNode(nav, other, nullptr);
                if (by < 0)
                {
                    continue;
                }
                const s32 line = nav.Nodes()[by].mLine;
                std::vector<Goap::Fact> gates;
                const std::vector<s32> way = SligWay(nav, lands, [&](s32 n)
                                                     { return nav.Nodes()[n].mLine == line && std::abs(nav.Nodes()[n].mX - other.CentreX()) <= 3 * NavGraph::GridStep(other.mHalf); }, &gates, nullptr);
                if (way.empty() || !gates.empty())
                {
                    continue;
                }
                DomainStep both = call;
                both.mEdge = static_cast<s32>(other.mId);
                std::vector<Goap::Fact> bothGives = callGives;
                bothGives.push_back({Key::Switch(other.mSwitch), 1});
                add("Call Slig#" + std::to_string(called) + " with " + name + " sw" + std::to_string(entity.mSwitch) + " hung under its floor until it walks off, take it over, have it pull Lever#" + std::to_string(other.mId) + " sw" + std::to_string(other.mSwitch) + " and burst it", pre, bothGives, 750, both);
            }
        }
        else
        {
            // (Paramites kept out by gates shut now: kept out while he is at it. Even one: shut in with him there it
            // is cornered, and turns on him)
            if (paramitesNear >= 1 && !packKept.empty())
            {
                for (const Goap::Fact& f : packKept)
                {
                    if (std::find(pre.begin(), pre.end(), f) == pre.end())
                    {
                        pre.push_back(f);
                    }
                }
            }
            if (!scrabGates.empty() && std::find(pre.begin(), pre.end(), Goap::Fact{Key::kInvisNow, 1}) == pre.end())
            {
                std::vector<Goap::Fact> unseenAt = pre;
                unseenAt.push_back({Key::kInvisNow, 1});
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on unseen by the Scrab", unseenAt, gives, useCost + 300, step);
                pre.insert(pre.end(), scrabGates.begin(), scrabGates.end());
            }
            if (!sligGuards.empty())
            {
                std::vector<Goap::Fact> guarded = pre;
                guarded.insert(guarded.end(), sligGuards.begin(), sligGuards.end());
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on, the Slig that watches it gone", guarded, gives, useCost, step);
            }
            if (!wakes)
            {
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on", pre, gives, useCost + (sligGuards.empty() ? 0 : 1500), step);
                // (AE, saving them: a gate let open on a Scrab, or with it shut in behind another gate first, PenZone)
                const s32 pen = freesOn ? PenZone(node) : -1;
                if (pen >= 0)
                {
                    std::vector<Goap::Fact> penned;
                    for (const Goap::Fact& f : pre)
                    {
                        if (!(f == Goap::Fact{Key::kInvisNow, 1}))
                        {
                            penned.push_back(f);
                        }
                    }
                    penned.push_back({Key::ScrabClear(pen), 1});
                    add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on, the Scrabs shut in", penned, gives, useCost + 100, step);
                }
            }
        }
        // With Paramites loose on its floor and nothing that rids it of them: all the same, dear, so that
        // any other way is taken first. One alone keeps off him until it is cornered, and the tries
        // differ. (The second Mudomo vault in the run from the Mines: the second Paramite stayed loose
        // on the locks' floor, nothing was offered for it, and there the run ended. For now: the run
        // is to get on, its deaths are counted later.)
        if (!packGuards.empty() && nav.Input().mIsAe)
        {
            std::vector<Goap::Fact> bare;
            for (const Goap::Fact& f : pre)
            {
                if (std::find(packGuards.begin(), packGuards.end(), f) == packGuards.end())
                {
                    bare.push_back(f);
                }
            }
            add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on with the Paramites of its floor about", bare, gives, 6000, step);
            // (or with them shut out behind gates: the second Mudomo vault's locks, each between two foot switches
            // and two gates, "stop on the first pressure plate beside the Ghost Lock to trap them outside")
            if (packGated && !packShut.empty())
            {
                std::vector<Goap::Fact> shutOut = bare;
                shutOut.insert(shutOut.end(), packShut.begin(), packShut.end());
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on with the Paramites shut out", shutOut, gives, useCost + 100, step);
            }
        }
        if (shy)
        {
            add("Throw meat for Paramite#" + std::to_string(shy) + " and use " + name + " sw" + std::to_string(entity.mSwitch) + " on", withMeat(pre), gives, 300, meatStep);
            d.mActions.back().mSpend = {Key::kMeat, 1};
        }
        // A lever with a trap door for the cell on its other side: from there too, where that is another
        // part of the path (he comes down on it, and what the lever does is open it under him. The
        // Mudomo hub at 3187,1140: "immediately pull the lever beside you or you're lunch".)
        if (entity.mKind == EntityKind::eLever && node >= 0)
        {
            s32 penGate = -1;
            s32 penOpen = -1;
            s32 penShut = -1;
            std::vector<u32> penGroup;
            if (FleechPen(nav, world, entity, &penGate, &penOpen, &penShut, &penGroup))
            {
                std::vector<Goap::Fact> penPre;
                std::vector<Goap::Fact> penGives = gives;
                for (const Goap::Fact& f : pre)
                {
                    bool ofGroup = false;
                    for (u32 id : penGroup)
                    {
                        ofGroup = ofGroup || (f.mKey == Key::Mud(id) && f.mValue == 2);
                    }
                    if (!ofGroup)
                    {
                        penPre.push_back(f);
                    }
                }
                for (u32 id : penGroup)
                {
                    penGives.push_back({Key::Mud(id), 2});
                }
                penGives.push_back(regionFact(penShut));
                DomainStep pen;
                pen.mKind = StepKind::eFleechPen;
                pen.mEntity = entity.mId;
                pen.mOther = static_cast<u32>(penGate);
                const NavFeature& pg = nav.Input().mFeatures[penGate];
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on and shut its Fleeches in behind the gate at " + std::to_string((pg.mX1 + pg.mX2) / 2) + "," + std::to_string(pg.mY2), penPre, penGives, 700, pen);
            }
        }
        if (entity.mKind == EntityKind::eLever && node >= 0)
        {
            const s32 alt = UseNode(nav, entity, nullptr, 1);
            if (alt >= 0 && alt != node && nav.Nodes()[alt].mTrapDoor >= 0 && d.mRegions[alt] != d.mRegions[node])
            {
                std::vector<Goap::Fact> altPre = pre;
                altPre[0] = regionFact(alt);
                DomainStep other = step;
                other.mOther = 1;
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on from the trap door", altPre, gives, 100, other);
            }
            // (or from its other side, where that is another region: dearer than the side it is pulled from as a
            // rule. Zulag 9's first executive office: the lever of 198 that turned the electric wall on, from the
            // gate's side of the wall, to turn it off again.)
            else if (alt >= 0 && alt != node && d.mRegions[alt] != d.mRegions[node])
            {
                std::vector<Goap::Fact> altPre = pre;
                altPre[0] = regionFact(alt);
                DomainStep other = step;
                other.mOther = 1;
                add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on from its other side", altPre, gives, useCost + 100, other);
            }
        }
        // A lock Fleeches guard: unseen they do not find him at it. The Mudanchee trial's last: its
        // door takes a while to open after the slap, the Fleeches of its room wake as he comes and
        // walk their ledges, and take no notice of him unseen, or seen but quiet on the floor below.
        // (with enough of the power's time left for the way there, the slap and the way down: some
        // 170 frames, measured there)
        if (!guards.empty() && !watchedOrb && !(entity.mKind == EntityKind::eSlapLock && entity.mInputs[0] > 0) &&
            (world.mInvisCharge || world.mInvisComing || !world.mInvisible || world.mInvisLeft >= kUnseenUse))
        {
            std::vector<Goap::Fact> unseenPre;
            for (const Goap::Fact& f : pre)
            {
                if (std::find(guards.begin(), guards.end(), f) == guards.end())
                {
                    unseenPre.push_back(f);
                }
            }
            unseenPre.push_back({Key::kInvisNow, 1});
            add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " on unseen", unseenPre, gives, 450, step);
        }
        if (lure.mFound)
        {
            DomainStep lead;
            lead.mKind = StepKind::eFleechLure;
            lead.mEntity = entity.mId;
            std::vector<Goap::Fact> leadPre{regionFact(lure.mBait), {key, 0}};
            if (lure.mSwitch > 1)
            {
                leadPre.push_back({Key::Switch(lure.mSwitch), lure.mValue});
            }
            for (s32 first : PulledFirst(nav, world, entity))
            {
                leadPre.push_back({Key::Switch(first), 1});
            }
            add("Lead the Fleeches off and use " + name, leadPre, gives, 600, lead);
        }
        // Or what its gate keeps in is led to a Scrab and killed with it
        if (entity.mKind == EntityKind::eLever)
        {
            const FleechLead led = LeadFleeches(nav, world, node, entity.mSwitch);
            if (led.mFound)
            {
                DomainStep lead;
                lead.mKind = StepKind::eFleechLead;
                lead.mEntity = entity.mId;
                // (not with the power to go unseen in hand: the chant for the Scrab would spend it)
                std::vector<Goap::Fact> leadPre{regionFact(node), {key, 0}, {Key::kInvisNow, 0}};
                for (s32 first : PulledFirst(nav, world, entity))
                {
                    leadPre.push_back({Key::Switch(first), 1});
                }
                std::vector<Goap::Fact> leadGives{{key, 1}};
                for (u32 f : led.mGroup)
                {
                    leadGives.push_back({Key::Mud(f), 2});
                }
                add("Let the Fleeches out with " + name + " and lead them to Scrab#" + std::to_string(led.mScrab), leadPre, leadGives, 1500, lead);
            }
        }
        // Or a Paramite of the floor under a ring pulls it: taken over from a place on its screen that is
        // not on its level (alone it keeps off him, but cornered it strikes), where no orb stops the
        // chant. The Mudomo vaults' way with every ring that hangs over a pit.
        if (entity.mKind == EntityKind::ePullRing)
        {
            const NavNode& under = nav.Nodes()[node];
            const s32 scale = under.mHalf ? 2 : 1;
            for (const Entity& para : world.mEntities)
            {
                // (one that walks its floor, or one that comes down a web when a switch is set, which
                // his coming on its screen does: one that is spawned is not there to be taken over)
                if (para.mKind != EntityKind::eParamite || para.mGone || para.mHalf != entity.mHalf || (para.mInputs[0] != 0 && para.mInputs[1] == 0))
                {
                    continue;
                }
                s32 px = para.CentreX();
                s32 py = para.mY2;
                bool down = para.mInputs[0] == 0;
                for (const ParamiteAt& live : world.mParamites)
                {
                    if (live.mId == para.mId)
                    {
                        px = live.mX;
                        py = live.mY;
                        down = !live.Hidden();
                    }
                }
                s32 at = nav.NodeAt(px, py, para.mHalf, 30);
                if (!down)
                {
                    // (up its web still: the floor it comes down on)
                    at = -1;
                    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                    {
                        const NavNode& below = nav.Nodes()[n];
                        if (below.mHalf == para.mHalf && below.mY > py - 10 && std::abs(below.mX - px) <= NavGraph::GridStep(para.mHalf) && (at < 0 || below.mY < nav.Nodes()[at].mY))
                        {
                            at = static_cast<s32>(n);
                        }
                    }
                }
                if (at < 0)
                {
                    continue;
                }
                // (the screen it is on is the one he chants on: the ring may be on another, along its
                // floor. The Mudomo vaults' path 7: the ring a screen on from the two below the ledge.)
                const s32 cam = nav.CameraOf(px, nav.Nodes()[at].mY - 5);
                bool watched = false;
                for (const Entity& o : world.mEntities)
                {
                    watched = watched || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == cam);
                }
                if (watched)
                {
                    continue;
                }
                // (on the ring's floor, or on one with a web up to it)
                const bool level = nav.Nodes()[at].mLine == under.mLine && !WallBetween(nav, px, under.mX, under.mY, under.mHalf) && !GateBetween(nav, world, px, under.mX, under.mY, under.mHalf);
                // (or one it can be walked to by a longer way: webs down, hops, other screens. Those
                // are for the round of all its rings, below.)
                const bool routed = !level && !WebUp(nav, at, node, nullptr);
                if (routed && !ParamiteRoute(nav, world, at, node, nullptr))
                {
                    continue;
                }
                // (the chant takes the nearest on his screen, Abe::FindObjectToPossess: from a place
                // that this one is the nearest to. The Mudomo vault's path 9, two of them on ledges
                // either side of the door: from under the left one the right one's ring was never got)
                const auto nearest = [&](const NavNode& spot)
                {
                    const auto far = [&](s32 x, s32 y)
                    {
                        return (x - spot.mX) * (x - spot.mX) + (y - spot.mY) * (y - spot.mY);
                    };
                    const s32 own = far(px, py);
                    for (const Entity& o : world.mEntities)
                    {
                        if (o.mKind != EntityKind::eParamite || o.mGone || o.mId == para.mId || o.mHalf != para.mHalf)
                        {
                            continue;
                        }
                        s32 ox = o.CentreX();
                        s32 oy = o.mY2;
                        for (const ParamiteAt& live : world.mParamites)
                        {
                            if (live.mId == o.mId)
                            {
                                ox = live.mX;
                                oy = live.mY;
                            }
                        }
                        if (nav.CameraOf(ox, oy - 5) == cam && far(ox, oy) <= own)
                        {
                            return false;
                        }
                    }
                    return true;
                };
                std::set<s32> from;
                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                {
                    const NavNode& spot = nav.Nodes()[n];
                    // (AE, saving them: not from on a plate, the next cell of that region instead: the Mudomo vault's path 3,
                    // the plate at 2414,1259 drops rocks on the Paramite's floor 170 frames on, before the chant had it)
                    bool onPlate = false;
                    if (nav.Input().mIsAe && mSaves)
                    {
                        for (const Entity& plate : world.mEntities)
                        {
                            onPlate = onPlate || (plate.mKind == EntityKind::eFootSwitch && !plate.mGone && plate.mHalf == spot.mHalf && plate.mSwitch > 1 && std::abs(plate.mY2 - spot.mY) <= 30 &&
                                                  spot.mX >= plate.mX1 - 5 && spot.mX <= plate.mX2 + 5);
                        }
                    }
                    if (onPlate || spot.mLow || spot.mHazard || spot.mHalf || nav.CameraOf(spot.mX, spot.mY - 5) != cam || (!under.mHalf && std::abs(spot.mY - nav.Nodes()[at].mY) * scale <= 45) || !nearest(spot) || !from.insert(d.mRegions[n]).second)
                    {
                        continue;
                    }
                    DomainStep pull;
                    pull.mKind = StepKind::eParamitePull;
                    pull.mEntity = entity.mId;
                    pull.mOther = para.mId;
                    pull.mEdge = static_cast<s32>(n);
                    // (not with the power to go unseen in hand: the chant would spend it)
                    std::vector<Goap::Fact> pullPre{regionFact(static_cast<s32>(n)), {key, 0}, {Key::kInvisNow, 0}};
                    // (more than one that it can be walked to, or one that is not on its own floor's
                    // way: all of them in one go, and it is left under the last. The walkthrough of the
                    // first Mudomo vault: "continue left, climb up to the Ghost Lock and pull the ring
                    // to lower the lift ... climb down the web at the end. Pull the ring above the
                    // platform on the right")
                    const std::vector<u32> tour = ParamiteTour(nav, world, at);
                    if ((tour.size() >= 2 || routed) && !tour.empty() && tour[0] == entity.mId)
                    {
                        std::vector<Goap::Fact> tourPre{regionFact(static_cast<s32>(n)), {Key::kInvisNow, 0}};
                        std::vector<Goap::Fact> tourGives;
                        std::string names;
                        for (u32 id : tour)
                        {
                            const Entity* r = world.Find(id);
                            tourPre.push_back({Key::Switch(r->mSwitch), 0});
                            tourGives.push_back({Key::Switch(r->mSwitch), 1});
                            names += (names.empty() ? "PullRing#" : ", PullRing#") + std::to_string(id);
                        }
                        DomainStep all = pull;
                        all.mKind = StepKind::eParamiteTour;
                        add("Have Paramite#" + std::to_string(para.mId) + " pull " + names + " from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY), tourPre, tourGives, 500 + 100 * static_cast<s32>(tour.size()), all);
                        continue;
                    }
                    if (routed)
                    {
                        continue;
                    }
                    add("Have Paramite#" + std::to_string(para.mId) + " pull " + name + " from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY), pullPre, gives, 700, pull);
                }
            }
        }
    }
    if (entity.mOp == 1 || entity.mOp == 2)
    {
        std::vector<Goap::Fact> offPre{regionFact(node), {key, 1}};
        if (freesOff)
        {
            offPre.push_back({Key::kInvisNow, 1});
        }
        add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " off", offPre, {{key, 0}}, 150, step);
        const s32 alt = entity.mKind == EntityKind::eLever && node >= 0 ? UseNode(nav, entity, nullptr, 1) : -1;
        if (alt >= 0 && alt != node && d.mRegions[alt] != d.mRegions[node])
        {
            offPre[0] = regionFact(alt);
            DomainStep other = step;
            other.mOther = 1;
            add("Use " + name + " sw" + std::to_string(entity.mSwitch) + " off from its other side", offPre, {{key, 0}}, 250, other);
        }
    }
}

} // namespace BotAe
