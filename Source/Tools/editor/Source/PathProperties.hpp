#pragma once

#include "../../relive_lib/Types.hpp"
#include <string>

class IReflector;
class Model;
struct EditorCamera;

// The properties that belong to the path itself (not to an object), as the model keeps them and the property panel shows them when nothing is selected. A new path field is: a member here, its
// reading and writing in Model::LoadJsonFromString / ToJson, and one line in VisitPathProperties below.
struct PathProperties final
{
    // The path's "overlay_id" (the level record's id the game uses for a few level adjustments, e.g. the Barracks doors), -1 if the file has none
    s32 mOverlayId = -1;
    // "throwable": what Abe finds on the path (the names are PathThrowableNames()); a file without the key is "none", as the game takes it
    std::string mThrowable = "none";
    // "grid_width", "grid_height": a camera's size in game units on this path (a fact; 0: the file has none)
    s32 mGridWidth = 0;
    s32 mGridHeight = 0;

    bool operator==(const PathProperties& rhs) const
    {
        return mOverlayId == rhs.mOverlayId && mThrowable == rhs.mThrowable && mGridWidth == rhs.mGridWidth && mGridHeight == rhs.mGridHeight;
    }
    bool operator!=(const PathProperties& rhs) const
    {
        return !(*this == rhs);
    }
};

// What the level this path is in says of itself (level_info.json beside its path folders): shared by every path of the level, so it is shown with the path's properties as facts and not edited here (see PREVIEW_NOTES.md: the options for a home of its own)
struct LevelFacts final
{
    bool mKnown = false;
    s32 mReverb = 0;
    s32 mBackgroundMusic = -1;
    s32 mMudsTotal = 0;
    s32 mMudsGoodEnding = 0;
    s32 mMudsBadEnding = 0;
    s32 mMudsInLevel = 0;
};

// What the property panel shows for the path: the facts it has (read only) and its properties (through pointers into the model's own, like an object's fields). One line a field.
void VisitPathProperties(const Model& model, PathProperties& properties, IReflector& r);

// And for a camera cell: where it is and its name (read only), its id.
void VisitCameraProperties(EditorCamera& camera, IReflector& r);
