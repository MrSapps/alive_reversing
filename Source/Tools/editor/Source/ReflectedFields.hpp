#pragma once

#include "../../relive_lib/Types.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include <map>
#include <string>
#include <vector>

class MapObjectBase;

// What an object's property reflection (MapObjectBase::Visit) says, read once: its integer fields (with where they are, so one can be written), its enum fields as the strings the file has, and its
// strings. Used by the switch links and the door targets, which need to know "which fields of this object are switches, doors, wells" without a copy of each TLV's layout.
struct ReflectedInt final
{
    enum class Kind { U16, S16, U32, S32 };
    std::string mName;
    void* mPtr = nullptr;
    Kind mKind = Kind::S32;

    s32 Get() const;
    void Set(s32 value) const;
};

struct ReflectedFields final
{
    std::string mTlv; // the TLV's json name
    std::vector<ReflectedInt> mInts;
    std::map<std::string, std::string> mEnums; // enum field label -> the string the file has
    std::map<std::string, std::string> mStrings;
    std::map<std::string, bool> mBools;
    std::map<std::string, std::string> mColours;
    struct RoleInfo final
    {
        SwitchRole mRole = SwitchRole::Reads;
        std::string mSource;
        std::string mNote;
    };
    std::map<std::string, RoleInfo> mRoles; // by label: the switch fields

    const ReflectedInt* Int(const std::string& label) const;
    std::string Enum(const std::string& label) const;

    static ReflectedFields Of(MapObjectBase& object);

    // What a new object of a TLV type has in an integer field (the editor's own default: 0, or 1 for a hub id)
    struct ReflectedNone final
    {
        bool mFound = false;
        s32 mValue = 0;
    };
    static ReflectedNone DefaultOf(const std::string& tlv, const std::string& label);
};
