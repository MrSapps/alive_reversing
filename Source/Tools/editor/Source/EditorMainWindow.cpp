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

    QMessageBox::critical(nullptr, QMessageBox::tr("Unrecoverable error"), msg);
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
    mImageStore(std::make_shared<ImageStore>(mImageTempDir.path(), kImageHistoryBudgetBytes)),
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
        mRecovery = std::make_shared<RecoveryManager>(recoveryDir);
        mRecovery->mEnabled = m_Settings.value("autosave/enabled", true).toBool() && !forceOff;
        mRecovery->mDelayMs = std::max(delayMs, 1);
    }

    // Sprites. --game-data-dir=<dir> says where the converted game data is (the directory with relive_data
    // in it); without it the editor looks next to the open mod and then in its working directory.
    mSprites->SetEnabled(m_Settings.value("sprites/show", true).toBool());
    mSprites->SetLocation(mCurrentMod ? mCurrentMod->mDirectory : QString(), mGameDataDir);
    mShowSpritesAction = m_ui->menuOptions->addAction(tr("Show sprites"));
    mShowSpritesAction->setObjectName("actionShowSprites");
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

    // Options > Show shadow zone colours: the sprites inside a shadow zone are drawn with the colour the game gives them there (saved, on)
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

    // Edit > Snap to floor: runs placement on the selected objects (one undo step)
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
    connect(playSettingsAction, &QAction::triggered, this, &EditorMainWindow::ShowPlaySettings);

    mAutosaveSettingsAction = m_ui->menuOptions->addAction(tr("Autosave..."));
    mAutosaveSettingsAction->setObjectName("actionAutosaveSettings");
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
    if (dlg.exec() == QDialog::Accepted)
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
        QMessageBox::critical(this, tr("Error"), tr("The recovery copy could not be read. It is kept, so it can be looked at or discarded."));
        return false;
    }
    catch (const std::exception&)
    {
        QMessageBox::critical(this, tr("Error"), tr("The recovery copy could not be read. It is kept, so it can be looked at or discarded."));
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
    if (!CloseAllTabs())
    {
        return false;
    }

    mCurrentMod = std::move(pMod);
    mSprites->SetLocation(mCurrentMod ? mCurrentMod->mDirectory : QString(), mGameDataDir);
    mModTree->SetMod(mCurrentMod.get());
    // The tree has nothing useful to show (and nothing to right-click - New Level/New Path both
    // require a mod) until a mod is actually open - keep the dock hidden rather than showing an
    // empty, unusable tree.
    m_ui->modTreeDockWidget->setVisible(mCurrentMod != nullptr);
    UpdateWindowTitle();

    m_Settings.setValue("last_open_mod_dir", mCurrentMod ? mCurrentMod->mDirectory : QString());
    return true;
}

bool EditorMainWindow::CreateAndOpenNewPath(QString jsonFileName, s32 pathId, GameType game, u32 xSize, u32 ySize)
{
    // EditorTab::Save()/DoSave() just opens jsonFileName for writing - it doesn't create any
    // missing parent directories (matching QFile::open's own behavior), so the mod's
    // levels/<level>/<id>/ folder has to exist before the save below, or it silently fails.
    QDir().mkpath(QFileInfo(jsonFileName).path());

    auto model = std::make_unique<Model>();
    model->CreateAsNewPath(pathId, game, xSize, ySize);

    EditorTab* view = AddModelTab(std::move(model), jsonFileName, false);
    return view->Save();
}

void EditorMainWindow::on_actionNewMod_triggered()
{
    NewModDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted)
    {
        SwitchToMod(dlg.TakeMod());
    }
}

void EditorMainWindow::on_actionOpenMod_triggered()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Open mod"));
    if (dir.isEmpty())
    {
        return;
    }

    auto mod = ExecASync<std::unique_ptr<EditorMod>>("Loading mod...", [&]() { return EditorMod::LoadFromDirectory(dir); });
    if (!mod)
    {
        QMessageBox::critical(this, tr("Error"), tr("That folder doesn't contain a modinfo.json."));
        return;
    }

    SwitchToMod(std::move(mod));
}

EditorTab* EditorMainWindow::AddModelTab(std::unique_ptr<Model> model, QString fileName, bool isTempFile, const TabRecovery& tabRecovery)
{
    EditorTab* view = new EditorTab(m_ui->tabWidget, std::move(model), fileName, isTempFile, statusBar(), mSnapSettings, mImageStore, mRecovery, mSprites, tabRecovery);

    connect(
        view, &EditorTab::CleanChanged,
        this, &EditorMainWindow::UpdateWindowTitle
    );
    connect(view, &EditorTab::PlayFromHereRequested, this, [this, view](QPointF scenePos, bool withPosition)
    {
        RunGameFrom(view, scenePos, withPosition);
    });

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

    return view;
}

bool EditorMainWindow::onOpenPath(QString fullFileName)
{

    // First check if we already have this json file open
    for (int i = 0; i < m_ui->tabWidget->count(); i++)
    {
        auto pTab = static_cast<EditorTab*>(m_ui->tabWidget->widget(i));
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
        AddModelTab(std::move(model), fullFileName, false, recovery);

        return true;
    }
    catch (const Model::JsonKeyNotFoundException& e)
    {
        QMessageBox::critical(this, "Error", QString("Key missing from json: ") + e.Key().c_str());
        return false;
    }
    catch (const Model::ModelException&)
    {
        QMessageBox::critical(this, "Error", tr("Failed to load json"));
        return false;
    }
}

void EditorMainWindow::onCloseTab(int index)
{
    auto tab = static_cast<EditorTab*>(m_ui->tabWidget->widget(index));

    bool close = true;
    if (!tab->IsClean())
    {
        close = QMessageBox::question(this, "Confirm", tr("Close without saving changes?")) == QMessageBox::Yes;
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
    QMessageBox::aboutQt(this);
}

void EditorMainWindow::on_action_about_triggered()
{
    auto about = new AboutDialog(this);
    about->exec();
    delete about;
}

void EditorMainWindow::on_action_open_path_triggered()
{
    QString lastOpenDir = m_Settings.value("last_open_dir").toString();
    QString fileName = QFileDialog::getOpenFileName(this, tr("Open level"), lastOpenDir, tr("Json Files (*.json);;All Files (*)"));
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
        return static_cast<EditorTab*>(pTabWidget->widget(idx));
    }
    return nullptr;
}

EditorTab* EditorMainWindow::CurrentTab() const
{
    return getActiveTab(m_ui->tabWidget);
}

void EditorMainWindow::MakeTabCurrent(EditorTab* pTab)
{
    m_ui->tabWidget->setCurrentWidget(pTab);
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
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->Undo();
    }
}

void EditorMainWindow::on_action_redo_triggered()
{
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
        EditorTab* pTab = static_cast<EditorTab*>(m_ui->tabWidget->widget(i));
        pTab->Save();
    }
}

void EditorMainWindow::on_tabWidget_currentChanged(int /*index*/)
{
    UpdateWindowTitle();
}

void EditorMainWindow::UpdateWindowTitle()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    QString title = tr("Oddysee/Exoddus editor by Relive Team [https://aliveteam.github.io]");
    if (pTab)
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
    if (m_ui->tabWidget->count() > 0)
    {
        bool anyTabsNeedSaving = false;
        for (int i = 0; i < m_ui->tabWidget->count(); i++)
        {
            if (!static_cast<EditorTab*>(m_ui->tabWidget->widget(i))->IsClean())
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
        QString strToShow = tr("Some paths have unsaved changes.");
        msgBox.setText(strToShow);
        msgBox.setInformativeText(tr("Do you want to save your changes?"));
        msgBox.setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        msgBox.setDefaultButton(QMessageBox::Save);

        const int ret = msgBox.exec();
        switch (ret)
        {
        case QMessageBox::Save:
        {
            for (int i = 0; i < m_ui->tabWidget->count(); i++)
            {
                if (!static_cast<EditorTab*>(m_ui->tabWidget->widget(i))->Save())
                {
                    pEvent->ignore();
                    return;
                }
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
        auto pTab = static_cast<EditorTab*>(m_ui->tabWidget->widget(i));
        disconnect(
            pTab, &EditorTab::CleanChanged,
            this, &EditorMainWindow::UpdateWindowTitle
        );
    }
}

void EditorMainWindow::on_actionEdit_HintFly_messages_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->EditHintFlyMessages();
    }
}


void EditorMainWindow::on_actionEdit_LCDScreen_messages_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->EditLCDScreenMessages();
    }
}


void EditorMainWindow::on_actionEdit_path_data_triggered()
{
    EditorTab* pTab = getActiveTab(m_ui->tabWidget);
    if (pTab)
    {
        pTab->EditPathData();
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
    const int newPathId = QInputDialog::getInt(this, tr("Enter new path Id"), tr("Path Id"), 0, 0, 99, 1, &ok);
    if (!ok)
    {
        return;
    }

    const QStringList gameNames = { "AO", "AE" };
    const QString gameName = QInputDialog::getItem(this, tr("Select game"), tr("Game"), gameNames, 0, false, &ok);
    if (!ok)
    {
        return;
    }

    const int xSize = QInputDialog::getInt(this, tr("New path size"), tr("Width (cameras)"), 4, 1, 99, 1, &ok);
    if (!ok)
    {
        return;
    }

    const int ySize = QInputDialog::getInt(this, tr("New path size"), tr("Height (cameras)"), 4, 1, 99, 1, &ok);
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
                QMessageBox::critical(this, "Error", tr("You can't cut/copy paste data between AO and AE"));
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
            const QString chosen = directory ? QFileDialog::getExistingDirectory(&dialog, QString(), edit->text()) : QFileDialog::getOpenFileName(&dialog, QString(), edit->text());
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
    if (dialog.exec() == QDialog::Accepted)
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
        QMessageBox::warning(this, tr("Play from here"), prepared.mError);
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
            QMessageBox::warning(this, tr("Play from here"), tr("The game stopped with an error (exit code %1).\n\nIts last lines:\n%2").arg(exitCode).arg(lastLines->join('\n')));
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
            QMessageBox::warning(this, tr("Play from here"), tr("The game could not be started: %1").arg(process->errorString()));
            process->deleteLater();
        }
    });
    process->start(request.mEngine, prepared.mArguments);
    statusBar()->showMessage(tr("Starting the game at camera %1...").arg(request.mCamera), 4000);
    // Hooked up for the context menu of any tab
}
