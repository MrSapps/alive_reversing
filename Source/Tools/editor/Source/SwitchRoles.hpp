#pragma once

#include <string>
#include <vector>

#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"

struct SwitchRoleEntry final
{
    std::string mTlv;    // the TLV's json name ("lever")
    std::string mLabel;  // the field's label as the property panel shows it
    SwitchRole mRole = SwitchRole::Reads;
    std::string mSource; // where in the engine
    std::string mNote;
};

class SwitchRoles final
{
public:
    static const std::vector<SwitchRoleEntry>& All();
    // nullptr if the field has no row
    static const SwitchRoleEntry* Find(const std::string& tlv, const std::string& label);
    // A field the completeness test looks at: its label has "switch" in it
    static bool LooksLikeSwitchField(const std::string& label);
    static bool Reads(SwitchRole r)
    {
        return r == SwitchRole::Reads || r == SwitchRole::Both;
    }
    static bool Writes(SwitchRole r)
    {
        return r == SwitchRole::Writes || r == SwitchRole::Both;
    }
    static const char* Name(SwitchRole r);
    // An id the game sets or reads itself (not set by a TLV): no warning when it has readers and no writer. Text says what, empty if the id is not one.
    static std::string GameSetId(int id);
};
