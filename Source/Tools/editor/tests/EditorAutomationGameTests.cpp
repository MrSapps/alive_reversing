// The game node of the mod tree: the mod's game_config.json as a document of its own (global switches, story rules, start and menus), and the switch fields that take a global name.

#include "EditorAutomationTestHelpers.hpp"
#include <QDir>
#include <QFile>
#include <QThread>
#include <functional>
#include <set>

using namespace AutomationTest;

namespace
{
    nlohmann::json Cmd(AutomationClient& client, const nlohmann::json& request)
    {
        const auto resp = client.Call(request);
        EXPECT_TRUE(resp.value("ok", false)) << request.dump() << " -> " << resp.dump();
        return resp.value("ok", false) ? resp.at("result") : nlohmann::json::object();
    }

    nlohmann::json GameState(AutomationClient& client)
    {
        return Cmd(client, {{"cmd", "game_state"}});
    }

    // false and the error text when the command's own answer says it was refused
    bool Accepted(AutomationClient& client, const nlohmann::json& request, std::string* error = nullptr)
    {
        const auto r = Cmd(client, request);
        if (error)
        {
            *error = r.value("error", std::string());
        }
        return r.value("ok", false);
    }

    bool WritePath(const QString& modDir, const QString& level, int id, const QByteArray& json)
    {
        QDir().mkpath(modDir + "/levels/" + level + "/" + QString::number(id));
        QFile f(modDir + "/levels/" + level + "/" + QString::number(id) + "/path.json");
        if (!f.open(QIODevice::WriteOnly) || f.write(json) < 0)
        {
            return false;
        }
        f.close();
        QFile info(modDir + "/levels/" + level + "/level_info.json");
        return info.open(QIODevice::WriteOnly) && info.write(QByteArray("{\"paths\":[{\"path_id\":\"1\"},{\"path_id\":\"2\"}]}")) >= 0;
    }

    QByteArray FixtureBytes(const char* relative)
    {
        QFile f(QStringLiteral(RELIVE_EDITOR_FIXTURES) + "/" + relative);
        f.open(QIODevice::ReadOnly);
        return f.readAll();
    }
} // namespace

TEST(EditorGame, TheGameNodeEditsGameConfigAsADocumentOfItsOwn)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("GameMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(CreateNewMod(client, modDir, "Game Mod", "Tester"));

    // The mod tree has the game node above the levels
    {
        const auto tree = Cmd(client, {{"cmd", "get_tree_items"}, {"target", "modTreeWidget"}});
        ASSERT_EQ(tree.at("items")[0].at("children").size(), 2u);
        EXPECT_EQ(tree.at("items")[0].at("children")[0].value("text", std::string()), "Game");
        EXPECT_EQ(tree.at("items")[0].at("children")[1].value("text", std::string()), "Levels");
        EXPECT_EQ(tree.at("items")[0].at("children")[0].at("children").size(), 7u) << "the game node's pages are its children";
    }
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}, {"double_click", true}}).value("ok", false));
    auto state = GameState(client);
    EXPECT_FALSE(state.at("dirty").get<bool>());
    EXPECT_TRUE(state.at("inherited").get<bool>()) << "no game_config.json of its own yet";
    EXPECT_FALSE(QFile::exists(modDir + "/game_config.json")) << "nothing is written until the first save";

    // Switches: add, refuse bad names, an edit is an undo step, the node says so
    std::string error;
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "beat_a"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "beat_b"}}));
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "beat_a"}}, &error));
    EXPECT_NE(error.find("already"), std::string::npos) << error;
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "9lives"}}, &error));
    state = GameState(client);
    EXPECT_TRUE(state.at("dirty").get<bool>());
    EXPECT_EQ(state.at("json").at("global_switches"), nlohmann::json::array({"beat_a", "beat_b"}));
    {
        const auto tree = Cmd(client, {{"cmd", "get_tree_items"}, {"target", "modTreeWidget"}});
        EXPECT_EQ(tree.at("items")[0].at("children")[0].value("text", std::string()), "Game *");
    }

    // Rules: a row, cells validated, a bad cell is refused and says why
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_row"}, {"table", "rules"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 1}, {"text", "necrum"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 2}, {"text", "mines"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 8}, {"text", "beat_a, 12"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 10}, {"text", "give healing 30; door open"}}));
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 8}, {"text", "nobody"}}, &error));
    EXPECT_NE(error.find("No global switch is declared"), std::string::npos) << error;
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 1}, {"text", "not a name!"}}, &error)) << "a level name is letters, digits and _";
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 8}, {"text", "300"}}, &error)) << "a level switch is 2 to 255";
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 10}, {"text", "fly away"}}, &error));
    state = GameState(client);
    const nlohmann::json rule = state.at("json").at("rules")[0];
    EXPECT_EQ(rule.at("on_arrive").at("level"), "necrum");
    EXPECT_EQ(rule.at("on_arrive").at("from"), "mines");
    EXPECT_EQ(rule.at("sets"), nlohmann::json::array({"beat_a", 12}));
    EXPECT_EQ(rule.at("abilities")[0].at("name"), "healing");
    EXPECT_EQ(rule.at("abilities")[0].at("ring_frames"), 30);
    EXPECT_EQ(rule.at("door"), "open");
    // A different trigger kind
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 0}, {"text", "on_camera"}}, &error)) << "an on_camera rule needs a path and a camera";
    EXPECT_NE(error.find("path"), std::string::npos) << error;

    // Start and flow, a list
    // a level no level has is accepted as typed and shown in red; a name that is not even a name is refused
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.level"}, {"text", "at lantis"}}, &error));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.level"}, {"text", "atlantis"}}));
    EXPECT_EQ(Cmd(client, {{"cmd", "game_flow"}}).at("unknownLevels"), nlohmann::json::array({"start.level"}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 2}, {"text", "atlantis"}}));
    EXPECT_FALSE(Cmd(client, {{"cmd", "game_table"}, {"table", "rules"}}).at("unknownLevels").empty());
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 2}, {"text", "mines"}}));
    EXPECT_TRUE(Cmd(client, {{"cmd", "game_table"}, {"table", "rules"}}).at("unknownLevels").empty());
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.level"}, {"text", "mines"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.path"}, {"text", "1"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.camera"}, {"text", "4"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "menu_level"}, {"text", "menu"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "credits_level"}, {"text", "credits"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "entry_greeting"}, {"text", "mines"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_row"}, {"table", "level_select"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "level_select"}, {"row", 0}, {"column", 0}, {"text", "Mines"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "level_select"}, {"row", 0}, {"column", 1}, {"text", "mines"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "level_select"}, {"row", 0}, {"column", 5}, {"text", "2712"}}));
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "level_select"}, {"row", 0}, {"column", 5}, {"text", "far"}}, &error));
    // An ending: a row, a condition, a first screen, flags, switches it clears, and a screen after a key press
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_row"}, {"table", "endings"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "endings"}, {"row", 0}, {"column", 0}, {"text", "good"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "endings"}, {"row", 0}, {"column", 1}, {"text", "good"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "endings"}, {"row", 0}, {"column", 3}, {"text", "credits"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "endings"}, {"row", 0}, {"column", 6}, {"text", "A.DDV, B.DDV"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "endings"}, {"row", 0}, {"column", 8}, {"text", "no"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "endings"}, {"row", 0}, {"column", 16}, {"text", "beat_b"}}));
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "endings"}, {"row", 0}, {"column", 1}, {"text", "lots"}}, &error)) << "a condition is a number, total or good";
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "endings"}, {"row", 0}, {"column", 16}, {"text", "unknown_one"}}, &error));
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_add_row"}, {"table", "ending_steps"}}, &error)) << "no ending is selected";
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_select_ending"}, {"row", 0}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_row"}, {"table", "ending_steps"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "ending_steps"}, {"row", 0}, {"column", 0}, {"text", "mines"}}));
    state = GameState(client);
    const nlohmann::json ending = state.at("json").at("endings")[0];
    EXPECT_EQ(ending.at("when").at("rescued_at_least"), "good");
    EXPECT_EQ(ending.at("go").at("level"), "credits");
    EXPECT_EQ(ending.at("go").at("movies"), nlohmann::json::array({"A.DDV", "B.DDV"}));
    EXPECT_EQ(ending.at("abe_invincible"), false);
    EXPECT_EQ(ending.at("clears"), nlohmann::json::array({"beat_b"}));
    EXPECT_EQ(ending.at("then")[0].at("go").at("level"), "mines");
    // The endings page is the list (name and condition) with a details form for the selected row: an edit of the form is an edit of the same document
    EXPECT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "gameEndingField_9"}, {"value", "yes"}}).value("ok", false)) << "the infinite throwables field is in the form";
    EXPECT_EQ(GameState(client).at("json").at("endings")[0].at("infinite_throwables"), true);
    EXPECT_TRUE(client.Call({{"cmd", "get_state"}, {"target", "gameEndingsSplitter"}}).value("ok", false)) << "the endings and the screens are side by side";

    // Rename updates every usage; delete is refused while used, allowed when not
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_rename_switch"}, {"from", "beat_a"}, {"to", "beat_z"}}));
    state = GameState(client);
    EXPECT_EQ(state.at("json").at("rules")[0].at("sets")[0], "beat_z");
    EXPECT_TRUE(state.at("pending_path_renames").empty()) << "a switch added in this session is not in any file yet: renaming it changes no path";
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_delete_switch"}, {"name", "beat_z"}}, &error));
    EXPECT_NE(error.find("used"), std::string::npos);
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_delete_switch"}, {"name", "beat_b"}}, &error)) << "the ending clears it";
    EXPECT_EQ(Cmd(client, {{"cmd", "game_usages"}, {"name", "beat_z"}}).at("usages").size(), 1u);

    // Save: the file is the document, with the keys the editor has no table for left alone; the node is clean
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}}));
    state = GameState(client);
    EXPECT_FALSE(state.at("dirty").get<bool>());
    EXPECT_FALSE(state.at("inherited").get<bool>());
    QFile f(modDir + "/game_config.json");
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    EXPECT_EQ(nlohmann::json::parse(f.readAll().toStdString()), state.at("json"));
    EXPECT_EQ(Cmd(client, {{"cmd", "game_table"}, {"table", "level_select"}}).at("rows")[0][5], "2712");

    // Undo: the real Undo action acts on the game document while it is what was selected last
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}, {"double_click", true}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    state = GameState(client);
    EXPECT_TRUE(state.at("dirty").get<bool>());
    EXPECT_EQ(state.at("json").at("global_switches")[0], "beat_a") << "the undo is of the last edit: the rename";
    EXPECT_EQ(state.at("pending_path_renames"), nlohmann::json::array({nlohmann::json::array({"beat_z", "beat_a"})})) << "the files were saved with the new name: the next save puts the old one back";
    for (int i = 0; i < 40 && Cmd(client, {{"cmd", "game_state"}}).at("undo_text").get<std::string>() != ""; ++i)
    {
        ASSERT_TRUE(client.Call({{"cmd", "game_undo"}}).value("ok", false));
    }
    state = GameState(client);
    EXPECT_EQ(state.at("json").at("global_switches"), nlohmann::json::array()) << "everything undone back to the inherited config";
    EXPECT_TRUE(state.at("pending_path_renames").empty()) << "(the switch is not in the config any more: nothing to put back)";

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorGame, APathOpenedAfterARenameShowsTheNewNameAndAnUndoAfterTheSavePutsTheFilesBack)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("LateMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(CreateNewMod(client, modDir, "Late Mod", "Tester"));
    ASSERT_TRUE(WritePath(modDir, "mines", 1, FixtureBytes("game/path.json")));
    const QString file = modDir + "/levels/mines/1/path.json";
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}, {"double_click", true}}).value("ok", false));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "beat_a"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}})); // (a switch is tied to the paths that name it once it is saved)
    const auto fileHas = [&](const char* text)
    {
        QFile f(file);
        EXPECT_TRUE(f.open(QIODevice::ReadOnly));
        return f.readAll().indexOf(text) != -1;
    };
    const auto modelHas = [&](const char* text)
    {
        return Cmd(client, {{"cmd", "get_model_json"}}).dump().find(text) != std::string::npos;
    };

    // The rename is not saved yet; the path is opened now: it already shows the new name (and is modified)
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_rename_switch"}, {"from", "beat_a"}, {"to", "beat_x"}}));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", file.toStdString()}}).value("ok", false));
    EXPECT_TRUE(modelHas("beat_x"));
    EXPECT_FALSE(modelHas("beat_a"));
    EXPECT_TRUE(fileHas("beat_a")) << "the file is as it was";
    // Undoing the rename changes the open tab back
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_undo"}}));
    EXPECT_TRUE(modelHas("beat_a"));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_redo"}}));
    EXPECT_TRUE(modelHas("beat_x"));
    // Close the tab without saving it (the unsaved prompt is answered by the watchdog as Cancel, so the tab is closed by discarding through the model's own undo: undo the rename step of the tab)
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_save_path"}}).value("ok", false));
    EXPECT_TRUE(fileHas("beat_x")) << "the tab was saved: the file has the new name";
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}}));
    // After a save of the game config, an undo of the rename is a difference to what the files have
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_undo"}}));
    const auto state = GameState(client);
    EXPECT_EQ(state.at("pending_path_renames")[0], nlohmann::json::array({"beat_x", "beat_a"}));
    EXPECT_TRUE(modelHas("beat_a")) << "the open tab follows the undo";
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_redo"}}));
    EXPECT_TRUE(state.at("pending_path_renames").size() == 1u);

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorGame, AnUndoOfASavedRenameWritesTheClosedFilesBackOnTheNextSave)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("BackMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(CreateNewMod(client, modDir, "Back Mod", "Tester"));
    ASSERT_TRUE(WritePath(modDir, "mines", 1, FixtureBytes("game/path.json")));
    const QString file = modDir + "/levels/mines/1/path.json";
    const auto fileHas = [&](const char* text)
    {
        QFile f(file);
        EXPECT_TRUE(f.open(QIODevice::ReadOnly));
        return f.readAll().indexOf(text) != -1;
    };
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}, {"double_click", true}}).value("ok", false));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "beat_a"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}})); // (a switch is tied to the paths that name it once it is saved)
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_rename_switch"}, {"from", "beat_a"}, {"to", "beat_x"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}}));
    EXPECT_TRUE(fileHas("beat_x"));
    EXPECT_FALSE(fileHas("beat_a"));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_undo"}}));
    EXPECT_TRUE(fileHas("beat_x")) << "nothing is written before the next save";
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}}));
    EXPECT_TRUE(fileHas("beat_a")) << "the file is back";
    EXPECT_FALSE(fileHas("beat_x"));
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorGame, ARenameChangesOpenPathsAtOnceAndClosedFilesWhenTheGameConfigIsSaved)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("RenameMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(CreateNewMod(client, modDir, "Rename Mod", "Tester"));
    const QByteArray fixture = FixtureBytes("game/path.json");
    ASSERT_FALSE(fixture.isEmpty());
    ASSERT_TRUE(WritePath(modDir, "mines", 1, fixture));
    QDir().mkpath(modDir + "/levels/mines/2");
    {
        QFile f(modDir + "/levels/mines/2/path.json");
        ASSERT_TRUE(f.open(QIODevice::WriteOnly));
        f.write(fixture);
    }

    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}, {"double_click", true}}).value("ok", false));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "beat_a"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}})); // (a switch is tied to the paths that name it once it is saved)
    // path 1 is open, path 2 is only a file: the usages say where
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (modDir + "/levels/mines/1/path.json").toStdString()}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}, {"double_click", true}}).value("ok", false));
    const auto usages = Cmd(client, {{"cmd", "game_usages"}, {"name", "beat_a"}}).at("usages");
    EXPECT_EQ(usages.size(), 2u) << usages.dump() << ": the open path (done switch and movie switches: 2 places), the closed file (the same 2)";
    std::string error;
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_delete_switch"}, {"name", "beat_a"}}, &error)) << "named by paths";

    ASSERT_TRUE(Accepted(client, {{"cmd", "game_rename_switch"}, {"from", "beat_a"}, {"to", "beat_x"}}));
    // the open tab changed now, as an edit of its own (the tab is modified)
    const auto model = Cmd(client, {{"cmd", "get_model_json"}});
    const std::string text = model.dump();
    EXPECT_NE(text.find("beat_x"), std::string::npos) << "the open path names the new switch";
    EXPECT_EQ(text.find("beat_a"), std::string::npos);
    // the closed file is only changed when the game config is saved
    {
        QFile f(modDir + "/levels/mines/2/path.json");
        ASSERT_TRUE(f.open(QIODevice::ReadOnly));
        EXPECT_NE(f.readAll().indexOf("beat_a"), -1);
    }
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}}));
    {
        QFile f(modDir + "/levels/mines/2/path.json");
        ASSERT_TRUE(f.open(QIODevice::ReadOnly));
        const QByteArray data = f.readAll();
        EXPECT_EQ(data.indexOf("beat_a"), -1);
        EXPECT_NE(data.indexOf("beat_x"), -1);
    }
    // The open tab was saved in the same operation (its file and the game config cannot disagree)
    {
        QFile f(modDir + "/levels/mines/1/path.json");
        ASSERT_TRUE(f.open(QIODevice::ReadOnly));
        const QByteArray data = f.readAll();
        EXPECT_EQ(data.indexOf("beat_a"), -1);
        EXPECT_NE(data.indexOf("beat_x"), -1);
    }
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_delete_switch"}, {"name", "beat_x"}}, &error)) << "the open path still names it";

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// ---- Random operations on the game node ---------------------------------------------------------

#include <random>
#include <QThread>

TEST(EditorRandomGui, RandomGameConfigOperationsKeepTheTablesEqualToTheDocumentSaveRoundTripAndSurviveAKill)
{
    const QByteArray seedText = qgetenv("EDITOR_GUI_FUZZ_SEED");
    const QByteArray stepsText = qgetenv("EDITOR_GUI_FUZZ_STEPS");
    const unsigned seed = seedText.isEmpty() ? 20261129u : seedText.toUInt();
    const int steps = stepsText.isEmpty() ? 80 : stepsText.toInt();
    std::fprintf(stderr, "[game fuzz] seed %u steps %d\n", seed, steps);
    SCOPED_TRACE("seed " + std::to_string(seed));
    std::mt19937 rng(seed);
    const auto rnd = [&](int lo, int hi)
    {
        return std::uniform_int_distribution<int>(lo, hi)(rng);
    };

    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString modDir = dir.filePath("FuzzMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    const QString recoveryDir = editor.RecoveryDirectory();
    ASSERT_TRUE(CreateNewMod(client, modDir, "Fuzz Mod", "Tester"));
    // a path of the mod that names the global switch beat_a (a Glukkon's done switch, and the bird portal's movie switches)
    ASSERT_TRUE(WritePath(modDir, "mines", 1, FixtureBytes("game/path.json")));
    const QString pathFile = modDir + "/levels/mines/1/path.json";
    bool tabOpen = false;
    ASSERT_TRUE(client.Call({{"cmd", "game_show"}}).value("ok", false));
    // beat_a is declared and saved: the path is tied to that switch
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "beat_a"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}}));
    int beatId = 0;
    const nlohmann::json initial = GameState(client);
    for (const auto& r : initial.at("names"))
    {
        beatId = r[1] == "beat_a" ? r[0].get<int>() : beatId;
    }
    ASSERT_GT(beatId, 0);

    static const char* const kNames[] = {"beat_a", "beat_b", "beat_c", "story_x", "story_y", "done", "q1", "q2"};
    static const char* const kLevels[] = {"mines", "necrum", "feeco_depot", "menu", "credits", "scrabania"};
    const auto pickName = [&]() { return std::string(kNames[rnd(0, 7)]); };
    const auto pickLevel = [&]() { return std::string(kLevels[rnd(0, 5)]); };
    static const char* const kTables[] = {"rules", "level_select", "demos", "movie_select"};

    const auto check = [&](const std::string& when)
    {
        SCOPED_TRACE(when);
        const nlohmann::json state = GameState(client);
        const nlohmann::json& j = state.at("json");
        // names: valid and unique; every name a rule or ending uses is declared
        std::set<std::string> declared;
        for (const auto& n : j.at("global_switches"))
        {
            EXPECT_TRUE(declared.insert(n.get<std::string>()).second) << "duplicate switch " << n;
        }
        for (const char* arrayKey : {"rules", "endings"})
        {
            if (!j.contains(arrayKey))
            {
                continue;
            }
            for (const auto& item : j.at(arrayKey))
            {
                for (const char* key : {"when", "unless", "sets", "clears"})
                {
                    if (item.contains(key))
                    {
                        for (const auto& v : item.at(key))
                        {
                            if (v.is_string())
                            {
                                EXPECT_TRUE(declared.count(v.get<std::string>())) << v << " is used by " << arrayKey << " but not declared";
                            }
                        }
                    }
                }
            }
        }
        for (const char* table : {"rules", "level_select", "demos", "movie_select", "endings", "ending_steps"})
        {
            const nlohmann::json t = Cmd(client, {{"cmd", "game_table"}, {"table", table}});
            EXPECT_EQ(t.at("rows"), t.at("shown")) << "the " << table << " table does not show what the document has";
        }
        const nlohmann::json flow = Cmd(client, {{"cmd", "game_flow"}});
        nlohmann::json doc = flow.at("document");
        for (int i : {2, 3}) // (start.path and start.camera: an absent number shows as 0)
        {
            if (doc[static_cast<size_t>(i)] == "")
            {
                doc[static_cast<size_t>(i)] = "0"; // an absent number shows as 0
            }
        }
        EXPECT_EQ(doc, flow.at("shown")) << "the flow widgets do not show what the document has";
        // The path that names beat_a: its name follows the renames, in the open tab at once
        std::string expected = "beat_a";
        for (const auto& r : state.at("names"))
        {
            if (r[0].get<int>() == beatId)
            {
                expected = r[1].get<std::string>();
            }
        }
        if (tabOpen)
        {
            const auto model = Cmd(client, {{"cmd", "get_model_json"}}).at("json");
            const nlohmann::json mj = model.is_string() ? nlohmann::json::parse(model.get<std::string>()) : model;
            for (const auto& camera : mj.at("map").at("cameras"))
            {
                for (const auto& o : camera.at("map_objects"))
                {
                    if (o.at("tlv_type") == "glukkon")
                    {
                        EXPECT_EQ(o.at("done_switch").dump(), nlohmann::json(expected).dump()) << "the open path does not follow the renames";
                    }
                }
            }
        }
    };

    std::vector<std::string> trace;
    check("opened");
    for (int step = 0; step < steps && !::testing::Test::HasFailure(); ++step)
    {
        const nlohmann::json state = GameState(client);
        const nlohmann::json& j = state.at("json");
        const std::vector<std::string> names = [&]() {
            std::vector<std::string> out;
            for (const auto& n : j.at("global_switches")) { out.push_back(n.get<std::string>()); }
            return out;
        }();
        const int what = rnd(0, 15);
        std::string desc = "step " + std::to_string(step) + " op " + std::to_string(what);
        switch (what)
        {
            case 15:
                if (tabOpen)
                {
                    // the path is saved: while the game config has renames that are not saved it is saved in the same operation
                    const nlohmann::json pending = GameState(client).at("pending_path_renames");
                    client.Call({{"cmd", "focus"}, {"target", "@visible:graphicsView"}});
                    if (client.Call({{"cmd", "click"}, {"target", "action_save_path"}}).value("ok", false))
                    {
                        const nlohmann::json after = GameState(client);
                        if (!pending.empty())
                        {
                            EXPECT_TRUE(after.at("pending_path_renames").empty()) << "a path saved with renames pending must save the game config too";
                            QFile cf(modDir + "/game_config.json");
                            EXPECT_TRUE(cf.open(QIODevice::ReadOnly));
                            EXPECT_EQ(nlohmann::json::parse(cf.readAll().toStdString()).dump(), after.at("json").dump()) << "the game config on disk is not the document after saving the path";
                        }
                    }
                    desc += " save path";
                }
                break;
            case 14:
                if (!tabOpen && client.Call({{"cmd", "open_path"}, {"path", pathFile.toStdString()}}).value("ok", false))
                {
                    tabOpen = true;
                    desc += " open path";
                }
                break;
            case 0:
            {
                const std::string n = pickName();
                Accepted(client, {{"cmd", "game_add_switch"}, {"name", n}});
                desc += " add " + n;
                break;
            }
            case 1:
                if (!names.empty())
                {
                    const std::string from = names[static_cast<size_t>(rnd(0, static_cast<int>(names.size()) - 1))];
                    const std::string to = pickName();
                    Accepted(client, {{"cmd", "game_rename_switch"}, {"from", from}, {"to", to}});
                    desc += " rename " + from + " " + to;
                }
                break;
            case 2:
                if (!names.empty())
                {
                    const std::string n = names[static_cast<size_t>(rnd(0, static_cast<int>(names.size()) - 1))];
                    Accepted(client, {{"cmd", "game_delete_switch"}, {"name", n}});
                    desc += " delete " + n;
                }
                break;
            case 3:
            case 4:
            {
                const std::string table = kTables[rnd(0, 3)];
                Accepted(client, {{"cmd", "game_add_row"}, {"table", table}});
                desc += " addrow " + table;
                break;
            }
            case 5:
            {
                const std::string table = kTables[rnd(0, 3)];
                const int rows = static_cast<int>(j.contains(table) ? j.at(table).size() : 0);
                if (rows > 0 && rnd(0, 3) == 0)
                {
                    Accepted(client, {{"cmd", "game_delete_row"}, {"table", table}, {"row", rnd(0, rows - 1)}});
                    desc += " delrow " + table;
                }
                break;
            }
            case 6:
            case 7:
            {
                // a cell of the rules: sometimes right, sometimes wrong
                const int rows = static_cast<int>(j.contains("rules") ? j.at("rules").size() : 0);
                if (rows > 0)
                {
                    const int row = rnd(0, rows - 1);
                    const int col = rnd(0, 10);
                    std::string text;
                    switch (col)
                    {
                        case 0: text = std::vector<std::string>{"on_arrive", "while_in", "while_going_to", "on_door", "on_camera", "bogus"}[static_cast<size_t>(rnd(0, 5))]; break;
                        case 1: case 2: text = rnd(0, 5) == 0 ? "nowhere" : pickLevel(); break;
                        case 3: case 4: case 5: text = std::to_string(rnd(0, 20)); break;
                        case 6: case 7: case 8: case 9: text = pickName() + (rnd(0, 2) == 0 ? ", " + std::to_string(rnd(2, 255)) : std::string()); break;
                        default: text = std::vector<std::string>{"", "give healing 20", "door closed", "go necrum 3 10 - 5 6", "nonsense"}[static_cast<size_t>(rnd(0, 4))]; break;
                    }
                    Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", row}, {"column", col}, {"text", text}});
                    desc += " rulecell " + std::to_string(row) + "," + std::to_string(col) + " '" + text + "'";
                }
                break;
            }
            case 8:
            {
                const std::string table = kTables[rnd(1, 3)];
                const int rows = static_cast<int>(j.contains(table) ? j.at(table).size() : 0);
                if (rows > 0)
                {
                    const int col = rnd(0, table == "movie_select" ? 1 : 4);
                    const std::string text = rnd(0, 4) == 0 ? "zz" : (col == 1 && table != "movie_select" ? pickLevel() : std::to_string(rnd(0, 40)));
                    Accepted(client, {{"cmd", "game_set_cell"}, {"table", table}, {"row", rnd(0, rows - 1)}, {"column", col}, {"text", text}});
                    desc += " listcell " + table;
                }
                break;
            }
            case 9:
            {
                const std::vector<std::string> keys = {"start.level", "start.path", "start.camera", "menu_level", "credits_level", "entry_greeting", "start.mode", "start.x", "start.y", "start.scale", "start.at"};
                const std::string key = keys[static_cast<size_t>(rnd(0, 10))];
                std::string text = (key == "start.path" || key == "start.camera") ? std::to_string(rnd(0, 30)) : (rnd(0, 6) == 0 ? std::string() : pickLevel());
                if (key == "start.mode")
                {
                    text = std::vector<std::string>{"menu", "level", "both"}[static_cast<size_t>(rnd(0, 2))];
                }
                else if (key == "start.x" || key == "start.y")
                {
                    text = std::vector<std::string>{"", "100", "-20", "far"}[static_cast<size_t>(rnd(0, 3))];
                }
                else if (key == "start.scale")
                {
                    text = std::vector<std::string>{"full", "half", "huge"}[static_cast<size_t>(rnd(0, 2))];
                }
                else if (key == "start.at")
                {
                    text = std::vector<std::string>{"camera_default", "continue_point", "start", "nowhere"}[static_cast<size_t>(rnd(0, 3))];
                }
                Accepted(client, {{"cmd", "game_set_flow"}, {"key", key}, {"text", text}});
                desc += " flow " + key;
                break;
            }
            case 10:
                Cmd(client, {{"cmd", "game_undo"}});
                desc += " undo";
                break;
            case 11:
                Cmd(client, {{"cmd", "game_redo"}});
                desc += " redo";
                break;
            case 12:
            {
                if (Accepted(client, {{"cmd", "game_save"}}))
                {
                    const nlohmann::json saved = GameState(client);
                    QFile f(modDir + "/game_config.json");
                    EXPECT_TRUE(f.open(QIODevice::ReadOnly));
                    EXPECT_EQ(nlohmann::json::parse(f.readAll().toStdString()), saved.at("json")) << "the file after a save is not the document";
                    EXPECT_FALSE(saved.at("dirty").get<bool>());
                    if (!tabOpen)
                    {
                        // a closed path file has the current name of beat_a
                        std::string expected = "beat_a";
                        for (const auto& r : saved.at("names"))
                        {
                            if (r[0].get<int>() == beatId)
                            {
                                expected = r[1].get<std::string>();
                            }
                        }
                        QFile pf(pathFile);
                        EXPECT_TRUE(pf.open(QIODevice::ReadOnly));
                        const nlohmann::json pj = nlohmann::json::parse(pf.readAll().toStdString());
                        bool seen = false;
                        for (const auto& camera : pj.at("map").at("cameras"))
                        {
                            for (const auto& o : camera.at("map_objects"))
                            {
                                if (o.at("tlv_type") == "glukkon")
                                {
                                    seen = true;
                                    EXPECT_EQ(o.at("done_switch").dump(), nlohmann::json(expected).dump()) << "the closed path file does not have the current name after a save";
                                }
                            }
                        }
                        EXPECT_TRUE(seen);
                    }
                    desc += " save";
                }
                break;
            }
            default:
            {
                // endings: a row, a cell of it, or a screen after a key press
                const int rows = static_cast<int>(j.contains("endings") ? j.at("endings").size() : 0);
                const int what2 = rnd(0, 3);
                if (what2 == 0 || rows == 0)
                {
                    Accepted(client, {{"cmd", "game_add_row"}, {"table", "endings"}});
                }
                else if (what2 == 1)
                {
                    const int col = rnd(0, 16);
                    std::string text = std::to_string(rnd(1, 20));
                    if (col == 0)
                    {
                        text = "e" + std::to_string(rnd(0, 5));
                    }
                    else if (col == 1)
                    {
                        text = std::vector<std::string>{"", "good", "total", "3", "lots"}[static_cast<size_t>(rnd(0, 4))];
                    }
                    else if (col == 3)
                    {
                        text = pickLevel();
                    }
                    else if (col == 16)
                    {
                        text = pickName();
                    }
                    else if (col >= 7 && col <= 15)
                    {
                        text = std::vector<std::string>{"", "yes", "no", "maybe"}[static_cast<size_t>(rnd(0, 3))];
                    }
                    Accepted(client, {{"cmd", "game_set_cell"}, {"table", "endings"}, {"row", rnd(0, rows - 1)}, {"column", col}, {"text", text}});
                }
                else
                {
                    Accepted(client, {{"cmd", "game_select_ending"}, {"row", rnd(0, rows - 1)}});
                    Accepted(client, {{"cmd", "game_add_row"}, {"table", "ending_steps"}});
                }
                desc += " endings";
            }
                break;
        }
        trace.push_back(desc);
        check(desc);
    }
    if (::testing::Test::HasFailure())
    {
        for (size_t i = trace.size() > 12 ? trace.size() - 12 : 0; i < trace.size(); ++i)
        {
            ADD_FAILURE() << trace[i];
        }
    }

    // Autosave, then a kill: what is recovered is what was there
    const nlohmann::json before = GameState(client);
    bool copy = false;
    for (int i = 0; i < 100 && !copy && before.at("dirty").get<bool>(); ++i)
    {
        for (const QString& name : QDir(recoveryDir).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        {
            QFile f(QDir(recoveryDir).filePath(name + "/model.json"));
            const nlohmann::json recorded = f.open(QIODevice::ReadOnly) ? nlohmann::json::parse(f.readAll().toStdString(), nullptr, false) : nlohmann::json();
            if (recorded.is_object() && recorded.contains("game_config") && recorded.at("game_config") == before.at("json"))
            {
                QFile info(QDir(recoveryDir).filePath(name + "/info.json"));
                if (info.open(QIODevice::ReadOnly) && info.readAll().contains("\"game\""))
                {
                    copy = true;
                }
            }
        }
        if (!copy)
        {
            QThread::msleep(50);
        }
    }
    editor.Crash();
    if (copy)
    {
        EditorProcess second;
        AutomationClient secondClient;
        ASSERT_TRUE(LaunchEditorAndConnect(second, secondClient, socketName, recoveryDir));
        bool offered = false;
        for (int i = 0; i < 100 && !offered; ++i)
        {
            offered = secondClient.Call({{"cmd", "get_state"}, {"target", "RecoveryDialog"}}).value("ok", false);
            QThread::msleep(50);
        }
        ASSERT_TRUE(offered);
        // every copy the dead editor left is offered (an open path that the renames changed has one too): recover them all
        for (int i = 0; i < 4; ++i)
        {
            if (secondClient.Call({{"cmd", "get_state"}, {"target", "recoverButton_" + std::to_string(i)}}).value("ok", false))
            {
                ASSERT_TRUE(secondClient.Call({{"cmd", "click"}, {"target", "recoverButton_" + std::to_string(i)}}).value("ok", false));
            }
        }
        const nlohmann::json after = GameState(secondClient);
        EXPECT_EQ(after.at("json"), before.at("json")) << "the recovered game config is not the one before the kill";
        EXPECT_TRUE(after.at("dirty").get<bool>()) << "a recovered document starts out modified";
        StopEditor(second);
        ASSERT_TRUE(second.waitForFinished(5000));
    }
}

// ---- The switch field widget -------------------------------------------------------------------

TEST(EditorGame, ASwitchFieldTakesANumberOrAGlobalNameAndTheLinksAndThePanelShowTheNames)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("FieldMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(CreateNewMod(client, modDir, "Field Mod", "Tester"));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "beat_a"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "beat_b"}}));
    const QString pathFile = tempDir.filePath("game_path.json");
    ASSERT_TRUE(QFile::copy(QStringLiteral(RELIVE_EDITOR_FIXTURES) + "/game/path.json", pathFile));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", pathFile.toStdString()}}).value("ok", false));

    const auto glukkonJson = [&]() {
        const auto model = Cmd(client, {{"cmd", "get_model_json"}}).at("json");
        const nlohmann::json j = model.is_string() ? nlohmann::json::parse(model.get<std::string>()) : model;
        for (const auto& camera : j.at("map").at("cameras"))
        {
            for (const auto& o : camera.at("map_objects"))
            {
                if (o.at("tlv_type") == "glukkon")
                {
                    return o;
                }
            }
        }
        return nlohmann::json();
    };
    ASSERT_TRUE(client.Call({{"cmd", "select_object_at"}, {"tlv", "glukkon"}, {"x", 200}, {"y", 100}}).at("result").value("selected", false));
    EXPECT_EQ(glukkonJson().at("done_switch"), "beat_a");

    // The row shows the name; picking another name from the drop-down, a number, and nonsense
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "@visible:treeWidget"}, {"row_text", "Done Switch"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Done Switch"}, {"value", "beat_b"}}).value("ok", false));
    EXPECT_EQ(glukkonJson().at("done_switch"), "beat_b");
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Done Switch"}, {"value", "7"}}).value("ok", false));
    EXPECT_EQ(glukkonJson().at("done_switch"), 7) << "a number stays a number";
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Done Switch"}, {"value", "no good!"}}).value("ok", false));
    EXPECT_EQ(glukkonJson().at("done_switch"), 7) << "not a switch: the field keeps its value";
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Done Switch"}, {"value", "300"}}).value("ok", false));
    EXPECT_EQ(glukkonJson().at("done_switch"), 7) << "a level switch is 0 to 255";
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Done Switch"}, {"value", "undeclared_x"}}).value("ok", false));
    EXPECT_EQ(glukkonJson().at("done_switch"), "undeclared_x") << "a name the game does not declare is kept (shown in red)";
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Done Switch"}, {"value", "beat_b"}}).value("ok", false));

    // Each change was an undo step of the tab: undo goes back through them
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    EXPECT_EQ(glukkonJson().at("done_switch"), "undeclared_x");

    // The links overlay tags the object with the name, the Switches panel lists it
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Done Switch"}, {"value", "beat_b"}}).value("ok", false));
    nlohmann::json links = Cmd(client, {{"cmd", "links"}, {"mode", "all"}});
    bool tagged = false;
    for (const auto& t : links.at("globalTags"))
    {
        tagged = tagged || (t.at("tlv") == "glukkon" && t.at("text") == "sets beat_b");
    }
    EXPECT_TRUE(tagged) << links.at("globalTags").dump();
    bool listed = false;
    for (int i = 0; i < 40 && !listed; ++i)
    {
        client.Call({{"cmd", "ping"}});
        QThread::msleep(25);
        const nlohmann::json panel = Cmd(client, {{"cmd", "switches_panel"}});
        for (const auto& row : panel.at("rows"))
        {
            listed = listed || (row.at("id") == "beat_b" && row.at("writerCount") == 1);
        }
    }
    EXPECT_TRUE(listed) << "the Switches panel lists the global switch by its name";

    // Connecting by drawing a link does not touch a global name
    const auto connect = client.Call({{"cmd", "connect_switch"}, {"writer", {{"tlv", "glukkon"}, {"x", 200}, {"y", 100}}}, {"reader", {{"tlv", "bird_portal"}, {"x", 280}, {"y", 100}}}});
    EXPECT_FALSE(connect.at("result").value("ok", true)) << connect.dump();
    EXPECT_EQ(glukkonJson().at("done_switch"), "beat_b");

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// ---- The shipped configs of both games in the real panel ------------------------------------------

TEST(EditorGame, TheShippedGameConfigsOfBothGamesShowInTheTablesAndEveryCellSetToItsOwnTextChangesNothing)
{
    for (const char* shipped : {"game/shipped_ae_game_config.json", "game/shipped_ao_game_config.json"})
    {
        SCOPED_TRACE(shipped);
        QTemporaryDir tempDir;
        ASSERT_TRUE(tempDir.isValid());
        const QString modDir = tempDir.filePath("ShippedMod");
        EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
        ASSERT_TRUE(CreateNewMod(client, modDir, "Shipped Mod", "Tester"));
        {
            QFile f(modDir + "/game_config.json");
            ASSERT_TRUE(f.open(QIODevice::WriteOnly));
            f.write(FixtureBytes(shipped));
        }
        ASSERT_TRUE(client.Call({{"cmd", "game_show"}}).value("ok", false));
        const nlohmann::json expected = nlohmann::json::parse(FixtureBytes(shipped).toStdString());
        nlohmann::json state = GameState(client);
        EXPECT_EQ(state.at("json").dump(), expected.dump());
        EXPECT_FALSE(state.at("inherited").get<bool>());
        EXPECT_FALSE(state.at("dirty").get<bool>());

        int cells = 0;
        for (const char* table : {"rules", "level_select", "demos", "movie_select", "endings"})
        {
            const nlohmann::json t = Cmd(client, {{"cmd", "game_table"}, {"table", table}});
            EXPECT_EQ(t.at("rows").dump(), t.at("shown").dump()) << table << ": the table does not show the document";
            for (size_t r = 0; r < t.at("rows").size(); ++r)
            {
                if (std::string(table) == "endings")
                {
                    ASSERT_TRUE(Accepted(client, {{"cmd", "game_select_ending"}, {"row", static_cast<int>(r)}}));
                    const nlohmann::json steps = Cmd(client, {{"cmd", "game_table"}, {"table", "ending_steps"}});
                    EXPECT_EQ(steps.at("rows").dump(), steps.at("shown").dump());
                    for (size_t sr = 0; sr < steps.at("rows").size(); ++sr)
                    {
                        for (size_t c = 0; c < steps.at("rows")[sr].size(); ++c)
                        {
                            ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "ending_steps"}, {"row", static_cast<int>(sr)}, {"column", static_cast<int>(c)}, {"text", steps.at("rows")[sr][c]}}));
                            ++cells;
                        }
                    }
                }
                for (size_t c = 0; c < t.at("rows")[r].size(); ++c)
                {
                    std::string error;
                    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", table}, {"row", static_cast<int>(r)}, {"column", static_cast<int>(c)}, {"text", t.at("rows")[r][c]}}, &error)) << table << " " << r << "," << c << ": " << error;
                    ++cells;
                }
            }
        }
        EXPECT_GT(cells, 150);
        state = GameState(client);
        EXPECT_EQ(state.at("json").dump(), expected.dump()) << "setting cells to their own text changed the document";
        EXPECT_FALSE(state.at("dirty").get<bool>()) << "and no undo step was made";
        const nlohmann::json flow = Cmd(client, {{"cmd", "game_flow"}});
        EXPECT_EQ(flow.at("document").dump(), flow.at("shown").dump());
        StopEditor(editor);
        ASSERT_TRUE(editor.waitForFinished(5000));
    }
}

// ---- The docks ------------------------------------------------------------------------------------

TEST(EditorGame, TheGameAndLevelSettingsAreTabsOpenedByADoubleClickAndClosedLikeTabsWithAQuestionWhenUnsaved)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(CreateModWithLevelAndOpenPath(client, tempDir.filePath("TabMod")));
    auto tabs = [&](const char* name)
    {
        const auto state = client.Call({{"cmd", "get_state"}, {"target", "tabWidget"}});
        int n = 0;
        std::function<void(const nlohmann::json&)> walk = [&](const nlohmann::json& node)
        {
            n += node.value("objectName", std::string()) == name ? 1 : 0;
            for (const auto& child : node.value("children", nlohmann::json::array()))
            {
                walk(child);
            }
        };
        walk(state.at("result"));
        return n;
    };
    auto open = [&](const char* row)
    {
        ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", row}, {"double_click", true}}).value("ok", false));
    };
    // A single click selects and opens nothing
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}}).value("ok", false));
    EXPECT_EQ(tabs("gameDockWidget"), 0);
    // A double click opens the Game tab once, and again focuses it; the pages of the game are the Game node's children and open the same tab
    open("Game");
    EXPECT_EQ(tabs("gameDockWidget"), 1);
    open("Game");
    open("Demos");
    EXPECT_EQ(tabs("gameDockWidget"), 1) << "never a second Game tab";
    // The level's settings are a tab of their own next to it; both stay while the path has the focus
    open("MI");
    EXPECT_EQ(tabs("levelDockWidget"), 1);
    EXPECT_EQ(tabs("gameDockWidget"), 1) << "opening the level's settings did not close the Game tab";
    // An unsaved Game tab asks when it is closed; Cancel keeps it, Discard drops the change
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "tab_test"}}));
    EXPECT_TRUE(GameState(client).at("dirty").get<bool>());
    open("Game *");
    {
        const int closeId = client.SendCommand({{"cmd", "click"}, {"target", "action_close_path"}});
        ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "@active_modal_button:Cancel"}}).value("ok", false)) << "closing an unsaved Game tab asks";
        client.WaitForResponse(closeId, 5000);
    }
    EXPECT_EQ(tabs("gameDockWidget"), 1);
    EXPECT_TRUE(GameState(client).at("dirty").get<bool>()) << "Cancel keeps the change";
    {
        const int closeId = client.SendCommand({{"cmd", "click"}, {"target", "action_close_path"}});
        ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "@active_modal_button:Discard"}}).value("ok", false));
        client.WaitForResponse(closeId, 5000);
    }
    EXPECT_EQ(tabs("gameDockWidget"), 0);
    EXPECT_FALSE(GameState(client).at("dirty").get<bool>()) << "Discard drops the change";
    // Reopened: one document, as it was
    open("Game");
    EXPECT_EQ(tabs("gameDockWidget"), 1);
    // A clean level tab closes without a question
    open("MI");
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_close_path"}}).value("ok", false));
    EXPECT_EQ(tabs("levelDockWidget"), 0);
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}


// ---- Saving a path and the game config together ------------------------------------------------------

namespace
{
    QByteArray ReadAll(const QString& file)
    {
        QFile f(file);
        EXPECT_TRUE(f.open(QIODevice::ReadOnly)) << file.toStdString();
        return f.readAll();
    }
}

TEST(EditorGame, SavingAPathWhileTheGameConfigHasUnsavedRenamesSavesBothAndASaveOfTheGameConfigSavesTheChangedPaths)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("TogetherMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(CreateNewMod(client, modDir, "Together Mod", "Tester"));
    ASSERT_TRUE(WritePath(modDir, "mines", 1, FixtureBytes("game/path.json")));
    const QString p1 = modDir + "/levels/mines/1/path.json";
    const QString p2 = modDir + "/levels/mines/2/path.json";
    const QString p3 = modDir + "/levels/mines/3/path.json";
    QDir().mkpath(modDir + "/levels/mines/2");
    QDir().mkpath(modDir + "/levels/mines/3");
    ASSERT_TRUE(QFile::copy(p1, p2));
    ASSERT_TRUE(QFile::copy(p1, p3));
    {
        QFile info(modDir + "/levels/mines/level_info.json");
        ASSERT_TRUE(info.open(QIODevice::WriteOnly));
        info.write("{\"paths\":[{\"path_id\":\"1\"},{\"path_id\":\"2\"},{\"path_id\":\"3\"}]}");
    }
    const QString config = modDir + "/game_config.json";
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}, {"double_click", true}}).value("ok", false));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "beat_a"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}}));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", p1.toStdString()}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", p2.toStdString()}}).value("ok", false)); // p2 is the current tab, p1 open too, p3 closed

    // The rename is not saved. Saving the path that is current (p2) saves the game config, the other open path and the closed one too
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_rename_switch"}, {"from", "beat_a"}, {"to", "beat_x"}}));
    EXPECT_NE(ReadAll(p3).indexOf("beat_a"), -1);
    ASSERT_TRUE(client.Call({{"cmd", "focus"}, {"target", "@visible:graphicsView"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_save_path"}}).value("ok", false));
    for (const QString& file : {p1, p2, p3})
    {
        EXPECT_EQ(ReadAll(file).indexOf("beat_a"), -1) << file.toStdString();
        EXPECT_NE(ReadAll(file).indexOf("beat_x"), -1) << file.toStdString();
    }
    EXPECT_NE(ReadAll(config).indexOf("beat_x"), -1) << "the game config was saved in the same operation";
    nlohmann::json state = GameState(client);
    EXPECT_FALSE(state.at("dirty").get<bool>());
    EXPECT_TRUE(state.at("pending_path_renames").empty());

    // The other way: a rename, then Save of the game config: the open paths that it changes are saved with it
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_rename_switch"}, {"from", "beat_x"}, {"to", "beat_y"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}}));
    for (const QString& file : {p1, p2, p3})
    {
        EXPECT_EQ(ReadAll(file).indexOf("beat_x"), -1) << file.toStdString();
        EXPECT_NE(ReadAll(file).indexOf("beat_y"), -1) << file.toStdString();
    }
    EXPECT_NE(ReadAll(config).indexOf("beat_y"), -1);

    // A path that cannot be written fails the whole save: nothing changes, the game config is not saved
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_rename_switch"}, {"from", "beat_y"}, {"to", "beat_z"}}));
    const QByteArray configBefore = ReadAll(config);
    const QByteArray p3Before = ReadAll(p3);
    ASSERT_TRUE(QFile::setPermissions(p2, QFile::ReadOwner));
    ASSERT_TRUE(QFile::setPermissions(modDir + "/levels/mines/2", QFile::ReadOwner | QFile::ExeOwner)); // (a file cannot be replaced in a read only folder)
    const auto failed = client.Call({{"cmd", "game_save"}}); // (the path's "Failed to save" box is closed by the watchdog: the command itself fails)
    EXPECT_FALSE(failed.value("ok", false) && failed.at("result").value("ok", false)) << failed.dump();
    ASSERT_TRUE(QFile::setPermissions(modDir + "/levels/mines/2", QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    ASSERT_TRUE(QFile::setPermissions(p2, QFile::ReadOwner | QFile::WriteOwner));
    EXPECT_EQ(ReadAll(config), configBefore) << "the game config is as it was";
    EXPECT_EQ(ReadAll(p3), p3Before) << "the closed path is as it was";
    EXPECT_FALSE(QFile::exists(config + ".tmp"));
    EXPECT_FALSE(QFile::exists(p3 + ".tmp"));
    state = GameState(client);
    EXPECT_TRUE(state.at("dirty").get<bool>());
    // and once the path can be written again the save goes through
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}}));
    EXPECT_NE(ReadAll(p3).indexOf("beat_z"), -1);

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorGame, ARecoveredGameConfigKnowsWhatWasRenamedBeforeTheCrashSoTheNextSaveRenamesTheClosedPaths)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("CrashMod");
    EditorProcess first;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(first, client, socketName));
    const QString recoveryDir = first.RecoveryDirectory();
    ASSERT_TRUE(CreateNewMod(client, modDir, "Crash Mod", "Tester"));
    ASSERT_TRUE(WritePath(modDir, "mines", 1, FixtureBytes("game/path.json")));
    const QString p1 = modDir + "/levels/mines/1/path.json";
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}, {"double_click", true}}).value("ok", false));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "beat_a"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_rename_switch"}, {"from", "beat_a"}, {"to", "beat_x"}}));
    const nlohmann::json before = GameState(client);
    // wait for the autosave of the game config (its copy holds the rename baseline)
    bool copy = false;
    for (int i = 0; i < 100 && !copy; ++i)
    {
        for (const QString& name : QDir(recoveryDir).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        {
            QFile f(QDir(recoveryDir).filePath(name + "/model.json"));
            if (f.open(QIODevice::ReadOnly))
            {
                const nlohmann::json j = nlohmann::json::parse(f.readAll().toStdString(), nullptr, false);
                copy = copy || (j.is_object() && j.contains("saved_names") && j.at("game_config") == before.at("json"));
            }
        }
        if (!copy)
        {
            QThread::msleep(50);
        }
    }
    ASSERT_TRUE(copy) << "no recovery copy with the rename baseline";
    first.Crash();

    EditorProcess second;
    AutomationClient secondClient;
    ASSERT_TRUE(LaunchEditorAndConnect(second, secondClient, socketName, recoveryDir));
    bool offered = false;
    for (int i = 0; i < 100 && !offered; ++i)
    {
        offered = secondClient.Call({{"cmd", "get_state"}, {"target", "RecoveryDialog"}}).value("ok", false);
        QThread::msleep(50);
    }
    ASSERT_TRUE(offered);
    for (int i = 0; i < 4; ++i)
    {
        if (secondClient.Call({{"cmd", "get_state"}, {"target", "recoverButton_" + std::to_string(i)}}).value("ok", false))
        {
            ASSERT_TRUE(secondClient.Call({{"cmd", "click"}, {"target", "recoverButton_" + std::to_string(i)}}).value("ok", false));
        }
    }
    nlohmann::json state = GameState(secondClient);
    EXPECT_EQ(state.at("json").dump(), before.at("json").dump());
    EXPECT_TRUE(state.at("dirty").get<bool>());
    ASSERT_EQ(state.at("pending_path_renames").size(), 1u) << state.at("pending_path_renames").dump();
    EXPECT_EQ(state.at("pending_path_renames")[0], nlohmann::json::array({"beat_a", "beat_x"}));
    EXPECT_NE(ReadAll(p1).indexOf("beat_a"), -1) << "the closed path still has the old name";
    ASSERT_TRUE(Accepted(secondClient, {{"cmd", "game_save"}}));
    EXPECT_EQ(ReadAll(p1).indexOf("beat_a"), -1);
    EXPECT_NE(ReadAll(p1).indexOf("beat_x"), -1) << "the save after the recovery renamed the closed path";
    StopEditor(second);
    ASSERT_TRUE(second.waitForFinished(5000));
}

TEST(EditorGame, TheRulesTableOfTheShippedConfigsFitsThePanelAt1900WideWithoutAHorizontalScroll)
{
    for (const char* shipped : {"game/shipped_ae_game_config.json", "game/shipped_ao_game_config.json"})
    {
        SCOPED_TRACE(shipped);
        QTemporaryDir tempDir;
        ASSERT_TRUE(tempDir.isValid());
        const QString modDir = tempDir.filePath("FitMod");
        EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
        ASSERT_TRUE(CreateNewMod(client, modDir, "Fit Mod", "Tester"));
        {
            QFile f(modDir + "/game_config.json");
            ASSERT_TRUE(f.open(QIODevice::WriteOnly));
            f.write(FixtureBytes(shipped));
        }
        ASSERT_TRUE(client.Call({{"cmd", "resize_window"}, {"width", 1900}, {"height", 1150}}).value("ok", false));
        ASSERT_TRUE(client.Call({{"cmd", "game_show"}}).value("ok", false));
        ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "gameTabs"}, {"value", 1}}).value("ok", false));
        for (int i = 0; i < 5; ++i)
        {
            client.Call({{"cmd", "ping"}});
            QThread::msleep(40);
        }
        const nlohmann::json t = Cmd(client, {{"cmd", "game_table"}, {"table", "rules"}});
        EXPECT_FALSE(t.at("hscroll").get<bool>()) << "the rules table needs a horizontal scroll bar at 1900 wide";
        EXPECT_EQ(t.at("rows").dump(), t.at("shown").dump());
        StopEditor(editor);
        ASSERT_TRUE(editor.waitForFinished(5000));
    }
}

TEST(EditorGame, TheStartFormChoosesMenuOrALevelWithPositionScaleAndAtAndWarnsAndRoundTrips)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("StartMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(CreateNewMod(client, modDir, "Start Mod", "Tester", 1));
    ASSERT_TRUE(WritePath(modDir, "alpha", 1, FixtureBytes("game/path.json")));
    ASSERT_TRUE(client.Call({{"cmd", "game_show"}}).value("ok", false));
    std::string error;
    // the menu: nothing else matters; a level: its own fields
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.level"}, {"text", "menu"}}));
    EXPECT_EQ(Cmd(client, {{"cmd", "game_flow"}}).at("shown")[0], "menu");
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.mode"}, {"text", "level"}}));
    auto flow = Cmd(client, {{"cmd", "game_flow"}});
    EXPECT_EQ(flow.at("shown")[0], "level");
    EXPECT_NE(flow.at("shown")[1], "menu") << "a level of the mod or the game is chosen";
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.level"}, {"text", "alpha"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.path"}, {"text", "1"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.camera"}, {"text", "1"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.x"}, {"text", "1312"}}));
    flow = Cmd(client, {{"cmd", "game_flow"}});
    ASSERT_FALSE(flow.at("startWarnings").empty()) << "x without y is said";
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.y"}, {"text", "460"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.scale"}, {"text", "half"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.at"}, {"text", "continue_point"}}));
    flow = Cmd(client, {{"cmd", "game_flow"}});
    EXPECT_EQ(flow.at("document").dump(), flow.at("shown").dump());
    // wrong values are refused with a reason
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.x"}, {"text", "far"}}, &error));
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.scale"}, {"text", "huge"}}, &error));
    auto state = GameState(client);
    EXPECT_EQ(state.at("json").at("start"), nlohmann::json::parse(R"({"level": "alpha", "path": 1, "camera": 1, "x": 1312, "y": 460, "scale": "half", "at": "continue_point"})"));
    // the fixture camera (a path with the Glukkon and the others) has no continue point: said
    bool noContinuePoint = false;
    const nlohmann::json warningsFlow = Cmd(client, {{"cmd", "game_flow"}});
    for (const auto& w : warningsFlow.at("startWarnings"))
    {
        noContinuePoint = noContinuePoint || w.get<std::string>().find("continue point") != std::string::npos;
    }
    EXPECT_TRUE(noContinuePoint) << "the camera has no continue point: the camera's default is used";
    // one undo step per change, and the save writes the keys
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_save"}}));
    QFile f(modDir + "/game_config.json");
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    EXPECT_EQ(nlohmann::json::parse(f.readAll().toStdString()).at("start").at("at"), "continue_point");
    // back to the menu: the position, scale and at go
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.mode"}, {"text", "menu"}}));
    state = GameState(client);
    EXPECT_FALSE(state.at("json").at("start").contains("x"));
    EXPECT_FALSE(state.at("json").at("start").contains("at"));
    EXPECT_EQ(Cmd(client, {{"cmd", "game_flow"}}).at("shown")[0], "menu");
    ASSERT_TRUE(client.Call({{"cmd", "game_undo"}}).value("ok", false));
    EXPECT_EQ(Cmd(client, {{"cmd", "game_flow"}}).at("shown")[0], "level") << "undo brings the level start back";
    // a level that is a menu or credits level with a position: ignored, said
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.level"}, {"text", "menu"}}));
    flow = Cmd(client, {{"cmd", "game_flow"}});
    EXPECT_FALSE(flow.at("startWarnings").empty()) << "a position at the menu is ignored";
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorGame, TheRulesAreOneColumnOfSentencesAndTheFormShowsOnlyWhatTheGameReadsForTheTrigger)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(CreateNewMod(client, tempDir.filePath("RuleMod"), "Rule Mod", "Tester"));
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}, {"double_click", true}}).value("ok", false));
    std::string error;
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "sw_a"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_row"}, {"table", "rules"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 0}, {"text", "on_arrive"}}));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 1}, {"text", "mines"}}));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "gameTabs"}, {"value", 1}}).value("ok", false));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_select_rule"}, {"row", 0}}));
    for (int i = 0; i < 3; ++i)
    {
        client.Call({{"cmd", "ping"}});
    }
    auto visible = [&](const char* name)
    {
        const auto r = client.Call({{"cmd", "get_state"}, {"target", name}});
        return r.value("ok", false) && r.at("result").value("visible", false);
    };
    // on_arrive: from is read, path / camera / door id are not
    EXPECT_TRUE(visible("gameRuleField_2"));
    EXPECT_FALSE(visible("gameRuleField_3"));
    EXPECT_FALSE(visible("gameRuleField_5"));
    EXPECT_TRUE(visible("gameRuleField_8")) << "sets";
    EXPECT_FALSE(visible("gameRuleField_10")) << "an on_arrive rule has no effect field";
    // the form edits the document: a switch to set, and the sentence follows
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "gameRuleField_8"}, {"value", "sw_a"}}).value("ok", false));
    client.Call({{"cmd", "send_key"}, {"target", "gameRuleField_8"}, {"key", "Return"}});
    EXPECT_EQ(GameState(client).at("json").at("rules")[0].at("sets")[0], "sw_a");
    const auto sentence = client.Call({{"cmd", "get_state"}, {"target", "gameRuleSentence"}});
    ASSERT_TRUE(sentence.value("ok", false));
    EXPECT_NE(sentence.dump().find("set sw_a"), std::string::npos) << sentence.dump();
    // changing the trigger swaps the fields
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "gameRuleField_0"}, {"value", "on_camera"}}).value("ok", false));
    EXPECT_FALSE(visible("gameRuleField_2"));
    EXPECT_TRUE(visible("gameRuleField_3"));
    EXPECT_TRUE(visible("gameRuleField_4"));
    EXPECT_FALSE(visible("gameRuleField_8")) << "an on_camera rule never applies its sets";
    EXPECT_TRUE(visible("gameRuleField_10"));
    // one undo step per edit
    client.Call({{"cmd", "click"}, {"target", "action_undo"}});
    EXPECT_TRUE(GameState(client).at("json").at("rules")[0].contains("on_arrive")) << "undo put the trigger back";
    EXPECT_TRUE(visible("gameRuleField_2"));
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorGame, ASectionTheModLacksIsTheGamesAndReadOnlyUntilOverriddenAnEmptyOverrideIsNotAnAbsentOneAndRemovingItInheritsAgain)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    const QString data = QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/sprites/data");
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1").arg(data)}));
    ASSERT_TRUE(CreateNewMod(client, tempDir.filePath("InheritMod"), "Inherit Mod", "Tester", 1));
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}, {"double_click", true}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "gameTabs"}, {"value", 1}}).value("ok", false));
    for (int i = 0; i < 3; ++i)
    {
        client.Call({{"cmd", "ping"}});
    }
    auto state = GameState(client);
    EXPECT_FALSE(state.at("json").contains("rules")) << "the mod's own file has nothing of the game's";
    // the page shows the game's rule, with a banner and the override action
    const auto banner = client.Call({{"cmd", "get_state"}, {"target", "gameMissingSections"}});
    ASSERT_TRUE(banner.value("ok", false));
    EXPECT_NE(banner.dump().find("From the game"), std::string::npos) << banner.dump();
    EXPECT_EQ(Cmd(client, {{"cmd", "game_table"}, {"table", "rules"}}).at("shown").size(), 1u) << "the game's rule is shown";
    // override: the game's rule is copied in, one undo step
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "gameOverrideSection"}}).value("ok", false));
    state = GameState(client);
    ASSERT_TRUE(state.at("json").contains("rules"));
    EXPECT_EQ(state.at("json").at("rules").size(), 1u);
    // deleting the last row writes the EMPTY section: the game then has no rules (it is not the absent key)
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_delete_row"}, {"table", "rules"}, {"row", 0}}));
    state = GameState(client);
    ASSERT_TRUE(state.at("json").contains("rules")) << "an empty section stays in the file";
    EXPECT_EQ(state.at("json").at("rules").size(), 0u);
    EXPECT_EQ(Cmd(client, {{"cmd", "game_table"}, {"table", "rules"}}).at("shown").size(), 0u) << "the mod says none";
    // remove override: the key goes and the game's rule is inherited again
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "gameRemoveOverride"}}).value("ok", false));
    state = GameState(client);
    EXPECT_FALSE(state.at("json").contains("rules"));
    EXPECT_EQ(Cmd(client, {{"cmd", "game_table"}, {"table", "rules"}}).at("shown").size(), 1u);
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}
