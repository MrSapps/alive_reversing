#pragma once

#include <utility>
#include <vector>
#include <string>

#include <QRectF>
#include <QString>
#include "../../relive_lib/GameType.hpp"

class MapObjectBase;
class Model;
struct SpriteFrame;

// What sprite the editor draws for a map object, and where. Display only: nothing here is read
// back into the level data, and the rectangle stays what the user selects, drags and resizes.
//
// The animation and the position come from the game object's constructor (the file and line is
// next to each type in SpritePlacement.cpp). The position is the one the constructor gives the
// object from the saved rectangle, before any raycast it does at spawn: a raycast needs the level's
// collision lines to hit, and the editor does not repeat it, so a thing the game drops onto a line
// is drawn where the rectangle puts it.
struct SpriteSpec final
{
    // The animation's directory under animations/ and its name (as the converter wrote them).
    const char* mGroup = nullptr;
    const char* mAnim = nullptr;
    // The object's position in the scene (the point the game draws the animation from).
    double mObjX = 0.0;
    double mObjY = 0.0;
    double mScale = 1.0;
    bool mFlipX = false;
    // More copies of the same picture (the doves of a bird portal's ring): their positions as (mObjX, mObjY)
    std::vector<std::pair<double, double>> mExtra;
    // Shown dimmed: what the object will make, not what it is (a spawner's creature)
    bool mDimmed = false;
    // The picture is stretched to this size (scene units; 0: the animation's own size) and its top left is at (mObjX, mObjY): a game object that draws with an explicit width and height (the AO lights)
    double mStretchW = 0.0;
    double mStretchH = 0.0;
    // The animation's own frame offsets are not used
    bool mIgnoreOffset = false;
    // AO draws the picture this many units below the object's y (SpriteDrawOffset)
    double mDrawYOffset = 0.0;
    // PSX semi transparency mode the game blends the picture with (0 to 3), or -1 for opaque
    int mBlend = -1;
    // Where a group that is not a constant (a door's theme, a TLV field) is kept: mGroup points at it once the spec is made, so do not copy a spec after that
    std::string mGroupStorage;
    // The same for the animation name when it is made at run time (a light's); mAnim points at it
    std::string mAnimStorage;
};

class SpritePlacement final
{
public:
    // False if the type has no sprite (it stays a rectangle with its name).
    // pModel (optional): the model the object is in; with it a type the game places at run time from the level data (a track line type, a lift, a trap door ...)
    // is drawn where Model::DisplaySpot says the game will put it.
    static bool SpecFor(const MapObjectBase& object, GameType game, SpriteSpec& outSpec, int cameraLeft = 0, const Model* pModel = nullptr);

    // The sprite's rectangle in the scene: the game's drawing code (Animation::VRender) in floats.
    // The pictures are 640 wide for the 368 of a screen, so widths (and, in AE, offsets) are
    // multiplied by 23/40 to get the units of the level; heights are 1:1.
    static QRectF SceneRect(const SpriteSpec& spec, const SpriteFrame& frame, GameType game);
};
