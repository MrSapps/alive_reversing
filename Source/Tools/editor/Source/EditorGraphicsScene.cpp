#include "EditorGraphicsScene.hpp"
#include "LinkOverlay.hpp"
#include "EditorInfoLayer.hpp"
#include "PendingEdit.hpp"
#include "CameraLayersItem.hpp"
#include "CollisionObject.hpp"
#include <QPainter>
#include <QDebug>
#include <QGraphicsSceneMouseEvent>
#include "ResizeableArrowItem.hpp"
#include "ResizeableRectItem.hpp"
#include "CameraGraphicsItem.hpp"
#include "EditorTab.hpp"
#include "Model.hpp"
#include <QUndoCommand>
#include <QFileInfo>
#include <QCoreApplication>
#include <QGraphicsLineItem>
#include <QGraphicsView>
#include <QPen>
#include <QKeyEvent>

// Lets the scene follow the model without the scene itself being an observer in the header.
class SceneModelObserver final : public IModelObserver
{
public:
    explicit SceneModelObserver(EditorGraphicsScene& scene)
        : mScene(scene)
    {
    }

    void OnLevelFactsChanged() override
    {
        mScene.update(); // (the level's tints: the sprites are drawn again with them)
    }
    void OnPathPropertiesChanged() override
    {
        mScene.update();
    }

    void OnObjectAdded(MapObjectBase* pObject) override
    {
        mScene.AddItemForObject(pObject);
        if (pObject->mBaseTlv->mTlvType == ReliveTypes::eShadowZone)
        {
            mScene.ShadowZonesChanged();
        }
        if (pObject->mBaseTlv->mTlvType == ReliveTypes::eTrapDoor || pObject->mBaseTlv->mTlvType == ReliveTypes::eLiftPoint)
        {
            mScene.DisplayDependenciesChanged();
        }
    }
    void OnObjectRemoved(MapObjectBase* pObject) override
    {
        mScene.RemoveItemForObject(pObject);
        if (pObject->mBaseTlv->mTlvType == ReliveTypes::eShadowZone)
        {
            mScene.ShadowZonesChanged();
        }
        if (pObject->mBaseTlv->mTlvType == ReliveTypes::eTrapDoor || pObject->mBaseTlv->mTlvType == ReliveTypes::eLiftPoint)
        {
            mScene.DisplayDependenciesChanged();
        }
    }
    void OnObjectChanged(MapObjectBase* pObject) override
    {
        if (ResizeableRectItem* pItem = mScene.ItemForObject(pObject))
        {
            // Takes the geometry from the model.
            pItem->SyncFromModel();
        }
        // A trap door or a lift is a floor (and a lift's own place) for the objects whose display place looks at it
        if (pObject->mBaseTlv->mTlvType == ReliveTypes::eTrapDoor || pObject->mBaseTlv->mTlvType == ReliveTypes::eLiftPoint)
        {
            mScene.DisplayDependenciesChanged();
        }
        // The sprites inside a shadow zone follow the zone (its rectangle and its colour)
        if (pObject->mBaseTlv->mTlvType == ReliveTypes::eShadowZone)
        {
            mScene.ShadowZonesChanged();
        }
        // A drill's motion preview follows its fields
        if (pObject->mBaseTlv->mTlvType == ReliveTypes::eDrill)
        {
            mScene.ObjectPreviewChanged();
        }
    }
    void OnObjectDestroyed(MapObjectBase* pObject) override
    {
        mScene.DiscardItemFor(pObject);
    }

    void OnCollisionAdded(CollisionObject* pLine) override
    {
        mScene.AddItemForLine(pLine);
        mScene.DisplayDependenciesChanged();
    }
    void OnCollisionRemoved(CollisionObject* pLine) override
    {
        mScene.RemoveItemForLine(pLine);
        mScene.DisplayDependenciesChanged();
    }
    void OnCollisionChanged(CollisionObject* pLine) override
    {
        auto it = mScene.mLineItems.find(pLine);
        if (it != mScene.mLineItems.end())
        {
            it->second->SyncFromModel();
        }
        mScene.DisplayDependenciesChanged();
    }
    void OnCameraChanged(int x, int y) override
    {
        mScene.SyncCameraItem(x, y);
    }
    void OnMapSizeChanged() override
    {
        mScene.UpdateSceneRect();
    }
    void OnCollisionDestroyed(CollisionObject* pLine) override
    {
        auto it = mScene.mLineItems.find(pLine);
        if (it != mScene.mLineItems.end())
        {
            ResizeableArrowItem* pItem = it->second;
            mScene.mLineItems.erase(it);
            delete pItem;
        }
    }

private:
    EditorGraphicsScene& mScene;
};

// Lets the scene follow the tab's Selection.
class SceneSelectionObserver final : public ISelectionObserver
{
public:
    SceneSelectionObserver(EditorGraphicsScene& scene, Selection& selection)
        : mScene(scene), mSelection(&selection)
    {
    }

    ~SceneSelectionObserver()
    {
        if (mSelection)
        {
            mSelection->RemoveObserver(this);
        }
    }

    void OnSelectionChanged() override
    {
        mScene.ApplySelectionToItems();
    }

    void OnSelectionDestroyed() override
    {
        mSelection = nullptr;
    }

private:
    EditorGraphicsScene& mScene;
    Selection* mSelection = nullptr;
};

EditorGraphicsScene::EditorGraphicsScene(EditorTab* pTab)
    : mTab(pTab)
{
    ToggleGrid();

    mBackgroundLayers = new CameraLayersItem(this, false);
    mForegroundLayers = new CameraLayersItem(this, true);
    addItem(mBackgroundLayers);
    addItem(mForegroundLayers);
    mInfoLayer = new EditorInfoLayer(this);
    addItem(mInfoLayer);

    mSelectionObserver = std::make_unique<SceneSelectionObserver>(*this, mTab->GetSelection());
    mTab->GetSelection().AddObserver(mSelectionObserver.get());
    connect(this, &QGraphicsScene::selectionChanged, this, &EditorGraphicsScene::SyncSelectionFromItems);
}

EditorGraphicsScene::~EditorGraphicsScene()
{
    disconnect(this, &QGraphicsScene::selectionChanged, this, &EditorGraphicsScene::SyncSelectionFromItems);

    // A drag still open goes back to how it was (PendingEdit rolls back when it is dropped).
    mGeometryEdit.reset();

    if (mObserver)
    {
        mTab->GetModel().RemoveObserver(mObserver.get());
    }

    // The items that are in the scene go with the scene; the ones kept out of it are ours.
    for (auto& [pObject, pItem] : mRectItems)
    {
        if (!pItem->scene())
        {
            delete pItem;
        }
    }
    for (auto& [pLine, pItem] : mLineItems)
    {
        if (!pItem->scene())
        {
            delete pItem;
        }
    }
}

void EditorGraphicsScene::BuildFromModel(const QString& pathDirectory)
{
    Model& model = mTab->GetModel();

    for (u32 x = 0; x < model.XSize(); x++)
    {
        for (u32 y = 0; y < model.YSize(); y++)
        {
            EditorCamera* pCam = model.CameraAt(x, y);
            auto pCameraGraphicsItem = mTab->MakeCameraGraphicsItem(pCam, model.CameraGridWidth() * x, y * model.CameraGridHeight(), model.CameraGridWidth(), model.CameraGridHeight());
            pCameraGraphicsItem->Load(pathDirectory, [this](const QString& file)
                {
                    return mTab->CreateImageFromFile(file);
                });
            addItem(pCameraGraphicsItem);
            mCameraItems[{static_cast<int>(x), static_cast<int>(y)}] = pCameraGraphicsItem;

            if (pCam)
            {
                for (auto& mapObj : pCam->mMapObjects)
                {
                    AddItemForObject(mapObj.get());
                }
            }
        }
    }

    for (auto& collision : model.CollisionItems())
    {
        AddItemForLine(collision.get());
    }

    UpdateSceneRect();

    mObserver = std::make_unique<SceneModelObserver>(*this);
    model.AddObserver(mObserver.get());

    ShadowZonesChanged();
}

void EditorGraphicsScene::AddItemForObject(MapObjectBase* pObject)
{
    auto it = mRectItems.find(pObject);
    if (it != mRectItems.end())
    {
        // Back again: the same item, taken from the model's values.
        if (!it->second->scene())
        {
            addItem(it->second);
        }
        it->second->SyncFromModel();
        return;
    }
    ResizeableRectItem* pItem = mTab->MakeResizeableRectItem(pObject);
    mRectItems[pObject] = pItem;
    addItem(pItem);
}

void EditorGraphicsScene::RemoveItemForObject(MapObjectBase* pObject)
{
    auto it = mRectItems.find(pObject);
    if (it != mRectItems.end() && it->second->scene())
    {
        it->second->setSelected(false);
        removeItem(it->second);
    }
}

void EditorGraphicsScene::AddItemForLine(CollisionObject* pLine)
{
    auto it = mLineItems.find(pLine);
    if (it != mLineItems.end())
    {
        if (!it->second->scene())
        {
            addItem(it->second);
        }
        it->second->SyncFromModel();
        return;
    }
    ResizeableArrowItem* pItem = mTab->MakeResizeableArrowItem(pLine);
    mLineItems[pLine] = pItem;
    addItem(pItem);
}

void EditorGraphicsScene::RemoveItemForLine(CollisionObject* pLine)
{
    auto it = mLineItems.find(pLine);
    if (it != mLineItems.end() && it->second->scene())
    {
        it->second->setSelected(false);
        removeItem(it->second);
    }
}

void EditorGraphicsScene::DiscardItemFor(MapObjectBase* pObject)
{
    auto it = mRectItems.find(pObject);
    if (it != mRectItems.end())
    {
        ResizeableRectItem* pItem = it->second;
        mRectItems.erase(it);
        // Deleting an item that is in the scene removes it first.
        delete pItem;
    }
}

ResizeableRectItem* EditorGraphicsScene::ItemForObject(const MapObjectBase* pObject) const
{
    auto it = mRectItems.find(pObject);
    return it != mRectItems.end() ? it->second : nullptr;
}

SelectionHandle EditorGraphicsScene::HandleOf(const QGraphicsItem* pItem) const
{
    SelectionHandle handle;
    if (auto* pRect = qgraphicsitem_cast<const ResizeableRectItem*>(pItem))
    {
        handle.mObject = pRect->GetMapObject();
    }
    else if (auto* pArrow = qgraphicsitem_cast<const ResizeableArrowItem*>(pItem))
    {
        handle.mLine = pArrow->GetCollisionItem();
    }
    return handle;
}

std::vector<SelectionHandle> EditorGraphicsScene::HandlesOf(const QList<QGraphicsItem*>& items) const
{
    std::vector<SelectionHandle> handles;
    for (const QGraphicsItem* pItem : items)
    {
        const SelectionHandle handle = HandleOf(pItem);
        if (handle.mObject || handle.mLine)
        {
            handles.push_back(handle);
        }
    }
    return handles;
}

std::vector<SelectionHandle> EditorGraphicsScene::SelectedHandles() const
{
    return mTab->GetSelection().Handles();
}

void EditorGraphicsScene::ViewScaleChanged()
{
    for (auto& entry : mLineItems)
    {
        entry.second->ViewScaleChanged();
    }
    for (auto& entry : mRectItems)
    {
        entry.second->ViewScaleChanged();
    }
}

void EditorGraphicsScene::DisplayDependenciesChanged()
{
    for (auto& entry : mRectItems)
    {
        entry.second->DisplayDependenciesChanged();
    }
}

void EditorGraphicsScene::SyncSelectionFromItems()
{
    if (!mSyncingSelection)
    {
        mTab->GetSelection().Set(HandlesOf(selectedItems()));
    }
}

void EditorGraphicsScene::ApplySelectionToItems()
{
    // Items follow the selection; the change of their state is not a new selection.
    mSyncingSelection = true;
    clearSelection();
    for (const SelectionHandle& handle : mTab->GetSelection().Handles())
    {
        if (QGraphicsItem* pItem = ItemOf(handle))
        {
            pItem->setSelected(true);
        }
    }
    mSyncingSelection = false;
}

QGraphicsItem* EditorGraphicsScene::ItemOf(const SelectionHandle& handle) const
{
    QGraphicsItem* pItem = nullptr;
    if (handle.mObject)
    {
        pItem = ItemForObject(handle.mObject);
    }
    else if (handle.mLine)
    {
        auto it = mLineItems.find(handle.mLine);
        pItem = it != mLineItems.end() ? it->second : nullptr;
    }
    // Not in the scene: the entity is out of the model (or a command has taken it out).
    return (pItem && pItem->scene() == this) ? pItem : nullptr;
}

void EditorGraphicsScene::SetSelection(const std::vector<SelectionHandle>& handles)
{
    std::vector<SelectionHandle> existing;
    for (const SelectionHandle& handle : handles)
    {
        if (ItemOf(handle))
        {
            existing.push_back(handle);
        }
    }
    mTab->GetSelection().Set(existing);
}

void EditorGraphicsScene::UpdateSceneRect()
{
    const int kXMargin = 100;
    const int kYMargin = 100;
    const auto& model = mTab->GetModel();
    setSceneRect(-kXMargin, -kYMargin, (model.CameraGridWidth() * model.XSize()) + (kXMargin * 2), (model.CameraGridHeight() * model.YSize()) + (kYMargin * 2));
}

void EditorGraphicsScene::ShadowZonesChanged()
{
    // The zones as the game's ShadowZone constructor prepares them: the editor's TLV has the rectangle's size in its bottom right fields
    mShadowZones.clear();
    for (const auto& camera : mTab->GetModel().GetCameras())
    {
        if (!camera)
        {
            continue;
        }
        for (const auto& object : camera->mMapObjects)
        {
            if (object->mBaseTlv->mTlvType != ReliveTypes::eShadowZone)
            {
                continue;
            }
            const auto& tlv = static_cast<const relive::Path_ShadowZone&>(*object->mBaseTlv);
            ShadowZoneColour::Zone zone;
            zone.mLeft = tlv.mTopLeftX;
            zone.mTop = tlv.mTopLeftY;
            zone.mWidth = tlv.mBottomRightX;
            zone.mHeight = tlv.mBottomRightY;
            zone.mRed = tlv.mRGB.r;
            zone.mGreen = tlv.mRGB.g;
            zone.mBlue = tlv.mRGB.b;
            zone.mScale = static_cast<ShadowZoneColour::Scale>(tlv.mScale);
            mShadowZones.push_back(ShadowZoneColour::Prepare(zone));
        }
    }
    for (auto& [pObject, pItem] : mRectItems)
    {
        if (pItem->scene())
        {
            pItem->update();
        }
    }
}

void EditorGraphicsScene::ObjectPreviewChanged()
{
    mTab->MotionPreviewChanged();
}

void EditorGraphicsScene::SetLayersShown(bool shown)
{
    mLayersShown = shown;
    mBackgroundLayers->setVisible(shown);
    mForegroundLayers->setVisible(shown && mForegroundMode != 2);
    mForegroundLayers->setOpacity(mForegroundMode == 1 ? 0.45 : 1.0);
    mInfoLayer->update();
}

void EditorGraphicsScene::SetForegroundMode(int mode)
{
    mForegroundMode = mode < 0 || mode > 2 ? 1 : mode;
    SetLayersShown(mLayersShown);
}

CameraGraphicsItem* EditorGraphicsScene::CameraAt(int x, int y)
{
    auto it = mCameraItems.find({x, y});
    return it != mCameraItems.end() ? it->second : nullptr;
}

void EditorGraphicsScene::SyncCameraItem(int x, int y)
{
    const Model& model = mTab->GetModel();
    EditorCamera* pCamera = model.CameraAt(x, y);

    auto it = mCameraItems.find({x, y});
    if (it != mCameraItems.end() && it->second->GetCamera() != pCamera)
    {
        // The cell has no camera any more, or another one (the map size changed and changed back).
        delete it->second;
        mCameraItems.erase(it);
        it = mCameraItems.end();
    }

    if (pCamera && it == mCameraItems.end())
    {
        CameraGraphicsItem* pItem = mTab->MakeCameraGraphicsItem(pCamera, model.CameraGridWidth() * x, y * model.CameraGridHeight(), model.CameraGridWidth(), model.CameraGridHeight());
        mCameraItems[{x, y}] = pItem;
        addItem(pItem);
    }
    else if (it != mCameraItems.end())
    {
        it->second->update();
    }
}

TransparencySettings& EditorGraphicsScene::GetTransparencySettings()
{
    return mTransparencySettings;
}

void EditorGraphicsScene::SyncTransparencySettings()
{
    QList<QGraphicsItem*> objs = items();
    for (auto& obj : objs)
    {
        auto pCameraGraphicsItem = qgraphicsitem_cast<CameraGraphicsItem*>(obj);
        if (pCameraGraphicsItem)
        {
            IGraphicsItem::SetTransparency(pCameraGraphicsItem, mTransparencySettings.CameraTransparency());
        }
        else
        {
            auto pResizeableArrowItem = qgraphicsitem_cast<ResizeableArrowItem*>(obj);
            if (pResizeableArrowItem)
            {
                pResizeableArrowItem->SetTransparency(pResizeableArrowItem, mTransparencySettings.CollisionTransparency());
            }
            else
            {
                auto pResizeableRectItem = qgraphicsitem_cast<ResizeableRectItem*>(obj);
                if (pResizeableRectItem)
                {
                    pResizeableRectItem->SetTransparency(pResizeableRectItem, mTransparencySettings.MapObjectTransparency());
                }
            }
        }
    }
}

void EditorGraphicsScene::CreateBackgroundBrush()
{
    int gridSizeX = 25;
    int gridSizeY = 20;

    // Paint a single grid background onto a pixmap.
    QImage singleGrid(gridSizeX, gridSizeY, QImage::Format_RGB32);
    singleGrid.fill(QColor(50, 50, 50));
    {
        QPainter painter(&singleGrid);

        // Lighter background
        /*painter.setPen(QPen(QColor(140, 140, 140)));

        // Draw grid mid lines
        qreal midx = gridSizeX / 2;
        qreal midy = gridSizeY / 2;
        painter.drawLine(0, midy, gridSizeX, midy);
        painter.drawLine(midx, 0, midx, gridSizeY);*/

        // Darker foreground
        painter.setPen(QPen(QColor(80, 80, 80)));

        // Draw main grid lines
        painter.drawRect(0, 0, gridSizeX, gridSizeY);

        painter.end();
    }

    // Use this as the background brush which will be tiled and scale
    // properly when the scene is zoomed. And also prevents rendering issues compared to
    // the overriding drawBackground() method.
    QBrush brushBackground(singleGrid);
    setBackgroundBrush(brushBackground);
}

void EditorGraphicsScene::ToggleGrid()
{
    mGridEnabled = !mGridEnabled;
    if (mGridEnabled)
    {
        CreateBackgroundBrush();
    }
    else
    {
        QBrush b;
        setBackgroundBrush(b);
    }
}

void EditorGraphicsScene::mousePressEvent(QGraphicsSceneMouseEvent* pEvent)
{
    // Connecting two objects by a switch (a drag from a link handle, or the click that ends "Connect to...")
    if (pEvent->button() == Qt::LeftButton && !mPlacingCollisionLine && mTab->Links() && mTab->Links()->OnPress(pEvent->scenePos()))
    {
        pEvent->accept();
        return;
    }
    if (mPlacingCollisionLine)
    {
        if (pEvent->button() == Qt::LeftButton)
        {
            // Explicitly accept, not just "handled by returning": QGraphicsView starts its
            // RubberBandDrag tracking whenever the forwarded press comes back unaccepted, which
            // is this event's default state regardless of dragMode - and on the *completing*
            // click specifically, HandlePlaceCollisionLineClick below restores dragMode back to
            // RubberBandDrag as part of ending placement, before QGraphicsView's own check runs
            // (it happens immediately after this handler returns) - so without an explicit
            // accept() here, that one click's trailing drag (if the button is released even a
            // moment later than the press) could still start a rubber band regardless of the
            // NoDrag mode used for every other click during placement.
            pEvent->accept();
            HandlePlaceCollisionLineClick(pEvent->scenePos());
        }
        return;
    }

    if (pEvent->button() != Qt::LeftButton)
    {
        qDebug() << "Ignore non left click";
        pEvent->ignore();
        return;
    }

    if (pEvent->button() == Qt::LeftButton)
    {
        mLeftButtonDown = true;
        mGeometryEditCancelled = false;

        qDebug() << "left press";

        // Record what we had before a click
        mOldSelection = selectedItems();

        // Do the click
        QGraphicsScene::mousePressEvent(pEvent);

        if (mOldSelection != selectedItems())
        {
            qDebug() << "left press selection changed";

            // A single item just got selected by being clicked on
            emit SelectionChanged(mOldSelection, selectedItems());
            mOldSelection = selectedItems();
        }
    }
    else
    {
        qDebug() << "mouse press";
        QGraphicsScene::mousePressEvent(pEvent);
    }
}

void EditorGraphicsScene::mouseMoveEvent(QGraphicsSceneMouseEvent* pEvent)
{
    if (mTab->Links() && (mTab->Links()->IsConnecting() || mTab->Links()->IsRouting()))
    {
        mTab->Links()->OnMove(pEvent->scenePos());
        pEvent->accept();
        return;
    }
    if (mTab->Links() && !mPlacingCollisionLine)
    {
        mTab->Links()->HoverAt(pEvent->scenePos());
    }
    if (mPlacingCollisionLine)
    {
        if (mHaveCollisionLineFirstPoint && mCollisionLineGhost)
        {
            QLineF line = mCollisionLineGhost->line();
            line.setP2(pEvent->scenePos());
            mCollisionLineGhost->setLine(line);
        }

        // Re-assert the cross cursor on every move: Qt dispatches hover events to whatever
        // item is under the cursor (ResizeableArrowItem/ResizeableRectItem's hover handlers set
        // their own cursor, e.g. an open hand) as part of the same event that leads here, before
        // this override runs - so without this, hovering an existing item while placing would
        // silently steal the cursor back, which is what made it "sometimes" look wrong.
        if (!views().isEmpty())
        {
            views().first()->setCursor(Qt::CrossCursor);
        }
        return;
    }

    QGraphicsScene::mouseMoveEvent(pEvent);
}

void EditorGraphicsScene::mouseReleaseEvent(QGraphicsSceneMouseEvent* pEvent)
{
    if (mTab->Links() && mTab->Links()->OnRelease(pEvent->scenePos()))
    {
        pEvent->accept();
        return;
    }
    if (mPlacingCollisionLine)
    {
        return;
    }

    // Handle the button up
    QGraphicsScene::mouseReleaseEvent(pEvent);

    if (pEvent->button() == Qt::LeftButton)
    {
        qDebug() << "left release";

        // Find out what is selected
        QList<QGraphicsItem*> currentSelection = selectedItems();

        if (mOldSelection != currentSelection)
        {
            // Between mouse up/down the selection changed
            qDebug() << "left release selection changed";
            emit SelectionChanged(mOldSelection, currentSelection);
        }

        // A drag or resize that happened since the press is one undo step: the model already holds
        // the result, this records it.
        CommitGeometryEdit();

        mLeftButtonDown = false;
    }
}

void EditorGraphicsScene::keyPressEvent(QKeyEvent* keyEvent)
{
    if (keyEvent->key() == Qt::Key_Escape && mTab->Links() && mTab->Links()->IsConnecting())
    {
        mTab->Links()->CancelConnect();
        return;
    }
    if (mPlacingCollisionLine && keyEvent->key() == Qt::Key_Escape)
    {
        CancelPlaceCollisionLine();
        return;
    }

    if (mGeometryEdit && keyEvent->key() == Qt::Key_Escape)
    {
        CancelGeometryEdit();
        return;
    }

    if (keyEvent->key() == Qt::Key_Delete)
    {
        DeleteSelectedItems();
    }
    else
    {
        QGraphicsScene::keyPressEvent(keyEvent);
    }
}

bool EditorGraphicsScene::EnsureGeometryEdit()
{
    if (mGeometryEditCancelled)
    {
        return false;
    }
    if (mGeometryEdit)
    {
        return true;
    }

    // The text is set when the edit is committed: it says what happened, which is only known then.
    mGeometryEdit = std::make_unique<PendingEdit>(mTab->BeginEdit("Move"));

    mDragStart.clear();
    const Model& model = mTab->GetModel();
    for (const SelectionHandle& handle : mGeometryEdit->mSelectionBefore)
    {
        DragStart start;
        start.mHandle = handle;
        if (handle.mObject && model.HasObject(handle.mObject))
        {
            start.mA = handle.mObject->XPos();
            start.mB = handle.mObject->YPos();
            start.mC = Model::ObjectWidth(*handle.mObject);
            start.mD = Model::ObjectHeight(*handle.mObject);
        }
        else if (handle.mLine && model.HasCollision(handle.mLine))
        {
            start.mA = handle.mLine->X1();
            start.mB = handle.mLine->Y1();
            start.mC = handle.mLine->X2();
            start.mD = handle.mLine->Y2();
        }
        else
        {
            continue;
        }
        mDragStart.push_back(start);
    }
    return true;
}

void EditorGraphicsScene::MoveSelectionBy(int dx, int dy)
{
    Model& model = mTab->GetModel();
    std::vector<MapObjectBase*> objects;
    std::vector<CollisionObject*> lines;
    for (const DragStart& start : mDragStart)
    {
        if (start.mHandle.mObject)
        {
            objects.push_back(start.mHandle.mObject);
        }
        else
        {
            lines.push_back(start.mHandle.mLine);
        }
    }
    model.MoveItems(objects, lines, dx, dy);
}

QString EditorGraphicsScene::GeometryEditText() const
{
    // The words of the old move command, chosen from what changed.
    if (mDragStart.size() == 1)
    {
        const DragStart& start = mDragStart.front();
        if (start.mHandle.mLine)
        {
            const CollisionObject& line = *start.mHandle.mLine;
            const bool end1Moved = line.X1() != start.mA || line.Y1() != start.mB;
            const bool end2Moved = line.X2() != start.mC || line.Y2() != start.mD;
            const bool sameShift = (line.X1() - start.mA) == (line.X2() - start.mC) && (line.Y1() - start.mB) == (line.Y2() - start.mD);
            if (end1Moved && end2Moved && sameShift)
            {
                return QCoreApplication::translate("MoveItemsCommand", "Move collision");
            }
            if (end1Moved != end2Moved)
            {
                return QCoreApplication::translate("MoveItemsCommand", "Move collision point");
            }
            return QCoreApplication::translate("MoveItemsCommand", "Move and resize collision");
        }

        const MapObjectBase& object = *start.mHandle.mObject;
        const bool xOryChanged = object.XPos() != start.mA || object.YPos() != start.mB;
        const bool wOrhChanged = Model::ObjectWidth(object) != start.mC || Model::ObjectHeight(object) != start.mD;
        if (xOryChanged && wOrhChanged)
        {
            return QCoreApplication::translate("MoveItemsCommand", "Move and resize map object");
        }
        if (xOryChanged)
        {
            return QCoreApplication::translate("MoveItemsCommand", "Move map object");
        }
        if (mOwnPositionMoved && !wOrhChanged)
        {
            return QCoreApplication::translate("MoveItemsCommand", "Move picture of map object");
        }
        return QCoreApplication::translate("MoveItemsCommand", "Resize map object");
    }
    return QCoreApplication::translate("MoveItemsCommand", "Move %1 item(s)").arg(static_cast<int>(mDragStart.size()));
}

void EditorGraphicsScene::CommitGeometryEdit()
{
    if (!mGeometryEdit)
    {
        return;
    }
    const std::unique_ptr<PendingEdit> pending = std::move(mGeometryEdit);
    mTab->CommitEdit(*pending, SelectedHandles(), GeometryEditText().toStdString());
    mDragStart.clear();
    mOwnPositionMoved = false;
}

void EditorGraphicsScene::CancelGeometryEdit()
{
    if (!mGeometryEdit)
    {
        return;
    }
    const std::unique_ptr<PendingEdit> pending = std::move(mGeometryEdit);
    pending->mTx.Rollback();
    mDragStart.clear();
    mOwnPositionMoved = false;
    mGeometryEditCancelled = true;
    update();
}

bool EditorGraphicsScene::IsGeometryEditOpen() const
{
    return mGeometryEdit != nullptr;
}

void EditorGraphicsScene::DeleteSelectedItems()
{
    const std::vector<SelectionHandle> selected = SelectedHandles();
    if (!selected.empty())
    {
        mTab->DeleteItems(selected, false);
    }
}

void EditorGraphicsScene::BeginPlaceCollisionLine()
{
    CancelPlaceCollisionLine();
    mPlacingCollisionLine = true;
    mHaveCollisionLineFirstPoint = false;
    clearSelection();

    // The mouse *release* that follows the second (committing) click arrives after placement
    // has already ended (HandlePlaceCollisionLineClick resets it synchronously as part of
    // handling that press), so it falls through to mouseReleaseEvent's normal, non-placing
    // path - which compares against mOldSelection/mOldPositions to decide whether to push a
    // SetSelectionCommand/geometry edit. Left stale from whatever they were before placement
    // started, that comparison would spuriously "detect" the selection change the add collision edit
    // just made (selecting the new line) and push an extra, wrong undo entry on top of it.
    // Resetting them now, and again right when a line is actually committed below, keeps that
    // comparison honest.
    mOldSelection = selectedItems();

    // QGraphicsView::RubberBandDrag draws its rubber-band overlay and starts item selection
    // entirely inside the view's own mousePressEvent/mouseMoveEvent - overriding this scene's
    // virtual mousePressEvent (returning without calling the base implementation, so nothing
    // "accepts" the event) doesn't stop it, since the view decides whether to start a rubber
    // band before the scene's *virtual* handler even runs. Switching off drag mode entirely is
    // the only way to actually suppress it while placing.
    if (!views().isEmpty())
    {
        QGraphicsView* view = views().first();
        view->setDragMode(QGraphicsView::NoDrag);
        view->setCursor(Qt::CrossCursor);
    }

    emit PlacingCollisionLineChanged(true);
}

void EditorGraphicsScene::CancelPlaceCollisionLine()
{
    const bool wasPlacing = mPlacingCollisionLine;

    if (mCollisionLineGhost)
    {
        removeItem(mCollisionLineGhost);
        delete mCollisionLineGhost;
        mCollisionLineGhost = nullptr;
    }
    mPlacingCollisionLine = false;
    mHaveCollisionLineFirstPoint = false;

    if (wasPlacing)
    {
        if (!views().isEmpty())
        {
            QGraphicsView* view = views().first();
            view->setDragMode(QGraphicsView::RubberBandDrag);
            view->unsetCursor();
        }

        emit PlacingCollisionLineChanged(false);
    }
}

void EditorGraphicsScene::HandlePlaceCollisionLineClick(QPointF scenePos)
{
    if (!mHaveCollisionLineFirstPoint)
    {
        mCollisionLineFirstPoint = scenePos;
        mHaveCollisionLineFirstPoint = true;

        QPen ghostPen(QColor(255, 255, 0, 180));
        ghostPen.setStyle(Qt::DashLine);
        ghostPen.setWidth(2);
        ghostPen.setCosmetic(true);
        ghostPen.setCosmetic(true);

        mCollisionLineGhost = new QGraphicsLineItem(QLineF(scenePos, scenePos));
        mCollisionLineGhost->setPen(ghostPen);
        mCollisionLineGhost->setZValue(10.0);
        addItem(mCollisionLineGhost);
    }
    else
    {
        const QPointF firstPoint = mCollisionLineFirstPoint;
        const QPointF secondPoint = scenePos;

        // Clears the ghost and resets placement state before the edit is made - creating the
        // line's item shouldn't run while still "placing".
        CancelPlaceCollisionLine();

        mTab->AddCollisionLine(firstPoint.toPoint(), secondPoint.toPoint());

        // The edit selects the new line - resync mOldSelection to match so
        // the mouseReleaseEvent still to come for this same click (now running the normal,
        // non-placing path - see BeginPlaceCollisionLine's comment) doesn't mistake that for a
        // user-driven selection change and push a spurious SetSelectionCommand on top.
        mOldSelection = selectedItems();
    }
}


// A double click on an exit's badge follows the exit (LinkOverlay); anything else is as it was
void EditorGraphicsScene::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* pEvent)
{
    if (pEvent->button() == Qt::LeftButton && mTab->FollowLinkAt(pEvent->scenePos()))
    {
        pEvent->accept();
        return;
    }
    QGraphicsScene::mouseDoubleClickEvent(pEvent);
}
