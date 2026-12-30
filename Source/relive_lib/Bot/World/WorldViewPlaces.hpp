#pragma once

#include "WorldView.hpp"
#include "../../FixedPoint.hpp"
#include "../../ObjectInit/BirdPortalInit.hpp"

namespace Bot {
struct Entity;
struct ParamiteAt;
} // namespace Bot

// How the view finds the cells of a place from the game's data; each is a test the game itself uses (Abe::LeverUseAt, MudokonListens,
// BirdPortal::MudokonRunsIn and ScaresDoves). May know: Bot::World's entities, Bot::NavGraph. About 140 lines (WorldViewPlaces.cpp).
namespace Bot {
struct Entity;
struct World;
struct AbeState;
enum class EntityKind : u8;
} // namespace Bot

namespace BotCore {

// Where the game puts a bird portal, and the floor it finds under it (BirdPortal::mXPos and mHitY)
struct PortalSpot final
{
    s32 mX = 0;
    s32 mY = 0;
};
PortalSpot SpotOf(const Bot::NavGraph& map, const Placement::Rect& tlv, bool half);
PortalSpot SpotOfPortal(const Bot::NavGraph& map, const Bot::Entity& portal);
FP ScaleOf(bool half);
bool Inside(const Bot::Entity& thing, const Bot::NavNode& node); // he stands in its rectangle there
const Bot::Entity* EntityOf(const Bot::World& world, Bot::EntityKind kind, u32 id);
bool Follows(const Bot::Entity& mud);
bool StandsByPortal(const Bot::NavGraph& map, const Bot::Entity& mud, const Bot::Entity& portal);
bool BirdsThere(const Bot::World& world, const Bot::AbeState& abe, const Bot::Entity& portal);
std::vector<Cell> TakesFrom(const Bot::NavGraph& map, const Bot::Entity& portal);
std::vector<Lever::Stand> LeverStands(const Bot::NavGraph& map, const Bot::Entity& lever);
std::vector<Lever::Stand> SpiritLockStands(const Bot::NavGraph& map, const Bot::Entity& lock);
std::vector<Cell> CellsOfScreen(const Bot::NavGraph& map, s32 camera, bool onHisFeet = false);
std::vector<Lever::Stand> OnTheScreenOf(const Bot::NavGraph& map, const Bot::Entity& thing); // every cell of its screen
// (with where that kennel is: Lever::mKennelX)
Cell HunterAt(const Bot::World& world, const Bot::NavGraph& map, u32 id); // (WorldViewHunters.cpp)
void KeepToTheSideOfItsKennel(const Bot::World& world, const Bot::NavGraph& map, Lever& lever);
std::vector<u32> HangingOn(const Bot::World& world, const Bot::NavGraph& map, s32 switchId);
// A Paramite he can take that hangs in its web, the game's object or not made yet: the floor it comes down on and the switch that brings it (WorldViewBeast.cpp)
void NoteItsWeb(const Bot::NavGraph& map, const Bot::Entity& e, const Bot::ParamiteAt* now, Hunter& hunter);
Cell CellNear(const Bot::NavGraph& map, s32 x, s32 y, bool half); // the cell a creature is in, else the nearest of its level on its screen (WorldViewHunters.cpp)
Cell StartsOn(const Bot::NavGraph& map, const Bot::Entity& slig); // the cell a Slig that is not made yet will stand in (WorldViewAir.cpp)
Facts FollowsBy(const Bot::World& world, s32 input); // (WorldViewSingers.cpp)
void AddWhatItTurnsToo(const Bot::World& world, const Bot::NavGraph& map, s32 switchId, Lever& lever); // (WorldViewSingers.cpp)
std::vector<Cell> HelloCells(const Bot::NavGraph& map, const Bot::World& world, const Bot::Entity& mud);
std::vector<Cell> ChantCells(const Bot::NavGraph& map, const Bot::Entity& portal, bool far);
std::vector<Cell> OffScreenCells(const Bot::NavGraph& map, const Bot::Entity& portal);
std::vector<Cell> CellsOfAnExit(const Bot::NavGraph& map, std::size_t index); // (WorldViewExits.cpp)
std::vector<Cell> OffCellsOnASide(const Bot::NavGraph& map, const Portal& portal, bool left);

// What a blast does away with for good, besides a Slig: a mine, a UXB, the claw that watches for a chant (the game deletes its TLV:
// SecurityClaw::VTakeDamage; the other orb, SecurityOrb, is made again with its screen and is no target)
bool CanBeBlownUp(const Bot::Entity& thing);
bool IsOrb(const Bot::Entity& thing);
bool OrbGone(const Bot::World& world, const Bot::AbeState& abe, const Bot::Entity& orb); // now: blown up, and he has not left its screen

// The first edge of a way that goes down a lift's shaft past the stop he has ridden that lift to before (-1: none)
s32 FallsWhereHeRodeTo(const Bot::NavGraph& map, const std::vector<s32>& edges);

} // namespace BotCore
