// Every field a TLV serializes is shown (and so editable) in the property panel, or is on the list below with the reason it is not. A field that is in the data but cannot be seen or edited is a bug for
// a modder. How it is found: each serialized key of a default object is changed in the json, the object is read back, and the reflection of the two objects is compared: if nothing the panel shows differs,
// the key is not reflected.

#include "ReflectedFields.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include "../../relive_lib/data_conversion/EnumSerialization.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <set>

namespace
{
    // "tlv_type/key" -> why the panel does not show it
    const std::map<std::string, std::string> kNotShown = {
    };

    bool SameReflection(const ReflectedFields& a, const ReflectedFields& b)
    {
        if (a.mEnums != b.mEnums || a.mStrings != b.mStrings || a.mBools != b.mBools || a.mColours != b.mColours || a.mInts.size() != b.mInts.size())
        {
            return false;
        }
        for (size_t i = 0; i < a.mInts.size(); ++i)
        {
            if (a.mInts[i].mName != b.mInts[i].mName || a.mInts[i].Get() != b.mInts[i].Get() || a.mInts[i].GlobalName() != b.mInts[i].GlobalName())
            {
                return false;
            }
        }
        return true;
    }
} // namespace

TEST(ReflectionCoverage, EverySerializedFieldOfEveryTlvIsShownOrOnTheListWithAReason)
{
    std::vector<std::string> unreflected;
    std::vector<std::string> unprobed;
    for (auto& [type, funcs] : MapObjectBase::GetEditorFactoryRegistry())
    {
        if (!funcs.mNewFunc || !funcs.mDeserializeFunc)
        {
            continue;
        }
        auto fresh = funcs.mNewFunc();
        const nlohmann::json base = fresh->SerializeObject();
        const std::string tlv = base.value("tlv_type", std::string());
        const ReflectedFields before = ReflectedFields::Of(*fresh);
        for (auto it = base.begin(); it != base.end(); ++it)
        {
            const std::string key = it.key();
            if (key == "base" || key == "tlv_type")
            {
                continue;
            }
            // Variants of the value; the first that reads back as a different object decides
            std::vector<nlohmann::json> variants;
            const nlohmann::json& v = it.value();
            if (v.is_boolean())
            {
                variants.push_back(!v.get<bool>());
            }
            else if (v.is_number_integer())
            {
                variants.push_back(v.get<long long>() + 1);
                variants.push_back(v.get<long long>() + 3);
            }
            else if (v.is_string())
            {
                for (const char* s : {"none", "left", "right", "full", "half", "default", "any", "both", "a", "b", "set_true", "toggle", "mines", "barracks", "one", "two"})
                {
                    if (v.get<std::string>() != s)
                    {
                        variants.push_back(std::string(s));
                    }
                }
                variants.push_back(v.get<std::string>() + "x");
            }
            else if (v.is_object() || v.is_array())
            {
                // a list of switches grows by one (a number, then a name); a colour ({r,g,b}): each member is tried
                if (v.is_array())
                {
                    variants.push_back(nlohmann::json::array({5}));
                    variants.push_back(nlohmann::json::array({"zz"}));
                }
                if (v.is_object())
                {
                    for (auto m = v.begin(); m != v.end(); ++m)
                    {
                        if (m.value().is_number_integer())
                        {
                            nlohmann::json w = v;
                            w[m.key()] = m.value().get<long long>() + 1;
                            variants.push_back(w);
                        }
                    }
                }
            }
            bool probed = false;
            bool reflected = false;
            for (const nlohmann::json& variant : variants)
            {
                nlohmann::json changed = base;
                changed[key] = variant;
                try
                {
                    auto other = funcs.mDeserializeFunc(changed);
                    probed = true;
                    if (!SameReflection(before, ReflectedFields::Of(*other)))
                    {
                        reflected = true;
                        break;
                    }
                }
                catch (...)
                {
                }
            }
            const std::string id = tlv + "/" + key;
            // A string that names an enum value the reflection cannot be told apart by trying other strings (an unknown name reads back as the first value): it is shown if some enum or string field of
            // the object has this very value
            if (!reflected && v.is_string())
            {
                for (const auto* map : {&before.mEnums, &before.mStrings})
                {
                    for (const auto& [label, value] : *map)
                    {
                        reflected = reflected || value == v.get<std::string>();
                    }
                }
                probed = true;
            }
            if (!probed)
            {
                unprobed.push_back(id);
            }
            else if (!reflected && !kNotShown.count(id))
            {
                unreflected.push_back(id);
            }
        }
    }
    for (const std::string& u : unreflected)
    {
        ADD_FAILURE() << "serialized but not shown in the property panel (add it to the object's Visit, or to kNotShown with a reason): " << u;
    }
    for (const std::string& u : unprobed)
    {
        ADD_FAILURE() << "could not be probed: " << u;
    }
    EXPECT_TRUE(unreflected.empty() && unprobed.empty());
}
