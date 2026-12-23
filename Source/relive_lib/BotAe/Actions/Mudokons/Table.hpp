#pragma once

#include "../Action.hpp"

// What the actions of Actions/Mudokons/ can do in the world as it is: one line for each action file, and one call for each in Table.cpp.
namespace BotAe {

// With the bees after him to the cell `cell` past the beast that eats the honey `honey`
std::unique_ptr<Action> MakeLeadBees(const WorldView& world, u32 honey, Cell cell);

// Where the Mudokon that is to pull a lever stands against it
enum class LeverPlace : u8
{
    eOnTheFloor,    // on its floor, by the lever
    eInACage,       // in a cage with its lever: told to follow him up to the bars first
    eUnderItsLedge, // told from the floor under its ledge
};

// The planner picks the cell and the place; these make the action for it
std::unique_ptr<Action> MakeHealRing(u32 giver, Cell standAt, s32 framesStanding);
std::unique_ptr<Action> MakeMudLever(u32 mud, u32 lever, LeverPlace place);

// Chanted from the cell `cell` until he is himself again: as the Shrykull, or with the ring's power
std::unique_ptr<Action> MakeChant(Cell cell, Power power);

// A Mudokon that listens for a code (a ring Mudokon): its hello, and the code said back, from the cell `standAt`
std::unique_ptr<Action> MakeRingMud(u32 mud, Cell standAt);

void FindHealRing(const WorldView& world, PossibleActions& actions);
void FindMudLever(const WorldView& world, PossibleActions& actions);
void FindMudokonActions(const WorldView& world, PossibleActions& actions);

} // namespace BotAe
