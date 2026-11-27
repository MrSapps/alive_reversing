#include "EditorTab.hpp"
#include <algorithm>
#include <utility>
#include "EditorGraphicsView.hpp"
#include "ui_EditorTab.h"
#include <QGraphicsPathItem>
#include <QPainterPath>
#include <QPushButton>
#include <QMessageBox>
#include <QDebug>
#include <QGraphicsSceneMouseEvent>
#include <QOpenGLWidget>
#include <QUndoCommand>
#include <QSpinBox>
#include <QMenu>
#include <QStatusBar>
#include <QFileDialog>
#include "ResizeableArrowItem.hpp"
#include "ResizeableRectItem.hpp"
#include "CameraGraphicsItem.hpp"
#include "EditorGraphicsScene.hpp"
#include <QLineEdit>
#include "StringProperty.hpp"
#include "PropertyTreeWidget.hpp"
#include <QFileInfo>
#include "BasicTypeProperty.hpp"
#include "EnumProperty.hpp"
#include "ChangeMapSizeDialog.hpp"
#include "MessageEditorDialog.hpp"
#include "PathDataEditorDialog.hpp"
#include "AddObjectDialog.hpp"
#include "GridPlacement.hpp"
#include "TransparencyDialog.hpp"
#include "ProgressDialog.hpp"
#include <QFutureWatcher>
#include <QFuture>
#include <QtConcurrent/QtConcurrent>
#include "ClipBoard.hpp"
#include "EditCommand.hpp"
#include "PendingEdit.hpp"
#include "SetSelectionCommand.hpp"
#include "../../../relive_lib/Grid.hpp"
#include "CollisionConnect.hpp"
#include "Model.hpp"

#include "../../../relive_lib/Ipc/Ipc.hpp"

// Zoom by 10% each time.
const float KZoomFactor = 0.10f;
const float KMaxZoomOutLevels = 6.0f;
const float KMaxZoomInLevels = 14.0f;

//INITIALIZE_EASYLOGGINGPP

EditorTab::EditorTab(QTabWidget* aParent, std::unique_ptr<Model> model, QString jsonFileName, bool isTempFile, QStatusBar* pStatusBar, GridSnapSettings& snapSettings, std::shared_ptr<ImageStore> imageStore)
    : QMainWindow(aParent),
    ui(new Ui::EditorTab),
    mModel(std::move(model)),
    mJsonFileName(jsonFileName),
    mParent(aParent),
    mIsTempFile(isTempFile),
    mStatusBar(pStatusBar),
    mSnapSettings(snapSettings),
    mImageStore(std::move(imageStore)),
    mPathDirectory(QFileInfo(jsonFileName).path())
{
    ui->setupUi(this);

    // This tab's model is what counts as "shown" for the images of its cameras.
    mImageTabId = mImageStore->RegisterTab(mModel.get());

    // TODO: Set as a promoted type
    delete ui->graphicsView;
    ui->graphicsView = new EditorGraphicsView(this);
    ui->graphicsView->setObjectName(QStringLiteral("graphicsView")); // preserve the name setupUi() gave the widget this replaces
    QGraphicsView* pView = ui->graphicsView;
    pView->setDragMode(QGraphicsView::RubberBandDrag);
    // Needed so mouseMoveEvent fires with no button held, for the "add collision" click-to-place
    // tool's ghost preview line to follow the cursor between the first and second click.
    pView->setMouseTracking(true);


    pView->setRenderHint(QPainter::SmoothPixmapTransform);
    pView->setRenderHint(QPainter::Antialiasing);
    pView->setRenderHint(QPainter::TextAntialiasing);

    // turn off for now because of performance issues when a lot of
    // objects are onscreen
    //pView->setViewport(new QOpenGLWidget()); // Becomes owned by the view

    mScene = std::make_unique<EditorGraphicsScene>(this);

    connect(mScene.get(), &EditorGraphicsScene::SelectionChanged, this, [&](QList<QGraphicsItem*> oldSelection, QList<QGraphicsItem*> newSelection)
        {
            mUndoStack.push(new SetSelectionCommand(this, mScene.get(), oldSelection, newSelection));
        });

    connect(&mUndoStack, &QUndoStack::cleanChanged, this, &EditorTab::cleanChanged);

    iZoomLevel = 1.0f;
    for (int i = 0; i < 2; ++i)
    {
        //  ZoomIn();
    }

    setCentralWidget(ui->graphicsView);

    // TODO: Temp hack
    delete ui->treeWidget;
    ui->treeWidget = new PropertyTreeWidget(ui->dockWidgetContents_2);
    ui->treeWidget->setObjectName(QStringLiteral("treeWidget")); // preserve the name setupUi() gave the widget this replaces
    ui->verticalLayout_5->addWidget(ui->treeWidget);

    // Disable "already disabled" context menus on the QDockWidgets
    ui->propertyDockWidget->setContextMenuPolicy(Qt::PreventContextMenu);
    ui->undoHistoryDockWidget->setContextMenuPolicy(Qt::PreventContextMenu);

    QFileInfo fi(jsonFileName);

    mScene->BuildFromModel(fi.dir().absolutePath());

    mScene->UpdateSceneRect();

    ui->graphicsView->setScene(mScene.get());

    mUndoStack.setUndoLimit(100);
    ui->undoView->setStack(&mUndoStack);

    static_cast<PropertyTreeWidget*>(ui->treeWidget)->Init(this);

    addDockWidget(Qt::RightDockWidgetArea, ui->propertyDockWidget);
    addDockWidget(Qt::RightDockWidgetArea, ui->undoHistoryDockWidget);

    ui->propertyDockWidget->setMinimumWidth(310);

    setContextMenuPolicy(Qt::PreventContextMenu);

    connect(&mUndoStack , &QUndoStack::cleanChanged, this, &EditorTab::UpdateTabTitle);
}

ResizeableRectItem* EditorTab::MakeResizeableRectItem(MapObjectBase* pMapObject)
{
    return new ResizeableRectItem(ui->graphicsView, pMapObject, *mModel, mScene->GetTransparencySettings().MapObjectTransparency(), mSnapSettings, *this);
}

ResizeableArrowItem* EditorTab::MakeResizeableArrowItem(CollisionObject* pCollisionObject)
{
    return new ResizeableArrowItem(ui->graphicsView, pCollisionObject, *mModel, mScene->GetTransparencySettings().CollisionTransparency(), mSnapSettings, *this);
}

CameraGraphicsItem* EditorTab::MakeCameraGraphicsItem(EditorCamera* pCamera, int x, int y, int w, int h)
{
    return new CameraGraphicsItem(pCamera, x, y, w, h, mScene->GetTransparencySettings().CameraTransparency());
}

void EditorTab::SetSelectionAfterEdit(const std::vector<SelectionHandle>& wanted)
{
    // Makes the selection what the edit leaves behind. When it already is (a move or a property
    // edit does not change it) the property editor is left alone: it follows the edit itself, row
    // by row, from the model's notifications, and an editor open in it stays open.
    std::vector<SelectionHandle> now = mScene->SelectedHandles();
    std::vector<SelectionHandle> want;
    for (const SelectionHandle& handle : wanted)
    {
        if (mScene->ItemOf(handle))
        {
            want.push_back(handle);
        }
    }
    const auto less = [](const SelectionHandle& a, const SelectionHandle& b)
    {
        return std::make_pair(a.mObject, a.mLine) < std::make_pair(b.mObject, b.mLine);
    };
    std::sort(now.begin(), now.end(), less);
    std::sort(want.begin(), want.end(), less);

    mScene->update();
    if (now != want)
    {
        mScene->SetSelection(wanted);
        SyncPropertyEditor();
    }
}

void EditorTab::SyncPropertyEditor()
{
    auto selected = mScene->selectedItems();
    if (selected.count() == 1)
    {
        PopulatePropertyEditor(selected[0]);
    }
    else
    {
        ClearPropertyEditor();
    }
}

void EditorTab::EditTransparency()
{
    auto transparencyDialog = new TransparencyDialog(this, this);
    transparencyDialog->exec();
    delete transparencyDialog;
}

void EditorTab::Cut(ClipBoard& clipBoard)
{
    if (!mScene->selectedItems().isEmpty())
    {
        clipBoard.Set(mScene->selectedItems(), *mModel);
        DeleteItems(mScene->SelectedHandles(), true);
        mStatusBar->showMessage(tr("Selection cut"), 2000);
    }
}

PendingEdit EditorTab::BeginEdit(const std::string& text)
{
    // Only one transaction can be open: whatever drag is going on is abandoned.
    mScene->CancelGeometryEdit();
    return PendingEdit{mModel->Begin(text), mScene->SelectedHandles()};
}

void EditorTab::CommitEdit(PendingEdit& pending, const std::vector<SelectionHandle>& selectionAfter, const std::string& text, const PropertyChange* pPropertyChange)
{
    std::unique_ptr<ModelEdit> edit = pending.mTx.Commit(text);
    if (edit)
    {
        auto* pCommand = new EditCommand(this, std::move(edit), pending.mSelectionBefore, selectionAfter);
        if (pPropertyChange)
        {
            pCommand->SetPropertyChange(*pPropertyChange);
        }
        mUndoStack.push(pCommand);

        // The edit may hold images that nothing shows any more.
        mImageStore->Enforce();
    }
}

void EditorTab::DeleteItems(const std::vector<SelectionHandle>& items, bool isCut)
{
    // The text keeps the translation context the old command had.
    const QString text = isCut ? QCoreApplication::translate("DeleteItemsCommand", "Cut %1 item(s)") : QCoreApplication::translate("DeleteItemsCommand", "Delete %1 item(s)");
    PendingEdit pending = BeginEdit(text.arg(static_cast<int>(items.size())).toStdString());
    for (const SelectionHandle& item : items)
    {
        if (item.mObject && mModel->HasObject(item.mObject))
        {
            mModel->RemoveObject(item.mObject);
        }
        else if (item.mLine && mModel->HasCollision(item.mLine))
        {
            mModel->RemoveCollision(item.mLine);
        }
    }
    CommitEdit(pending, {});
}

void EditorTab::AddCollisionLine(QPoint p1, QPoint p2)
{
    PendingEdit pending = BeginEdit("Add collision line");
    SelectionHandle added;
    added.mLine = mModel->AddCollision(p1.x(), p1.y(), p2.x(), p2.y(), eLineTypes::eFloor_0);
    CommitEdit(pending, {added});
}

void EditorTab::PasteItems(ClipBoard& clipBoard)
{
    auto mapObjects = clipBoard.CloneMapObjects(nullptr);
    auto collisions = clipBoard.CloneCollisions(nullptr);

    PendingEdit pending = BeginEdit("Paste " + std::to_string(collisions.size() + mapObjects.size()) + " item(s)");
    std::vector<SelectionHandle> pasted;
    for (auto& collision : collisions)
    {
        SelectionHandle handle;
        handle.mLine = mModel->AddCollision(std::move(collision));
        pasted.push_back(handle);
    }
    for (auto& object : mapObjects)
    {
        SelectionHandle handle;
        handle.mObject = mModel->AddObject(std::move(object));
        pasted.push_back(handle);
    }
    CommitEdit(pending, pasted);
}

void EditorTab::Copy(ClipBoard& clipBoard)
{
    if (!mScene->selectedItems().isEmpty())
    {
        clipBoard.Set(mScene->selectedItems(), *mModel);
        mStatusBar->showMessage(tr("Selection copied"), 2000);
    }
}

void EditorTab::Paste(ClipBoard& clipBoard)
{
    if (!clipBoard.IsEmpty())
    {
        PasteItems(clipBoard);
        mStatusBar->showMessage(tr("Items pasted"), 2000);
    }
}

void EditorTab::cleanChanged(bool /*clean*/)
{
    UpdateCleanState();
}

void EditorTab::UpdateTabTitle(bool clean)
{
    QFileInfo fileInfo(mJsonFileName);
    QString title = fileInfo.fileName();
    if (!clean || mIsTempFile)
    {
        title += "*";
    }

    for (int i = 0; i < mParent->count(); i++)
    {
        if (mParent->widget(i) == this)
        {
            mParent->setTabText(i, title);
            break;
        }
    }
}

void EditorTab::wheelEvent(QWheelEvent* pEvent)
{
    if (pEvent->modifiers() == Qt::Modifier::CTRL)
    {
        if (pEvent->angleDelta().y() > 0)
        {
            ZoomIn();
        }
        else
        {
            ZoomOut();
        }
    }
    QWidget::wheelEvent(pEvent);
}

// TODO: zoom doesn't work properly without ui->graphicsView->resetTransform().
// figure out why and if there's a better way.
void EditorTab::ZoomIn()
{
    if (iZoomLevel < 1.0f + (KZoomFactor*KMaxZoomInLevels))
    {
        iZoomLevel += KZoomFactor;
        ui->graphicsView->resetTransform();
        ui->graphicsView->setTransform(QTransform::fromScale(iZoomLevel, iZoomLevel), true);
    }
}

void EditorTab::ZoomOut()
{
    if (iZoomLevel > 1.0f - (KZoomFactor*KMaxZoomOutLevels))
    {
        iZoomLevel -= KZoomFactor;
        ui->graphicsView->resetTransform();
        ui->graphicsView->setTransform(QTransform::fromScale(iZoomLevel, iZoomLevel), true);
    }
}

void EditorTab::ResetZoom()
{
    iZoomLevel = 1.0f;
    ui->graphicsView->resetTransform();
    ui->graphicsView->setTransform(QTransform::fromScale(iZoomLevel, iZoomLevel), true);
}

EditorTab::~EditorTab()
{
    // Commands go before the scene does: destroying an edit tells the scene (through the model)
    // that the entities it owns are gone, and old commands that took items out of the scene tell
    // it the same.
    mUndoStack.disconnect();
    mUndoStack.clear();

    // The property tree is a child widget and goes after the model does.
    static_cast<PropertyTreeWidget*>(ui->treeWidget)->StopFollowingModel();

    // The images of this tab: its history is gone, its cameras go with the model.
    mImageStore->UnregisterTab(mImageTabId);

    // mUndoStack is destroyed implicitly after this body runs (it's a plain member), and its own
    // destructor can itself still emit signals (e.g. clearing its commands changes its index) -
    // still well before QObject's own destructor gets a chance to sever mUndoStack's connections
    // on its way out. ModTreeWidget listens for indexChanged for as long as this tab is tracked
    // as open (see NotifyTabOpened) and reacts by touching this tab's model/scene - both already
    // gone by then if that fires after delete ui below, or after this object is otherwise
    // partway through being torn down (crash at shutdown in RefreshPathSubtree). Disconnect
    // everything from mUndoStack up front so nothing downstream can observe this tab mid-
    // destruction, no matter what later parts of the process happen to do internally.
    mUndoStack.disconnect();
    delete ui;
}

void EditorTab::CenterViewOn(const QPointF& scenePos)
{
    ui->graphicsView->centerOn(scenePos);
}

void EditorTab::ClearPropertyEditor()
{
    auto pTree = static_cast<PropertyTreeWidget*>(ui->treeWidget);
    pTree->DePopulate();
}

void EditorTab::PopulatePropertyEditor(QGraphicsItem* pItem)
{
    ClearPropertyEditor();

    auto pTree = static_cast<PropertyTreeWidget*>(ui->treeWidget);
    pTree->Populate(mScene->HandleOf(pItem));
}

void EditorTab::Undo()
{
    // A drag in progress is an open transaction: it ends before the history moves.
    mScene->CancelGeometryEdit();
    mUndoStack.undo();
}

void EditorTab::Redo()
{
    mScene->CancelGeometryEdit();
    mUndoStack.redo();
}

bool EditorTab::Save()
{
    if (mIsTempFile)
    {
        return SaveAs();
    }
    else
    {
        return DoSave(mJsonFileName);
    }
}

bool EditorTab::SaveAs()
{
    QString jsonSaveFileName = QFileDialog::getSaveFileName(this, tr("Save " + mJsonFileName.toLocal8Bit() + " as json"), "", tr("Json Files (*.json);;All Files (*)"));
    if (jsonSaveFileName.isEmpty())
    {
        // They didn't want to save it
        return false;
    }

    return SaveAsPath(jsonSaveFileName);
}

bool EditorTab::SaveAsPath(QString jsonSaveFileName)
{
    // Append .json file ext if not specified
    if (!jsonSaveFileName.endsWith(".json", Qt::CaseInsensitive))
    {
        jsonSaveFileName += ".json";
    }

    if (!DoSave(jsonSaveFileName))
    {
        return false;
    }

    // Saved OK, update the file name and tab title
    mJsonFileName = jsonSaveFileName;

    // Camera images/layers save next to whatever mPathDirectory currently points at (see
    // CameraManager::SaveCameraImage) - without updating it here it stays stuck at wherever
    // this tab was first constructed from (e.g. "." for a brand new, not-yet-saved path), so
    // "Save As" to a real location wouldn't actually redirect where camera images go, and a
    // freshly added camera's files would end up somewhere other than next to the saved json.
    mPathDirectory = QFileInfo(jsonSaveFileName).path();

    // No longer a temp file so don't force SaveAs next time
    if (mIsTempFile)
    {
        mIsTempFile = false;
        UpdateCleanState();
        UpdateTabTitle(true);
    }

    return true;
}

// Writes the "<camName>.json" sidecar that tells the engine which optional FG1 layers (fg,
// fg_well, bg, bg_well - never the main image) exist for a camera, listing the exact filenames
// CameraManager::SaveCameraImage wrote them under. CameraGraphicsItem::Load is the reader.
static void SaveCameraLayersJson(const QString& pathDirectory, const std::string& camName, const EditorCamera::CameraImageAndLayers& layers)
{
    nlohmann::json layerNames = nlohmann::json::array();
    if (!layers.mForegroundLayer.IsNull())
    {
        layerNames.push_back(camName + "fg.png");
    }
    if (!layers.mForegroundWellLayer.IsNull())
    {
        layerNames.push_back(camName + "fg_well.png");
    }
    if (!layers.mBackgroundLayer.IsNull())
    {
        layerNames.push_back(camName + "bg.png");
    }
    if (!layers.mBackgroundWellLayer.IsNull())
    {
        layerNames.push_back(camName + "bg_well.png");
    }

    nlohmann::json j;
    j["layers"] = layerNames;

    const QString savePath = pathDirectory + QString("/%1.json").arg(QString::fromStdString(camName));
    QFile f(savePath);
    if (f.open(QFile::WriteOnly | QFile::Text))
    {
        QTextStream out(&f);
        out << QString::fromStdString(j.dump(4));
    }
}

void EditorTab::MarkLayersFileDirty(int camX, int camY)
{
    mLayersFileDirty.insert({camX, camY});
}

bool EditorTab::DoSave(QString fileName)
{
    // The layers files of the cameras whose layers were edited, as they are now.
    for (const auto& [camX, camY] : mLayersFileDirty)
    {
        const EditorCamera* pCamera = mModel->CameraAt(camX, camY);
        if (pCamera && !pCamera->mName.empty())
        {
            SaveCameraLayersJson(mPathDirectory, pCamera->mName, pCamera->mCameraImageandLayers);
        }
    }

    if (ExecASync<bool>("Saving... " + fileName, [&]()
        {
            std::string json = mModel->ToJson();
            QFile f(fileName);
            if (f.open(QIODevice::WriteOnly))
            {
                QTextStream stream(&f);
                stream << json.c_str();
                return true;
            }
            return false;
        }))
    {

        auto reliveIpc = relive::MakeIpcInterface();
        reliveIpc->SendLevelChanged(QDir::toNativeSeparators(fileName).toStdString());

        mUndoStack.setClean();
        mStatusBar->showMessage(tr("Saved"), 2000);
        return true;
    }
    else
    {
        QMessageBox::critical(this, "Error", "Failed to save " + fileName);
        mStatusBar->showMessage(tr("Save failed"));
        return false;
    }
}

void EditorTab::EditHintFlyMessages()
{
    auto pDlg = new MessageEditorDialog(this, this, *mModel, false);
    pDlg->exec();
    delete pDlg;
}

void EditorTab::EditLCDScreenMessages()
{
    auto pDlg = new MessageEditorDialog(this, this, *mModel, true);
    pDlg->exec();
    delete pDlg;
}

void EditorTab::EditPathData()
{
    auto pDlg = new PathDataEditorDialog(this, this);
    pDlg->exec();
    delete pDlg;
}

void EditorTab::EditMapSize()
{
    auto pDlg = new ChangeMapSizeDialog(this, this);
    pDlg->exec();
    delete pDlg;
}

void EditorTab::UpdateCleanState()
{
    emit CleanChanged();
}

void EditorTab::AddObject()
{
    auto pDlg = new AddObjectDialog(this, this);
    pDlg->exec();
    delete pDlg;
}

void EditorTab::AddCollision()
{
    // Starts the click-to-place tool rather than adding a line immediately: the actual
    // the add collision edit only gets made once the user has clicked both endpoints (see
    // EditorGraphicsScene::HandlePlaceCollisionLineClick). Clicking the (now checkable, so it
    // visibly stays "depressed" while active) action again cancels rather than restarting, the
    // usual behavior for a toggled tool button.
    if (mScene->IsPlacingCollisionLine())
    {
        mScene->CancelPlaceCollisionLine();
    }
    else
    {
        mScene->BeginPlaceCollisionLine();
    }
}

void EditorTab::ConnectCollisions()
{
    std::vector<CollisionObject*> collisions;
    for (auto& selectedItem : mScene->selectedItems())
    {
        auto asResizableArrowItem = qgraphicsitem_cast<ResizeableArrowItem*>(selectedItem);
        if (asResizableArrowItem != nullptr)
        {
            collisions.push_back(asResizableArrowItem->GetCollisionItem());
        }
    }

    if (collisions.size() != 2)
    {
        QMessageBox::critical(this, tr("Error"), tr("Select exactly two collision lines to connect."));
        return;
    }

    PendingEdit pending = BeginEdit("Connected collisions");
    CollisionConnect::Connect(*mModel, collisions[0], collisions[1]);
    CommitEdit(pending, mScene->SelectedHandles());
    mStatusBar->showMessage(tr("Connected collisions"));
}

int EditorTab::SnapX(bool enabled, int x)
{
    if (enabled)
    {
        if (mModel->Game() == GameType::eAo)
        {
            x = SnapToXGrid_AO(FP_FromInteger(1), x) + 13;
        }
        else
        {
            x = SnapToXGrid_AE(FP_FromInteger(1), x) + 13;
        }
    }
    return x;
}

int EditorTab::SnapY(bool enabled, int y)
{
    if (enabled)
    {
        const auto yGridSize = 20; // 260/13
        y = (y / yGridSize) * yGridSize;
    }
    return y;
}

int EditorTab::ClampX(int x)
{
    return GridPlacement::ClampPixelToMapBounds(x, mModel->XSize() * mModel->CameraGridWidth());
}

int EditorTab::ClampY(int y)
{
    return GridPlacement::ClampPixelToMapBounds(y, mModel->YSize() * mModel->CameraGridHeight());
}

int EditorTab::ClampRangeStartX(int start, int length)
{
    return GridPlacement::ClampRangeStartToMapBounds(start, length, mModel->XSize() * mModel->CameraGridWidth());
}

int EditorTab::ClampRangeStartY(int start, int length)
{
    return GridPlacement::ClampRangeStartToMapBounds(start, length, mModel->YSize() * mModel->CameraGridHeight());
}

int EditorTab::ClampLengthX(int length)
{
    return GridPlacement::ClampLengthToMapBounds(length, mModel->XSize() * mModel->CameraGridWidth());
}

int EditorTab::ClampLengthY(int length)
{
    return GridPlacement::ClampLengthToMapBounds(length, mModel->YSize() * mModel->CameraGridHeight());
}
