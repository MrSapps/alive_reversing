#include "WorldView.hpp"
#include "WorldViewPlaces.hpp"
#include "World.hpp"
#include "../../ObjectInit/SligInit.hpp"
#include <algorithm>

// What the WorldView says of brews and of what flies, read from the world.
namespace BotCore {

static Cell FirstFloorUnder(const Bot::NavGraph& map, s32 x, s32 y, bool half)
{
    Cell below = -1;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& node = map.Nodes()[i];
        const bool under = !node.mRide && node.mHalf == half && node.mY > y && std::abs(node.mX - x) <= Bot::NavGraph::GridStep(half) / 2;
        below = under && (below < 0 || node.mY < map.Nodes()[static_cast<std::size_t>(below)].mY) ? static_cast<Cell>(i) : below;
    }
    return below;
}

// The cell a Slig that is not made yet will stand in: the game's own rule, a ray down from the top left of its rectangle
Cell StartsOn(const Bot::NavGraph& map, const Bot::Entity& slig)
{
    const s32 half = SligInit::Rule().mRayLength / 2;
    const Cell cell = map.NodeAt(slig.mX1, slig.mY1 + half, slig.mHalf, half);
    const Cell near = CellNear(map, slig.mX1, slig.mY2, slig.mHalf); // (a spawner beyond the last cell of its floor: it comes on to it)
    return cell >= 0 ? cell : near >= 0 ? near : FirstFloorUnder(map, slig.CentreX(), slig.mY1, slig.mHalf);
}

// He drinks where the game finds the machine under him (Abe::Motion_0_Idle asks for the TLV at his place), on the scale a machine is drawn in
static std::vector<Cell> StandsOf(const Bot::NavGraph& map, const Bot::Entity& machine)
{
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (!n.mRide && !n.mLow && !n.mHalf && Inside(machine, n))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

static Flier FlierOf(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e)
{
    Flier flier;
    flier.mId = e.mId;
    flier.mGuid = e.mGuid;
    flier.mHalf = e.mHalf;
    flier.mSpawned = e.mSpawner;
    flier.mMadeBy = !e.mLive && e.mSpawner && e.mSwitch > 1 && world.Switch(e.mSwitch) == 0 ? e.mSwitch : 0;
    flier.mX = e.mLive ? e.mLiveX : e.CentreX();
    flier.mY = e.mLive ? e.mLiveY : e.mY1;
    flier.mCamera = map.CameraOf(flier.mX, flier.mY);
    flier.mAfterHim = e.mLive && !e.mGone && e.mAfterHim;
    for (const std::array<s32, 2>& at : e.mLive ? e.mRound : std::vector<std::array<s32, 2>>())
    {
        const s32 camera = map.CameraOf(at[0], at[1]);
        const bool known = camera < 0 || camera == flier.mCamera || std::find(flier.mRound.begin(), flier.mRound.end(), camera) != flier.mRound.end();
        flier.mRound.insert(flier.mRound.end(), known ? 0 : 1, camera);
    }
    return flier;
}

void WorldView::NoteAir(const Bot::World& world, const Bot::AbeState& abe)
{
    NoteNaked(world, mMap, abe);
    Put(FliesNothing().mKey, !world.mFlown.mLive ? 0 : Flies(world.mFlown.mFart ? kHisFart : world.mFlown.mId).mValue);
    for (const Bot::Entity& e : world.mEntities)
    {
        if (e.mKind == Bot::EntityKind::eBrewMachine)
        {
            mAir.mBrewers.push_back({e.mId, StandsOf(mMap, e), e.mMore});
        }
        else if (e.mKind == Bot::EntityKind::eFlier)
        {
            Put(Dead(e.mId).mKey, e.mGone ? 1 : 0);
            if (!e.mGone || e.mSpawner)
            {
                mAir.mFliers.push_back(FlierOf(world, mMap, e));
            }
        }
    }
    if (mAir.mBrewers.empty() && mAir.mFliers.empty() && !world.mBrew)
    {
        return;
    }
    for (const Bot::Entity& e : world.mEntities)
    {
        if (IsOrb(e) ? !OrbGone(world, abe, e) : CanBeBlownUp(e) && !e.mGone)
        {
            mAir.mTargets.push_back({e.mId, e.mGuid, e.CentreX(), e.mY2, e.mHalf, !IsOrb(e), false});
            for (Flier& flier : mAir.mFliers)
            {
                IsOrb(e) ? void(flier.mRound.erase(std::remove(flier.mRound.begin(), flier.mRound.end(), mMap.CameraOf(e.CentreX(), e.mY2)), flier.mRound.end())) : void();
                flier.mOrbs.insert(flier.mOrbs.end(), IsOrb(e) && mMap.CameraOf(e.CentreX(), e.mY2) == flier.mCamera ? 1 : 0, e.mId);
            }
        }
        else if (e.mKind == Bot::EntityKind::eFlier && e.mLive)
        {
            mAir.mTargets.push_back({e.mId, e.mGuid, e.mLiveX, e.mLiveY, e.mHalf, false, false});
        }
    }
    const auto onItsFloor = [this](u32 id, const Guid& guid, Cell cell, bool slig) {
        const Bot::NavNode& at = mMap.Nodes()[static_cast<std::size_t>(cell)];
        mAir.mTargets.push_back({id, guid, at.mX, at.mY, at.mHalf, false, slig});
    };
    for (const Sligger& slig : mSligs)
    {
        if (slig.mAlive && !slig.mHeld && slig.mFloorCell >= 0 && slig.mMadeBy == 0)
        {
            onItsFloor(slig.mId, slig.mGuid, slig.mFloorCell, true);
        }
    }
    for (const Hunter& hunter : mHunters)
    {
        if (hunter.mCell >= 0)
        {
            onItsFloor(hunter.mId, hunter.mGuid, hunter.mCell, false);
        }
    }
}

// Where a chant takes it: on the screen it is on now first, then on those it comes by (he chants until it does)
std::vector<Cell> WorldView::CellsToTakeAFlier(u32 id) const
{
    std::vector<Cell> cells = CellsOfScreen(mMap, mAir.ScreenOf(id));
    for (const s32 camera : mAir.RoundOf(id))
    {
        const std::vector<Cell> there = CellsOfScreen(mMap, camera);
        cells.insert(cells.end(), there.begin(), there.end());
    }
    return cells;
}

// The places of brews and of what flies: where a machine is drunk from, and the screen a chant takes a flying Slig on
void WorldView::NoteAirPlaces()
{
    std::vector<Place> places;
    for (const Brewer& brewer : mAir.mBrewers)
    {
        places.push_back({PlaceKind::eGiver, brewer.mId});
    }
    for (const Flier& flier : mAir.mFliers)
    {
        places.push_back({PlaceKind::eSligScreen, flier.mId});
    }
    const Cell here = CellOf(Who::Abe());
    for (const Place& place : places)
    {
        const std::vector<Cell> cells = CellsOf(place);
        mPlaces.push_back(place);
        Put(In(Who::Abe(), place).mKey, std::find(cells.begin(), cells.end(), here) != cells.end() ? 1 : 0);
    }
}

} // namespace BotCore
