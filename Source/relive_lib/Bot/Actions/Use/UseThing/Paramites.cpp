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

// A Paramite that came down its web counts as well, once it is down (saving runs only).
void Domain::Builder::FindWhetherTheParamiteCameDownItsWeb(Offering& offering, const Entity& para)
{
    const World& world = mWorld;

    // (one that came down its web counts as well, once it is down: the second Mudomo vault's #3000, let go
    // at the right end of the locks' floor, was left out, and the plan went on to the second lock with no
    // gate shut behind him. Saving runs only)
    offering.mWebDown = false;
    bool& webDown = offering.mWebDown;
    const ParamiteAt* now = world.ParamiteNow(para.mId);
    webDown = webDown || (now && !now->Hidden() && !now->mPossessed);
}

// Where the Paramite is now: the map's place for it, or where it has been seen.
void Domain::Builder::FindWhereTheParamiteIs(Offering& offering, const Entity& para)
{
    const World& world = mWorld;

    offering.mPx = para.CentreX();
    s32& px = offering.mPx;
    offering.mPy = para.mY2;
    s32& py = offering.mPy;
    if (const ParamiteAt* now = world.ParamiteNow(para.mId))
    {
        px = now->mX;
        py = now->mY;
    }
}

// Of the gates between, the one nearest the thing: shut now it is the one kept shut; open, with another shut further
// off, that one is no matter.
void Domain::Builder::FindTheGateBetweenThatIsNearestTheThing(Offering& offering)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = offering.mNode;
    const NavNode& at = nav.Nodes()[node];
    s32& px = offering.mPx;

    // (of the gates between, the one nearest the lock: shut now, it is the one kept shut; open, with another
    // shut further off, that further one is no matter, as this one may be shut instead. The second Mudomo
    // vault: #3000 behind the first lock's gate 106, kept by it for the second lock, which can't be got to
    // with 106 shut, where the second lock's own gate 107 would do. Saving runs only)
    offering.mNearGate = nullptr;
    const NavFeature*& nearGate = offering.mNearGate;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        const s32 gx = (f.mX1 + f.mX2) / 2;
        if (nav.Input().mSaves && f.mKind == FeatureKind::eBarrier && f.mSolid && f.mSwitch > 1 && f.mHalf == at.mHalf && std::abs(f.mY2 - at.mY) * (at.mHalf ? 2 : 1) <= 30 && gx > std::min(px, at.mX) && gx < std::max(px, at.mX) &&
            (!nearGate || std::abs(gx - at.mX) < std::abs((nearGate->mX1 + nearGate->mX2) / 2 - at.mX)))
        {
            nearGate = &f;
        }
    }
    offering.mNearOpen = nearGate && world.Switch(nearGate->mSwitch) == (nearGate->mStartClosed ? 1 : 0);
}

// A Paramite shut out now behind a gate: that gate is kept shut while the thing is worked.
void Domain::Builder::KeepTheGateThatShutsItOutShutWhileTheThingIsWorked(Offering& offering)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& packKept = offering.mPackKept;
    s32& shutOutNow = offering.mShutOutNow;
    const NavNode& at = nav.Nodes()[node];
    s32& px = offering.mPx;
    const s32& on = offering.mOn;
    const NavFeature*& nearGate = offering.mNearGate;
    const bool& nearOpen = offering.mNearOpen;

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
                Goap::AddOnce(packKept, keepIt);
                shutOutNow++;
            }
        }
    }
}

// A Paramite on its floor with no gate shut between: it is one of the pack, and the open gate between that would shut
// it out is noted.
void Domain::Builder::CountTheParamiteInThePackAndNoteTheGateThatShutsItOut(Offering& offering, const Entity& para)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = offering.mNode;
    std::vector<Goap::Fact>& packShut = offering.mPackShut;
    bool& packGated = offering.mPackGated;
    const NavNode& at = nav.Nodes()[node];
    std::vector<u32>& pack = offering.mPack;
    s32& nearest = offering.mNearest;
    s32& px = offering.mPx;
    const s32& on = offering.mOn;
    const bool& nearOpen = offering.mNearOpen;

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
        if (gate)
        {
            Goap::AddOnce(packShut, shutIt);
        }
    }
}

// Each Paramite of the path that is on the floor of the thing, or is let down a web onto it, with no gate or wall
// between: it is one of the pack, and the gates that keep it out are noted.
void Domain::Builder::LookAtEachParamiteOfThePath(Offering& offering)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = offering.mNode;
    const NavNode& at = nav.Nodes()[node];
    bool& webDown = offering.mWebDown;
    s32& px = offering.mPx;
    s32& py = offering.mPy;

    for (const Entity& para : world.mEntities)
    {
        FindWhetherTheParamiteCameDownItsWeb(offering, para);
        if (para.mKind != EntityKind::eParamite || para.mGone || para.mHalf != at.mHalf || (para.mInputs[0] != 0 && !(nav.Input().mSaves && webDown)) || !nav.Input().mIsAe)
        {
            continue;
        }
        FindWhereTheParamiteIs(offering, para);
        offering.mOn = nav.NodeAt(px, py, para.mHalf, 30);
        FindTheGateBetweenThatIsNearestTheThing(offering);
        KeepTheGateThatShutsItOutShutWhileTheThingIsWorked(offering);
        CountTheParamiteInThePackAndNoteTheGateThatShutsItOut(offering, para);
    }
}

// Two or more, or one near: they are guards, and one alone is the one to be drawn off with meat.
void Domain::Builder::GuardAgainstThePackAndDrawOffOneThatIsAlone(Offering& offering)
{
    std::vector<Goap::Fact>& guards = offering.mGuards;
    std::vector<Goap::Fact>& packGuards = offering.mPackGuards;
    u32& shy = offering.mShy;
    Goap::Fact& shyFact = offering.mShyFact;
    std::vector<u32>& pack = offering.mPack;
    s32& nearest = offering.mNearest;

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

// A lock or lever with Paramites loose on its floor: the ones that would get at him are guards, the gates that keep
// them out are noted, and one alone is drawn off with meat.
void Domain::Builder::FindTheParamitesLooseOnTheFloorOfTheThing(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const s32& node = offering.mNode;
    s32& shutOutNow = offering.mShutOutNow;
    s32& paramitesNear = offering.mParamitesNear;

    // Paramites on the floor it is used from, with no wall between. Two or more hunt him along it: only
    // unseen then (the Mudomo vaults' path 10: "turn invisible and run past the Paramites ... quickly
    // go down and slap the Ghost Lock, then get back up before the invisibility wears off"). One alone
    // keeps off him until it is cornered, and near it he corners it: that one is drawn off with meat
    // ("throw some meat behind you to get rid of the Paramite, then slap the Ghost Lock").
    offering.mShy = 0;
    offering.mShyFact = Goap::Fact{0, 0};
    if ((entity.mKind == EntityKind::eSlapLock || entity.mKind == EntityKind::eLever) && node >= 0)
    {
        const NavNode& at = nav.Nodes()[node];
        offering.mPack = {};
        std::vector<u32>& pack = offering.mPack;
        offering.mNearest = 100000;
        LookAtEachParamiteOfThePath(offering);
        paramitesNear = static_cast<s32>(pack.size()) + shutOutNow;
        GuardAgainstThePackAndDrawOffOneThatIsAlone(offering);
    }
}

} // namespace Bot
