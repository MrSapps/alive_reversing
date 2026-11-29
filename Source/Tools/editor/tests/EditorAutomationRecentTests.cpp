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

TEST(EditorRecent, OpenedPathsAndModsAreListedWithFullPathsMostRecentFirstAndGoneOnesAreDisabled)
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
    const QString a = dir.filePath("first/path.json");
    const QString b = dir.filePath("second/path.json");
    QDir().mkpath(dir.filePath("first"));
    QDir().mkpath(dir.filePath("second"));
    ASSERT_TRUE(QFile::copy(fixture, a));
    ASSERT_TRUE(QFile::copy(fixture, b));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", a.toStdString()}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", b.toStdString()}}).value("ok", false));

    auto recent = Recent(client);
    ASSERT_EQ(recent.at("paths").size(), 2u) << recent.dump();
    EXPECT_EQ(recent.at("paths")[0].at("path").get<std::string>(), b.toStdString()) << "the latest first, as a full path";
    EXPECT_EQ(recent.at("paths")[1].at("path").get<std::string>(), a.toStdString());
    EXPECT_TRUE(recent.at("paths")[0].at("exists").get<bool>());

    // The File menu has them: the text is the full path
    auto actions = Actions(client);
    const auto first = actions.find("actionRecent_paths_menuRecentPaths_0");
    ASSERT_NE(first, actions.end());
    EXPECT_EQ(first->second.at("text").get<std::string>(), b.toStdString());
    EXPECT_TRUE(first->second.at("enabled").get<bool>());

    // A file that is gone stays listed but disabled
    ASSERT_TRUE(QFile::remove(a));
    recent = Recent(client);
    EXPECT_FALSE(recent.at("paths")[1].at("exists").get<bool>());
    actions = Actions(client);
    ASSERT_NE(actions.find("actionRecent_paths_menuRecentPaths_1"), actions.end());
    EXPECT_FALSE(actions["actionRecent_paths_menuRecentPaths_1"].at("enabled").get<bool>());

    // Opening again moves it to the front, and a mod is remembered too
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", b.toStdString()}}).value("ok", false));
    ASSERT_TRUE(CreateNewMod(client, dir.filePath("MyMod"), "My Mod", "Tester"));
    recent = Recent(client);
    ASSERT_EQ(recent.at("mods").size(), 1u);
    EXPECT_EQ(QDir::cleanPath(QString::fromStdString(recent.at("mods")[0].at("path").get<std::string>())), QDir::cleanPath(dir.filePath("MyMod")));
    EXPECT_TRUE(recent.at("mods")[0].at("exists").get<bool>());
    actions = Actions(client);
    EXPECT_NE(actions.find("actionClearRecent_mods_menuRecentMods"), actions.end());

    // Clear
    recent = Recent(client, "paths");
    EXPECT_EQ(recent.at("paths").size(), 0u);
    EXPECT_EQ(recent.at("mods").size(), 1u);
    Recent(client, "mods");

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
    for (int i = 0; i < 12; ++i)
    {
        QDir().mkpath(dir.filePath(QString("p%1").arg(i)));
        files << dir.filePath(QString("p%1/path.json").arg(i));
        ASSERT_TRUE(QFile::copy(fixture, files.last()));
    }
    {
        EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
        Recent(client, "paths");
        for (const QString& f : files)
        {
            ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", f.toStdString()}}).value("ok", false));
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
