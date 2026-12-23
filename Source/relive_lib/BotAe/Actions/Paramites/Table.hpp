#pragma once

#include "../Action.hpp"
#include <memory>

// What the actions of Actions/Paramites/ can do in the world as it is: one line for each action file, and one call for each in Table.cpp.
namespace BotAe {

// The action that only the planner's old step makes (its offer lives in the giant ParamiteOffers)
std::unique_ptr<Action> MakeMeatDash(Cell throwFrom, s32 hoistUp, u32 throwKind);

void FindParamiteActions(const WorldView& world, PossibleActions& actions);


// The planner knows the corner and where the meat lands in it: it says the cell, the way he faces, the kind of throw and the side of
// the corner; this makes the action for it
std::unique_ptr<Action> MakeMeatCorner(u32 paramite, Cell standAt, bool faceLeft, s32 throwKind, s32 side);

} // namespace BotAe
