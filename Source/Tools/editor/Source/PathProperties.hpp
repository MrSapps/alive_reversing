#pragma once

#include "../../relive_lib/Types.hpp"
#include "LevelProperties.hpp"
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
    // An ender path carries level values of its own in the path file ("reverb", "background_music", "mudokons"): they replace the level's for this path. A path without the key has no override (the
    // row is not shown)
    bool mHasOwnReverb = false;
    s32 mOwnReverb = 0;
    bool mHasOwnMusic = false;
    s32 mOwnBackgroundMusic = -1;
    bool mHasOwnMuds = false;
    s32 mOwnMudsTotal = 0;
    s32 mOwnMudsGoodEnding = 0;
    s32 mOwnMudsBadEnding = 0;
    s32 mOwnMudsInLevel = 0;

    // The path's own colour tables ("tints", "palettes" in its map): an ender path of AE carries them and they replace the level's for this path. Each is there only where the path file has the key.
    bool mHasOwnTints = false;
    bool mHasOwnPalettes = false;
    ColourTables mOwnColours;

    // The editor's own data of this path ("editor" at the top of the path json, next to "map"; the game never reads it): text of a json object, "" if the file has none. Unknown keys of it
    // are kept as they were. The manual routes of the link lines are "link_routes" in it (LinkRouteStore.hpp).
    std::string mEditorData;

    bool operator==(const PathProperties& rhs) const
    {
        return mEditorData == rhs.mEditorData && mHasOwnTints == rhs.mHasOwnTints && mHasOwnPalettes == rhs.mHasOwnPalettes && mOwnColours == rhs.mOwnColours && mOverlayId == rhs.mOverlayId && mThrowable == rhs.mThrowable && mGridWidth == rhs.mGridWidth && mGridHeight == rhs.mGridHeight
            && mHasOwnReverb == rhs.mHasOwnReverb && mOwnReverb == rhs.mOwnReverb && mHasOwnMusic == rhs.mHasOwnMusic && mOwnBackgroundMusic == rhs.mOwnBackgroundMusic
            && mHasOwnMuds == rhs.mHasOwnMuds && mOwnMudsTotal == rhs.mOwnMudsTotal && mOwnMudsGoodEnding == rhs.mOwnMudsGoodEnding && mOwnMudsBadEnding == rhs.mOwnMudsBadEnding && mOwnMudsInLevel == rhs.mOwnMudsInLevel;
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
