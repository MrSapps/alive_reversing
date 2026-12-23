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

// Where the Paramite is now, and whether it is down: the cell it is on, or the floor it comes down on from its web.
void Domain::Builder::FindWhereTheParamiteOfTheRingIs(Offering& offering, const Entity& para)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;

    offering.mRingParamiteX = para.CentreX();
    s32& px = offering.mRingParamiteX;
    offering.mRingParamiteY = para.mY2;
    s32& py = offering.mRingParamiteY;
    bool down = para.mInputs[0] == 0;
    if (const ParamiteAt* now = world.ParamiteNow(para.mId))
    {
        px = now->mX;
        py = now->mY;
        down = !now->Hidden();
    }
    offering.mAt = nav.NodeAt(px, py, para.mHalf, 30);
    s32& at = offering.mAt;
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
}

// A security orb on the screen the Paramite is on: no chant there.
void Domain::Builder::FindWhetherAnOrbWatchesThatScreen(Offering& offering)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& cam = offering.mCam;

    offering.mAnOrbWatchesThatScreen = false;
    bool& watched = offering.mAnOrbWatchesThatScreen;
    watched = watched || world.OrbOnScreen(nav, cam);
}

// The chant takes the nearest Paramite on his screen: from a place that this one is the nearest to.
bool Domain::Builder::IsTheNearestParamiteToTheSpot(Offering& offering, const Entity& para, const NavNode& spot)
{
// (the chant takes the nearest on his screen, Abe::FindObjectToPossess: from a place
// that this one is the nearest to. The Mudomo vault's path 9, two of them on ledges
// either side of the door: from under the left one the right one's ring was never got)
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& px = offering.mRingParamiteX;
    s32& py = offering.mRingParamiteY;
    const s32& cam = offering.mCam;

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
        if (const ParamiteAt* now = world.ParamiteNow(o.mId))
        {
            ox = now->mX;
            oy = now->mY;
        }
        if (nav.CameraOf(ox, oy - 5) == cam && far(ox, oy) <= own)
        {
            return false;
        }
    }
    return true;
}

// AE, saving them: not from on a plate, the next cell of that region instead.
void Domain::Builder::FindWhetherTheSpotIsOnAFootPlate(Offering& offering, const NavNode& spot)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;

    // (AE, saving them: not from on a plate, the next cell of that region instead: the Mudomo vault's path 3,
    // the plate at 2414,1259 drops rocks on the Paramite's floor 170 frames on, before the chant had it)
    offering.mOnPlate = false;
    bool& onPlate = offering.mOnPlate;
    if (nav.Input().mIsAe && mSaves)
    {
        for (const Entity& plate : world.mEntities)
        {
            onPlate = onPlate || (plate.mKind == EntityKind::eFootSwitch && !plate.mGone && plate.mHalf == spot.mHalf && plate.mSwitch > 1 && std::abs(plate.mY2 - spot.mY) <= 30 &&
                                  spot.mX >= plate.mX1 - 5 && spot.mX <= plate.mX2 + 5);
        }
    }
}

// The step that has the Paramite take the ring, and what has to be true first.
void Domain::Builder::GetReadyTheStepForTheParamiteToPullIt(Offering& offering, const Entity& para, std::size_t n)
{
    const Entity& entity = offering.mEntity;
    const u32& key = offering.mKey;

    offering.mPull = {};
    DomainStep& pull = offering.mPull;
    pull.mKind = StepKind::eParamitePull;
    pull.mEntity = entity.mId;
    pull.mOther = para.mId;
    pull.mEdge = static_cast<s32>(n);
    // (not with the power to go unseen in hand: the chant would spend it)
    offering.mPullPre = std::vector<Goap::Fact>{regionFact(static_cast<s32>(n)), {key, 0}, {Key::kInvisNow, 0}};
}

// More than one ring it can be walked to: all of them in one go, and it is left under the last.
void Domain::Builder::OfferToHaveTheParamitePullAllTheRingsOfItsFloorInOneGo(Offering& offering, const Entity& para, std::size_t n, const NavNode& spot)
{
    const World& world = mWorld;
    DomainStep& pull = offering.mPull;
    const std::vector<u32>& tour = offering.mTour;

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
}

// Each place on the Paramite's screen that it is the nearest from, not on a plate: the ring pulled by it, or all the
// rings of its floor in one go.
void Domain::Builder::OfferToHaveItPulledFromEachSpotOnItsScreen(Offering& offering, const Entity& para)
{
    const std::string& name = offering.mName;
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32& node = offering.mNode;
    s32& nearest = offering.mNearest;
    std::vector<Goap::Fact>& gives = offering.mGives;
    const NavNode& under = nav.Nodes()[node];
    const s32& scale = offering.mScale;
    s32& at = offering.mAt;
    const s32& cam = offering.mCam;
    const bool& routed = offering.mRouted;
    bool& onPlate = offering.mOnPlate;
    DomainStep& pull = offering.mPull;
    std::vector<Goap::Fact>& pullPre = offering.mPullPre;

    std::set<s32> from;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& spot = nav.Nodes()[n];
        FindWhetherTheSpotIsOnAFootPlate(offering, spot);
        if (onPlate || spot.mLow || spot.mHazard || spot.mHalf || nav.CameraOf(spot.mX, spot.mY - 5) != cam || (!under.mHalf && std::abs(spot.mY - nav.Nodes()[at].mY) * scale <= 45) || !IsTheNearestParamiteToTheSpot(offering, para, spot) || !from.insert(d.mRegions[n]).second)
        {
            continue;
        }
        GetReadyTheStepForTheParamiteToPullIt(offering, para, n);
        // (more than one that it can be walked to, or one that is not on its own floor's
        // way: all of them in one go, and it is left under the last. The walkthrough of the
        // first Mudomo vault: "continue left, climb up to the Ghost Lock and pull the ring
        // to lower the lift ... climb down the web at the end. Pull the ring above the
        // platform on the right")
        offering.mTour = ParamiteTour(nav, world, at);
        const std::vector<u32>& tour = offering.mTour;
        if ((tour.size() >= 2 || routed) && !tour.empty() && tour[0] == entity.mId)
        {
            OfferToHaveTheParamitePullAllTheRingsOfItsFloorInOneGo(offering, para, n, spot);
            continue;
        }
        if (routed)
        {
            continue;
        }
        add("Have Paramite#" + std::to_string(para.mId) + " pull " + name + " from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY), pullPre, gives, 700, pull);
    }
}

// Each Paramite on the floor under the ring, or on one a web or a route leads up to, with no orb on its screen:
// pulled from each place on its screen where the chant takes it.
void Domain::Builder::OfferToHaveEachParamiteThatCanBeTakenOverPullTheRing(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const s32& node = offering.mNode;
    const NavNode& under = nav.Nodes()[node];
    s32& px = offering.mRingParamiteX;
    s32& at = offering.mAt;
    bool& watched = offering.mAnOrbWatchesThatScreen;

    for (const Entity& para : world.mEntities)
    {
        // (one that walks its floor, or one that comes down a web when a switch is set, which
        // his coming on its screen does: one that is spawned is not there to be taken over)
        if (para.mKind != EntityKind::eParamite || para.mGone || para.mHalf != entity.mHalf || (para.mInputs[0] != 0 && para.mInputs[1] == 0))
        {
            continue;
        }
        FindWhereTheParamiteOfTheRingIs(offering, para);
        if (at < 0)
        {
            continue;
        }
        // (the screen it is on is the one he chants on: the ring may be on another, along its
        // floor. The Mudomo vaults' path 7: the ring a screen on from the two below the ledge.)
        offering.mCam = nav.CameraOf(px, nav.Nodes()[at].mY - 5);
        FindWhetherAnOrbWatchesThatScreen(offering);
        if (watched)
        {
            continue;
        }
        // (on the ring's floor, or on one with a web up to it)
        const bool level = nav.Nodes()[at].mLine == under.mLine && !WallBetween(nav, px, under.mX, under.mY, under.mHalf) && !GateBetween(nav, world, px, under.mX, under.mY, under.mHalf);
        // (or one it can be walked to by a longer way: webs down, hops, other screens. Those
        // are for the round of all its rings, below.)
        offering.mRouted = !level && !WebUp(nav, at, node, nullptr);
        const bool& routed = offering.mRouted;
        if (routed && !ParamiteRoute(nav, world, at, node, nullptr))
        {
            continue;
        }
        OfferToHaveItPulledFromEachSpotOnItsScreen(offering, para);
    }
}

// A Paramite of the floor under a ring pulls it: taken over from a place on its screen that is not on its level,
// where no orb stops the chant.
void Domain::Builder::OfferToHaveAParamitePullTheRing(Offering& offering)
{
    const Entity& entity = offering.mEntity;
    const NavGraph& nav = mNav;
    const s32& node = offering.mNode;

    // Or a Paramite of the floor under a ring pulls it: taken over from a place on its screen that is
    // not on its level (alone it keeps off him, but cornered it strikes), where no orb stops the
    // chant. The Mudomo vaults' way with every ring that hangs over a pit.
    if (entity.mKind == EntityKind::ePullRing)
    {
        const NavNode& under = nav.Nodes()[node];
        offering.mScale = under.mHalf ? 2 : 1;
        OfferToHaveEachParamiteThatCanBeTakenOverPullTheRing(offering);
    }
}

} // namespace Bot
