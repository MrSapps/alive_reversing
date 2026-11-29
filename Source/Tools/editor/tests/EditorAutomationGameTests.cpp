// The game node of the mod tree: the mod's game_config.json as a document of its own (global switches, story rules, start and menus), and the switch fields that take a global name.

#include "EditorAutomationTestHelpers.hpp"
#include <QDir>
#include <QFile>
#include <QThread>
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
        ASSERT_EQ(tree.at("items")[0].at("children").size(), 1u);
        EXPECT_EQ(tree.at("items")[0].at("children")[0].value("text", std::string()), "Game");
    }
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}}).value("ok", false));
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
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_cell"}, {"table", "rules"}, {"row", 0}, {"column", 1}, {"text", "atlantis"}}, &error));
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
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_flow"}, {"key", "start.level"}, {"text", "atlantis"}}, &error));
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
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_set_endings"}, {"text", "[{\"name\":\"good\",\"clears\":[\"beat_b\"],\"go\":{\"level\":\"credits\",\"path\":1,\"camera\":1}}]"}}));
    EXPECT_FALSE(Accepted(client, {{"cmd", "game_set_endings"}, {"text", "not json"}}, &error));

    // Rename updates every usage; delete is refused while used, allowed when not
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_rename_switch"}, {"from", "beat_a"}, {"to", "beat_z"}}));
    state = GameState(client);
    EXPECT_EQ(state.at("json").at("rules")[0].at("sets")[0], "beat_z");
    EXPECT_EQ(state.at("pending_path_renames")[0], nlohmann::json::array({"beat_a", "beat_z"}));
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
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    state = GameState(client);
    EXPECT_TRUE(state.at("dirty").get<bool>());
    EXPECT_EQ(state.at("json").at("global_switches")[0], "beat_a") << "the undo is of the last edit: the rename";
    EXPECT_TRUE(state.at("pending_path_renames").empty());
    for (int i = 0; i < 40 && Cmd(client, {{"cmd", "game_state"}}).at("undo_text").get<std::string>() != ""; ++i)
    {
        ASSERT_TRUE(client.Call({{"cmd", "game_undo"}}).value("ok", false));
    }
    state = GameState(client);
    EXPECT_EQ(state.at("json").at("global_switches"), nlohmann::json::array()) << "everything undone back to the inherited config";
    EXPECT_TRUE(state.at("pending_path_renames").empty());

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

    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game"}}).value("ok", false));
    ASSERT_TRUE(Accepted(client, {{"cmd", "game_add_switch"}, {"name", "beat_a"}}));
    // path 1 is open, path 2 is only a file: the usages say where
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (modDir + "/levels/mines/1/path.json").toStdString()}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "modTreeWidget"}, {"column", 0}, {"row_text", "Game *"}}).value("ok", false));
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
    // The fixture's path.json of the open tab is untouched on disk (the tab has not been saved)
    {
        QFile f(modDir + "/levels/mines/1/path.json");
        ASSERT_TRUE(f.open(QIODevice::ReadOnly));
        EXPECT_NE(f.readAll().indexOf("beat_a"), -1);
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
    ASSERT_TRUE(client.Call({{"cmd", "game_show"}}).value("ok", false));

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
        for (const char* table : kTables)
        {
            const nlohmann::json t = Cmd(client, {{"cmd", "game_table"}, {"table", table}});
            EXPECT_EQ(t.at("rows"), t.at("shown")) << "the " << table << " table does not show what the document has";
        }
        const nlohmann::json flow = Cmd(client, {{"cmd", "game_flow"}});
        nlohmann::json doc = flow.at("document");
        for (int i : {1, 2})
        {
            if (doc[static_cast<size_t>(i)] == "")
            {
                doc[static_cast<size_t>(i)] = "0"; // an absent number shows as 0
            }
        }
        EXPECT_EQ(doc, flow.at("shown")) << "the flow widgets do not show what the document has";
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
        const int what = rnd(0, 13);
        std::string desc = "step " + std::to_string(step) + " op " + std::to_string(what);
        switch (what)
        {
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
                const std::vector<std::string> keys = {"start.level", "start.path", "start.camera", "menu_level", "credits_level", "entry_greeting"};
                const std::string key = keys[static_cast<size_t>(rnd(0, 5))];
                const std::string text = (key == "start.path" || key == "start.camera") ? std::to_string(rnd(0, 30)) : (rnd(0, 6) == 0 ? std::string() : pickLevel());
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
                    desc += " save";
                }
                break;
            }
            default:
                Accepted(client, {{"cmd", "game_set_endings"}, {"text", rnd(0, 1) ? "[{\"name\":\"a\",\"clears\":[]}]" : "[]"}});
                desc += " endings";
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
            if (f.open(QIODevice::ReadOnly) && nlohmann::json::parse(f.readAll().toStdString(), nullptr, false) == before.at("json"))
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
        ASSERT_TRUE(secondClient.Call({{"cmd", "click"}, {"target", "recoverButton_0"}}).value("ok", false));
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
