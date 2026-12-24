#include "ViewPlaces.hpp"
#include "Line.hpp"
#include "ThrowFacts.hpp"
#include "../Bot/GameView.hpp"
#include "../Bot/World.hpp"
#include "../../AliveLibAO/Abe.hpp"
#include "../../AliveLibAO/BirdPortal.hpp"
#include "../../AliveLibAO/Math.hpp"
#include "../../AliveLibAO/MudokonListens.hpp"
#include "../Grid.hpp"
#include "../ObjectInit/BirdPortalInit.hpp"
#include "../data_conversion/relive_tlvs.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>

namespace BotCore {


// Where each thing of the path is reached from, by the game's own tests (see View.hpp: no cell is picked, the game refuses what does not work)
static const s32 kChantCellsOffered = 4; // search: the nearest cells of each side keep the offers few; the game refuses what does not open it

static const s32 kAboveFloor = 5; // search: lifts a point off the floor line so the map finds the camera it is in

PortalSpot SpotOfPortal(const Bot::NavGraph& map, const Bot::Entity& portal)
{
    return SpotOf(map, {portal.mX1, portal.mY1, portal.mX2 - portal.mX1, portal.mY2 - portal.mY1}, portal.mHalf);
}

static s32 CameraAt(const Bot::NavGraph& map, s32 x, s32 y)
{
    return map.CameraOf(x, y - kAboveFloor);
}

static bool Inside(const Bot::Entity& e, const Bot::NavNode& n)
{
    return n.mX >= e.mX1 && n.mX <= e.mX2 && n.mY >= e.mY1 && n.mY <= e.mY2;
}

// Where Abe may pull a lever: inside its rectangle, from the side the game says (Abe::LeverUseAt), facing it
std::vector<Lever::Stand> LeverStands(const Bot::NavGraph& map, const Bot::Entity& lever)
{
    std::vector<Lever::Stand> stands;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (n.mRide || !Inside(lever, n))
        {
            continue;
        }
        for (const bool left : {false, true})
        {
            const AO::Abe::LeverUse use = AO::Abe::LeverUseAt(n.mX, lever.mX1, lever.mX2, ScaleToGridSize(ScaleOf(n.mHalf)), left);
            if (use == AO::Abe::LeverUse::eFromLeft || use == AO::Abe::LeverUse::eFromRight)
            {
                stands.push_back({static_cast<Cell>(i), left});
            }
        }
    }
    return stands;
}

// The cells where a hello may be answered by this Mudokon: every cell of its camera (the game's test is the camera, not the floor: MudokonListens::HearsSpeech),
// those of its own floor first, nearest it first. What does not change by itself: that it is the one that answers (the nearest to Abe, AnswersAHello) is
// what the ask finds out (Until Answered), and that nobody is alerted is a fact (NobodyListens)
std::vector<Cell> HelloCells(const Bot::NavGraph& map, const Bot::World&, const Bot::Entity& mud)
{
    const s32 x = mud.mLive ? mud.mLiveX : mud.CentreX();
    const s32 y = mud.mLive ? mud.mLiveY : mud.mY2;
    const s32 camera = CameraAt(map, x, y);
    const Cell under = map.NodeAt(x, y, mud.mHalf);
    std::vector<std::pair<std::pair<bool, s32>, Cell>> found;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (!n.mRide && AO::MudokonListens::HearsSpeech(CameraAt(map, n.mX, n.mY) == camera, false))
        {
            const bool otherFloor = under >= 0 && (n.mLine != map.Nodes()[static_cast<std::size_t>(under)].mLine || n.mHalf != mud.mHalf);
            found.push_back({{otherFloor, std::abs(n.mX - x)}, static_cast<Cell>(i)});
        }
    }
    std::stable_sort(found.begin(), found.end());
    std::vector<Cell> cells;
    for (const auto& cell : found)
    {
        cells.push_back(cell.second);
    }
    return cells;
}

// The cells of another screen than the portal's (a trip there and back loads the portal's screen again: ~BirdPortal resets its TLV)
std::vector<Cell> OffScreenCells(const Bot::NavGraph& map, const Bot::Entity& portal)
{
    const PortalSpot spot = SpotOfPortal(map, portal);
    const s32 camera = CameraAt(map, spot.mX, spot.mY);
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (!n.mRide && !n.mHazard && CameraAt(map, n.mX, n.mY) != camera)
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

// Whether the doves mind him in a cell of their screen: the game's own test (BirdPortal::ScaresDoves). On another screen there are none
static bool DovesMind(const Bot::NavGraph& map, const Bot::NavNode& n, const PortalSpot& spot, bool half)
{
    const FP dx = FP_FromInteger(std::abs(n.mX - spot.mX));
    const FP dy = FP_FromInteger(std::abs(n.mY - spot.mY));
    return CameraAt(map, n.mX, n.mY) == CameraAt(map, spot.mX, spot.mY) && AO::BirdPortal::ScaresDoves(ReliveTypes::eAbe, dx, dy, ScaleOf(n.mHalf), ScaleOf(half));
}

// The birds are back when a portal's screen is loaded again, and gone again when he comes in too near them (a portal beside the edge of its screen): off the
// screen are the cells from which he comes back to chant past no cell its doves mind
void View::KeepOffCellsWithAClearWay(const Bot::World& world)
{
    mDovesMind.assign(mMap.Nodes().size(), false);
    for (const Bot::Entity& e : world.mEntities)
    {
        const bool portal = e.mKind == Bot::EntityKind::eBirdPortal && e.mRescuePortal && !e.mGone;
        for (std::size_t i = 0; portal && i < mMap.Nodes().size(); i++)
        {
            mDovesMind[i] = mDovesMind[i] || DovesMind(mMap, mMap.Nodes()[i], SpotOfPortal(mMap, e), e.mHalf);
        }
    }
    for (Portal& portal : mPortals)
    {
        const Bot::Entity& tlv = *std::find_if(world.mEntities.begin(), world.mEntities.end(), [&portal](const Bot::Entity& e) { return e.mKind == Bot::EntityKind::eBirdPortal && e.mId == portal.mId; });
        portal.mOffCells = WithAClearWay(portal.mOffCells, portal.mChantCells, [this, &tlv, spot = SpotOfPortal(mMap, tlv)](Cell cell) {
            return DovesMind(mMap, mMap.Nodes()[static_cast<std::size_t>(cell)], spot, tlv.mHalf);
        });
    }
}

// Whether he can chant a portal open from the cell: he stands there, on its screen, and its doves do not mind him
static bool ChantsFrom(const Bot::NavGraph& map, const Bot::NavNode& n, const PortalSpot& spot, bool half)
{
    return !n.mRide && !n.mHazard && !n.mLow && n.mTrapDoor < 0 && CameraAt(map, n.mX, n.mY) == CameraAt(map, spot.mX, spot.mY) && !DovesMind(map, n, spot, half);
}

// The cells he chants from. Far false: of the portal's own floor, where a Mudokon that follows him runs in, a few of each side, nearest first.
// Far true: every cell of the other floors of its screen: the chant is heard on the whole of it, and from the first one he comes to he is soonest.
std::vector<Cell> ChantCells(const Bot::NavGraph& map, const Bot::Entity& portal, bool far)
{
    const PortalSpot spot = SpotOfPortal(map, portal);
    std::vector<std::pair<s32, Cell>> found;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        const bool ownFloor = n.mHalf == portal.mHalf && AO::BirdPortal::MudokonRunsIn(FP_FromInteger(std::abs(n.mX - spot.mX)), FP_FromInteger(std::abs(n.mY - spot.mY)));
        if (ownFloor != far && ChantsFrom(map, n, spot, portal.mHalf))
        {
            found.push_back({std::abs(n.mX - spot.mX), static_cast<Cell>(i)});
        }
    }
    std::sort(found.begin(), found.end());
    // (both sides of the portal: a Mudokon led past it takes the birds with it, so the way to chant is often from the side he comes from)
    std::map<std::pair<s32, bool>, s32> taken; // (the floor, the side) -> how many: a ledge beyond a wall is a floor of its own
    std::vector<Cell> cells;
    for (const bool right : {true, false})
    {
        for (const auto& [distance, cell] : found)
        {
            const Bot::NavNode& n = map.Nodes()[static_cast<std::size_t>(cell)];
            if ((n.mX >= spot.mX) == right && (far || taken[{n.mLine, right}]++ < kChantCellsOffered))
            {
                cells.push_back(cell);
            }
        }
    }
    return cells;
}

// Read from the game's own test: it stands by him, walks or runs after him, or is about to; not when it gives up (the old bot's mFollowing counts that too)
bool Follows(const Bot::Entity& mud)
{
    return mud.mComesWithHim;
}

// A Mudokon runs into an opened portal: the game's own test (BirdPortal::MudokonRunsIn)
bool StandsByPortal(const Bot::NavGraph& map, const Bot::Entity& mud, const Bot::Entity& portal)
{
    const PortalSpot spot = SpotOfPortal(map, portal);
    return mud.mLive && !mud.mGone && AO::BirdPortal::MudokonRunsIn(FP_FromInteger(std::abs(mud.mLiveX - spot.mX)), FP_FromInteger(std::abs(mud.mLiveY - spot.mY)));
}

// The path's data has it at its work by the portal, on the floor under its TLV: there it runs in by itself, whether the game has made it yet or not
bool WorksByPortal(const Bot::NavGraph& map, const Bot::Entity& mud, const Bot::Entity& portal)
{
    const PortalSpot spot = SpotOfPortal(map, portal);
    const Cell cell = map.NodeAt(mud.CentreX(), mud.mY2, mud.mHalf);
    return cell >= 0 && AO::BirdPortal::MudokonRunsIn(FP_FromInteger(std::abs(mud.CentreX() - spot.mX)), FP_FromInteger(std::abs(map.Nodes()[static_cast<std::size_t>(cell)].mY - spot.mY)));
}

// The portal's birds are there. Three cases, all read from the game: its object lives and has its doves (World::mPortalsWithBirds, read from
// BirdPortal's state); it has no object and its screen is not the loaded one, so the game makes it when the screen is loaded, unless the TLV is used
// up (Entity::mGone: the game's own Destroyed-and-not-Created flags); its screen is loaded and it has no object, or none with doves: not there
bool BirdsThere(const Bot::World& world, const Bot::AbeState& abe, const Bot::Entity& portal)
{
    if (std::find(world.mPortalsWithBirds.begin(), world.mPortalsWithBirds.end(), portal.mGuid) != world.mPortalsWithBirds.end())
    {
        return true;
    }
    return !portal.mGone && (portal.mCamera != abe.mCamera || world.mScreenChanges);
}

bool CanBeBlownUp(const Bot::Entity& thing)
{
    const bool claw = thing.mKind == Bot::EntityKind::eSecurityOrb && thing.mInputs[1] == 1; // (the world marks the claw so)
    return claw || thing.mKind == Bot::EntityKind::eMine || thing.mKind == Bot::EntityKind::eUxb;
}

// A security orb that is no claw is made anew whenever its screen is: blown up it is gone only for as long as he stays there
bool IsOrb(const Bot::Entity& thing)
{
    return thing.mKind == Bot::EntityKind::eSecurityOrb && !CanBeBlownUp(thing);
}

bool OrbGone(const Bot::World& world, const Bot::AbeState& abe, const Bot::Entity& orb)
{
    return orb.mCamera == abe.mCamera && !world.mScreenChanges && !ThrowFacts::HasObject(orb.mGuid);
}

// Where the game has him press a boom machine's button: he stands in its TLV (Abe's action key looks for the TLV at his place)
static std::vector<Cell> GiverStands(const Bot::NavGraph& map, const Bot::Entity& machine)
{
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (!n.mRide && !n.mLow && n.mHalf == machine.mHalf && Inside(machine, n))
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

static const s32 kReachOfHisHand = 60; // search: cells looked at on each side of a bomb (full scale); from which one he reaches it the game says

static std::vector<Cell> BesideBomb(const Bot::NavGraph& map, const Bot::Entity& bomb)
{
    std::vector<Cell> cells;
    const s32 reach = bomb.mHalf ? kReachOfHisHand / 2 : kReachOfHisHand;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        if (!n.mRide && !n.mLow && !n.mHazard && n.mHalf == bomb.mHalf && std::abs(n.mX - bomb.CentreX()) <= reach && std::abs(n.mY - bomb.mY2) <= reach / 2)
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

// What he has to throw, what gives it and what it can be thrown at; the bombs he can turn off by hand
void View::NoteThrowing(const Bot::World& world, const Bot::AbeState& abe)
{
    for (const Throwing what : {Throwing::eCarries, Throwing::eGiven, Throwing::eBusy})
    {
        Put(Thrown(what).mKey, ThrowFacts::Now(what) ? 1 : 0);
    }
    mCarried = ThrowFacts::Carried();
    mThrowsBurn = !world.mRealRocks;
    for (std::size_t i = 0; i < world.mEntities.size(); i++)
    {
        const Bot::Entity& e = world.mEntities[i];
        if (CanBeBlownUp(e) || IsOrb(e))
        {
            Put(Dead(e.mId).mKey, IsOrb(e) ? OrbGone(world, abe, e) : e.mGone);
        }
        if (e.mKind == Bot::EntityKind::eUxb && !e.mGone)
        {
            mBombs.push_back({e.mId, NumberOfGuid(e.mGuid), e.CentreX(), BesideBomb(mMap, e)});
        }
        const bool machine = e.mKind == Bot::EntityKind::eRockSack && i < world.mTlvs.size() && static_cast<const relive::Path_TLV*>(world.mTlvs[i])->mTlvType == ReliveTypes::eBoomMachine;
        if (machine)
        {
            mGivers.push_back({e.mId, GiverStands(mMap, e)});
        }
    }
    if (mGivers.empty() && mCarried == 0)
    {
        return;
    }
    for (const Bot::Entity& e : world.mEntities)
    {
        if (IsOrb(e) ? !OrbGone(world, abe, e) : CanBeBlownUp(e) && !e.mGone)
        {
            mTargets.push_back({e.mId, NumberOfGuid(e.mGuid), e.CentreX(), e.mY2, e.mHalf, false, ThrowFacts::HasObject(e.mGuid), IsOrb(e)});
        }
    }
    for (const Sligger& slig : mSligs)
    {
        if (slig.mAlive && !slig.mHeld && slig.mFloorCell >= 0)
        {
            const Bot::NavNode& at = mMap.Nodes()[static_cast<std::size_t>(slig.mFloorCell)];
            mTargets.push_back({slig.mId, slig.StopperKey(), at.mX, at.mY, at.mHalf, true, ThrowFacts::HasObject(slig.mGuid)});
        }
    }
}

} // namespace BotCore
