// Autosave and crash recovery (see ARCHITECTURE.md): the editor writes a recovery copy a short while
// after a change, a copy that is still there at the next start means the editor did not close the
// document cleanly, and the next editor offers to recover or discard it. The tests kill the editor
// the way a crash does (EditorProcess::Crash), and give every editor a recovery directory of its
// own so that they never touch the real user's application data.

#include "EditorAutomationTestHelpers.hpp"
#include <QDir>

using namespace AutomationTest;

// The recovery copies in a recovery directory: the subdirectories that have both files.
static QStringList RecoveryCopies(const QString& recoveryDir)
{
    QStringList copies;
    const QDir dir(recoveryDir);
    for (const QString& name : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
    {
        if (QFile::exists(dir.filePath(name + "/info.json")) && QFile::exists(dir.filePath(name + "/model.json")))
        {
            copies.append(name);
        }
    }
    return copies;
}

static bool WaitForCopies(const QString& recoveryDir, int count, int timeoutMs = 10000)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs)
    {
        if (RecoveryCopies(recoveryDir).size() == count)
        {
            return true;
        }
        QThread::msleep(25);
    }
    return RecoveryCopies(recoveryDir).size() == count;
}

// A copy that holds what the editor has now: waits until the model json inside it is `modelJson`.
static bool WaitForCopyOf(const QString& recoveryDir, const std::string& modelJson, int timeoutMs = 10000)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs)
    {
        for (const QString& name : RecoveryCopies(recoveryDir))
        {
            QFile f(QDir(recoveryDir).filePath(name + "/model.json"));
            if (f.open(QIODevice::ReadOnly) && f.readAll().toStdString() == modelJson)
            {
                return true;
            }
        }
        QThread::msleep(25);
    }
    return false;
}

static std::string ModelJsonOf(AutomationClient& client)
{
    const auto resp = client.Call({{"cmd", "get_model_json"}});
    EXPECT_TRUE(resp.value("ok", false));
    return resp.at("result").value("json", std::string());
}

static bool WaitForRecoveryDialog(AutomationClient& client, int timeoutMs = 5000)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs)
    {
        if (client.Call({{"cmd", "get_state"}, {"target", "RecoveryDialog"}}).value("ok", false))
        {
            return true;
        }
        QThread::msleep(50);
    }
    return false;
}

static bool SaveAs(AutomationClient& client, const QString& path)
{
    const auto resp = client.Call({{"cmd", "save_path_as"}, {"path", path.toStdString()}});
    return resp.value("ok", false) && resp.at("result").value("saved", false);
}

// Starts a second editor on the recovery directory of the first, which has crashed.
static bool Restart(EditorProcess& editor, AutomationClient& client, const QString& recoveryDir)
{
    QString socketName;
    return LaunchEditorAndConnect(editor, client, socketName, recoveryDir);
}

TEST(EditorRecovery, ACrashedEditorsSavedPathIsRecoveredAndSavesToItsOwnFile)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString pathFile = dir.filePath("level.json");

    EditorProcess first;
    AutomationClient firstClient;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(first, firstClient, socketName));
    const QString recoveryDir = first.RecoveryDirectory();
    ASSERT_TRUE(CreateNewPath(firstClient));
    ASSERT_TRUE(SaveAs(firstClient, pathFile));
    ASSERT_TRUE(WaitForCopies(recoveryDir, 0)) << "a saved path with no changes has no recovery copy";

    ASSERT_TRUE(AddMapObject(firstClient));
    ASSERT_TRUE(AddCollisionLine(firstClient));
    const std::string before = ModelJsonOf(firstClient);
    ASSERT_TRUE(WaitForCopyOf(recoveryDir, before)) << "no recovery copy of the edited path was written";

    first.Crash();

    EditorProcess second;
    AutomationClient secondClient;
    ASSERT_TRUE(Restart(second, secondClient, recoveryDir));
    ASSERT_TRUE(WaitForRecoveryDialog(secondClient)) << "the editor did not offer to recover";
    ASSERT_TRUE(secondClient.Call({{"cmd", "click"}, {"target", "recoverButton_0"}}).value("ok", false));

    EXPECT_EQ(ModelJsonOf(secondClient), before) << "the recovered model is not the one before the crash";
    EXPECT_EQ(CountKind(GetSceneItems(secondClient), "map_object"), 1);
    EXPECT_EQ(CountKind(GetSceneItems(secondClient), "collision_line"), 1);

    // The path file on disk is still what was last saved: nothing is written to it until a save.
    {
        QFile f(pathFile);
        ASSERT_TRUE(f.open(QIODevice::ReadOnly));
        EXPECT_NE(f.readAll().toStdString(), before);
    }

    // Save (not Save As): it writes the original file, and the recovery copy goes.
    ASSERT_TRUE(secondClient.Call({{"cmd", "click"}, {"target", "action_save_path"}}).value("ok", false));
    {
        QFile f(pathFile);
        ASSERT_TRUE(f.open(QIODevice::ReadOnly));
        EXPECT_EQ(f.readAll().toStdString(), before);
    }
    EXPECT_TRUE(WaitForCopies(recoveryDir, 0)) << "the recovery copy is still there after a save";

    StopEditor(second);
    second.waitForFinished(5000);
}

TEST(EditorRecovery, ANeverSavedPathWithACameraImageIsRecoveredAndItsImageMovesWithTheFirstSave)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    QImage image(64, 24, QImage::Format_RGB32);
    image.fill(QColor(200, 40, 40));
    ASSERT_TRUE(image.save(dir.filePath("source.png")));

    EditorProcess first;
    AutomationClient firstClient;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(first, firstClient, socketName));
    const QString recoveryDir = first.RecoveryDirectory();
    ASSERT_TRUE(CreateNewPath(firstClient));
    ASSERT_TRUE(AddMapObject(firstClient));
    {
        const auto resp = firstClient.Call({{"cmd", "set_camera_image"}, {"x", 0}, {"y", 0}, {"layer", "main"}, {"image_path", dir.filePath("source.png").toStdString()}});
        ASSERT_TRUE(resp.value("ok", false));
        ASSERT_TRUE(resp.at("result").value("ok", false)) << "failed to create the camera";
    }
    // Nothing unsaved is written into the working directory (where the editor runs) or beside anything.
    EXPECT_FALSE(QFile::exists("0.png")) << "the camera image of a never saved path went into the working directory";

    const std::string before = ModelJsonOf(firstClient);
    ASSERT_TRUE(WaitForCopyOf(recoveryDir, before));
    // It is in the recovery directory.
    const QString copy = RecoveryCopies(recoveryDir).at(0);
    EXPECT_TRUE(QFile::exists(QDir(recoveryDir).filePath(copy + "/images/0.png")));

    first.Crash();

    EditorProcess second;
    AutomationClient secondClient;
    ASSERT_TRUE(Restart(second, secondClient, recoveryDir));
    ASSERT_TRUE(WaitForRecoveryDialog(secondClient));
    ASSERT_TRUE(secondClient.Call({{"cmd", "click"}, {"target", "recoverButton_0"}}).value("ok", false));

    EXPECT_EQ(ModelJsonOf(secondClient), before);
    EXPECT_TRUE(FindKind(GetSceneItems(secondClient), "camera").value("hasMainImage", false)) << "the camera image did not come back";

    // The first save moves the images next to the path and leaves no copy.
    const QString saveDir = dir.filePath("saved");
    QDir().mkpath(saveDir);
    ASSERT_TRUE(SaveAs(secondClient, saveDir + "/recovered.json"));
    EXPECT_TRUE(QFile::exists(saveDir + "/0.png")) << "the camera image was not moved to where the path was saved";
    EXPECT_TRUE(WaitForCopies(recoveryDir, 0));
    EXPECT_FALSE(QFile::exists("0.png"));

    StopEditor(second);
    second.waitForFinished(5000);
}

TEST(EditorRecovery, DiscardingRemovesTheCopy)
{
    EditorProcess first;
    AutomationClient firstClient;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(first, firstClient, socketName));
    const QString recoveryDir = first.RecoveryDirectory();
    ASSERT_TRUE(CreateNewPath(firstClient));
    ASSERT_TRUE(AddMapObject(firstClient));
    ASSERT_TRUE(WaitForCopyOf(recoveryDir, ModelJsonOf(firstClient)));
    first.Crash();

    EditorProcess second;
    AutomationClient secondClient;
    ASSERT_TRUE(Restart(second, secondClient, recoveryDir));
    ASSERT_TRUE(WaitForRecoveryDialog(secondClient));
    ASSERT_TRUE(secondClient.Call({{"cmd", "click"}, {"target", "discardButton_0"}}).value("ok", false));
    EXPECT_TRUE(WaitForCopies(recoveryDir, 0));
    EXPECT_FALSE(secondClient.Call({{"cmd", "get_scene_items"}}).value("ok", false)) << "discarding opens nothing: there is no tab";

    StopEditor(second);
    second.waitForFinished(5000);
}

TEST(EditorRecovery, ACleanSaveCloseAndQuitEachLeaveNoCopy)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());

    // Save.
    {
        EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
        const QString recoveryDir = editor.RecoveryDirectory();
        ASSERT_TRUE(CreateNewPath(client));
        ASSERT_TRUE(AddMapObject(client));
        ASSERT_TRUE(WaitForCopies(recoveryDir, 1));
        ASSERT_TRUE(SaveAs(client, dir.filePath("a.json")));
        EXPECT_TRUE(WaitForCopies(recoveryDir, 0)) << "a save left a copy";
        StopEditor(editor);
        editor.waitForFinished(5000);
    }

    // Close the path without saving (the user discards).
    {
        EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
        const QString recoveryDir = editor.RecoveryDirectory();
        ASSERT_TRUE(CreateNewPath(client));
        ASSERT_TRUE(AddMapObject(client));
        ASSERT_TRUE(WaitForCopies(recoveryDir, 1));
        const int closeId = client.SendCommand({{"cmd", "click"}, {"target", "action_close_path"}});
        ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "@active_modal_button:Yes"}}).value("ok", false));
        EXPECT_TRUE(client.WaitForResponse(closeId, 5000).value("ok", false));
        // The tab goes when the event loop gets to it.
        EXPECT_TRUE(WaitForCopies(recoveryDir, 0)) << "closing the document left a copy";
        StopEditor(editor);
        editor.waitForFinished(5000);
    }

    // Quit (discarding).
    {
        EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
        const QString recoveryDir = editor.RecoveryDirectory();
        ASSERT_TRUE(CreateNewPath(client));
        ASSERT_TRUE(AddMapObject(client));
        ASSERT_TRUE(WaitForCopies(recoveryDir, 1));
        const int exitId = client.SendCommand({{"cmd", "click"}, {"target", "action_exit_application"}});
        ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "@active_modal_button:Discard"}}).value("ok", false));
        client.WaitForResponseUnlessDisconnected(exitId, 5000);
        ASSERT_TRUE(WaitForEditorExit(editor, 10000));
        EXPECT_EQ(editor.exitCode(), 0);
        EXPECT_TRUE(WaitForCopies(recoveryDir, 0)) << "a clean quit left a copy";
    }
}

TEST(EditorRecovery, AnEditorStartedWhileAnotherRunsNeitherOffersNorDeletesItsCopies)
{
    EditorProcess first;
    AutomationClient firstClient;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(first, firstClient, socketName));
    const QString recoveryDir = first.RecoveryDirectory();
    ASSERT_TRUE(CreateNewPath(firstClient));
    ASSERT_TRUE(AddMapObject(firstClient));
    const std::string before = ModelJsonOf(firstClient);
    ASSERT_TRUE(WaitForCopyOf(recoveryDir, before));

    // A second editor on the same directory sees a copy of a live editor: no offer.
    {
        EditorProcess second;
        AutomationClient secondClient;
        ASSERT_TRUE(Restart(second, secondClient, recoveryDir));
        EXPECT_FALSE(WaitForRecoveryDialog(secondClient, 1500)) << "the second editor offered the first one's live copy";
        EXPECT_EQ(RecoveryCopies(recoveryDir).size(), 1) << "the second editor deleted it";

        // And it does not remove it when it quits cleanly.
        const int exitId = secondClient.SendCommand({{"cmd", "click"}, {"target", "action_exit_application"}});
        secondClient.WaitForResponseUnlessDisconnected(exitId, 5000);
        ASSERT_TRUE(WaitForEditorExit(second, 10000));
        EXPECT_EQ(RecoveryCopies(recoveryDir).size(), 1);
    }

    // When the first editor is gone the copy is stale and the next editor offers it.
    first.Crash();
    EditorProcess third;
    AutomationClient thirdClient;
    ASSERT_TRUE(Restart(third, thirdClient, recoveryDir));
    EXPECT_TRUE(WaitForRecoveryDialog(thirdClient));
    StopEditor(third);
    third.waitForFinished(5000);
}

TEST(EditorRecovery, WithAutosaveOffNothingIsWritten)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    // The test's own launch options plus --autosave=off: the launch helper's list cannot take it, so
    // start the editor by hand with the same arguments.
    socketName = QStringLiteral("relive-editor-automation-test-%1-off").arg(QCoreApplication::applicationPid());
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("ASAN_OPTIONS", "detect_leaks=0");
    env.insert("QT_QPA_PLATFORM", "offscreen");
    editor.setProcessEnvironment(env);
    editor.setProcessChannelMode(QProcess::ForwardedChannels);
    editor.start(QString::fromUtf8(RELIVE_EDITOR_PATH), {QStringLiteral("--automation-socket=%1").arg(socketName), QStringLiteral("--recovery-dir=%1").arg(editor.RecoveryDirectory()), "--autosave-delay-ms=100", "--autosave=off"});
    ASSERT_TRUE(editor.waitForStarted(5000));
    client.SetEditorProcess(&editor);
    ASSERT_TRUE(client.ConnectWithRetry(socketName, 30000));

    ASSERT_TRUE(CreateNewPath(client));
    ASSERT_TRUE(AddMapObject(client));
    ASSERT_TRUE(AddCollisionLine(client));
    QThread::msleep(1000);
    EXPECT_TRUE(RecoveryCopies(editor.RecoveryDirectory()).isEmpty()) << "autosave is off but a copy was written";

    StopEditor(editor);
    editor.waitForFinished(5000);
}

// The original path file is gone or was changed after the copy: saving over it would lose that, so the
// recovered document is opened as unsaved. Nothing is written to the original until the user chooses.
TEST(EditorRecovery, ADocumentWhoseOriginalFileWasChangedOrDeletedIsRecoveredAsUnsaved)
{
    for (const bool deleteIt : {true, false})
    {
        QTemporaryDir dir;
        ASSERT_TRUE(dir.isValid());
        const QString pathFile = dir.filePath("level.json");

        EditorProcess first;
        AutomationClient firstClient;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(first, firstClient, socketName));
        const QString recoveryDir = first.RecoveryDirectory();
        ASSERT_TRUE(CreateNewPath(firstClient));
        ASSERT_TRUE(SaveAs(firstClient, pathFile));
        ASSERT_TRUE(AddMapObject(firstClient));
        const std::string before = ModelJsonOf(firstClient);
        ASSERT_TRUE(WaitForCopyOf(recoveryDir, before));
        first.Crash();

        // Someone else deletes the file, or writes to it after the copy was made.
        if (deleteIt)
        {
            ASSERT_TRUE(QFile::remove(pathFile));
        }
        else
        {
            QThread::msleep(1100);
            QFile f(pathFile);
            ASSERT_TRUE(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write("{\"changed by someone else\": true}");
        }

        EditorProcess second;
        AutomationClient secondClient;
        ASSERT_TRUE(Restart(second, secondClient, recoveryDir));
        ASSERT_TRUE(WaitForRecoveryDialog(secondClient));
        ASSERT_TRUE(secondClient.Call({{"cmd", "click"}, {"target", "recoverButton_0"}}).value("ok", false));
        EXPECT_EQ(ModelJsonOf(secondClient), before) << "the recovered data must not be lost";

        // The recovered document is not tied to the original: Save As puts it where it is told, and
        // the original is as the other writer left it.
        const QString elsewhere = dir.filePath("recovered_elsewhere.json");
        ASSERT_TRUE(SaveAs(secondClient, elsewhere));
        QFile saved(elsewhere);
        ASSERT_TRUE(saved.open(QIODevice::ReadOnly));
        EXPECT_EQ(saved.readAll().toStdString(), before);
        if (deleteIt)
        {
            EXPECT_FALSE(QFile::exists(pathFile)) << "the original was brought back by the recovery";
        }
        else
        {
            QFile original(pathFile);
            ASSERT_TRUE(original.open(QIODevice::ReadOnly));
            EXPECT_EQ(original.readAll().toStdString(), "{\"changed by someone else\": true}") << "the other writer's file was overwritten";
        }

        StopEditor(second);
        second.waitForFinished(5000);
    }
}

// The setting in the Options menu turns autosave off and on again (it is kept in relive-editor.ini
// with the other settings, which these tests share: the test puts it back as it was, enabled, 5 s).
TEST(EditorRecovery, TheAutosaveSettingTurnsItOffAndOn)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    const QString recoveryDir = editor.RecoveryDirectory();

    const auto setAutosave = [&](bool enabled, int seconds)
    {
        const int clickId = client.SendCommand({{"cmd", "click"}, {"target", "actionAutosaveSettings"}});
        bool ok = client.Call({{"cmd", "set_value"}, {"target", "chkAutosave"}, {"value", enabled}}).value("ok", false);
        ok = ok && client.Call({{"cmd", "set_value"}, {"target", "spnAutosaveDelay"}, {"value", seconds}}).value("ok", false);
        ok = ok && client.Call({{"cmd", "send_key"}, {"target", "@active_modal"}, {"key", "Return"}}).value("ok", false);
        return ok && client.WaitForResponse(clickId, 5000).value("ok", false);
    };

    ASSERT_TRUE(CreateNewPath(client));
    ASSERT_TRUE(setAutosave(false, 5));
    ASSERT_TRUE(AddMapObject(client));
    QThread::msleep(800);
    EXPECT_TRUE(RecoveryCopies(recoveryDir).isEmpty()) << "a copy was written with autosave turned off";

    // On again (the test's own --autosave-delay-ms still sets how soon it is written).
    ASSERT_TRUE(setAutosave(true, 5));
    ASSERT_TRUE(AddCollisionLine(client));
    EXPECT_TRUE(WaitForCopies(recoveryDir, 1));

    StopEditor(editor);
    editor.waitForFinished(5000);
}
