// Model's mutation API, transactions and Apply() - see ModelEdit.hpp and REFACTOR_PLAN.md.

#include "Model.hpp"
#include "GridPlacement.hpp"
#include "../../relive_lib/ObjectInit/Placement.hpp"
#include <nlohmann/json.hpp>
#include "../../relive_lib/data_conversion/ThemeSelection.hpp"
#include "../../relive_lib/data_conversion/EnumSerialization.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <iterator>

// ---- Helpers --------------------------------------------------------------------------------

// What an object would save as, without touching the object: SerializeObject() clears a flag on
// the object it is called on.
static nlohmann::json ValuesJson(const MapObjectBase& object)
{
    return object.Clone()->SerializeObject();
}

static bool SameObjectValues(const MapObjectBase& a, const MapObjectBase& b)
{
    return ValuesJson(a) == ValuesJson(b);
}

static bool SameLine(const PathLine& a, const PathLine& b)
{
    return a.mRect.x == b.mRect.x && a.mRect.y == b.mRect.y && a.mRect.w == b.mRect.w && a.mRect.h == b.mRect.h
        && a.mLineType == b.mLineType && a.mPrevious == b.mPrevious && a.mNext == b.mNext && a.mLineLength == b.mLineLength;
}

bool CameraState::operator==(const CameraState& rhs) const
{
    return mId == rhs.mId && mName == rhs.mName && mHasArea == rhs.mHasArea && mZulagNumber == rhs.mZulagNumber && mMudsInArea == rhs.mMudsInArea
        && mImages.mCameraImage == rhs.mImages.mCameraImage
        && mImages.mForegroundLayer == rhs.mImages.mForegroundLayer
        && mImages.mBackgroundLayer == rhs.mImages.mBackgroundLayer
        && mImages.mForegroundWellLayer == rhs.mImages.mForegroundWellLayer
        && mImages.mBackgroundWellLayer == rhs.mImages.mBackgroundWellLayer;
}

CameraState CameraState::From(const EditorCamera& camera)
{
    CameraState state;
    state.mId = camera.mId;
    state.mName = camera.mName;
    state.mImages = camera.mCameraImageandLayers;
    state.mHasArea = camera.mHasArea;
    state.mZulagNumber = camera.mZulagNumber;
    state.mMudsInArea = camera.mMudsInArea;
    return state;
}

static CameraState StateOf(const EditorCamera& camera)
{
    return CameraState::From(camera);
}

static void AssignState(EditorCamera& camera, const CameraState& state)
{
    camera.mId = state.mId;
    camera.mName = state.mName;
    camera.mCameraImageandLayers = state.mImages;
    camera.mHasArea = state.mHasArea;
    camera.mZulagNumber = state.mZulagNumber;
    camera.mMudsInArea = state.mMudsInArea;
}

// Positions are stored as s16: keep a wild value from wrapping round into a different place.
static int ClampS16(int value)
{
    return std::clamp(value, -30000, 30000);
}

// ---- ModelEdit ------------------------------------------------------------------------------

ModelEdit::ModelEdit() = default;

ModelEdit::~ModelEdit()
{
    // Whatever the edit still owns is about to be destroyed, tell the views.
    if (mObservers)
    {
        const std::vector<IModelObserver*> observers = *mObservers;
        for (IModelObserver* pObserver : observers)
        {
            for (const auto& e : mObjects)
            {
                if (e.mOwned)
                {
                    pObserver->OnObjectDestroyed(e.mHandle);
                }
            }
            for (const auto& e : mCollisions)
            {
                if (e.mOwned)
                {
                    pObserver->OnCollisionDestroyed(e.mHandle);
                }
            }
        }
    }
}
ModelEdit::ModelEdit(ModelEdit&&) noexcept = default;
ModelEdit& ModelEdit::operator=(ModelEdit&&) noexcept = default;

bool ModelEdit::Empty() const
{
    return mObjects.empty() && mCollisions.empty() && mCameras.empty() && !mSize.has_value() && !mPath.has_value();
}

std::vector<MapObjectBase*> ModelEdit::OwnedObjects() const
{
    std::vector<MapObjectBase*> ret;
    for (const auto& e : mObjects)
    {
        if (e.mOwned)
        {
            ret.push_back(e.mHandle);
        }
    }
    return ret;
}

std::vector<CollisionObject*> ModelEdit::OwnedCollisions() const
{
    std::vector<CollisionObject*> ret;
    for (const auto& e : mCollisions)
    {
        if (e.mOwned)
        {
            ret.push_back(e.mHandle);
        }
    }
    return ret;
}

std::vector<MapObjectBase*> ModelEdit::TouchedObjects() const
{
    std::vector<MapObjectBase*> ret;
    for (const auto& e : mObjects)
    {
        ret.push_back(e.mHandle);
    }
    return ret;
}

std::vector<CollisionObject*> ModelEdit::TouchedCollisions() const
{
    std::vector<CollisionObject*> ret;
    for (const auto& e : mCollisions)
    {
        ret.push_back(e.mHandle);
    }
    return ret;
}

template <typename Entries, typename Handle>
static auto FindEntry(Entries& entries, Handle handle) -> decltype(&entries.front())
{
    for (auto& e : entries)
    {
        if (e.mHandle == handle)
        {
            return &e;
        }
    }
    return nullptr;
}

bool ModelEdit::CanMergeWith(const ModelEdit& later) const
{
    if (later.mSize.has_value() || later.mPath.has_value() || mSide != EditSide::Forward || later.mSide != EditSide::Forward)
    {
        return false;
    }
    for (const auto& e : later.mObjects)
    {
        if (!FindEntry(mObjects, e.mHandle))
        {
            return false;
        }
    }
    for (const auto& e : later.mCollisions)
    {
        if (!FindEntry(mCollisions, e.mHandle))
        {
            return false;
        }
    }
    for (const auto& e : later.mCameras)
    {
        if (!FindEntry(mCameras, e.mHandle))
        {
            return false;
        }
    }
    return true;
}

void ModelEdit::MergeWith(ModelEdit&& later)
{
    assert(CanMergeWith(later));
    for (auto& e : later.mObjects)
    {
        auto* mine = FindEntry(mObjects, e.mHandle);
        mine->mAfter = std::move(e.mAfter);
        mine->mOwned = std::move(e.mOwned);
    }
    for (auto& e : later.mCollisions)
    {
        auto* mine = FindEntry(mCollisions, e.mHandle);
        mine->mAfter = std::move(e.mAfter);
        mine->mOwned = std::move(e.mOwned);
    }
    for (auto& e : later.mCameras)
    {
        auto* mine = FindEntry(mCameras, e.mHandle);
        mine->mAfter = std::move(e.mAfter);
        mine->mOwned = std::move(e.mOwned);
    }
}

// ---- ModelTransaction -----------------------------------------------------------------------

ModelTransaction::ModelTransaction(ModelTransaction&& rhs) noexcept
    : mModel(rhs.mModel)
{
    rhs.mModel = nullptr;
}

ModelTransaction::~ModelTransaction()
{
    if (mModel)
    {
        mModel->RollbackOpenEdit();
    }
}

std::unique_ptr<ModelEdit> ModelTransaction::Commit(const std::string& text)
{
    assert(mModel && "transaction already ended");
    Model* pModel = mModel;
    mModel = nullptr;
    return pModel->CommitOpenEdit(text);
}

void ModelTransaction::Rollback()
{
    assert(mModel && "transaction already ended");
    Model* pModel = mModel;
    mModel = nullptr;
    pModel->RollbackOpenEdit();
}

void ModelTransaction::SetMergeKey(std::uintptr_t key)
{
    assert(mModel && "transaction already ended");
    mModel->SetOpenEditMergeKey(key);
}

ModelTransaction Model::Begin(const std::string& text)
{
    assert(!text.empty() && "every history entry says what happened");
    assert(!mOpenEdit && "a transaction is already open");
    mOpenEdit = std::make_unique<ModelEdit>();
    mOpenEdit->mText = text;
    mOpenEdit->mObservers = mObservers;

    ModelEdit::StartOrder& order = mOpenEdit->mStartOrder;
    for (const auto& camera : mCameras)
    {
        order.mCameras.push_back(camera.get());
        std::vector<const MapObjectBase*> objects;
        for (const auto& object : camera->mMapObjects)
        {
            objects.push_back(object.get());
        }
        order.mObjects.emplace_back(camera.get(), std::move(objects));
    }
    for (const auto& line : mCollisions)
    {
        order.mCollisions.push_back(line.get());
    }
    return ModelTransaction(this);
}

void Model::SetOpenEditMergeKey(std::uintptr_t key)
{
    assert(mOpenEdit);
    mOpenEdit->mMergeKey = key;
}

void Model::AddObserver(IModelObserver* pObserver)
{
    mObservers->push_back(pObserver);
}

void Model::RemoveObserver(IModelObserver* pObserver)
{
    mObservers->erase(std::remove(mObservers->begin(), mObservers->end(), pObserver), mObservers->end());
}

void Model::ForEachShownImage(const std::function<void(const ImageRef&)>& fn) const
{
    for (const auto& camera : mCameras)
    {
        const EditorCamera::CameraImageAndLayers& layers = camera->mCameraImageandLayers;
        fn(layers.mCameraImage);
        fn(layers.mForegroundLayer);
        fn(layers.mBackgroundLayer);
        fn(layers.mForegroundWellLayer);
        fn(layers.mBackgroundWellLayer);
    }
}

// ---- Snapshots and touching -----------------------------------------------------------------

ModelEdit::ObjectState Model::SnapshotObject(const MapObjectBase* pObject) const
{
    ModelEdit::ObjectState state;
    for (const auto& camera : mCameras)
    {
        for (size_t i = 0; i < camera->mMapObjects.size(); i++)
        {
            if (camera->mMapObjects[i].get() == pObject)
            {
                state.mPresent = true;
                state.mValues = pObject->Clone();
                state.mCamX = camera->mX;
                state.mCamY = camera->mY;
                state.mIndex = i;
                return state;
            }
        }
    }
    return state;
}

ModelEdit::CollisionState Model::SnapshotCollision(const CollisionObject* pLine) const
{
    ModelEdit::CollisionState state;
    for (size_t i = 0; i < mCollisions.size(); i++)
    {
        if (mCollisions[i].get() == pLine)
        {
            state.mPresent = true;
            state.mId = pLine->mId;
            state.mLine = pLine->mLine;
            state.mIndex = i;
            break;
        }
    }
    return state;
}

ModelEdit::CameraEntryState Model::SnapshotCamera(const EditorCamera* pCamera) const
{
    ModelEdit::CameraEntryState state;
    for (size_t i = 0; i < mCameras.size(); i++)
    {
        if (mCameras[i].get() == pCamera)
        {
            state.mExists = true;
            state.mState = StateOf(*pCamera);
            state.mIndex = i;
            break;
        }
    }
    return state;
}

ModelEdit::ObjectEntry& Model::TouchObject(MapObjectBase* pObject)
{
    assert(mOpenEdit && "model changed outside a transaction");
    if (auto* found = FindEntry(mOpenEdit->mObjects, pObject))
    {
        return *found;
    }
    ModelEdit::ObjectEntry entry;
    entry.mHandle = pObject;
    entry.mBefore = SnapshotObject(pObject);
    if (entry.mBefore.mPresent)
    {
        for (const auto& [camera, objects] : mOpenEdit->mStartOrder.mObjects)
        {
            const auto it = std::find(objects.begin(), objects.end(), pObject);
            if (it != objects.end())
            {
                entry.mBefore.mIndex = static_cast<size_t>(it - objects.begin());
                break;
            }
        }
    }
    mOpenEdit->mObjects.push_back(std::move(entry));
    return mOpenEdit->mObjects.back();
}

ModelEdit::CollisionEntry& Model::TouchCollision(CollisionObject* pLine)
{
    assert(mOpenEdit && "model changed outside a transaction");
    if (auto* found = FindEntry(mOpenEdit->mCollisions, pLine))
    {
        return *found;
    }
    ModelEdit::CollisionEntry entry;
    entry.mHandle = pLine;
    entry.mBefore = SnapshotCollision(pLine);
    if (entry.mBefore.mPresent)
    {
        const auto& order = mOpenEdit->mStartOrder.mCollisions;
        entry.mBefore.mIndex = static_cast<size_t>(std::find(order.begin(), order.end(), pLine) - order.begin());
    }
    mOpenEdit->mCollisions.push_back(std::move(entry));
    return mOpenEdit->mCollisions.back();
}

ModelEdit::CameraEntry& Model::TouchCamera(EditorCamera* pCamera)
{
    assert(mOpenEdit && "model changed outside a transaction");
    if (auto* found = FindEntry(mOpenEdit->mCameras, pCamera))
    {
        return *found;
    }
    ModelEdit::CameraEntry entry;
    entry.mHandle = pCamera;
    entry.mX = pCamera->mX;
    entry.mY = pCamera->mY;
    entry.mBefore = SnapshotCamera(pCamera);
    if (entry.mBefore.mExists)
    {
        const auto& order = mOpenEdit->mStartOrder.mCameras;
        entry.mBefore.mIndex = static_cast<size_t>(std::find(order.begin(), order.end(), pCamera) - order.begin());
    }
    mOpenEdit->mCameras.push_back(std::move(entry));
    return mOpenEdit->mCameras.back();
}

void Model::TouchPath()
{
    assert(mOpenEdit && "model changed outside a transaction");
    if (!mOpenEdit->mPath)
    {
        ModelEdit::PathChange change;
        change.mOld = mProperties;
        change.mNew = mProperties;
        mOpenEdit->mPath = change;
    }
}

void Model::EditProperties(const std::function<void(PathProperties&)>& fn)
{
    TouchPath();
    fn(mProperties);
    mColourInfoValid = false;
    Notify([&](IModelObserver& o)
        {
            o.OnPathPropertiesChanged();
        });
}

void Model::EditCamera(EditorCamera* pCamera, const std::function<void(EditorCamera&)>& fn)
{
    TouchCamera(pCamera);
    fn(*pCamera);
    const int x = pCamera->mX;
    const int y = pCamera->mY;
    Notify([&](IModelObserver& o)
        {
            o.OnCameraChanged(x, y);
        });
}

void Model::TouchSize()
{
    assert(mOpenEdit && "model changed outside a transaction");
    if (!mOpenEdit->mSize)
    {
        ModelEdit::SizeChange size;
        size.mOldX = mXSize;
        size.mOldY = mYSize;
        size.mNewX = mXSize;
        size.mNewY = mYSize;
        mOpenEdit->mSize = size;
    }
}

// ---- Commit / rollback ----------------------------------------------------------------------

std::unique_ptr<ModelEdit> Model::CommitOpenEdit(const std::string& text)
{
    assert(mOpenEdit);
    std::unique_ptr<ModelEdit> edit = std::move(mOpenEdit);
    edit->mStartOrder = ModelEdit::StartOrder();

    // Take the after state of everything touched and drop whatever ended up as it started.
    // (The index is not part of the comparison: it moves when other entities are added or
    // removed, and Apply() puts each entity back where it was relative to the others anyway.)
    // Entities that ended up as they started are not part of the edit. Those it owns (added and
    // removed again within the transaction) die here, so they go to a throwaway edit that tells
    // the views when it is destroyed.
    ModelEdit dropped;
    dropped.mObservers = mObservers;

    auto& objects = edit->mObjects;
    for (auto& e : objects)
    {
        e.mAfter = SnapshotObject(e.mHandle);
    }
    const auto objectChanged = [](const ModelEdit::ObjectEntry& e)
    {
        if (e.mBefore.mPresent != e.mAfter.mPresent)
        {
            return true;
        }
        if (!e.mBefore.mPresent)
        {
            return false;
        }
        return e.mBefore.mCamX != e.mAfter.mCamX || e.mBefore.mCamY != e.mAfter.mCamY
            || !SameObjectValues(*e.mBefore.mValues, *e.mAfter.mValues);
    };
    const auto firstUnchangedObject = std::stable_partition(objects.begin(), objects.end(), objectChanged);
    std::move(firstUnchangedObject, objects.end(), std::back_inserter(dropped.mObjects));
    objects.erase(firstUnchangedObject, objects.end());

    auto& collisions = edit->mCollisions;
    for (auto& e : collisions)
    {
        e.mAfter = SnapshotCollision(e.mHandle);
    }
    const auto collisionChanged = [](const ModelEdit::CollisionEntry& e)
    {
        if (e.mBefore.mPresent != e.mAfter.mPresent)
        {
            return true;
        }
        return e.mBefore.mPresent && (e.mBefore.mId != e.mAfter.mId || !SameLine(e.mBefore.mLine, e.mAfter.mLine));
    };
    const auto firstUnchangedLine = std::stable_partition(collisions.begin(), collisions.end(), collisionChanged);
    std::move(firstUnchangedLine, collisions.end(), std::back_inserter(dropped.mCollisions));
    collisions.erase(firstUnchangedLine, collisions.end());

    auto& cameras = edit->mCameras;
    for (auto& e : cameras)
    {
        e.mAfter = SnapshotCamera(e.mHandle);
    }
    cameras.erase(std::remove_if(cameras.begin(), cameras.end(), [](const ModelEdit::CameraEntry& e)
                      {
                          if (e.mBefore.mExists != e.mAfter.mExists)
                          {
                              return false;
                          }
                          return !e.mBefore.mExists || e.mBefore.mState == e.mAfter.mState;
                      }),
        cameras.end());

    if (edit->mSize)
    {
        edit->mSize->mNewX = mXSize;
        edit->mSize->mNewY = mYSize;
        if (edit->mSize->mOldX == edit->mSize->mNewX && edit->mSize->mOldY == edit->mSize->mNewY)
        {
            edit->mSize.reset();
        }
    }

    if (edit->mPath)
    {
        edit->mPath->mNew = mProperties;
        if (edit->mPath->mOld == edit->mPath->mNew)
        {
            edit->mPath.reset();
        }
    }

    if (edit->Empty())
    {
        return nullptr;
    }

    if (!text.empty())
    {
        edit->mText = text;
    }
    edit->mSide = EditSide::Forward;
    return edit;
}

void Model::RollbackOpenEdit()
{
    assert(mOpenEdit);
    std::unique_ptr<ModelEdit> edit = std::move(mOpenEdit);
    ApplySide(*edit, EditSide::Backward);
    // Whatever the transaction added is owned by the edit and dies with it.
}

// ---- Apply ----------------------------------------------------------------------------------

template <typename T>
struct OrderedItem final
{
    T* mHandle = nullptr;
    std::unique_ptr<T>* mOwned = nullptr;
    bool mTargetPresent = false;
    size_t mTargetIdx = 0;
    bool mWasPresent = false;
    bool mFlagged = false;
};

template <typename T>
static size_t IndexOf(const std::vector<std::unique_ptr<T>>& vec, const T* handle)
{
    for (size_t i = 0; i < vec.size(); i++)
    {
        if (vec[i].get() == handle)
        {
            return i;
        }
    }
    assert(false && "entity not in the model although the edit does not own it");
    return vec.size();
}

// Puts a set of entities of a flat list in their target state: present or not, and at their
// target index relative to each other. Entities that are already in place are left alone.
// Everything that has to move is taken out and then put back in ascending target index; because
// the entities that stay keep their relative order this gives exactly the target order.
template <typename T>
static void ApplyOrdered(std::vector<std::unique_ptr<T>>& vec, std::vector<OrderedItem<T>>& items)
{
    for (auto& item : items)
    {
        item.mWasPresent = (*item.mOwned == nullptr);
        if (item.mWasPresent)
        {
            item.mFlagged = !item.mTargetPresent || IndexOf(vec, item.mHandle) != item.mTargetIdx;
        }
        else
        {
            item.mFlagged = item.mTargetPresent;
        }
    }

    for (auto& item : items)
    {
        if (item.mWasPresent && item.mFlagged)
        {
            const size_t idx = IndexOf(vec, item.mHandle);
            *item.mOwned = std::move(vec[idx]);
            vec.erase(vec.begin() + static_cast<std::ptrdiff_t>(idx));
        }
    }

    std::vector<OrderedItem<T>*> inserts;
    for (auto& item : items)
    {
        if (item.mFlagged && item.mTargetPresent)
        {
            inserts.push_back(&item);
        }
    }
    std::sort(inserts.begin(), inserts.end(), [](const OrderedItem<T>* a, const OrderedItem<T>* b)
        {
            return a->mTargetIdx < b->mTargetIdx;
        });
    for (auto* item : inserts)
    {
        const size_t idx = std::min(item->mTargetIdx, vec.size());
        vec.insert(vec.begin() + static_cast<std::ptrdiff_t>(idx), std::move(*item->mOwned));
    }
}

void Model::Apply(ModelEdit& edit, EditSide side)
{
    assert(!mOpenEdit && "apply while a transaction is open");
    if (edit.mSide == side)
    {
        return;
    }
    ApplySide(edit, side);
    edit.mSide = side;
}

bool Model::ApplySide(ModelEdit& edit, EditSide side)
{
    const bool forward = (side == EditSide::Forward);
    std::vector<std::function<void()>> events;

    // Objects, part 1: take out everything that has to leave its camera or move within it.
    struct ObjectPlan final
    {
        ModelEdit::ObjectEntry* mEntry = nullptr;
        const ModelEdit::ObjectState* mTarget = nullptr;
        bool mWasPresent = false;
        bool mFlagged = false;
    };
    std::vector<ObjectPlan> objectPlans;
    for (auto& e : edit.mObjects)
    {
        ObjectPlan plan;
        plan.mEntry = &e;
        plan.mTarget = forward ? &e.mAfter : &e.mBefore;
        plan.mWasPresent = (e.mOwned == nullptr);
        if (plan.mWasPresent)
        {
            const ModelEdit::ObjectState cur = SnapshotObject(e.mHandle);
            plan.mFlagged = !plan.mTarget->mPresent || cur.mCamX != plan.mTarget->mCamX || cur.mCamY != plan.mTarget->mCamY || cur.mIndex != plan.mTarget->mIndex;
        }
        else
        {
            plan.mFlagged = plan.mTarget->mPresent;
        }
        objectPlans.push_back(plan);
    }
    for (auto& plan : objectPlans)
    {
        if (plan.mWasPresent && plan.mFlagged)
        {
            for (auto& camera : mCameras)
            {
                auto& list = camera->mMapObjects;
                auto it = std::find_if(list.begin(), list.end(), [&](const UP_MapObjectBase& p)
                    {
                        return p.get() == plan.mEntry->mHandle;
                    });
                if (it != list.end())
                {
                    plan.mEntry->mOwned = std::move(*it);
                    list.erase(it);
                    break;
                }
            }
        }
    }

    // Cameras: they come and go with the map size, and have to be there before objects go in.
    std::vector<OrderedItem<EditorCamera>> cameraItems;
    for (auto& e : edit.mCameras)
    {
        const ModelEdit::CameraEntryState& target = forward ? e.mAfter : e.mBefore;
        OrderedItem<EditorCamera> item;
        item.mHandle = e.mHandle;
        item.mOwned = &e.mOwned;
        item.mTargetPresent = target.mExists;
        item.mTargetIdx = target.mIndex;
        cameraItems.push_back(item);
    }
    ApplyOrdered(mCameras, cameraItems);
    for (auto& e : edit.mCameras)
    {
        const ModelEdit::CameraEntryState& target = forward ? e.mAfter : e.mBefore;
        if (target.mExists)
        {
            assert(e.mOwned == nullptr);
            AssignState(*e.mHandle, target.mState);
        }
        else
        {
            assert(e.mHandle->mMapObjects.empty() && "a camera was removed while it still holds objects");
        }
        const int x = e.mX;
        const int y = e.mY;
        events.push_back([this, x, y]()
            {
                Notify([&](IModelObserver& o)
                    {
                        o.OnCameraChanged(x, y);
                    });
            });
    }

    // Objects, part 2: put back what has to be in a camera, ascending by index.
    std::vector<ObjectPlan*> inserts;
    for (auto& plan : objectPlans)
    {
        if (plan.mFlagged && plan.mTarget->mPresent)
        {
            inserts.push_back(&plan);
        }
    }
    std::sort(inserts.begin(), inserts.end(), [](const ObjectPlan* a, const ObjectPlan* b)
        {
            if (a->mTarget->mCamX != b->mTarget->mCamX)
            {
                return a->mTarget->mCamX < b->mTarget->mCamX;
            }
            if (a->mTarget->mCamY != b->mTarget->mCamY)
            {
                return a->mTarget->mCamY < b->mTarget->mCamY;
            }
            return a->mTarget->mIndex < b->mTarget->mIndex;
        });
    for (ObjectPlan* plan : inserts)
    {
        EditorCamera* pCamera = CameraAt(plan->mTarget->mCamX, plan->mTarget->mCamY);
        assert(pCamera && "the camera of an object is not in the model");
        auto& list = pCamera->mMapObjects;
        const size_t idx = std::min(plan->mTarget->mIndex, list.size());
        list.insert(list.begin() + static_cast<std::ptrdiff_t>(idx), std::move(plan->mEntry->mOwned));
    }
    for (auto& plan : objectPlans)
    {
        MapObjectBase* handle = plan.mEntry->mHandle;
        if (plan.mTarget->mPresent)
        {
            handle->AssignFrom(*plan.mTarget->mValues);
            if (plan.mWasPresent)
            {
                events.push_back([this, handle]()
                    {
                        Notify([&](IModelObserver& o)
                            {
                                o.OnObjectChanged(handle);
                            });
                    });
            }
            else
            {
                events.push_back([this, handle]()
                    {
                        Notify([&](IModelObserver& o)
                            {
                                o.OnObjectAdded(handle);
                            });
                    });
            }
        }
        else if (plan.mWasPresent)
        {
            events.push_back([this, handle]()
                {
                    Notify([&](IModelObserver& o)
                        {
                            o.OnObjectRemoved(handle);
                        });
                });
        }
    }

    // Collisions.
    std::vector<OrderedItem<CollisionObject>> lineItems;
    for (auto& e : edit.mCollisions)
    {
        const ModelEdit::CollisionState& target = forward ? e.mAfter : e.mBefore;
        OrderedItem<CollisionObject> item;
        item.mHandle = e.mHandle;
        item.mOwned = &e.mOwned;
        item.mTargetPresent = target.mPresent;
        item.mTargetIdx = target.mIndex;
        lineItems.push_back(item);
    }
    ApplyOrdered(mCollisions, lineItems);
    for (size_t i = 0; i < edit.mCollisions.size(); i++)
    {
        auto& e = edit.mCollisions[i];
        const ModelEdit::CollisionState& target = forward ? e.mAfter : e.mBefore;
        CollisionObject* handle = e.mHandle;
        if (target.mPresent)
        {
            handle->mId = target.mId;
            handle->mLine = target.mLine;
            const bool wasPresent = lineItems[i].mWasPresent;
            events.push_back([this, handle, wasPresent]()
                {
                    Notify([&](IModelObserver& o)
                        {
                            if (wasPresent)
                            {
                                o.OnCollisionChanged(handle);
                            }
                            else
                            {
                                o.OnCollisionAdded(handle);
                            }
                        });
                });
        }
        else if (lineItems[i].mWasPresent)
        {
            events.push_back([this, handle]()
                {
                    Notify([&](IModelObserver& o)
                        {
                            o.OnCollisionRemoved(handle);
                        });
                });
        }
    }

    // The path's own properties.
    if (edit.mPath)
    {
        mProperties = forward ? edit.mPath->mNew : edit.mPath->mOld;
        mColourInfoValid = false;
        events.push_back([this]()
            {
                Notify([&](IModelObserver& o)
                    {
                        o.OnPathPropertiesChanged();
                    });
            });
    }

    // Map size.
    if (edit.mSize)
    {
        mXSize = forward ? edit.mSize->mNewX : edit.mSize->mOldX;
        mYSize = forward ? edit.mSize->mNewY : edit.mSize->mOldY;
        events.push_back([this]()
            {
                Notify([&](IModelObserver& o)
                    {
                        o.OnMapSizeChanged();
                    });
            });
    }

    // Tell the views last, when the model is whole again.
    for (auto& event : events)
    {
        event();
    }
    return true;
}

// ---- Invariants -----------------------------------------------------------------------------

EditorCamera* Model::CameraForObject(const MapObjectBase& object) const
{
    // The camera that holds the middle of the rectangle, clamped to the grid.
    const int midX = static_cast<int>(std::lround(object.XPos() + ObjectWidth(object) / 2.0));
    const int midY = static_cast<int>(std::lround(object.YPos() + ObjectHeight(object) / 2.0));
    const int camX = GridPlacement::ClampCameraIndex(midX / static_cast<int>(CameraGridWidth()), mXSize);
    const int camY = GridPlacement::ClampCameraIndex(midY / static_cast<int>(CameraGridHeight()), mYSize);
    return CameraAt(camX, camY);
}

static Placement::Game PlacementGame(GameType game)
{
    return game == GameType::eAo ? Placement::Game::eAo : Placement::Game::eAe;
}

// The placement rule of a type, for an object: what it needs of the object (its scale).
struct ObjectPlacement final
{
    Placement::FloorRule mRule;
    bool mHalfScale = false;
};

template <typename TlvType>
static std::optional<ObjectPlacement> PlacementFor(Placement::Game game, const MapObjectBase& object, const Placement::Facts& facts = Placement::Facts())
{
    ObjectPlacement p;
    if (!Placement::RuleFor(game, TlvType::kClassName, facts, p.mRule))
    {
        return std::nullopt;
    }
    p.mHalfScale = static_cast<const TlvType*>(object.mBaseTlv)->mScale == relive::reliveScale::eHalf;
    return p;
}

// One case per type that has a rule in Placement::RuleFor (the editor reads the scale and the facts from the typed TLV, the converter from the json)
static std::optional<ObjectPlacement> PlacementOf(Placement::Game game, const MapObjectBase& object)
{
    switch (object.mBaseTlv->mTlvType)
    {
        case ReliveTypes::eSlig:
            return PlacementFor<relive::Path_Slig>(game, object);
        case ReliveTypes::eSlog:
            return PlacementFor<relive::Path_Slog>(game, object);
        case ReliveTypes::eScrab:
            return PlacementFor<relive::Path_Scrab>(game, object);
        case ReliveTypes::eParamite:
        {
            Placement::Facts facts;
            if (static_cast<const relive::Path_Paramite*>(object.mBaseTlv)->mEntranceType == relive::Path_Paramite::EntranceType::eSlightlyHigherSpawnSurpriseWeb)
            {
                facts["entrance_type"] = "slightly_higher_spawn_surprise_web";
            }
            return PlacementFor<relive::Path_Paramite>(game, object, facts);
        }
        case ReliveTypes::eMudokon:
        {
            const relive::Path_Mudokon& mud = *static_cast<const relive::Path_Mudokon*>(object.mBaseTlv);
            Placement::Facts facts;
            facts["job"] = mud.mJob == relive::Path_Mudokon::MudJobs::eChisle ? "chisle" : mud.mJob == relive::Path_Mudokon::MudJobs::eSitScrub ? "sit_scrub" : mud.mJob == relive::Path_Mudokon::MudJobs::eStandScrub ? "stand_scrub" : "other";
            facts["emotion"] = mud.mEmotion == relive::Path_Mudokon::Mud_TLV_Emotion::eWired ? "wired" : mud.mEmotion == relive::Path_Mudokon::Mud_TLV_Emotion::eSick ? "sick" : "other";
            return PlacementFor<relive::Path_Mudokon>(game, object, facts);
        }
        case ReliveTypes::eRingMudokon:
        {
            Placement::Facts facts;
            facts["action"] = static_cast<const relive::Path_RingMudokon*>(object.mBaseTlv)->mAction == relive::reliveSwitchOp::eSetTrue ? "set_true" : "other";
            return PlacementFor<relive::Path_RingMudokon>(game, object, facts);
        }
        case ReliveTypes::eLiftMudokon:
            return PlacementFor<relive::Path_LiftMudokon>(game, object);
        case ReliveTypes::eStatusLight:
        {
            Placement::Facts facts;
            facts["ignore_grid_snapping"] = static_cast<const relive::Path_StatusLight*>(object.mBaseTlv)->mIgnoreGridSnapping ? "true" : "false";
            return PlacementFor<relive::Path_StatusLight>(game, object, facts);
        }
        case ReliveTypes::eFleech:
        {
            Placement::Facts facts;
            facts["hanging"] = static_cast<const relive::Path_Fleech*>(object.mBaseTlv)->mHanging ? "true" : "false";
            return PlacementFor<relive::Path_Fleech>(game, object, facts);
        }
        case ReliveTypes::eGlukkon:
        {
            const relive::Path_Glukkon& glukkon = *static_cast<const relive::Path_Glukkon*>(object.mBaseTlv);
            Placement::Facts facts;
            // The editor does not know the game's global switches: a name is a switch that is set, a number is itself (0 = none)
            facts["spawn_switch_id"] = glukkon.mSpawnSwitchId.mName.empty() ? std::to_string(glukkon.mSpawnSwitchId.mId) : glukkon.mSpawnSwitchId.mName;
            facts["spawn_type"] = glukkon.mSpawnType == relive::Path_Glukkon::SpawnType::eFacingLeft ? "facing_left" : glukkon.mSpawnType == relive::Path_Glukkon::SpawnType::eFacingRight ? "facing_right" : "other";
            return PlacementFor<relive::Path_Glukkon>(game, object, facts);
        }
        case ReliveTypes::eDoor:
            return PlacementFor<relive::Path_Door>(game, object);
        case ReliveTypes::eWellLocal:
        case ReliveTypes::eWellExpress:
        {
            const relive::Path_WellBase& well = *static_cast<const relive::Path_WellBase*>(object.mBaseTlv);
            Placement::Facts facts;
            facts["anim_id"] = std::to_string(well.mAnimId);
            return object.mBaseTlv->mTlvType == ReliveTypes::eWellLocal ? PlacementFor<relive::Path_WellLocal>(game, object, facts) : PlacementFor<relive::Path_WellExpress>(game, object, facts);
        }
        case ReliveTypes::eMine:
            return PlacementFor<relive::Path_Mine>(game, object);
        case ReliveTypes::eUXB:
            return PlacementFor<relive::Path_UXB>(game, object);
        case ReliveTypes::eSlurg:
            return PlacementFor<relive::Path_Slurg>(game, object);
        case ReliveTypes::eCrawlingSlig:
            return PlacementFor<relive::Path_CrawlingSlig>(game, object);
        case ReliveTypes::eGreeter:
            return PlacementFor<relive::Path_Greeter>(game, object);
        case ReliveTypes::eMineCar:
            return PlacementFor<relive::Path_MineCar>(game, object);
        case ReliveTypes::eSlamDoor:
            return PlacementFor<relive::Path_SlamDoor>(game, object);
        case ReliveTypes::eLever:
            return PlacementFor<relive::Path_Lever>(game, object);
        case ReliveTypes::eWorkWheel:
            return PlacementFor<relive::Path_WorkWheel>(game, object);
        default:
            return std::nullopt;
    }
}

static Placement::Rect RectOf(const MapObjectBase& object)
{
    return {object.XPos(), object.YPos(), Model::ObjectWidth(object), Model::ObjectHeight(object)};
}

bool Model::HasPlacementRule(const MapObjectBase& object) const
{
    return PlacementOf(PlacementGame(mGame), object).has_value();
}

// The trap doors and lifts as floor lines at the top of their rectangles: a platform's resting line is a floor for anything placed on it (every one counts here, not
// only the ones the original game had made before the object: see Placement::PlaceOriginal)
static std::vector<Placement::Platform> PlatformsOf(Placement::Game game, const std::vector<UP_Camera>& cameras)
{
    std::vector<Placement::PlatformTlv> tlvs;
    for (const auto& camera : cameras)
    {
        for (const auto& object : camera->mMapObjects)
        {
            Placement::PlatformTlv tlv;
            switch (object->mBaseTlv->mTlvType)
            {
                case ReliveTypes::eTrapDoor:
                    tlv.mHalfScale = static_cast<const relive::Path_TrapDoor*>(object->mBaseTlv)->mScale == relive::reliveScale::eHalf;
                    break;
                case ReliveTypes::eLiftPoint:
                {
                    const relive::Path_LiftPoint& lift = *static_cast<const relive::Path_LiftPoint*>(object->mBaseTlv);
                    tlv.mHalfScale = lift.mScale == relive::reliveScale::eHalf;
                    tlv.mIsLift = true;
                    tlv.mLiftId = lift.mLiftPointId;
                    tlv.mIsStartPoint = lift.mIsStartPoint;
                    break;
                }
                default:
                    continue;
            }
            tlv.mKey = object->mBaseTlv->mId.ToString();
            tlv.mRect = {object->XPos(), object->YPos(), Model::ObjectWidth(*object), Model::ObjectHeight(*object)};
            tlv.mCameraX = camera->mX;
            tlv.mCameraY = camera->mY;
            tlvs.push_back(tlv);
        }
    }
    return Placement::PlatformsOf(game, tlvs);
}

static std::vector<PathLine> LinesOf(const std::vector<UP_CollisionObject>& collisions)
{
    std::vector<PathLine> lines;
    lines.reserve(collisions.size());
    for (const auto& line : collisions)
    {
        lines.push_back(line->mLine);
    }
    return lines;
}

// The trap doors and lifts the game has made when it makes this object count: it makes the things of a path in the order of their TLV ids, so an object whose ray goes through the line of
// a trap door made after it does not stand on it (a Fleech 20 above a later trap door stays at its top, as the spawn dump says). One definition for showing where the game puts an object and for
// placing one: an object that is added gets an id after all the others (NewTlvId), so it counts every platform the path has.
static std::vector<Placement::Platform> PlatformsMadeBefore(Placement::Game game, const std::vector<UP_Camera>& cameras, const MapObjectBase& object)
{
    const std::string key = object.mBaseTlv->mId.ToString();
    std::vector<Placement::Platform> platforms;
    for (const Placement::Platform& platform : PlatformsOf(game, cameras))
    {
        if (platform.mOrderKey < key)
        {
            platforms.push_back(platform);
        }
    }
    return platforms;
}

std::optional<Placement::Standing> Model::StandingOf(const MapObjectBase& object) const
{
    const std::optional<ObjectPlacement> p = PlacementOf(PlacementGame(mGame), object);
    if (!p)
    {
        return std::nullopt;
    }
    const EditorCamera* pCamera = CameraForObject(object);
    const s32 cameraLeft = pCamera ? pCamera->mX * static_cast<s32>(CameraGridWidth()) : 0;
    const Placement::Rect rect = RectOf(object);
    return Placement::StandingOf(PlacementGame(mGame), p->mRule, p->mHalfScale, rect, cameraLeft, LinesOf(mCollisions), PlatformsMadeBefore(PlacementGame(mGame), mCameras, object));
}

std::string Model::PlacementProblem(const MapObjectBase& object) const
{
    const std::optional<ObjectPlacement> p = PlacementOf(PlacementGame(mGame), object);
    if (!p)
    {
        return std::string();
    }
    const EditorCamera* pCamera = CameraForObject(object);
    const s32 cameraLeft = pCamera ? pCamera->mX * static_cast<s32>(CameraGridWidth()) : 0;
    return Placement::CheckStanding(PlacementGame(mGame), p->mRule, p->mHalfScale, RectOf(object), cameraLeft, LinesOf(mCollisions), PlatformsMadeBefore(PlacementGame(mGame), mCameras, object));
}

void Model::ApplyPlacement(MapObjectBase* pObject)
{
    const std::optional<ObjectPlacement> p = PlacementOf(PlacementGame(mGame), *pObject);
    if (!p)
    {
        return;
    }
    const EditorCamera* pCamera = CameraForObject(*pObject);
    const s32 cameraLeft = pCamera ? pCamera->mX * static_cast<s32>(CameraGridWidth()) : 0;
    const Placement::Result r = Placement::Place(PlacementGame(mGame), p->mRule, p->mHalfScale, RectOf(*pObject), cameraLeft, LinesOf(mCollisions), PlatformsMadeBefore(PlacementGame(mGame), mCameras, *pObject));
    if (r.mPlaced)
    {
        pObject->SetXPos(r.mRect.mX);
        pObject->SetYPos(r.mRect.mY);
        // A rectangle taller than the game's ray is long gets shorter (its bottom stays on the floor, see Placement::Place)
        pObject->mBaseTlv->mBottomRightY = static_cast<s16>(r.mRect.mH);
    }
}

int Model::SnapToFloor(const std::vector<MapObjectBase*>& objects)
{
    int moved = 0;
    for (MapObjectBase* pObject : objects)
    {
        assert(HasObject(pObject));
        if (!HasPlacementRule(*pObject))
        {
            continue;
        }
        TouchObject(pObject);
        const int x = pObject->XPos();
        const int y = pObject->YPos();
        const int height = ObjectHeight(*pObject);
        ApplyPlacement(pObject);
        if (x != pObject->XPos() || y != pObject->YPos() || height != ObjectHeight(*pObject))
        {
            moved++;
            NormalizeObject(pObject);
            Notify([&](IModelObserver& o)
                {
                    o.OnObjectChanged(pObject);
                });
        }
    }
    return moved;
}

void Model::NormalizeObject(MapObjectBase* pObject)
{
    ClampObjectGeometry(pObject);
    ApplyPlacement(pObject);
    ClampObjectGeometry(pObject);
    PlaceObjectInCamera(pObject);
}

void Model::ClampObjectGeometry(MapObjectBase* pObject)
{
    const u32 mapW = MapWidthPixels();
    const u32 mapH = MapHeightPixels();

    int width = std::max(ObjectWidth(*pObject), kMinObjectSize);
    int height = std::max(ObjectHeight(*pObject), kMinObjectSize);
    width = GridPlacement::ClampLengthToMapBounds(width, mapW);
    height = GridPlacement::ClampLengthToMapBounds(height, mapH);
    const int x = GridPlacement::ClampRangeStartToMapBounds(pObject->XPos(), width, mapW);
    const int y = GridPlacement::ClampRangeStartToMapBounds(pObject->YPos(), height, mapH);

    pObject->SetXPos(x);
    pObject->SetYPos(y);
    pObject->mBaseTlv->mBottomRightX = static_cast<s16>(width);
    pObject->mBaseTlv->mBottomRightY = static_cast<s16>(height);
}

void Model::PlaceObjectInCamera(MapObjectBase* pObject)
{
    EditorCamera* pTarget = CameraForObject(*pObject);
    assert(pTarget && "the map has no camera to put an object in");
    if (!pTarget)
    {
        return;
    }

    for (auto& camera : mCameras)
    {
        auto& list = camera->mMapObjects;
        auto it = std::find_if(list.begin(), list.end(), [&](const UP_MapObjectBase& p)
            {
                return p.get() == pObject;
            });
        if (it != list.end())
        {
            if (camera.get() != pTarget)
            {
                UP_MapObjectBase taken = std::move(*it);
                list.erase(it);
                pTarget->mMapObjects.push_back(std::move(taken));
            }
            return;
        }
    }
}

void Model::NormalizeCollision(CollisionObject* pLine)
{
    ClampLineGeometry(pLine);

    // A link is -1 or the id of another line that is in the model.
    const auto validLink = [&](int id)
    {
        return id == -1 || (id != pLine->mId && CollisionById(id) != nullptr);
    };
    if (!validLink(pLine->Next()))
    {
        pLine->SetNext(-1);
    }
    if (!validLink(pLine->Previous()))
    {
        pLine->SetPrevious(-1);
    }
}

void Model::ClampLineGeometry(CollisionObject* pLine)
{
    const GridPlacement::ClampedLine fitted = GridPlacement::FitLineToMapBounds(
        pLine->X1(), pLine->Y1(), pLine->X2(), pLine->Y2(), MapWidthPixels(), MapHeightPixels());
    pLine->SetX1(fitted.x1);
    pLine->SetY1(fitted.y1);
    pLine->SetX2(fitted.x2);
    pLine->SetY2(fitted.y2);
    pLine->CalculateLength();
}

// ---- Mutation API ---------------------------------------------------------------------------

bool Model::HasCamera(const EditorCamera* pCamera) const
{
    for (const auto& camera : mCameras)
    {
        if (camera.get() == pCamera)
        {
            return true;
        }
    }
    return false;
}

bool Model::HasObject(const MapObjectBase* pObject) const
{
    for (const auto& camera : mCameras)
    {
        for (const auto& obj : camera->mMapObjects)
        {
            if (obj.get() == pObject)
            {
                return true;
            }
        }
    }
    return false;
}

bool Model::HasCollision(const CollisionObject* pLine) const
{
    return std::any_of(mCollisions.begin(), mCollisions.end(), [&](const UP_CollisionObject& p)
        {
            return p.get() == pLine;
        });
}

CollisionObject* Model::CollisionById(int id) const
{
    for (const auto& line : mCollisions)
    {
        if (line->mId == id)
        {
            return line.get();
        }
    }
    return nullptr;
}

// An object that is added has no TLV id: it gets one that sorts after every other of the path (the game makes the things of a path in the order of their ids, and an object a user adds is the
// last), with the path and level of the others in front (an original's id is path, level and the offset of its TLV in the path)
void Model::AssignTlvIdIfNone(MapObjectBase* pObject) const
{
    if (pObject->mBaseTlv->mId.ToString() != Guid().ToString())
    {
        return;
    }
    std::string prefix = "0000";
    unsigned long highest = 0xE000 - 1;
    for (const auto& camera : mCameras)
    {
        for (const auto& object : camera->mMapObjects)
        {
            const std::string id = object->mBaseTlv->mId.ToString();
            if (id.size() > 9 && id[0] == '{')
            {
                prefix = id.substr(1, 4);
                highest = std::max(highest, std::stoul(id.substr(5, 4), nullptr, 16));
            }
        }
    }
    char text[64] = {};
    snprintf(text, sizeof(text), "{%s%04lX-00000000-00000000-00000000}", prefix.c_str(), std::min(highest + 1, 0xFFFFul));
    pObject->mBaseTlv->mId = Guid::FromString(text);
}

MapObjectBase* Model::AddObject(std::unique_ptr<MapObjectBase> pObject)
{
    assert(pObject);
    // A themed type that comes with no theme gets the one a file would give it on loading (ThemeSelection: by the level), so that what is saved and loaded again is the same
    {
        const nlohmann::json type = pObject->mBaseTlv->mTlvType;
        if (type.is_string() && ThemeSelection::HasTheme(type.get<std::string>()))
        {
            nlohmann::json j = pObject->SerializeObject();
            if (j.value("theme", std::string("x")).empty())
            {
                j["theme"] = ThemeSelection::For(mGame == GameType::eAo, mLevelName, type.get<std::string>());
                const auto& registry = MapObjectBase::GetEditorFactoryRegistry();
                const auto it = registry.find(pObject->mBaseTlv->mTlvType);
                if (it != registry.end() && it->second.mDeserializeFunc)
                {
                    pObject->AssignFrom(*it->second.mDeserializeFunc(j));
                }
            }
        }
    }
    MapObjectBase* p = pObject.get();
    AssignTlvIdIfNone(p);
    ModelEdit::ObjectEntry& entry = TouchObject(p);
    assert(!entry.mBefore.mPresent && "object is already in the model");
    entry.mOwned = std::move(pObject);

    // Clamp first, then put it in the camera that holds it.
    const u32 mapW = MapWidthPixels();
    const u32 mapH = MapHeightPixels();
    const int width = GridPlacement::ClampLengthToMapBounds(std::max(ObjectWidth(*p), kMinObjectSize), mapW);
    const int height = GridPlacement::ClampLengthToMapBounds(std::max(ObjectHeight(*p), kMinObjectSize), mapH);
    p->SetXPos(GridPlacement::ClampRangeStartToMapBounds(p->XPos(), width, mapW));
    p->SetYPos(GridPlacement::ClampRangeStartToMapBounds(p->YPos(), height, mapH));
    p->mBaseTlv->mBottomRightX = static_cast<s16>(width);
    p->mBaseTlv->mBottomRightY = static_cast<s16>(height);
    ApplyPlacement(p);
    ClampObjectGeometry(p);

    EditorCamera* pCamera = CameraForObject(*p);
    assert(pCamera && "the map has no camera to put an object in");
    pCamera->mMapObjects.push_back(std::move(entry.mOwned));

    Notify([&](IModelObserver& o)
        {
            o.OnObjectAdded(p);
        });
    return p;
}

void Model::RemoveObject(MapObjectBase* pObject)
{
    assert(HasObject(pObject));
    ModelEdit::ObjectEntry& entry = TouchObject(pObject);
    for (auto& camera : mCameras)
    {
        auto& list = camera->mMapObjects;
        auto it = std::find_if(list.begin(), list.end(), [&](const UP_MapObjectBase& p)
            {
                return p.get() == pObject;
            });
        if (it != list.end())
        {
            entry.mOwned = std::move(*it);
            list.erase(it);
            break;
        }
    }
    Notify([&](IModelObserver& o)
        {
            o.OnObjectRemoved(pObject);
        });
}

void Model::SetObjectRect(MapObjectBase* pObject, int x, int y, int width, int height)
{
    assert(HasObject(pObject));
    TouchObject(pObject);
    pObject->SetXPos(ClampS16(x));
    pObject->SetYPos(ClampS16(y));
    pObject->mBaseTlv->mBottomRightX = static_cast<s16>(ClampS16(width));
    pObject->mBaseTlv->mBottomRightY = static_cast<s16>(ClampS16(height));
    NormalizeObject(pObject);
    Notify([&](IModelObserver& o)
        {
            o.OnObjectChanged(pObject);
        });
}

void Model::EditObject(MapObjectBase* pObject, const std::function<void(MapObjectBase&)>& fn)
{
    assert(HasObject(pObject));
    TouchObject(pObject);
    const int x = pObject->XPos();
    const int y = pObject->YPos();
    const int width = ObjectWidth(*pObject);
    const int height = ObjectHeight(*pObject);
    fn(*pObject);

    // The rectangle is kept inside the map. Which camera holds the object is only worked out
    // again when the rectangle changed: an edit of some other field does not move an object
    // that a file has in a camera other than the one holding its middle.
    ClampObjectGeometry(pObject);
    if (x != pObject->XPos() || y != pObject->YPos() || width != ObjectWidth(*pObject) || height != ObjectHeight(*pObject))
    {
        PlaceObjectInCamera(pObject);
    }
    Notify([&](IModelObserver& o)
        {
            o.OnObjectChanged(pObject);
        });
}

void Model::MoveItems(const std::vector<MapObjectBase*>& objects, const std::vector<CollisionObject*>& lines, int dx, int dy)
{
    if (objects.empty() && lines.empty())
    {
        return;
    }

    bool haveBox = false;
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
    const auto include = [&](int l, int t, int r, int b)
    {
        left = haveBox ? std::min(left, l) : l;
        top = haveBox ? std::min(top, t) : t;
        right = haveBox ? std::max(right, r) : r;
        bottom = haveBox ? std::max(bottom, b) : b;
        haveBox = true;
    };
    for (MapObjectBase* pObject : objects)
    {
        assert(HasObject(pObject));
        TouchObject(pObject);
        include(pObject->XPos(), pObject->YPos(), pObject->XPos() + ObjectWidth(*pObject), pObject->YPos() + ObjectHeight(*pObject));
    }
    for (CollisionObject* pLine : lines)
    {
        assert(HasCollision(pLine));
        TouchCollision(pLine);
        include(std::min(pLine->X1(), pLine->X2()), std::min(pLine->Y1(), pLine->Y2()), std::max(pLine->X1(), pLine->X2()), std::max(pLine->Y1(), pLine->Y2()));
    }

    // The union box as one unit: whatever it is pushed back by, every member moves by the same.
    const int width = right - left;
    const int height = bottom - top;
    const int clampedLeft = GridPlacement::ClampRangeStartToMapBounds(left + dx, width, MapWidthPixels());
    const int clampedTop = GridPlacement::ClampRangeStartToMapBounds(top + dy, height, MapHeightPixels());
    const int moveX = clampedLeft - left;
    const int moveY = clampedTop - top;

    // The lines first: an object moved together with the floor it stands on is placed on the floor where it ends up
    for (CollisionObject* pLine : lines)
    {
        pLine->SetX1(pLine->X1() + moveX);
        pLine->SetY1(pLine->Y1() + moveY);
        pLine->SetX2(pLine->X2() + moveX);
        pLine->SetY2(pLine->Y2() + moveY);
        NormalizeCollision(pLine);
        Notify([&](IModelObserver& o)
            {
                o.OnCollisionChanged(pLine);
            });
    }
    for (MapObjectBase* pObject : objects)
    {
        pObject->SetXPos(pObject->XPos() + moveX);
        pObject->SetYPos(pObject->YPos() + moveY);
        // A picture position of the object's own (a security door's X and Y) goes with the rectangle, so the picture keeps its place against it
        pObject->TranslateOwnPosition(moveX, moveY);
        NormalizeObject(pObject);
        Notify([&](IModelObserver& o)
            {
                o.OnObjectChanged(pObject);
            });
    }
}

void Model::SetOwnPosition(MapObjectBase* pObject, int x, int y)
{
    assert(HasObject(pObject));
    TouchObject(pObject);
    pObject->SetOwnPosition(std::clamp(x, 0, static_cast<int>(MapWidthPixels())), std::clamp(y, 0, static_cast<int>(MapHeightPixels())));
    Notify([&](IModelObserver& o)
        {
            o.OnObjectChanged(pObject);
        });
}

void Model::ResizeObject(MapObjectBase* pObject, const ObjectEdges& edges)
{
    assert(HasObject(pObject));
    TouchObject(pObject);

    const u32 mapW = MapWidthPixels();
    const u32 mapH = MapHeightPixels();
    int left = pObject->XPos();
    int top = pObject->YPos();
    int right = left + ObjectWidth(*pObject);
    int bottom = top + ObjectHeight(*pObject);

    if (edges.mLeft)
    {
        left = std::min(GridPlacement::ClampPixelToMapBounds(ClampS16(*edges.mLeft), mapW), right - kMinObjectSize);
    }
    if (edges.mRight)
    {
        right = std::max(GridPlacement::ClampPixelToMapBounds(ClampS16(*edges.mRight), mapW), left + kMinObjectSize);
    }
    if (edges.mTop)
    {
        top = std::min(GridPlacement::ClampPixelToMapBounds(ClampS16(*edges.mTop), mapH), bottom - kMinObjectSize);
    }
    if (edges.mBottom)
    {
        bottom = std::max(GridPlacement::ClampPixelToMapBounds(ClampS16(*edges.mBottom), mapH), top + kMinObjectSize);
    }

    pObject->SetXPos(left);
    pObject->SetYPos(top);
    pObject->mBaseTlv->mBottomRightX = static_cast<s16>(right - left);
    pObject->mBaseTlv->mBottomRightY = static_cast<s16>(bottom - top);
    NormalizeObject(pObject);
    Notify([&](IModelObserver& o)
        {
            o.OnObjectChanged(pObject);
        });
}

void Model::ClampEverythingToMapBounds()
{
    for (const auto& camera : mCameras)
    {
        for (const auto& object : camera->mMapObjects)
        {
            ClampObjectGeometry(object.get());
        }
    }
    for (const auto& line : mCollisions)
    {
        ClampLineGeometry(line.get());
    }
}

void Model::SetCollisionEndpoint(CollisionObject* pLine, int endpoint, int x, int y)
{
    const int clampedX = GridPlacement::ClampPixelToMapBounds(ClampS16(x), MapWidthPixels());
    const int clampedY = GridPlacement::ClampPixelToMapBounds(ClampS16(y), MapHeightPixels());
    EditCollision(pLine, [&](CollisionObject& line)
        {
            if (endpoint == 1)
            {
                line.SetX1(clampedX);
                line.SetY1(clampedY);
            }
            else
            {
                line.SetX2(clampedX);
                line.SetY2(clampedY);
            }
        });
}

CollisionObject* Model::AddCollision(std::unique_ptr<CollisionObject> pLine)
{
    assert(pLine);
    CollisionObject* p = pLine.get();
    ModelEdit::CollisionEntry& entry = TouchCollision(p);
    assert(!entry.mBefore.mPresent && "line is already in the model");

    p->mId = NextCollisionId();
    p->SetNext(-1);
    p->SetPrevious(-1);
    NormalizeCollision(p);
    mCollisions.push_back(std::move(pLine));

    Notify([&](IModelObserver& o)
        {
            o.OnCollisionAdded(p);
        });
    return p;
}

CollisionObject* Model::AddCollision(int x1, int y1, int x2, int y2, eLineTypes type)
{
    auto pLine = std::make_unique<CollisionObject>(0);
    pLine->SetX1(ClampS16(x1));
    pLine->SetY1(ClampS16(y1));
    pLine->SetX2(ClampS16(x2));
    pLine->SetY2(ClampS16(y2));
    pLine->mLine.mLineType = type;
    return AddCollision(std::move(pLine));
}

void Model::RemoveCollision(CollisionObject* pLine)
{
    assert(HasCollision(pLine));

    // Links to this line would point at nothing.
    for (auto& other : mCollisions)
    {
        if (other.get() == pLine)
        {
            continue;
        }
        if (other->Next() == pLine->mId || other->Previous() == pLine->mId)
        {
            CollisionObject* pOther = other.get();
            TouchCollision(pOther);
            if (pOther->Next() == pLine->mId)
            {
                pOther->SetNext(-1);
            }
            if (pOther->Previous() == pLine->mId)
            {
                pOther->SetPrevious(-1);
            }
            Notify([&](IModelObserver& o)
                {
                    o.OnCollisionChanged(pOther);
                });
        }
    }

    ModelEdit::CollisionEntry& entry = TouchCollision(pLine);
    for (auto it = mCollisions.begin(); it != mCollisions.end(); ++it)
    {
        if (it->get() == pLine)
        {
            entry.mOwned = std::move(*it);
            mCollisions.erase(it);
            break;
        }
    }
    Notify([&](IModelObserver& o)
        {
            o.OnCollisionRemoved(pLine);
        });
}

void Model::SetCollisionLine(CollisionObject* pLine, int x1, int y1, int x2, int y2)
{
    EditCollision(pLine, [&](CollisionObject& line)
        {
            line.SetX1(ClampS16(x1));
            line.SetY1(ClampS16(y1));
            line.SetX2(ClampS16(x2));
            line.SetY2(ClampS16(y2));
        });
}

void Model::EditCollision(CollisionObject* pLine, const std::function<void(CollisionObject&)>& fn)
{
    assert(HasCollision(pLine));
    TouchCollision(pLine);
    const int next = pLine->Next();
    const int previous = pLine->Previous();
    fn(*pLine);

    // The ends stay inside the map and the length is recalculated. A link is only checked when this
    // edit changed it: a line a file left with some odd link keeps it until someone edits the link.
    ClampLineGeometry(pLine);
    const auto validLink = [&](int id)
    {
        return id == -1 || (id != pLine->mId && CollisionById(id) != nullptr);
    };
    if (pLine->Next() != next && !validLink(pLine->Next()))
    {
        pLine->SetNext(-1);
    }
    if (pLine->Previous() != previous && !validLink(pLine->Previous()))
    {
        pLine->SetPrevious(-1);
    }
    Notify([&](IModelObserver& o)
        {
            o.OnCollisionChanged(pLine);
        });
}

void Model::SetCollisionLinks(CollisionObject* pLine, int next, int previous)
{
    EditCollision(pLine, [&](CollisionObject& line)
        {
            line.SetNext(next);
            line.SetPrevious(previous);
        });
}

bool Model::SetCamera(int x, int y, const CameraState& state)
{
    EditorCamera* pCamera = CameraAt(x, y);
    if (!pCamera)
    {
        return false;
    }
    TouchCamera(pCamera);
    AssignState(*pCamera, state);
    Notify([&](IModelObserver& o)
        {
            o.OnCameraChanged(x, y);
        });
    return true;
}

void Model::SetMapSize(u32 xSize, u32 ySize)
{
    xSize = std::max<u32>(xSize, 1);
    ySize = std::max<u32>(ySize, 1);
    assert(mOpenEdit && "model changed outside a transaction");
    if (xSize == mXSize && ySize == mYSize)
    {
        return;
    }
    TouchSize();

    // The cells that go and the cells that come.
    struct CellChange final
    {
        int x;
        int y;
        bool mAdd;
    };
    std::vector<CellChange> changes;
    const u32 maxX = std::max(mXSize, xSize);
    const u32 maxY = std::max(mYSize, ySize);
    for (u32 x = 0; x < maxX; x++)
    {
        for (u32 y = 0; y < maxY; y++)
        {
            const bool inOld = x < mXSize && y < mYSize;
            const bool inNew = x < xSize && y < ySize;
            if (inOld && !inNew)
            {
                changes.push_back({static_cast<int>(x), static_cast<int>(y), false});
            }
            else if (!inOld && inNew)
            {
                changes.push_back({static_cast<int>(x), static_cast<int>(y), true});
            }
        }
    }

    // Cameras that go take their objects with them.
    for (const auto& change : changes)
    {
        if (change.mAdd)
        {
            continue;
        }
        EditorCamera* pCamera = CameraAt(change.x, change.y);
        if (!pCamera)
        {
            continue;
        }
        std::vector<MapObjectBase*> objects;
        for (const auto& obj : pCamera->mMapObjects)
        {
            objects.push_back(obj.get());
        }
        for (MapObjectBase* pObject : objects)
        {
            RemoveObject(pObject);
        }

        ModelEdit::CameraEntry& entry = TouchCamera(pCamera);
        for (auto it = mCameras.begin(); it != mCameras.end(); ++it)
        {
            if (it->get() == pCamera)
            {
                entry.mOwned = std::move(*it);
                mCameras.erase(it);
                break;
            }
        }
        Notify([&](IModelObserver& o)
            {
                o.OnCameraChanged(change.x, change.y);
            });
    }

    mXSize = xSize;
    mYSize = ySize;

    for (const auto& change : changes)
    {
        if (!change.mAdd)
        {
            continue;
        }
        auto camera = std::make_unique<EditorCamera>();
        camera->mX = change.x;
        camera->mY = change.y;
        EditorCamera* pCamera = camera.get();
        TouchCamera(pCamera);
        mCameras.push_back(std::move(camera));
        Notify([&](IModelObserver& o)
            {
                o.OnCameraChanged(change.x, change.y);
            });
    }

    // What is left has to fit the new bounds.
    std::vector<MapObjectBase*> objects;
    for (const auto& camera : mCameras)
    {
        for (const auto& obj : camera->mMapObjects)
        {
            objects.push_back(obj.get());
        }
    }
    for (MapObjectBase* pObject : objects)
    {
        // Touch first so the edit remembers the state from before the clamp.
        TouchObject(pObject);
        const ModelEdit::ObjectState before = SnapshotObject(pObject);
        const int x = pObject->XPos();
        const int y = pObject->YPos();
        const int width = ObjectWidth(*pObject);
        const int height = ObjectHeight(*pObject);

        // Only the rectangle is clamped; the camera is only worked out again for an object whose
        // rectangle had to change (an object a file has in a camera other than the one holding its
        // middle stays there).
        ClampObjectGeometry(pObject);
        if (x != pObject->XPos() || y != pObject->YPos() || width != ObjectWidth(*pObject) || height != ObjectHeight(*pObject))
        {
            PlaceObjectInCamera(pObject);
        }

        const ModelEdit::ObjectState after = SnapshotObject(pObject);
        if (before.mCamX != after.mCamX || before.mCamY != after.mCamY || !SameObjectValues(*before.mValues, *after.mValues))
        {
            Notify([&](IModelObserver& o)
                {
                    o.OnObjectChanged(pObject);
                });
        }
    }
    for (const auto& line : mCollisions)
    {
        CollisionObject* pLine = line.get();
        TouchCollision(pLine);
        const PathLine before = pLine->mLine;
        NormalizeCollision(pLine);
        if (!SameLine(before, pLine->mLine))
        {
            Notify([&](IModelObserver& o)
                {
                    o.OnCollisionChanged(pLine);
                });
        }
    }

    Notify([&](IModelObserver& o)
        {
            o.OnMapSizeChanged();
        });
}
