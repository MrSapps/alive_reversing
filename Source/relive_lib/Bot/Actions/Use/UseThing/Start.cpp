#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../../Planner/DomainHelpers.hpp"

namespace Bot {

// A Fleech hanging over a lock bites whoever slaps it, so it has to be dead first: they are found, and which lock
// holds Paramites is made ready.
void Domain::Builder::FindTheFleechesThatHangOverALock(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    std::set<u32>& huntable = mHuntable;
    const s32& node = offering.mNode;

    // A Fleech hanging over a lock bites whoever slaps it: it has to be dead first (the walkthrough has
    // a Scrab do it)
    offering.mGuards = {};
    std::vector<Goap::Fact>& guards = offering.mGuards;
    // (the ones of them that are Paramites loose on its floor: see the last resort at the plain use)
    offering.mPackGuards = {};
    // (the gates that shut those Paramites out of where he works it, and whether every one of them has one)
    offering.mPackShut = {};
    offering.mPackGated = true;
    // (the shut gates that keep Paramites out of where he works it now, and how many they keep out)
    offering.mPackKept = {};
    offering.mShutOutNow = 0;
    offering.mParamitesNear = 0;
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
}

// What it takes with the meat thrown: everything but that Paramite out of the way.
std::vector<Goap::Fact> Domain::Builder::TakeTheMeatThrownOutOfWhatIsNeeded(Offering& offering, std::vector<Goap::Fact> pre)
{
// (what it takes with the meat thrown: everything but that Paramite out of the way)
    Goap::Fact& shyFact = offering.mShyFact;

    pre.erase(std::remove(pre.begin(), pre.end(), shyFact), pre.end());
    return pre;
}

// The step that throws the meat, and where a Fleech can be led off to the thing.
void Domain::Builder::GetReadyTheMeatAndTheFleechLure(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    std::map<u32, FleechLure>& lures = mLures;
    u32& shy = offering.mShy;

    offering.mMeatStep = {};
    DomainStep& meatStep = offering.mMeatStep;
    meatStep.mKind = StepKind::eMeatUse;
    meatStep.mEntity = entity.mId;
    meatStep.mOther = shy;
    // Or led off: got to follow him away from it and come back to by another way (the walkthrough's
    // way with the first of the Mudanchee vaults)
    offering.mLure = lures.count(entity.mId) ? lures[entity.mId] : FleechLure();
}

// A Ghost Lock that gives the power to go unseen: slapped for it, with the meat thrown first if a Paramite has to be
// drawn off.
void Domain::Builder::OfferToGetInvisibilityFromALock(Offering& offering)
{
    const std::string& name = offering.mName;
    DomainStep& step = offering.mStep;
    const Entity& entity = offering.mEntity;
    const World& world = mWorld;
    Domain& d = mD;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& guards = offering.mGuards;
    u32& shy = offering.mShy;
    DomainStep& meatStep = offering.mMeatStep;

    if (entity.mKind == EntityKind::eSlapLock && entity.mInputs[0] > 0 && node >= 0 && !world.mInvisEver && entity.mSwitch <= 1)
    {
        step.mKind = StepKind::eUse;
        std::vector<Goap::Fact> pre{regionFact(node), {Key::kInvis, 0}};
        pre.insert(pre.end(), guards.begin(), guards.end());
        add("Get invisibility from " + name, pre, {{Key::kInvis, 1}, {Key::kInvisNow, 1}}, 150, step);
        if (shy)
        {
            add("Throw meat for Paramite#" + std::to_string(shy) + " and get invisibility from " + name, TakeTheMeatThrownOutOfWhatIsNeeded(offering, pre), {{Key::kInvis, 1}, {Key::kInvisNow, 1}}, 300, meatStep);
            d.mActions.back().mSpend = {Key::kMeat, 1};
        }
    }
}

// A lock that has given it already gives it again when its screen comes back: off its screen and back.
void Domain::Builder::OfferToGetInvisibilityAgainFromALockAlreadySlapped(Offering& offering)
{
    const std::string& name = offering.mName;
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& guards = offering.mGuards;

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
}

// A wheel turned on only while it calls a Glukkon in: turned till the Glukkon is out.
void Domain::Builder::OfferToCallAGlukkonWithAWheel(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const std::string& name = offering.mName;
    DomainStep& step = offering.mStep;
    const World& world = mWorld;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& guards = offering.mGuards;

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
}

// A blind Mudokon on the wheel's floor can be called to it from anywhere on its screen on the wheel's side: it walks
// until the wheel stops it.
void Domain::Builder::OfferToSendABlindMudokonToAWheel(Offering& offering)
{
    const std::string& name = offering.mName;
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32& node = offering.mNode;
    const u32& key = offering.mKey;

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
}

// A gate with a Scrab behind it is only opened with the power to go unseen in hand; shutting one is fine.
void Domain::Builder::FindWhetherAGateItWorksFreesAScrab(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    std::set<s32>& huntGates = mHuntGates;

    // A gate with a Scrab behind it is only opened with the power to go invisible in hand (the
    // walkthrough's way past the vault's second screen): it is there to keep the Scrab in. Shutting
    // one is fine.
    offering.mFreesOn = false;
    bool& freesOn = offering.mFreesOn;
    offering.mFreesOff = false;
    bool& freesOff = offering.mFreesOff;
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
}

} // namespace Bot
