// A level's own values (its level_info.json) are a document of their own: shown in the Level panel when the level's node is selected in the mod tree, with their own undo history, dirty
// state (on the node), save, recovery copy and close prompt; every open path of the level shows them at once.

#include "EditorAutomationTestHelpers.hpp"
#include <QDir>
#include <QFile>

using namespace AutomationTest;

static std::string ReadAll(const QString& fileName)
{
    QFile f(fileName);
    EXPECT_TRUE(f.open(QIODevice::ReadOnly)) << fileName.toStdString();
    return f.readAll().toStdString();
}

static void WriteAll(const QString& fileName, const std::string& text)
{
    QDir().mkpath(QFileInfo(fileName).absolutePath());
    QFile f(fileName);
    ASSERT_TRUE(f.open(QIODevice::WriteOnly | QIODevice::Truncate)) << fileName.toStdString();
    f.write(text.data(), static_cast<qint64>(text.size()));
}

static const char* kLevelInfo = R"({
    "background_music": 3,
    "mudokons": {"bad_ending": 200, "good_ending": 100, "in_level": 20, "total": 250},
    "paths": [{"path_id": "1"}],
    "reverb": 5,
    "some_future_key": {"kept": true}
})";

// The text of every row of a tree (all depths)
static void CollectTexts(const nlohmann::json& items, std::vector<std::string>& out)
{
    for (const auto& item : items)
    {
        out.push_back(item.value("text", std::string()));
        if (item.contains("children"))
        {
            CollectTexts(item.at("children"), out);
        }
    }
}

static std::vector<std::string> TreeTexts(AutomationClient& client, const char* target)
{
    std::vector<std::string> out;
    const auto resp = client.Call({{"cmd", "get_tree_items"}, {"target", target}});
    EXPECT_TRUE(resp.value("ok", false));
    CollectTexts(resp.at("result").at("items"), out);
    return out;
}

static bool Has(const std::vector<std::string>& texts, const std::string& text)
{
    return std::find(texts.begin(), texts.end(), text) != texts.end();
}

static nlohmann::json LevelState(AutomationClient& client)
{
    const auto resp = client.Call({{"cmd", "level_state"}});
    EXPECT_TRUE(resp.value("ok", false));
    return resp.at("result");
}

static nlohmann::json PathsLevelValues(AutomationClient& client)
{
    const auto resp = client.Call({{"cmd", "level_values"}});
    EXPECT_TRUE(resp.value("ok", false));
    return resp.at("result");
}

static bool SetLevelRow(AutomationClient& client, const char* row, int value)
{
    if (!client.Call({{"cmd", "click_tree_item"}, {"target", "levelPropertyEditor"}, {"row_text", row}}).value("ok", false))
    {
        return false;
    }
    const auto resp = client.Call({{"cmd", "set_value"}, {"target", std::string("propertyEditor_") + row}, {"value", value}});
    if (!resp.value("ok", false))
    {
        ADD_FAILURE() << resp.dump();
    }
    return resp.value("ok", false);
}

// A mod with the level MI and one path open, and a second path of the level opened too; the level_info.json has values.
struct LevelSetup final
{
    QTemporaryDir mDir;
    QString mMod;
    QString mLevelInfo;
    QString mFirstPath;
    QString mSecondPath;
};

static bool SetUpLevel(AutomationClient& client, LevelSetup& s)
{
    if (!s.mDir.isValid())
    {
        return false;
    }
    s.mMod = s.mDir.filePath("Mod");
    if (!CreateModWithLevelAndOpenPath(client, s.mMod))
    {
        return false;
    }
    const QString levelDir = s.mMod + "/levels/MI";
    s.mLevelInfo = levelDir + "/level_info.json";
    for (const QString& sub : QDir(levelDir).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
    {
        if (QFile::exists(levelDir + "/" + sub + "/path.json"))
        {
            s.mFirstPath = levelDir + "/" + sub + "/path.json";
        }
    }
    if (s.mFirstPath.isEmpty())
    {
        ADD_FAILURE() << "no path in the new level";
        return false;
    }
    s.mSecondPath = levelDir + "/77/path.json";
    QDir().mkpath(levelDir + "/77");
    if (!QFile::copy(s.mFirstPath, s.mSecondPath))
    {
        ADD_FAILURE() << "could not copy the path";
        return false;
    }
    WriteAll(s.mLevelInfo, kLevelInfo);
    return client.Call({{"cmd", "open_path"}, {"path", s.mSecondPath.toStdString()}}).value("ok", false);
}

TEST(EditorLevel, AValueIsEditedUndoneRedoneSavedAndEveryPathOfTheLevelShowsIt)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    LevelSetup setup;
    ASSERT_TRUE(SetUpLevel(client, setup));
    const std::string pathBefore = ReadAll(setup.mFirstPath);

    // Selecting the level's node shows its values
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "MI"}, {"double_click", true}}).value("ok", false));
    auto state = LevelState(client);
    ASSERT_TRUE(state.value("shown", false));
    EXPECT_TRUE(state.value("current", false));
    EXPECT_EQ(state.value("level", std::string()), "MI");
    EXPECT_EQ(state.value("reverb", -1), 5);
    EXPECT_EQ(state.value("backgroundMusic", -1), 3);
    EXPECT_EQ(state.value("mudsTotal", -1), 250);
    EXPECT_EQ(state.value("readOnlyReason", std::string("x")), "");
    EXPECT_FALSE(state.value("dirty", true));
    EXPECT_TRUE(Has(TreeTexts(client, "levelPropertyEditor"), "Reverb"));
    EXPECT_TRUE(Has(TreeTexts(client, "levelPropertyEditor"), "Background music"));

    // Both open paths show the values the file has
    EXPECT_EQ(PathsLevelValues(client).value("reverb", -1), 5);
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", setup.mFirstPath.toStdString()}}).value("ok", false));
    EXPECT_EQ(PathsLevelValues(client).value("reverb", -1), 5);
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "MI"}, {"double_click", true}}).value("ok", false));

    // An edit: one undo step with its own history text, the node and the path show it
    ASSERT_TRUE(SetLevelRow(client, "Reverb", 9));
    state = LevelState(client);
    EXPECT_EQ(state.value("reverb", -1), 9);
    EXPECT_TRUE(state.value("dirty", false));
    EXPECT_EQ(state.value("undoText", std::string()), "Change property Reverb from 5 to 9");
    EXPECT_TRUE(Has(TreeTexts(client, "modTreeWidget"), "MI *")) << "the level's node does not say it has unsaved changes";
    EXPECT_EQ(PathsLevelValues(client).value("reverb", -1), 9) << "the open path does not show the new value";
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", setup.mSecondPath.toStdString()}}).value("ok", false));
    EXPECT_EQ(PathsLevelValues(client).value("reverb", -1), 9) << "the other open path does not show the new value";
    // ... and its panel rows
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "@visible:treeWidget"}, {"row_text", "Level: reverb"}}).value("ok", false));

    // The Level panel is what Undo and Redo act on while the level is what was selected last
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "MI *"}, {"double_click", true}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    state = LevelState(client);
    EXPECT_EQ(state.value("reverb", -1), 5);
    EXPECT_FALSE(state.value("dirty", true)) << "undone back to the saved state: clean again";
    EXPECT_TRUE(Has(TreeTexts(client, "modTreeWidget"), "MI"));
    EXPECT_EQ(PathsLevelValues(client).value("reverb", -1), 5);
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_redo"}}).value("ok", false));
    EXPECT_EQ(LevelState(client).value("reverb", -1), 9);
    EXPECT_TRUE(LevelState(client).value("dirty", false));

    // Save (with the level current) writes its level_info.json, keeps its other keys, and nothing else
    ASSERT_TRUE(SetLevelRow(client, "Background music", 4));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_save_path"}}).value("ok", false));
    state = LevelState(client);
    EXPECT_FALSE(state.value("dirty", true));
    EXPECT_TRUE(Has(TreeTexts(client, "modTreeWidget"), "MI"));
    const nlohmann::json saved = nlohmann::json::parse(ReadAll(setup.mLevelInfo));
    EXPECT_EQ(saved.value("reverb", -1), 9);
    EXPECT_EQ(saved.value("background_music", -1), 4);
    EXPECT_EQ(saved.at("mudokons").value("total", -1), 250);
    EXPECT_TRUE(saved.contains("paths")) << "the keys the editor does not edit are kept";
    EXPECT_TRUE(saved.at("some_future_key").value("kept", false));
    EXPECT_EQ(ReadAll(setup.mFirstPath), pathBefore) << "saving the level must not write a path";

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorLevel, ALevelOutsideTheOpenModIsReadOnlyAndSaysWhy)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    LevelSetup setup;
    ASSERT_TRUE(SetUpLevel(client, setup));

    // A path of another level that is not in the mod (like the base game's data)
    const QString baseLevel = setup.mDir.filePath("base/levels/ZZ");
    QDir().mkpath(baseLevel + "/3");
    ASSERT_TRUE(QFile::copy(setup.mFirstPath, baseLevel + "/3/path.json"));
    WriteAll(baseLevel + "/level_info.json", kLevelInfo);
    const std::string infoBefore = ReadAll(baseLevel + "/level_info.json");
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (baseLevel + "/3/path.json").toStdString()}}).value("ok", false));

    // Its values are shown with the path, as facts that say why they are not edited
    const auto values = PathsLevelValues(client);
    EXPECT_TRUE(values.value("known", false));
    EXPECT_EQ(values.value("reverb", -1), 5);
    EXPECT_NE(values.value("hint", std::string()).find("read only"), std::string::npos) << values.dump();

    // ... and the Level panel of the path's level has no editable rows
    ASSERT_TRUE(client.Call({{"cmd", "show_level"}, {"of_tab", true}}).value("ok", false));
    const auto state = LevelState(client);
    ASSERT_TRUE(state.value("shown", false));
    EXPECT_NE(state.value("readOnlyReason", std::string()), "");
    EXPECT_EQ(state.value("reverb", -1), 5);
    EXPECT_TRUE(Has(TreeTexts(client, "levelPropertyEditor"), "Reverb"));
    EXPECT_FALSE(client.Call({{"cmd", "click_tree_item"}, {"target", "levelPropertyEditor"}, {"row_text", "Reverb"}}).value("ok", true) &&
                 client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Reverb"}, {"value", 1}}).value("ok", false))
        << "a read only value has no editor";
    EXPECT_FALSE(LevelState(client).value("dirty", true));
    EXPECT_EQ(ReadAll(baseLevel + "/level_info.json"), infoBefore);

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorLevel, ALevelEditSurvivesACrashAndIsRecovered)
{
    EditorProcess first;
    AutomationClient firstClient;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(first, firstClient, socketName));
    const QString recoveryDir = first.RecoveryDirectory();
    LevelSetup setup;
    ASSERT_TRUE(SetUpLevel(firstClient, setup));
    ASSERT_TRUE(firstClient.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "MI"}, {"double_click", true}}).value("ok", false));
    ASSERT_TRUE(SetLevelRow(firstClient, "Reverb", 11));

    // A recovery copy of the level's values is written
    QElapsedTimer timer;
    timer.start();
    bool found = false;
    while (timer.elapsed() < 10000 && !found)
    {
        for (const QString& name : QDir(recoveryDir).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        {
            QFile info(QDir(recoveryDir).filePath(name + "/info.json"));
            if (info.open(QIODevice::ReadOnly) && info.readAll().contains("\"level\""))
            {
                found = true;
            }
        }
        QThread::msleep(25);
    }
    ASSERT_TRUE(found) << "no recovery copy of the level's values was written";
    const std::string onDisk = ReadAll(setup.mLevelInfo);
    first.Crash();
    EXPECT_EQ(ReadAll(setup.mLevelInfo), onDisk) << "the level_info.json is not written until a save";

    EditorProcess second;
    AutomationClient secondClient;
    ASSERT_TRUE(LaunchEditorAndConnect(second, secondClient, socketName, recoveryDir));
    QElapsedTimer wait;
    wait.start();
    bool offered = false;
    while (wait.elapsed() < 5000 && !offered)
    {
        offered = secondClient.Call({{"cmd", "get_state"}, {"target", "RecoveryDialog"}}).value("ok", false);
        QThread::msleep(50);
    }
    ASSERT_TRUE(offered) << "the editor did not offer to recover";
    // The dialog may list the path as well: recover every row that is there
    for (int i = 0; i < 4; ++i)
    {
        secondClient.Call({{"cmd", "click"}, {"target", "recoverButton_" + std::to_string(i)}}, 1000);
    }
    const auto state = LevelState(secondClient);
    ASSERT_TRUE(state.value("shown", false));
    EXPECT_EQ(state.value("reverb", -1), 11);
    EXPECT_TRUE(state.value("dirty", false)) << "a recovered level is modified and unsaved";
    EXPECT_EQ(ReadAll(setup.mLevelInfo), onDisk);

    // Save writes it
    ASSERT_TRUE(secondClient.Call({{"cmd", "click"}, {"target", "action_save_path"}}).value("ok", false));
    EXPECT_EQ(nlohmann::json::parse(ReadAll(setup.mLevelInfo)).value("reverb", -1), 11);
    EXPECT_FALSE(LevelState(secondClient).value("dirty", true));

    StopEditor(second);
    ASSERT_TRUE(second.waitForFinished(5000));
}

TEST(EditorLevel, ClosingWithUnsavedLevelValuesAsksAndDiscardingLeavesTheFileAlone)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    LevelSetup setup;
    ASSERT_TRUE(SetUpLevel(client, setup));
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "MI"}, {"double_click", true}}).value("ok", false));
    ASSERT_TRUE(SetLevelRow(client, "Reverb", 2));
    const std::string onDisk = ReadAll(setup.mLevelInfo);

    // Cancel keeps the editor open
    {
        const int closeId = client.SendCommand({{"cmd", "close"}});
        ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "@active_modal_button:Cancel"}}).value("ok", false)) << "no prompt about the level's unsaved values";
        client.WaitForResponse(closeId, 5000);
        EXPECT_TRUE(LevelState(client).value("dirty", false));
    }
    // Discard quits and the file is as it was
    const int closeId = client.SendCommand({{"cmd", "close"}});
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "@active_modal_button:Discard"}}).value("ok", false));
    client.WaitForResponseUnlessDisconnected(closeId, 5000);
    ASSERT_TRUE(WaitForEditorExit(editor, 10000));
    EXPECT_EQ(ReadAll(setup.mLevelInfo), onDisk);
}

// Quitting with a game config and a level that both have unsaved changes: the window destroys its documents while its ui is still there (a document's undo stack signalling into a
// half destroyed window was a use after free at quit under ASan, which makes the editor's exit code non zero)
TEST(EditorLevel, QuittingWithAnUnsavedGameConfigAndAnUnsavedLevelExitsCleanlyWhetherSavedOrDiscarded)
{
    for (const bool save : {false, true})
    {
        EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
        LevelSetup setup;
        ASSERT_TRUE(SetUpLevel(client, setup));
        ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}, {"double_click", true}}).value("ok", false));
        ASSERT_TRUE(client.Call({{"cmd", "game_add_switch"}, {"name", "quit_test"}}).at("result").value("ok", false));
        ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "MI"}, {"double_click", true}}).value("ok", false));
        ASSERT_TRUE(SetLevelRow(client, "Reverb", 2));
        ASSERT_TRUE(client.Call({{"cmd", "game_state"}}).at("result").value("dirty", false)) << "the game config has unsaved changes";
        ASSERT_TRUE(LevelState(client).value("dirty", false)) << "the level has unsaved changes";
        const std::string levelOnDisk = ReadAll(setup.mLevelInfo);

        // One prompt for all of it (paths, levels and the game config)
        const int closeId = client.SendCommand({{"cmd", "close"}});
        ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", save ? "@active_modal_button:Save" : "@active_modal_button:Discard"}}).value("ok", false)) << "no prompt about the unsaved changes";
        client.WaitForResponseUnlessDisconnected(closeId, 5000);
        ASSERT_TRUE(WaitForEditorExit(editor, 10000));
        EXPECT_EQ(editor.exitStatus(), QProcess::NormalExit);
        EXPECT_EQ(editor.exitCode(), 0) << "the editor did not exit cleanly (ASan reports make the exit code non zero)";
        if (save)
        {
            EXPECT_NE(ReadAll(setup.mLevelInfo), levelOnDisk) << "Save wrote the level's values";
            EXPECT_NE(ReadAll(setup.mMod + "/game_config.json").find("quit_test"), std::string::npos) << "Save wrote the game config";
        }
        else
        {
            EXPECT_EQ(ReadAll(setup.mLevelInfo), levelOnDisk);
        }
    }
}
