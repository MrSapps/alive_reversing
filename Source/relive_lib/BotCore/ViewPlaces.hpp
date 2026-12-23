#pragma once

#include "View.hpp"
#include "../FixedPoint.hpp"
#include "../ObjectInit/BirdPortalInit.hpp"

// How the view finds the cells of a place from the game's data; each is a test the game itself uses (Abe::LeverUseAt, MudokonListens,
// BirdPortal::MudokonRunsIn and ScaresDoves). May know: Bot::World's entities, Bot::NavGraph. About 140 lines (ViewPlaces.cpp).
namespace Bot {
struct Entity;
enum class EntityKind : u8;
struct World;
struct AbeState;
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
bool Follows(const Bot::Entity& mud);
bool StandsByPortal(const Bot::NavGraph& map, const Bot::Entity& mud, const Bot::Entity& portal);
bool WorksByPortal(const Bot::NavGraph& map, const Bot::Entity& mud, const Bot::Entity& portal);
bool BirdsThere(const Bot::World& world, const Bot::AbeState& abe, const Bot::Entity& portal);
std::vector<Lever::Stand> LeverStands(const Bot::NavGraph& map, const Bot::Entity& lever);
std::vector<u32> HangingOn(const Bot::World& world, const Bot::NavGraph& map, s32 switchId);
std::vector<Cell> HelloCells(const Bot::NavGraph& map, const Bot::World& world, const Bot::Entity& mud);
std::vector<Cell> ChantCells(const Bot::NavGraph& map, const Bot::Entity& portal, bool far);
std::vector<Cell> OffScreenCells(const Bot::NavGraph& map, const Bot::Entity& portal);
std::vector<Cell> OffCellsOnASide(const Bot::NavGraph& map, const Portal& portal, bool left);

// The kinds a throw does away with, besides a Slig (the game's own: they are GetCanExplode things or take an explosion's damage)
bool CanBeBlownUp(Bot::EntityKind kind);

} // namespace BotCore
