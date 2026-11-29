#pragma once

#include "Types.hpp"
#include <string>

// A switch field of a TLV that can name a global switch: a number is a switch id (a level switch, as every TLV switch field is), a string is the name of a
// global switch the game declares (game_config.json). In a path json it is the number or the string. The name is kept as written, so a tool that does not
// know the game's switches (the editor) writes it back as it read it. See Source/Tools/editor/DATA_DRIVEN.md section 13.
struct SwitchId final
{
    u16 mId = 0;
    std::string mName;

    bool IsSet() const
    {
        return mId != 0 || !mName.empty();
    }

    // The switch id to read or write: the id, or the global switch's id (SwitchStates::kNoSwitch if the game does not declare the name)
    u16 Resolve() const;
};
