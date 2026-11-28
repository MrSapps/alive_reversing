#pragma once

#include <string>
#include <vector>
#include <memory>

#include "ImageStore.hpp"

class MapObjectBase;
using UP_MapObjectBase = std::unique_ptr<MapObjectBase>;

struct EditorCamera final
{
    std::string mName;
    int mId = 0;
    int mX = 0;
    int mY = 0;
    std::vector<UP_MapObjectBase> mMapObjects;
    // The camera's engine data the editor has no editing for yet (AE: "zulag_number" and "muds_in_area": the area the camera is in), as dumped json: a save keeps it
    std::string mEngineKeys = "{}";

    class CameraImageAndLayers final
    {
    public:
        // Refs into the editor's ImageStore: the pixels are not held here.
        ImageRef mCameraImage;
        ImageRef mForegroundLayer;
        ImageRef mBackgroundLayer;
        ImageRef mForegroundWellLayer;
        ImageRef mBackgroundWellLayer;
    };
    CameraImageAndLayers mCameraImageandLayers;

};
using UP_Camera = std::unique_ptr<EditorCamera>;
