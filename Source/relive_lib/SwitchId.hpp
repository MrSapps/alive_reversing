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

    SwitchId() = default;

    // A level switch by number (a number in the path json). A negative s16 of the old fields becomes the same u16 the switch states take (0xFFFF = kNoSwitch)
    SwitchId(s32 id)
        : mId(static_cast<u16>(id))
    {
    }

    // Reads like the number it was before it could be a name: every use that took the s16 or u16 field takes the resolved id (a global's name is looked up
    // each time, a number is just the number)
    operator u16() const
    {
        return Resolve();
    }

    bool IsSet() const
    {
        return mId != 0 || !mName.empty();
    }

    // The switch id to read or write: the id, or the global switch's id (SwitchStates::kNoSwitch if the game does not declare the name)
    u16 Resolve() const;
};
