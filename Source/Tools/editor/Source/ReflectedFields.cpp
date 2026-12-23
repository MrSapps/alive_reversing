#include "ReflectedFields.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include "../../relive_lib/data_conversion/EnumSerialization.hpp"
#include <nlohmann/json.hpp>

s32 ReflectedInt::Get() const
{
    switch (mKind)
    {
        case Kind::U16: return *static_cast<u16*>(mPtr);
        case Kind::S16: return *static_cast<s16*>(mPtr);
        case Kind::U32: return static_cast<s32>(*static_cast<u32*>(mPtr));
        case Kind::S32: return *static_cast<s32*>(mPtr);
        case Kind::Switch: return static_cast<SwitchId*>(mPtr)->mName.empty() ? static_cast<SwitchId*>(mPtr)->mId : 0;
    }
    return 0;
}

void ReflectedInt::Set(s32 value) const
{
    switch (mKind)
    {
        case Kind::U16: *static_cast<u16*>(mPtr) = static_cast<u16>(value); break;
        case Kind::S16: *static_cast<s16*>(mPtr) = static_cast<s16>(value); break;
        case Kind::U32: *static_cast<u32*>(mPtr) = static_cast<u32>(value); break;
        case Kind::S32: *static_cast<s32*>(mPtr) = value; break;
        case Kind::Switch:
            static_cast<SwitchId*>(mPtr)->mId = static_cast<u16>(value);
            static_cast<SwitchId*>(mPtr)->mName.clear();
            break;
    }
}

SwitchRef ReflectedInt::Ref() const
{
    if (mKind == Kind::Switch && !static_cast<SwitchId*>(mPtr)->mName.empty())
    {
        return SwitchRef::FromName(static_cast<SwitchId*>(mPtr)->mName);
    }
    return SwitchRef::FromNumber(Get());
}

std::string ReflectedInt::GlobalName() const
{
    return mKind == Kind::Switch ? static_cast<SwitchId*>(mPtr)->mName : std::string();
}

void ReflectedInt::SetGlobalName(const std::string& name) const
{
    if (mKind == Kind::Switch)
    {
        static_cast<SwitchId*>(mPtr)->mName = name;
        static_cast<SwitchId*>(mPtr)->mId = 0;
    }
}

const ReflectedInt* ReflectedFields::Int(const std::string& label) const
{
    for (const ReflectedInt& i : mInts)
    {
        if (i.mName == label)
        {
            return &i;
        }
    }
    return nullptr;
}

std::string ReflectedFields::Enum(const std::string& label) const
{
    const auto it = mEnums.find(label);
    return it == mEnums.end() ? std::string() : it->second;
}

class FieldCollector final : public IReflector
{
public:
    explicit FieldCollector(ReflectedFields& out)
        : mOut(out)
    {
    }

    void Visit(const char*, ReliveTypes&) override {}
#define RELIVE_EDITOR_COLLECT_ENUM(enumName)                                  \
    void Visit(const char* fieldName, enumName& field) override               \
    {                                                                         \
        const nlohmann::json j = field;                                       \
        mOut.mEnums[fieldName] = j.is_string() ? j.get<std::string>() : "";   \
        CollectLevel(fieldName, field);                                       \
    }
    RELIVE_EDITOR_ENUM_FIELD_TYPES(RELIVE_EDITOR_COLLECT_ENUM)
#undef RELIVE_EDITOR_COLLECT_ENUM
    void Visit(const char* n, RGB16& f) override { mOut.mColours[n] = std::to_string(f.r) + "," + std::to_string(f.g) + "," + std::to_string(f.b); }
    void Visit(const char* n, bool& f) override { mOut.mBools[n] = f; }
    void Visit(const char* n, u16& f) override { Add(n, &f, ReflectedInt::Kind::U16); }
    void Visit(const char* n, s16& f) override { Add(n, &f, ReflectedInt::Kind::S16); }
    void Visit(const char* n, u32& f) override { Add(n, &f, ReflectedInt::Kind::U32); }
    void Visit(const char* n, s32& f) override { Add(n, &f, ReflectedInt::Kind::S32); }
    void Visit(const char* n, std::string& f) override { mOut.mStrings[n] = f; }
    void Visit(const char* n, SwitchId& f) override { Add(n, &f, ReflectedInt::Kind::Switch); }
    void Visit(const char* n, std::vector<SwitchId>& f) override
    {
        mOut.mSwitchLists.push_back(n);
        for (SwitchId& id : f)
        {
            Add(n, &id, ReflectedInt::Kind::Switch);
        }
    }
    void Describe(const char*, const char*) override {}
    void Role(const char* n, SwitchRole role, const char* source, const char* note) override { mOut.mRoles[n] = {role, source, note}; }
    void VisitReadOnly(const char*, const std::string&) override {}
    void VisitChoice(const char* n, std::string& f, const std::vector<std::string>&) override { mOut.mStrings[n] = f; }
    void VisitTheme(const char* n, std::string& f, ThemedType) override { mOut.mStrings[n] = f; }

private:
    template <typename T>
    void CollectLevel(const char*, T&)
    {
    }
    void CollectLevel(const char* name, EReliveLevelIds& field)
    {
        mOut.mLevels.push_back({name, &field});
    }
    void Add(const char* name, void* ptr, ReflectedInt::Kind kind)
    {
        ReflectedInt i;
        i.mName = name;
        i.mPtr = ptr;
        i.mKind = kind;
        mOut.mInts.push_back(i);
    }
    ReflectedFields& mOut;
};

ReflectedFields ReflectedFields::Of(MapObjectBase& object)
{
    ReflectedFields out;
    const nlohmann::json type = object.mBaseTlv->mTlvType;
    out.mTlv = type.is_string() ? type.get<std::string>() : std::string();
    FieldCollector collector(out);
    object.Visit(collector);
    return out;
}

ReflectedFields::ReflectedNone ReflectedFields::DefaultOf(const std::string& tlv, const std::string& label)
{
    ReflectedNone out;
    for (auto& [type, funcs] : MapObjectBase::GetEditorFactoryRegistry())
    {
        if (!funcs.mNewFunc)
        {
            continue;
        }
        auto object = funcs.mNewFunc();
        const ReflectedFields f = ReflectedFields::Of(*object);
        if (f.mTlv == tlv)
        {
            if (const ReflectedInt* i = f.Int(label))
            {
                out.mFound = true;
                out.mValue = i->Get();
            }
            return out;
        }
    }
    return out;
}
