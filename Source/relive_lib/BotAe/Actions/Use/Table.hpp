#pragma once

#include "../Action.hpp"
#include <memory>

// What the actions of Actions/Use/ can do in the world as it is: one line for each action file, and one call for each in Table.cpp.
namespace BotAe {

// Made one by one where the planner knows what it wants (its step has the cell)
std::unique_ptr<Action> MakeStepAside(Cell cell);
// The zone of switch `switchId`, from `cell`: walked into, or (where it sets Slogs on him) run through
std::unique_ptr<Action> MakeSwitchZone(const WorldView& world, s32 switchId, Cell cell);

void FindPullLever(const WorldView& world, PossibleActions& actions);
void FindReadStone(const WorldView& world, PossibleActions& actions);
void FindLiftCallByWheel(const WorldView& world, PossibleActions& actions);
void FindLiftCallByLever(const WorldView& world, PossibleActions& actions);
void FindSwitchZone(const WorldView& world, PossibleActions& actions);
void FindPassword(const WorldView& world, PossibleActions& actions);
void FindBells(const WorldView& world, PossibleActions& actions);
// The planner picks the cell he does it from; these make the action for it
std::unique_ptr<Action> MakePassword(u32 sentry, Cell standAt);
std::unique_ptr<Action> MakeBells(u32 lock, Cell standAt);

// The action that only the planner's old step makes (its offer lives in the giant UseThingOffers)
std::unique_ptr<Action> MakeInvisAgain(Cell trapCell);

void FindUseActions(const WorldView& world, PossibleActions& actions);

} // namespace BotAe
