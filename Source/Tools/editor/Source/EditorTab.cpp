#include <algorithm>
#include "Dialogs.hpp"
#include "EditorTab.hpp"
#include "ColoursEditor.hpp"
#include "SpriteLoader.hpp"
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
#include <QDateTime>
#include <QDir>
#include <QFile>
#include "ResizeableArrowItem.hpp"
#include "ResizeableRectItem.hpp"
#include "CameraGraphicsItem.hpp"
#include "MotionPreview.hpp"
#include "EditorGraphicsScene.hpp"
#include <QLineEdit>
#include "StringProperty.hpp"
#include "PropertyTreeWidget.hpp"
#include <QFileInfo>
#include "BasicTypeProperty.hpp"
#include "EnumProperty.hpp"
#include "ChangeMapSizeDialog.hpp"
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
#include "LinkOverlay.hpp"
#include "ReflectedFields.hpp"
#include <set>
#include "SwitchesPanel.hpp"
#include "SwitchConnect.hpp"
#include "LeadsHere.hpp"
#include "../../../relive_lib/Grid.hpp"
#include "CollisionConnect.hpp"
#include "Model.hpp"

#include "../../../relive_lib/Ipc/Ipc.hpp"

// Tells the tab when the model changes, so it can autosave.
class AutosaveObserver final : public IModelObserver
{
public:
    explicit AutosaveObserver(EditorTab& tab)
        : mTab(tab)
    {
    }

    void OnObjectAdded(MapObjectBase*) override { mTab.ScheduleAutosave(); }
    void OnObjectRemoved(MapObjectBase*) override { mTab.ScheduleAutosave(); }
    void OnObjectChanged(MapObjectBase*) override { mTab.ScheduleAutosave(); }
    void OnCollisionAdded(CollisionObject*) override { mTab.ScheduleAutosave(); }
    void OnCollisionRemoved(CollisionObject*) override { mTab.ScheduleAutosave(); }
    void OnCollisionChanged(CollisionObject*) override { mTab.ScheduleAutosave(); }
    void OnCameraChanged(int, int) override { mTab.ScheduleAutosave(); }
    void OnMapSizeChanged() override { mTab.ScheduleAutosave(); }

private:
    EditorTab& mTab;
};

// Zoom by 10% each time.
// One zoom step multiplies the scale (so a step looks the same at every zoom); the limits are the scale of the view in screen pixels per scene unit (one camera pixel)
const float KZoomStep = 1.25f;
const float KMinZoom = 0.4f;
const float KMaxZoom = 32.0f;

//INITIALIZE_EASYLOGGINGPP

EditorTab::EditorTab(QTabWidget* aParent, std::unique_ptr<Model> model, QString jsonFileName, bool isTempFile, QStatusBar* pStatusBar, GridSnapSettings& snapSettings, std::shared_ptr<ImageStore> imageStore, std::shared_ptr<RecoveryManager> recovery, std::shared_ptr<SpriteContext> sprites, const TabRecovery& tabRecovery)
    : QMainWindow(aParent),
    ui(new Ui::EditorTab),
    mModel(std::move(model)),
    mJsonFileName(jsonFileName),
    mParent(aParent),
    mIsTempFile(isTempFile),
    mStatusBar(pStatusBar),
    mSnapSettings(snapSettings),
    mImageStore(std::move(imageStore)),
    mPathDirectory(QFileInfo(jsonFileName).path()),
    mRecovery(std::move(recovery)),
    mSprites(std::move(sprites)),
    mRecoveryId(tabRecovery.mDocumentId.isEmpty() ? RecoveryStore::NewDocumentId() : tabRecovery.mDocumentId),
    mStartsModified(tabRecovery.mStartsModified)
{
    ui->setupUi(this);

    // What the themes of this document's objects hold (their animations' place, a door's yAdjust ...) is read from the data the sprites come from
    mModel->SetThemeFacts([sprites = mSprites, pModel = mModel.get()](ThemedType type, const std::string& theme)
    {
        return sprites->ThemeFactsFor(pModel->Game(), type, theme);
    });

    // Where the camera images of this document are. Next to the path file, as always, for a path
    // that has one. A path that was never saved has no such place: its images live in its recovery
    // directory until the first save moves them (nothing unsaved goes into the working directory or
    // beside anything).
    if (!tabRecovery.mImageDirectory.isEmpty())
    {
        mPathDirectory = tabRecovery.mImageDirectory;
    }
    else if (isTempFile)
    {
        mPathDirectory = mRecovery->mStore.ImagesDirectory(mRecoveryId);
        QDir().mkpath(mPathDirectory);
        mImagesInRecovery = true;
    }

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
    mSelection.AddObserver(this);

    connect(mScene.get(), &EditorGraphicsScene::SelectionChanged, this, [&](QList<QGraphicsItem*> oldSelection, QList<QGraphicsItem*> newSelection)
        {
            mUndoStack.push(new SetSelectionCommand(mSelection, mScene->HandlesOf(oldSelection), mScene->HandlesOf(newSelection)));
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
    mColours = new ColoursEditor(ui->dockWidgetContents_2);
    mColours->setObjectName("pathColoursEditor");
    ui->verticalLayout_5->addWidget(mColours);
    mColours->SetEffectMatrix([this](const QString& file, float (&matrix)[3][4])
        {
            return mSprites && mSprites->LoaderFor(mModel->Game()).ColourEffect(file, matrix);
        });
    mColours->SetPaletteChoices([this]()
        {
            // the .pal files of the data roots (the mod's and the game's)
            QStringList out;
            if (mSprites)
            {
                for (const QString& root : mSprites->LoaderFor(mModel->Game()).Roots())
                {
                    for (const QString& f : QDir(root).entryList({"*.pal"}, QDir::Files, QDir::Name))
                    {
                        if (!out.contains(f))
                        {
                            out << f;
                        }
                    }
                }
            }
            return out;
        });

    // Disable "already disabled" context menus on the QDockWidgets
    ui->propertyDockWidget->setContextMenuPolicy(Qt::PreventContextMenu);
    ui->undoHistoryDockWidget->setContextMenuPolicy(Qt::PreventContextMenu);

    // A picture that was asked for and is decoded now is drawn
    connect(mImageStore->Notifier(), &ImageStoreNotifier::Decoded, mScene.get(), [this]()
        {
            mScene->update();
        });
    mScene->BuildFromModel(QDir(mPathDirectory).absolutePath());
    RefreshColours();
    // (a measurement switch: decode every picture at once as the editor used to, to compare the open time and the memory)
    if (qEnvironmentVariableIsSet("RELIVE_EDITOR_EAGER_PICTURES"))
    {
        mModel->ForEachShownImage([](const ImageRef& image)
            {
                image.Pixmap();
            });
    }

    // Layer images added since the last save are on disk, but the layers file that lists them is only
    // written at a save: put back the ones a recovered document had.
    for (const auto& [camX, camY] : tabRecovery.mLayerCells)
    {
        EditorCamera* pCamera = mModel->CameraAt(camX, camY);
        if (!pCamera || pCamera->mName.empty())
        {
            continue;
        }
        const QString base = mPathDirectory + "/" + QString::fromStdString(pCamera->mName);
        const auto restore = [&](ImageRef& layer, const char* suffix)
        {
            if (layer.IsNull() && QFile::exists(base + suffix + ".png"))
            {
                layer = CreateImage(QPixmap(base + suffix + ".png"));
            }
        };
        restore(pCamera->mCameraImageandLayers.mForegroundLayer, "fg");
        restore(pCamera->mCameraImageandLayers.mForegroundWellLayer, "fg_well");
        restore(pCamera->mCameraImageandLayers.mBackgroundLayer, "bg");
        restore(pCamera->mCameraImageandLayers.mBackgroundWellLayer, "bg_well");
        mLayersFileDirty.insert({camX, camY});
    }

    // Autosave: any change to the model (an edit, an undo, a redo) starts or restarts the timer.
    mAutosaveTimer.setSingleShot(true);
    connect(&mAutosaveTimer, &QTimer::timeout, this, &EditorTab::WriteRecoveryCopy);
    mAutosaveObserver = std::make_unique<AutosaveObserver>(*this);
    mModel->AddObserver(mAutosaveObserver.get());

    mScene->UpdateSceneRect();

    ui->graphicsView->setScene(mScene.get());

    mUndoStack.setUndoLimit(100);
    ui->undoView->setStack(&mUndoStack);

    static_cast<PropertyTreeWidget*>(ui->treeWidget)->Init(this);

    addDockWidget(Qt::RightDockWidgetArea, ui->propertyDockWidget);
    addDockWidget(Qt::RightDockWidgetArea, ui->undoHistoryDockWidget);
    mMotionPreview = new MotionPreviewPanel(this);
    addDockWidget(Qt::RightDockWidgetArea, mMotionPreview);
    // Links on the path view (switches and exits), and the Switches dock (hidden until asked for)
    mLinks = new LinkOverlay(*this, [this](const std::string& level, int path, bool& fromMod) -> std::string
        {
            return mPathFinder ? mPathFinder(level, path, fromMod) : std::string();
        });
    mScene->addItem(mLinks);
    mSwitches = new SwitchesPanel(this, mLinks);
    addDockWidget(Qt::RightDockWidgetArea, mSwitches);
    mSwitches->hide();
    mLeads = new LeadsHerePanel(this);
    addDockWidget(Qt::RightDockWidgetArea, mLeads);
    connect(mLeads, &LeadsHerePanel::FollowRequested, this, [this](LeadSource s)
        {
            emit FollowLeadRequested(s);
        });

    ui->propertyDockWidget->setMinimumWidth(310);
    // Wide enough that values such as "Abe's Exoddus" or a door type are not cut off
    resizeDocks({ui->propertyDockWidget}, {480}, Qt::Horizontal);
    // and tall: the undo history needs only a few rows
    resizeDocks({ui->propertyDockWidget, ui->undoHistoryDockWidget}, {650, 150}, Qt::Vertical);

    setContextMenuPolicy(Qt::PreventContextMenu);

    connect(&mUndoStack , &QUndoStack::cleanChanged, this, &EditorTab::UpdateTabTitle);

    // The level's own values (level_info.json, one folder above the path's): shown with the path's properties; the main window keeps them up to date from the level's document
    mModel->SetLevelFacts(LevelProperties::FromFile(QDir(mPathDirectory).absoluteFilePath(QStringLiteral("../level_info.json")).toStdString()));
    mScene->SetLayersShown(LayersWanted());
    SyncPropertyEditor();
}

// The layers are drawn over the sprites when the option is on and there are sprites to draw them over (or the overlays are off, which shows the picture as the game does)
bool EditorTab::LayersWanted() const
{
    return mSprites && mSprites->LayersShown() && (mSprites->Enabled() || !mSprites->OverlaysShown());
}

void EditorTab::SelectCamera(EditorCamera* pCamera)
{
    SelectionHandle handle;
    handle.mCamera = pCamera;
    mSelection.Set({handle});
}

void EditorTab::MotionPreviewChanged()
{
    if (mMotionPreview)
    {
        mMotionPreview->Refresh();
    }
}

void EditorTab::StepAnimation()
{
    if (!mSprites || mScene->views().isEmpty())
    {
        return;
    }
    mSprites->AdvanceAnimation();
    QGraphicsView* view = mScene->views().first();
    for (QGraphicsItem* item : mScene->items(view->mapToScene(view->viewport()->rect()).boundingRect()))
    {
        if (auto* rectItem = dynamic_cast<ResizeableRectItem*>(item))
        {
            rectItem->StepAnimation();
        }
    }
}

void EditorTab::SpritesChanged()
{
    if (mLinks)
    {
        mLinks->setVisible(!mSprites || mSprites->OverlaysShown());
    }
    mScene->SetLayersShown(LayersWanted());
    for (QGraphicsItem* item : mScene->items())
    {
        if (auto* rectItem = dynamic_cast<ResizeableRectItem*>(item))
        {
            rectItem->SpritesChanged();
        }
        else if (auto* arrowItem = dynamic_cast<ResizeableArrowItem*>(item))
        {
            arrowItem->setVisible(!mSprites || mSprites->OverlaysShown());
        }
        else if (auto* cameraItem = dynamic_cast<CameraGraphicsItem*>(item))
        {
            cameraItem->SetOutlineShown(!mSprites || mSprites->OverlaysShown());
        }
    }
}

ResizeableRectItem* EditorTab::MakeResizeableRectItem(MapObjectBase* pMapObject)
{
    return new ResizeableRectItem(ui->graphicsView, pMapObject, *mModel, mScene->GetTransparencySettings().MapObjectTransparency(), mSnapSettings, *this, mSprites);
}

ResizeableArrowItem* EditorTab::MakeResizeableArrowItem(CollisionObject* pCollisionObject)
{
    auto* item = new ResizeableArrowItem(ui->graphicsView, pCollisionObject, *mModel, mScene->GetTransparencySettings().CollisionTransparency(), mSnapSettings, *this);
    item->setVisible(!mSprites || mSprites->OverlaysShown());
    return item;
}

CameraGraphicsItem* EditorTab::MakeCameraGraphicsItem(EditorCamera* pCamera, int x, int y, int w, int h)
{
    auto* item = new CameraGraphicsItem(pCamera, x, y, w, h, mScene->GetTransparencySettings().CameraTransparency());
    item->SetOutlineShown(!mSprites || mSprites->OverlaysShown());
    item->SetLabelClickedHandler([this](EditorCamera* camera)
    {
        SelectCamera(camera);
    });
    return item;
}

void EditorTab::OnSelectionChanged()
{
    if (mLinks)
    {
        mLinks->Invalidate();
    }
    SyncPropertyEditor();
    MotionPreviewChanged();
}

void EditorTab::SyncPropertyEditor()
{
    const auto& selected = mSelection.Handles();
    if (selected.size() == 1)
    {
        PopulatePropertyEditor(selected[0]);
    }
    else if (selected.empty())
    {
        // Nothing selected: the path's own properties
        PopulatePropertyEditor(SelectionHandle());
    }
    else
    {
        ClearPropertyEditor();
    }
}

QStringList EditorTab::LevelNames() const
{
    return mLevelNames ? mLevelNames(mModel->Game()) : QStringList();
}

void EditorTab::RefreshColours()
{
    const PathProperties& p = mModel->Properties();
    // An ender path of AE carries values of its own that replace the level's: reverb, music, Mudokon counts, and the colours
    const bool ender = p.mHasOwnReverb || p.mHasOwnMusic || p.mHasOwnMuds || p.mHasOwnTints || p.mHasOwnPalettes;
    if (mModel->Game() != GameType::eAe || !ender)
    {
        mColours->Clear();
        return;
    }
    const bool own = p.mHasOwnTints || p.mHasOwnPalettes;
    const auto change = [this](const std::function<void(PathProperties&)>& fn, const QString& text)
    {
        PendingEdit pending = BeginEdit(text.toStdString());
        mModel->EditProperties(fn);
        CommitEdit(pending, GetScene().SelectedHandles(), text.toStdString());
        return true;
    };
    if (own)
    {
        mColours->SetSource(p.mOwnColours, true, tr("This path's OWN colours: they replace the level's colours for this path (an ender path has its own)."),
            [change](const ColourTables& tables, const QString& text)
            {
                return change([&](PathProperties& pp)
                    {
                        pp.mOwnColours = tables;
                    }, text);
            });
    }
    else
    {
        mColours->SetSource(mModel->Level().mColours, false, tr("This path uses the level's colours (shown here, read only). Give the path colours of its own to change them for this path alone."), nullptr);
    }
    mColours->SetOverride(true, own, [this, change](bool on)
        {
            if (on)
            {
                const ColourTables levelColours = mModel->Level().mColours;
                change([&](PathProperties& pp)
                    {
                        pp.mHasOwnTints = true;
                        pp.mHasOwnPalettes = true;
                        pp.mOwnColours = levelColours;
                    }, tr("Give the path colours of its own"));
            }
            else
            {
                change([&](PathProperties& pp)
                    {
                        pp.mHasOwnTints = false;
                        pp.mHasOwnPalettes = false;
                        pp.mOwnColours = ColourTables();
                    }, tr("Use the level's colours"));
            }
        });
}

void EditorTab::EditTransparency()
{
    auto transparencyDialog = new TransparencyDialog(this, this);
    Dialogs::Exec(*transparencyDialog);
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
    // The selection as it is (a selected camera is not a scene item, so it is not in the scene's)
    return PendingEdit{mModel->Begin(text), mSelection.Handles()};
}

void EditorTab::CommitEdit(PendingEdit& pending, const std::vector<SelectionHandle>& selectionAfter, const std::string& text, const PropertyChange* pPropertyChange)
{
    std::unique_ptr<ModelEdit> edit = pending.mTx.Commit(text);
    if (edit)
    {
        auto* pCommand = new EditCommand(*mModel, mSelection, std::move(edit), pending.mSelectionBefore, selectionAfter);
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

int EditorTab::SnapSelectionToFloor()
{
    std::vector<MapObjectBase*> objects;
    for (const SelectionHandle& handle : mSelection.Handles())
    {
        if (handle.mObject && mModel->HasObject(handle.mObject))
        {
            objects.push_back(handle.mObject);
        }
    }
    PendingEdit pending = BeginEdit(QCoreApplication::translate("EditorTab", "Snap to floor").toStdString());
    const int moved = mModel->SnapToFloor(objects);
    CommitEdit(pending, mSelection.Handles());
    return moved;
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
    if (!clean || (mIsTempFile && !mGameDataCopy))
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
    if (iZoomLevel < KMaxZoom)
    {
        iZoomLevel = std::min(KMaxZoom, iZoomLevel * KZoomStep);
        ui->graphicsView->resetTransform();
        ui->graphicsView->setTransform(QTransform::fromScale(iZoomLevel, iZoomLevel), true);
        mScene->ViewScaleChanged();
    }
}

void EditorTab::ZoomOut()
{
    if (iZoomLevel > KMinZoom)
    {
        iZoomLevel = std::max(KMinZoom, iZoomLevel / KZoomStep);
        ui->graphicsView->resetTransform();
        ui->graphicsView->setTransform(QTransform::fromScale(iZoomLevel, iZoomLevel), true);
        mScene->ViewScaleChanged();
    }
}

void EditorTab::ResetZoom()
{
    iZoomLevel = 1.0f;
    ui->graphicsView->resetTransform();
    ui->graphicsView->setTransform(QTransform::fromScale(iZoomLevel, iZoomLevel), true);
    mScene->ViewScaleChanged();
}

EditorTab::~EditorTab()
{
    // Commands go before the scene does: destroying an edit tells the scene (through the model)
    // that the entities it owns are gone, and old commands that took items out of the scene tell
    // it the same.
    mUndoStack.disconnect();
    mUndoStack.clear();

    mSelection.RemoveObserver(this);

    // Closing the document, however the user decided to close it (saved, discarded, the editor
    // quitting) means there is nothing to recover: a recovery copy that is still there at the next
    // start is one that a crash left.
    mAutosaveTimer.stop();
    mModel->RemoveObserver(mAutosaveObserver.get());
    mRecovery->mStore.RemoveDocument(mRecoveryId);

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

void EditorTab::CollectCameraFiles(std::vector<std::pair<QString, QImage>>& images, std::vector<std::pair<QString, QByteArray>>& texts) const
{
    for (u32 x = 0; x < mModel->XSize(); x++)
    {
        for (u32 y = 0; y < mModel->YSize(); y++)
        {
            const EditorCamera* pCamera = mModel->CameraAt(x, y);
            if (!pCamera || pCamera->mName.empty())
            {
                continue;
            }
            const QString name = QString::fromStdString(pCamera->mName);
            const auto& layers = pCamera->mCameraImageandLayers;
            auto add = [&](const ImageRef& image, const QString& suffix)
            {
                if (!image.IsNull())
                {
                    images.emplace_back(name + suffix + QStringLiteral(".png"), image.Pixmap().toImage());
                }
            };
            add(layers.mCameraImage, QString());
            add(layers.mForegroundLayer, QStringLiteral("fg"));
            add(layers.mBackgroundLayer, QStringLiteral("bg"));
            add(layers.mForegroundWellLayer, QStringLiteral("fg_well"));
            add(layers.mBackgroundWellLayer, QStringLiteral("bg_well"));
            // The manifest of the layers, as a save writes it
            nlohmann::json names = nlohmann::json::array();
            for (const auto& [layer, suffix] : {std::make_pair(&layers.mForegroundLayer, "fg"), std::make_pair(&layers.mForegroundWellLayer, "fg_well"), std::make_pair(&layers.mBackgroundLayer, "bg"), std::make_pair(&layers.mBackgroundWellLayer, "bg_well")})
            {
                if (!layer->IsNull())
                {
                    names.push_back(pCamera->mName + suffix + ".png");
                }
            }
            nlohmann::json j;
            j["layers"] = names;
            texts.emplace_back(name + QStringLiteral(".json"), QByteArray::fromStdString(j.dump(4)));
        }
    }
}

QPointF EditorTab::ViewCenter() const
{
    return ui->graphicsView->mapToScene(ui->graphicsView->viewport()->rect().center());
}

void EditorTab::RequestPlayFrom(const QPointF& scenePos, bool withPosition)
{
    emit PlayFromHereRequested(scenePos, withPosition);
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

void EditorTab::PopulatePropertyEditor(const SelectionHandle& handle)
{
    ClearPropertyEditor();

    auto pTree = static_cast<PropertyTreeWidget*>(ui->treeWidget);
    pTree->Populate(handle);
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
    if (mGameDataCopy && IsClean())
    {
        return true; // nothing changed: nothing to save (Save all passes here)
    }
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
    QString jsonSaveFileName = Dialogs::SaveFileName(this, tr("Save " + mJsonFileName.toLocal8Bit() + " as json"), "", tr("Json Files (*.json);;All Files (*)"));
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
    const QString newDirectory = QFileInfo(jsonSaveFileName).path();
    if (mImagesInRecovery)
    {
        // The first save of a path that was never saved: its camera files go where it is saved.
        MoveRecoveredImagesTo(newDirectory);
        mImagesInRecovery = false;
        mRecovery->mStore.RemoveDocument(mRecoveryId);
    }
    mPathDirectory = newDirectory;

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

void EditorTab::ScheduleAutosave()
{
    if (mRecovery->mEnabled)
    {
        mAutosaveTimer.start(mRecovery->mDelayMs);
    }
}

void EditorTab::WriteRecoveryCopy()
{
    mAutosaveTimer.stop();
    if (!mRecovery->mEnabled)
    {
        return;
    }

    if (IsClean())
    {
        // Back to what is in the path file (an undo to the saved state): nothing to recover.
        mRecovery->mStore.RemoveDocument(mRecoveryId);
        return;
    }

    RecoveryInfo info;
    info.mDocumentId = mRecoveryId;
    info.mNeverSaved = mIsTempFile;
    info.mOriginalPath = mIsTempFile ? QString() : mJsonFileName;
    info.mName = QFileInfo(mJsonFileName).fileName();
    info.mGame = mModel->Game() == GameType::eAo ? "AO" : "AE";
    info.mTimeMs = QDateTime::currentMSecsSinceEpoch();
    info.mPid = RecoveryStore::OwnPid();
    info.mStartToken = RecoveryStore::StartTokenOf(info.mPid);
    info.mLayerCells.assign(mLayersFileDirty.begin(), mLayersFileDirty.end());

    // The layers files of a path that was never saved go in its recovery directory too, so that its
    // images can be told what layers they are (a saved path's are written at its save).
    if (mImagesInRecovery)
    {
        for (const auto& [camX, camY] : mLayersFileDirty)
        {
            const EditorCamera* pCamera = mModel->CameraAt(camX, camY);
            if (pCamera && !pCamera->mName.empty())
            {
                SaveCameraLayersJson(mPathDirectory, pCamera->mName, pCamera->mCameraImageandLayers);
            }
        }
    }

    if (!mRecovery->mStore.WriteDocument(info, mModel->ToJson()))
    {
        qWarning() << "Could not write the recovery copy to" << mRecovery->mStore.DocumentDirectory(mRecoveryId);
    }
}

// Moves a file, copying it if the two places are on different drives. False if it could not.
static bool MoveFile(const QString& from, const QString& to)
{
    if (QFile::exists(to))
    {
        QFile::remove(to);
    }
    if (QFile::rename(from, to))
    {
        return true;
    }
    if (QFile::copy(from, to))
    {
        QFile::remove(from);
        return true;
    }
    return false;
}

void EditorTab::MoveRecoveredImagesTo(const QString& directory)
{
    QDir().mkpath(directory);
    const QDir from(mPathDirectory);
    const QStringList files = from.entryList(QDir::Files);

    QStringList conflicts;
    for (const QString& file : files)
    {
        if (QFile::exists(directory + "/" + file))
        {
            conflicts.append(file);
        }
    }

    // Camera files that are already where the path is saved are not overwritten without asking.
    bool overwrite = true;
    if (!conflicts.isEmpty())
    {
        overwrite = Dialogs::Question(this, tr("Overwrite camera files?"),
                        tr("These camera files already exist where the path is saved:\n%1\n\nOverwrite them with the ones of this path?").arg(conflicts.join("\n"))) == QMessageBox::Yes;
    }

    for (const QString& file : files)
    {
        if (conflicts.contains(file) && !overwrite)
        {
            QFile::remove(mPathDirectory + "/" + file);
            continue;
        }
        MoveFile(mPathDirectory + "/" + file, directory + "/" + file);
    }
    // the pictures that were loaded from where they were are now in the new directory
    mImageStore->RebasePaths(mPathDirectory, directory);
}

bool EditorTab::DoSave(QString fileName)
{
    if (mSaveWrapper)
    {
        return mSaveWrapper([this, fileName]()
            {
                return DoSaveFile(fileName);
            });
    }
    return DoSaveFile(fileName);
}

bool EditorTab::DoSaveFile(QString fileName)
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
        mStartsModified = false;

        // What the recovery copy had is in the path file now. (A path that was never saved still has its
        // camera images in the copy: SaveAsPath moves them and then removes it.)
        mAutosaveTimer.stop();
        if (!mImagesInRecovery)
        {
            mRecovery->mStore.RemoveDocument(mRecoveryId);
        }
        mStatusBar->showMessage(tr("Saved"), 2000);
        return true;
    }
    else
    {
        Dialogs::Critical(this, "Error", "Failed to save " + fileName);
        mStatusBar->showMessage(tr("Save failed"));
        return false;
    }
}

void EditorTab::EditMapSize()
{
    auto pDlg = new ChangeMapSizeDialog(this, this);
    Dialogs::Exec(*pDlg);
    delete pDlg;
}

void EditorTab::UpdateCleanState()
{
    emit CleanChanged();
}

void EditorTab::AddObject()
{
    auto pDlg = new AddObjectDialog(this, this);
    Dialogs::Exec(*pDlg);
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
        Dialogs::Critical(this, tr("Error"), tr("Select exactly two collision lines to connect."));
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

void EditorTab::SetPathFinder(std::function<std::string(const std::string&, int, bool&)> finder)
{
    mPathFinder = std::move(finder);
    mLinks->Resolver().Forget();
    mLinks->Invalidate();
}

void EditorTab::SelectObjects(const std::vector<MapObjectBase*>& objects, bool frame)
{
    // As the mod tree selects: the items first, then the one command that records the change
    std::set<const MapObjectBase*> wanted(objects.begin(), objects.end());
    QList<QGraphicsItem*> oldSelection = mScene->selectedItems();
    mScene->clearSelection();
    QRectF bounds;
    for (const MapObjectBase* object : wanted)
    {
        if (ResizeableRectItem* item = mScene->ItemForObject(object))
        {
            item->setSelected(true);
            bounds = bounds.isNull() ? item->sceneBoundingRect() : bounds.united(item->sceneBoundingRect());
        }
    }
    QList<QGraphicsItem*> newSelection = mScene->selectedItems();
    if (newSelection != oldSelection)
    {
        AddCommand(new SetSelectionCommand(mSelection, mScene->HandlesOf(oldSelection), mScene->HandlesOf(newSelection)));
    }
    if (frame && !bounds.isNull())
    {
        CenterViewOn(bounds.center());
    }
}

void EditorTab::GoToTarget(MapObjectBase* object, int index)
{
    emit GoToTargetRequested(object, index);
}

bool EditorTab::FollowLinkAt(const QPointF& scenePos)
{
    return mLinks && mLinks->FollowAt(scenePos);
}

bool EditorTab::SelectObjectAt(const std::string& tlv, int x, int y)
{
    for (const auto& camera : mModel->GetCameras())
    {
        for (const auto& object : camera->mMapObjects)
        {
            if (object->XPos() == x && object->YPos() == y && ReflectedFields::Of(*object).mTlv == tlv)
            {
                SelectObjects({object.get()}, true);
                return true;
            }
        }
    }
    return false;
}

void EditorTab::AddCommand(QUndoCommand* pCmd)
{
    // A selection is an undo step but not a change: a game-data copy that has only been looked at stays unmodified
    const bool onlyLooking = mGameDataCopy && mUndoStack.isClean() && dynamic_cast<SetSelectionCommand*>(pCmd) != nullptr;
    mUndoStack.push(pCmd);
    if (onlyLooking)
    {
        mUndoStack.setClean();
    }
}

void EditorTab::ShowMessage(const QString& text, int ms)
{
    if (mStatusBar)
    {
        mStatusBar->showMessage(text, ms);
    }
}

static bool ApplyPlan(EditorTab& tab, const SwitchPlan& plan)
{
    PendingEdit pending = tab.BeginEdit(plan.mText);
    for (const SwitchPlan::Change& c : plan.mChanges)
    {
        tab.GetModel().EditObject(c.mObject, [&](MapObjectBase&)
            {
                c.mField.Set(c.mNewValue);
            });
    }
    tab.CommitEdit(pending, tab.GetSelection().Handles(), plan.mText);
    return true;
}

void EditorTab::ResetPicturePosition(MapObjectBase* object)
{
    int x = 0;
    int y = 0;
    if (!object || !mModel->HasObject(object) || !object->OwnPosition(x, y))
    {
        return;
    }
    object->DefaultOwnPosition(x, y);
    const std::string text = tr("Reset picture position").toStdString();
    PendingEdit pending = BeginEdit(text);
    mModel->SetOwnPosition(object, x, y);
    CommitEdit(pending, GetSelection().Handles(), text);
}

bool EditorTab::ConnectSwitch(MapObjectBase* writer, const std::string& writerLabel, MapObjectBase* reader, const std::string& readerLabel)
{
    const SwitchPlan plan = SwitchConnect::Connect(mLinks->Graph(), writer, writerLabel, reader, readerLabel);
    if (!plan.mOk)
    {
        ShowMessage(QString::fromStdString(plan.mError));
        return false;
    }
    return ApplyPlan(*this, plan);
}

bool EditorTab::DisconnectSwitch(MapObjectBase* object, const std::string& label)
{
    const SwitchPlan plan = SwitchConnect::Disconnect(mLinks->Graph(), object, label);
    if (!plan.mOk)
    {
        ShowMessage(QString::fromStdString(plan.mError));
        return false;
    }
    return ApplyPlan(*this, plan);
}
