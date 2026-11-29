#pragma once

#include <string>
#include <vector>

// What the game does with a switch field of a TLV (derived from the engine code, one line each in SwitchRolesTable.inc; see SWITCH_ROLES.md for the source lines and what is unclear)
enum class SwitchRole
{
    Reads,   // the object reads the switch (an input)
    Writes,  // it sets it (an output)
    Both,    // it does both on the same id
    NotAnId, // named like a switch, but a value, a flag or a pairing number
    Unused,  // the TLV has the field but the object never reads it
};

struct SwitchRoleEntry final
{
    const char* mTlv;    // the TLV's json name ("lever")
    const char* mLabel;  // the field's label as the property panel shows it
    SwitchRole mRole;
    const char* mSource; // where in the engine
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
