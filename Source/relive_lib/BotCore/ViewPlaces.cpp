#include "ViewPlaces.hpp"
#include "Line.hpp"
#include "../Bot/GameView.hpp"
#include "../Bot/World.hpp"
#include "../../AliveLibAO/Abe.hpp"
#include "../../AliveLibAO/BirdPortal.hpp"
#include "../../AliveLibAO/Math.hpp"
#include "../../AliveLibAO/MudokonListens.hpp"
#include "../Grid.hpp"
#include "../Collisions.hpp"
#include "../ObjectInit/BirdPortalInit.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>

namespace BotCore {


// Where each thing of the path is reached from, by the game's own tests (see View.hpp: no cell is picked, the game refuses what does not work)
static const s32 kChantCellsOffered = 4; // search: the nearest cells of each side keep the offers few; the game refuses what does not open it

static const s32 kAboveFloor = 5; // search: lifts a point off the floor line so the map finds the camera it is in

// Where the game puts the portal and the floor it finds for it: its own placement (BirdPortalInit: a ray through the TLV) on the path's own lines.
// Where the ray meets no line (a table world has none) the floor is the TLV's bottom.
PortalSpot SpotOf(const Bot::NavGraph& map, const Placement::Rect& tlv, bool half)
{
    std::vector<PathLine> lines;
    for (const Bot::NavLine& l : map.Input().mLines)
    {
        // (only those the ray can meet)
        if (std::max(l.mX1, l.mX2) < tlv.mX || std::min(l.mX1, l.mX2) > tlv.mX + tlv.mW)
        {
            continue;
        }
        PathLine line;
        line.mRect = {static_cast<s16>(l.mX1), static_cast<s16>(l.mY1), static_cast<s16>(l.mX2), static_cast<s16>(l.mY2)};
        line.mLineType = static_cast<eLineTypes>(l.mType);
        lines.push_back(line);
    }
    const BirdPortalInit::Result at = BirdPortalInit::Run(Placement::Game::eAo, tlv, half, CollisionLineView{lines.data(), static_cast<s32>(lines.size())});
    return {FP_GetExponent(FP_FromRaw(at.mXRaw)), at.mFound ? FP_GetExponent(FP_FromRaw(at.mHitYRaw)) : tlv.mY + tlv.mH};
}

PortalSpot SpotOfPortal(const Bot::NavGraph& map, const Bot::Entity& portal)
{
    return SpotOf(map, {portal.mX1, portal.mY1, portal.mX2 - portal.mX1, portal.mY2 - portal.mY1}, portal.mHalf);
}

static s32 CameraAt(const Bot::NavGraph& map, s32 x, s32 y)
{
    return map.CameraOf(x, y - kAboveFloor);
}

FP ScaleOf(bool half)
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

// Whether he can chant a portal open from the cell: he stands there, on its screen, and its doves do not mind him (BirdPortal::ScaresDoves)
static bool ChantsFrom(const Bot::NavGraph& map, const Bot::NavNode& n, const PortalSpot& spot, bool half)
{
    const FP dx = FP_FromInteger(std::abs(n.mX - spot.mX));
    const FP dy = FP_FromInteger(std::abs(n.mY - spot.mY));
    return !n.mRide && !n.mHazard && !n.mLow && n.mTrapDoor < 0 && CameraAt(map, n.mX, n.mY) == CameraAt(map, spot.mX, spot.mY) &&
           !AO::BirdPortal::ScaresDoves(ReliveTypes::eAbe, dx, dy, ScaleOf(n.mHalf), ScaleOf(half));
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

// The cells off a portal's screen on the side of it the place id says 
std::vector<Cell> OffCellsOnASide(const Bot::NavGraph& map, const Portal& portal, bool left)
{
    std::vector<Cell> cells;
    for (const Cell cell : portal.mOffCells)
    {
        if ((map.Nodes()[static_cast<std::size_t>(cell)].mX < portal.mX) == left)
        {
            cells.push_back(cell);
        }
    }
    return cells;
}

bool View::BarrierOf(const Bot::NavEdge& edge, s32& switchId, s32& value) const
{
    return mMap.Condition(edge, &switchId, &value);
}

} // namespace BotCore
