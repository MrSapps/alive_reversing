#include "ChangeMapSizeDialog.hpp"
#include "ui_ChangeMapSizeDialog.h"
#include "EditorTab.hpp"
#include <QUndoCommand>
#include "EditorGraphicsScene.hpp"
#include "SelectionSaver.hpp"
#include "ResizeableRectItem.hpp"
#include "ResizeableArrowItem.hpp"
#include "CameraGraphicsItem.hpp"
#include "CollisionObject.hpp"
#include <map>
#include "GridPlacement.hpp"
#include "Model.hpp"

struct RemovedCamera final
{
    // Item we've removed from the model
     std::unique_ptr<EditorCamera> mCameraModel;

    // The graphics item for this camera
    CameraGraphicsItem* mCameraGraphicsItem = nullptr;

    // All of the graphics items for this cameras map object
    QList<ResizeableRectItem*> mGraphicsItemMapObjects;

    // The scene that owns the map object items (see below).
    EditorGraphicsScene* mScene = nullptr;

    RemovedCamera(CameraGraphicsItem* pCameraGraphicsItem, EditorGraphicsScene* pScene)
        : mCameraGraphicsItem(pCameraGraphicsItem), mScene(pScene)
    {
        // Collect the map object graphics items for this camera
        mGraphicsItemMapObjects = pScene->MapObjectsForCamera(mCameraGraphicsItem);
    }

    ~RemovedCamera()
    {
        if (mCameraModel)
        {
            delete mCameraGraphicsItem;

            // The camera model (and with it its map objects) dies with this command. The map
            // object items belong to the scene, which keeps them for as long as the object lives,
            // so it has to be told the objects are going rather than this deleting the items.
            for (auto& mapObj : mGraphicsItemMapObjects)
            {
                mScene->DiscardItemFor(mapObj->GetMapObject());
            }
        }
    }

    void redo(Model& model, EditorGraphicsScene* pScene)
    {
        // Remove it from the model now we have the model item
        mCameraModel = model.RemoveCamera(mCameraGraphicsItem->GetCamera());

        // Remove graphics items from the scene
        pScene->removeItem(mCameraGraphicsItem);
        for (auto& mapObject : mGraphicsItemMapObjects)
        {
            pScene->removeItem(mapObject);
        }
    }

    void undo(Model& model, EditorGraphicsScene* pScene)
    {
        // Add camera back to the model
        model.AddCamera(std::move(mCameraModel));

        // Add graphics items to the scene
        pScene->addItem(mCameraGraphicsItem);
        for (auto& mapObject : mGraphicsItemMapObjects)
        {
            pScene->addItem(mapObject);
        }
    }
};

struct AddedCamera final
{
    // New camera
    CameraGraphicsItem* mCameraGraphicsItem = nullptr;

    // New model item
    std::unique_ptr<EditorCamera> mCameraModel;

    AddedCamera(EditorTab* pTab, int x, int y)
    {
        mCameraModel = std::make_unique<EditorCamera>();
        mCameraModel->mX = x;
        mCameraModel->mY = y;
        const auto& model = pTab->GetModel();
        mCameraGraphicsItem = pTab->MakeCameraGraphicsItem(mCameraModel.get(), model.CameraGridWidth() * x, y * model.CameraGridHeight(), model.CameraGridWidth(), model.CameraGridHeight());
    }

    ~AddedCamera()
    {
        if (mCameraModel)
        {
            delete mCameraGraphicsItem;
        }
    }

    void undo(Model& model, EditorGraphicsScene* pScene)
    {
        mCameraModel = model.RemoveCamera(mCameraGraphicsItem->GetCamera());
        pScene->removeItem(mCameraGraphicsItem);
    }

    void redo(Model& model, EditorGraphicsScene* pScene)
    {
        model.AddCamera(std::move(mCameraModel));
        pScene->addItem(mCameraGraphicsItem);
    }
};

// Forces every surviving map object and collision line to fit within the map's current
// (already-resized) pixel bounds: shrinks an object/line's own size first if it's now bigger
// than the whole map (e.g. shrinking the grid down to a single camera), then repositions it -
// same idea as a drag/resize/paste clamp, just applied to everything in the scene at once
// rather than one item. The model does the clamping (ClampEverythingToMapBounds), and the items
// then take the result. Cameras themselves need no such handling: CalcMapChanges only ever
// removes/adds whole grid cells at the edge, it never repositions a surviving one.
static void ForceItemsInsideMapBounds(EditorTab* pTab)
{
    pTab->GetModel().ClampEverythingToMapBounds();
    for (QGraphicsItem* item : pTab->GetScene().items())
    {
        if (auto* pRect = qgraphicsitem_cast<ResizeableRectItem*>(item))
        {
            pRect->SyncFromModel();
        }
        else if (auto* pArrow = qgraphicsitem_cast<ResizeableArrowItem*>(item))
        {
            pArrow->SyncFromModel();
        }
    }
}

// Where every object and line was, so undo can put anything ForceItemsInsideMapBounds touched
// back exactly where/how big it was - restoring the old map size alone isn't enough once an
// oversized object has been shrunk to fit. (This command is still the old, pointer based kind;
// it goes when map size becomes a transaction in stage 5.)
class GeometrySnapshot final
{
public:
    void Save(EditorGraphicsScene& scene, Model& model)
    {
        mRects.clear();
        mLines.clear();
        for (QGraphicsItem* item : scene.items())
        {
            if (auto* pRect = qgraphicsitem_cast<ResizeableRectItem*>(item))
            {
                MapObjectBase* pObject = pRect->GetMapObject();
                mRects[pObject] = {pObject->XPos(), pObject->YPos(), Model::ObjectWidth(*pObject), Model::ObjectHeight(*pObject), model.GetContainingCamera(pObject)};
            }
            else if (auto* pArrow = qgraphicsitem_cast<ResizeableArrowItem*>(item))
            {
                CollisionObject* pLine = pArrow->GetCollisionItem();
                mLines[pLine] = {pLine->X1(), pLine->Y1(), pLine->X2(), pLine->Y2()};
            }
        }
    }

    void Restore(EditorGraphicsScene& scene, Model& model)
    {
        for (auto& [pObject, pos] : mRects)
        {
            pObject->SetXPos(pos.x);
            pObject->SetYPos(pos.y);
            pObject->mBaseTlv->mBottomRightX = static_cast<s16>(pos.w);
            pObject->mBaseTlv->mBottomRightY = static_cast<s16>(pos.h);
            model.SwapContainingCamera(pObject, pos.camera);
            if (ResizeableRectItem* pItem = scene.ItemForObject(pObject))
            {
                pItem->SyncFromModel();
            }
        }
        for (auto& [pLine, pos] : mLines)
        {
            pLine->SetX1(pos.x1);
            pLine->SetY1(pos.y1);
            pLine->SetX2(pos.x2);
            pLine->SetY2(pos.y2);
            pLine->CalculateLength();
            scene.SyncLineItem(pLine);
        }
    }

private:
    struct RectPos final
    {
        int x, y, w, h;
        EditorCamera* camera;
    };
    struct LinePos final
    {
        int x1, y1, x2, y2;
    };
    std::map<MapObjectBase*, RectPos> mRects;
    std::map<CollisionObject*, LinePos> mLines;
};

class ChangeMapSizeCommand final : public QUndoCommand
{
public:
    ChangeMapSizeCommand(EditorTab* pTab, int newXSize, int newYSize)
      : mTab(pTab),
        mSelectionSaver(pTab),
        mNewXSize(newXSize),
        mNewYSize(newYSize)
    {
        mOldXSize = mTab->GetModel().XSize();
        mOldYSize = mTab->GetModel().YSize();

        setText("Change map size from " +
            QString::number(mOldXSize) + "x" + QString::number(mOldYSize) + " to " +
            QString::number(mNewXSize) + "x" + QString::number(mNewYSize));

        auto edits = GridPlacement::CalcMapChanges(mOldXSize, mNewXSize, mOldYSize, mNewYSize);

        for (auto& edit : edits)
        {
            if (!edit.mAdd)
            {
                CameraGraphicsItem* pCam = mTab->GetScene().CameraAt(edit.x, edit.y);
                mRemovedCameras.emplace_back(std::make_unique<RemovedCamera>(pCam, &mTab->GetScene()));
            }
            else
            {
                mAddedCameras.emplace_back(std::make_unique<AddedCamera>(mTab, edit.x, edit.y));
            }
        }

        // Snapshot every surviving item's pre-resize position/size, so undo can put anything
        // ForceItemsInsideMapBounds touched in redo() back exactly where/how big it was -
        // restoring the old map size alone isn't enough once an oversized object has been
        // shrunk to fit. Capturing everything currently in the scene is simplest; restoring an
        // item that redo() never actually touched is just a harmless no-op.
        mBeforeResizeSnapshot.Save(mTab->GetScene(), mTab->GetModel());
    }

    void undo() override
    {
        mTab->GetModel().SetXSize(mOldXSize);
        mTab->GetModel().SetYSize(mOldYSize);

        // Fix scene rect
        mTab->GetScene().UpdateSceneRect();

        // Add back removed cameras and objects
        for (auto& removed : mRemovedCameras)
        {
            removed->undo(mTab->GetModel(), &mTab->GetScene());
        }

        // Remove newly added cameras
        for (auto& added : mAddedCameras)
        {
            added->undo(mTab->GetModel(), &mTab->GetScene());
        }

        // Put back exactly where/how big everything was before redo()'s bounds enforcement.
        mBeforeResizeSnapshot.Restore(mTab->GetScene(), mTab->GetModel());

        mSelectionSaver.undo();
    }

    void redo() override
    {
        mSelectionSaver.redo();

        mTab->GetModel().SetXSize(mNewXSize);
        mTab->GetModel().SetYSize(mNewYSize);

        // Fix scene rect
        mTab->GetScene().UpdateSceneRect();

        // Remove cameras and objects
        for (auto& removed : mRemovedCameras)
        {
            removed->redo(mTab->GetModel(), &mTab->GetScene());
        }

        // Add new cameras
        for (auto& added : mAddedCameras)
        {
            added->redo(mTab->GetModel(), &mTab->GetScene());
        }

        // Shrink map got smaller than some object/line, or growing exposed an object that
        // was previously extending past the map edge and only got away with it because
        // there simply wasn't any code enforcing it - either way, force everything remaining
        // back within the new bounds.
        ForceItemsInsideMapBounds(mTab);
    }

private:
    EditorTab* mTab = nullptr;

    SelectionSaver mSelectionSaver;

    int mOldXSize = 0;
    int mOldYSize = 0;

    int mNewXSize = 0;
    int mNewYSize = 0;

    std::vector<std::unique_ptr<RemovedCamera>> mRemovedCameras;
    std::vector<std::unique_ptr<AddedCamera>> mAddedCameras;
    GeometrySnapshot mBeforeResizeSnapshot;
};

ChangeMapSizeDialog::ChangeMapSizeDialog(QWidget *parent, EditorTab* pTab) :
    QDialog(parent, Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint),
    ui(new Ui::ChangeMapSizeDialog),
    mTab(pTab)
{
    ui->setupUi(this);

    ui->spnXSize->setMinimum(1);
    ui->spnYSize->setMinimum(1);

    ui->spnXSize->setValue(mTab->GetModel().XSize());
    ui->spnYSize->setValue(mTab->GetModel().YSize());
}

ChangeMapSizeDialog::~ChangeMapSizeDialog()
{
    delete ui;
}

void ChangeMapSizeDialog::on_buttonBox_accepted()
{
    if (static_cast<int>(mTab->GetModel().XSize()) != ui->spnXSize->value() ||
        static_cast<int>(mTab->GetModel().YSize()) != ui->spnYSize->value())
    {
        mTab->AddCommand(new ChangeMapSizeCommand(mTab, ui->spnXSize->value(), ui->spnYSize->value()));
    }
}
