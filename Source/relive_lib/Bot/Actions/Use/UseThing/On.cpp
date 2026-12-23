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

// AO, saving them: not pulled by him where its self-closing trap door drops Sligs alive onto his floor: those are
// dead first.
void Domain::Builder::WantTheSligsOfAnAoLeversTrapDoorDeadFirst(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& pre = offering.mPre;

    // (AO, saving them: nor pulled by him where its self-closing trap door drops the Sligs over it alive onto his floor
    // (AoLeverDropsAlive): they land and shoot. Those are dead first, the drops of a Slig taken over that shoots them as
    // they land. The Rupture Farms return's path 12 from a save with none to take over: pulled by him, the Slig let down
    // shot him on the way to the hoist, 20 times.)
    if (entity.mKind == EntityKind::eLever && entity.mOp == 0)
    {
        for (const u32 id : AoLeverDropsAlive(nav, world, entity, node, nullptr))
        {
            const Goap::Fact dead{Key::Mud(id), 2};
            if (!d.mStart.Has(dead))
            {
                Goap::AddOnce(pre, dead);
            }
        }
    }
}

// Nor is a gate opened onto a Fleech that sleeps just behind it: that one is killed first, unless this lever is the
// one the Scrab is let through by.
void Domain::Builder::WantAFleechAsleepBehindTheGateItOpensDeadFirst(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    std::set<s32>& letOut = mLetOut;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& pre = offering.mPre;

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
}

// On a floor with a gate, a Scrab that can get to him where he works the thing: its gate shut first, or unseen.
void Domain::Builder::WantTheScrabsGateShutWhereAScrabCanGetAtHim(Offering& offering)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& scrabGates = offering.mScrabGates;

    // On a floor with a gate, a Scrab that can get to him where he works the thing, even one that waits before
    // it strikes: run from on the way, it gets him as he stands there. Its gate shut first, or unseen.
    // (Mudanchee vault path 4: the ghost lock at 1792,319, slapped with Scrab#3002 out on its floor past the
    // open slam door of lever 4003; he was killed there twelve times.)
    if (node >= 0)
    {
        const NavNode& at = nav.Nodes()[node];
        const bool gated = nav.GateOnFloorOf(at);
        std::vector<Goap::Fact> shut;
        bool canShut = true;
        if (gated && ScrabReaches(nav, world, at.mX, at.mY, at.mHalf, false, nullptr, &shut, &canShut, true) && canShut && !shut.empty())
        {
            scrabGates = shut;
        }
    }
}

// On the floor of a Scrab that no gate can be shut on, in reach of it: unseen.
void Domain::Builder::GoUnseenOnAFloorOfAScrabThatNoGateCanBeShutOn(Offering& offering)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32& node = offering.mNode;
    bool& freesOn = offering.mFreesOn;
    std::vector<Goap::Fact>& pre = offering.mPre;

    if (!freesOn && node >= 0)
    {
        const NavNode& at = nav.Nodes()[node];
        bool canShut = true;
        std::vector<Goap::Fact> shut;
        // (not on a floor with a gate anywhere along it: there the Scrabs are shut in behind it
        // first, or lured off, and the steps for that say so)
        const bool gated = nav.GateOnFloorOf(at);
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
}

// A lever that opens such a gate by way of something else (a timer) is not held back: the crossings onto that Scrab's
// floor want its gate shut or him unseen.
void Domain::Builder::WantTheLeversThatOpenItByWayOfSomethingElsePulledFirst(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    std::vector<Goap::Fact>& pre = offering.mPre;

    // (one that opens such a gate by way of something else, a timer in the Mudanchee vault's path 4,
    // is not held back: the crossings onto that Scrab's floor want its gate shut or him unseen)
    for (s32 first : PulledFirst(nav, world, entity))
    {
        pre.push_back({Key::Switch(first), 1});
    }
}

// A Ghost Lock gives the power to go unseen as well as its switch.
void Domain::Builder::MakeAGhostLockGiveTheInvisibilityToo(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    std::vector<Goap::Fact>& gives = offering.mGives;

    if (entity.mKind == EntityKind::eSlapLock && entity.mInputs[0] > 0)
    {
        gives.push_back({Key::kInvis, 1});
        gives.push_back({Key::kInvisNow, 1});
    }
}

// Dear on a floor a Glukkon stands on with Sligs awake on its screen: that lever is the Glukkon's to have pulled.
void Domain::Builder::MakeItDearWhereAGlukkonAndSligsAre(Offering& offering)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = offering.mNode;

    // (dear on a floor a Glukkon stands on with Sligs awake on its screen: that lever is the Glukkon's to
    // have pulled, by one of them. The Executive Office of Bonewerkz: gone for by Abe, he was shot.)
    offering.mUseCost = 150;
    s32& useCost = offering.mUseCost;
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
}

// AO: dear, a lever that sets a Slog kennel going by it: that is for a Slig taken over to pull.
void Domain::Builder::MakeItDearWhereItSetsASlogKennelGoing(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& useCost = offering.mUseCost;

    // (AO: dear, a lever that sets a Slog kennel going by it: that is for a Slig taken over to pull, and shoot what
    // comes out, Builder::SligBursts' pull. Not never: there may be no Slig for it.)
    if (!nav.Input().mIsAe && SetsKennel(world, entity))
    {
        useCost += 3000;
    }
}

// With Paramites loose on its floor and nothing that rids it of them: all the same, dear, or with them shut out
// behind gates.
void Domain::Builder::OfferToUseItWithTheParamitesOfItsFloorAbout(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const std::string& name = offering.mName;
    DomainStep& step = offering.mStep;
    const NavGraph& nav = mNav;
    std::vector<Goap::Fact>& packGuards = offering.mPackGuards;
    std::vector<Goap::Fact>& packShut = offering.mPackShut;
    bool& packGated = offering.mPackGated;
    std::vector<Goap::Fact>& pre = offering.mPre;
    std::vector<Goap::Fact>& gives = offering.mGives;
    s32& useCost = offering.mUseCost;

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
}

// With the one Paramite that keeps off him drawn off with meat first.
void Domain::Builder::OfferToThrowMeatForTheLoneParamiteAndUseIt(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const std::string& name = offering.mName;
    Domain& d = mD;
    u32& shy = offering.mShy;
    DomainStep& meatStep = offering.mMeatStep;
    std::vector<Goap::Fact>& pre = offering.mPre;
    std::vector<Goap::Fact>& gives = offering.mGives;

    if (shy)
    {
        add("Throw meat for Paramite#" + std::to_string(shy) + " and use " + name + " sw" + std::to_string(entity.mSwitch) + " on", TakeTheMeatThrownOutOfWhatIsNeeded(offering, pre), gives, 300, meatStep);
        d.mActions.back().mSpend = {Key::kMeat, 1};
    }
}

// A lock Fleeches guard: unseen they do not find him at it.
void Domain::Builder::OfferToUseALockThatFleechesGuardUnseen(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const std::string& name = offering.mName;
    DomainStep& step = offering.mStep;
    const World& world = mWorld;
    std::vector<Goap::Fact>& guards = offering.mGuards;
    std::vector<Goap::Fact>& pre = offering.mPre;
    bool& watchedOrb = offering.mWatchedOrb;
    std::vector<Goap::Fact>& gives = offering.mGives;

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
}

// Led off: the Fleeches follow him away and he comes back by another way.
void Domain::Builder::OfferToLeadTheFleechesOffAndUseIt(Offering& offering)
{
    const std::string& name = offering.mName;
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const FleechLure& lure = offering.mLure;
    const u32& key = offering.mKey;
    std::vector<Goap::Fact>& gives = offering.mGives;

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
}

// Used on, plain or with what watches it gone or the Scrabs shut in: the gates that keep Paramites out kept shut,
// unseen where a Scrab is, and the Slig that watches it dead.
void Domain::Builder::OfferToUseItPlainAndWithTheGuardsGone(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const std::string& name = offering.mName;
    DomainStep& step = offering.mStep;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& packKept = offering.mPackKept;
    s32& paramitesNear = offering.mParamitesNear;
    bool& freesOn = offering.mFreesOn;
    std::vector<Goap::Fact>& sligGuards = offering.mSligGuards;
    bool& wakes = offering.mWakes;
    std::vector<Goap::Fact>& pre = offering.mPre;
    std::vector<Goap::Fact>& scrabGates = offering.mScrabGates;
    std::vector<Goap::Fact>& gives = offering.mGives;
    s32& useCost = offering.mUseCost;

    // (Paramites kept out by gates shut now: kept out while he is at it. Even one: shut in with him there it
    // is cornered, and turns on him)
    if (paramitesNear >= 1 && !packKept.empty())
    {
        for (const Goap::Fact& f : packKept)
        {
            Goap::AddOnce(pre, f);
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

// Offers to use the thing to turn its switch on.
void Domain::Builder::OfferToUseItOn(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& guards = offering.mGuards;
    const u32& key = offering.mKey;
    bool& freesOn = offering.mFreesOn;

    if (entity.mOp == 0 || entity.mOp == 2)
    {
        offering.mPre = std::vector<Goap::Fact>{regionFact(node), {key, 0}};
        std::vector<Goap::Fact>& pre = offering.mPre;
        pre.insert(pre.end(), guards.begin(), guards.end());
        WantTheSligsOfAnAoLeversTrapDoorDeadFirst(offering);
        WantAFleechAsleepBehindTheGateItOpensDeadFirst(offering);
        if (freesOn)
        {
            pre.push_back({Key::kInvisNow, 1});
        }
        // On the floor of a Scrab that no gate can be shut on (there is none along that floor), in reach
        // of it, and got to from cells it does not get to with no crossing between that would ask for
        // it (a ledge over its floor):
        // unseen (the walkthrough's sixth Mudanchee vault: "use your invisibility power to slap that
        // other Ghost Lock, then jump back into the well")
        offering.mScrabGates = {};
        WantTheScrabsGateShutWhereAScrabCanGetAtHim(offering);
        GoUnseenOnAFloorOfAScrabThatNoGateCanBeShutOn(offering);
        offering.mWatchedOrb = false;
        GoUnseenWhereASligWatchesUnderAnOrb(offering);
        WantTheLeversThatOpenItByWayOfSomethingElsePulledFirst(offering);
        offering.mGives = std::vector<Goap::Fact>{{key, 1}};
        MakeAGhostLockGiveTheInvisibilityToo(offering);
        MakeItDearWhereAGlukkonAndSligsAre(offering);
        MakeItDearWhereItSetsASlogKennelGoing(offering);
        // A lever that makes a Slig level with him on a floor of its own: pulled, then at a run off his
        // floor to the hoist up to the Slig's and up to hang from it, unseen, until the Slig has walked
        // off that floor; then it is taken over from above, has a lever of the floor it went down to
        // pulled if one is wanted, and is burst. Pulled and stood by, it shoots 22 frames after it is made. (The brewery's fourth Zulag: "pull the next lever up top on
        // the right, immediately running forward as the Slig appears. Pull up to the ledge as he walks
        // off of it ... Possess the Slig. Position yourself to the right of the lever ... pull the lever".)
        offering.mCalled = 0;
        u32& called = offering.mCalled;
        const s32 ledge = entity.mKind == EntityKind::eLever && world.Switch(entity.mSwitch) == 0 ? SligCallLedge(nav, world, entity, &called) : -1;
        if (ledge >= 0)
        {
            OfferToCallASligWithTheLeverFromUnderItsFloor(offering);
        }
        else
        {
            OfferToUseItPlainAndWithTheGuardsGone(offering);
        }
        OfferToUseItWithTheParamitesOfItsFloorAbout(offering);
        OfferToThrowMeatForTheLoneParamiteAndUseIt(offering);
        OfferToUseALeverAndShutItsFleechesInBehindAGate(offering);
        OfferToUseALeverFromItsOtherSide(offering);
        OfferToUseALockThatFleechesGuardUnseen(offering);
        OfferToLeadTheFleechesOffAndUseIt(offering);
        OfferToLetTheFleechesOutAndLeadThemToAScrab(offering);
        OfferToHaveAParamitePullTheRing(offering);
    }
}

} // namespace Bot
