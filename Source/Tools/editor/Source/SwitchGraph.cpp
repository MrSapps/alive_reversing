#include "SwitchGraph.hpp"
#include "Model.hpp"
#include "EditorCamera.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include <set>

// The operation a writer does when the TLV has no Action field (SWITCH_ROLES.md: "Operation")
static const char* FixedOperation(const std::string& tlv, const std::string& field)
{
    if (tlv == "timer_trigger" || (tlv == "glukkon_switch" && field == "OK Switch ID") || (tlv == "slap_lock" && field == "Toggle Switch ID"))
    {
        return "toggle";
    }
    if (tlv == "slurg")
    {
        return "increment";
    }
    if (tlv == "wheel_syncer")
    {
        return "set";
    }
    return "set_true";
}

static bool IsSwitchOp(const std::string& s)
{
    return s == "set_true" || s == "set_false" || s == "toggle" || s == "increment" || s == "decrement";
}

SwitchGraph SwitchGraph::Build(const Model& model)
{
    SwitchGraph g;
    for (const auto& camera : model.GetCameras())
    {
        for (const auto& object : camera->mMapObjects)
        {
            const ReflectedFields fields = ReflectedFields::Of(*object);
            // The Action field, if there is one that is a switch operation
            std::string action;
            for (const auto& [label, value] : fields.mEnums)
            {
                if (label == "Action" && IsSwitchOp(value))
                {
                    action = value;
                }
            }
            for (const ReflectedInt& field : fields.mInts)
            {
                if (!SwitchRoles::LooksLikeSwitchField(field.mName))
                {
                    continue;
                }
                const SwitchRoleEntry* entry = SwitchRoles::Find(fields.mTlv, field.mName);
                if (!entry || entry->mRole == SwitchRole::NotAnId || entry->mRole == SwitchRole::Unused)
                {
                    continue;
                }
                const SwitchId id = SwitchId::FromNumber(field.Get());
                for (const SwitchRole side : {SwitchRole::Reads, SwitchRole::Writes})
                {
                    if (side == SwitchRole::Reads ? !SwitchRoles::Reads(entry->mRole) : !SwitchRoles::Writes(entry->mRole))
                    {
                        continue;
                    }
                    auto ep = std::make_unique<SwitchEndpoint>();
                    ep->mObject = object.get();
                    ep->mTlv = fields.mTlv;
                    ep->mField = field.mName;
                    ep->mRole = side;
                    ep->mId = id;
                    ep->mInt = field;
                    if (side == SwitchRole::Writes)
                    {
                        ep->mOperation = !action.empty() && entry->mRole == SwitchRole::Writes ? action : FixedOperation(fields.mTlv, field.mName);
                    }
                    g.mEndpoints.push_back(std::move(ep));
                }
            }
        }
    }
    for (const auto& ep : g.mEndpoints)
    {
        if (ep->mId.IsNone())
        {
            continue;
        }
        Use& use = g.mUses[ep->mId];
        (ep->mRole == SwitchRole::Writes ? use.mWriters : use.mReaders).push_back(ep.get());
    }
    for (const auto& [id, use] : g.mUses)
    {
        if (id.IsGlobal())
        {
            continue; // a global switch is set and read across levels: the path cannot tell
        }
        if (!use.mWriters.empty() && use.mReaders.empty())
        {
            for (const SwitchEndpoint* w : use.mWriters)
            {
                g.mProblems.push_back({id, w->mObject, "Switch " + id.ToString() + " is set by this object but nothing in this path reads it"});
            }
        }
        else if (use.mWriters.empty() && !use.mReaders.empty() && SwitchRoles::GameSetId(id.Number()).empty())
        {
            for (const SwitchEndpoint* r : use.mReaders)
            {
                g.mProblems.push_back({id, r->mObject, "Switch " + id.ToString() + " is read by this object but nothing in this path sets it (another path of the level may)"});
            }
        }
    }
    return g;
}

std::vector<const SwitchEndpoint*> SwitchGraph::EndpointsOf(const MapObjectBase* object) const
{
    std::vector<const SwitchEndpoint*> out;
    for (const auto& ep : mEndpoints)
    {
        if (ep->mObject == object)
        {
            out.push_back(ep.get());
        }
    }
    return out;
}

std::vector<SwitchGraph::Link> SwitchGraph::LinksOf(const MapObjectBase* object) const
{
    std::vector<Link> out;
    for (const SwitchEndpoint* mine : EndpointsOf(object))
    {
        if (mine->mId.IsNone() || mine->mId.IsGlobal())
        {
            continue;
        }
        const auto it = mUses.find(mine->mId);
        if (it == mUses.end())
        {
            continue;
        }
        if (mine->mRole == SwitchRole::Reads)
        {
            for (const SwitchEndpoint* w : it->second.mWriters)
            {
                if (w->mObject != object)
                {
                    out.push_back({w, mine});
                }
            }
        }
        else
        {
            for (const SwitchEndpoint* r : it->second.mReaders)
            {
                if (r->mObject != object)
                {
                    out.push_back({mine, r});
                }
            }
        }
    }
    return out;
}

std::vector<SwitchGraph::Link> SwitchGraph::AllLinks() const
{
    std::vector<Link> out;
    for (const auto& [id, use] : mUses)
    {
        if (id.IsGlobal())
        {
            continue;
        }
        for (const SwitchEndpoint* w : use.mWriters)
        {
            for (const SwitchEndpoint* r : use.mReaders)
            {
                if (w->mObject != r->mObject)
                {
                    out.push_back({w, r});
                }
            }
        }
    }
    return out;
}

int SwitchGraph::LowestFreeId() const
{
    std::set<int> used;
    for (const auto& [id, use] : mUses)
    {
        if (!id.IsName())
        {
            used.insert(id.Number());
        }
    }
    for (int i = 2; i <= 255; ++i)
    {
        if (!used.count(i))
        {
            return i;
        }
    }
    return -1;
}
