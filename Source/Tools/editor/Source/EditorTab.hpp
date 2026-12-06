#pragma once

#include <optional>
#include <QStringList>
#include "../../relive_lib/GameType.hpp"

#include <QMainWindow>
#include <QDockWidget>
#include <QCloseEvent>
#include <QGraphicsScene>
#include <QUndoStack>
#include <QPainter>
#include <QTreeWidget>
#include <QApplication>
#include <functional>
#include <memory>
#include "GridSnapSettings.hpp"
#include "ImageStore.hpp"
#include "SelectionHandle.hpp"
#include "PropertyChange.hpp"
#include "EditCommand.hpp"
#include "Selection.hpp"
#include "RecoveryManager.hpp"
#include <QTimer>
#include <string>
#include <set>
#include <vector>

namespace Ui
{
    class EditorTab;
}

class EditorGraphicsScene;
class ColoursEditor;
class ResizeableArrowItem;
class ResizeableRectItem;
class CameraGraphicsItem;
class MapObjectBase;
struct SwitchPlan;
class CollisionObject;
class ClipBoard;
class GridSnapSettings;
struct EditorCamera;
class Model;
struct PendingEdit;

class AutosaveObserver;
class LinkOverlay;
class SwitchesPanel;
class LeadsHerePanel;
struct LeadSource;
class MapObjectBase;
class SpriteContext;

class EditorTab final : public QMainWindow, public IGridPointSnapper, private ISelectionObserver
{
    Q_OBJECT
public:
    EditorTab(QTabWidget* aParent, std::unique_ptr<Model> model, QString jsonFileName, bool isTempFile, QStatusBar* pStatusBar, GridSnapSettings& snapSettings, std::shared_ptr<ImageStore> imageStore, std::shared_ptr<RecoveryManager> recovery, std::shared_ptr<SpriteContext> sprites, const TabRecovery& tabRecovery = TabRecovery());
    ~EditorTab();
    void ZoomIn();
    void ZoomOut();
    void ResetZoom();
    bool Save();
    bool SaveAs();
    // Does what SaveAs() does after the user picks a path via QFileDialog, but with an
    // explicit path instead - used by AutomationSceneCommands so tests can save to a known
    // (e.g. temp) location without driving a real file dialog.
    bool SaveAsPath(QString jsonSaveFileName);
    QString GetJsonFileName() const { return mJsonFileName; }
    Model& GetModel() const { return *mModel; }
    void ClearPropertyEditor();
    void PopulatePropertyEditor(const SelectionHandle& handle);

    // What is selected in this tab: the scene, the property editor and the mod tree follow it.
    Selection& GetSelection()
    {
        return mSelection;
    }
    void Undo();
    void Redo();
    void wheelEvent(QWheelEvent* pEvent) override;
    EditorGraphicsScene& GetScene()
    {
        return *mScene;
    }

    // Scrolls the graphics view so scenePos is in the middle of the viewport - e.g. double-
    // clicking a camera's row in ModTreeWidget.
    void CenterViewOn(const QPointF& scenePos);

    // The sprites were switched on or off (or the data they come from changed): every object looks again.
    void SpritesChanged();
    bool LayersWanted() const;

    void EditMapSize();

    // Starts an edit of the model: changes go through Model methods until CommitEdit(), which
    // pushes one undo command for them (nothing is pushed if nothing changed). selectionAfter is
    // what is selected once the edit has been made; undoing it selects what was selected now.
    PendingEdit BeginEdit(const std::string& text);
    // A property edit passes what it changed too: the history text is built from it, and a merged
    // edit builds it again from the first "from" and the last "to".
    void CommitEdit(PendingEdit& pending, const std::vector<SelectionHandle>& selectionAfter, const std::string& text = std::string(), const PropertyChange* pPropertyChange = nullptr);

    // Deletes (or cuts: the caller has already copied them) the entities, as one undo step.
    void DeleteItems(const std::vector<SelectionHandle>& items, bool isCut);
    // "Snap to floor": runs placement on the selected objects, one undo step. Returns how many moved.
    int SnapSelectionToFloor();
    // Adds a collision line from p1 to p2 (clamped into the map) and selects it.
    void AddCollisionLine(QPoint p1, QPoint p2);

    void AddCommand(QUndoCommand* pCmd);

    bool IsClean() const
    {
        return (!mIsTempFile || mGameDataCopy) && mUndoStack.isClean() && !mStartsModified;
    }
    // A tab that holds a copy of the game's own path file (opened by following an exit): it is not a document of its own until edited, so it closes without a question while nothing is changed;
    // Save (As) never writes the game's file
    void SetGameDataCopy(bool copy)
    {
        mGameDataCopy = copy;
        UpdateTabTitle(IsClean());
    }

    // The recovery document of this tab (see RecoveryStore).
    QString RecoveryDocumentId() const
    {
        return mRecoveryId;
    }

    // Starts (or restarts) the timer that writes the recovery copy; called when the model changed.
    void ScheduleAutosave();

    // Writes the recovery copy now (what the autosave timer does once edits stop for a while).
    void WriteRecoveryCopy();

    void UpdateCleanState();
    void UpdateTabTitle(bool clean);

    void AddObject();
    void AddCollision();

    void ConnectCollisions();

    ResizeableRectItem* MakeResizeableRectItem(MapObjectBase* pMapObject);
    ResizeableArrowItem* MakeResizeableArrowItem(CollisionObject* pCollisionObject);
    CameraGraphicsItem* MakeCameraGraphicsItem(EditorCamera* pCamera, int x, int y, int w, int h);

    // A layer image (not the main one) of the camera in this cell of the grid was changed: its
    // layers file ("<camera>.json", which lists what layers it has) is written when the path is
    // saved, not on every undo and redo.
    void MarkLayersFileDirty(int camX, int camY);

    void SyncPropertyEditor();

    // Puts pixels in the editor's ImageStore as an image of this tab (a null ref for a null pixmap).
    ImageRef CreateImage(const QPixmap& pixmap)
    {
        return mImageStore->Create(mImageTabId, pixmap);
    }
    // A picture of a file that is decoded when it is painted (see ImageStore::CreateFromFile)
    ImageRef CreateImageFromFile(const QString& file)
    {
        return mImageStore->CreateFromFile(mImageTabId, file);
    }
    int ImageTabId() const
    {
        return mImageTabId;
    }
    // The game node's global switch names (set by the window; empty with no mod open)
    using GlobalNamesFn = std::function<std::optional<std::vector<std::string>>()>;
    void SetGlobalSwitchNames(GlobalNamesFn fn)
    {
        mGlobalNames = std::move(fn);
    }
    std::vector<std::string> GlobalSwitchNames() const
    {
        const auto names = mGlobalNames ? mGlobalNames() : std::nullopt;
        return names ? *names : std::vector<std::string>();
    }
    // The levels a level field offers (set by the window: the original 28 and the data's and the open mod's)
    using LevelNamesFn = std::function<QStringList(GameType)>;
    void SetLevelNames(LevelNamesFn fn)
    {
        mLevelNames = std::move(fn);
    }
    QStringList LevelNames() const;
    bool HasLevelNames() const
    {
        return static_cast<bool>(mLevelNames);
    }
    bool HasGlobalSwitchNames() const
    {
        return mGlobalNames && mGlobalNames().has_value();
    }
    // The names of the global switches (by identity) that this tab's model has been given, so a later change of the game config is applied as a difference (GameConfigDocument::Difference)
    const std::vector<std::pair<int, std::string>>& GlobalNamesGiven() const
    {
        return mGlobalNamesGiven;
    }
    void SetGlobalNamesGiven(std::vector<std::pair<int, std::string>> names)
    {
        mGlobalNamesGiven = std::move(names);
    }
    // What the window wraps around the write of this path's file (the game config is saved in the same operation when it has renames that are not saved)
    void SetSaveWrapper(std::function<bool(const std::function<bool()>&)> wrapper)
    {
        mSaveWrapper = std::move(wrapper);
    }
    // Shows the path's own colour tables (an AE ender path) in the colours panel under the properties, or the level's, read only, with the choice to give the path its own
    void RefreshColours();
    ColoursEditor* Colours() const
    {
        return mColours;
    }
    ImageStore& Images() const
    {
        return *mImageStore;
    }

    void EditTransparency();

    void Cut(ClipBoard& clipBoard);
    void Copy(ClipBoard& clipBoard);
    void Paste(ClipBoard& clipBoard);

    QString GetPathDirectory() const
    {
        return mPathDirectory;
    }

    // The scene point at the middle of what the view shows
    QPointF ViewCenter() const;
    // The motion preview of the selected drill (view state): the dock
    class MotionPreviewPanel* GetMotionPreview() const
    {
        return mMotionPreview;
    }
    void MotionPreviewChanged();
    // Selects a camera cell (its name label was clicked): the property panel shows its properties; the scene items are deselected
    void SelectCamera(EditorCamera* pCamera);
    // One tick of "Animate objects": the shared animation goes on and the objects in view move to their frame (only those whose frame changed are drawn again)
    void StepAnimation();
    SpriteContext* GetSpriteContext() const
    {
        return mSprites.get();
    }
    // The camera pictures and layers manifests as the editor has them, by file name (for Play from here)
    void CollectCameraFiles(std::vector<std::pair<QString, QImage>>& images, std::vector<std::pair<QString, QByteArray>>& texts) const;
    // Links drawn on the path (switch links and exits) and the Switches dock
    LinkOverlay* Links() const
    {
        return mLinks;
    }
    LeadsHerePanel* LeadsHere() const
    {
        return mLeads;
    }
    SwitchesPanel* Switches() const
    {
        return mSwitches;
    }
    // Where the paths of other levels and paths are (the window knows the open mod and the game data): used to follow and check exits
    void SetPathFinder(std::function<std::string(const std::string& level, int path, bool& fromMod)> finder);
    // Makes these objects the selection (through the undo stack like any selection) and shows them in the view
    void SelectObjects(const std::vector<MapObjectBase*>& objects, bool frame);
    // Follows exit `index` of an object (see LinkTargets::Of): the window opens the target path and selects the arrival object
    void GoToTarget(MapObjectBase* object, int index);
    void RequestFindLeads(MapObjectBase* object)
    {
        emit FindLeadsRequested(object);
    }
    // Connects a writer's switch field to a reader's (see SwitchConnect): one undo step "Connect Lever to Door via switch 12". Empty labels pick the only field. False (with a message in the status bar) if it cannot.
    // Puts the position an object keeps of its own (a security door's X and Y) back where the originals have it against its rectangle: one undo step
    void ResetPicturePosition(MapObjectBase* object);
    bool ConnectSwitch(MapObjectBase* writer, const std::string& writerLabel, MapObjectBase* reader, const std::string& readerLabel);
    // Sets a reader's field to "none": one undo step "Disconnect Door from switch 12"
    bool DisconnectSwitch(MapObjectBase* object, const std::string& label);
    void ShowMessage(const QString& text, int ms = 6000);
    // A double click at a scene point on an exit badge follows it; true if it did
    bool FollowLinkAt(const QPointF& scenePos);
    // Selects the object at this place of the path whose TLV is this (the arrival object of a followed exit), frames its camera
    bool SelectObjectAt(const std::string& tlv, int x, int y);
    // Asks the window to run the game from a point of the path ("Play from here")
    void RequestPlayFrom(const QPointF& scenePos, bool withPosition);

signals:
    void CleanChanged();
    void PlayFromHereRequested(QPointF scenePos, bool withPosition);
    void GoToTargetRequested(MapObjectBase* object, int index);
    void FollowLeadRequested(const LeadSource& source);
    void FindLeadsRequested(MapObjectBase* object);

private slots:

    void cleanChanged(bool clean);

private:
    void OnSelectionChanged() override;
    void PasteItems(ClipBoard& clipBoard);
    bool DoSave(QString fileName);

    int SnapX(bool enabled, int x) override;
    int SnapY(bool enabled, int y) override;

    Ui::EditorTab* ui = nullptr;
    float iZoomLevel = 1.0f;
    std::unique_ptr<Model> mModel;
    Selection mSelection;
    QUndoStack mUndoStack;
    std::unique_ptr<EditorGraphicsScene> mScene;
    QString mJsonFileName;

    QTabWidget* mParent = nullptr;
    bool mIsTempFile = false;
    bool mGameDataCopy = false;

    QStatusBar* mStatusBar = nullptr;

    GridSnapSettings& mSnapSettings;
    std::shared_ptr<ImageStore> mImageStore;
    GlobalNamesFn mGlobalNames;
    LevelNamesFn mLevelNames;
    ColoursEditor* mColours = nullptr;
    std::function<bool(const std::function<bool()>&)> mSaveWrapper;
    bool DoSaveFile(QString fileName);
    std::vector<std::pair<int, std::string>> mGlobalNamesGiven;
    int mImageTabId = 0;
    QString mPathDirectory;
    class MotionPreviewPanel* mMotionPreview = nullptr;
    LinkOverlay* mLinks = nullptr;
    SwitchesPanel* mSwitches = nullptr;
    LeadsHerePanel* mLeads = nullptr;
    std::function<std::string(const std::string&, int, bool&)> mPathFinder;

    // Autosave: the recovery copy is written a short while after the last change to the model.
    std::shared_ptr<RecoveryManager> mRecovery;
    std::shared_ptr<SpriteContext> mSprites;
    QString mRecoveryId;
    QTimer mAutosaveTimer;
    std::unique_ptr<AutosaveObserver> mAutosaveObserver;
    // Opened from a recovery copy and not saved since: modified although the undo stack is clean.
    bool mStartsModified = false;
    // The camera images are in the recovery document's images directory (a path never saved).
    bool mImagesInRecovery = false;
    void MoveRecoveredImagesTo(const QString& directory);
    // Cells of the grid whose camera had a layer changed since the path was opened.
    std::set<std::pair<int, int>> mLayersFileDirty;
};
