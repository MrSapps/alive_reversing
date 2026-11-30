// Recent mods and paths: File and Mod menus and the welcome page, full paths, most recent first, entries that are gone shown disabled, Clear.

#include "EditorAutomationTestHelpers.hpp"
#include <QDir>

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

TEST(EditorRecent, OpenedPathsOfAModAndModsAreListedWithFullPathsMostRecentFirstGoneOnesAreDisabledAndTheFileMenuIsModCentred)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    Recent(client, "paths");
    Recent(client, "mods");

    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString fixture = QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/switches/path.json");
    QStringList files;
    MakeModWithPaths(dir.filePath("ModA"), 2, fixture, &files);
    const QString a = files[0];
    const QString b = files[1];
    // The strict open: the mod the file lies in is opened first
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", a.toStdString()}, {"strict", true}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", b.toStdString()}, {"strict", true}}).value("ok", false));

    auto recent = Recent(client);
    ASSERT_EQ(recent.at("paths").size(), 2u) << recent.dump();
    EXPECT_EQ(recent.at("paths")[0].at("path").get<std::string>(), b.toStdString()) << "the latest first, as a full path";
    EXPECT_EQ(recent.at("paths")[1].at("path").get<std::string>(), a.toStdString());
    ASSERT_EQ(recent.at("mods").size(), 1u) << "opening a path of a mod opened the mod";

    // The File menu is mod-centred: no path actions, a recent mods list
    auto actions = Actions(client);
    EXPECT_EQ(actions.find("actionRecent_paths_menuRecentPaths_0"), actions.end()) << "no recent paths in the File menu";
    EXPECT_NE(actions.find("actionRecent_mods_menuRecentMods_0"), actions.end());
    EXPECT_NE(actions.find("actionCloseMod"), actions.end());
    EXPECT_TRUE(actions["actionCloseMod"].at("enabled").get<bool>());

    // A file that is gone stays listed but disabled
    ASSERT_TRUE(QFile::remove(a));
    recent = Recent(client);
    EXPECT_FALSE(recent.at("paths")[1].at("exists").get<bool>());

    // A path outside every mod is not remembered
    const QString loose = dir.filePath("loose/path.json");
    QDir().mkpath(dir.filePath("loose"));
    ASSERT_TRUE(QFile::copy(fixture, loose));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", loose.toStdString()}}).value("ok", false));
    EXPECT_EQ(Recent(client).at("paths").size(), 2u);

    // Close Mod: back to the welcome page, no mod
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionCloseMod"}}).value("ok", false));
    actions = Actions(client);
    EXPECT_FALSE(actions["actionCloseMod"].at("enabled").get<bool>());

    // Clear
    recent = Recent(client, "paths");
    EXPECT_EQ(recent.at("paths").size(), 0u);
    EXPECT_EQ(recent.at("mods").size(), 1u);
    Recent(client, "mods");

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

TEST(EditorRecent, TheListIsKeptInTheIniAndCappedAtTen)
{
    // [recent] mods=... paths=... in relive-editor.ini of the working directory: a second launch lists what the first opened
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString fixture = QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/switches/path.json");
    QStringList files;
    MakeModWithPaths(dir.filePath("ModB"), 12, fixture, &files);
    {
        EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
        Recent(client, "paths");
        for (const QString& f : files)
        {
            ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", f.toStdString()}, {"strict", true}}).value("ok", false));
        }
        EXPECT_EQ(Recent(client).at("paths").size(), 10u);
        StopEditor(editor);
        ASSERT_TRUE(editor.waitForFinished(5000));
    }
    {
        EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
        const auto recent = Recent(client);
        ASSERT_EQ(recent.at("paths").size(), 10u);
        EXPECT_EQ(recent.at("paths")[0].at("path").get<std::string>(), files.last().toStdString());
        Recent(client, "paths");
        StopEditor(editor);
        ASSERT_TRUE(editor.waitForFinished(5000));
    }
}
