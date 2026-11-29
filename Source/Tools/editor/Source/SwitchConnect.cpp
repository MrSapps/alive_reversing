#include "SwitchConnect.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include <algorithm>

std::string SwitchConnect::NameOf(const MapObjectBase* object)
{
    std::string name = ReflectedFields::Of(*const_cast<MapObjectBase*>(object)).mTlv;
    bool up = true;
    for (char& c : name)
    {
        if (c == '_')
        {
            c = ' ';
            up = true;
        }
        else if (up)
        {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            up = false;
        }
    }
    return name;
}

static std::vector<std::string> Fields(const SwitchGraph& g, const MapObjectBase* object, SwitchRole role)
{
    std::vector<std::string> out;
    for (const SwitchEndpoint* e : g.EndpointsOf(object))
    {
        if (e->mRole == role && std::find(out.begin(), out.end(), e->mField) == out.end())
        {
            out.push_back(e->mField);
        }
    }
    return out;
}

std::vector<std::string> SwitchConnect::WriterFields(const SwitchGraph& g, const MapObjectBase* object)
{
    return Fields(g, object, SwitchRole::Writes);
}

std::vector<std::string> SwitchConnect::ReaderFields(const SwitchGraph& g, const MapObjectBase* object)
{
    return Fields(g, object, SwitchRole::Reads);
}

static const SwitchEndpoint* Pick(const SwitchGraph& g, const MapObjectBase* object, SwitchRole role, const std::string& label, std::string& error)
{
    const SwitchEndpoint* found = nullptr;
    int count = 0;
    for (const SwitchEndpoint* e : g.EndpointsOf(object))
    {
        if (e->mRole == role && (label.empty() || e->mField == label))
        {
            found = e;
            ++count;
        }
    }
    if (count == 0)
    {
        error = std::string(role == SwitchRole::Writes ? "A " : "A ") + SwitchConnect::NameOf(object) + (role == SwitchRole::Writes ? " has no switch it sets" : " has no switch it reads");
    }
    else if (count > 1)
    {
        error = SwitchConnect::NameOf(object) + " has several switch fields: say which one";
        return nullptr;
    }
    return found;
}

SwitchPlan SwitchConnect::Connect(const SwitchGraph& g, MapObjectBase* writer, const std::string& writerLabel, MapObjectBase* reader, const std::string& readerLabel)
{
    SwitchPlan plan;
    if (writer == reader)
    {
        plan.mError = "An object cannot be connected to itself";
        return plan;
    }
    const SwitchEndpoint* w = Pick(g, writer, SwitchRole::Writes, writerLabel, plan.mError);
    if (!w)
    {
        return plan;
    }
    const SwitchEndpoint* r = Pick(g, reader, SwitchRole::Reads, readerLabel, plan.mError);
    if (!r)
    {
        return plan;
    }
    plan.mError.clear();
    if (w->mId.IsGlobal() || r->mId.IsGlobal())
    {
        plan.mError = "A global switch is named in the property panel: " + (w->mId.IsGlobal() ? w->mId.Name() : r->mId.Name()) + " cannot be connected by drawing a link";
        return plan;
    }
    int id = w->mId.IsNone() ? (r->mId.IsNone() ? g.LowestFreeId() : r->mId.Number()) : w->mId.Number();
    if (id < 2)
    {
        plan.mError = "No free switch id: all of 2 to 255 are in use";
        return plan;
    }
    if (!w->mId.IsNone() && !r->mId.IsNone() && w->mId == r->mId)
    {
        plan.mError = NameOf(writer) + " and " + NameOf(reader) + " are connected already (switch " + std::to_string(id) + ")";
        return plan;
    }
    if (w->mId.IsNone())
    {
        plan.mChanges.push_back({writer, w->mInt, w->mField, id});
    }
    if (r->mId.IsNone() || r->mId.Number() != id)
    {
        plan.mChanges.push_back({reader, r->mInt, r->mField, id});
    }
    plan.mId = id;
    plan.mText = "Connect " + NameOf(writer) + " to " + NameOf(reader) + " via switch " + std::to_string(id);
    plan.mOk = true;
    return plan;
}

SwitchPlan SwitchConnect::Disconnect(const SwitchGraph& g, MapObjectBase* object, const std::string& label)
{
    SwitchPlan plan;
    const SwitchEndpoint* pick = nullptr;
    int count = 0;
    for (const SwitchEndpoint* e : g.EndpointsOf(object))
    {
        if (e->mRole == SwitchRole::Reads && !e->mId.IsNone() && (label.empty() || e->mField == label))
        {
            pick = e;
            ++count;
        }
    }
    if (count == 0)
    {
        plan.mError = NameOf(object) + " reads no switch that could be disconnected";
        return plan;
    }
    if (count > 1)
    {
        plan.mError = NameOf(object) + " reads several switches: say which one";
        return plan;
    }
    if (pick->mId.IsGlobal())
    {
        plan.mError = NameOf(object) + " reads the global switch " + pick->mId.Name() + ": change it in the property panel";
        return plan;
    }
    // "none" is what a new object of the type has in that field (0, or 1 for a hub or an input)
    int none = 0;
    const ReflectedFields::ReflectedNone fresh = ReflectedFields::DefaultOf(pick->mTlv, pick->mField);
    none = fresh.mFound ? fresh.mValue : 0;
    plan.mChanges.push_back({object, pick->mInt, pick->mField, none});
    plan.mId = pick->mId.Number();
    plan.mText = "Disconnect " + NameOf(object) + " from switch " + std::to_string(pick->mId.Number());
    plan.mOk = true;
    return plan;
}
