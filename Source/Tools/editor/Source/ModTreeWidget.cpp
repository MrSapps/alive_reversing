#include "Dialogs.hpp"
#include "ModTreeWidget.hpp"
#include "GameConfigPanel.hpp"
#include "LevelList.hpp"
#include "EditorMod.hpp"
#include "ModTreeItem.hpp"
#include "EditorMod.hpp"
#include "EditorMainWindow.hpp"
#include "EditorTab.hpp"
#include "Model.hpp"
#include "CameraManager.hpp"
#include "EditorGraphicsScene.hpp"
#include "ResizeableRectItem.hpp"
#include "ResizeableArrowItem.hpp"
#include "SetSelectionCommand.hpp"
#include <QTreeWidgetItemIterator>
#include <QDebug>
#include <QMenu>
#include <QAction>
#include <QInputDialog>
#include <QMessageBox>
#include <QLineEdit>
#include <QSet>
#include <algorithm>

namespace
{
    // Walks up from pItem to its containing PathTreeItem - e.g. a MapObjectTreeItem's parent
    // chain is Path -> "Cameras" group -> Camera -> MapObject - shared by every handler that
    // needs "which open path/tab does this row belong to" (the context menu's "Edit camera", and
    // tree<->scene selection sync below).
    PathTreeItem* FindAncestorPathItem(QTreeWidgetItem* pItem)
    {
        for (QTreeWidgetItem* ancestor = pItem; ancestor; ancestor = ancestor->parent())
        {
            if (auto* pPathItem = dynamic_cast<PathTreeItem*>(ancestor))
            {
                return pPathItem;
            }
        }
        return nullptr;
    }

    // Expands every ancestor of pItem up to (but not including) its PathTreeItem, so a row that
    // just became selected is actually visible rather than sitting collapsed under a "Cameras"/
    // camera/"Collisions" row nobody had a reason to open yet.
    void ExpandAncestors(QTreeWidgetItem* pItem)
    {
        for (QTreeWidgetItem* ancestor = pItem->parent(); ancestor && !dynamic_cast<PathTreeItem*>(ancestor); ancestor = ancestor->parent())
        {
            ancestor->setExpanded(true);
        }
    }
}

ModTreeWidget::ModTreeWidget(QWidget* pParent, EditorMainWindow* pMainWindow)
    : QTreeWidget(pParent), mMainWindow(pMainWindow)
{
    setObjectName("modTreeWidget");
    setHeaderHidden(true);
    setContextMenuPolicy(Qt::CustomContextMenu);
    // QTreeView's own built-in double-click handling (on by default) also toggles expansion,
    // fighting with onItemDoubleClicked's own explicit toggle below - both run off the same
    // event, so a double-click ends up net-toggling twice (i.e. doing nothing) instead of once.
    // This widget owns double-click semantics itself (expand a level, or open a path) instead.
    setExpandsOnDoubleClick(false);
    // A mixed selection (a collision line *and* a map object together) needs multi-select -
    // ctrl/shift-click across rows, same as the scene view already supports via rubber-band drag.
    setSelectionMode(QAbstractItemView::ExtendedSelection);

    connect(this, &QTreeWidget::itemDoubleClicked, this, &ModTreeWidget::onItemDoubleClicked);
    connect(this, &QTreeWidget::itemExpanded, this, &ModTreeWidget::onItemExpanded);
    connect(this, &QTreeWidget::customContextMenuRequested, this, &ModTreeWidget::onCustomContextMenuRequested);
    connect(this, &QTreeWidget::itemSelectionChanged, this, &ModTreeWidget::onItemSelectionChanged);
    // Opening a settings node (Game, a game page, a level) is a double click or Enter (itemActivated); a single click only selects, so no panel comes and goes with the selection
    connect(this, &QTreeWidget::itemActivated, this, &ModTreeWidget::onItemDoubleClicked);
}

void ModTreeWidget::SetMod(EditorMod* pMod)
{
    // Rebuilding destroys every PathTreeItem, including ones tracking a currently-open tab -
    // remember which tabs were tracked so they can be re-linked below (SetMod can be called
    // while paths are still open, e.g. after creating a new level while other paths in this
    // same mod are open in tabs). NotifyTabOpened is a no-op for a tab that doesn't belong to
    // the mod the tree ends up showing (e.g. genuinely switching to a different mod, where every
    // other tab should already have been closed by then anyway), so this is safe either way.
    std::vector<EditorTab*> stillOpenTabs;
    for (const auto& link : mTabLinks)
    {
        stillOpenTabs.push_back(link.first);
    }
    for (EditorTab* pTab : stillOpenTabs)
    {
        UnlinkTab(pTab);
    }

    clear();
    mMod = pMod;

    if (!mMod)
    {
        return;
    }

    auto* pRoot = new GroupTreeItem(ModTreeItem::eType::eModRoot, mMod->mName);
    addTopLevelItem(pRoot);
    // The mod's settings and its levels: the Game node (its pages are its children; a double click opens the Game tab), then a Levels node holding the levels
    auto* pGameItem = new GameTreeItem();
    pRoot->addChild(pGameItem);
    {
        const QStringList pages = GameConfigPanel::PageNames();
        for (int page = 0; page < pages.size(); ++page)
        {
            pGameItem->addChild(new GamePageTreeItem(page, pages[page]));
        }
    }
    auto* pLevelsItem = new GroupTreeItem(ModTreeItem::eType::eLevels, QStringLiteral("Levels"));
    pRoot->addChild(pLevelsItem);
    for (const QString& levelDir : mMod->DiscoverLevels())
    {
        auto* pLevelItem = new LevelTreeItem(levelDir);
        pLevelsItem->addChild(pLevelItem);
        for (int pathId : mMod->DiscoverPathIds(levelDir))
        {
            pLevelItem->addChild(new PathTreeItem(levelDir, pathId));
        }
    }
    pRoot->setExpanded(true);
    pLevelsItem->setExpanded(true);

    for (EditorTab* pTab : stillOpenTabs)
    {
        NotifyTabOpened(pTab, pTab->GetJsonFileName());
    }
}

PathTreeItem* ModTreeWidget::FindPathItem(const QString& jsonFileName) const
{
    if (!mMod)
    {
        return nullptr;
    }
    QTreeWidgetItemIterator it(const_cast<ModTreeWidget*>(this));
    while (*it)
    {
        if (auto* pPathItem = dynamic_cast<PathTreeItem*>(*it))
        {
            if (mMod->PathJsonFile(pPathItem->LevelDir(), pPathItem->PathId()).compare(jsonFileName, Qt::CaseInsensitive) == 0)
            {
                return pPathItem;
            }
        }
        ++it;
    }
    return nullptr;
}

PathTreeItem* ModTreeWidget::FindPathItemByTab(EditorTab* pTab) const
{
    QTreeWidgetItemIterator it(const_cast<ModTreeWidget*>(this));
    while (*it)
    {
        if (auto* pPathItem = dynamic_cast<PathTreeItem*>(*it))
        {
            if (pPathItem->Tab() == pTab)
            {
                return pPathItem;
            }
        }
        ++it;
    }
    return nullptr;
}

// Tells the tree when the model of one tab changes.
class ModTreeTabObserver final : public IModelObserver, public ISelectionObserver
{
public:
    ModTreeTabObserver(ModTreeWidget& tree, EditorTab& tab)
        : mTree(tree), mTab(tab), mModel(&tab.GetModel()), mSelection(&tab.GetSelection())
    {
        mModel->AddObserver(this);
        mSelection->AddObserver(this);
    }

    ~ModTreeTabObserver()
    {
        Detach();
    }

    void Detach()
    {
        if (mModel)
        {
            mModel->RemoveObserver(this);
            mModel = nullptr;
        }
        if (mSelection)
        {
            mSelection->RemoveObserver(this);
            mSelection = nullptr;
        }
    }

    void OnSelectionChanged() override { mTree.QueueSelectionSync(&mTab); }
    void OnSelectionDestroyed() override { mSelection = nullptr; }

    void OnObjectAdded(MapObjectBase*) override { mTree.QueueRefresh(&mTab); }
    void OnObjectRemoved(MapObjectBase*) override { mTree.QueueRefresh(&mTab); }
    void OnObjectChanged(MapObjectBase*) override { mTree.QueueRefresh(&mTab); }
    void OnCollisionAdded(CollisionObject*) override { mTree.QueueRefresh(&mTab); }
    void OnCollisionRemoved(CollisionObject*) override { mTree.QueueRefresh(&mTab); }
    void OnCollisionChanged(CollisionObject*) override { mTree.QueueRefresh(&mTab); }
    void OnCameraChanged(int, int) override { mTree.QueueRefresh(&mTab); }
    void OnMapSizeChanged() override { mTree.QueueRefresh(&mTab); }
    void OnModelDestroyed() override
    {
        mModel = nullptr;
        mTree.TabModelGone(&mTab);
    }

private:
    ModTreeWidget& mTree;
    EditorTab& mTab;
    Model* mModel = nullptr;
    Selection* mSelection = nullptr;
};

void ModTreeWidget::NotifyTabOpened(EditorTab* pTab, const QString& jsonFileName)
{
    PathTreeItem* pPathItem = FindPathItem(jsonFileName);
    if (!pPathItem)
    {
        // Opened outside the current mod (classic File > Open Path, or no mod open at all) -
        // nothing in the tree to sync.
        return;
    }

    pPathItem->SetTab(pTab);
    RefreshPathSubtree(pPathItem);
    pPathItem->setExpanded(true);

    // Follow the model (any change to it rebuilds the subtree) and the scene's selection (which
    // only re-highlights).
    TabLink& link = mTabLinks[pTab];
    link.mObserver = std::make_unique<ModTreeTabObserver>(*this, *pTab);
}

ModTreeWidget::~ModTreeWidget() = default;

void ModTreeWidget::QueueRefresh(EditorTab* pTab)
{
    mPendingRefresh.insert(pTab);
    ScheduleFlush();
}

void ModTreeWidget::QueueSelectionSync(EditorTab* pTab)
{
    mPendingSelectionSync.insert(pTab);
    ScheduleFlush();
}

void ModTreeWidget::ScheduleFlush()
{
    if (!mFlushScheduled)
    {
        mFlushScheduled = true;
        QMetaObject::invokeMethod(this, "FlushTabUpdates", Qt::QueuedConnection);
    }
}

void ModTreeWidget::FlushTabUpdates()
{
    mFlushScheduled = false;
    const std::set<EditorTab*> refresh = std::move(mPendingRefresh);
    const std::set<EditorTab*> select = std::move(mPendingSelectionSync);
    mPendingRefresh.clear();
    mPendingSelectionSync.clear();

    std::set<EditorTab*> tabs = refresh;
    tabs.insert(select.begin(), select.end());
    for (EditorTab* pTab : tabs)
    {
        PathTreeItem* pStillOpen = FindPathItemByTab(pTab);
        if (!pStillOpen || mTabLinks.find(pTab) == mTabLinks.end())
        {
            continue;
        }

        if (refresh.count(pTab) || !pStillOpen->SubtreePopulated())
        {
            RefreshPathSubtree(pStillOpen);
        }
        else
        {
            SyncTreeSelectionFromScene(pStillOpen);
        }
    }
}

void ModTreeWidget::UnlinkTab(EditorTab* pTab)
{
    auto it = mTabLinks.find(pTab);
    if (it != mTabLinks.end())
    {
        it->second.mObserver->Detach();
        mTabLinks.erase(it);
    }
    mPendingRefresh.erase(pTab);
    mPendingSelectionSync.erase(pTab);
}

void ModTreeWidget::TabModelGone(EditorTab* pTab)
{
    // The tab is being destroyed: its model and scene are not there to look at any more.
    auto it = mTabLinks.find(pTab);
    if (it != mTabLinks.end())
    {
        mTabLinks.erase(it);
    }
    mPendingRefresh.erase(pTab);
    mPendingSelectionSync.erase(pTab);

    if (PathTreeItem* pPathItem = FindPathItemByTab(pTab))
    {
        pPathItem->SetTab(nullptr);
        while (pPathItem->childCount() > 0)
        {
            delete pPathItem->takeChild(0);
        }
        pPathItem->SetSubtreePopulated(false);
    }
}

void ModTreeWidget::NotifyTabClosed(EditorTab* pTab)
{
    UnlinkTab(pTab);

    if (PathTreeItem* pPathItem = FindPathItemByTab(pTab))
    {
        pPathItem->SetTab(nullptr);
        while (pPathItem->childCount() > 0)
        {
            delete pPathItem->takeChild(0);
        }
        pPathItem->SetSubtreePopulated(false);
    }
}

void ModTreeWidget::RefreshPathSubtree(PathTreeItem* pPathItem)
{
    EditorTab* pTab = pPathItem->Tab();
    if (!pTab)
    {
        return;
    }

    // Every row is about to be torn down and recreated from scratch (a brand new QTreeWidgetItem
    // always starts collapsed) - remember which ones the user had actually opened so they can be
    // put back, or something as unremarkable as adding one map object collapses the whole tree
    // shut around whatever the user was just looking at. Keyed by the underlying model pointer
    // (stable across this rebuild - only the QTreeWidgetItems representing it are being replaced)
    // rather than position, so this still lines up correctly even if cameras/objects were
    // reordered by whatever change triggered this refresh.
    bool wasCamerasExpanded = false;
    bool wasCollisionsExpanded = false;
    QSet<EditorCamera*> expandedCameras;
    for (int i = 0; i < pPathItem->childCount(); ++i)
    {
        auto* pGroupItem = dynamic_cast<GroupTreeItem*>(pPathItem->child(i));
        if (!pGroupItem)
        {
            continue;
        }
        if (pGroupItem->Type() == ModTreeItem::eType::eCamerasGroup)
        {
            wasCamerasExpanded = pGroupItem->isExpanded();
            for (int j = 0; j < pGroupItem->childCount(); ++j)
            {
                if (auto* pCameraItem = dynamic_cast<CameraTreeItem*>(pGroupItem->child(j)))
                {
                    if (pCameraItem->isExpanded())
                    {
                        expandedCameras.insert(pCameraItem->Camera());
                    }
                }
            }
        }
        else if (pGroupItem->Type() == ModTreeItem::eType::eCollisionsGroup)
        {
            wasCollisionsExpanded = pGroupItem->isExpanded();
        }
    }

    while (pPathItem->childCount() > 0)
    {
        delete pPathItem->takeChild(0);
    }

    auto* pCamerasGroup = new GroupTreeItem(ModTreeItem::eType::eCamerasGroup, tr("Cameras"));
    pPathItem->addChild(pCamerasGroup);
    pCamerasGroup->setExpanded(wasCamerasExpanded);
    for (auto& pCamera : pTab->GetModel().GetCameras())
    {
        // Model::CreateEmptyCameras fills every cell in the grid whether or not it's ever been
        // assigned an image/name yet - list every one of them here too (labelling an unnamed one
        // "x,y @ empty", same as CameraManager's own list - see CameraTreeItem/CameraLabel), so
        // an as-yet-imageless camera can still be found and right-clicked to open CameraManager
        // and give it one, the same way a real camera in the scene view can.
        auto* pCameraItem = new CameraTreeItem(pCamera.get());
        pCamerasGroup->addChild(pCameraItem);
        pCameraItem->setExpanded(expandedCameras.contains(pCamera.get()));
        for (auto& pMapObject : pCamera->mMapObjects)
        {
            pCameraItem->addChild(new MapObjectTreeItem(pMapObject.get()));
        }
    }

    auto* pCollisionsGroup = new GroupTreeItem(ModTreeItem::eType::eCollisionsGroup, tr("Collisions"));
    pPathItem->addChild(pCollisionsGroup);
    pCollisionsGroup->setExpanded(wasCollisionsExpanded);
    for (auto& pLine : pTab->GetModel().CollisionItems())
    {
        pCollisionsGroup->addChild(new CollisionLineTreeItem(pLine.get()));
    }

    pPathItem->SetSubtreePopulated(true);

    // Every row just got torn down and recreated from scratch, so any selection highlighting the
    // tree had is gone - restore it from the scene's own (still-intact) selection rather than
    // leaving the tree looking like nothing is selected.
    SyncTreeSelectionFromScene(pPathItem);
}

void ModTreeWidget::SyncTreeSelectionFromScene(PathTreeItem* pPathItem)
{
    EditorTab* pTab = pPathItem->Tab();
    if (!pTab)
    {
        return;
    }

    QSet<MapObjectBase*> selectedMapObjects;
    QSet<CollisionObject*> selectedLines;
    for (QGraphicsItem* pItem : pTab->GetScene().selectedItems())
    {
        if (auto* pRect = qgraphicsitem_cast<ResizeableRectItem*>(pItem))
        {
            selectedMapObjects.insert(pRect->GetMapObject());
        }
        else if (auto* pArrow = qgraphicsitem_cast<ResizeableArrowItem*>(pItem))
        {
            selectedLines.insert(pArrow->GetCollisionItem());
        }
    }

    // blockSignals rather than a reentrancy flag: setSelected() below would otherwise fire
    // itemSelectionChanged for every row touched, re-entering onItemSelectionChanged and pushing
    // the (already up to date) selection right back onto the scene for no reason.
    const bool wasBlocked = blockSignals(true);
    for (QTreeWidgetItemIterator it(pPathItem); *it; ++it)
    {
        // QTreeWidgetItemIterator walks the whole tree from pPathItem onward, including
        // everything after this path's own subtree - stop once we leave it.
        if (*it != pPathItem && FindAncestorPathItem(*it) != pPathItem)
        {
            break;
        }
        if (auto* pMapObjectItem = dynamic_cast<MapObjectTreeItem*>(*it))
        {
            const bool isSelected = selectedMapObjects.contains(pMapObjectItem->MapObject());
            pMapObjectItem->setSelected(isSelected);
            if (isSelected)
            {
                // A row being selected is exactly the case worth surfacing - e.g. the object
                // the add object edit just created and selected inside a camera that had nothing
                // in it before, which otherwise stayed collapsed (a still-empty camera/group row
                // has no reason to auto-expand on its own - RefreshPathSubtree only preserves
                // expansion that was already there, see its own comment - so a brand new object's
                // very first appearance needs this extra push or there'd be nothing to preserve).
                ExpandAncestors(pMapObjectItem);
            }
        }
        else if (auto* pLineItem = dynamic_cast<CollisionLineTreeItem*>(*it))
        {
            const bool isSelected = selectedLines.contains(pLineItem->Line());
            pLineItem->setSelected(isSelected);
            if (isSelected)
            {
                ExpandAncestors(pLineItem);
            }
        }
    }
    blockSignals(wasBlocked);
}

void ModTreeWidget::SetLevelDirty(const QString& levelDir, bool dirty)
{
    for (QTreeWidgetItemIterator it(this); *it; ++it)
    {
        if (auto* pLevelItem = dynamic_cast<LevelTreeItem*>(*it))
        {
            if (pLevelItem->LevelDir() == levelDir)
            {
                pLevelItem->setText(0, dirty ? levelDir + QStringLiteral(" *") : levelDir);
                pLevelItem->setToolTip(0, dirty ? tr("The level's values (level_info.json) have unsaved changes") : QString());
            }
        }
    }
}

void ModTreeWidget::SetGameDirty(bool dirty)
{
    for (QTreeWidgetItemIterator it(this); *it; ++it)
    {
        if (dynamic_cast<GameTreeItem*>(*it))
        {
            (*it)->setText(0, dirty ? QStringLiteral("Game *") : QStringLiteral("Game"));
            (*it)->setToolTip(0, dirty ? tr("The game config (game_config.json) has unsaved changes") : tr("The game config: global switches, story rules, start, menus (game_config.json)"));
        }
    }
}

bool ModTreeWidget::IsGameSelected() const
{
    const QList<QTreeWidgetItem*> selected = selectedItems();
    return selected.size() == 1 && dynamic_cast<GameTreeItem*>(selected.first());
}

bool ModTreeWidget::IsLevelSelected(const QString& levelDir) const
{
    const QList<QTreeWidgetItem*> selected = selectedItems();
    if (selected.size() != 1)
    {
        return false;
    }
    const auto* pLevel = dynamic_cast<LevelTreeItem*>(selected.first());
    return pLevel && pLevel->LevelDir() == levelDir;
}

void ModTreeWidget::SelectGame()
{
    for (QTreeWidgetItemIterator it(this); *it; ++it)
    {
        if (dynamic_cast<GameTreeItem*>(*it))
        {
            setCurrentItem(*it);
        }
    }
}

void ModTreeWidget::SelectLevel(const QString& levelDir)
{
    for (QTreeWidgetItemIterator it(this); *it; ++it)
    {
        if (auto* pLevelItem = dynamic_cast<LevelTreeItem*>(*it))
        {
            if (pLevelItem->LevelDir() == levelDir)
            {
                setCurrentItem(pLevelItem);
            }
        }
    }
}

void ModTreeWidget::onItemSelectionChanged()
{
    const QList<QTreeWidgetItem*> selected = selectedItems();
    if (selected.isEmpty())
    {
        return;
    }

    // (a Game or level node only selects: its settings open in a tab with a double click or Enter)
    if (selected.size() == 1 && (dynamic_cast<GameTreeItem*>(selected.first()) || dynamic_cast<GamePageTreeItem*>(selected.first()) || dynamic_cast<LevelTreeItem*>(selected.first())))
    {
        return;
    }

    // A selection only ever makes sense within one open path at a time - use whichever path the
    // first selected row belongs to (there's only ever one scene to activate/update). Selecting
    // any row under a path (a camera, a group header, the path row itself, ...) is reason enough
    // to bring that path's tab to the front, not just the map-object/collision-line rows that go
    // on to drive the scene's own selection below.
    PathTreeItem* pPathItem = FindAncestorPathItem(selected.first());
    EditorTab* pTab = pPathItem ? pPathItem->Tab() : nullptr;
    if (!pTab)
    {
        return;
    }
    mMainWindow->MakeTabCurrent(pTab);

    // A selection made up entirely of camera rows - CameraGraphicsItem isn't a selectable scene
    // item at all, so there's no scene selection to drive here, just center the view on whichever
    // camera(s) got selected (a mix of this and map-object/collision-line rows isn't handled -
    // falls through to the loop below, which will bail out on the camera rows it doesn't
    // recognise, same as any other genuinely unsupported mixed selection).
    if (std::all_of(selected.begin(), selected.end(), [](QTreeWidgetItem* pItem) { return dynamic_cast<CameraTreeItem*>(pItem) != nullptr; }))
    {
        const Model& model = pTab->GetModel();
        QRectF bounds;
        for (QTreeWidgetItem* pItem : selected)
        {
            const EditorCamera* pCamera = static_cast<CameraTreeItem*>(pItem)->Camera();
            const QRectF camRect(pCamera->mX * model.CameraGridWidth(), pCamera->mY * model.CameraGridHeight(), model.CameraGridWidth(), model.CameraGridHeight());
            bounds = bounds.isNull() ? camRect : bounds.united(camRect);
        }
        pTab->CenterViewOn(bounds.center());
        return;
    }

    // Only ever drive the scene from a selection made up entirely of map-object/collision-line
    // rows (a "mixed" selection of the two is fine - that's exactly the case a rubber-band drag
    // in the scene already produces). Selecting a camera/group/path/level row alongside or
    // instead doesn't correspond to anything selectable in the scene (CameraGraphicsItem isn't
    // selectable at all) - leave the scene's current selection alone rather than silently
    // clearing it just because the user clicked some unrelated row.
    QSet<MapObjectBase*> wantedMapObjects;
    QSet<CollisionObject*> wantedLines;
    for (QTreeWidgetItem* pItem : selected)
    {
        if (auto* pMapObjectItem = dynamic_cast<MapObjectTreeItem*>(pItem))
        {
            wantedMapObjects.insert(pMapObjectItem->MapObject());
        }
        else if (auto* pLineItem = dynamic_cast<CollisionLineTreeItem*>(pItem))
        {
            wantedLines.insert(pLineItem->Line());
        }
        else
        {
            return;
        }
    }

    // Apply the new selection directly first, then record it on the undo stack exactly the way
    // EditorGraphicsScene's own mouse handlers do (see EditorTab's SelectionChanged connection -
    // that's also a "mutate first, push the command after" flow, not push-then-apply -
    // SetSelectionCommand's own first redo() changes nothing by design, as the caller already
    // applied it). Earlier this bypassed the undo stack entirely, which "worked" for the tree's
    // own display but left the undo stack's idea of the current selection stale - undoing some
    // unrelated later command could then restore a selection from *before* a tree click that, as
    // far as the undo stack was concerned, never happened. Going through SetSelectionCommand like
    // every other selection change keeps that one source of truth. It also does not reintroduce a
    // full tree rebuild: a selection change only re-highlights (see ModTreeTabObserver).
    EditorGraphicsScene& scene = pTab->GetScene();
    QList<QGraphicsItem*> oldSelection = scene.selectedItems();

    scene.clearSelection();
    QRectF bounds;
    for (QGraphicsItem* pItem : scene.items())
    {
        if (auto* pRect = qgraphicsitem_cast<ResizeableRectItem*>(pItem))
        {
            if (wantedMapObjects.contains(pRect->GetMapObject()))
            {
                pRect->setSelected(true);
                bounds = bounds.isNull() ? pRect->sceneBoundingRect() : bounds.united(pRect->sceneBoundingRect());
            }
        }
        else if (auto* pArrow = qgraphicsitem_cast<ResizeableArrowItem*>(pItem))
        {
            if (wantedLines.contains(pArrow->GetCollisionItem()))
            {
                pArrow->setSelected(true);
                bounds = bounds.isNull() ? pArrow->sceneBoundingRect() : bounds.united(pArrow->sceneBoundingRect());
            }
        }
    }

    QList<QGraphicsItem*> newSelection = scene.selectedItems();
    if (newSelection != oldSelection)
    {
        pTab->AddCommand(new SetSelectionCommand(pTab->GetSelection(), scene.HandlesOf(oldSelection), scene.HandlesOf(newSelection)));
    }

    // Selecting via the tree might have picked something that's currently scrolled off screen -
    // e.g. the object was there all along, just never brought into view (unlike a click in the
    // scene, which can only ever select something already visible).
    if (!bounds.isNull())
    {
        pTab->CenterViewOn(bounds.center());
    }
}

void ModTreeWidget::onItemDoubleClicked(QTreeWidgetItem* pItem, int /*column*/)
{
    if (auto* pLevelItem = dynamic_cast<LevelTreeItem*>(pItem))
    {
        // The level's own settings (tints, music, ...) open in a tab; the arrow expands the level to its paths
        mMainWindow->ShowLevel(pLevelItem->LevelDir());
        return;
    }
    if (dynamic_cast<GameTreeItem*>(pItem))
    {
        mMainWindow->ShowGame();
        return;
    }
    if (auto* pPage = dynamic_cast<GamePageTreeItem*>(pItem))
    {
        mMainWindow->ShowGame();
        mMainWindow->ShowGamePage(pPage->Page());
        return;
    }

    if (auto* pPathItem = dynamic_cast<PathTreeItem*>(pItem))
    {
        if (mMod)
        {
            // OpenPath (EditorMainWindow::onOpenPath) already dedups against already-open tabs
            // by filename, so this is safe to call unconditionally whether or not the path is
            // already open.
            mMainWindow->OpenPath(mMod->PathJsonFile(pPathItem->LevelDir(), pPathItem->PathId()));
        }
        return;
    }

    if (auto* pCameraItem = dynamic_cast<CameraTreeItem*>(pItem))
    {
        if (PathTreeItem* pPathItem = FindAncestorPathItem(pCameraItem))
        {
            if (EditorTab* pTab = pPathItem->Tab())
            {
                // The camera might belong to a path open in a background tab - bring it to the
                // front so the centering below is actually visible, same as double-clicking the
                // path row itself already does via OpenPath's dedup-by-filename.
                mMainWindow->MakeTabCurrent(pTab);

                const Model& model = pTab->GetModel();
                const EditorCamera* pCamera = pCameraItem->Camera();
                const QPointF center(
                    pCamera->mX * model.CameraGridWidth() + model.CameraGridWidth() / 2.0,
                    pCamera->mY * model.CameraGridHeight() + model.CameraGridHeight() / 2.0);
                pTab->CenterViewOn(center);
            }
        }
    }
}

void ModTreeWidget::onItemExpanded(QTreeWidgetItem* pItem)
{
    if (auto* pPathItem = dynamic_cast<PathTreeItem*>(pItem))
    {
        if (!pPathItem->SubtreePopulated() && pPathItem->Tab())
        {
            RefreshPathSubtree(pPathItem);
        }
    }
}

void ModTreeWidget::onCustomContextMenuRequested(const QPoint& pos)
{
    if (!mMod)
    {
        return;
    }

    QTreeWidgetItem* pItem = itemAt(pos);

    // Named so AutomationServer/tests can drive it the same way EditorGraphicsView's own
    // context menu already is (see its "graphicsViewContextMenu" object name).
    QMenu menu(this);
    menu.setObjectName("modTreeContextMenu");

    const auto* pModRoot = dynamic_cast<ModTreeItem*>(pItem);
    const bool isModRoot = pModRoot && (pModRoot->Type() == ModTreeItem::eType::eModRoot || pModRoot->Type() == ModTreeItem::eType::eLevels);

    if (!pItem || isModRoot)
    {
        auto* pNewLevelAction = new QAction(tr("New Level..."), &menu);
        pNewLevelAction->setObjectName("actionNewLevel");
        connect(pNewLevelAction, &QAction::triggered, this, &ModTreeWidget::PromptNewLevel);
        menu.addAction(pNewLevelAction);
        auto* pNewBasedAction = new QAction(tr("New Level Based On..."), &menu);
        pNewBasedAction->setObjectName("actionNewLevelBasedOn");
        connect(pNewBasedAction, &QAction::triggered, this, &ModTreeWidget::PromptNewLevelBasedOn);
        menu.addAction(pNewBasedAction);
    }
    else if (auto* pLevelItem = dynamic_cast<LevelTreeItem*>(pItem))
    {
        auto* pNewPathAction = new QAction(tr("New Path..."), &menu);
        pNewPathAction->setObjectName("actionNewPath");
        connect(pNewPathAction, &QAction::triggered, this, [this, pLevelItem]() { PromptNewPath(pLevelItem); });
        menu.addAction(pNewPathAction);
        auto* pRenameAction = new QAction(tr("Rename Level..."), &menu);
        pRenameAction->setObjectName("actionRenameLevel");
        connect(pRenameAction, &QAction::triggered, this, [this, pLevelItem]() { PromptRenameLevel(pLevelItem); });
        menu.addAction(pRenameAction);
        auto* pDeleteAction = new QAction(tr("Delete Level..."), &menu);
        pDeleteAction->setObjectName("actionDeleteLevel");
        connect(pDeleteAction, &QAction::triggered, this, [this, pLevelItem]() { PromptDeleteLevel(pLevelItem); });
        menu.addAction(pDeleteAction);
    }
    else if (auto* pCameraItem = dynamic_cast<CameraTreeItem*>(pItem))
    {
        // A CameraTreeItem only ever exists under an already-populated (so already-open) path's
        // subtree - see RefreshPathSubtree - so its containing PathTreeItem is guaranteed to have
        // a live Tab().
        if (PathTreeItem* pPathItem = FindAncestorPathItem(pCameraItem))
        {
            if (EditorTab* pTab = pPathItem->Tab())
            {
                // Same action (name included) as EditorGraphicsView::contextMenuEvent's own
                // "Edit camera" - right-clicking a camera here should behave identically to
                // right-clicking it in the scene view, including for a camera that has no image
                // yet (now listed in the tree too, see RefreshPathSubtree above).
                EditorCamera* pCamera = pCameraItem->Camera();
                auto* pEditCameraAction = new QAction(tr("Edit camera"), &menu);
                pEditCameraAction->setObjectName("actionEditCamera");
                connect(pEditCameraAction, &QAction::triggered, this, [this, pTab, pCamera]()
                {
                    const QPoint scenePos(pCamera->mX * pTab->GetModel().CameraGridWidth(), pCamera->mY * pTab->GetModel().CameraGridHeight());
                    CameraManager cameraManager(this, pTab, &scenePos);
                    Dialogs::Exec(cameraManager);
                });
                menu.addAction(pEditCameraAction);
            }
        }
    }

    if (menu.actions().count() > 0)
    {
        Dialogs::ExecMenu(menu, viewport()->mapToGlobal(pos));
    }
}

void ModTreeWidget::PromptNewLevel()
{
    bool ok = false;
    const QString levelDir = Dialogs::GetText(this, tr("New Level"), tr("Level folder name (e.g. a 2-letter abbreviation)"), QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok || levelDir.isEmpty())
    {
        return;
    }
    if (mMod->DiscoverLevels().contains(levelDir))
    {
        Dialogs::Warning(this, tr("New Level"), tr("That level already exists."));
        return;
    }

    // A folder with a level_info.json of the defaults, made all at once (a failure leaves nothing)
    QString error;
    if (!mMainWindow->AddModLevel(levelDir, QString(), &error))
    {
        Dialogs::Warning(this, tr("New Level"), error);
    }
}

void ModTreeWidget::PromptNewLevelBasedOn()
{
    bool ok = false;
    const QString name = Dialogs::GetText(this, tr("New Level Based On..."), tr("Name of the new level"), QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok || name.isEmpty())
    {
        return;
    }
    QStringList choices = mMainWindow->Levels(mMod->mTargetGame).Names();
    const QString from = Dialogs::GetItem(this, tr("New Level Based On..."), tr("Copy the values (level_info.json) of"), choices, 0, false, &ok);
    if (!ok)
    {
        return;
    }
    QString error;
    if (!mMainWindow->AddModLevel(name, from, &error))
    {
        Dialogs::Warning(this, tr("New Level"), error);
    }
}

void ModTreeWidget::PromptRenameLevel(LevelTreeItem* pLevelItem)
{
    bool ok = false;
    const QString to = Dialogs::GetText(this, tr("Rename Level"), tr("New name (the doors, wells and portals that name it and the game config follow)"), QLineEdit::Normal, pLevelItem->LevelDir(), &ok).trimmed();
    if (!ok || to.isEmpty() || to == pLevelItem->LevelDir())
    {
        return;
    }
    QString error;
    if (!mMainWindow->RenameModLevel(pLevelItem->LevelDir(), to, &error))
    {
        Dialogs::Warning(this, tr("Rename Level"), error);
    }
}

void ModTreeWidget::PromptDeleteLevel(LevelTreeItem* pLevelItem)
{
    const QString name = pLevelItem->LevelDir();
    const QStringList uses = mMainWindow->ModLevelUsages(name);
    if (!uses.isEmpty())
    {
        Dialogs::Warning(this, tr("Delete Level"), tr("The level is named by:\n%1\n\nRemove those first.").arg(uses.join("\n")));
        return;
    }
    if (Dialogs::Question(this, tr("Delete Level"), tr("Take level %1 out of the mod? Its folder goes to deleted_levels/ in the mod: nothing is deleted.").arg(name)) != QMessageBox::Yes)
    {
        return;
    }
    QString error;
    if (!mMainWindow->DeleteModLevel(name, &error))
    {
        Dialogs::Warning(this, tr("Delete Level"), error);
    }
}

void ModTreeWidget::PromptNewPath(LevelTreeItem* pLevelItem)
{
    const QVector<int> existingIds = mMod->DiscoverPathIds(pLevelItem->LevelDir());
    int suggestedId = 1;
    while (existingIds.contains(suggestedId))
    {
        suggestedId++;
    }

    bool ok = false;
    const int pathId = Dialogs::GetInt(this, tr("New Path"), tr("Path Id"), suggestedId, 1, 99, 1, &ok);
    if (!ok)
    {
        return;
    }
    if (!Model::IsValidPathId(pathId))
    {
        Dialogs::Warning(this, tr("New Path"), tr("A path id is from 1 to 99."));
        return;
    }
    if (existingIds.contains(pathId))
    {
        Dialogs::Warning(this, tr("New Path"), tr("That path id already exists in this level."));
        return;
    }

    // Add the tree node *before* creating/opening the path, so AddModelTab's NotifyTabOpened
    // (called internally by CreateAndOpenNewPath) can find and wire it up as soon as the tab
    // exists, rather than the tab existing with no matching tree node to link to yet.
    auto* pPathItem = new PathTreeItem(pLevelItem->LevelDir(), pathId);
    pLevelItem->addChild(pPathItem);
    // Reveal the newly created path right away rather than leaving it hidden under a still-
    // collapsed level.
    pLevelItem->setExpanded(true);

    const QString jsonFileName = mMod->PathJsonFile(pLevelItem->LevelDir(), pathId);
    if (!mMainWindow->CreateAndOpenNewPath(jsonFileName, pathId, mMod->mTargetGame))
    {
        delete pLevelItem->takeChild(pLevelItem->indexOfChild(pPathItem));
        Dialogs::Warning(this, tr("New Path"), tr("Failed to create the new path."));
        return;
    }

    mMod->RecordPathId(pLevelItem->LevelDir(), pathId, mMainWindow->GameLevelInfoFile(pLevelItem->LevelDir()));
}
