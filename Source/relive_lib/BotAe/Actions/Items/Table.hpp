#pragma once

#include "../Action.hpp"
#include <memory>

// What the actions of Actions/Items/ can do in the world as it is: one line for each action file, and one call for each in Table.cpp.
namespace BotAe {

// The pick-up of the rock lying on `rock`: crouched over it, or (a rock under a low ceiling) from the cell beside it
std::unique_ptr<Action> MakePickUp(const WorldView& world, Cell rock);
void FindPickUp(const WorldView& world, PossibleActions& actions);
void FindRollBall(const WorldView& world, PossibleActions& actions);
// The actions that only the planner's old steps make (their offers live in the giant builders): one maker each
std::unique_ptr<Action> MakeKnockSack(u32 sack, Cell throwFrom, s32 throwKind);
std::unique_ptr<Action> MakeGrenadeOrb(u32 orb, Cell planFrom);
// The task is one that throws a grenade to go off by an orb (he flees from nothing meanwhile)
bool IsThrowingAGrenadeByAnOrb(const Task* task);

void FindItemActions(const WorldView& world, PossibleActions& actions);

} // namespace BotAe
