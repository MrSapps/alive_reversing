#pragma once

#include "../../relive_lib/Types.hpp"

class IReflector;
class Model;
struct EditorCamera;

// The properties that belong to the path itself (not to an object), as the model keeps them and the property panel shows them when nothing is selected. A new path field is: a member here, its
// reading and writing in Model::LoadJsonFromString / ToJson, and one line in VisitPathProperties below.
struct PathProperties final
{
    // The path's "overlay_id" (the level record's id the game uses for a few level adjustments, e.g. the Barracks doors), -1 if the file has none
    s32 mOverlayId = -1;

    bool operator==(const PathProperties& rhs) const
    {
        return mOverlayId == rhs.mOverlayId;
    }
    bool operator!=(const PathProperties& rhs) const
    {
        return !(*this == rhs);
    }
};

// What the property panel shows for the path: the facts it has (read only) and its properties (through pointers into the model's own, like an object's fields). One line a field.
void VisitPathProperties(const Model& model, PathProperties& properties, IReflector& r);

// And for a camera cell: where it is and its name (read only), its id.
void VisitCameraProperties(EditorCamera& camera, IReflector& r);
