#pragma once

class MapObjectBase;
class CollisionObject;
struct EditorCamera;

// What a selected scene item stands for: the model entity it shows. Selection is kept as
// handles, not QGraphicsItem pointers, so it stays valid when the scene recreates items; a handle
// whose entity is gone is simply skipped when it is resolved (EditorGraphicsScene::ItemOf).
struct SelectionHandle final
{
    MapObjectBase* mObject = nullptr;
    CollisionObject* mLine = nullptr;
    // A camera cell, selected by its name label (it shows the camera's properties; it is not a scene item and rubber band selection never takes it)
    EditorCamera* mCamera = nullptr;

    bool operator==(const SelectionHandle& rhs) const
    {
        return mObject == rhs.mObject && mLine == rhs.mLine && mCamera == rhs.mCamera;
    }
    bool operator!=(const SelectionHandle& rhs) const
    {
        return !(*this == rhs);
    }
};
