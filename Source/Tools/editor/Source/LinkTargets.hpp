#pragma once

#include "../../relive_lib/GameType.hpp"
#include "../../relive_lib/Types.hpp"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

class Model;
class MapObjectBase;

// Where an object's exit leads: a door, well, teleporter, bird portal, level loader or path transition names a level, path and camera, and the engine finds the arrival object in that camera by a rule
// (SWITCH_ROLES.md is about switches; DOOR_TARGETS in PREVIEW_NOTES.md has the engine lines). A well that is local throws Abe to a point of the same path.
struct ExitTarget final
{
    std::string mLabel;        // "" or "enabled" / "disabled" (an express well has both)
    std::string mLevel;        // the level's folder ("mines"); empty: this path's level
    int mPath = -1;            // -1: this path
    int mCamera = -1;          // the camera's number (its name in the path file); -1: none
    std::string mArrivalTlv;   // what the game looks for in the target camera: "door", "teleporter", "well", "bird_portal_exit"; empty: nothing (the camera only)
    std::string mArrivalIdLabel; // the field of the arrival object that is matched ("Door ID"...), empty: the first of the type
    int mArrivalId = 0;        // the value it must have
    bool mHasPoint = false;    // a point of this path (a local well)
    int mX = 0;
    int mY = 0;
    std::string mSourceField;  // a label for messages: which fields it comes from
};

// What the engine does with a target, found in the editor's data
struct ResolvedTarget final
{
    enum class Result
    {
        Found,        // the camera (and the arrival object, if the rule has one) is there
        NoPath,       // no such path file
        NoCamera,     // the path has no camera of that number
        NoObject,     // the camera is there but has no arrival object with that id: a broken exit (the game stops with "Couldn't find target door")
        Nothing,      // the object has no target (a point, or no destination fields set)
        Pending,      // another path that is not loaded yet (asked for with allowLoad false): it is queued, LoadOneWanted() loads it
    };
    Result mResult = Result::Nothing;
    bool mSamePath = false;
    std::string mFile;            // the path file (empty for the same path)
    bool mFromMod = false;        // the file is in the open mod
    int mCameraX = 0, mCameraY = 0; // the camera cell in the target path
    bool mHasObject = false;
    std::string mObjectTlv;       // the arrival object: its TLV, and where it is (its top left), to find it again in an open tab
    int mObjectX = 0;
    int mObjectY = 0;
    std::string mMessage;         // for the status bar when it is not Found
};

class LinkTargets final
{
public:
    // The exits of an object (none for a type that has none)
    static std::vector<ExitTarget> Of(MapObjectBase& object);
    // The text of a badge or a tooltip: "-> mines p4 c2 door 3"
    static std::string Describe(const ExitTarget& target, const std::string& thisLevel, int thisPath);
    static bool HasExits(const std::string& tlv);
};

// Finds the path file and the arrival object for a target. `findFile(level, path)` returns the path file ("" if none); other paths are loaded as models and kept for the next question.
class TargetResolver final
{
public:
    using FindFile = std::function<std::string(const std::string& level, int path, bool& fromMod)>;
    explicit TargetResolver(FindFile findFile)
        : mFindFile(std::move(findFile))
    {
    }
    ~TargetResolver();
    // allowLoad false: a path that is not loaded yet gives Result::Pending (and is wanted) instead of being loaded now
    ResolvedTarget Resolve(const ExitTarget& target, const Model& thisPath, bool allowLoad = true);
    // Loads one wanted path (a file read and parse). True while more are wanted.
    bool LoadOneWanted();
    bool HasWanted() const
    {
        return !mWanted.empty();
    }
    // The files loaded so far (to watch them)
    std::vector<std::string> LoadedFiles() const;
    // A file changed on disk: its model is dropped (loaded again when asked for)
    void ForgetFile(const std::string& file);
    // Forgets the loaded paths (a path file changed)
    void Forget();

private:
    FindFile mFindFile;
    std::map<std::string, std::shared_ptr<Model>> mLoaded; // key: file and its time
    struct Wanted final
    {
        std::string mFile;
        std::string mLevel;
    };
    std::vector<Wanted> mWanted;
    std::shared_ptr<Model> LoadModel(const std::string& file, const std::string& level, std::string& error);
};
