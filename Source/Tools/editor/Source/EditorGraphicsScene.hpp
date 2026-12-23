#pragma once

#include <QGraphicsScene>
#include <QKeyEvent>
#include "TransparencySettings.hpp"
#include "SelectionHandle.hpp"
#include "Selection.hpp"
#include "../../relive_lib/ShadowZoneColour.hpp"
#include <map>
#include <memory>
#include <vector>

class ResizeableArrowItem;
class ResizeableRectItem;
class CameraGraphicsItem;
class CameraLayersItem;
class EditorTab;
struct EditorCamera;
class Model;
class QGraphicsLineItem;
class MapObjectBase;
class CollisionObject;
class SceneModelObserver;
class SceneSelectionObserver;
struct PendingEdit;

class EditorGraphicsScene final : public QGraphicsScene
{
    Q_OBJECT
public:
    const std::map<std::pair<int, int>, CameraGraphicsItem*>& CameraItems() const
    {
        return mCameraItems;
    }
    // The layers are drawn (sprites and the option on) or not
    void SetLayersShown(bool shown);
    bool LayersShown() const
    {
        return mLayersShown;
    }
    // What the foreground layer does to the sprites: in the game's order (0), dimmed so what is under it shows (1, the default), or not drawn (2). The layer is only ever a preview: the objects' outlines,
    // lines, camera labels and links are above it (EditorInfoLayer)
    void SetForegroundMode(int mode);
    int ForegroundMode() const
    {
        return mForegroundMode;
    }
    // A previewed object changed (the motion preview)
    void ObjectPreviewChanged();
    // The shadow zones of the path as the game prepares them (ShadowZoneColour), rebuilt whenever one is added, removed or changed; the sprites inside them are drawn with their colour
    const std::vector<ShadowZoneColour::Prepared>& ShadowZones() const
    {
        return mShadowZones;
    }
    void ShadowZonesChanged();
    // The view's zoom changed: what is drawn in screen pixels (the collision lines' strokes) is worked out again
    void ViewScaleChanged();

    explicit EditorGraphicsScene(EditorTab* pTab);
    ~EditorGraphicsScene();

    // Creates the camera, map object and collision line items of the model and from then on keeps
    // the map object and line items in step with it: an item is created when the model tells it
    // an entity was added, removed from the scene when it was removed (it is kept, not deleted,
    // so that undoing the removal shows the very same item again - commands that have not been
    // converted yet may hold pointers to items), and deleted when the model tells it the entity
    // itself is gone. The scene owns every map object and line item; nothing else creates them.
    void BuildFromModel(const QString& pathDirectory);

    // Selection as handles. An item is only found for an entity that is in the model and has an
    // item in this scene right now.
    SelectionHandle HandleOf(const QGraphicsItem* pItem) const;
    std::vector<SelectionHandle> HandlesOf(const QList<QGraphicsItem*>& items) const;
    std::vector<SelectionHandle> SelectedHandles() const;
    QGraphicsItem* ItemOf(const SelectionHandle& handle) const;
    // Makes exactly these the selection (handles that no longer exist are skipped). The items
    // follow the tab's Selection: this sets it.
    void SetSelection(const std::vector<SelectionHandle>& handles);

    // Dragging and resizing. The first mouse move after a press calls EnsureGeometryEdit(), which
    // opens a model edit (and returns true); every move after that goes into the same edit; the
    // release commits it as one undo step and Escape or losing focus rolls it back. Once rolled
    // back it returns false until the next press, so the rest of that drag does nothing.
    bool EnsureGeometryEdit();
    // A drag moved the position an object keeps of its own (a picture's), not its rectangle: the undo step says so
    void MarkOwnPositionMoved()
    {
        mOwnPositionMoved = true;
    }
    // Moves everything selected by (dx, dy) as one group (the model clamps the group to the map).
    void MoveSelectionBy(int dx, int dy);
    void CancelGeometryEdit();
    bool IsGeometryEditOpen() const;

    // The object is about to die (the edit that owned it is going), so its item can go.
    void DiscardItemFor(MapObjectBase* pObject);
    // The same for a command that put items back/took them out of the scene itself.
    ResizeableRectItem* ItemForObject(const MapObjectBase* pObject) const;

    void UpdateSceneRect();

    CameraGraphicsItem* CameraAt(int x, int y);

    // Deletes the current selection (undoable, see EditorTab::DeleteItems). Shared by the Delete
    // key (keyPressEvent) and action_delete_selected_items so both go through the same path.
    // No-op if nothing is selected.
    void DeleteSelectedItems();

    TransparencySettings& GetTransparencySettings();

    void SyncTransparencySettings();
    void ToggleGrid();

    // Click-to-place tool for adding a collision line: click one endpoint, move the mouse (a
    // semi-transparent ghost line follows the cursor), click the second endpoint to commit.
    // Cancelled - with no command ever pushed - by Escape, the mouse leaving the view, or the
    // view losing focus (e.g. alt-tabbing away, switching tabs, minimizing): nothing is
    // committed to the model/undo stack until the second click, so there's no state worth
    // preserving across an interruption, unlike an in-progress drag or a modal dialog.
    void BeginPlaceCollisionLine();
    void CancelPlaceCollisionLine();
    bool IsPlacingCollisionLine() const
    {
        return mPlacingCollisionLine;
    }


signals:
    void SelectionChanged(QList<QGraphicsItem*> oldItems, QList<QGraphicsItem*> newItems);
    // So EditorMainWindow can keep actionAdd_collision's checked ("depressed") state in sync,
    // however placement starts or ends (the button, or a cancel via Escape/focus-loss/mouse-leave).
    void PlacingCollisionLineChanged(bool placing);
private:
    void mousePressEvent(QGraphicsSceneMouseEvent* pEvent) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* pEvent) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* pEvent) override;

    void keyPressEvent(QKeyEvent* keyEvent) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* pEvent) override;

    void CreateBackgroundBrush();

    void HandlePlaceCollisionLineClick(QPointF scenePos);

private:
    friend class SceneModelObserver;
    friend class SceneSelectionObserver;

    // The items' selected state to the tab's Selection (a click, a rubber band) and back.
    void SyncSelectionFromItems();
    // The lines or platforms changed: the objects drawn where the game will put them are worked out again
    void DisplayDependenciesChanged();
    void ApplySelectionToItems();

    // Makes the camera item of a cell match the model: created for a cell that has a camera,
    // deleted for one that has not (the map got smaller), repainted either way.
    void SyncCameraItem(int x, int y);
    void AddItemForObject(MapObjectBase* pObject);
    void RemoveItemForObject(MapObjectBase* pObject);
    void AddItemForLine(CollisionObject* pLine);
    void RemoveItemForLine(CollisionObject* pLine);

    EditorTab* mTab = nullptr;
    std::unique_ptr<SceneModelObserver> mObserver;
    std::unique_ptr<SceneSelectionObserver> mSelectionObserver;
    bool mSyncingSelection = false;
    // Every map object and line item the scene owns: in the scene, or taken out of it and kept
    // for when the entity comes back (item->scene() is null then).
    std::map<const MapObjectBase*, ResizeableRectItem*> mRectItems;
    bool mOwnPositionMoved = false;
    std::map<const CollisionObject*, ResizeableArrowItem*> mLineItems;
    // The camera item of each cell of the grid.
    std::map<std::pair<int, int>, CameraGraphicsItem*> mCameraItems;
    // The layers of the camera pictures, over the sprites (see CameraLayersItem); owned by the scene
    std::vector<ShadowZoneColour::Prepared> mShadowZones;
    bool mLayersShown = false;
    int mForegroundMode = 1;
    class EditorInfoLayer* mInfoLayer = nullptr;
    CameraLayersItem* mBackgroundLayers = nullptr;
    CameraLayersItem* mForegroundLayers = nullptr;
    QList<QGraphicsItem*> mOldSelection;

    // What a drag changes, from its first move to the release.
    struct DragStart final
    {
        SelectionHandle mHandle;
        // A rectangle, or a line's x1, y1, x2, y2.
        int mA = 0;
        int mB = 0;
        int mC = 0;
        int mD = 0;
    };
    void CommitGeometryEdit();
    QString GeometryEditText() const;
    std::unique_ptr<PendingEdit> mGeometryEdit;
    std::vector<DragStart> mDragStart;
    bool mGeometryEditCancelled = false;
    bool mLeftButtonDown = false;
    TransparencySettings mTransparencySettings;
    bool mGridEnabled = false;

    bool mPlacingCollisionLine = false;
    bool mHaveCollisionLineFirstPoint = false;
    QPointF mCollisionLineFirstPoint;
    QGraphicsLineItem* mCollisionLineGhost = nullptr;
};
