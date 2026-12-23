#pragma once

#include "data_conversion/relive_tlvs.hpp"
#include <string>
#include <vector>

void SwitchStates_ClearRange(u16 start, u16 end);
void SwitchStates_Set(u16 idx, s8 value);
s32 SwitchStates_Get(u16 idx);
void SwitchStates_Add(u16 idx, s8 value);

enum class SwitchOp : s16
{
    eSetTrue_0 = 0,
    eSetFalse_1 = 1,
    eToggle_2 = 2,
    eIncrement_3 = 3,
    eDecrement_4 = 4,
};

void SwitchStates_Do_Operation(s16 idx, relive::reliveSwitchOp operation);

// Two scopes of switch, one number each. Level ids 0..255 are cleared by a level change as each game always did (the quirk
// that a few survive one stays: AE ids 0 and 1 are fixed, AO's 236..255 are not cleared). Global ids are never cleared by a
// level change and a save holds them: id 256 + n is global id n. The story's progress is kept in them, and a mod can use
// them for its own (see DATA_DRIVEN.md section 13).
struct SwitchStates final
{
    static constexpr u16 kLevelCount = 256;
    static constexpr u16 kGlobalFirst = 256;
    static constexpr u16 kTotal = 512;
    // What an id is that names no switch (a global switch the game does not declare)
    static constexpr u16 kNoSwitch = 0xFFFF;

    static constexpr u16 kGlobalCount = 256;

    // The mapping of the one number a TLV field or a call has to a scope and an index (the editor shows "Level 12" or "Global 3")
    static constexpr bool IsGlobal(u16 id)
    {
        return id >= kGlobalFirst && id < kTotal;
    }
    static constexpr u16 GlobalId(u16 n)
    {
        return static_cast<u16>(kGlobalFirst + n);
    }
    static constexpr u16 GlobalIndex(u16 id)
    {
        return static_cast<u16>(id - kGlobalFirst);
    }

    s8 mData[256];
    s8 mGlobal[256];
};

// Global switches have names (declared in game_config.json, see DATA_DRIVEN.md section 13): the slot of a name is its place in the
// list, and global id n is 256 + n. Nothing outside this file's functions knows a slot.
void SwitchStates_DeclareGlobals(const std::vector<std::string>& names);
const std::vector<std::string>& SwitchStates_GlobalNames();
// The id of a declared global switch, SwitchStates::kNoSwitch if the game declares none of that name (reading it gives 0, writing it does nothing)
u16 SwitchStates_GlobalId(const std::string& name);

// The switches the original games' story is kept in, by the names the converter declares for them (an engine site that is still code, until the rules
// of game_config.json replace it). Each is kNoSwitch in a game that does not declare it, and then the site never fires.
struct StorySwitch final
{
    // AE: the two trials done
    static u16 Mudanchee();
    static u16 Mudomo();
    // AE: the story Glukkons dealt with
    static u16 VisitedBonewerkz();
    static u16 VisitedBarracks();
    static u16 VisitedFeecoEnder();
    // AO: the two temples done and the Shrykull from the big face
    static u16 Paramonia();
    static u16 Scrabania();
    static u16 ShrykullToGive();
    static u16 GotShrykull();
};

extern SwitchStates gSwitchStates;
