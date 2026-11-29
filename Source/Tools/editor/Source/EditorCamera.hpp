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
    // The area the camera is in (AE: "zulag_number" and "muds_in_area", both or neither in the file; they replace the hidden status boards): which zulag's tally the Mudokons saved and killed here count
    // towards, and how many Mudokons the area has
    bool mHasArea = false;
    int mZulagNumber = 0;
    int mMudsInArea = 0;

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
