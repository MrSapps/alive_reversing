#pragma once

#include "SwitchRef.hpp"
#include "SwitchRoles.hpp"
#include "ReflectedFields.hpp"
#include <map>
#include <memory>
#include <string>
#include <vector>

class Model;
class MapObjectBase;

// One switch field of one object, as one end of a link: a reader (role Reads) or a writer (role Writes). A field the game both reads and writes is two endpoints.
struct SwitchEndpoint final
{
    MapObjectBase* mObject = nullptr;
    std::string mTlv;     // the TLV's json name
    std::string mField;   // the field's label
    SwitchRole mRole = SwitchRole::Reads;
    SwitchRef mId;
    std::string mOperation; // "set_true", "set_false", "toggle", "increment", "decrement" for a writer that has one (an Action field or a fixed one), else empty
    ReflectedInt mInt;      // where the id is (to change it)
};

// The switches of one path: who writes and who reads each id. A pure view of the model (nothing here changes it); rebuilt when the model changes.
class SwitchGraph final
{
public:
    struct Use final
    {
        std::vector<const SwitchEndpoint*> mWriters;
        std::vector<const SwitchEndpoint*> mReaders;
    };
    struct Link final
    {
        const SwitchEndpoint* mWriter = nullptr;
        const SwitchEndpoint* mReader = nullptr;
    };
    struct Problem final
    {
        SwitchRef mId;
        MapObjectBase* mObject = nullptr;
        std::string mText;
    };

    static SwitchGraph Build(const Model& model);

    SwitchGraph() = default;
    SwitchGraph(const SwitchGraph&) = delete;
    SwitchGraph& operator=(const SwitchGraph&) = delete;
    SwitchGraph(SwitchGraph&&) = default;
    SwitchGraph& operator=(SwitchGraph&&) = default;

    // Every id that is used (a number of 2 or more, or a name)
    const std::map<SwitchRef, Use>& Uses() const
    {
        return mUses;
    }
    const std::vector<std::unique_ptr<SwitchEndpoint>>& Endpoints() const
    {
        return mEndpoints;
    }
    // The endpoints (any id) of one object
    std::vector<const SwitchEndpoint*> EndpointsOf(const MapObjectBase* object) const;
    // The links that touch an object: from each writer of the ids it reads to it, from it to each reader of the ids it writes
    std::vector<Link> LinksOf(const MapObjectBase* object) const;
    // Every link of the path (a writer to each reader of its id)
    std::vector<Link> AllLinks() const;
    // Ids with writers and no readers, or readers and no writer (an id the game sets itself is not a problem)
    const std::vector<Problem>& Problems() const
    {
        return mProblems;
    }
    // The lowest id of 2..255 that nothing in the path uses (a free id), -1 if there is none
    int LowestFreeId() const;

private:
    std::vector<std::unique_ptr<SwitchEndpoint>> mEndpoints;
    std::map<SwitchRef, Use> mUses;
    std::vector<Problem> mProblems;
};
