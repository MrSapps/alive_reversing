#pragma once

#include "SwitchGraph.hpp"
#include <string>
#include <vector>

// Connecting two objects by a switch: what to change so that a writer's switch is read by a reader, worked out from the SwitchGraph (no UI, no model change: the tab applies the plan as one edit).
struct SwitchPlan final
{
    bool mOk = false;
    std::string mError;      // why not, for the status bar
    std::string mText;       // the history text: "Connect Lever to Door via switch 12" / "Disconnect Door from switch 12"
    int mId = 0;
    // The fields to change (a pointer into the object's own value, and the new value); one or two
    struct Change final
    {
        MapObjectBase* mObject = nullptr;
        ReflectedInt mField;
        std::string mLabel;
        int mNewValue = 0;
    };
    std::vector<Change> mChanges;
};

class SwitchConnect final
{
public:
    // The labels of the object's fields the game writes (a lever has one, a timer trigger four) and reads
    static std::vector<std::string> WriterFields(const SwitchGraph& g, const MapObjectBase* object);
    static std::vector<std::string> ReaderFields(const SwitchGraph& g, const MapObjectBase* object);
    // Connects: the reader's field gets the writer's id. A writer with no id yet takes the reader's if the reader has one, else both get the lowest free id (2..255).
    // Empty labels pick the only field (a fail if there are several).
    static SwitchPlan Connect(const SwitchGraph& g, MapObjectBase* writer, const std::string& writerLabel, MapObjectBase* reader, const std::string& readerLabel);
    // Disconnects: the field gets "none" (what a new object of the type has there: 0, or 1 for a hub or an input). An empty label picks the only field that has an id.
    static SwitchPlan Disconnect(const SwitchGraph& g, MapObjectBase* object, const std::string& label);
    // The humanised name of the object's type ("multi_switch_controller" -> "Multi Switch Controller")
    static std::string NameOf(const MapObjectBase* object);
};
