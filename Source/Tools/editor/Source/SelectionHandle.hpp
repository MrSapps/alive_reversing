#pragma once

class MapObjectBase;
class CollisionObject;

// What a selected scene item stands for: the model entity it shows. Selection is kept as
// handles, not QGraphicsItem pointers, so it stays valid when the scene recreates items; a handle
// whose entity is gone is simply skipped when it is resolved (EditorGraphicsScene::ItemOf).
struct SelectionHandle final
{
    MapObjectBase* mObject = nullptr;
    CollisionObject* mLine = nullptr;

    bool operator==(const SelectionHandle& rhs) const
    {
        return mObject == rhs.mObject && mLine == rhs.mLine;
    }
    bool operator!=(const SelectionHandle& rhs) const
    {
        return !(*this == rhs);
    }
};
