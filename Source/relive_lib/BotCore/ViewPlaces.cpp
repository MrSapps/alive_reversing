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

namespace BotCore {


// Where each thing of the path is reached from, by the game's own tests (see View.hpp: no cell is picked, the game refuses what does not work)
static const s32 kChantCellsOffered = 4; // search: the nearest cells of each side keep the offers few; the game refuses what does not open it

static const s32 kAboveFloor = 5; // search: lifts a point off the floor line so the map finds the camera it is in

// Where the game puts the portal: its own placement (BirdPortalInit; in Oddysee its x is the TLV's left, not its middle). The floor it keeps is
// the TLV's bottom: the game finds that by a ray the core has no collisions for.
s32 PortalX(const Bot::Entity& portal)
{
    const BirdPortalInit::Result at = BirdPortalInit::Run(Placement::Game::eAo, {portal.mX1, portal.mY1, portal.mX2 - portal.mX1, portal.mY2 - portal.mY1}, portal.mHalf, CollisionLineView{});
    return FP_GetExponent(FP_FromRaw(at.mXRaw));
}

static s32 CameraAt(const Bot::NavGraph& map, s32 x, s32 y)
{
    return map.CameraOf(x, y - kAboveFloor);
}

static FP ScaleOf(bool half)
{
    return half ? FP_FromDouble(0.5) : FP_FromInteger(1); // the two sprite scales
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

// What hangs on a switch: the path's things whose TLV names it (a saw, a barrier, a trap door, a drill, a spawner), other than a lever
std::vector<u32> HangingOn(const Bot::World& world, const Bot::NavGraph& map, s32 switchId)
{
    std::vector<u32> hangs;
    if (switchId < 2)
    {
        return hangs;
    }
    for (const Bot::NavFeature& f : map.Input().mFeatures)
    {
        if (f.mSwitch == switchId)
        {
            hangs.push_back(NumberOfGuid(f.mGuid));
        }
    }
    for (const Bot::Entity& e : world.mEntities)
    {
        if (e.mSwitch == switchId && e.mKind != Bot::EntityKind::eLever && e.mKind != Bot::EntityKind::eMudokon)
        {
            hangs.push_back(NumberOfGuid(e.mGuid));
        }
    }
    return hangs;
}

// The cells where a hello may be answered by this Mudokon: its camera, on its floor, nearest it first. What does not change by itself: that it is the one that
// answers (the nearest to Abe, MudokonListens::AnswersAHello) is what the ask finds out (Until Answered), and that nobody is alerted is a fact (NobodyListens)
std::vector<Cell> HelloCells(const Bot::NavGraph& map, const Bot::World&, const Bot::Entity& mud)
{
    const s32 x = mud.mLive ? mud.mLiveX : mud.CentreX();
    const s32 y = mud.mLive ? mud.mLiveY : mud.mY2;
    const s32 camera = CameraAt(map, x, y);
    const Cell under = map.NodeAt(x, y, mud.mHalf);
    std::vector<std::pair<s32, Cell>> found;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        const bool onItsFloor = under < 0 || (n.mLine == map.Nodes()[static_cast<std::size_t>(under)].mLine && n.mHalf == mud.mHalf);
        if (!n.mRide && onItsFloor && CameraAt(map, n.mX, n.mY) == camera && AO::MudokonListens::HearsSpeech(true, false))
        {
            found.push_back({std::abs(n.mX - x), static_cast<Cell>(i)});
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
    const s32 camera = CameraAt(map, PortalX(portal), portal.mY2);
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

// The cells of the portal's floor its doves do not mind (the game's own test, BirdPortal::ScaresDoves), within where a Mudokon runs in, nearest first
std::vector<Cell> ChantCells(const Bot::NavGraph& map, const Bot::Entity& portal)
{
    std::vector<std::pair<s32, Cell>> found;
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        const FP dx = FP_FromInteger(std::abs(n.mX - PortalX(portal)));
        const FP dy = FP_FromInteger(std::abs(n.mY - portal.mY2));
        const FP scale = ScaleOf(portal.mHalf);
        if (n.mHalf == portal.mHalf && !n.mRide && !n.mHazard && !n.mLow && n.mTrapDoor < 0 && AO::BirdPortal::MudokonRunsIn(dx, dy) && !AO::BirdPortal::ScaresDoves(ReliveTypes::eAbe, dx, dy, scale, scale))
        {
            found.push_back({std::abs(n.mX - PortalX(portal)), static_cast<Cell>(i)});
        }
    }
    std::sort(found.begin(), found.end());
    // (both sides of the portal: a Mudokon led past it takes the birds with it, so the way to chant is often from the side he comes from)
    std::vector<Cell> cells;
    for (const bool right : {true, false})
    {
        s32 taken = 0;
        for (const auto& [distance, cell] : found)
        {
            if ((map.Nodes()[static_cast<std::size_t>(cell)].mX >= PortalX(portal)) == right && taken < kChantCellsOffered)
            {
                cells.push_back(cell);
                taken++;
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
bool StandsByPortal(const Bot::Entity& mud, const Bot::Entity& portal)
{
    return mud.mLive && !mud.mGone && AO::BirdPortal::MudokonRunsIn(FP_FromInteger(std::abs(mud.mLiveX - PortalX(portal))), FP_FromInteger(std::abs(mud.mLiveY - portal.mY2)));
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

// The cells off a portal's screen on the side of it the place id says (a side is told from the portal's first chant cell)
std::vector<Cell> OffCellsOnASide(const Bot::NavGraph& map, const Portal& portal, bool left)
{
    std::vector<Cell> cells;
    if (portal.mChantCells.empty())
    {
        return cells;
    }
    const s32 portalX = map.Nodes()[static_cast<std::size_t>(portal.mChantCells[0])].mX;
    for (const Cell cell : portal.mOffCells)
    {
        if ((map.Nodes()[static_cast<std::size_t>(cell)].mX < portalX) == left)
        {
            cells.push_back(cell);
        }
    }
    return cells;
}

bool CanBeBlownUp(Bot::EntityKind kind)
{
    return kind == Bot::EntityKind::eMine || kind == Bot::EntityKind::eUxb;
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

// What he has to throw, what gives it and what it can be thrown at
void View::NoteThrowing(const Bot::World& world)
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
        if (CanBeBlownUp(e.mKind))
        {
            Put(Dead(e.mId).mKey, e.mGone ? 1 : 0);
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
        if (CanBeBlownUp(e.mKind) && !e.mGone)
        {
            mTargets.push_back({e.mId, NumberOfGuid(e.mGuid), e.CentreX(), e.mY2, e.mHalf, false, ThrowFacts::HasObject(e.mGuid)});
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

bool View::BarrierOf(const Bot::NavEdge& edge, s32& switchId, s32& value) const
{
    return mMap.Condition(edge, &switchId, &value);
}

} // namespace BotCore
