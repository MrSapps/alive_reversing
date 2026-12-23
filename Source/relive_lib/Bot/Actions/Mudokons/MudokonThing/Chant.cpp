#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../Recruit.hpp"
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

// AO: a Mudokon at its work runs to an open portal by itself; one on the floor of a Slog that a zone wakes is loose
// once he is up on its ledge.
void Domain::Builder::WorkOutWhetherItRunsToThePortalAloneOrIsOnASlogsFloor(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32& node = rescuing.mNode;
    const Entity*& best = rescuing.mBest;

    // AE, with Mudokons to save: one on a floor he can never get to, on its portal's screen: chanted for from a cell of
    // that screen he can get to, and it goes by its own way (the chant opens the portal, and those on its screen that
    // can make for it do: Brain_1_Chisle, Brain_3_TurnWheel). The Mines' path 7: "Make them Work all three wheels ...
    // then chant to free them. Go left and chant 2 screens later to save a whack of Mudokons", the nine of camera 15
    // on the trap doors behind the walls at 401 and 651, and the three at the wheels over him.
    // AO, with Mudokons to save: the same, by the game's own rule (Mudokon::FindBirdPortal: a Mudokon at its work runs to an
    // open portal by itself). Stock Yards' path 6: "As soon as you enter the next screen begin to chant to rescue Mudokon 29
    // who is working below in the shadows. Hesitate and he is Scrab-bait."
    const s32 bestNode = UseNode(nav, *best, nullptr);
    s32 amx = 0;
    s32 amy = 0;
    MudAt(entity, amx, amy);
    rescuing.mAoAlone = !nav.Input().mIsAe && bestNode >= 0 && AoRunsToPortalAlone(amx, amy, best->CentreX(), nav.Nodes()[bestNode].mY);
    // (AO: or one on the floor of a Slog that a zone wakes, which is loose once he is up on its ledge: chanted for from another floor of
    // its screen, any scale. The Stock Yards' path 4, Secret F: #10002 chanted for from the background floor of 1542,1175, over the door.)
    const s32 slogFloorSwitch = AoZoneSlogFloor(nav, world, node);
    rescuing.mOnSlogFloor = slogFloorSwitch > 1;
    const bool& onSlogFloor = rescuing.mOnSlogFloor;
    // (the plain rescue, on that floor, only before its zone is walked into: after it the Slog is loose on it)
    if (onSlogFloor && !d.mActions.empty())
    {
        d.mActions.back().mPre.push_back({Key::Switch(slogFloorSwitch), 0});
    }
}

// AO, saving them: a led rescue is noted.
void Domain::Builder::NoteTheRescueAnAoMudokonIsLedTo(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const Entity*& best = rescuing.mBest;
    const bool& aoAlone = rescuing.mAoAlone;

    if (mSaves && !nav.Input().mIsAe && !aoAlone && !entity.mBlind)
    {
        mLedRescues.push_back({entity.mId, best->mId});
    }
}

// AO, saving them: a Slig a spawner made that is about on that screen, awake, that the rescue's preconditions have
// nothing of: it shoots him as he chants.
void Domain::Builder::FindWhetherASligASpawnerMadeIsLevelWithTheCell(Rescuing& rescuing, const NavNode& n)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;

    // (AO, saving them: nor level with a Slig a spawner made that is about on that screen, awake (its entity the spawner's,
    // GameView: field_174_tlv), which the rescue's preconditions have nothing of, and it shoots him as he chants. The Rupture Farms return's path 15, the four the zone
    // of 60 drops onto the floor of 1175: the one left of them after Slig#17008 was shot shot him at 5571..5717 twenty times
    // over, chanting for #18022 from 5610..5685,1175. "Throw grenades down the hole until the remaining Sligs are dead".)
    rescuing.mSpawnedThere = false;
    bool& spawnedThere = rescuing.mSpawnedThere;
    for (const SligAt& s : !nav.Input().mIsAe && mSaves ? world.mSligs : NoneOf<SligAt>())
    {
        const Entity* of = s.mId != 0 ? world.Find(s.mId) : nullptr;
        // (but one that walks no chase, known for which spawner's it is, is in the rescue's preconditions: SpawnedSligsLevel below)
        const std::vector<u32> named = s.mId != 0 ? SpawnedSligsLevel(nav, world, n, true) : std::vector<u32>{};
        const bool inPre = std::find(named.begin(), named.end(), s.mId) != named.end();
        spawnedThere = spawnedThere || ((s.mId == 0 || (of && of->mKind == EntityKind::eSlig && of->mSwitch > 1 && !inPre)) && !s.mAsleep && !s.mPossessed && s.mHalf == n.mHalf && std::abs(s.mY - n.mY) <= 40 &&
                                        nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(n.mX, n.mY - 5));
    }
}

// Each cell of the portal's screen he can get to, not near the portal, not on a hazard: the nearest of each region
// (AO: the one out of every flying mine's reach if there is one).
void Domain::Builder::FindTheNearestCellOfEachRegionItCanBeChantedForFrom(Rescuing& rescuing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32& node = rescuing.mNode;
    const Entity*& best = rescuing.mBest;
    std::vector<Goap::Fact>& sleepersDead = rescuing.mSleepersDead;
    const bool& onSlogFloor = rescuing.mOnSlogFloor;
    s32& mx = rescuing.mMx;
    s32& my = rescuing.mMy;
    const s32& px = rescuing.mPx;
    const s32& py = rescuing.mPy;
    const s32& cam = rescuing.mCam;
    std::map<s32, s32>& spots = rescuing.mSpots;
    std::map<s32, s32>& safeSpots = rescuing.mSafeSpots;
    const std::vector<BombCycle::Track>& chantMines = rescuing.mChantMines;
    bool& spawnedThere = rescuing.mSpawnedThere;

    for (std::size_t i = 0; nav.CameraOf(mx, my - 5) == cam && i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        const s32 at = static_cast<s32>(i);
        // (not so near that its birds fly off: RescueTask)
        if (!AbeReaches(at) || n.mRide || n.mHazard || n.mLow || n.mTrapDoor >= 0 || (n.mHalf != best->mHalf && !onSlogFloor) || nav.CameraOf(n.mX, n.mY - 5) != cam ||
            (std::abs(n.mX - px) <= 110 && std::abs(n.mY - py) <= 40) || (onSlogFloor && AoZoneSlogFloor(nav, world, at) > 1))
        {
            continue;
        }
        // (with a Slog asleep about: from a refuge, 90 or more over the Mudokon's floor and not on it, and in the region the one farthest
        // from the Mudokon, which is where the Slog parks under him and so the farthest from the drop that follows)
        if (!sleepersDead.empty() && ((py - n.mY) * (n.mHalf ? 2 : 1) < 90 || n.mLine == nav.Nodes()[node].mLine || nav.AtScreenEdge(at)))
        {
            continue;
        }
        FindWhetherASligASpawnerMadeIsLevelWithTheCell(rescuing, n);
        if (spawnedThere)
        {
            continue;
        }
        // (AO: no doves to scare, and the chant has to come at once: in Abe's own region the cell nearest to him)
        const bool mine = !nav.Input().mIsAe && d.mRegions[at] == d.mRegions[mAbeNode];
        const s32 ox = mine ? nav.Nodes()[mAbeNode].mX : px;
        const s32 oy = mine ? nav.Nodes()[mAbeNode].mY : py;
        auto it = spots.find(d.mRegions[at]);
        if (!sleepersDead.empty())
        {
            if (it == spots.end() || std::abs(n.mX - px) > std::abs(nav.Nodes()[it->second].mX - px))
            {
                spots[d.mRegions[at]] = at;
            }
            continue;
        }
        if (it == spots.end() || std::abs(n.mX - ox) + std::abs(n.mY - oy) < std::abs(nav.Nodes()[it->second].mX - ox) + std::abs(nav.Nodes()[it->second].mY - oy))
        {
            spots[d.mRegions[at]] = at;
        }
        auto safe = safeSpots.find(d.mRegions[at]);
        if (!chantMines.empty() && !BombCycle::TrackReaches(chantMines, n.mHalf, n.mX, n.mY, 14) &&
            (safe == safeSpots.end() || std::abs(n.mX - ox) + std::abs(n.mY - oy) < std::abs(nav.Nodes()[safe->second].mX - ox) + std::abs(nav.Nodes()[safe->second].mY - oy)))
        {
            safeSpots[d.mRegions[at]] = at;
        }
    }
}

// The cells out of a flying mine's reach take the place of the nearest ones.
void Domain::Builder::PreferTheCellsOutOfEveryFlyingMinesReach(Rescuing& rescuing)
{
    std::map<s32, s32>& spots = rescuing.mSpots;
    std::map<s32, s32>& safeSpots = rescuing.mSafeSpots;

    for (const auto& safe : safeSpots)
    {
        spots[safe.first] = safe.second;
    }
}

// One at a wheel on its floor leaves it, and what the wheels turned together held goes back: he is to be under the
// wheels, on the side of what it held that he goes out by.
void Domain::Builder::FindWhereTheWheelsOnItsFloorAreWorkedFromAndWhatTheyHold(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32& node = rescuing.mNode;
    s32& mx = rescuing.mMx;
    s32& my = rescuing.mMy;
    std::map<s32, s32>& spots = rescuing.mSpots;
    std::vector<Goap::Fact>& leaves = rescuing.mLeaves;
    std::set<s32>& underWheels = rescuing.mUnderWheels;

    for (const Entity& wheel : spots.empty() ? NoneOf<Entity>() : world.mEntities)
    {
        const s32 at = wheel.mKind == EntityKind::eWorkWheel && wheel.mSwitch > 1 ? UseNode(nav, wheel, nullptr) : -1;
        if (at < 0 || nav.Nodes()[at].mLine != nav.Nodes()[nav.NodeAt(mx, my, entity.mHalf, 30) >= 0 ? nav.NodeAt(mx, my, entity.mHalf, 30) : node].mLine)
        {
            continue;
        }
        for (std::size_t i = 0; i < nav.Nodes().size(); i++)
        {
            const NavNode& n = nav.Nodes()[i];
            if (AbeReaches(static_cast<s32>(i)) && std::abs(n.mX - nav.Nodes()[at].mX) <= 30 && n.mY > nav.Nodes()[at].mY && n.mY - nav.Nodes()[at].mY <= 150)
            {
                underWheels.insert(d.mRegions[i]);
            }
        }
        for (const Entity& logic : world.mEntities)
        {
            if (logic.mKind == EntityKind::eSwitchLogic && logic.mSwitch > 1 && std::find(std::begin(logic.mInputs), std::end(logic.mInputs), wheel.mSwitch) != std::end(logic.mInputs))
            {
                leaves.push_back({Key::Switch(logic.mSwitch), logic.mOp == 1 ? 1 : 0});
            }
        }
    }
}

// From each such cell: the rescue by a chant, not from a floor a Slog that is after him is loose on, nor level with a
// Slig a spawner made.
void Domain::Builder::OfferToRescueByAChantFromEachOfThoseCells(Rescuing& rescuing)
{
    const std::string& name = rescuing.mName;
    DomainStep& step = rescuing.mStep;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity*& best = rescuing.mBest;
    s32& bestDist = rescuing.mBestDist;
    std::vector<Goap::Fact>& effects = rescuing.mEffects;
    std::vector<Goap::Fact>& pre = rescuing.mPre;
    std::vector<Goap::Fact>& sleepersDead = rescuing.mSleepersDead;
    const bool& alone = rescuing.mAlone;
    std::map<s32, s32>& spots = rescuing.mSpots;
    std::vector<Goap::Fact>& leaves = rescuing.mLeaves;
    std::set<s32>& underWheels = rescuing.mUnderWheels;

    for (const auto& spot : spots)
    {
        if (leaves.size() > effects.size() && !underWheels.empty() && underWheels.count(spot.first) == 0)
        {
            continue;
        }
        DomainStep chant = step;
        chant.mEdge = spot.second;
        std::vector<Goap::Fact> from = pre;
        from.erase(std::remove_if(from.begin(), from.end(), [&sleepersDead](const Goap::Fact& f) { return std::find(sleepersDead.begin(), sleepersDead.end(), f) != sleepersDead.end(); }), from.end());
        from[0] = regionFact(spot.second);
        // (and not from a floor a Slog that is after him is loose on: it is got rid of first. Bonewerkz' first annex,
        // Secret 23: chanted for from 2712,1240 with the Slog of 1562 after him, dead 8 times; the bone under the crates
        // of 2525 was thrown only on the way out, and crushed it at once. The walkthrough: "throw it so that the Slog
        // gets crushed by the falling boxes. Now go down and roll off-screen to the right ... for another secret area".)
        if (mLooseLines.count(nav.Nodes()[spot.second].mLine) != 0)
        {
            from.push_back({Key::kSlogLoose, 0});
        }
        // (AO, saving them: and not level with a spawner's Slig that is out (SpawnerOut) and not seen, as from the screen over
        // it, until it is dead: it is made as he comes down onto its screen. The Rupture Farms return's path 15: the one left
        // of the four of 60 shot him at 5621,1174 each time he dropped in to chant for #18022 from 5635,1175.)
        for (const u32 id : mSaves ? SpawnedSligsLevel(nav, world, nav.Nodes()[spot.second], true) : std::vector<u32>{})
        {
            from.push_back({Key::Mud(id), 2});
        }
        add("Rescue " + name + " via BirdPortal#" + std::to_string(best->mId) + " by a chant from " + std::to_string(nav.Nodes()[spot.second].mX) + "," + std::to_string(nav.Nodes()[spot.second].mY), from, leaves, (alone ? 300 : 500) + bestDist / 4, chant);
        if (alone)
        {
            mAloneChants.push_back({d.mActions.size() - 1, best->mId});
        }
    }
}

// One on a floor he can never get to, on its portal's screen: chanted for from a cell of that screen he can get to,
// and it goes by its own way.
void Domain::Builder::OfferToRescueByAChantFromAnotherPlace(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const s32& node = rescuing.mNode;
    const Entity*& best = rescuing.mBest;
    std::vector<Goap::Fact>& effects = rescuing.mEffects;
    std::vector<Goap::Fact>& sleepersDead = rescuing.mSleepersDead;
    const bool& aoAlone = rescuing.mAoAlone;
    const bool& onSlogFloor = rescuing.mOnSlogFloor;
    const bool& helloScares = rescuing.mHelloScares;

    if (mSaves && (nav.Input().mIsAe || aoAlone) && !entity.mBlind && (!AbeReaches(node) || helloScares || onSlogFloor || !sleepersDead.empty()) && mAbeNode >= 0)
    {
        rescuing.mAlone = !nav.Input().mIsAe && AbeReaches(node);
        rescuing.mMx = 0;
        s32& mx = rescuing.mMx;
        rescuing.mMy = 0;
        s32& my = rescuing.mMy;
        MudAt(entity, mx, my);
        rescuing.mPx = best->CentreX();
        const s32& px = rescuing.mPx;
        rescuing.mPy = best->mY2;
        const s32& py = rescuing.mPy;
        rescuing.mCam = nav.CameraOf(px, py - 5);
        rescuing.mSpots = {};
        // (AO: the cell out of every flying mine's reach over its whole lap, if the screen has one: the chant is long, and a
        // mine on the screen would come by him in it. Else the nearest, as before.)
        rescuing.mSafeSpots = {};
        rescuing.mChantMines = nav.Input().mIsAe ? std::vector<BombCycle::Track>{} : BombCycle::Tracks(nav.Input());
        FindTheNearestCellOfEachRegionItCanBeChantedForFrom(rescuing);
        PreferTheCellsOutOfEveryFlyingMinesReach(rescuing);
        // One at a wheel on its floor leaves it, and what the wheels turned together held goes back (Brain_3_TurnWheel
        // goes to the portal too): so the Mines' path 7's slam door of 33, that the nine of camera 15 are chanted for
        // from behind, shuts again once the three at the wheels have gone
        rescuing.mLeaves = effects;
        // (and he is to be under the wheels for it, on the side of what it held that he goes out by: chanted for from
        // the other side of the slam door, he is shut in there once it has gone. The Mines' path 7: from 1287,980, not
        // 1137,980)
        rescuing.mUnderWheels = {};
        FindWhereTheWheelsOnItsFloorAreWorkedFromAndWhatTheyHold(rescuing);
        OfferToRescueByAChantFromEachOfThoseCells(rescuing);
    }
}

} // namespace Bot
