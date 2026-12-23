#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include "CollisionObject.hpp"
#include "EditorCamera.hpp"
#include "PathProperties.hpp"

class Model;
class IModelObserver;

// Which end of an edit to put the model in.
enum class EditSide
{
    // The state after the edit was made (redo).
    Forward,
    // The state before the edit was made (undo).
    Backward,
};

// What an edit can set on a camera cell. The images are ImageRefs into the editor's ImageStore: they
// are the one large thing an edit can hold, so an edit keeps handles and the store decides whether
// the pixels are in memory or on disk.
struct CameraState final
{
    int mId = 0;
    std::string mName;
    EditorCamera::CameraImageAndLayers mImages;
    bool mHasArea = false;
    int mZulagNumber = 0;
    int mMudsInArea = 0;

    // What the camera holds now.
    static CameraState From(const EditorCamera& camera);

    bool operator==(const CameraState& rhs) const;
    bool operator!=(const CameraState& rhs) const
    {
        return !(*this == rhs);
    }
};

// One undoable change to a Model: the before and after state of every entity (map object,
// collision line, camera cell) it touched, plus the map size if that changed. Made by
// Model::Begin()/ModelTransaction::Commit() and played back with Model::Apply().
//
// An entity is identified by its address (MapObjectBase*, CollisionObject*, EditorCamera*). An
// entity that is not in the model on the side that is currently applied is owned by the edit, so
// its address stays valid for as long as the edit exists.
class ModelEdit final
{
public:
    ModelEdit();
    ~ModelEdit();
    ModelEdit(ModelEdit&&) noexcept;
    ModelEdit& operator=(ModelEdit&&) noexcept;
    ModelEdit(const ModelEdit&) = delete;
    ModelEdit& operator=(const ModelEdit&) = delete;

    const std::string& Text() const
    {
        return mText;
    }

    void SetText(std::string text)
    {
        mText = std::move(text);
    }

    // Non-zero for edits that may be merged into the previous one (spin box steps): two edits
    // merge only when their keys are the same (e.g. the address of the field that is edited).
    std::uintptr_t MergeKey() const
    {
        return mMergeKey;
    }

    bool Empty() const;

    // The side this edit is currently applied at. A new edit is at Forward.
    EditSide CurrentSide() const
    {
        return mSide;
    }

    // Handles of everything the edit touched, whether or not it is in the model right now.
    std::vector<MapObjectBase*> TouchedObjects() const;
    std::vector<CollisionObject*> TouchedCollisions() const;

    // Handles of the entities this edit owns right now (they are not in the model on the side
    // that is applied). They die with the edit.
    std::vector<MapObjectBase*> OwnedObjects() const;
    std::vector<CollisionObject*> OwnedCollisions() const;

    // True when every entity of `later` is also in this edit and neither changes the map size,
    // so `later` can be folded into this one.
    bool CanMergeWith(const ModelEdit& later) const;

    // Makes this edit go from its own before state to the after state of `later`. Both must be
    // at Forward. The text is left alone: the caller rebuilds it.
    void MergeWith(ModelEdit&& later);

private:
    friend class Model;
    friend class ModelTransaction;

    struct ObjectState final
    {
        bool mPresent = false;
        // The object's values (a clone), when present.
        std::unique_ptr<MapObjectBase> mValues;
        int mCamX = 0;
        int mCamY = 0;
        // Index in the camera's object list.
        size_t mIndex = 0;
    };

    struct ObjectEntry final
    {
        MapObjectBase* mHandle = nullptr;
        ObjectState mBefore;
        ObjectState mAfter;
        // Set while the object is not in the model.
        std::unique_ptr<MapObjectBase> mOwned;
    };

    struct CollisionState final
    {
        bool mPresent = false;
        int mId = 0;
        PathLine mLine = {};
        size_t mIndex = 0;
    };

    struct CollisionEntry final
    {
        CollisionObject* mHandle = nullptr;
        CollisionState mBefore;
        CollisionState mAfter;
        UP_CollisionObject mOwned;
    };

    struct CameraEntryState final
    {
        // A camera cell can come and go with the map size.
        bool mExists = false;
        CameraState mState;
        // Index in the model's camera list.
        size_t mIndex = 0;
    };

    struct CameraEntry final
    {
        EditorCamera* mHandle = nullptr;
        int mX = 0;
        int mY = 0;
        CameraEntryState mBefore;
        CameraEntryState mAfter;
        UP_Camera mOwned;
    };

    struct SizeChange final
    {
        unsigned int mOldX = 0;
        unsigned int mOldY = 0;
        unsigned int mNewX = 0;
        unsigned int mNewY = 0;
    };

    // The order of everything when the transaction began. The index in a "before" state is taken
    // from it, not from the model at the time of the first touch: other entities may already
    // have been added or removed by then, and all indices of one side must be from one state.
    // Only kept while the transaction is open.
    struct StartOrder final
    {
        std::vector<std::pair<const EditorCamera*, std::vector<const MapObjectBase*>>> mObjects;
        std::vector<const CollisionObject*> mCollisions;
        std::vector<const EditorCamera*> mCameras;
    };

    // Tells the observers of the model that made this edit when an entity it owns is destroyed.
    // Shared with the model, which empties it when it goes first.
    std::shared_ptr<std::vector<IModelObserver*>> mObservers;

    std::string mText;
    std::uintptr_t mMergeKey = 0;
    StartOrder mStartOrder;
    EditSide mSide = EditSide::Forward;
    std::vector<ObjectEntry> mObjects;
    std::vector<CollisionEntry> mCollisions;
    // The path's own properties, before and after (set when the edit changed them)
    struct PathChange final
    {
        PathProperties mOld;
        PathProperties mNew;
    };

    std::vector<CameraEntry> mCameras;
    std::optional<SizeChange> mSize;
    std::optional<PathChange> mPath;
};
