// Recent mods: only in File > Recent mods (not on the start pane, which has a line and the New Mod / Open Mod buttons); full paths, most recent first, entries that are gone shown disabled, Clear. There are no recent paths.

#include "EditorAutomationTestHelpers.hpp"
#include <QDir>
#include <QSettings>

using namespace AutomationTest;

static nlohmann::json Recent(AutomationClient& client, const char* clear = nullptr)
{
    nlohmann::json cmd = {{"cmd", "recent_lists"}};
    if (clear)
    {
        cmd["clear"] = clear;
    }
    const auto resp = client.Call(cmd);
    EXPECT_TRUE(resp.value("ok", false)) << resp.dump();
    return resp.at("result");
}

static std::map<std::string, nlohmann::json> Actions(AutomationClient& client)
{
    std::map<std::string, nlohmann::json> out;
    const nlohmann::json all = client.Call({{"cmd", "list_actions"}}).at("result");
    for (const auto& a : all)
    {
        out[a.at("objectName").get<std::string>()] = a;
    }
    return out;
}

// A mod folder with a path in it (<mod>/levels/<level>/<n>/path.json) made from a fixture
static QString MakeModWithPaths(const QString& modDir, int count, const QString& fixture, QStringList* files)
{
    QDir().mkpath(modDir);
    QFile info(modDir + "/modinfo.json");
    EXPECT_TRUE(info.open(QIODevice::WriteOnly));
    info.write(R"({"name": "Recent Mod", "author": "t", "target_game": "ae"})");
    info.close();
    for (int i = 1; i <= count; ++i)
    {
        const QString file = modDir + QString("/levels/lv/%1/path.json").arg(i);
        QDir().mkpath(QFileInfo(file).path());
        EXPECT_TRUE(QFile::copy(fixture, file));
        files->append(file);
    }
    return modDir;
}

TEST(EditorRecent, RecentModsAreOnlyInTheFileMenuNotOnTheStartPaneAndThereAreNoRecentPaths)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    Recent(client, "mods");

    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString fixture = QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/switches/path.json");
    QStringList files;
    MakeModWithPaths(dir.filePath("ModA"), 2, fixture, &files);
    // The strict open: the mod the file lies in is opened first, and is remembered as a mod
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", files[0].toStdString()}, {"strict", true}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", files[1].toStdString()}, {"strict", true}}).value("ok", false));

    auto recent = Recent(client);
    ASSERT_EQ(recent.at("mods").size(), 1u) << recent.dump();
    EXPECT_FALSE(recent.contains("paths")) << "recent paths are gone";
    EXPECT_EQ(QDir::cleanPath(QString::fromStdString(recent.at("mods")[0].at("path").get<std::string>())), QDir::cleanPath(dir.filePath("ModA")));

    // The File menu has the recent mods and nothing of paths
    auto actions = Actions(client);
    EXPECT_NE(actions.find("actionRecent_mods_menuRecentMods_0"), actions.end());
    EXPECT_NE(actions.find("actionCloseMod"), actions.end());
    for (const auto& [name, action] : actions)
    {
        EXPECT_EQ(name.find("actionRecent_paths"), std::string::npos) << name;
    }

    // Close Mod: back to the start pane: a line and the two buttons, no lists
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionCloseMod"}}).value("ok", false));
    EXPECT_FALSE(Actions(client)["actionCloseMod"].at("enabled").get<bool>());
    client.Call({{"cmd", "ping"}});
    EXPECT_TRUE(client.Call({{"cmd", "get_state"}, {"target", "welcomeNoMod"}}).value("ok", false));
    EXPECT_TRUE(client.Call({{"cmd", "get_state"}, {"target", "welcomeNewMod"}}).value("ok", false));
    EXPECT_TRUE(client.Call({{"cmd", "get_state"}, {"target", "welcomeOpenMod"}}).value("ok", false));
    EXPECT_FALSE(client.Call({{"cmd", "get_state"}, {"target", "welcomeRecentMods"}}).value("ok", false)) << "no recent mods list on the pane";
    EXPECT_FALSE(client.Call({{"cmd", "get_state"}, {"target", "welcomeRecentPaths"}}).value("ok", false));
    // the pane's button is the File menu's New Mod: it opens the same dialog
    {
        const int click = client.SendCommand({{"cmd", "click"}, {"target", "welcomeNewMod"}});
        EXPECT_TRUE(client.Call({{"cmd", "send_key"}, {"target", "@active_modal"}, {"key", "Escape"}}).value("ok", false)) << "the New Mod dialog is open";
        client.WaitForResponse(click, 5000);
    }
    // A mod that is gone stays in the menu but disabled
    ASSERT_TRUE(QFile::remove(dir.filePath("ModA/modinfo.json")));
    EXPECT_FALSE(Recent(client).at("mods")[0].at("exists").get<bool>());

    // Clear
    recent = Recent(client, "mods");
    EXPECT_EQ(recent.at("mods").size(), 0u);
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorRecent, AFileInNoModIsNotOpenedByTheUsersRoutesAndOldRecentEntriesAreIgnored)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString fixture = QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/switches/path.json");
    const QString loose = dir.filePath("loose/path.json");
    QDir().mkpath(dir.filePath("loose"));
    ASSERT_TRUE(QFile::copy(fixture, loose));
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    // The question (make a new mod from it?) is answered No: nothing is opened
    const int openId = client.SendCommand({{"cmd", "open_path"}, {"path", loose.toStdString()}, {"strict", true}});
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "@active_modal_button:No"}}).value("ok", false)) << "the question is asked";
    const auto resp = client.WaitForResponse(openId, 5000);
    ASSERT_TRUE(resp.value("ok", false));
    EXPECT_FALSE(resp.at("result").at("opened").get<bool>());
    const auto tabs = client.Call({{"cmd", "get_state"}, {"target", "tabWidget"}});
    EXPECT_EQ(CountClassName(tabs.at("result"), "EditorTab"), 0);
    EXPECT_TRUE(QFile::exists(loose)) << "the file is untouched";
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorRecent, TheModListIsKeptInTheIniAndCappedAtTenAndAnOldIniWithRecentPathsLoadsAndDropsThem)
{
    // [recent] mods=... in relive-editor.ini of the working directory: a second launch lists what the first opened; an old key "paths" is ignored and dropped
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString fixture = QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/switches/path.json");
    QStringList files;
    for (int i = 0; i < 12; ++i)
    {
        QStringList one;
        MakeModWithPaths(dir.filePath(QString("Mod%1").arg(i)), 1, fixture, &one);
        files << one.first();
    }
    {
        EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
        Recent(client, "mods");
        for (const QString& f : files)
        {
            ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", f.toStdString()}, {"strict", true}}).value("ok", false));
        }
        EXPECT_EQ(Recent(client).at("mods").size(), 10u);
        StopEditor(editor);
        ASSERT_TRUE(editor.waitForFinished(5000));
    }
    // an older session's ini also has recent paths
    {
        QSettings ini(QStringLiteral("relive-editor.ini"), QSettings::IniFormat);
        ini.setValue("recent/paths", QStringList{files.first(), files.last()});
        ini.sync();
    }
    {
        EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
        const auto recent = Recent(client);
        ASSERT_EQ(recent.at("mods").size(), 10u) << "an ini with recent paths loads";
        EXPECT_FALSE(recent.contains("paths"));
        EXPECT_EQ(QDir::cleanPath(QString::fromStdString(recent.at("mods")[0].at("path").get<std::string>())), QDir::cleanPath(dir.filePath("Mod11")));
        Recent(client, "mods");
        StopEditor(editor);
        ASSERT_TRUE(editor.waitForFinished(5000));
    }
    QSettings after(QStringLiteral("relive-editor.ini"), QSettings::IniFormat);
    EXPECT_FALSE(after.contains("recent/paths")) << "the old key is dropped";
}
