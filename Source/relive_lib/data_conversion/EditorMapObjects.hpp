#pragma once

#include "relive_tlvs.hpp"
#include "EditorEnumFieldTypes.hpp"
#include "../Collisions.hpp"
#include <nlohmann/json_fwd.hpp>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

// The concrete editor map object types (one per TLV) and their json (de)serialization live in
// EditorMapObjects.cpp - they are only ever used through MapObjectBase and the factory registry, and
// instantiating them in every editor TU dominated the editor's build time.

enum class ThemedType;

// What the game does with a switch field of a TLV (derived from the engine code; see SWITCH_ROLES.md for the source lines and what is unclear)
enum class SwitchRole
{
    Reads,   // the object reads the switch (an input)
    Writes,  // it sets it (an output)
    Both,    // it does both on the same id
    NotAnId, // named like a switch, but a value, a flag or a pairing number
    Unused,  // the TLV has the field but the object never reads it
};

class IReflector
{
public:
    virtual ~IReflector() { }

    virtual void Visit(const char* fieldName, ReliveTypes& field) = 0;
#define RELIVE_EDITOR_DECLARE_ENUM_VISIT(enumName) virtual void Visit(const char* fieldName, enumName& field) = 0;
    RELIVE_EDITOR_ENUM_FIELD_TYPES(RELIVE_EDITOR_DECLARE_ENUM_VISIT)
#undef RELIVE_EDITOR_DECLARE_ENUM_VISIT

    virtual void Visit(const char* fieldName, RGB16& field) = 0;

    virtual void Visit(const char* fieldName, bool& field) = 0;

    virtual void Visit(const char* fieldName, u16& field) = 0;
    virtual void Visit(const char* fieldName, s16& field) = 0;

    virtual void Visit(const char* fieldName, u32& field) = 0;
    virtual void Visit(const char* fieldName, s32& field) = 0;

    virtual void Visit(const char* fieldName, std::string& field) = 0;
    // A switch field that takes a level switch number or the name of a global switch (SwitchId), and a list of them. Every TLV field of the type is reflected through these: nothing else to write when a
    // field's type changes to SwitchId.
    virtual void Visit(const char* fieldName, SwitchId& field) = 0;
    virtual void Visit(const char* fieldName, std::vector<SwitchId>& field) = 0;
    // A string chosen from the themes the data has for a type (a drop-down in the editor; the file is the same string)
    // What the field just visited does (its tooltip)
    virtual void Describe(const char* fieldName, const char* text) = 0;
    // The game never reads this field for this object as it is set now (another field decides): greyed in the panel with the reason, the value kept
    virtual void NotUsed(const char* /*fieldName*/, const char* /*reason*/) {}
    // What the game does with the switch field just visited (an attribute of the field): the links, the Switches panel and SWITCH_ROLES.md are made from it. `source`: where in the engine, `note`: what it means
    virtual void Role(const char* fieldName, SwitchRole role, const char* source, const char* note) = 0;
    // A fact shown but not editable
    virtual void VisitReadOnly(const char* fieldName, const std::string& text) = 0;
    // A string chosen from a fixed list (a drop-down; the file has the string)
    virtual void VisitChoice(const char* fieldName, std::string& field, const std::vector<std::string>& choices) = 0;
    virtual void VisitTheme(const char* fieldName, std::string& field, ThemedType type) = 0;
};

// TODO: Move back to the editor src
class MapObjectBase
{
public:
    // Given some json make a derived MapObjectBase type
    using TEditorDeserializeFunc = std::function<std::unique_ptr<MapObjectBase>(const nlohmann::json&)>;
    using TEditorNewFunc = std::function<std::unique_ptr<MapObjectBase>()>;

    struct FactoryFuncs final
    {
        TEditorDeserializeFunc mDeserializeFunc = nullptr;
        TEditorNewFunc mNewFunc = nullptr;
    };

    static std::map<ReliveTypes, FactoryFuncs>& GetEditorFactoryRegistry();

    virtual void DoNotInheritFromSMapObjectBaseDirectlyButFromMapObjectBaseInterfaceInstead() = 0;

    explicit MapObjectBase(relive::Path_TLV* pTlv)
     : mBaseTlv(pTlv)
    {

    }

    virtual ~MapObjectBase() { }

    relive::Path_TLV* mBaseTlv = nullptr;

    void SetXPos(s32 xpos)
    {
        mBaseTlv->mTopLeftX = static_cast<s16>(xpos);
    }

    void SetYPos(s32 ypos)
    {
        mBaseTlv->mTopLeftY = static_cast<s16>(ypos);
    }

    void SetWidth(s32 width)
    {
        mBaseTlv->mBottomRightX = static_cast<s16>(width);
    }

    void SetHeight(s32 height)
    {
        mBaseTlv->mBottomRightY = static_cast<s16>(height);
    }

    s32 XPos() const
    {
        return mBaseTlv->mTopLeftX;
    }

    s32 YPos() const
    {
        return mBaseTlv->mTopLeftY;
    }

    s32 Width() const
    {
        return mBaseTlv->Width();
    }

    s32 Height() const
    {
        return mBaseTlv->Height();
    }

    virtual void Visit(IReflector& r)
    {
        r.Visit("Type", mBaseTlv->mTlvType);
        r.Visit("xpos", mBaseTlv->mTopLeftX);
        r.Visit("ypos", mBaseTlv->mTopLeftY);
        r.Visit("width", mBaseTlv->mBottomRightX);
        r.Visit("height", mBaseTlv->mBottomRightY);
    }

    virtual std::string GetIconPath() const
    {
        return "";
    }

    // A position the object keeps of its own besides its rectangle (where its picture is drawn: a security door's X and Y, a motion detector's device), false if it has none. The values are
    // as the TLV holds them; one of 0 (AE) means "use the middle of the rectangle" and is not a place.
    virtual bool OwnPosition(int& /*x*/, int& /*y*/) const
    {
        return false;
    }
    virtual void SetOwnPosition(int /*x*/, int /*y*/)
    {
    }
    // The rectangle moved by (dx, dy): the own position goes with it, so the picture keeps its place against the rectangle (a value that is no place stays)
    virtual void TranslateOwnPosition(int /*dx*/, int /*dy*/)
    {
    }
    // Where the own position is by default against the rectangle: what the originals have (the middle of the rectangle, 36 above its bottom: the median of the security doors of AE)
    virtual void DefaultOwnPosition(int& /*x*/, int& /*y*/) const
    {
    }

    virtual std::unique_ptr<MapObjectBase> Clone() const = 0;

    // Copies the values of rhs (which must be the same concrete type) into this object, keeping
    // this object's identity and its mBaseTlv pointer. Restoring an old state this way keeps
    // every pointer to the object (its handle) valid.
    virtual void AssignFrom(const MapObjectBase& rhs) = 0;
    virtual nlohmann::json SerializeObject() = 0;
};
