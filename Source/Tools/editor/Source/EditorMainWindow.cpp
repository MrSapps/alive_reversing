#include "Dialogs.hpp"
#include "EditorMainWindow.hpp"
#include "SpriteLoader.hpp"
#include "../../relive_lib/data_conversion/file_system.hpp"
#include <QMessageBox>
#include <QPixmapCache>
#include "EditorTab.hpp"
#include "ui_EditorMainWindow.h"
#include "AboutDialog.hpp"
#include <QTabBar>
#include <QFileDialog>
#include <QInputDialog>
#include "Model.hpp"
#include "../../relive_lib/data_conversion/PathJsonVersion.hpp"
#include "../../relive_lib/FatalError.hpp"
#include "EditorGraphicsScene.hpp"
#include "qstylefactory.h"
#include "qdebug.h"
#include "qactiongroup.h"
#include "AutomationServer.hpp"
#include "AutomationSceneCommands.hpp"
#include "EditorMod.hpp"
#include "ModTreeWidget.hpp"
#include "NewModDialog.hpp"
#include "ProgressDialog.hpp"
#include "RecoveryDialogs.hpp"
#include "PlayFromHere.hpp"
#include "LevelDocument.hpp"
#include "GameConfigDocument.hpp"
#include "GameConfigPanel.hpp"
#include "ColoursEditor.hpp"
#include "LevelList.hpp"
#include "ModLevels.hpp"
#include "SwitchRef.hpp"
#include "RecoveryStore.hpp"
#include "PendingEdit.hpp"
#include "EditorGraphicsScene.hpp"
#include <QFile>
#include <QSet>
#include "LinkOverlay.hpp"
#include "SwitchesPanel.hpp"
#include "LinkTargets.hpp"
#include "LeadsHere.hpp"
#include "ReflectedFields.hpp"
#include "PropertyTreeWidget.hpp"
#include <QDockWidget>
#include <QUndoView>
#include <QListWidget>
#include <QMenu>
#include <QLabel>
#include <QVBoxLayout>
#include <QApplication>
#include <QDialog>
#include <QFileDialog>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QPushButton>
#include <QProcess>
#include <QTimer>
#include <cmath>
#include <QDateTime>
#include <QCoreApplication>
#include <QGraphicsView>
#include <QDir>
#include <cstdarg>
#include <cstdio>

// The editor's own ALIVE_FATAL for the relive_lib code it compiles in - the engine's version
// in relive_lib/FatalError.cpp pulls in its windowing code.
[[noreturn]] void ALIVE_FATAL(const char_type* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    const QString msg = QString::vasprintf(fmt, args);
    va_end(args);

    Dialogs::Critical(nullptr, QMessageBox::tr("Unrecoverable error"), msg);
    exit(EXIT_FAILURE);
}

// How much memory images that only the undo histories hold may use, in all tabs together, before
// the least recently used are written to disk (see ImageStore).
static constexpr qint64 kImageHistoryBudgetBytes = 32 * 1024 * 1024;

static EditorTab* getActiveTab(QTabWidget* pTabWidget);

EditorMainWindow::EditorMainWindow(QWidget* aParent)
    : QMainWindow(aParent),
    m_ui(new Ui::EditorMainWindow),
    m_Settings("relive-editor.ini", QSettings::IniFormat),
    mImageStore(std::make_shared<ImageStore>(mImageTempDir.path(), kImageHistoryBudgetBytes, m_Settings.value("memory/picture_budget_mb", 256).toLongLong() * 1024 * 1024)),
    mFileSystem(std::make_shared<FileSystem>()),
    mSprites(std::make_shared<SpriteContext>(mFileSystem)),
    mUnthemedStyle(QApplication::style()->objectName())
{
    //auto p = new AudioOutputPrimer();
    //p->start();

    // Construct the UI from the XML
    m_ui->setupUi(this);

    // TODO: Set as a promoted type
    delete m_ui->modTreeWidget;
    mModTree = new ModTreeWidget(m_ui->modTreeDockWidgetContents, this);
    mModTree->setObjectName(QStringLiteral("modTreeWidget"));
    m_ui->modTreeWidget = mModTree;
    m_ui->modTreeDockWidgetContents->layout()->addWidget(mModTree);
    addDockWidget(Qt::LeftDockWidgetArea, m_ui->modTreeDockWidget);
    // The docks at the right ask for room too: the mod tree must keep enough to read and click
    m_ui->modTreeDockWidget->setMinimumWidth(200);

    // The Level panel: the values of the level selected in the mod tree (see LevelDocument), shown by the same property rows as a path's
    {
        auto* contents = new QWidget(this);
        contents->setObjectName(QStringLiteral("levelDockWidget"));
        mLevelDock = contents;
        contents->hide();
        auto* layout = new QVBoxLayout(contents);
        layout->setContentsMargins(0, 0, 0, 0);
        mLevelNote = new QLabel(contents);
        mLevelNote->setObjectName(QStringLiteral("levelNote"));
        mLevelNote->setWordWrap(true);
        layout->addWidget(mLevelNote);
        mLevelRemoveOverride = new QPushButton(tr("Remove override (use the game's file)"), contents);
        mLevelRemoveOverride->setObjectName(QStringLiteral("levelRemoveOverride"));
        layout->addWidget(mLevelRemoveOverride);
        connect(mLevelRemoveOverride, &QPushButton::clicked, this, [this]()
            {
                if (mLevelShown && mLevelShown->RemoveOverride())
                {
                    LevelDocumentChanged(mLevelShown);
                    ShowLevelDocument(mLevelShown);
                }
                else
                {
                    statusBar()->showMessage(tr("Save the level's changes first: the file is only removed when nothing is unsaved"), 6000);
                }
            });
        mLevelProperties = new PropertyTreeWidget(contents);
        mLevelProperties->setObjectName(QStringLiteral("levelPropertyEditor"));
        mLevelProperties->InitForLevel();
        layout->addWidget(mLevelProperties, 3);
        mLevelColours = new ColoursEditor(contents);
        mLevelColours->SetPaletteChoices([this]()
            {
                return mSprites && mCurrentMod ? mSprites->LoaderFor(mCurrentMod->mTargetGame).ColourEffectFiles() : QStringList();
            });
        mLevelColours->SetEffectMatrix([this](const QString& file, float (&matrix)[3][4])
            {
                return mSprites && mCurrentMod && mSprites->LoaderFor(mCurrentMod->mTargetGame).ColourEffect(file, matrix);
            });
        layout->addWidget(mLevelColours, 3);
        auto* historyLabel = new QLabel(tr("Level undo history"), contents);
        layout->addWidget(historyLabel);
        mLevelHistory = new QUndoView(contents);
        mLevelHistory->setObjectName(QStringLiteral("levelUndoHistory"));
        layout->addWidget(mLevelHistory, 1);
        connect(qApp, &QApplication::focusChanged, this, [this](QWidget*, QWidget* now)
            {
                // Undo, Redo and Save act on what has the focus: the Level panel, the Game panel, or a path's tab
                if (now && mLevelDock && mLevelDock->isAncestorOf(now))
                {
                    SetLevelIsCurrent(true);
                }
                else if (now && mGameDock && mGameDock->isAncestorOf(now))
                {
                    SetGameIsCurrent(true);
                }
                else if (now && m_ui->tabWidget->isAncestorOf(now))
                {
                    SetLevelIsCurrent(false);
                    SetGameIsCurrent(false);
                }
            });
    }

    // The Game panel: the open mod's game_config.json (see GameConfigDocument), shown when the game node of the mod tree is selected
    {
        auto* contents = new QWidget(this);
        contents->setObjectName(QStringLiteral("gameDockWidget"));
        mGameDock = contents;
        contents->hide();
        auto* layout = new QVBoxLayout(contents);
        layout->setContentsMargins(0, 0, 0, 0);
        mGameNote = new QLabel(contents);
        mGameNote->setObjectName(QStringLiteral("gameNote"));
        mGameNote->setWordWrap(true);
        layout->addWidget(mGameNote);
        mGamePanel = new GameConfigPanel(contents);
        layout->addWidget(mGamePanel, 3);
        layout->addWidget(new QLabel(tr("Game undo history"), contents));
        mGameHistory = new QUndoView(contents);
        mGameHistory->setObjectName(QStringLiteral("gameUndoHistory"));
        layout->addWidget(mGameHistory, 1);
        GameConfigPanel::PathHooks hooks;
        hooks.mUsagesInPaths = [this](const std::string& name, std::vector<QString>* where)
        {
            return GlobalSwitchUsagesInPaths(name, where);
        };
        mGamePanel->SetPathHooks(hooks);
        mGamePanel->SetStartFactsProvider([this](const std::string& level, int path, int camera)
            {
                return StartFactsFor(level, path, camera);
            });
        mGamePanel->SetLevelProvider([this]()
            {
                return Levels(mCurrentMod ? mCurrentMod->mTargetGame : GameType::eAe).Names();
            });
        connect(mGamePanel, &GameConfigPanel::Message, this, [this](const QString& text)
            {
                statusBar()->showMessage(text, 8000);
            });
    }

    UpdateWindowTitle();
    setMenuActionsEnabled(false);

    auto themeActionGroup = new QActionGroup(m_ui->menuTheme);
    themeActionGroup->addAction(m_ui->actionDark_theme);
    bool bFusionFound = false;

    if (QStyleFactory::keys().contains("Fusion"))
    {
        bFusionFound = true;
        themeActionGroup->addAction(m_ui->actionDark_Fusion_theme);
    }
    else
    {
        m_ui->actionDark_Fusion_theme->setVisible(false);
    }

    // Set the default theme
    if (!m_Settings.contains("theme"))
    {
        if (bFusionFound)
        {
            m_Settings.setValue("theme", "DarkFusion");
        }
        else
        {
            m_Settings.setValue("theme", "Dark");
        }
    }

    readSettings();
    // readSettings() can restore this dock's visibility from a previous session's saved window
    // state (e.g. via restoreState()), independently of whether a mod is actually open this time
    // - no mod is open yet at this point, so force it hidden regardless of what got restored.
    // SwitchToMod (below, if the last mod auto-reopens, or later via actionOpenMod/actionNewMod)
    // is what reveals it once one actually is.
    m_ui->modTreeDockWidget->setVisible(false);

    // Remember + auto-reopen the last mod that was open, same idiom as "last_open_dir" -
    // silently skip (no error box on boot) if the directory's gone or no longer looks like a
    // mod, rather than nagging the user every launch about a folder they may have deleted/moved.
    {
        const QString lastModDir = m_Settings.value("last_open_mod_dir").toString();
        if (!lastModDir.isEmpty())
        {
            if (auto mod = ExecASync<std::unique_ptr<EditorMod>>("Loading mod...", [&]() { return EditorMod::LoadFromDirectory(lastModDir); }))
            {
                SwitchToMod(std::move(mod));
            }
        }
    }

    // Add short cuts to the tool bar.
    m_ui->toolBar->setIconSize(QSize(32, 32));
    m_ui->toolBar->addAction(m_ui->action_open_path);
    m_ui->toolBar->addAction(m_ui->action_save_path);
    m_ui->toolBar->addAction(m_ui->actionSave_all);
    m_ui->toolBar->addSeparator();
    m_ui->toolBar->addAction(m_ui->action_zoom_reset);
    m_ui->toolBar->addAction(m_ui->action_zoom_in);
    m_ui->toolBar->addAction(m_ui->action_zoom_out);
    m_ui->toolBar->addSeparator();
    m_ui->toolBar->addAction(m_ui->actionAdd_collision);
    m_ui->toolBar->addAction(m_ui->actionAdd_object);
    m_ui->toolBar->addSeparator();
    m_ui->toolBar->addAction(m_ui->action_snap_collision_items_on_x);
    m_ui->toolBar->addAction(m_ui->action_snap_collision_objects_on_y);
    m_ui->toolBar->addAction(m_ui->action_snap_map_objects_x);
    m_ui->toolBar->addAction(m_ui->action_snap_map_objects_y);

    connect(m_ui->tabWidget, &QTabWidget::tabCloseRequested, this, &EditorMainWindow::onCloseTab);
    connect(m_ui->action_exit_application, &QAction::triggered, this, &QWidget::close);

    QPixmapCache::setCacheLimit(1024 * 50);

    // Autosave. The recovery directory and the delay can be given on the command line (read once
    // here and passed down; the tests use them so they never touch the user's application data):
    //   --recovery-dir=<dir>   --autosave-delay-ms=<n>   --autosave=off
    {
        bool forceOff = false;
        QString recoveryDir = RecoveryStore::DefaultRoot();
        int delayMs = m_Settings.value("autosave/delay_seconds", 5).toInt() * 1000;
        const QStringList args = QCoreApplication::arguments();
        for (const QString& arg : args)
        {
            if (arg.startsWith("--recovery-dir="))
            {
                recoveryDir = arg.mid(QStringLiteral("--recovery-dir=").size());
            }
            else if (arg == "--autosave=off")
            {
                forceOff = true;
            }
            else if (arg.startsWith("--engine-path="))
            {
                mEnginePathArgument = arg.mid(QStringLiteral("--engine-path=").size());
            }
            else if (arg.startsWith("--game-data-dir="))
            {
                mGameDataDir = arg.mid(QStringLiteral("--game-data-dir=").size());
            }
            else if (arg.startsWith("--autosave-delay-ms="))
            {
                delayMs = arg.mid(QStringLiteral("--autosave-delay-ms=").size()).toInt();
            }
        }
        if (mGameDoc)
        {
            mGameDoc->SetBase(GameConfigBaseText()); // (the last mod was reopened before the data directory was known)
        }
        mRecovery = std::make_shared<RecoveryManager>(recoveryDir);
        mRecovery->mEnabled = m_Settings.value("autosave/enabled", true).toBool() && !forceOff;
        mRecovery->mDelayMs = std::max(delayMs, 1);
    }

    // Sprites. --game-data-dir=<dir> says where the converted game data is (the directory with relive_data
    // in it); without it the editor looks next to the open mod and then in its working directory.
    mSprites->SetEnabled(m_Settings.value("sprites/show", true).toBool());
    mSprites->SetLocation(mCurrentMod ? mCurrentMod->mDirectory : QString(), mGameDataDir);
    RefreshLevelRoots();
    mShowSpritesAction = m_ui->menuOptions->addAction(tr("Show sprites"));
    mShowSpritesAction->setObjectName("actionShowSprites");
    mShowSpritesAction->setToolTip(tr("Draw each object with its picture from the game's animations instead of only a rectangle"));
    mShowSpritesAction->setCheckable(true);
    mShowSpritesAction->setChecked(mSprites->Enabled());
    connect(mShowSpritesAction, &QAction::toggled, this, [this](bool checked)
    {
        mSprites->SetEnabled(checked);
        m_Settings.setValue("sprites/show", checked);
        for (int i = 0; i < m_ui->tabWidget->count(); i++)
        {
            if (auto* pTab = dynamic_cast<EditorTab*>(m_ui->tabWidget->widget(i)))
            {
                pTab->SpritesChanged();
            }
        }
    });

    // Options > Show overlays: off, only the camera pictures and the sprites are drawn (not saved: it is for comparing with the game)
    mShowOverlaysAction = m_ui->menuOptions->addAction(tr("Show overlays"));
    mShowOverlaysAction->setObjectName("actionShowOverlays");
    mShowOverlaysAction->setCheckable(true);
    mShowOverlaysAction->setChecked(true);
    mShowOverlaysAction->setToolTip(tr("Rectangles, lines and camera outlines. Off shows the camera pictures and the sprites only, as the game draws them."));
    connect(mShowOverlaysAction, &QAction::toggled, this, [this](bool checked)
    {
        mSprites->SetOverlaysShown(checked);
        for (int i = 0; i < m_ui->tabWidget->count(); i++)
        {
            if (auto* pTab = dynamic_cast<EditorTab*>(m_ui->tabWidget->widget(i)))
            {
                pTab->SpritesChanged();
            }
        }
    });

    // Options > Show camera layers: the foreground and background layers of the camera pictures drawn over the sprites, as the game does (saved)
    mShowLayersAction = m_ui->menuOptions->addAction(tr("Show camera layers"));
    mShowLayersAction->setObjectName("actionShowLayers");
    mShowLayersAction->setCheckable(true);
    mSprites->SetLayersShown(m_Settings.value("sprites/layers", true).toBool());
    mShowLayersAction->setChecked(mSprites->LayersShown());
    mShowLayersAction->setToolTip(tr("Draw the foreground and background layers of the camera pictures over the objects' sprites, as the game does (objects behind a layer are hidden by it)"));
    connect(mShowLayersAction, &QAction::toggled, this, [this](bool checked)
    {
        mSprites->SetLayersShown(checked);
        m_Settings.setValue("sprites/layers", checked);
        for (int i = 0; i < m_ui->tabWidget->count(); i++)
        {
            if (auto* pTab = dynamic_cast<EditorTab*>(m_ui->tabWidget->widget(i)))
            {
                pTab->SpritesChanged();
            }
        }
    });

    // Options > Foreground layer (FG1): a preview of the game's order for the sprites only. In game order hides what is under it completely; dimmed (the default) lets it show through; hidden does not draw it.
    // The outlines, lines, labels and links are above it in every case, so an object under it can be found and clicked.
    {
        auto* fgMenu = m_ui->menuOptions->addMenu(tr("Foreground layer (FG1)"));
        fgMenu->setObjectName("menuForegroundLayer");
        auto* group = new QActionGroup(fgMenu);
        const int saved = m_Settings.value("sprites/fg1", 1).toInt();
        const struct { const char* name; const char* text; const char* tip; } modes[3] = {
            {"actionFg1InGameOrder", "In game order", "The foreground layer covers the sprites behind it completely, as in the game"},
            {"actionFg1Dimmed", "Dimmed", "The foreground layer is semi-transparent over the sprites, so what is behind it still shows"},
            {"actionFg1Hidden", "Hidden", "The foreground layer is not drawn"}};
        for (int i = 0; i < 3; ++i)
        {
            QAction* a = fgMenu->addAction(tr(modes[i].text));
            a->setObjectName(modes[i].name);
            a->setToolTip(tr(modes[i].tip));
            a->setCheckable(true);
            group->addAction(a);
            a->setChecked(i == (saved < 0 || saved > 2 ? 1 : saved));
            connect(a, &QAction::toggled, this, [this, i](bool checked)
            {
                if (!checked)
                {
                    return;
                }
                mForegroundMode = i;
                m_Settings.setValue("sprites/fg1", i);
                for (int t = 0; t < m_ui->tabWidget->count(); t++)
                {
                    if (EditorTab* pForeground = PathTabAt(t))
                    {
                        pForeground->GetScene().SetForegroundMode(i);
                    }
                }
            });
        }
        mForegroundMode = saved < 0 || saved > 2 ? 1 : saved;
    }

    // Options > Show shadow zone colours: the sprites inside a shadow zone are drawn with the colour the game gives them there (saved, on)
    // Animate objects: the pictures with more than one frame step through them (one shared timer, only what is in view is redrawn, no effect on the model). On by default; off when driven by the automation,
    // so the tests and the screenshots are the same every time (the automation can switch it on)
    {
        bool automated = false;
        for (const QString& arg : QCoreApplication::arguments())
        {
            automated = automated || arg.startsWith(QLatin1String("--automation-socket"));
        }
        mAnimateAction = m_ui->menuOptions->addAction(tr("Animate objects"));
        mAnimateAction->setObjectName("actionAnimateObjects");
        mAnimateAction->setCheckable(true);
        mAnimateAction->setToolTip(tr("Pictures that move or glow in the game (lights, boards, flames) step through their frames here. Nothing in the path changes."));
        mAnimateTimer = new QTimer(this);
        mAnimateTimer->setInterval(250);
        connect(mAnimateTimer, &QTimer::timeout, this, [this]()
            {
                EditorTab* tab = getActiveTab(m_ui->tabWidget);
                if (!tab || tab->GetScene().views().isEmpty())
                {
                    return;
                }
                mSprites->AdvanceAnimation();
                QGraphicsView* view = tab->GetScene().views().first();
                // only what is in view is drawn again
                tab->GetScene().update(view->mapToScene(view->viewport()->rect()).boundingRect());
            });
        connect(mAnimateAction, &QAction::toggled, this, [this](bool checked)
            {
                mSprites->SetAnimating(checked);
                m_Settings.setValue("sprites/animate", checked);
                if (checked)
                {
                    mAnimateTimer->start();
                }
                else
                {
                    mAnimateTimer->stop();
                }
                for (int i = 0; i < m_ui->tabWidget->count(); i++)
                {
                    if (EditorTab* pTab = PathTabAt(i))
                    {
                        pTab->SpritesChanged();
                    }
                }
            });
        mAnimateAction->setChecked(!automated && m_Settings.value("sprites/animate", true).toBool());
    }
    mShowShadowZonesAction = m_ui->menuOptions->addAction(tr("Show shadow zone colours"));
    mShowShadowZonesAction->setObjectName("actionShowShadowZones");
    mShowShadowZonesAction->setCheckable(true);
    mSprites->SetShadowZonesShown(m_Settings.value("sprites/shadowzones", true).toBool());
    mShowShadowZonesAction->setChecked(mSprites->ShadowZonesShown());
    mShowShadowZonesAction->setToolTip(tr("Draw the sprites inside a shadow zone with the colour the game gives them (the zone's colour, fading towards its edge); the zone's rectangle stays for sizing"));
    connect(mShowShadowZonesAction, &QAction::toggled, this, [this](bool checked)
    {
        mSprites->SetShadowZonesShown(checked);
        m_Settings.setValue("sprites/shadowzones", checked);
        for (int i = 0; i < m_ui->tabWidget->count(); i++)
        {
            if (auto* pTab = dynamic_cast<EditorTab*>(m_ui->tabWidget->widget(i)))
            {
                pTab->SpritesChanged();
            }
        }
    });

    // Recent mods and paths: File and Mod menus and the welcome page
    {
        // File: New Mod, Open Mod, Recent mods, Close Mod, ... (a path is opened from the mod tree, never from the File menu)
        mRecentModsMenu = new QMenu(tr("Recent mods"), m_ui->menuFile);
        mRecentModsMenu->setObjectName("menuRecentMods");
        m_ui->menuFile->insertMenu(m_ui->actionCloseMod, mRecentModsMenu);
        // Mod: what a modder takes from the game's own paths, and what turns a loose path file into a mod
        {
            QAction* addPath = m_ui->menuMod->addAction(tr("Add path from the game..."));
            addPath->setObjectName("actionAddPathFromGame");
            connect(addPath, &QAction::triggered, this, [this]() { AddFromTheGame(false); });
            QAction* copyLevel = m_ui->menuMod->addAction(tr("Copy level from the game..."));
            copyLevel->setObjectName("actionCopyLevelFromGame");
            connect(copyLevel, &QAction::triggered, this, [this]() { AddFromTheGame(true); });
            QAction* fromPath = m_ui->menuMod->addAction(tr("New mod from a path file..."));
            fromPath->setObjectName("actionNewModFromPath");
            connect(fromPath, &QAction::triggered, this, [this]()
                {
                    const QString file = Dialogs::OpenFileName(this, tr("Path file to make a mod from"), m_Settings.value("last_open_dir").toString(), tr("Json Files (*.json);;All Files (*)"));
                    if (!file.isEmpty())
                    {
                        const QString modDir = EnclosingModDir(file);
                        if (modDir.isEmpty())
                        {
                            NewModFromPath(file);
                        }
                        else
                        {
                            onOpenPath(file);
                        }
                    }
                });
        }
        for (QMenu* menu : {mRecentModsMenu})
        {
            connect(menu, &QMenu::aboutToShow, this, &EditorMainWindow::RebuildRecentMenus);
        }
        // The welcome page (nothing open): the same lists with their full paths
        QWidget* area = new QWidget(m_ui->page);
        auto* vbox = new QVBoxLayout(area);
        m_ui->horizontalLayout_3->removeWidget(m_ui->lblStatus);
        vbox->addWidget(m_ui->lblStatus);
        auto* hbox = new QHBoxLayout();
        vbox->addLayout(hbox);
        const auto column = [&](const QString& title, QListWidget*& list, const char* name)
        {
            auto* col = new QVBoxLayout();
            col->addWidget(new QLabel(title, area));
            list = new QListWidget(area);
            list->setObjectName(name);
            list->setMinimumWidth(120);
            list->setTextElideMode(Qt::ElideMiddle);
            col->addWidget(list);
            hbox->addLayout(col);
        };
        column(tr("Recent mods"), mWelcomeMods, "welcomeRecentMods");
        column(tr("Recent paths"), mWelcomePaths, "welcomeRecentPaths");
        m_ui->horizontalLayout_3->addWidget(area);
        connect(mWelcomeMods, &QListWidget::itemActivated, this, [this](QListWidgetItem* item)
            {
                if (item->flags() & Qt::ItemIsEnabled)
                {
                    OpenModDirectory(item->data(Qt::UserRole).toString());
                }
            });
        connect(mWelcomePaths, &QListWidget::itemActivated, this, [this](QListWidgetItem* item)
            {
                if (item->flags() & Qt::ItemIsEnabled)
                {
                    onOpenPath(item->data(Qt::UserRole).toString());
                }
            });
        RebuildRecentMenus();
    }

    // Links: arrows from the writers of a switch to its readers, and from a door or well to where it leads, drawn on the path view (see LinkOverlay)
    {
        const int saved = m_Settings.value("links/mode", 1).toInt();
        mLinkMode = saved < 0 || saved > 2 ? 1 : saved;
        mShowLinksAction = m_ui->menuOptions->addAction(tr("Show links"));
        mShowLinksAction->setObjectName("actionShowLinks");
        mShowLinksAction->setCheckable(true);
        mShowLinksAction->setChecked(mLinkMode != 0);
        mShowLinksAction->setToolTip(tr("Draw the links of the selected objects: from the writers of a switch to its readers (green, labelled with the id) and from a door, well or teleporter to where it leads (violet)"));
        mShowAllLinksAction = m_ui->menuOptions->addAction(tr("Show all links"));
        mShowAllLinksAction->setObjectName("actionShowAllLinks");
        mShowAllLinksAction->setCheckable(true);
        mShowAllLinksAction->setChecked(mLinkMode == 2);
        mShowAllLinksAction->setToolTip(tr("Draw the links of the whole path, not only of the selected objects"));
        mShowSwitchesPanelAction = m_ui->menuOptions->addAction(tr("Switches panel"));
        mShowSwitchesPanelAction->setObjectName("actionShowSwitchesPanel");
        mShowSwitchesPanelAction->setCheckable(true);
        mShowSwitchesPanelAction->setChecked(false);
        mShowSwitchesPanelAction->setToolTip(tr("A list of the switch ids this path uses, who sets and who reads each, and which id is free"));
        connect(mShowLinksAction, &QAction::toggled, this, [this](bool checked)
            {
                SetLinkMode(checked ? (mShowAllLinksAction->isChecked() ? 2 : 1) : 0);
            });
        connect(mShowAllLinksAction, &QAction::toggled, this, [this](bool checked)
            {
                if (mShowLinksAction->isChecked())
                {
                    SetLinkMode(checked ? 2 : 1);
                }
                else if (checked)
                {
                    mShowLinksAction->setChecked(true);
                }
            });
        connect(mShowSwitchesPanelAction, &QAction::toggled, this, [this](bool checked)
            {
                mShowSwitchesPanel = checked;
                for (int i = 0; i < m_ui->tabWidget->count(); i++)
                {
                    if (EditorTab* pSwitchTab = PathTabAt(i))
                    {
                        pSwitchTab->Switches()->setVisible(checked);
                    }
                }
            });
        // A toolbar button for the links, with an icon drawn here
        QPixmap icon(32, 32);
        icon.fill(Qt::transparent);
        {
            QPainter p(&icon);
            p.setRenderHint(QPainter::Antialiasing, true);
            QPen pen(QColor(110, 235, 70), 3);
            p.setPen(pen);
            p.drawLine(5, 24, 25, 8);
            p.setBrush(QColor(110, 235, 70));
            p.drawPolygon(QPolygon({QPoint(27, 6), QPoint(17, 8), QPoint(24, 15)}));
            p.setPen(QPen(QColor(175, 120, 255), 3));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(3, 20, 8, 8);
        }
        mShowLinksAction->setIcon(QIcon(icon));
        m_ui->toolBar->addAction(mShowLinksAction);

        mGoToTargetAction = m_ui->menuEdit->addAction(tr("Go to target"));
        mGoToTargetAction->setObjectName("actionGoToTarget");
        mGoToTargetAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_G));
        mGoToTargetAction->setToolTip(tr("Open where the selected door, well or teleporter leads and select the object it arrives at"));
        connect(mGoToTargetAction, &QAction::triggered, this, [this]()
            {
                if (EditorTab* pTab = getActiveTab(m_ui->tabWidget))
                {
                    for (const SelectionHandle& h : pTab->GetSelection().Handles())
                    {
                        if (h.mObject && !LinkTargets::Of(*h.mObject).empty())
                        {
                            GoToTargetOf(pTab, h.mObject, 0);
                            return;
                        }
                    }
                    statusBar()->showMessage(tr("Select a door, well or teleporter to go to where it leads"), 4000);
                }
            });
        auto* findLeads = m_ui->menuEdit->addAction(tr("Find what leads here"));
        findLeads->setObjectName("actionFindLeadsHere");
        findLeads->setToolTip(tr("List the doors, wells and teleporters of the mod, this folder and the game's data that lead to the selected door, well, teleporter or bird portal exit; double-click one to go there"));
        connect(findLeads, &QAction::triggered, this, [this]()
            {
                if (EditorTab* pTab = getActiveTab(m_ui->tabWidget))
                {
                    for (const SelectionHandle& h : pTab->GetSelection().Handles())
                    {
                        if (h.mObject)
                        {
                            FindLeadsHere(pTab, h.mObject);
                            return;
                        }
                    }
                    statusBar()->showMessage(tr("Select a door, well, teleporter or bird portal exit first"), 4000);
                }
            });
        mGoBackAction = m_ui->menuEdit->addAction(tr("Back (to the previous place)"));
        mGoBackAction->setObjectName("actionGoBack");
        mGoBackAction->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Left));
        mGoBackAction->setToolTip(tr("Go back to where you were before following an exit"));
        connect(mGoBackAction, &QAction::triggered, this, &EditorMainWindow::GoBack);
        mGoForwardAction = m_ui->menuEdit->addAction(tr("Forward (to the next place)"));
        mGoForwardAction->setObjectName("actionGoForward");
        mGoForwardAction->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Right));
        connect(mGoForwardAction, &QAction::triggered, this, &EditorMainWindow::GoForward);
    }

    // Edit > Snap to floor: runs placement on the selected objects (one undo step)
    auto* showLevelAction = m_ui->menuEdit->addAction(tr("Show this path's level"));
    showLevelAction->setObjectName("actionShowLevelOfPath");
    showLevelAction->setToolTip(tr("Show the level values (level_info.json) of the level this path is in in the Level panel: editable for a level of the open mod, otherwise read only with the reason"));
    connect(showLevelAction, &QAction::triggered, this, &EditorMainWindow::ShowLevelOfCurrentTab);

    mSnapToFloorAction = m_ui->menuEdit->addAction(tr("Snap to floor"));
    mSnapToFloorAction->setObjectName("actionSnapToFloor");
    connect(mSnapToFloorAction, &QAction::triggered, this, [this]()
    {
        if (EditorTab* pTab = getActiveTab(m_ui->tabWidget))
        {
            pTab->SnapSelectionToFloor();
        }
    });

    // Play from here: the toolbar's action starts at the camera in the middle of the view, the view's context menu at the clicked place with Abe there
    mPlayFromHereAction = new QAction(QIcon(":/icons/rsc/icons/Well.png"), tr("Play from here"), this);
    mPlayFromHereAction->setObjectName("actionPlayFromHere");
    mPlayFromHereAction->setToolTip(tr("Start the game at the camera in the middle of the view, using the path as it is now (nothing is saved)"));
    connect(mPlayFromHereAction, &QAction::triggered, this, [this]()
    {
        if (EditorTab* pTab = getActiveTab(m_ui->tabWidget))
        {
            RunGameFrom(pTab, pTab->ViewCenter(), false);
        }
    });
    m_ui->toolBar->addSeparator();
    m_ui->toolBar->addAction(mPlayFromHereAction);
    m_ui->menuOptions->addAction(mPlayFromHereAction);
    auto* playSettingsAction = m_ui->menuOptions->addAction(tr("Play from here settings..."));
    playSettingsAction->setObjectName("actionPlaySettings");
    playSettingsAction->setToolTip(tr("Where the game program and its data directory are, for Play from here"));
    connect(playSettingsAction, &QAction::triggered, this, &EditorMainWindow::ShowPlaySettings);

    mAutosaveSettingsAction = m_ui->menuOptions->addAction(tr("Autosave..."));
    mAutosaveSettingsAction->setObjectName("actionAutosaveSettings");
    mAutosaveSettingsAction->setToolTip(tr("Keep a recovery copy of unsaved work, and how long after a change it is written"));
    connect(mAutosaveSettingsAction, &QAction::triggered, this, &EditorMainWindow::ShowAutosaveSettings);

    QStringList files;
    files.append("C:/GitHub/relive-editor/build/Debug/level/OutputAE_ba.lvl_4.json");
    files.append("C:/GitHub/relive-editor/build/Debug/level/OutputAO_f1.lvl_2.json");
    files.append("C:\\Users\\paul\\Documents\\relive-editor\\OutputAE_mi.lvl_4.json");
    files.append("C:\\Users\\paul\\Documents\\relive-editor\\OutputAO_r2.lvl_4.json");

    for (const auto& file : files)
    {
        QFile f(file);
        if (f.exists())
        {
            onOpenPath(file);
        }
    }

    // Use full screen
    showMaximized();

    // Disable context menu on the QToolBar
    m_ui->toolBar->setContextMenuPolicy(Qt::PreventContextMenu);

    // Automation (opt-in): --automation-socket=<name> (or --automation-socket <name>) starts
    // an AutomationServer listening for JSON commands on that QLocalServer name. This is an
    // unauthenticated local command channel that can read/manipulate the running app, so it
    // must only ever start when explicitly requested via this argument, never by default.
    {
        const QStringList args = QCoreApplication::arguments();
        QString socketName;
        for (int i = 0; i < args.size(); ++i)
        {
            const QString& arg = args[i];
            if (arg.startsWith("--automation-socket="))
            {
                socketName = arg.mid(QStringLiteral("--automation-socket=").size());
                break;
            }
            if (arg == "--automation-socket" && i + 1 < args.size())
            {
                socketName = args[i + 1];
                break;
            }
        }

        if (!socketName.isEmpty())
        {
            mAutomationServer = std::make_unique<AutomationServer>(this);
            mAutomationServer->SetDomainCommandHandler([this](const std::string& cmd, const nlohmann::json& req)
            {
                return Automation::TryExecuteSceneCommand(this, cmd, req);
            });
            if (!mAutomationServer->Listen(socketName))
            {
                qWarning() << "Automation server failed to listen on" << socketName << ":" << mAutomationServer->ErrorString();
                mAutomationServer.reset();
            }
            else
            {
                qDebug() << "Automation server listening on" << socketName;
            }
        }
    }

    statusBar()->showMessage(tr("Ready"));

    // Offer what an editor that did not close cleanly left, once the window is up and the event loop
    // runs (the offer is a window that is opened, not waited for).
    QTimer::singleShot(0, this, &EditorMainWindow::OfferRecovery);
}

void EditorMainWindow::ShowAutosaveSettings()
{
    AutosaveSettingsDialog dlg(this, mRecovery->mEnabled, m_Settings.value("autosave/delay_seconds", 5).toInt());
    if (Dialogs::Exec(dlg) == QDialog::Accepted)
    {
        m_Settings.setValue("autosave/enabled", dlg.Enabled());
        m_Settings.setValue("autosave/delay_seconds", dlg.DelaySeconds());
        mRecovery->mEnabled = dlg.Enabled();
        mRecovery->mDelayMs = dlg.DelaySeconds() * 1000;
    }
}

void EditorMainWindow::OfferRecovery()
{
    std::vector<RecoveryInfo> stale = mRecovery->mStore.FindStale();
    if (stale.empty())
    {
        return;
    }

    auto* pDlg = new RecoveryDialog(this, std::move(stale),
        [this](const RecoveryInfo& info)
        {
            return RecoverDocument(info);
        },
        [this](const RecoveryInfo& info)
        {
            mRecovery->mStore.RemoveDocument(info.mDocumentId);
        });
    pDlg->setAttribute(Qt::WA_DeleteOnClose);
    // open(), not exec(): the dialog is shown and the main loop carries on.
    pDlg->open();
}

bool EditorMainWindow::RecoverDocument(const RecoveryInfo& info)
{
    if (info.mKind == QStringLiteral("game"))
    {
        // The game config of a mod: back into its document, modified and unsaved. The mod has to be the open one: open it first if it is not.
        std::string text;
        if (!mRecovery->mStore.ReadModelJson(info.mDocumentId, text) || !nlohmann::json::parse(text, nullptr, false).is_object())
        {
            Dialogs::Critical(this, tr("Error"), tr("The recovery copy could not be read. It is kept, so it can be looked at or discarded."));
            return false;
        }
        const QString modDir = QFileInfo(info.mOriginalPath).dir().path();
        if (!mCurrentMod || QDir::cleanPath(mCurrentMod->mDirectory) != QDir::cleanPath(modDir))
        {
            if (!OpenModDirectory(modDir))
            {
                return false;
            }
        }
        EnsureGameDocument();
        mGameDoc->ApplyRecovered(text);
        mGameDoc->WriteRecoveryCopy();
        if (mGameDoc->RecoveryDocumentId() != info.mDocumentId)
        {
            mRecovery->mStore.RemoveDocument(info.mDocumentId);
        }
        ShowGame();
        return true;
    }
    if (info.mKind == QStringLiteral("level"))
    {
        // A level's values: back into the level's document, modified and unsaved (Save writes its level_info.json)
        std::string text;
        if (!mRecovery->mStore.ReadModelJson(info.mDocumentId, text) || !LevelProperties::FromJsonText(text).mKnown)
        {
            Dialogs::Critical(this, tr("Error"), tr("The recovery copy could not be read. It is kept, so it can be looked at or discarded."));
            return false;
        }
        LevelDocument* pLevel = EnsureLevelDocument(info.mOriginalPath, info.mName, std::string());
        pLevel->ApplyRecovered(text);
        // This editor owns the copy from now on (a copy of its own is written at once; the old one goes)
        pLevel->WriteRecoveryCopy();
        if (pLevel->RecoveryDocumentId() != info.mDocumentId)
        {
            mRecovery->mStore.RemoveDocument(info.mDocumentId);
        }
        ShowLevelDocument(pLevel);
        return true;
    }

    std::string json;
    auto model = std::make_unique<Model>();
    try
    {
        if (!mRecovery->mStore.ReadModelJson(info.mDocumentId, json))
        {
            throw Model::IOReadException(info.mDocumentId.toStdString());
        }
        model->LoadJsonFromString(json);
    }
    catch (const Model::ModelException&)
    {
        Dialogs::Critical(this, tr("Error"), tr("The recovery copy could not be read. It is kept, so it can be looked at or discarded."));
        return false;
    }
    catch (const std::exception&)
    {
        Dialogs::Critical(this, tr("Error"), tr("The recovery copy could not be read. It is kept, so it can be looked at or discarded."));
        return false;
    }

    TabRecovery tabRecovery;
    tabRecovery.mDocumentId = info.mDocumentId;
    tabRecovery.mStartsModified = true;
    tabRecovery.mLayerCells = info.mLayerCells;

    EditorTab* pTab = nullptr;
    if (info.mNeverSaved)
    {
        pTab = AddModelTab(std::move(model), info.mName, true, tabRecovery);
    }
    else
    {
        const QFileInfo original(info.mOriginalPath);
        if (original.exists() && original.lastModified().toMSecsSinceEpoch() <= info.mTimeMs)
        {
            // The path file is as the editor left it: Save writes to it.
            pTab = AddModelTab(std::move(model), info.mOriginalPath, false, tabRecovery);
        }
        else
        {
            // The path file is gone or was changed after this copy was written: saving over it would
            // lose that, so the document is opened as unsaved and Save asks where to put it.
            if (original.dir().exists())
            {
                tabRecovery.mImageDirectory = original.path();
            }
            pTab = AddModelTab(std::move(model), original.fileName(), true, tabRecovery);
            statusBar()->showMessage(tr("%1 is gone or was changed after the recovery copy; saving asks where to put the recovered path.").arg(info.mOriginalPath), 10000);
        }
    }

    // From now on this editor owns the copy: write it with this process's id straight away, so that
    // another editor starting before the first autosave does not offer it again.
    pTab->WriteRecoveryCopy();
    return true;
}

EditorMainWindow::~EditorMainWindow()
{
    // The Level panel looks at a document that is destroyed with the window's members
    mLevelProperties->ShowLevel(nullptr);
    mLevelHistory->setStack(nullptr);
    mGamePanel->SetDocument(nullptr);
    mGameHistory->setStack(nullptr);
    // The documents are destroyed with the window's members, after the ui: clearing their undo stacks then signals (cleanChanged, Changed), and the slots of this window read the
    // ui. Nothing of them may reach the window from here on, so they are cut off and destroyed while the ui is still there.
    if (mGameDoc)
    {
        mGameDoc->disconnect();
        mGameDoc->Undo().disconnect();
    }
    for (auto& entry : mLevelDocs)
    {
        entry.second->disconnect();
        entry.second->Undo().disconnect();
    }
    mGameDoc.reset();
    mLevelDocs.clear();
    m_Settings.sync();
    delete m_ui;
}

void EditorMainWindow::readSettings()
{
    if (m_Settings.value("theme") == "DarkFusion")
    {
        on_actionDark_Fusion_theme_triggered();
    }
    else
    {
        on_actionDark_theme_triggered();
    }

    if (m_Settings.contains("windowState"))
    {
        restoreState(m_Settings.value("windowState").toByteArray());
    }
}

void EditorMainWindow::setMenuActionsEnabled(bool enable)
{
    m_ui->action_close_path->setEnabled(enable);
    m_ui->action_save_path->setEnabled(enable);
    m_ui->actionSave_all->setEnabled(enable);
    m_ui->actionSave_As->setEnabled(enable);

    QList<QMenu*> menus = {
        m_ui->menuEdit,
        m_ui->menuSnapping,
        m_ui->menuOptions
    };

    for (auto& menu : menus)
    {
        menu->setEnabled(enable);
        for (auto& action : menu->actions())
        {
            // The autosave settings do not depend on a path being open.
            action->setEnabled(enable || action == mAutosaveSettingsAction);
        }
    }
}


// ---- A level's own values (see LevelDocument) ----

QString EditorMainWindow::LevelInfoFileOf(const EditorTab* pTab) const
{
    return QDir::cleanPath(QDir(pTab->GetPathDirectory()).absoluteFilePath(QStringLiteral("../level_info.json")));
}

bool EditorMainWindow::IsInOpenMod(const QString& fileName) const
{
    return mCurrentMod && QDir::cleanPath(fileName).startsWith(QDir::cleanPath(mCurrentMod->mDirectory) + QLatin1Char('/'));
}

LevelDocument* EditorMainWindow::FindLevelDocument(const QString& levelInfoFile) const
{
    const auto it = mLevelDocs.find(QDir::cleanPath(levelInfoFile));
    return it == mLevelDocs.end() ? nullptr : it->second.get();
}

LevelDocument* EditorMainWindow::EnsureLevelDocument(const QString& levelInfoFile, const QString& levelName, const std::string& readOnlyReason)
{
    const QString key = QDir::cleanPath(levelInfoFile);
    auto it = mLevelDocs.find(key);
    if (it == mLevelDocs.end())
    {
        auto doc = std::make_unique<LevelDocument>(key, levelName, readOnlyReason, mRecovery);
        LevelDocument* raw = doc.get();
        if (mCurrentMod && !QFileInfo::exists(key))
        {
            // a level of the mod with no level_info.json of its own, whose name the game has: the game's file is what the values are, and what a save copies
            const QString gameFile = GameLevelInfoFile(levelName);
            if (!gameFile.isEmpty())
            {
                raw->SetGameFile(gameFile);
            }
        }
        connect(raw, &LevelDocument::Changed, this, [this, raw]()
            {
                LevelDocumentChanged(raw);
            });
        it = mLevelDocs.emplace(key, std::move(doc)).first;
    }
    return it->second.get();
}

void EditorMainWindow::UpdateLevelNote(LevelDocument* pLevel)
{
    const bool hasGame = !pLevel->GameFile().isEmpty();
    QString text;
    if (!pLevel->ReadOnlyReason().empty())
    {
        text = tr("Read only: %1").arg(QString::fromStdString(pLevel->ReadOnlyReason()));
    }
    else if (hasGame && pLevel->FileIsOwn())
    {
        text = tr("This mod's own level_info.json, a full copy of the game's file with the changes (the game uses a mod's file whole, it does not add its own: music, sound and the other values are in the copy). Remove override to use the game's file again; if the game's file changes later this copy does not follow it.");
    }
    else if (hasGame)
    {
        text = tr("These are the game's values: the mod has no level_info.json of its own for this level. The first change you save makes the mod's own full copy of the game's file.");
    }
    else
    {
        text = tr("The values of this level (level_info.json) for every path of it. Saved with Save while this panel is current; written into the mod only.");
    }
    mLevelNote->setText(text);
    mLevelRemoveOverride->setVisible(hasGame && pLevel->FileIsOwn() && pLevel->ReadOnlyReason().empty());
}

void EditorMainWindow::RefreshLevelColours()
{
    LevelDocument* pLevel = mLevelShown;
    if (!pLevel)
    {
        mLevelColours->Clear();
        return;
    }
    const bool editable = pLevel->ReadOnlyReason().empty();
    mLevelColours->SetSource(pLevel->Properties().mColours, editable, editable ? tr("The colours of this level's objects (level_info.json: tints, and recolours, the key 'palettes' in the file). Every path of the level has them; an ender path that has colours of its own uses those instead.") : tr("Read only: %1").arg(QString::fromStdString(pLevel->ReadOnlyReason())),
        [pLevel](const ColourTables& tables, const QString& text)
        {
            return pLevel->Edit([&]()
                {
                    pLevel->MutableProperties().mColours = tables;
                },
                [&]()
                {
                    return PropertyChange{QStringLiteral("Colours"), QString(), QString(), text};
                });
        });
}

void EditorMainWindow::LevelDocumentChanged(LevelDocument* pLevel)
{
    // Every open path of the level shows the new values at once
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        auto* pTab = PathTabAt(i);
        if (!pTab)
        {
            continue;
        }
        if (LevelInfoFileOf(pTab) == pLevel->FileName())
        {
            PushLevelValuesTo(pTab);
        }
    }
    if (mModTree && IsInOpenMod(pLevel->FileName()))
    {
        mModTree->SetLevelDirty(pLevel->LevelName(), !pLevel->IsClean());
    }
    if (pLevel == mLevelShown)
    {
        UpdateLevelNote(pLevel);
        SetPanelTitle(mLevelDock, pLevel->IsClean() ? tr("Level %1").arg(pLevel->LevelName()) : tr("Level %1*").arg(pLevel->LevelName()));
        if (mLevelColours->Tables() != pLevel->Properties().mColours)
        {
            RefreshLevelColours(); // (an undo, a redo or a recovery changed the tables)
        }
    }
    UpdateWindowTitle();
}

void EditorMainWindow::PushLevelValuesTo(EditorTab* pTab)
{
    const QString info = LevelInfoFileOf(pTab);
    if (LevelDocument* pLevel = FindLevelDocument(info))
    {
        const std::string why = pLevel->ReadOnlyReason();
        const std::string hint = why.empty() ? std::string("Select the level in the mod tree to edit them.") : "They cannot be edited: " + why;
        pTab->GetModel().SetLevelFacts(pLevel->Properties(), hint);
        return;
    }
    // No document yet. A path of a mod level that has no level_info.json of its own: the values are the game's (the same lookup as the Level tab's)
    if (mCurrentMod && IsInOpenMod(pTab->GetJsonFileName()))
    {
        const QString file = LevelDocument::EffectiveFile(info, GameLevelInfoFile(QFileInfo(info).dir().dirName()));
        if (!file.isEmpty() && file != info)
        {
            pTab->GetModel().SetLevelFacts(LevelProperties::FromFile(file.toStdString()), "These are the game's values: the mod has no level_info.json of its own for this level. Select the level in the mod tree to edit them (the first save makes the mod's full copy).");
            return;
        }
    }
    // The values as the tab read them from the file, and why they are not edited
    const std::string hint = mCurrentMod ? std::string("This path is not in a level of the open mod, so its level's values (the base game's data or another folder) are read only: the editor never writes them. Put the path in a mod's level to edit them.")
                                         : std::string("No mod is open, so the level's values are read only. Open or create a mod and put the path in one of its levels to edit them.");
    pTab->GetModel().SetLevelFacts(pTab->GetModel().Level(), hint);
}

void EditorMainWindow::SetLevelIsCurrent(bool current)
{
    if (current && mGameIsCurrent)
    {
        mGameIsCurrent = false;
    }
    if (mLevelIsCurrent != current)
    {
        mLevelIsCurrent = current;
    }
    UpdateWindowTitle();
}

void EditorMainWindow::SetPanelShown(QWidget* page, bool shown)
{
    if (!page)
    {
        return;
    }
    const int index = m_ui->tabWidget->indexOf(page);
    if (shown)
    {
        if (index < 0)
        {
            const QString title = page->property("panelTitle").toString();
            const int added = m_ui->tabWidget->addTab(page, title.isEmpty() ? page->objectName() : title);
            m_ui->tabWidget->setTabToolTip(added, tr("Settings of the open mod (a tab like a path's: Save, Undo and Redo act on it while it is the current tab)"));
            page->show();
        }
        m_ui->tabWidget->setCurrentWidget(page);
        m_ui->stackedWidget->setCurrentIndex(1);
        setMenuActionsEnabled(true);
    }
    else if (index >= 0)
    {
        m_ui->tabWidget->removeTab(index);
        page->hide();
        page->setParent(this);
        page->hide();
        if (m_ui->tabWidget->count() == 0)
        {
            m_ui->stackedWidget->setCurrentIndex(0);
            setMenuActionsEnabled(false);
        }
    }
}

bool EditorMainWindow::PanelShown(const QWidget* page) const
{
    return page && m_ui->tabWidget->indexOf(const_cast<QWidget*>(page)) >= 0;
}

void EditorMainWindow::SetPanelTitle(QWidget* page, const QString& title)
{
    if (!page)
    {
        return;
    }
    page->setProperty("panelTitle", title);
    const int index = m_ui->tabWidget->indexOf(page);
    if (index >= 0)
    {
        m_ui->tabWidget->setTabText(index, title);
    }
}

std::vector<EditorTab*> EditorMainWindow::PathTabs() const
{
    std::vector<EditorTab*> tabs;
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        if (EditorTab* tab = qobject_cast<EditorTab*>(m_ui->tabWidget->widget(i)))
        {
            tabs.push_back(tab);
        }
    }
    return tabs;
}

EditorTab* EditorMainWindow::PathTabAt(int index) const
{
    return qobject_cast<EditorTab*>(m_ui->tabWidget->widget(index));
}

QWidget* EditorMainWindow::CurrentPanel() const
{
    QWidget* current = m_ui->tabWidget->currentWidget();
    return current && (current == mGameDock || current == mLevelDock) ? current : nullptr;
}

void EditorMainWindow::SetGameIsCurrent(bool current)
{
    if (current && mLevelIsCurrent)
    {
        mLevelIsCurrent = false;
    }
    if (mGameIsCurrent != current)
    {
        mGameIsCurrent = current;
    }
    UpdateWindowTitle();
}

static bool InFolder(const QString& file, const QString& folder)
{
    return QDir::cleanPath(file).startsWith(QDir::cleanPath(folder) + QLatin1Char('/'));
}

// The open paths of the mod that name the level, with how many places each
static int LevelUsesInTab(EditorTab* pTab, const std::string& level)
{
    int n = 0;
    for (const auto& camera : pTab->GetModel().GetCameras())
    {
        for (const auto& object : camera->mMapObjects)
        {
            for (const ReflectedLevel& field : ReflectedFields::Of(*object).mLevels)
            {
                const nlohmann::json j = *field.mPtr;
                n += j.is_string() && j.get<std::string>() == level ? 1 : 0;
            }
        }
    }
    return n;
}

// Changes the level in every field of the open path that has it (one undo step); how many
static int RenameLevelInTab(EditorTab* pTab, const std::string& from, const std::string& to)
{
    std::vector<MapObjectBase*> objects;
    for (const auto& camera : pTab->GetModel().GetCameras())
    {
        for (const auto& object : camera->mMapObjects)
        {
            for (const ReflectedLevel& field : ReflectedFields::Of(*object).mLevels)
            {
                const nlohmann::json j = *field.mPtr;
                if (j.is_string() && j.get<std::string>() == from)
                {
                    objects.push_back(object.get());
                    break;
                }
            }
        }
    }
    if (objects.empty())
    {
        return 0;
    }
    int changed = 0;
    PendingEdit edit = pTab->BeginEdit("Rename level " + from + " to " + to);
    for (MapObjectBase* object : objects)
    {
        pTab->GetModel().EditObject(object, [&](MapObjectBase& edited)
            {
                for (const ReflectedLevel& field : ReflectedFields::Of(edited).mLevels)
                {
                    const nlohmann::json j = *field.mPtr;
                    if (j.is_string() && j.get<std::string>() == from)
                    {
                        const nlohmann::json name = to;
                        *field.mPtr = name.get<EReliveLevelIds>();
                        ++changed;
                    }
                }
            });
    }
    pTab->CommitEdit(edit, pTab->GetScene().SelectedHandles());
    return changed;
}

QStringList EditorMainWindow::ModLevelUsages(const QString& name)
{
    QStringList out;
    if (!mCurrentMod)
    {
        return out;
    }
    const std::string level = name.toStdString();
    const QString ownFolder = mCurrentMod->mDirectory + "/levels/" + name;
    QSet<QString> open;
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        auto* pTab = PathTabAt(i);
        if (!pTab)
        {
            continue;
        }
        const QString file = QDir::cleanPath(pTab->GetJsonFileName());
        open.insert(file);
        if (InFolder(file, ownFolder) || !IsInOpenMod(file))
        {
            continue;
        }
        const int n = LevelUsesInTab(pTab, level);
        if (n > 0)
        {
            out << tr("%1 (open): %n place(s)", nullptr, n).arg(QFileInfo(file).dir().path().section('/', -2));
        }
    }
    for (const auto& use : ModLevels::UsesOnDisk(mCurrentMod->mDirectory, level))
    {
        const QString file = QDir::cleanPath(use.mFile);
        if (InFolder(file, ownFolder) || open.contains(file))
        {
            continue;
        }
        if (file.endsWith("game_config.json") && mGameDoc)
        {
            continue; // (the document is what counts: below)
        }
        out << tr("%1: %n place(s)", nullptr, use.mCount).arg(file.endsWith("game_config.json") ? QStringLiteral("game_config.json") : QFileInfo(file).dir().path().section('/', -2));
    }
    if (mGameDoc)
    {
        const int n = mGameDoc->CountLevel(level);
        if (n > 0)
        {
            out << tr("game config: %n place(s)", nullptr, n);
        }
    }
    return out;
}

bool EditorMainWindow::AddModLevel(const QString& name, const QString& copyFrom, QString* error)
{
    if (!mCurrentMod)
    {
        if (error)
        {
            *error = tr("No mod is open");
        }
        return false;
    }
    QString infoFile;
    if (!copyFrom.isEmpty())
    {
        // a level of the mod, else of the game's data
        infoFile = mCurrentMod->LevelInfoFile(copyFrom);
        if (!QFileInfo::exists(infoFile))
        {
            infoFile.clear();
            for (const QString& root : SpriteDataLocator::FindRoots(mCurrentMod->mTargetGame == GameType::eAe, QString(), mGameDataDir))
            {
                if (QFileInfo::exists(root + "/levels/" + copyFrom + "/level_info.json"))
                {
                    infoFile = root + "/levels/" + copyFrom + "/level_info.json";
                    break;
                }
            }
        }
        if (infoFile.isEmpty())
        {
            if (error)
            {
                *error = tr("No level %1 to copy the values of").arg(copyFrom);
            }
            return false;
        }
    }
    if (Levels(mCurrentMod->mTargetGame).Contains(name.toStdString()) && !mCurrentMod->DiscoverLevels().contains(name))
    {
        if (error)
        {
            *error = tr("A level of the game has that name");
        }
        return false;
    }
    if (!ModLevels::Create(mCurrentMod->mDirectory, name, infoFile, error))
    {
        return false;
    }
    RefreshLevelRoots();
    mModTree->SetMod(mCurrentMod.get());
    if (mGamePanel)
    {
        mGamePanel->RefreshLevels();
    }
    statusBar()->showMessage(tr("Made level %1").arg(name), 6000);
    return true;
}

bool EditorMainWindow::DeleteModLevel(const QString& name, QString* error)
{
    const auto fail = [&](const QString& why)
    {
        if (error)
        {
            *error = why;
        }
        return false;
    };
    if (!mCurrentMod || !mCurrentMod->DiscoverLevels().contains(name))
    {
        return fail(tr("The mod has no such level"));
    }
    const QString folder = mCurrentMod->mDirectory + "/levels/" + name;
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        if (PathTabAt(i) && InFolder(PathTabAt(i)->GetJsonFileName(), folder))
        {
            return fail(tr("A path of the level is open: close it first"));
        }
    }
    LevelDocument* level = FindLevelDocument(mCurrentMod->LevelInfoFile(name));
    if (level && !level->IsClean())
    {
        return fail(tr("The level's values have unsaved changes: save or undo them first"));
    }
    const QStringList uses = ModLevelUsages(name);
    if (!uses.isEmpty())
    {
        return fail(tr("The level is named by: %1. Remove those first.").arg(uses.join(QStringLiteral("; "))));
    }
    // the level's own panel goes with it
    if (level)
    {
        if (level == mLevelShown)
        {
            ShowLevelDocument(nullptr);
        }
        mLevelDocs.erase(QDir::cleanPath(mCurrentMod->LevelInfoFile(name)));
    }
    QString movedTo;
    if (!ModLevels::MoveToDeleted(mCurrentMod->mDirectory, name, &movedTo, error))
    {
        return false;
    }
    RefreshLevelRoots();
    mModTree->SetMod(mCurrentMod.get());
    if (mGamePanel)
    {
        mGamePanel->RefreshLevels();
    }
    statusBar()->showMessage(tr("Level %1 moved to %2").arg(name, movedTo), 8000);
    return true;
}

bool EditorMainWindow::RenameModLevel(const QString& from, const QString& to, QString* error)
{
    const auto fail = [&](const QString& why)
    {
        if (error)
        {
            *error = why;
        }
        return false;
    };
    if (!mCurrentMod || !mCurrentMod->DiscoverLevels().contains(from))
    {
        return fail(tr("The mod has no such level"));
    }
    if (!ModLevels::IsValidName(to) || to == from)
    {
        return fail(tr("A level name is letters, digits and _, and not the one it has"));
    }
    if (mCurrentMod->DiscoverLevels().contains(to) || Levels(mCurrentMod->mTargetGame).Contains(to.toStdString()))
    {
        return fail(tr("A level of the mod or of the game has that name"));
    }
    const QString fromFolder = mCurrentMod->mDirectory + "/levels/" + from;
    const QString toFolder = mCurrentMod->mDirectory + "/levels/" + to;
    // What cannot be renamed under the user's hands
    std::vector<EditorTab*> tabs;
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        auto* pTab = PathTabAt(i);
        if (!pTab)
        {
            continue;
        }
        if (!IsInOpenMod(pTab->GetJsonFileName()))
        {
            continue;
        }
        if (InFolder(pTab->GetJsonFileName(), fromFolder))
        {
            return fail(tr("A path of the level is open: close it first"));
        }
        if (!pTab->IsClean())
        {
            return fail(tr("An open path has unsaved changes: save or close it first"));
        }
        tabs.push_back(pTab);
    }
    LevelDocument* level = FindLevelDocument(mCurrentMod->LevelInfoFile(from));
    if (level && !level->IsClean())
    {
        return fail(tr("The level's values have unsaved changes: save or undo them first"));
    }
    if (mGameDoc && !mGameDoc->IsClean())
    {
        return fail(tr("The game config has unsaved changes: save or undo them first"));
    }
    const std::string fromName = from.toStdString();
    const std::string toName = to.toStdString();

    // 1. the folder (nothing else has changed yet: it can go back)
    if (level == mLevelShown && level)
    {
        ShowLevelDocument(nullptr);
    }
    if (level)
    {
        mLevelDocs.erase(QDir::cleanPath(mCurrentMod->LevelInfoFile(from)));
    }
    if (!QDir().rename(fromFolder, toFolder))
    {
        return fail(tr("The folder could not be renamed"));
    }
    const auto putBack = [&]()
    {
        QDir().rename(toFolder, fromFolder);
    };
    // 2. the closed path files that name it (the level's own are in the new folder now), as new text
    QSet<QString> open;
    for (EditorTab* pTab : tabs)
    {
        open.insert(QDir::cleanPath(pTab->GetJsonFileName()));
    }
    std::vector<std::pair<QString, std::string>> writes;
    for (const QString& file : ModLevels::PathFiles(mCurrentMod->mDirectory))
    {
        if (open.contains(QDir::cleanPath(file)))
        {
            continue;
        }
        QFile f(file);
        if (!f.open(QIODevice::ReadOnly))
        {
            continue;
        }
        const QByteArray data = f.readAll();
        f.close();
        if (!data.contains("\"" + from.toUtf8() + "\""))
        {
            continue;
        }
        nlohmann::json j = nlohmann::json::parse(data.toStdString(), nullptr, false);
        if (!j.is_discarded() && ModLevels::RewriteLevel(j, fromName, toName) > 0)
        {
            writes.push_back({file, j.dump(4) + (data.endsWith('\n') ? "\n" : "")});
        }
    }
    // 3. the game config: an undo step of its document, saved with the files
    EnsureGameDocument();
    bool configEdited = false;
    if (mGameDoc && mGameDoc->CountLevel(fromName) > 0)
    {
        configEdited = mGameDoc->RenameLevel(fromName, toName);
    }
    std::unique_ptr<GameConfigDocument::Prepared> prepared;
    if (mGameDoc && configEdited)
    {
        prepared = mGameDoc->PrepareSave(writes);
        if (!prepared)
        {
            mGameDoc->Undo().undo();
            putBack();
            return fail(tr("The files could not be written: nothing was changed"));
        }
    }
    else
    {
        // no config change: the files are written as temporary files and put in place together
        std::size_t written = 0;
        for (; written < writes.size(); ++written)
        {
            if (!RecoveryStore::WriteTemporary(writes[written].first, writes[written].second))
            {
                break;
            }
        }
        if (written < writes.size())
        {
            for (std::size_t i = 0; i <= written && i < writes.size(); ++i)
            {
                QFile::remove(writes[i].first + ".tmp");
            }
            putBack();
            return fail(tr("The files could not be written: nothing was changed"));
        }
    }
    // 4. the open paths of other levels that name it: changed (one undo step each) and saved
    const bool wasSaving = mSavingTogether;
    mSavingTogether = true;
    bool ok = true;
    std::vector<EditorTab*> changedTabs;
    for (EditorTab* pTab : tabs)
    {
        if (RenameLevelInTab(pTab, fromName, toName) > 0)
        {
            changedTabs.push_back(pTab);
            ok = pTab->Save() && ok;
        }
    }
    mSavingTogether = wasSaving;
    if (!ok)
    {
        if (prepared)
        {
            prepared->Cancel();
            mGameDoc->Undo().undo();
        }
        else
        {
            for (const auto& w : writes)
            {
                QFile::remove(w.first + ".tmp");
            }
        }
        putBack();
        return fail(tr("An open path could not be saved: nothing was changed (the open paths show the new name; undo it)"));
    }
    // 5. put everything in place
    bool committed = true;
    if (prepared)
    {
        committed = prepared->Commit();
    }
    else
    {
        for (const auto& w : writes)
        {
            committed = RecoveryStore::CommitTemporary(w.first) && committed;
        }
    }
    RefreshLevelRoots();
    mModTree->SetMod(mCurrentMod.get());
    if (mGamePanel)
    {
        mGamePanel->RefreshLevels();
    }
    if (!committed)
    {
        return fail(tr("Some files could not be put in place"));
    }
    statusBar()->showMessage(tr("Renamed level %1 to %2 (%n file(s) and the game config changed)", nullptr, static_cast<int>(writes.size()) + (configEdited ? 1 : 0)).arg(from, to), 8000);
    return true;
}

LevelList& EditorMainWindow::Levels(GameType game)
{
    if (!mLevelListAe)
    {
        mLevelListAe = std::make_unique<LevelList>(mFileSystem);
        mLevelListAo = std::make_unique<LevelList>(mFileSystem);
        RefreshLevelRoots();
    }
    return game == GameType::eAe ? *mLevelListAe : *mLevelListAo;
}

GameConfigRows::StartFacts EditorMainWindow::StartFactsFor(const std::string& level, int path, int camera)
{
    GameConfigRows::StartFacts facts;
    if (!mCurrentMod)
    {
        return facts;
    }
    const GameType game = mCurrentMod->mTargetGame;
    std::string folder = level;
    for (const auto& entry : Levels(game).Entries())
    {
        if (entry.mName == level && !entry.mFilesIn.empty())
        {
            folder = entry.mFilesIn;
        }
    }
    const QString rel = QStringLiteral("levels/%1/%2/path.json").arg(QString::fromStdString(folder)).arg(path);
    QString file;
    for (const QString& root : SpriteDataLocator::FindRoots(game == GameType::eAe, mCurrentMod->mDirectory, mGameDataDir))
    {
        if (QFileInfo(root + "/" + rel).isFile())
        {
            file = root + "/" + rel;
            break; // (the mod's first, then the game's)
        }
    }
    if (file.isEmpty())
    {
        return facts; // not known: no warning about the camera
    }
    const QFileInfo info(file);
    StartFileFacts& cached = mStartFileFacts[file];
    if (cached.mTime != info.lastModified().toMSecsSinceEpoch() || cached.mSize != info.size() || cached.mCameras.empty())
    {
        cached = StartFileFacts();
        cached.mTime = info.lastModified().toMSecsSinceEpoch();
        cached.mSize = info.size();
        QFile f(file);
        if (f.open(QIODevice::ReadOnly))
        {
            const nlohmann::json j = nlohmann::json::parse(f.readAll().toStdString(), nullptr, false);
            if (j.is_object() && j.contains("map") && j["map"].contains("cameras"))
            {
                const int xSize = std::max(1, j["map"].value("x_size", 1));
                for (const auto& cam : j["map"]["cameras"])
                {
                    bool cp = false;
                    bool sc = false;
                    for (const auto& o : cam.value("map_objects", nlohmann::json::array()))
                    {
                        const std::string t = o.value("tlv_type", std::string());
                        cp = cp || t == "continue_point";
                        sc = sc || t == "start_controller";
                    }
                    cached.mCameras[cam.value("y", 0) * xSize + cam.value("x", 0) + 1] = {cp, sc};
                }
            }
        }
    }
    facts.mKnown = !cached.mCameras.empty();
    const auto it = cached.mCameras.find(camera);
    facts.mHasCamera = it != cached.mCameras.end();
    if (facts.mHasCamera)
    {
        facts.mHasContinuePoint = it->second.first;
        facts.mHasStartController = it->second.second;
    }
    return facts;
}

void EditorMainWindow::RefreshLevelRoots()
{
    if (!mLevelListAe)
    {
        return;
    }
    // The game's own data root (relive_data/<game>) and the open mod's folder
    const QString modDir = mCurrentMod ? mCurrentMod->mDirectory : QString();
    for (const GameType game : {GameType::eAe, GameType::eAo})
    {
        QString dataRoot;
        for (const QString& root : SpriteDataLocator::FindRoots(game == GameType::eAe, QString(), mGameDataDir))
        {
            if (root.endsWith(game == GameType::eAe ? "/ae" : "/ao"))
            {
                dataRoot = root;
                break;
            }
        }
        // (a mod's levels only show for the game the mod is for)
        const bool modIsThisGame = mCurrentMod && mCurrentMod->mTargetGame == game;
        (game == GameType::eAe ? *mLevelListAe : *mLevelListAo).SetRoots(dataRoot, modIsThisGame ? modDir : QString());
        (game == GameType::eAe ? *mLevelListAe : *mLevelListAo).Invalidate();
    }
}

QString EditorMainWindow::GameLevelInfoFile(const QString& level) const
{
    if (!mCurrentMod)
    {
        return QString();
    }
    for (const QString& root : SpriteDataLocator::FindRoots(mCurrentMod->mTargetGame == GameType::eAe, QString(), mGameDataDir))
    {
        const QString file = root + "/levels/" + level + "/level_info.json";
        if (QFileInfo::exists(file))
        {
            return file;
        }
    }
    return QString();
}

std::string EditorMainWindow::GameConfigBaseText() const
{
    // The game's own game_config.json (the first data root that has one): what the mod's file is laid over (GameConfigMerge)
    if (!mCurrentMod)
    {
        return std::string();
    }
    const bool isAe = mCurrentMod->mTargetGame == GameType::eAe;
    for (const QString& root : SpriteDataLocator::FindRoots(isAe, QString(), mGameDataDir))
    {
        QFile f(root + "/game_config.json");
        if (f.open(QIODevice::ReadOnly))
        {
            return f.readAll().toStdString();
        }
    }
    return std::string();
}

void EditorMainWindow::EnsureGameDocument()
{
    if (!mCurrentMod || mGameDoc)
    {
        return;
    }
    const std::string base = GameConfigBaseText();
    mGameDoc = std::make_unique<GameConfigDocument>(mCurrentMod->mDirectory + "/game_config.json", base, std::string(), mRecovery);
    mGameDoc->SetBase(base);
    mGameDoc->SetPathRenamer([this](const std::vector<std::pair<std::string, std::string>>& renames, std::vector<std::pair<QString, std::string>>& writes)
        {
            return CollectClosedPathRenames(renames, writes);
        });
    connect(mGameDoc.get(), &GameConfigDocument::Changed, this, [this]()
        {
            GameDocumentChanged();
        });
    mGamePanel->SetDocument(mGameDoc.get());
    mGameHistory->setStack(&mGameDoc->Undo());
}

void EditorMainWindow::GameDocumentChanged()
{
    if (mModTree && mGameDoc)
    {
        mModTree->SetGameDirty(!mGameDoc->IsClean());
    }
    if (mGameDoc)
    {
        SetPanelTitle(mGameDock, mGameDoc->IsClean() ? tr("Game") : tr("Game*"));
        // an edit, an undo, a redo or a save: the open paths of the mod follow the renames
        for (int i = 0; i < m_ui->tabWidget->count(); i++)
        {
            if (EditorTab* pReconcile = PathTabAt(i))
            {
                ReconcileTabNames(pReconcile);
            }
        }
    }
    UpdateWindowTitle();
}

void EditorMainWindow::ShowGame()
{
    EnsureGameDocument();
    if (!mGameDoc)
    {
        return;
    }
    mGameDoc->ReloadIfClean();
    mGameNote->setText(mGameDoc->IsInherited() ? tr("This mod has no game_config.json of its own yet: the game's sections are inherited. Override a page to change it; saving writes only the mod's own sections.")
                                               : tr("The game config of this mod (game_config.json: only its own sections; the rest is the game's): saved with Save while this panel is current."));
    SetPanelTitle(mGameDock, mGameDoc->IsClean() ? tr("Game") : tr("Game*"));
    SetPanelShown(mGameDock, true);
    SetGameIsCurrent(true);
}

void EditorMainWindow::ShowGamePage(int page)
{
    mGamePanel->ShowPage(page);
}

void EditorMainWindow::HideGame()
{
    SetPanelShown(mGameDock, false);
    SetGameIsCurrent(false);
}

QStringList EditorMainWindow::ModPathFiles() const
{
    QStringList files;
    if (!mCurrentMod)
    {
        return files;
    }
    for (const QString& level : mCurrentMod->DiscoverLevels())
    {
        for (int id : mCurrentMod->DiscoverPathIds(level))
        {
            files << mCurrentMod->PathJsonFile(level, id);
        }
    }
    return files;
}

int EditorMainWindow::GlobalSwitchUsagesInPaths(const std::string& name, std::vector<QString>* where) const
{
    int count = 0;
    QSet<QString> open;
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        auto* pTab = PathTabAt(i);
        if (!pTab)
        {
            continue;
        }
        open.insert(QDir::cleanPath(pTab->GetJsonFileName()));
        int inTab = 0;
        for (const auto& camera : pTab->GetModel().GetCameras())
        {
            for (const auto& object : camera->mMapObjects)
            {
                for (const ReflectedInt& field : ReflectedFields::Of(*object).mInts)
                {
                    inTab += field.GlobalName() == name ? 1 : 0;
                }
            }
        }
        if (inTab > 0)
        {
            count += inTab;
            if (where)
            {
                where->push_back(tr("%1 (open): %2").arg(QFileInfo(pTab->GetJsonFileName()).dir().dirName()).arg(inTab));
            }
        }
    }
    const QByteArray needle = "\"" + QByteArray::fromStdString(name) + "\"";
    for (const QString& file : ModPathFiles())
    {
        if (open.contains(QDir::cleanPath(file)))
        {
            continue;
        }
        QFile f(file);
        if (!f.open(QIODevice::ReadOnly))
        {
            continue;
        }
        const QByteArray data = f.readAll();
        int n = 0;
        for (int at = data.indexOf(needle); at >= 0; at = data.indexOf(needle, at + 1))
        {
            ++n;
        }
        if (n > 0)
        {
            count += n;
            if (where)
            {
                where->push_back(tr("%1: %2").arg(QFileInfo(file).dir().path().section('/', -2)).arg(n));
            }
        }
    }
    return count;
}

void EditorMainWindow::ReconcileTabNames(EditorTab* pTab)
{
    if (!mGameDoc || !IsInOpenMod(pTab->GetJsonFileName()))
    {
        return;
    }
    const GameConfigDocument::Renames pending = GameConfigDocument::Difference(pTab->GlobalNamesGiven(), mGameDoc->CurrentNames());
    if (pending.empty())
    {
        return;
    }
    std::map<std::string, std::string> map;
    for (const auto& [from, to] : pending)
    {
        map[from] = to;
    }
    std::vector<MapObjectBase*> objects;
    for (const auto& camera : pTab->GetModel().GetCameras())
    {
        for (const auto& object : camera->mMapObjects)
        {
            for (const ReflectedInt& field : ReflectedFields::Of(*object).mInts)
            {
                if (map.count(field.GlobalName()))
                {
                    objects.push_back(object.get());
                    break;
                }
            }
        }
    }
    if (!objects.empty())
    {
        PendingEdit edit = pTab->BeginEdit("Rename global switches");
        for (MapObjectBase* object : objects)
        {
            pTab->GetModel().EditObject(object, [&](MapObjectBase& edited)
                {
                    for (const ReflectedInt& field : ReflectedFields::Of(edited).mInts)
                    {
                        const auto it = map.find(field.GlobalName());
                        if (it != map.end())
                        {
                            field.SetGlobalName(it->second);
                        }
                    }
                });
        }
        pTab->CommitEdit(edit, pTab->GetScene().SelectedHandles());
    }
    pTab->SetGlobalNamesGiven(mGameDoc->CurrentNames());
}

bool EditorMainWindow::CollectClosedPathRenames(const std::vector<std::pair<std::string, std::string>>& renames, std::vector<std::pair<QString, std::string>>& writes)
{
    QSet<QString> open;
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        if (EditorTab* pOpen = PathTabAt(i))
        {
            open.insert(QDir::cleanPath(pOpen->GetJsonFileName()));
        }
    }
    for (const QString& file : ModPathFiles())
    {
        if (open.contains(QDir::cleanPath(file)))
        {
            continue; // an open path was changed in its tab: it is written when the tab is saved
        }
        QFile f(file);
        if (!f.open(QIODevice::ReadOnly))
        {
            continue;
        }
        QByteArray data = f.readAll();
        f.close();
        bool changed = false;
        // All at once (a swap is possible): each old name becomes a token first, then the token its new name
        for (std::size_t i = 0; i < renames.size(); ++i)
        {
            const QByteArray oldText = "\"" + QByteArray::fromStdString(renames[i].first) + "\"";
            if (data.contains(oldText))
            {
                data.replace(oldText, "\"\x01" + QByteArray::number(static_cast<qulonglong>(i)) + "\x01\"");
                changed = true;
            }
        }
        for (std::size_t i = 0; i < renames.size(); ++i)
        {
            data.replace("\"\x01" + QByteArray::number(static_cast<qulonglong>(i)) + "\x01\"", "\"" + QByteArray::fromStdString(renames[i].second) + "\"");
        }
        if (changed)
        {
            writes.push_back({file, data.toStdString()});
        }
    }
    return true;
}

// The names the paths of the mod that are open have been given differ from the names their files have
static bool TabNeedsRenames(const GameConfigDocument& doc, const EditorTab& tab)
{
    return !GameConfigDocument::Difference(doc.SavedNames(), tab.GlobalNamesGiven()).empty();
}

bool EditorMainWindow::SaveTogether(EditorTab* self, const std::function<bool()>& saveSelf)
{
    if (!mGameDoc)
    {
        return saveSelf ? saveSelf() : true;
    }
    // One operation: the game config and the closed paths are written as temporary files first; then the path (and every other open path of the mod that the renames changed) is saved; then the
    // temporary files are put in place. If any step fails the temporary files go and the game config is as it was.
    const bool wasSaving = mSavingTogether;
    mSavingTogether = true;
    std::unique_ptr<GameConfigDocument::Prepared> prepared = mGameDoc->PrepareSave();
    bool ok = prepared != nullptr;
    int tabs = 0;
    if (ok && saveSelf)
    {
        ok = saveSelf();
        ++tabs;
    }
    for (int i = 0; ok && i < m_ui->tabWidget->count(); i++)
    {
        auto* pTab = PathTabAt(i);
        if (!pTab)
        {
            continue;
        }
        if (pTab != self && IsInOpenMod(pTab->GetJsonFileName()) && TabNeedsRenames(*mGameDoc, *pTab))
        {
            ok = pTab->Save();
            ++tabs;
        }
    }
    if (ok)
    {
        ok = prepared->Commit();
    }
    else if (prepared)
    {
        prepared->Cancel();
    }
    mSavingTogether = wasSaving;
    if (ok && tabs > 0)
    {
        statusBar()->showMessage(tr("Saved the game config together with %n path(s): the switches that were renamed have the same names in both", nullptr, tabs), 8000);
    }
    return ok;
}

bool EditorMainWindow::SaveGame()
{
    return SaveTogether(nullptr, nullptr);
}

void EditorMainWindow::ShowLevelDocument(LevelDocument* pLevel)
{
    mLevelShown = pLevel;
    mLevelProperties->ShowLevel(pLevel);
    RefreshLevelColours();
    mLevelHistory->setStack(pLevel ? &pLevel->Undo() : nullptr);
    if (pLevel)
    {
        UpdateLevelNote(pLevel);
        SetPanelTitle(mLevelDock, pLevel->IsClean() ? tr("Level %1").arg(pLevel->LevelName()) : tr("Level %1*").arg(pLevel->LevelName()));
        SetPanelShown(mLevelDock, true);
    }
    SetLevelIsCurrent(pLevel != nullptr);
    UpdateWindowTitle();
}

void EditorMainWindow::ShowLevel(const QString& levelDir)
{
    if (!mCurrentMod)
    {
        return;
    }
    const QString file = mCurrentMod->LevelInfoFile(levelDir);
    LevelDocument* pLevel = EnsureLevelDocument(file, levelDir, std::string());
    pLevel->ReloadIfClean();
    ShowLevelDocument(pLevel);
}

void EditorMainWindow::ShowLevelOfCurrentTab()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (!pTab)
    {
        return;
    }
    const QString info = LevelInfoFileOf(pTab);
    if (LevelDocument* existing = FindLevelDocument(info))
    {
        existing->ReloadIfClean();
        ShowLevelDocument(existing);
        return;
    }
    const std::string reason = IsInOpenMod(info) ? std::string() : (mCurrentMod ? "this path is not in a level of the open mod: the base game's data is never written" : "no mod is open: the base game's data is never written");
    ShowLevelDocument(EnsureLevelDocument(info, QFileInfo(info).dir().dirName(), reason));
}

bool EditorMainWindow::AnyLevelDirty() const
{
    if (mGameDoc && !mGameDoc->IsClean())
    {
        return true;
    }
    for (const auto& [key, doc] : mLevelDocs)
    {
        if (!doc->IsClean())
        {
            return true;
        }
    }
    return false;
}

bool EditorMainWindow::ResolveUnsavedLevels()
{
    for (auto& [key, doc] : mLevelDocs)
    {
        if (doc->IsClean())
        {
            continue;
        }
        QMessageBox box(this);
        box.setText(tr("The values of level %1 have unsaved changes.").arg(doc->LevelName()));
        box.setInformativeText(tr("Do you want to save them (to its level_info.json)?"));
        box.setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        box.setDefaultButton(QMessageBox::Save);
        const int ret = Dialogs::ExecBox(box);
        if (ret == QMessageBox::Cancel)
        {
            return false;
        }
        if (ret == QMessageBox::Save && !doc->Save())
        {
            Dialogs::Critical(this, tr("Error"), tr("Could not write %1").arg(doc->FileName()));
            return false;
        }
    }
    if (mGameDoc && !mGameDoc->IsClean())
    {
        QMessageBox box(this);
        box.setText(tr("The game config of the mod has unsaved changes."));
        box.setInformativeText(tr("Do you want to save it (to its game_config.json)?"));
        box.setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        box.setDefaultButton(QMessageBox::Save);
        const int ret = Dialogs::ExecBox(box);
        if (ret == QMessageBox::Cancel)
        {
            return false;
        }
        if (ret == QMessageBox::Save && !SaveGame())
        {
            Dialogs::Critical(this, tr("Error"), tr("Could not write %1").arg(mGameDoc->FileName()));
            return false;
        }
    }
    return true;
}


// ---- Links and exits ----

void EditorMainWindow::ApplyLinkOptions(EditorTab* tab)
{
    tab->Links()->SetMode(mLinkMode == 0 ? LinkOverlay::Mode::Off : (mLinkMode == 2 ? LinkOverlay::Mode::All : LinkOverlay::Mode::Selection));
    tab->Switches()->setVisible(mShowSwitchesPanel);
}

void EditorMainWindow::SetLinkMode(int mode)
{
    mLinkMode = mode;
    m_Settings.setValue("links/mode", mode);
    {
        const QSignalBlocker b1(mShowLinksAction), b2(mShowAllLinksAction);
        mShowLinksAction->setChecked(mode != 0);
        mShowAllLinksAction->setChecked(mode == 2);
    }
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        if (EditorTab* pLinkTab = PathTabAt(i))
        {
            ApplyLinkOptions(pLinkTab);
        }
    }
}

// Where the path file of a level and path is: the open mod's, else beside the path this tab shows (its levels folder), else the game data
std::string EditorMainWindow::FindPathFileFor(const EditorTab* tab, const std::string& level, int path, bool& fromMod) const
{
    // A level whose files are in another level's folder (an AE ender level, or a mod level that says files_in) has its paths there
    std::string folder = level;
    for (const auto& entry : const_cast<EditorMainWindow*>(this)->Levels(tab->GetModel().Game()).Entries())
    {
        if (entry.mName == level && !entry.mFilesIn.empty())
        {
            folder = entry.mFilesIn;
        }
    }
    const QString rel = QStringLiteral("levels/%1/%2/path.json").arg(QString::fromStdString(folder)).arg(path);
    fromMod = false;
    if (mCurrentMod)
    {
        const QString f = mCurrentMod->mDirectory + QLatin1Char('/') + rel;
        if (QFileInfo(f).isFile())
        {
            fromMod = true;
            return f.toStdString();
        }
    }
    // beside the tab's own: <levels>/<level>/<path>/path.json from <levels>/<l>/<p>/
    {
        const QString own = tab->property("sourceFile").toString().isEmpty() ? tab->GetPathDirectory() : QFileInfo(tab->property("sourceFile").toString()).absolutePath();
        const QString f = QDir::cleanPath(own + QStringLiteral("/../../../") + rel);
        if (QFileInfo(f).isFile())
        {
            fromMod = IsInOpenMod(f);
            return f.toStdString();
        }
    }
    const QString game = tab->GetModel().Game() == GameType::eAo ? QStringLiteral("ao") : QStringLiteral("ae");
    for (const QString& root : {mGameDataDir, QCoreApplication::applicationDirPath(), QDir::currentPath()})
    {
        if (root.isEmpty())
        {
            continue;
        }
        const QString f = QDir::cleanPath(root + QStringLiteral("/relive_data/") + game + QLatin1Char('/') + rel);
        if (QFileInfo(f).isFile())
        {
            return f.toStdString();
        }
    }
    return std::string();
}

EditorMainWindow::Place EditorMainWindow::CurrentPlace() const
{
    Place p;
    EditorTab* tab = getActiveTab(m_ui->tabWidget);
    if (!tab)
    {
        return p;
    }
    p.mFile = tab->property("sourceFile").toString().isEmpty() ? tab->GetJsonFileName() : tab->property("sourceFile").toString();
    for (const SelectionHandle& h : tab->GetSelection().Handles())
    {
        if (h.mObject)
        {
            p.mHasObject = true;
            p.mTlv = ReflectedFields::Of(*h.mObject).mTlv;
            p.mX = h.mObject->XPos();
            p.mY = h.mObject->YPos();
            break;
        }
    }
    return p;
}

EditorTab* EditorMainWindow::OpenTargetFile(const QString& file, bool fromMod, const std::string& level, int path)
{
    // Already open (as the file, or as the copy of base data made before)?
    const QString copyName = QStringLiteral("%1 p%2 (game data copy).json").arg(QString::fromStdString(level)).arg(path);
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        auto* t = PathTabAt(i);
        if (!t)
        {
            continue;
        }
        if (t->GetJsonFileName().compare(file, Qt::CaseInsensitive) == 0 || t->property("sourceFile").toString() == file)
        {
            m_ui->tabWidget->setCurrentIndex(i);
            return t;
        }
    }
    const bool isGameData = !fromMod && file.contains(QStringLiteral("/relive_data/")) && !file.contains(QStringLiteral("/relive_data/mods/"));
    if (!isGameData)
    {
        return (mCurrentMod ? onOpenPath(file) : OpenPathFile(file)) ? getActiveTab(m_ui->tabWidget) : nullptr;
    }
    // The game's own data is never opened for saving over: a copy that is saved with Save As (its pictures are read from where they are)
    try
    {
        auto model = std::make_unique<Model>();
        model->LoadJsonFromFile(file.toStdString());
        TabRecovery recovery;
        recovery.mImageDirectory = QFileInfo(file).absolutePath();
        EditorTab* t = AddModelTab(std::move(model), copyName, true, recovery);
        t->setProperty("sourceFile", file);
        t->SetGameDataCopy(true);
        return t;
    }
    catch (const std::exception&)
    {
        return nullptr;
    }
}

void EditorMainWindow::ShowPlace(const Place& place)
{
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        auto* t = PathTabAt(i);
        if (!t)
        {
            continue;
        }
        const QString key = t->property("sourceFile").toString().isEmpty() ? t->GetJsonFileName() : t->property("sourceFile").toString();
        if (key.compare(place.mFile, Qt::CaseInsensitive) == 0)
        {
            m_ui->tabWidget->setCurrentIndex(i);
            if (place.mHasObject)
            {
                t->SelectObjectAt(place.mTlv, place.mX, place.mY);
            }
            return;
        }
    }
    // The tab was closed: open it again
    if ((mCurrentMod ? onOpenPath(place.mFile) : OpenPathFile(place.mFile)))
    {
        if (EditorTab* t = getActiveTab(m_ui->tabWidget); t && place.mHasObject)
        {
            t->SelectObjectAt(place.mTlv, place.mX, place.mY);
        }
    }
}

bool EditorMainWindow::GoToTargetOf(EditorTab* tab, MapObjectBase* object, int index)
{
    const std::vector<ExitTarget> targets = LinkTargets::Of(*object);
    if (index < 0 || index >= static_cast<int>(targets.size()))
    {
        statusBar()->showMessage(tr("This object has no exit to go to"), 4000);
        return false;
    }
    const ExitTarget& target = targets[static_cast<size_t>(index)];
    if (target.mHasPoint)
    {
        tab->CenterViewOn(QPointF(target.mX, target.mY));
        statusBar()->showMessage(tr("The well throws Abe to (%1, %2) of this path").arg(target.mX).arg(target.mY), 4000);
        return true;
    }
    const ResolvedTarget resolved = tab->Links()->Resolver().Resolve(target, tab->GetModel());
    if (resolved.mResult != ResolvedTarget::Result::Found)
    {
        statusBar()->showMessage(QString::fromStdString(resolved.mMessage.empty() ? std::string("This exit has no target") : resolved.mMessage), 8000);
        tab->Links()->Invalidate();
        return false;
    }
    // Remember where we were (with what is selected there) and then go
    const Place before = CurrentPlace();
    if (mNavPos < 0)
    {
        mNav.push_back(before);
        mNavPos = 0;
    }
    else
    {
        mNav[static_cast<size_t>(mNavPos)] = before;
        mNav.resize(static_cast<size_t>(mNavPos) + 1);
    }
    EditorTab* dest = tab;
    if (!resolved.mSamePath)
    {
        const std::string level = target.mLevel.empty() ? tab->GetModel().LevelName() : target.mLevel;
        const int path = target.mPath < 0 ? tab->GetModel().GetPathId() : target.mPath;
        dest = OpenTargetFile(QString::fromStdString(resolved.mFile), resolved.mFromMod, level, path);
        if (!dest)
        {
            statusBar()->showMessage(tr("Could not open %1").arg(QString::fromStdString(resolved.mFile)), 8000);
            return false;
        }
    }
    m_ui->tabWidget->setCurrentWidget(dest);
    SetLevelIsCurrent(false);
    if (resolved.mHasObject)
    {
        dest->SelectObjectAt(resolved.mObjectTlv, resolved.mObjectX, resolved.mObjectY);
    }
    else
    {
        const Model& m = dest->GetModel();
        dest->CenterViewOn(QPointF((resolved.mCameraX + 0.5) * m.CameraGridWidth(), (resolved.mCameraY + 0.5) * m.CameraGridHeight()));
    }
    mNav.push_back(CurrentPlace());
    mNavPos = static_cast<int>(mNav.size()) - 1;
    return true;
}

bool EditorMainWindow::FindLeadsHere(EditorTab* tab, MapObjectBase* object)
{
    QStringList roots;
    const QString own = tab->property("sourceFile").toString().isEmpty() ? tab->GetPathDirectory() : QFileInfo(tab->property("sourceFile").toString()).absolutePath();
    roots << QDir::cleanPath(own + QStringLiteral("/../.."));
    const QString game = tab->GetModel().Game() == GameType::eAo ? QStringLiteral("ao") : QStringLiteral("ae");
    for (const QString& root : {mGameDataDir, QCoreApplication::applicationDirPath(), QDir::currentPath()})
    {
        if (!root.isEmpty() && QFileInfo(root + QStringLiteral("/relive_data/") + game + QStringLiteral("/levels")).isDir())
        {
            roots << root + QStringLiteral("/relive_data/") + game + QStringLiteral("/levels");
        }
    }
    return tab->LeadsHere()->Find(object, roots, mCurrentMod ? mCurrentMod->mDirectory + QStringLiteral("/levels") : QString());
}

bool EditorMainWindow::FollowLead(EditorTab* tab, const LeadSource& source)
{
    const Place before = CurrentPlace();
    if (mNavPos < 0)
    {
        mNav.push_back(before);
        mNavPos = 0;
    }
    else
    {
        mNav[static_cast<size_t>(mNavPos)] = before;
        mNav.resize(static_cast<size_t>(mNavPos) + 1);
    }
    EditorTab* dest = OpenTargetFile(source.mFile, source.mFromMod, source.mLevel, source.mPath);
    if (!dest)
    {
        statusBar()->showMessage(tr("Could not open %1").arg(source.mFile), 8000);
        return false;
    }
    (void)tab;
    m_ui->tabWidget->setCurrentWidget(dest);
    SetLevelIsCurrent(false);
    dest->SelectObjectAt(source.mTlv, source.mX, source.mY);
    mNav.push_back(CurrentPlace());
    mNavPos = static_cast<int>(mNav.size()) - 1;
    return true;
}

bool EditorMainWindow::GoBack()
{
    if (mNavPos <= 0)
    {
        statusBar()->showMessage(tr("There is no earlier place"), 3000);
        return false;
    }
    mNav[static_cast<size_t>(mNavPos)] = CurrentPlace();
    --mNavPos;
    ShowPlace(mNav[static_cast<size_t>(mNavPos)]);
    return true;
}

bool EditorMainWindow::GoForward()
{
    if (mNavPos < 0 || mNavPos + 1 >= static_cast<int>(mNav.size()))
    {
        statusBar()->showMessage(tr("There is no later place"), 3000);
        return false;
    }
    mNav[static_cast<size_t>(mNavPos)] = CurrentPlace();
    ++mNavPos;
    ShowPlace(mNav[static_cast<size_t>(mNavPos)]);
    return true;
}


// ---- Recent mods and paths ----

QStringList EditorMainWindow::RecentList(const QString& kind) const
{
    return m_Settings.value("recent/" + kind).toStringList();
}

void EditorMainWindow::AddRecent(const QString& kind, const QString& path)
{
    const QString clean = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
    QStringList list = RecentList(kind);
    list.removeAll(clean);
    list.prepend(clean);
    while (list.size() > 10)
    {
        list.removeLast();
    }
    m_Settings.setValue("recent/" + kind, list);
    m_Settings.sync();
    RebuildRecentMenus();
}

void EditorMainWindow::ClearRecent(const QString& kind)
{
    m_Settings.remove("recent/" + kind);
    RebuildRecentMenus();
}

static bool RecentExists(const QString& kind, const QString& path)
{
    return kind == QLatin1String("mods") ? QFileInfo(path + QStringLiteral("/modinfo.json")).isFile() : QFileInfo(path).isFile() && !EditorMainWindow::EnclosingModDir(path).isEmpty();
}

void EditorMainWindow::RebuildRecentMenus()
{
    if (!mRecentModsMenu || !mWelcomeMods)
    {
        return; // the window is still being built (a last mod is reopened before the menus exist; they are filled when they are made)
    }
    const auto fill = [this](QMenu* menu, const QString& kind)
    {
        menu->clear();
        const QStringList list = RecentList(kind);
        int i = 0;
        for (const QString& path : list)
        {
            const bool exists = RecentExists(kind, path);
            QString text = path;
            text.replace(QLatin1Char('&'), QStringLiteral("&&"));
            QAction* a = menu->addAction(text);
            a->setObjectName(QString("actionRecent_%1_%2_%3").arg(kind).arg(menu->objectName()).arg(i++));
            a->setEnabled(exists);
            a->setToolTip(exists ? path : tr("%1 (no longer there)").arg(path));
            a->setStatusTip(path);
            a->setData(path);
            connect(a, &QAction::triggered, this, [this, kind, path]()
                {
                    if (kind == QLatin1String("mods"))
                    {
                        OpenModDirectory(path);
                    }
                    else
                    {
                        onOpenPath(path);
                    }
                });
        }
        if (list.isEmpty())
        {
            menu->addAction(tr("(nothing yet)"))->setEnabled(false);
        }
        else
        {
            menu->addSeparator();
            QAction* clear = menu->addAction(tr("Clear"));
            clear->setObjectName(QString("actionClearRecent_%1_%2").arg(kind, menu->objectName()));
            connect(clear, &QAction::triggered, this, [this, kind]()
                {
                    ClearRecent(kind);
                });
        }
        // the menus are the full paths: a long menu is as wide as the longest
        menu->setToolTipsVisible(true);
    };
    fill(mRecentModsMenu, QStringLiteral("mods"));
    const auto fillList = [&](QListWidget* list, const QString& kind)
    {
        list->clear();
        for (const QString& path : RecentList(kind))
        {
            if (kind == QLatin1String("paths") && EnclosingModDir(path).isEmpty())
            {
                continue; // (an entry of an older session whose path lies in no mod: not offered; the file is untouched)
            }
            auto* item = new QListWidgetItem(path, list);
            item->setData(Qt::UserRole, path);
            const bool exists = RecentExists(kind, path);
            item->setToolTip(exists ? path : tr("%1 (no longer there)").arg(path));
            if (!exists)
            {
                item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
            }
        }
    };
    fillList(mWelcomeMods, QStringLiteral("mods"));
    fillList(mWelcomePaths, QStringLiteral("paths"));
}

bool EditorMainWindow::OpenModDirectory(const QString& dir)
{
    auto mod = ExecASync<std::unique_ptr<EditorMod>>("Loading mod...", [&]() { return EditorMod::LoadFromDirectory(dir); });
    if (!mod)
    {
        Dialogs::Critical(this, tr("Error"), tr("That folder doesn't contain a modinfo.json."));
        return false;
    }
    return SwitchToMod(std::move(mod));
}

bool EditorMainWindow::CloseAllTabs()
{
    while (m_ui->tabWidget->count() > 0)
    {
        const int countBefore = m_ui->tabWidget->count();
        onCloseTab(0);
        if (m_ui->tabWidget->count() == countBefore)
        {
            // The user cancelled an unsaved-changes prompt - stop here and leave the rest open.
            return false;
        }
    }
    return true;
}

bool EditorMainWindow::SwitchToMod(std::unique_ptr<EditorMod> pMod)
{
    if (!CloseAllTabs() || !ResolveUnsavedLevels())
    {
        return false;
    }
    // The level documents belong to the mod that closes (an unsaved one was resolved above)
    ShowLevelDocument(nullptr);
    mLevelDocs.clear();
    SetPanelShown(mLevelDock, false);
    // The game node's document belongs to the mod that closes (an unsaved one was resolved above)
    mGamePanel->SetDocument(nullptr);
    mGameHistory->setStack(nullptr);
    mGameDoc.reset();
    SetGameIsCurrent(false);
    SetPanelShown(mGameDock, false);

    mCurrentMod = std::move(pMod);
    mSprites->SetLocation(mCurrentMod ? mCurrentMod->mDirectory : QString(), mGameDataDir);
    RefreshLevelRoots();
    mModTree->SetMod(mCurrentMod.get());
    EnsureGameDocument();
    // The tree has nothing useful to show (and nothing to right-click - New Level/New Path both
    // require a mod) until a mod is actually open - keep the dock hidden rather than showing an
    // empty, unusable tree.
    m_ui->modTreeDockWidget->setVisible(mCurrentMod != nullptr);
    m_ui->actionCloseMod->setEnabled(mCurrentMod != nullptr);
    UpdateWindowTitle();

    m_Settings.setValue("last_open_mod_dir", mCurrentMod ? mCurrentMod->mDirectory : QString());
    if (mCurrentMod)
    {
        AddRecent(QStringLiteral("mods"), mCurrentMod->mDirectory);
    }
    return true;
}

bool EditorMainWindow::CreateAndOpenNewPath(QString jsonFileName, s32 pathId, GameType game, u32 xSize, u32 ySize)
{
    // EditorTab::Save()/DoSave() just opens jsonFileName for writing - it doesn't create any
    // missing parent directories (matching QFile::open's own behavior), so the mod's
    // levels/<level>/<id>/ folder has to exist before the save below, or it silently fails.
    if (!Model::IsValidPathId(pathId))
    {
        return false;
    }
    QDir().mkpath(QFileInfo(jsonFileName).path());

    auto model = std::make_unique<Model>();
    model->CreateAsNewPath(pathId, game, xSize, ySize);

    EditorTab* view = AddModelTab(std::move(model), jsonFileName, false);
    return view->Save();
}

void EditorMainWindow::on_actionNewMod_triggered()
{
    NewModDialog dlg(this);
    if (Dialogs::Exec(dlg) == QDialog::Accepted)
    {
        SwitchToMod(dlg.TakeMod());
    }
}

void EditorMainWindow::on_actionOpenMod_triggered()
{
    const QString dir = Dialogs::ExistingDirectory(this, tr("Open mod"));
    if (dir.isEmpty())
    {
        return;
    }

    OpenModDirectory(dir);
}

EditorTab* EditorMainWindow::AddModelTab(std::unique_ptr<Model> model, QString fileName, bool isTempFile, const TabRecovery& tabRecovery)
{
    EditorTab* view = new EditorTab(m_ui->tabWidget, std::move(model), fileName, isTempFile, statusBar(), mSnapSettings, mImageStore, mRecovery, mSprites, tabRecovery);
    // The file has the names of the game config's last save: the tab is brought to what the game config says now (a rename not saved yet)
    if (mGameDoc)
    {
        view->SetGlobalNamesGiven(mGameDoc->SavedNames());
    }
    // A path of the mod saved while the game config has renames that are not saved: both are saved in the same operation
    view->SetSaveWrapper([this, view](const std::function<bool()>& save)
        {
            if (!mGameDoc || mSavingTogether || !IsInOpenMod(view->GetJsonFileName()) || mGameDoc->PendingPathRenames().empty() || !mGameDoc->ReadOnlyReason().empty())
            {
                return save();
            }
            return SaveTogether(view, save);
        });
    // What a level field's drop-down offers: the original 28 and the levels of the game's data and of the open mod
    view->SetLevelNames([this](GameType game)
        {
            return Levels(game).Names();
        });
    // What a switch field's drop-down offers: the global switches of the game node (none known without a mod)
    view->SetGlobalSwitchNames([this]() -> std::optional<std::vector<std::string>>
        {
            if (!mGameDoc)
            {
                return std::nullopt;
            }
            return mGameDoc->EffectiveSwitchNames();
        });

    connect(
        view, &EditorTab::CleanChanged,
        this, &EditorMainWindow::UpdateWindowTitle
    );
    connect(view, &EditorTab::PlayFromHereRequested, this, [this, view](QPointF scenePos, bool withPosition)
    {
        RunGameFrom(view, scenePos, withPosition);
    });
    connect(view, &EditorTab::GoToTargetRequested, this, [this, view](MapObjectBase* object, int index)
    {
        GoToTargetOf(view, object, index);
    });
    connect(view, &EditorTab::FindLeadsRequested, this, [this, view](MapObjectBase* object)
    {
        FindLeadsHere(view, object);
    });
    connect(view, &EditorTab::FollowLeadRequested, this, [this, view](const LeadSource& source)
    {
        FollowLead(view, source);
    });
    view->SetPathFinder([this, view](const std::string& level, int path, bool& fromMod)
    {
        return FindPathFileFor(view, level, path, fromMod);
    });
    ApplyLinkOptions(view);
    view->GetScene().SetForegroundMode(mForegroundMode);

    // Keeps actionAdd_collision visibly "depressed" for exactly as long as this tab's
    // click-to-place tool is active - covers every way placement can end (the second click,
    // Escape, the view losing focus, the mouse leaving it), not just re-clicking the button,
    // since all of them funnel through EditorGraphicsScene::CancelPlaceCollisionLine.
    connect(
        &view->GetScene(), &EditorGraphicsScene::PlacingCollisionLineChanged,
        this, [this](bool placing)
        { m_ui->actionAdd_collision->setChecked(placing); }
    );

    QFileInfo fileInfo(fileName);
    const int tabIdx = m_ui->tabWidget->addTab(view, fileInfo.fileName());
    m_ui->tabWidget->setTabToolTip(tabIdx, fileName);
    m_ui->tabWidget->setTabIcon(tabIdx, QIcon(":/icons/rsc/icons/Well.png"));
    m_ui->tabWidget->setCurrentIndex(tabIdx);

    m_ui->stackedWidget->setCurrentIndex(1);

    view->UpdateTabTitle(view->IsClean());
    setMenuActionsEnabled(true);

    // A no-op if fileName doesn't belong to the currently open mod (classic File > Open/New
    // Path, or no mod open at all) - see ModTreeWidget::NotifyTabOpened.
    mModTree->NotifyTabOpened(view, fileName);

    // The level's values: the level's document where the path is in a level of the open mod, else as read from the file
    if (IsInOpenMod(LevelInfoFileOf(view)))
    {
        EnsureLevelDocument(LevelInfoFileOf(view), QFileInfo(LevelInfoFileOf(view)).dir().dirName(), std::string());
    }
    PushLevelValuesTo(view);
    SetLevelIsCurrent(false);
    ReconcileTabNames(view);

    return view;
}

QString EditorMainWindow::EnclosingModDir(const QString& file)
{
    const QFileInfo info(file);
    if (info.fileName() != QLatin1String("path.json"))
    {
        return QString();
    }
    QDir dir = info.absoluteDir(); // <n>
    if (!dir.cdUp() || !dir.cdUp() || dir.dirName() != QLatin1String("levels") || !dir.cdUp())
    {
        return QString();
    }
    return QFileInfo(dir.filePath(QStringLiteral("modinfo.json"))).isFile() ? QDir::cleanPath(dir.absolutePath()) : QString();
}

bool EditorMainWindow::onOpenPath(QString fullFileName)
{
    const QString modDir = EnclosingModDir(fullFileName);
    if (modDir.isEmpty())
    {
        return OfferNewModFromPath(fullFileName);
    }
    if (!mCurrentMod || QFileInfo(mCurrentMod->mDirectory).canonicalFilePath() != QFileInfo(modDir).canonicalFilePath())
    {
        if (!OpenModDirectory(modDir))
        {
            return false;
        }
    }
    return OpenPathFile(fullFileName);
}

bool EditorMainWindow::OfferNewModFromPath(const QString& file)
{
    const auto answer = Dialogs::Question(this, tr("Not part of a mod"),
        tr("%1\n\nlies in no mod, and a path is edited as part of its mod (it needs the mod's game config, switches and levels).\n\nMake a new mod from this path? It is copied in; the file itself is not changed.").arg(file));
    return answer == QMessageBox::Yes && NewModFromPath(file);
}

bool EditorMainWindow::NewModFromPath(const QString& file)
{
    NewModDialog dlg(this);
    if (Dialogs::Exec(dlg) != QDialog::Accepted)
    {
        return false;
    }
    std::unique_ptr<EditorMod> mod = dlg.TakeMod();
    if (!mod)
    {
        return false;
    }
    bool ok = false;
    const QString parent = QFileInfo(file).absoluteDir().dirName();
    QString level = Dialogs::GetText(this, tr("New mod from this path"), tr("Name of the level to put the path in"), QLineEdit::Normal, QFileInfo(QFileInfo(file).absolutePath()).dir().dirName(), &ok).trimmed();
    if (!ok || level.isEmpty())
    {
        return false;
    }
    const QString dir = mod->mDirectory;
    QString error;
    if (!ModLevels::Create(dir, level, QString(), &error))
    {
        Dialogs::Critical(this, tr("Error"), error);
        return false;
    }
    bool isNumber = false;
    int id = parent.toInt(&isNumber);
    if (!isNumber)
    {
        id = 1;
    }
    const QString target = mod->PathJsonFile(level, id);
    QDir().mkpath(QFileInfo(target).path());
    if (!QFile::copy(file, target))
    {
        Dialogs::Critical(this, tr("Error"), tr("The path could not be copied into the mod."));
        return false;
    }
    if (!SwitchToMod(std::move(mod)))
    {
        return false;
    }
    return OpenPathFile(target);
}

void EditorMainWindow::AddFromTheGame(bool wholeLevel)
{
    if (!mCurrentMod)
    {
        Dialogs::Information(this, tr("No mod"), tr("Open or make a mod first: the paths are copied into it."));
        return;
    }
    // The paths of the game's data: levels/<level>/<n>/path.json
    QMap<QString, QString> choices; // "level/n" -> file
    QStringList levels;
    for (const QString& root : SpriteDataLocator::FindRoots(mCurrentMod->mTargetGame == GameType::eAe, QString(), mGameDataDir))
    {
        const QDir levelsDir(root + "/levels");
        for (const QString& level : levelsDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        {
            for (const QString& n : QDir(levelsDir.filePath(level)).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
            {
                const QString file = levelsDir.filePath(level + "/" + n + "/path.json");
                if (QFileInfo(file).isFile() && !choices.contains(level + "/" + n))
                {
                    choices[level + "/" + n] = file;
                    if (!levels.contains(level))
                    {
                        levels.append(level);
                    }
                }
            }
        }
    }
    if (choices.isEmpty())
    {
        Dialogs::Information(this, tr("No game data"), tr("The game's converted data was not found (give --game-data-dir=<dir>)."));
        return;
    }
    bool ok = false;
    QStringList picks;
    if (wholeLevel)
    {
        levels.sort();
        const QString level = Dialogs::GetItem(this, tr("Copy level from the game..."), tr("Level to copy into the mod (all its paths)"), levels, 0, false, &ok);
        if (!ok)
        {
            return;
        }
        for (auto it = choices.begin(); it != choices.end(); ++it)
        {
            if (it.key().startsWith(level + "/"))
            {
                picks << it.key();
            }
        }
    }
    else
    {
        const QString pick = Dialogs::GetItem(this, tr("Add path from the game..."), tr("Path to copy into the mod"), choices.keys(), 0, false, &ok);
        if (!ok)
        {
            return;
        }
        picks << pick;
    }
    QString error;
    QString lastCopied;
    for (const QString& key : picks)
    {
        const QString level = key.section('/', 0, 0);
        const int id = key.section('/', 1, 1).toInt();
        if (!Model::IsValidPathId(id))
        {
            Dialogs::Warning(this, tr("Not copied"), tr("%1 has an invalid path id (paths are numbered from 1).").arg(key));
            continue;
        }
        if (!QFileInfo::exists(mCurrentMod->LevelInfoFile(level)) && !AddModLevel(level, level, &error))
        {
            Dialogs::Critical(this, tr("Error"), error);
            return;
        }
        const QString target = mCurrentMod->PathJsonFile(level, id);
        if (QFileInfo::exists(target))
        {
            Dialogs::Warning(this, tr("Already there"), tr("The mod already has %1: it is kept as it is.").arg(key));
            continue;
        }
        QDir().mkpath(QFileInfo(target).path());
        if (!QFile::copy(choices[key], target))
        {
            Dialogs::Critical(this, tr("Error"), tr("%1 could not be copied into the mod.").arg(key));
            return;
        }
        QFile(target).setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadUser | QFile::WriteUser);
        mCurrentMod->RecordPathId(level, id, GameLevelInfoFile(level));
        lastCopied = target;
    }
    mModTree->SetMod(mCurrentMod.get());
    if (!lastCopied.isEmpty() && !wholeLevel)
    {
        OpenPathFile(lastCopied);
    }
}

void EditorMainWindow::on_actionCloseMod_triggered()
{
    if (mCurrentMod)
    {
        SwitchToMod(nullptr);
    }
}

bool EditorMainWindow::OpenPathFile(QString fullFileName)
{

    // First check if we already have this json file open
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        auto pTab = PathTabAt(i);
        if (!pTab)
        {
            continue;
        }
        // TODO: Probably need to normalize slashes in here, C:\foo.txt vs C:/foo.txt
        // could get past this check.
        if (pTab->GetJsonFileName().compare(fullFileName, Qt::CaseInsensitive) == 0)
        {
            // Set focus to the tab
            m_ui->tabWidget->setCurrentIndex(i);
            return true;
        }
    }

    try
    {
        // Load the json file into the editors object model
        auto model = std::make_unique<Model>();
        model->LoadJsonFromFile(fullFileName.toStdString());

        // An older path is placed on loading (see Model::UpgradedOnLoad): what the tab shows is not yet what the file has
        TabRecovery recovery;
        recovery.mStartsModified = model->UpgradedOnLoad();
        const s32 openedId = model->GetPathId();
        AddModelTab(std::move(model), fullFileName, false, recovery);
        if (!Model::IsValidPathId(openedId))
        {
            // Not fatal (the file is shown as it is) and not a dialog: said in the status bar, and the path's tab says so on hover
            statusBar()->showMessage(tr("Warning: this path has the id %1; path ids are from 1 to 99 and the game never has a path 0.").arg(openedId), 15000);
            if (EditorTab* opened = getActiveTab(m_ui->tabWidget))
            {
                m_ui->tabWidget->setTabToolTip(m_ui->tabWidget->indexOf(opened), tr("Path id %1 is not a valid path id (1 to 99)").arg(openedId));
            }
        }
        if (!EnclosingModDir(fullFileName).isEmpty())
        {
            AddRecent(QStringLiteral("paths"), fullFileName); // (only a path of a mod is remembered)
        }

        return true;
    }
    catch (const Model::JsonKeyNotFoundException& e)
    {
        Dialogs::Critical(this, "Error", QString("Key missing from json: ") + e.Key().c_str());
        return false;
    }
    catch (const Model::ModelException&)
    {
        Dialogs::Critical(this, "Error", tr("Failed to load json"));
        return false;
    }
}

static void RevertToClean(QUndoStack& stack)
{
    if (stack.cleanIndex() >= 0)
    {
        stack.setIndex(stack.cleanIndex());
    }
    while (!stack.isClean() && stack.canUndo())
    {
        stack.undo();
    }
}

bool EditorMainWindow::ClosePanelTab(QWidget* page)
{
    const bool isGame = page == mGameDock;
    QUndoStack* stack = isGame ? (mGameDoc ? &mGameDoc->Undo() : nullptr) : (mLevelShown ? &mLevelShown->Undo() : nullptr);
    if (stack && !stack->isClean())
    {
        QMessageBox box(this);
        box.setText(isGame ? tr("The game config of the mod has unsaved changes.") : tr("The values of level %1 have unsaved changes.").arg(mLevelShown->LevelName()));
        box.setInformativeText(isGame ? tr("Do you want to save it (to its game_config.json)?") : tr("Do you want to save them (to its level_info.json)?"));
        box.setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        box.setDefaultButton(QMessageBox::Save);
        const int ret = Dialogs::ExecBox(box);
        if (ret == QMessageBox::Cancel)
        {
            return false;
        }
        if (ret == QMessageBox::Save)
        {
            const bool saved = isGame ? SaveGame() : (mLevelShown->ReadOnlyReason().empty() && mLevelShown->Save());
            if (!saved)
            {
                Dialogs::Critical(this, tr("Error"), tr("Could not write %1").arg(isGame ? mGameDoc->FileName() : mLevelShown->FileName()));
                return false;
            }
        }
        else
        {
            RevertToClean(*stack);
        }
    }
    if (isGame)
    {
        SetGameIsCurrent(false);
    }
    else
    {
        SetLevelIsCurrent(false);
    }
    SetPanelShown(page, false);
    UpdateWindowTitle();
    return true;
}

void EditorMainWindow::onCloseTab(int index)
{
    QWidget* widget = m_ui->tabWidget->widget(index);
    if (widget == mGameDock || widget == mLevelDock)
    {
        ClosePanelTab(widget);
        return;
    }
    auto tab = qobject_cast<EditorTab*>(widget);
    if (!tab)
    {
        return;
    }

    bool close = true;
    if (!tab->IsClean())
    {
        close = Dialogs::Question(this, "Confirm", tr("Close without saving changes?")) == QMessageBox::Yes;
    }

    if (close)
    {
        mModTree->NotifyTabClosed(tab);
        tab->deleteLater();
        m_ui->tabWidget->removeTab(index);
        const int count = m_ui->tabWidget->tabBar()->count();
        if (count == 0)
        {
            m_ui->stackedWidget->setCurrentIndex(0);
            setMenuActionsEnabled(false);
        }
    }
}

void EditorMainWindow::on_actionDark_Fusion_theme_triggered()
{
    m_ui->actionDark_Fusion_theme->setChecked(true);
    m_Settings.setValue("theme", "DarkFusion");
    qApp->setStyle(QStyleFactory::create("Fusion"));

    const QColor lighterGray(75, 75, 75);
    const QColor darkGray(53, 53, 53);
    const QColor gray(128, 128, 128);
    const QColor black(25, 25, 25);
    const QColor blue(198, 238, 255);

    QPalette darkPalette;
    darkPalette.setColor(QPalette::Window, darkGray);
    darkPalette.setColor(QPalette::WindowText, Qt::white);
    darkPalette.setColor(QPalette::Base, black);
    darkPalette.setColor(QPalette::AlternateBase, black.lighter());
    darkPalette.setColor(QPalette::ToolTipBase, darkGray);
    darkPalette.setColor(QPalette::ToolTipText, Qt::white);
    darkPalette.setColor(QPalette::Text, Qt::white);
    darkPalette.setColor(QPalette::Button, darkGray);
    darkPalette.setColor(QPalette::ButtonText, Qt::white);
    darkPalette.setColor(QPalette::Link, blue);
    darkPalette.setColor(QPalette::Highlight, lighterGray);
    darkPalette.setColor(QPalette::HighlightedText, Qt::white);

    darkPalette.setColor(QPalette::Active, QPalette::Button, gray.darker());
    darkPalette.setColor(QPalette::Disabled, QPalette::ButtonText, gray);
    darkPalette.setColor(QPalette::Disabled, QPalette::WindowText, gray);
    darkPalette.setColor(QPalette::Disabled, QPalette::Text, gray);
    darkPalette.setColor(QPalette::Disabled, QPalette::Light, darkGray);

    qApp->setPalette(darkPalette);

    qApp->setStyleSheet("QToolTip { color: #ffffff; background-color: #2a82da; border: 1px solid white; }");
}

void EditorMainWindow::on_actionDark_theme_triggered()
{
    m_ui->actionDark_theme->setChecked(true);
    m_Settings.setValue("theme", "Dark");

    qApp->setPalette(QApplication::style()->standardPalette());
    qApp->setStyle(mUnthemedStyle);

    QFile File(":/stylesheets/rsc/stylesheets/dark-stylesheet.qss");
    if (!File.exists())
    {
        qDebug() << "Unable to set stylesheet, file not found";
    }
    else
    {
        File.open(QFile::ReadOnly | QFile::Text);
        QTextStream ts(&File);
        qApp->setStyleSheet(ts.readAll());
    }
}

void EditorMainWindow::on_action_about_qt_triggered()
{
    if (Dialogs::WatchdogMs() > 0)
    {
        return; // (automation: Qt's own about box cannot be closed from outside)
    }
    QMessageBox::aboutQt(this);
}

void EditorMainWindow::on_action_about_triggered()
{
    auto about = new AboutDialog(this);
    Dialogs::Exec(*about);
    delete about;
}

void EditorMainWindow::on_action_open_path_triggered()
{
    QString lastOpenDir = m_Settings.value("last_open_dir").toString();
    QString fileName = Dialogs::OpenFileName(this, tr("Open level"), lastOpenDir, tr("Json Files (*.json);;All Files (*)"));
    if (!fileName.isEmpty())
    {
        if (onOpenPath(fileName))
        {
            QFileInfo info(fileName);
            m_Settings.setValue("last_open_dir", info.dir().path());
        }
    }
}

static EditorTab* getActiveTab(QTabWidget* pTabWidget)
{
    const int idx = pTabWidget->currentIndex();
    if (idx != -1)
    {
        return qobject_cast<EditorTab*>(pTabWidget->widget(idx));
    }
    return nullptr;
}

EditorTab* EditorMainWindow::CurrentTab() const
{
    // The path the user is working on: the current tab if it is a path, else the last path tab that was current (a settings tab has no scene)
    if (EditorTab* active = getActiveTab(m_ui->tabWidget))
    {
        return active;
    }
    return mLastPathTab;
}

void EditorMainWindow::MakeTabCurrent(EditorTab* pTab)
{
    m_ui->tabWidget->setCurrentWidget(pTab);
    SetLevelIsCurrent(false);
}

void EditorMainWindow::on_action_zoom_reset_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->ResetZoom();
    }
}

void EditorMainWindow::on_action_zoom_in_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->ZoomIn();
    }
}

void EditorMainWindow::on_action_zoom_out_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->ZoomOut();
    }
}

void EditorMainWindow::on_action_undo_triggered()
{
    if (mGameIsCurrent && mGameDoc)
    {
        mGameDoc->Undo().undo();
        return;
    }
    if (mLevelIsCurrent && mLevelShown)
    {
        mLevelShown->Undo().undo();
        return;
    }
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->Undo();
    }
}

void EditorMainWindow::on_action_redo_triggered()
{
    if (mGameIsCurrent && mGameDoc)
    {
        mGameDoc->Undo().redo();
        return;
    }
    if (mLevelIsCurrent && mLevelShown)
    {
        mLevelShown->Undo().redo();
        return;
    }
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->Redo();
    }
}

void EditorMainWindow::on_action_delete_selected_items_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->GetScene().DeleteSelectedItems();
    }
}

void EditorMainWindow::on_action_save_path_triggered()
{
    if (mGameIsCurrent && mGameDoc)
    {
        if (!mGameDoc->ReadOnlyReason().empty())
        {
            statusBar()->showMessage(tr("The game config is read only: %1").arg(QString::fromStdString(mGameDoc->ReadOnlyReason())), 6000);
        }
        else if (!SaveGame())
        {
            Dialogs::Critical(this, tr("Error"), tr("Could not write %1").arg(mGameDoc->FileName()));
        }
        else
        {
            statusBar()->showMessage(tr("Saved %1").arg(mGameDoc->FileName()), 4000);
        }
        return;
    }
    if (mLevelIsCurrent && mLevelShown)
    {
        if (!mLevelShown->ReadOnlyReason().empty())
        {
            statusBar()->showMessage(tr("The level's values are read only: %1").arg(QString::fromStdString(mLevelShown->ReadOnlyReason())), 6000);
        }
        else if (!mLevelShown->Save())
        {
            Dialogs::Critical(this, tr("Error"), tr("Could not write %1").arg(mLevelShown->FileName()));
        }
        else
        {
            statusBar()->showMessage(tr("Saved %1").arg(mLevelShown->FileName()), 4000);
        }
        return;
    }
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->Save();
    }
}

void EditorMainWindow::on_actionSave_all_triggered()
{
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        EditorTab* pTab = PathTabAt(i);
        if (!pTab)
        {
            continue;
        }
        pTab->Save();
    }
    for (auto& [key, doc] : mLevelDocs)
    {
        if (!doc->IsClean() && doc->ReadOnlyReason().empty() && !doc->Save())
        {
            Dialogs::Critical(this, tr("Error"), tr("Could not write %1").arg(doc->FileName()));
        }
    }
    if (mGameDoc && !mGameDoc->IsClean() && mGameDoc->ReadOnlyReason().empty() && !SaveGame())
    {
        Dialogs::Critical(this, tr("Error"), tr("Could not write %1").arg(mGameDoc->FileName()));
    }
}

void EditorMainWindow::on_tabWidget_currentChanged(int /*index*/)
{
    // What the tabs that are not on screen hold decoded is dropped
    if (EditorTab* pTab = getActiveTab(m_ui->tabWidget))
    {
        mImageStore->SetCurrentTab(pTab->ImageTabId());
        mLastPathTab = pTab;
    }
    // Undo, Redo and Save act on the settings page that is the current tab, or on the path
    QWidget* panel = CurrentPanel();
    SetLevelIsCurrent(panel != nullptr && panel == mLevelDock);
    SetGameIsCurrent(panel != nullptr && panel == mGameDock);
    UpdateWindowTitle();
}

void EditorMainWindow::UpdateWindowTitle()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    QString title = tr("Oddysee/Exoddus editor by Relive Team [https://aliveteam.github.io]");
    if (mGameIsCurrent && mGameDoc)
    {
        title += " (game config" + QString(mGameDoc->IsClean() ? "" : "*") + ")";
    }
    else if (mLevelIsCurrent && mLevelShown)
    {
        title += " (level " + mLevelShown->LevelName();
        if (!mLevelShown->IsClean())
        {
            title += "*";
        }
        title += ")";
    }
    else if (pTab)
    {
        title += " (" + pTab->GetJsonFileName();
        if (!pTab->IsClean())
        {
            title += "*";
        }
        title += ")";
    }
    setWindowTitle(title);
}

void EditorMainWindow::closeEvent(QCloseEvent* pEvent)
{
    if (m_ui->tabWidget->count() > 0 || AnyLevelDirty())
    {
        bool anyTabsNeedSaving = AnyLevelDirty();
        for (int i = 0; i < m_ui->tabWidget->count(); i++)
        {
            if (PathTabAt(i) && !PathTabAt(i)->IsClean())
            {
                anyTabsNeedSaving = true;
                break;
            }
        }

        if (!anyTabsNeedSaving)
        {
            DisconnectTabSignals();

            m_ui->tabWidget->clear();
            pEvent->accept();
            return;
        }

        QMessageBox msgBox;
        // Says what has the unsaved changes: the paths, the levels' values, the game config
        const bool gameDirty = mGameDoc && !mGameDoc->IsClean();
        bool levelsDirty = false;
        for (const auto& entry : mLevelDocs)
        {
            levelsDirty = levelsDirty || !entry.second->IsClean();
        }
        bool pathsDirty = false;
        for (int i = 0; i < m_ui->tabWidget->count(); i++)
        {
            pathsDirty = pathsDirty || (PathTabAt(i) && !PathTabAt(i)->IsClean());
        }
        QString strToShow;
        if (gameDirty && !levelsDirty && !pathsDirty)
        {
            strToShow = tr("The game config of the mod has unsaved changes.");
        }
        else if (gameDirty)
        {
            strToShow = tr("Some paths, levels or the game config have unsaved changes.");
        }
        else
        {
            strToShow = levelsDirty ? tr("Some paths or levels have unsaved changes.") : tr("Some paths have unsaved changes.");
        }
        msgBox.setText(strToShow);
        msgBox.setInformativeText(tr("Do you want to save your changes?"));
        msgBox.setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        msgBox.setDefaultButton(QMessageBox::Save);

        const int ret = Dialogs::ExecBox(msgBox);
        switch (ret)
        {
        case QMessageBox::Save:
        {
            for (int i = 0; i < m_ui->tabWidget->count(); i++)
            {
                if (PathTabAt(i) && !PathTabAt(i)->Save())
                {
                    pEvent->ignore();
                    return;
                }
            }
            for (auto& [key, doc] : mLevelDocs)
            {
                if (!doc->IsClean() && !doc->Save())
                {
                    pEvent->ignore();
                    return;
                }
            }
            if (mGameDoc && !mGameDoc->IsClean() && !SaveGame())
            {
                pEvent->ignore();
                return;
            }

            // disconnect signals that will fire in our dtor and crash at shutdown
            DisconnectTabSignals();

            m_ui->tabWidget->clear();
            pEvent->accept();
            break;
        }
        case QMessageBox::Discard:
        {
            DisconnectTabSignals();

            m_ui->tabWidget->clear();
            pEvent->accept();
            break;
        }
        case QMessageBox::Cancel:
        {
            pEvent->ignore();
            break;
        }
        }
    }
    else
    {
        pEvent->accept();
    }
    m_Settings.setValue("windowState", saveState());
}

void EditorMainWindow::DisconnectTabSignals()
{
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        auto pTab = PathTabAt(i);
        if (!pTab)
        {
            continue;
        }
        disconnect(
            pTab, &EditorTab::CleanChanged,
            this, &EditorMainWindow::UpdateWindowTitle
        );
    }
}

void EditorMainWindow::on_actionEdit_map_size_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->EditMapSize();
    }
}

void EditorMainWindow::on_actionNew_path_triggered()
{
    bool ok = false;
    const int newPathId = Dialogs::GetInt(this, tr("Enter new path Id"), tr("Path Id"), 1, 1, 99, 1, &ok);
    if (!ok)
    {
        return;
    }

    const QStringList gameNames = { "AO", "AE" };
    const QString gameName = Dialogs::GetItem(this, tr("Select game"), tr("Game"), gameNames, 0, false, &ok);
    if (!ok)
    {
        return;
    }

    const int xSize = Dialogs::GetInt(this, tr("New path size"), tr("Width (cameras)"), 4, 1, 99, 1, &ok);
    if (!ok)
    {
        return;
    }

    const int ySize = Dialogs::GetInt(this, tr("New path size"), tr("Height (cameras)"), 4, 1, 99, 1, &ok);
    if (!ok)
    {
        return;
    }

    auto model = std::make_unique<Model>();
    model->CreateAsNewPath(newPathId, gameName == "AO" ? GameType::eAo : GameType::eAe, static_cast<u32>(xSize), static_cast<u32>(ySize));

    AddModelTab(std::move(model), QString("New Path %1.json").arg(newPathId), true);
}

void EditorMainWindow::on_actionSave_As_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->SaveAs();
    }
}


void EditorMainWindow::on_actionAdd_object_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->AddObject();
    }
}


void EditorMainWindow::on_actionAdd_collision_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->AddCollision();
    }
}

void EditorMainWindow::on_actionConnect_collisions_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->ConnectCollisions();
    }
}

void EditorMainWindow::on_action_close_path_triggered()
{
    const int idx = m_ui->tabWidget->currentIndex();
    if (idx != -1)
    {
        onCloseTab(idx);
    }
}

void EditorMainWindow::on_actionItem_transparency_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->EditTransparency();
    }
}


void EditorMainWindow::on_action_toggle_show_grid_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->GetScene().ToggleGrid();
    }
}


void EditorMainWindow::on_actionCut_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->Cut(mClipBoard);
    }
}


void EditorMainWindow::on_actionCopy_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->Copy(mClipBoard);
    }
}


void EditorMainWindow::on_actionPaste_triggered()
{
    if (!mClipBoard.IsEmpty())
    {
        EditorTab* pTab = getActiveTab(m_ui->tabWidget);
        if (pTab)
        {
            if (mClipBoard.SourceGame() != pTab->GetModel().Game())
            {
                Dialogs::Critical(this, "Error", tr("You can't cut/copy paste data between AO and AE"));
            }
            else
            {
                pTab->Paste(mClipBoard);
            }
        }
    }
}

void EditorMainWindow::on_action_snap_collision_items_on_x_toggled(bool on)
{
    mSnapSettings.CollisionSnapping().mSnapX = on;
}

void EditorMainWindow::on_action_snap_map_objects_x_toggled(bool on)
{
    mSnapSettings.MapObjectSnapping().mSnapX = on;
}

void EditorMainWindow::on_action_snap_collision_objects_on_y_toggled(bool on)
{
    mSnapSettings.CollisionSnapping().mSnapY = on;
}

void EditorMainWindow::on_action_snap_map_objects_y_toggled(bool on)
{
    mSnapSettings.MapObjectSnapping().mSnapY = on;
}

void EditorMainWindow::ShowPlaySettings()
{
    QDialog dialog(this);
    dialog.setObjectName("playSettingsDialog");
    dialog.setWindowTitle(tr("Play from here settings"));
    auto* form = new QFormLayout(&dialog);
    auto makeRow = [&](const QString& label, QLineEdit*& edit, bool directory)
    {
        edit = new QLineEdit(&dialog);
        auto* browse = new QPushButton(tr("Browse..."), &dialog);
        auto* row = new QHBoxLayout();
        row->addWidget(edit);
        row->addWidget(browse);
        form->addRow(label, row);
        connect(browse, &QPushButton::clicked, &dialog, [&dialog, edit, directory]()
        {
            const QString chosen = directory ? Dialogs::ExistingDirectory(&dialog, QString(), edit->text()) : Dialogs::OpenFileName(&dialog, QString(), edit->text());
            if (!chosen.isEmpty())
            {
                edit->setText(chosen);
            }
        });
    };
    QLineEdit* engineEdit = nullptr;
    QLineEdit* dataEdit = nullptr;
    makeRow(tr("Game (relive):"), engineEdit, false);
    makeRow(tr("Game data directory (has relive_data in it):"), dataEdit, true);
    engineEdit->setObjectName("playEngineEdit");
    dataEdit->setObjectName("playDataEdit");
    engineEdit->setPlaceholderText(tr("next to the editor"));
    dataEdit->setPlaceholderText(tr("the editor's data directory or the mod's"));
    engineEdit->setText(m_Settings.value("play/engine").toString());
    dataEdit->setText(m_Settings.value("play/dataDir").toString());
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);
    if (Dialogs::Exec(dialog) == QDialog::Accepted)
    {
        m_Settings.setValue("play/engine", engineEdit->text());
        m_Settings.setValue("play/dataDir", dataEdit->text());
    }
}

// Runs the real game from a camera of the path as it is in the editor now. The file the user saved is never written: see PlayFromHere.hpp.
void EditorMainWindow::RunGameFrom(EditorTab* tab, const QPointF& scenePos, bool withPosition)
{
    Model& model = tab->GetModel();
    const QString editorDir = QCoreApplication::applicationDirPath();
    PlayFromHere::Request request;
    const QString engineSetting = !mEnginePathArgument.isEmpty() ? mEnginePathArgument : m_Settings.value("play/engine").toString();
    request.mEngine = PlayFromHere::FindEngine(engineSetting, editorDir);
    request.mModDirectory = mCurrentMod && tab->GetPathDirectory().startsWith(mCurrentMod->mDirectory) ? mCurrentMod->mDirectory : QString();
    request.mDataDir = PlayFromHere::FindDataDir(m_Settings.value("play/dataDir").toString(), mGameDataDir, request.mModDirectory.isEmpty() && mCurrentMod ? mCurrentMod->mDirectory : request.mModDirectory, request.mEngine);
    request.mIsAo = model.Game() == GameType::eAo;
    request.mLevel = QString::fromStdString(model.LevelName());
    request.mPath = model.GetPathId();
    request.mPathDirectory = tab->GetPathDirectory();
    request.mPathJson = QString::fromStdString(model.ToJson());
    // The level's values as they are now, saved or not
    if (LevelDocument* pLevel = FindLevelDocument(LevelInfoFileOf(tab)))
    {
        if (!pLevel->IsClean())
        {
            request.mLevelInfoJson = QByteArray::fromStdString(pLevel->TextToSave());
        }
    }
    tab->CollectCameraFiles(request.mImages, request.mTexts);

    const int cellX = static_cast<int>(std::floor(scenePos.x() / model.CameraGridWidth()));
    const int cellY = static_cast<int>(std::floor(scenePos.y() / model.CameraGridHeight()));
    const EditorCamera* camera = model.CameraAt(cellX, cellY);
    if (!withPosition && (!camera || camera->mName.empty()))
    {
        // The toolbar's action, with the middle of the view on a place that has no camera (or no picture): the nearest camera that has one
        double best = 0;
        const EditorCamera* nearest = nullptr;
        for (const auto& candidate : model.GetCameras())
        {
            if (candidate->mName.empty())
            {
                continue;
            }
            const double dx = (candidate->mX + 0.5) * model.CameraGridWidth() - scenePos.x();
            const double dy = (candidate->mY + 0.5) * model.CameraGridHeight() - scenePos.y();
            if (!nearest || dx * dx + dy * dy < best)
            {
                nearest = candidate.get();
                best = dx * dx + dy * dy;
            }
        }
        camera = nearest;
    }
    if (!camera)
    {
        qWarning() << "Play from here: no camera at" << cellX << cellY;
        statusBar()->showMessage(tr("There is no camera there to start the game at"), 4000);
        return;
    }
    request.mCamera = QString::fromStdString(camera->mName);
    if (withPosition)
    {
        request.mPosition = std::make_pair(static_cast<int>(scenePos.x()), static_cast<int>(scenePos.y()));
    }

    const PlayFromHere::Prepared prepared = PlayFromHere::Prepare(request);
    if (!prepared.mOk)
    {
        qWarning() << "Play from here:" << prepared.mError;
        Dialogs::Warning(this, tr("Play from here"), prepared.mError);
        return;
    }

    auto* process = new QProcess(this);
    process->setWorkingDirectory(request.mDataDir);
    process->setProcessChannelMode(QProcess::MergedChannels);
    auto lastLines = std::make_shared<QStringList>();
    connect(process, &QProcess::readyRead, this, [process, lastLines]()
    {
        for (const QString& line : QString::fromUtf8(process->readAll()).split('\n', QString::SkipEmptyParts))
        {
            lastLines->push_back(line);
            while (lastLines->size() > 15)
            {
                lastLines->pop_front();
            }
        }
    });
    const QString overlay = prepared.mOverlayDirectory;
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, process, overlay, lastLines](int exitCode, QProcess::ExitStatus status)
    {
        PlayFromHere::RemoveOverlay(overlay);
        if (status == QProcess::CrashExit || exitCode != 0)
        {
            Dialogs::Warning(this, tr("Play from here"), tr("The game stopped with an error (exit code %1).\n\nIts last lines:\n%2").arg(exitCode).arg(lastLines->join('\n')));
        }
        else
        {
            statusBar()->showMessage(tr("The game was closed"), 3000);
        }
        process->deleteLater();
    });
    connect(process, &QProcess::errorOccurred, this, [this, overlay, process](QProcess::ProcessError error)
    {
        if (error == QProcess::FailedToStart)
        {
            PlayFromHere::RemoveOverlay(overlay);
            Dialogs::Warning(this, tr("Play from here"), tr("The game could not be started: %1").arg(process->errorString()));
            process->deleteLater();
        }
    });
    process->start(request.mEngine, prepared.mArguments);
    statusBar()->showMessage(tr("Starting the game at camera %1...").arg(request.mCamera), 4000);
    // Hooked up for the context menu of any tab
}
