#pragma once

#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <optional>
#include "../../relive_lib/Collisions.hpp"
#include "../../relive_lib/GameType.hpp"

#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include "../../relive_lib/ObjectInit/DisplayPlacement.hpp"
#include "PulleyPairs.hpp"
#include "../../relive_lib/Themes.hpp"

#include "EditorCamera.hpp"
#include "PathProperties.hpp"
#include "../../relive_lib/PathInfoTypes.hpp"
#include "CollisionObject.hpp"
#include "ModelEdit.hpp"
#include "ImageStore.hpp"

class Model;

// Told about every change to a Model, whether it came from an edit, a rollback or an undo/redo:
// a view cannot tell them apart. Plain C++ (no Qt signals) so model tests need no event loop.
// Every function has an empty default body, override the ones you need.
//
// Removed handles are still valid pointers while the notification runs (the edit that removed
// them owns them), but must not be kept afterwards unless the object is added again.
class IModelObserver
{
public:
    virtual ~IModelObserver() = default;

    virtual void OnObjectAdded(MapObjectBase* /*pObject*/) {}
    virtual void OnObjectRemoved(MapObjectBase* /*pObject*/) {}
    // Values, rectangle or containing camera changed.
    virtual void OnObjectChanged(MapObjectBase* /*pObject*/) {}
    // The object is about to be destroyed (the edit or transaction that owned it is going away).
    // Always comes after an OnObjectRemoved for it. Not sent for objects the model itself still
    // holds when it is destroyed.
    virtual void OnObjectDestroyed(MapObjectBase* /*pObject*/) {}

    virtual void OnCollisionAdded(CollisionObject* /*pLine*/) {}
    virtual void OnCollisionRemoved(CollisionObject* /*pLine*/) {}
    virtual void OnCollisionChanged(CollisionObject* /*pLine*/) {}
    virtual void OnCollisionDestroyed(CollisionObject* /*pLine*/) {}

    // The camera cell's id, name, images or existence changed.
    virtual void OnCameraChanged(int /*x*/, int /*y*/) {}
    virtual void OnMapSizeChanged() {}
    // A property of the path itself changed (PathProperties)
    virtual void OnPathPropertiesChanged() {}
    // The values of the level the path is in changed (read from its document): the rows that show them are made again
    virtual void OnLevelFactsChanged() {}

    // The model is being destroyed: forget it (do not call RemoveObserver, the model is going).
    // A view that outlives the tab it was opened for (a dialog, the mod tree) must stop using it.
    virtual void OnModelDestroyed() {}
};

// An open transaction on a Model, from Model::Begin(). Every change to the model goes through a
// Model method while one is open; Commit() turns what changed into a ModelEdit, Rollback() puts
// everything back. Dropping it without either rolls back.
class ModelTransaction final
{
public:
    ModelTransaction(ModelTransaction&& rhs) noexcept;
    ModelTransaction& operator=(ModelTransaction&&) = delete;
    ModelTransaction(const ModelTransaction&) = delete;
    ModelTransaction& operator=(const ModelTransaction&) = delete;
    ~ModelTransaction();

    // Ends the transaction. Returns what changed, or nullptr if nothing did (an entity that
    // ends up as it started is not part of the edit). A non-empty text replaces the one given to
    // Begin(): some texts depend on the result (e.g. a value after clamping).
    std::unique_ptr<ModelEdit> Commit(const std::string& text = std::string());

    // Ends the transaction and undoes everything it did.
    void Rollback();

    // Edits with the same non-zero key made in quick succession can be merged by the caller.
    void SetMergeKey(std::uintptr_t key);

private:
    friend class Model;
    explicit ModelTransaction(Model* pModel)
        : mModel(pModel)
    {
    }

    Model* mModel = nullptr;
};

class Model final : public IShownImages
{
public:
    Model() = default;
    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;
    ~Model()
    {
        // Whoever still watches us lets go; edits can outlive the model and must not call
        // observers that are gone by then.
        const std::vector<IModelObserver*> observers = *mObservers;
        mObservers->clear();
        for (IModelObserver* pObserver : observers)
        {
            pObserver->OnModelDestroyed();
        }
    }

    class ModelException
    {
    public:
        virtual ~ModelException();
        ModelException() = default;
        explicit ModelException(const std::string& what);
        const std::string& what() const
        {
            return mWhat;
        }

    protected:
        std::string mWhat;
    };

    // Error opening json file on disk
    class IOReadException final : public ModelException
    {
    public:
        using ModelException::ModelException;
    };

    // Json data failed to parse
    class InvalidJsonException final : public ModelException
    { };

    // Game name in the json isn't AO or AE
    class InvalidGameException final : public ModelException
    {
    public:
        using ModelException::ModelException;
    };

    // In the json schema the "typeName" couldn't be found in basic or enum types for "structureName"
    class ObjectPropertyTypeNotFoundException final : public ModelException
    {
    public:
        explicit ObjectPropertyTypeNotFoundException(const std::string& structureName, const std::string& typeName);

        const std::string& StructName() const
        {
            return mStructName;
        }
        const std::string& TypeName() const
        {
            return mTypeName;
        }

    private:
        std::string mStructName;
        std::string mTypeName;
    };

    // Expected to read "key" in the json but it either didn't exist or was the wrong type
    class JsonKeyNotFoundException final : public ModelException
    {
    public:
        explicit JsonKeyNotFoundException(const std::string& key);

        const std::string& Key() const
        {
            return mKey;
        }

    private:
        std::string mKey;
    };

    struct Enum final
    {
        std::string mName;
        std::vector<std::string> mValues;
    };
    using UP_Enum = std::unique_ptr<Enum>;


    void LoadJsonFromString(const std::string& json, const std::string& levelName = std::string());
    void LoadJsonFromFile(const std::string& jsonFile);
    void CreateAsNewPath(s32 newPathId, GameType game, u32 xSize = 4, u32 ySize = 4);
    std::string ToJson() const;

    EditorCamera* GetContainingCamera(MapObjectBase* pMapObject);

    const std::vector<UP_Camera>& GetCameras() const 
    {
        return mCameras; 
    }

    EditorCamera* CameraAt(int x, int y) const
    {
        for (auto& cam : mCameras)
        {
            if (cam->mX == x && cam->mY == y)
            {
                return cam.get();
            }
        }
        return nullptr;
    }

    std::vector<UP_CollisionObject>& CollisionItems()
    {
        return mCollisions;
    }

    int NextCollisionId() const
    {
        int biggestId = 0;
        for (auto& item : mCollisions)
        {
            if (item->mId > biggestId)
            {
                biggestId = item->mId;
            }
        }
        return biggestId + 1;
    }

    int IndexOfCollisionId(int id) const
    {
        if (id == -1)
        {
            return -1;
        }

        for (size_t i=0; i<mCollisions.size(); i++)
        {
            if (mCollisions[i]->mId == id)
            {
                return static_cast<int>(i);
            }
        }

        // Id wasn't found, bad input json ?
        return -1;
    }

    u32 XSize() const
    {
        return mXSize;
    }

    u32 YSize() const
    {
        return mYSize;
    }

    u32 CameraGridWidth() const
    {
        return mGame == GameType::eAo ? 1024 : 375;
    }

    u32 CameraGridHeight() const
    {
        return mGame == GameType::eAo ? 480 : 260;
    }

    GameType Game() const
    {
        return mGame;
    }
    s32 GetPathId() const
    {
        return mPathId;
    }

    // A path id the editor makes or accepts: the game numbers a level's paths from 1 (0 is never a path of the original data). The upper bound is the editor's own (99): the engine keeps the id in an s16 and no smaller limit was found
    static bool IsValidPathId(s32 id)
    {
        return id >= 1 && id <= 99;
    }

    // ---- Mutation API ------------------------------------------------------------------
    //
    // Everything below must be called with a transaction open (Begin() .. Commit()/Rollback());
    // calling it without one is a bug. Each method keeps the model's invariants itself (see
    // Normalize*): objects are at least kMinObjectSize and inside the map, an object lives in the
    // camera that holds the middle of its rectangle, collision lines are inside the map with
    // their length recalculated and links that are -1 or the id of a line that exists. Observers
    // are told straight away.

    static constexpr int kMinObjectSize = 10;

    // The text must not be empty.
    ModelTransaction Begin(const std::string& text);
    bool InTransaction() const
    {
        return mOpenEdit != nullptr;
    }

    // Replays an edit. Applying the side that is already current does nothing and tells
    // nobody. Edits must be applied in the order they were made, like a undo stack does.
    void Apply(ModelEdit& edit, EditSide side);

    void AddObserver(IModelObserver* pObserver);
    void RemoveObserver(IModelObserver* pObserver);

    // Takes the object, clamps its rectangle and puts it in its camera. Returns its handle.
    MapObjectBase* AddObject(std::unique_ptr<MapObjectBase> pObject);
    void AssignTlvIdIfNone(MapObjectBase* pObject) const;
    void RemoveObject(MapObjectBase* pObject);
    // The rectangle is x, y, width, height.
    void SetObjectRect(MapObjectBase* pObject, int x, int y, int width, int height);
    // Runs fn on the object (a property write) and then restores the invariants.
    void EditObject(MapObjectBase* pObject, const std::function<void(MapObjectBase&)>& fn);

    // Moves the objects and lines by (dx, dy), then clamps the union of their boxes to the map
    // as one unit, so a group never changes shape against the edge.
    void MoveItems(const std::vector<MapObjectBase*>& objects, const std::vector<CollisionObject*>& lines, int dx, int dy);

    // The edges of an object's rectangle that a resize moves; the others stay where they are.
    struct ObjectEdges final
    {
        std::optional<int> mLeft;
        std::optional<int> mTop;
        std::optional<int> mRight;
        std::optional<int> mBottom;
    };
    // Resizes by moving some edges. Each moved edge is kept inside the map by itself (so an edge
    // dragged past the map edge stops there instead of the whole object being pushed back in) and
    // cannot get closer to the opposite edge than kMinObjectSize.
    void ResizeObject(MapObjectBase* pObject, const ObjectEdges& edges);
    // Sets the position an object keeps of its own besides its rectangle (OwnPosition: a security door's X and Y), kept inside the map. The rectangle does not move.
    void SetOwnPosition(MapObjectBase* pObject, int x, int y);

    // Placement (ObjectInit/Placement.hpp): a floor-standing type has the bottom of its rectangle on the floor its game ray finds. Adding an object and
    // moving or resizing it puts it there, inside the same transaction (so undo restores it); editing a floor or a property does not move it.
    bool HasPlacementRule(const MapObjectBase& object) const;
    // The path's engine data kept as it was read (see mEngineMapKeys)
    const std::string& EngineMapKeys() const
    {
        return mEngineMapKeys;
    }
    // Where the game puts the object a placed type's rectangle makes (Placement::StandingOf: the rectangle keeps its left, right and top, so this is no longer its bottom
    // centre): what its sprite is drawn at. nullopt for a type with no placement rule.
    std::optional<Placement::Standing> StandingOf(const MapObjectBase& object) const;
    // The camera that holds the middle of an object's rectangle (a placed AO thing snaps its x relative to that camera's left)
    EditorCamera* CameraForObject(const MapObjectBase& object) const;
    // Why the object is not standing where its type's rule puts it ("No floor within 24 below", ...); "" if it stands there or the type has no rule.
    // Worked out from the model each time, never stored.
    std::string PlacementProblem(const MapObjectBase& object) const;
    // Where the game will put an object this editor does not place (a track line type, a hanging Fleech, a lift, a trap door ...): display only, never saved
    // (relive_lib/ObjectInit/DisplayPlacement.hpp). eNone for a type with no rule. Worked out from the model each time.
    DisplayPlacement::Spot DisplaySpot(const MapObjectBase& object) const;
    // Where a theme's animations are and what its data says (relive_lib/Themes.hpp): the editor's data roots read, set by whoever knows them. None set: no theme is known
    using ThemeFactsFn = std::function<ThemeFacts(ThemedType, const std::string&)>;
    void SetThemeFacts(ThemeFactsFn fn)
    {
        mThemeFacts = std::move(fn);
    }
    ThemeFacts ThemeFactsFor(ThemedType type, const std::string& theme) const
    {
        return mThemeFacts ? mThemeFacts(type, theme) : ThemeFacts();
    }
    // The folder name of the level the open file is in ("rupture_farms"), or empty (a new path)
    const std::string& LevelName() const
    {
        return mLevelName;
    }
    // "Snap to floor": runs the rule on each of these objects (the ones with a floor under them move onto it). Returns how many moved.
    int SnapToFloor(const std::vector<MapObjectBase*>& objects);
    // Goes up whenever the model tells its observers of a change. A cache of something worked out from the model (PlacementProblem) is good while this has not moved.
    // Which pulley each lift point uses (PulleyInit's rule, the game's), worked out again when the model changes
    const PulleyPairs& Pulleys() const;
    // Changes whenever the pairs may (the model changed or objects were added): a pulley's picture is resolved again then
    u64 PulleyKey() const;
    u64 ChangeCounter() const
    {
        return mChangeCounter;
    }
    // The path was an older version and loading it ran placement on it: what is shown is not what the file has.
    bool UpgradedOnLoad() const
    {
        return mUpgradedOnLoad;
    }

    // Takes the line, gives it a new id and no links. Returns its handle.
    CollisionObject* AddCollision(std::unique_ptr<CollisionObject> pLine);
    CollisionObject* AddCollision(int x1, int y1, int x2, int y2, eLineTypes type);
    // Also clears the links of other lines that pointed at it.
    void RemoveCollision(CollisionObject* pLine);
    void SetCollisionLine(CollisionObject* pLine, int x1, int y1, int x2, int y2);
    // Moves one end of the line (1 is X1/Y1, 2 is X2/Y2), keeping that end inside the map by
    // itself; the other end does not move.
    void SetCollisionEndpoint(CollisionObject* pLine, int endpoint, int x, int y);
    void EditCollision(CollisionObject* pLine, const std::function<void(CollisionObject&)>& fn);
    // next/previous are collision ids (CollisionObject::mId), -1 for none. An id that no line has
    // becomes -1.
    void SetCollisionLinks(CollisionObject* pLine, int next, int previous);

    // The properties of the path itself (the property panel shows them when nothing is selected); writes go through EditProperties, inside a transaction.
    const PathProperties& Properties() const
    {
        return mProperties;
    }
    // level_info.json of the level the path is in, read when the file is opened (facts)
    const LevelFacts& Level() const
    {
        return mLevelFacts;
    }
    // The colours the objects of this path are made with (LevelColours looks classes up in it): the level's tables, and for a path that has colours of its own (an AE ender path) those replace the level's
    const LevelInfo& ColourInfo() const;
    // What a level value of this path's panel says about editing it (select the level in the mod tree, or why that cannot be done)
    const std::string& LevelEditHint() const
    {
        return mLevelEditHint;
    }
    // The level's values changed (or were read): the path shows them at once. Not an edit of the path: no undo step, the path is not modified.
    void SetLevelFacts(const LevelFacts& facts, const std::string& editHint = std::string())
    {
        mLevelFacts = facts;
        mLevelEditHint = editHint;
        mColourInfoValid = false;
        Notify([&](IModelObserver& o)
            {
                o.OnLevelFactsChanged();
            });
    }
    PathProperties& MutableProperties()
    {
        mColourInfoValid = false;
        return mProperties;
    }
    void EditProperties(const std::function<void(PathProperties&)>& fn);
    // Runs fn on the camera (a property write: its id, ...), inside a transaction.
    void EditCamera(EditorCamera* pCamera, const std::function<void(EditorCamera&)>& fn);

    // Sets the id, name and images of the camera cell. False if there is no such cell.
    bool SetCamera(int x, int y, const CameraState& state);

    // Adds or removes whole camera cells at the edge. Objects in a removed camera are removed
    // with it; everything that is left is clamped into the new bounds.
    void SetMapSize(u32 xSize, u32 ySize);

    // Clamps every rectangle and line into the map right now, outside a transaction, without
    // telling the observers or recording anything; cameras and links are left alone. What a loaded
    // path gets, and what the map size command (not a transaction yet, stage 5) uses after it
    // changed the size.
    void ClampEverythingToMapBounds();

    // The images the cameras of this model show right now: the ImageStore keeps these in memory.
    void ForEachShownImage(const std::function<void(const ImageRef&)>& fn) const override;

    // ---- Queries -------------------------------------------------------------------------
    bool HasObject(const MapObjectBase* pObject) const;
    bool HasCollision(const CollisionObject* pLine) const;
    bool HasCamera(const EditorCamera* pCamera) const;
    CollisionObject* CollisionById(int id) const;
    u32 MapWidthPixels() const
    {
        return mXSize * CameraGridWidth();
    }
    u32 MapHeightPixels() const
    {
        return mYSize * CameraGridHeight();
    }
    // The width and height of a map object as the editor stores them (the TLV's bottom right
    // fields hold the size, not a corner).
    static int ObjectWidth(const MapObjectBase& object)
    {
        return object.mBaseTlv->mBottomRightX;
    }
    static int ObjectHeight(const MapObjectBase& object)
    {
        return object.mBaseTlv->mBottomRightY;
    }

private:
    friend class ModelTransaction;

    std::unique_ptr<ModelEdit> CommitOpenEdit(const std::string& text);
    void RollbackOpenEdit();
    void SetOpenEditMergeKey(std::uintptr_t key);

    // Tx bookkeeping: remember an entity's state the first time a transaction touches it.
    ModelEdit::ObjectEntry& TouchObject(MapObjectBase* pObject);
    ModelEdit::CollisionEntry& TouchCollision(CollisionObject* pLine);
    ModelEdit::CameraEntry& TouchCamera(EditorCamera* pCamera);
    void TouchSize();
    void TouchPath();

    ModelEdit::ObjectState SnapshotObject(const MapObjectBase* pObject) const;
    ModelEdit::CollisionState SnapshotCollision(const CollisionObject* pLine) const;
    ModelEdit::CameraEntryState SnapshotCamera(const EditorCamera* pCamera) const;

    // Invariants.
    void NormalizeObject(MapObjectBase* pObject);
    // Just the rectangle: minimum size, inside the map. Not the camera.
    void ClampObjectGeometry(MapObjectBase* pObject);
    void NormalizeCollision(CollisionObject* pLine);
    // Just the endpoints (inside the map) and the length. Not the links.
    void ClampLineGeometry(CollisionObject* pLine);
    void PlaceObjectInCamera(MapObjectBase* pObject);
    // Runs the type's placement rule (if it has one) on the object's rectangle; moves it onto the floor if there is one.
    void ApplyPlacement(MapObjectBase* pObject);

    bool ApplySide(ModelEdit& edit, EditSide side);

    template <typename F>
    void Notify(F&& f)
    {
        // Anything that is told to an observer is a change: views that cache something computed from the model go by this
        ++mChangeCounter;
        // Copy: an observer may add or remove observers while it is told.
        const std::vector<IModelObserver*> observers = *mObservers;
        for (IModelObserver* pObserver : observers)
        {
            f(*pObserver);
        }
    }

    void CreateEmptyCameras();
    void CalculateMapSize();

    std::vector<UP_Camera> mCameras;
    std::vector<UP_CollisionObject> mCollisions;

    // Not part of json data, calculated on load
    u32 mXSize = 0;
    u32 mYSize = 0;

    GameType mGame = GameType::eAo;
    s32 mPathId = 0;
    mutable std::unique_ptr<PulleyPairs> mPulleyPairs;
    mutable u64 mPulleyPairsCounter = ~0ull;
    s32 mPathVersion = 0;
    // From the file's path (.../levels/<level>/<path id>/path.json)
    std::string mLevelName;
    bool mUpgradedOnLoad = false;
    mutable u64 mChangeCounter = 0;
    // The path's "sound_info" object, kept as dumped json so this header needs no json include
    std::string mSoundInfo = "{}";
    PathProperties mProperties;
    LevelFacts mLevelFacts;
    mutable LevelInfo mColourInfo;
    mutable bool mColourInfoValid = false;
    std::string mLevelEditHint;
    // The path's engine data this model has no editing for yet ("grid_width", "grid_height", "throwable", and an ender path's "reverb", "background_music" and
    // "mudokons"), kept as dumped json so a save keeps it
    std::string mEngineMapKeys = "{}";
    ThemeFactsFn mThemeFacts;

    std::shared_ptr<std::vector<IModelObserver*>> mObservers = std::make_shared<std::vector<IModelObserver*>>();
    // The transaction that is open, if any.
    std::unique_ptr<ModelEdit> mOpenEdit;
};
using UP_Model = std::unique_ptr<Model>;
