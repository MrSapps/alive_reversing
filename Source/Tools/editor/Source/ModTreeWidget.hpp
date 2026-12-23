#pragma once

#include <QTreeWidget>
#include <QMap>
#include <QMetaObject>
#include <map>
#include <memory>
#include <set>

class EditorMod;
class EditorMainWindow;
class EditorTab;
class LevelTreeItem;
class PathTreeItem;
class ModTreeItem;
class ModTreeTabObserver;

// Left-docked tree (see EditorMainWindow) showing the currently open mod's levels and paths,
// and (once a path is open) that path's cameras/collision lines/map objects. Right-click to
// create a new level/path, double-click a level to expand it or a path to open it. It observes the
// model of every open path (see NotifyTabOpened): whatever changes it - an edit, an undo, a drag -
// rebuilds that path's subtree, once per pass through the event loop however many changes there
// were. A pure selection change (the common case - clicking around the scene) is only a cheap
// re-highlight (SyncTreeSelectionFromScene) instead of a full rebuild, so the tree doesn't lose its
// expansion state on every click. If a tab's model goes first (the tab was closed, the editor is
// quitting) the tree lets go of it. Selection is synced both ways: the scene's selection drives the tree's own
// (see RefreshPathSubtree/SyncTreeSelectionFromScene), and selecting a camera/map-object/
// collision-line row in the tree selects the matching item(s) in the scene (onItemSelectionChanged).
class ModTreeWidget final : public QTreeWidget
{
    Q_OBJECT
public:
    ModTreeWidget(QWidget* pParent, EditorMainWindow* pMainWindow);
    ~ModTreeWidget() override;

    // Full rebuild from pMod (nullptr clears the tree). Called whenever the open mod changes.
    void SetMod(EditorMod* pMod);

    // Keeps a PathTreeItem's "currently open in this tab" state accurate and wires up live
    // sync for its Cameras/Collisions subtree - called from EditorMainWindow::AddModelTab/
    // onCloseTab for every tab open/close (not just ones that originated from this tree). A
    // no-op if jsonFileName doesn't belong to the currently open mod.
    void NotifyTabOpened(EditorTab* pTab, const QString& jsonFileName);
    void NotifyTabClosed(EditorTab* pTab);

    // A level's own values have (or have not) unsaved changes: the level's node says so
    void SetLevelDirty(const QString& levelDir, bool dirty);
    // The game node's values (game_config.json) have (or have not) unsaved changes
    void SetGameDirty(bool dirty);
    // Whether the game node, or the node of that level, is what the tree has selected (alone)
    bool IsGameSelected() const;
    bool IsLevelSelected(const QString& levelDir) const;
    // Selects the game node (which shows the game config in the Game panel)
    void SelectGame();
    // Selects a level's node (which shows its values in the Level panel)
    void SelectLevel(const QString& levelDir);

private slots:
    void FlushTabUpdates();
    void onItemDoubleClicked(QTreeWidgetItem* pItem, int column);
    void onItemExpanded(QTreeWidgetItem* pItem);
    void onCustomContextMenuRequested(const QPoint& pos);
    void onItemSelectionChanged();

private:
    friend class ModTreeTabObserver;
    // Asks for the subtree of the tab to be rebuilt (or, for a selection change, only
    // re-highlighted) before the event loop next waits.
    void QueueRefresh(EditorTab* pTab);
    void QueueSelectionSync(EditorTab* pTab);
    void ScheduleFlush();
    // The tab's model is going: forget the tab without touching it.
    void TabModelGone(EditorTab* pTab);
    void UnlinkTab(EditorTab* pTab);

    void RefreshPathSubtree(PathTreeItem* pPathItem);
    void SyncTreeSelectionFromScene(PathTreeItem* pPathItem);
    void PromptNewLevel();
    void PromptNewLevelBasedOn();
    void PromptRenameLevel(LevelTreeItem* pLevelItem);
    void PromptDeleteLevel(LevelTreeItem* pLevelItem);
    void PromptNewPath(LevelTreeItem* pLevelItem);
    PathTreeItem* FindPathItem(const QString& jsonFileName) const;
    PathTreeItem* FindPathItemByTab(EditorTab* pTab) const;

    EditorMainWindow* mMainWindow = nullptr;
    EditorMod* mMod = nullptr;
    struct TabLink final
    {
        std::unique_ptr<ModTreeTabObserver> mObserver;
    };
    std::map<EditorTab*, TabLink> mTabLinks;
    std::set<EditorTab*> mPendingRefresh;
    std::set<EditorTab*> mPendingSelectionSync;
    bool mFlushScheduled = false;
};
