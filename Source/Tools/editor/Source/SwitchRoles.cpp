#include "SwitchRoles.hpp"
#include "ReflectedFields.hpp"
#include <algorithm>
#include <cctype>
#include <string>
#include <unordered_map>

// The roles are attributes of the fields in the reflection (IReflector::Role in EditorMapObjects.cpp), collected from every object type once
const std::vector<SwitchRoleEntry>& SwitchRoles::All()
{
    static const std::vector<SwitchRoleEntry> table = []
    {
        std::vector<SwitchRoleEntry> out;
        for (auto& [type, funcs] : MapObjectBase::GetEditorFactoryRegistry())
        {
            if (!funcs.mNewFunc)
            {
                continue;
            }
            auto object = funcs.mNewFunc();
            const ReflectedFields f = ReflectedFields::Of(*object);
            for (const auto& [label, role] : f.mRoles)
            {
                SwitchRoleEntry e;
                e.mTlv = f.mTlv;
                e.mLabel = label;
                e.mRole = role.mRole;
                e.mSource = role.mSource;
                e.mNote = role.mNote;
                out.push_back(std::move(e));
            }
        }
        return out;
    }();
    return table;
}

const SwitchRoleEntry* SwitchRoles::Find(const std::string& tlv, const std::string& label)
{
    static const std::unordered_map<std::string, const SwitchRoleEntry*> index = []
    {
        std::unordered_map<std::string, const SwitchRoleEntry*> m;
        for (const SwitchRoleEntry& e : All())
        {
            m[e.mTlv + "|" + e.mLabel] = &e;
        }
        return m;
    }();
    const auto it = index.find(tlv + "|" + label);
    return it == index.end() ? nullptr : it->second;
}

bool SwitchRoles::LooksLikeSwitchField(const std::string& label)
{
    std::string lower = label;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return lower.find("switch") != std::string::npos;
}

const char* SwitchRoles::Name(SwitchRole r)
{
    switch (r)
    {
        case SwitchRole::Reads: return "reads";
        case SwitchRole::Writes: return "writes";
        case SwitchRole::Both: return "both";
        case SwitchRole::NotAnId: return "not an id";
        case SwitchRole::Unused: return "unused";
    }
    return "";
}

std::string SwitchRoles::GameSetId(int id)
{
    // SWITCH_ROLES.md, "Ids the game uses itself"
    switch (id)
    {
        case 100: return "set by the Brewery ender (work wheel, game ender controller)";
        case 120: return "AO: read by the Slig, set by the original level's data";
        case 236: return "AO: set by the one shot id setter";
        case 70: return "AO: the gas countdown's stop id";
        case 250:
        case 251:
        case 253:
        case 254:
        case 255: return "set by the game for the ender doors (visited levels)";
        default: return std::string();
    }
}
