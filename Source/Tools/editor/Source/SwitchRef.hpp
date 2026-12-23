#pragma once

#include "../../relive_lib/Types.hpp"
#include <string>

// A switch id. Today a number (the level's own switches, 0..255 in the game: ids 0 and 1 are "no switch", see SWITCH_ROLES.md); another agent adds named global switches that are never cleared, so a field will
// later hold a number or a name. Everything in the editor that talks about a switch uses this type (not an int), so a name fits without changing the links, the panel or the labels.
class SwitchRef final
{
public:
    SwitchRef() = default;
    static SwitchRef FromNumber(s32 number)
    {
        SwitchRef id;
        id.mNumber = number;
        return id;
    }
    static SwitchRef FromName(std::string name)
    {
        SwitchRef id;
        id.mName = std::move(name);
        return id;
    }

    bool IsName() const
    {
        return !mName.empty();
    }
    s32 Number() const
    {
        return mNumber;
    }
    const std::string& Name() const
    {
        return mName;
    }
    // Ids 0 and 1 are always off and always on (SwitchStates.cpp): no switch, never linked. A name is always an id.
    bool IsNone() const
    {
        return !IsName() && (mNumber < 2 || mNumber > 255);
    }
    // A numbered switch of the level can be linked across the path; a named global one cannot be drawn across levels (it gets a badge on the object)
    bool IsGlobal() const
    {
        return IsName();
    }
    std::string ToString() const
    {
        return IsName() ? mName : std::to_string(mNumber);
    }
    bool operator==(const SwitchRef& rhs) const
    {
        return mNumber == rhs.mNumber && mName == rhs.mName;
    }
    bool operator!=(const SwitchRef& rhs) const
    {
        return !(*this == rhs);
    }
    bool operator<(const SwitchRef& rhs) const
    {
        return mName != rhs.mName ? mName < rhs.mName : mNumber < rhs.mNumber;
    }

private:
    s32 mNumber = 0;
    std::string mName;
};
