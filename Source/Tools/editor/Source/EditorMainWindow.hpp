#pragma once

#include <QMainWindow>
#include <QPointer>
#include <QTimer>
#include <QSettings>
#include <QTemporaryDir>
#include <memory>
#include <map>
#include "EditorTab.hpp"
#include "ClipBoard.hpp"
#include "GridSnapSettings.hpp"
#include "ImageStore.hpp"
#include "RecoveryManager.hpp"
#include "SpriteLoader.hpp"
#include "../../relive_lib/GameType.hpp"

namespace Ui
{
    class FileSystem;
class EditorMainWindow;
}

class AutomationServer;
class EditorMod;
class ModTreeWidget;
class LevelDocument;
class GameConfigDocument;
class GameConfigPanel;
class ColoursEditor;
#include "GameConfigRows.hpp"
class LevelList;
struct LeadSource;
class PropertyTreeWidget;
class QDockWidget;
class QUndoView;
class QLabel;
class QPushButton;
class QMenu;
class QListWidget;

class EditorMainWindow final : public QMainWindow
{
    Q_OBJECT
    
public:
    explicit EditorMainWindow( QWidget* aParent = 0 );
    ~EditorMainWindow();

    // Currently active tab, or nullptr if none is open. Used by AutomationSceneCommands to
    // reach the graphics scene without exposing m_ui itself.
    EditorTab* CurrentTab() const;

    // Switches focus to an already-open tab - e.g. double-clicking a camera row in ModTreeWidget
    // should bring that camera's path to the front the same way double-clicking the path row
    // itself does (OpenPath's dedup-by-filename already does this for that case; this is the
    // same operation for a caller that already has the EditorTab*, not just its filename).
    void MakeTabCurrent(EditorTab* pTab);

    // Public wrapper for onOpenPath() - used by AutomationSceneCommands so tests can open a
    // known path directly instead of driving the real QFileDialog-based Open flow.
    bool OpenPath(QString fullFileName)
    {
        return onOpenPath(fullFileName);
    }
    // For the tests: a path file opened as it is, in no mod
    bool OpenPathWithoutMod(QString fullFileName)
    {
        return OpenPathFile(fullFileName);
    }
    // The folder of the mod a path file lies in (<mod>/levels/<level>/<n>/path.json with a modinfo.json), or empty
    static QString EnclosingModDir(const QString& file);
    // The game's own level_info.json of a level (empty if the game has no such level)
    QString GameLevelInfoFile(const QString& level) const;

    // Creates a new path at an explicit on-disk location and opens+saves it immediately (no
    // Save-As dialog) - used by ModTreeWidget's "New Path" context menu action, which already
    // knows exactly where the file should live (inside the mod's level folder). AddModelTab
    // (private) is the only thing that constructs an EditorTab, so this is the same kind of
    // public wrapper OpenPath() already is for onOpenPath().
    bool CreateAndOpenNewPath(QString jsonFileName, s32 pathId, GameType game, u32 xSize = 4, u32 ySize = 4);

    // A level's own values (its level_info.json) are a document of their own: shown in the Level panel when the level is selected in the mod tree, with their own undo stack, save and recovery.
    // Shows the values of the level `levelDir` of the open mod (what selecting its node in the mod tree does)
    void ShowLevel(const QString& levelDir);
    // Shows the values of the level the current tab's path is in: editable if it is a level of the open mod, else read only with the reason said
    void ShowLevelOfCurrentTab();
    // The level shown in the Level panel (nullptr: none), and whether Undo, Redo and Save act on it (it is what was selected last) rather than on the current tab
    LevelDocument* ShownLevel() const
    {
        return mLevelShown;
    }
    bool LevelIsCurrent() const
    {
        return mLevelIsCurrent;
    }
    // The game node: the open mod's game_config.json as a document of its own (global switches, story rules, start, menus), shown in the Game panel when its node is selected in the mod tree. Undo, Redo
    // and Save act on it while it is what was selected last. Null with no mod open.
    GameConfigDocument* GameDocument() const
    {
        return mGameDoc.get();
    }
    GameConfigPanel* GamePanel() const
    {
        return mGamePanel;
    }
    bool GameIsCurrent() const
    {
        return mGameIsCurrent;
    }
    void ShowGame();
    // The Game tab at one of its pages (the pages are the Game node's children in the mod tree)
    void ShowGamePage(int page);
    // The levels the level fields and the game node offer for a game: the original 28, the game's data and the open mod's (LevelList)
    LevelList& Levels(GameType game);
    // The levels of the open mod, made, renamed and deleted from the mod tree. All three change files and say why when they refuse (`error`):
    //  * Add: levels/<name>/ with a level_info.json that is the defaults or a copy of another level's values (`copyFrom`: a level of the mod or of the game; empty: the defaults).
    //  * Rename: the folder, and every door, well, portal and hand stone that names the level, and the game config's rules, endings and lists: in the open paths (an undo step in each, saved), in the closed path
    //    files and in game_config.json, written together as temporary files and put in place together. Refused while a path of the level is open, while an open path of the mod, the level's own panel or the
    //    game config has unsaved changes, or when the new name is taken.
    //  * Delete: only a level nothing names. Its folder goes to <mod>/deleted_levels/ (nothing is deleted).
    bool AddModLevel(const QString& name, const QString& copyFrom, QString* error);
    bool RenameModLevel(const QString& from, const QString& to, QString* error);
    bool DeleteModLevel(const QString& name, QString* error);
    // Where the level is named: the open paths, the closed path files and the game config, as lines for a list (the level's own paths are left out)
    QStringList ModLevelUsages(const QString& name);
    ColoursEditor* LevelColoursEditor() const
    {
        return mLevelColours;
    }
    // Shows the shown level's colour tables in the Level panel's tables (after a change of the level or of its document)
    void RefreshLevelColours();
    // Hides the Game panel (the document stays)
    void HideGame();
    // The document of a level_info.json that has one (a level shown, or with a path open in the open mod)
    LevelDocument* FindLevelDocument(const QString& levelInfoFile) const;

    // Exits and links. Follows exit `index` of an object of `tab`: opens the target path (the mod's, else a copy of the game's), frames its camera and selects the arrival object; on a broken exit says so
    // in the status bar. Back and forward go through the places visited like a browser. True if it went.
    bool GoToTargetOf(EditorTab* tab, MapObjectBase* object, int index);
    // "Find what leads here" for an arrival object (door, well, teleporter, bird portal exit): scans the path files of the mod, the folder the path is in and the game's data between events and lists the exits
    bool FindLeadsHere(EditorTab* tab, MapObjectBase* object);
    bool FollowLead(EditorTab* tab, const LeadSource& source);
    // Recent mods and paths (File and Mod menus, and the welcome page): full paths, most recent first, about 10 each, kept in the editor's ini (relive-editor.ini in the working directory):
    //   [recent]  mods=<dir>, <dir>, ...   paths=<file>, <file>, ...
    QStringList RecentList(const QString& kind) const;
    void AddRecent(const QString& kind, const QString& path);
    void ClearRecent(const QString& kind);
    void RebuildRecentMenus();
    bool OpenModDirectory(const QString& dir);
    bool GoBack();
    bool GoForward();
    // The shown place, for tests and automation
    struct Place final
    {
        QString mFile;
        std::string mTlv;
        int mX = 0, mY = 0;
        bool mHasObject = false;
    };
    Place CurrentPlace() const;
    int HistoryPosition() const
    {
        return mNavPos;
    }
    int HistorySize() const
    {
        return static_cast<int>(mNav.size());
    }
    // The links options: 0 off, 1 the selection (default), 2 everything
    void SetLinkMode(int mode);
    int LinkMode() const
    {
        return mLinkMode;
    }

private slots:
    void on_actionNewMod_triggered();
    void on_actionOpenMod_triggered();
    void on_actionCloseMod_triggered();
    void on_actionDark_Fusion_theme_triggered();

    void on_actionDark_theme_triggered();

    void on_action_about_qt_triggered();

    void on_action_about_triggered();

    void onCloseTab(int index);

    void on_action_open_path_triggered();

    void on_action_zoom_reset_triggered();

    void on_action_zoom_in_triggered();

    void on_action_zoom_out_triggered();

    void on_action_undo_triggered();

    void on_action_redo_triggered();

    void on_action_delete_selected_items_triggered();

    void on_action_save_path_triggered();

    void on_actionSave_all_triggered();


    void on_tabWidget_currentChanged(int index);




    void on_actionEdit_map_size_triggered();

    void on_actionNew_path_triggered();

    void on_actionSave_As_triggered();

    void on_actionAdd_object_triggered();

    void on_actionAdd_collision_triggered();

    void on_actionConnect_collisions_triggered();

    void on_action_close_path_triggered();

    void on_actionItem_transparency_triggered();

    void on_action_toggle_show_grid_triggered();

    void on_actionCut_triggered();

    void on_actionCopy_triggered();

    void on_actionPaste_triggered();

    void on_action_snap_collision_items_on_x_toggled(bool on);

    void on_action_snap_map_objects_x_toggled(bool on);

    void on_action_snap_collision_objects_on_y_toggled(bool on);

    void on_action_snap_map_objects_y_toggled(bool on);

private:
    void readSettings();
    void setMenuActionsEnabled(bool enable);
    // Opens a path of a mod: the mod it lies in is found from the folder layout (<mod>/levels/<level>/<n>/path.json) and opened first when it is not the open one.
    // A file that lies in no mod is not opened: the user is offered a new mod made from it
    bool onOpenPath(QString fileName);
    // The path as a tab, whatever mod is open (what the test commands use to open a fixture; the routes of the user all go through onOpenPath)
    bool OpenPathFile(QString fileName);
    bool OfferNewModFromPath(const QString& file);
    bool NewModFromPath(const QString& file);
    void AddFromTheGame(bool wholeLevel);
    EditorTab* AddModelTab(std::unique_ptr<Model> model, QString fileName, bool isTempFile, const TabRecovery& tabRecovery = TabRecovery());

    // Autosave: at startup, offers the recovery copies earlier editors left; recovers one.
    void OfferRecovery();
    bool RecoverDocument(const RecoveryInfo& info);
    void ShowAutosaveSettings();
    void UpdateWindowTitle();
    void DisconnectTabSignals();
    void closeEvent(QCloseEvent* pEvent) override;

    // Closes every open tab (each honoring its own unsaved-changes prompt via onCloseTab).
    // Returns false (leaving whatever's still open alone) if the user cancels any of those
    // prompts, so a mod switch that triggers this can abort rather than leave the tree/tabs out
    // of sync with each other.
    bool CloseAllTabs();

    // Common path for New Mod/Open Mod: closes every open tab (see CloseAllTabs), swaps
    // mCurrentMod, repopulates the mod tree, updates the window title, and persists
    // "last_open_mod_dir" (same QSettings/relive-editor.ini idiom "last_open_dir"/"theme"/
    // "windowState" already use) so it can be auto-reopened on next launch. Returns false (mod
    // left unchanged) if CloseAllTabs was cancelled.
    bool SwitchToMod(std::unique_ptr<EditorMod> pMod);

    LevelDocument* EnsureLevelDocument(const QString& levelInfoFile, const QString& levelName, const std::string& readOnlyReason);
    void LevelDocumentChanged(LevelDocument* pLevel);
    void PushLevelValuesTo(EditorTab* pTab);
    void ShowLevelDocument(LevelDocument* pLevel);
    void SetLevelIsCurrent(bool current);
    void SetGameIsCurrent(bool current);
    // The Game and Level panels that the mod tree opened go away when a path tab has the focus and the tree's selection is not their node (they stay while their node is selected)
    // The Level and Game pages are tabs of the main tab widget: shown (added, or focused) and hidden (removed) here, and their tab text kept
    void SetPanelShown(QWidget* page, bool shown);
    bool PanelShown(const QWidget* page) const;
    void SetPanelTitle(QWidget* page, const QString& title);
    // The path tabs only (the tab widget also holds the settings pages)
    std::vector<EditorTab*> PathTabs() const;
    EditorTab* PathTabAt(int index) const;
    // Closing a settings page: asks when its document has unsaved changes (Save, Discard, Cancel); false if cancelled
    bool ClosePanelTab(QWidget* page);
    // The settings page that is the current tab, or nullptr
    QWidget* CurrentPanel() const;
    void EnsureGameDocument();
    std::string GameConfigBaseText() const;
    void GameDocumentChanged();
    // What the game node asks of the paths of the mod: where a global switch is named, and changing the name in the open tabs and the closed files
    int GlobalSwitchUsagesInPaths(const std::string& name, std::vector<QString>* where) const;
    // Brings the names in a tab of the mod to what the game config says they are now (one undo step in the tab), from the names the tab was last given
    void ReconcileTabNames(EditorTab* pTab);
    bool CollectClosedPathRenames(const std::vector<std::pair<std::string, std::string>>& renames, std::vector<std::pair<QString, std::string>>& writes);
    // Saves the game config together with the paths that the renames of its switches change: see SaveTogether
    bool SaveTogether(EditorTab* self, const std::function<bool()>& saveSelf);
public:
    bool SaveGame();
private:
    bool mSavingTogether = false;
    // Paths of the open mod, as files (open or not)
    QStringList ModPathFiles() const;
    // Asks what to do with each level whose values have unsaved changes (Save, Discard or Cancel). False: cancelled (or a save failed).
    bool ResolveUnsavedLevels();
    bool AnyLevelDirty() const;
    // Where the level_info.json of a tab's path is, and whether it is in the open mod
    QString LevelInfoFileOf(const EditorTab* pTab) const;
    bool IsInOpenMod(const QString& fileName) const;
private:
    std::string FindPathFileFor(const EditorTab* tab, const std::string& level, int path, bool& fromMod) const;
    EditorTab* OpenTargetFile(const QString& file, bool fromMod, const std::string& level, int path);
    void ShowPlace(const Place& place);
    void ApplyLinkOptions(EditorTab* tab);
    std::vector<Place> mNav;
    int mNavPos = -1;
    int mLinkMode = 1;
    int mForegroundMode = 1;
    bool mShowSwitchesPanel = false;
    QMenu* mRecentModsMenu = nullptr;
    QListWidget* mWelcomeMods = nullptr;
    QListWidget* mWelcomePaths = nullptr;
    QAction* mShowLinksAction = nullptr;
    QAction* mShowAllLinksAction = nullptr;
    QAction* mShowSwitchesPanelAction = nullptr;
    QAction* mGoToTargetAction = nullptr;
    QAction* mGoBackAction = nullptr;
    QAction* mGoForwardAction = nullptr;
    std::map<QString, std::unique_ptr<LevelDocument>> mLevelDocs;
    LevelDocument* mLevelShown = nullptr;
    bool mLevelIsCurrent = false;
    // The Level and Game settings are pages of the main tab widget (opened from the mod tree), not docks
    QWidget* mLevelDock = nullptr;
    // The path tab that was current last (a settings tab being current has no scene: path commands act on this one)
    QPointer<EditorTab> mLastPathTab;
    PropertyTreeWidget* mLevelProperties = nullptr;
    QUndoView* mLevelHistory = nullptr;
    QLabel* mLevelNote = nullptr;
    QPushButton* mLevelRemoveOverride = nullptr;
    void UpdateLevelNote(LevelDocument* pLevel);
    std::unique_ptr<LevelList> mLevelListAe;
    std::unique_ptr<LevelList> mLevelListAo;
    void RefreshLevelRoots();
    // What the Start form of the game node knows about the start camera (its level's path file: does the camera exist, has it a continue point, a start controller); read once per file change
    GameConfigRows::StartFacts StartFactsFor(const std::string& level, int path, int camera);
    struct StartFileFacts final
    {
        qint64 mTime = 0;
        qint64 mSize = 0;
        std::map<int, std::pair<bool, bool>> mCameras; // camera number -> (continue point, start controller)
    };
    std::map<QString, StartFileFacts> mStartFileFacts;
    ColoursEditor* mLevelColours = nullptr;
    std::unique_ptr<GameConfigDocument> mGameDoc;
    bool mGameIsCurrent = false;
    QWidget* mGameDock = nullptr;
    GameConfigPanel* mGamePanel = nullptr;
    QUndoView* mGameHistory = nullptr;
    QLabel* mGameNote = nullptr;
    Ui::EditorMainWindow* m_ui;
    QSettings m_Settings;
    ClipBoard mClipBoard;
    // Global to all tabs
    GridSnapSettings mSnapSettings;

    // The one place camera images live, for every tab (see ImageStore). Its files go in a
    // temporary directory that is removed on quitting. The tabs share ownership of the store: they
    // can be destroyed after the window's own members (a tab that was removed from the tab widget
    // is only deleted with its parent).
    QTemporaryDir mImageTempDir;
    std::shared_ptr<ImageStore> mImageStore;
    std::shared_ptr<RecoveryManager> mRecovery;
    // What the objects' sprites share: on or off, and where the converted data is (see SpriteLoader.hpp).
    // The editor's one FileSystem, passed down to what reads the data directories
    std::shared_ptr<FileSystem> mFileSystem;
    std::shared_ptr<SpriteContext> mSprites;
    QAction* mShowSpritesAction = nullptr;
    QAction* mShowOverlaysAction = nullptr;
    QAction* mShowLayersAction = nullptr;
    QAction* mShowShadowZonesAction = nullptr;
    QAction* mAnimateAction = nullptr;
    QTimer* mAnimateTimer = nullptr;
    QAction* mSnapToFloorAction = nullptr;
    QAction* mPlayFromHereAction = nullptr;
    QString mEngineSetting;
    // Games started by Play from here: each has a temporary mod that is removed when it exits
    void RunGameFrom(EditorTab* tab, const QPointF& scenePos, bool withPosition);
    void ShowPlaySettings();
    QString mEnginePathArgument;
    QString mGameDataDir;
    QAction* mAutosaveSettingsAction = nullptr;
    QString mUnthemedStyle;
    std::unique_ptr<AutomationServer> mAutomationServer;
    std::unique_ptr<EditorMod> mCurrentMod;
    ModTreeWidget* mModTree = nullptr;
};
