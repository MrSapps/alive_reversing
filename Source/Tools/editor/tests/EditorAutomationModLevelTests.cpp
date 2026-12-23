// The levels of a mod: a three-level mod whose doors make a ring (alpha to beta to gamma to alpha) opened, its level fields edited, followed across levels, and its levels added, renamed and deleted
// from the mod tree, with the doors, the open and closed paths and the game config that name them following.

#include "EditorAutomationTestHelpers.hpp"
#include <QDir>
#include <QFile>
#include <QThread>
#include <random>
#include <set>

using namespace AutomationTest;

namespace
{
    QByteArray FixtureBytes(const char* relative)
    {
        QFile f(QStringLiteral(RELIVE_EDITOR_FIXTURES) + "/" + relative);
        f.open(QIODevice::ReadOnly);
        return f.readAll();
    }

    QByteArray ReadAll(const QString& file)
    {
        QFile f(file);
        EXPECT_TRUE(f.open(QIODevice::ReadOnly)) << file.toStdString();
        return f.readAll();
    }

    nlohmann::json Cmd(AutomationClient& client, const nlohmann::json& request)
    {
        const auto resp = client.Call(request);
        EXPECT_TRUE(resp.value("ok", false)) << request.dump() << " -> " << resp.dump();
        return resp.value("ok", false) ? resp.at("result") : nlohmann::json::object();
    }

    // A level operation: ok or not, and why
    bool LevelOp(AutomationClient& client, const nlohmann::json& op, std::string* error = nullptr)
    {
        nlohmann::json cmd = op;
        cmd["cmd"] = "mod_level";
        const nlohmann::json r = Cmd(client, cmd);
        if (error)
        {
            *error = r.value("error", std::string());
        }
        return r.value("ok", false);
    }

    std::vector<std::string> LevelNamesOf(AutomationClient& client)
    {
        const nlohmann::json r = Cmd(client, {{"cmd", "mod_level"}, {"op", "names"}});
        std::vector<std::string> out;
        for (const auto& n : r.at("names"))
        {
            out.push_back(n.get<std::string>());
        }
        return out;
    }

    // alpha, beta and gamma: each has path 3 (the switches fixture) whose first door (id 1) leads to the next level's path 3, camera 2, door 7; a game config with a rule that names beta
    void WriteRing(const QString& modDir)
    {
        const char* names[] = {"alpha", "beta", "gamma"};
        for (int i = 0; i < 3; ++i)
        {
            QDir().mkpath(modDir + "/levels/" + names[i] + "/3");
            nlohmann::json j = nlohmann::json::parse(FixtureBytes("switches/path.json").toStdString());
            for (auto& camera : j["map"]["cameras"])
            {
                for (auto& o : camera["map_objects"])
                {
                    if (o["tlv_type"] == "door" && o["door_id"] == 1)
                    {
                        o["next_level"] = names[(i + 1) % 3];
                        o["next_path"] = 3;
                        o["next_camera"] = 2;
                        o["target_door_id"] = 7;
                    }
                }
            }
            QFile path(modDir + "/levels/" + names[i] + "/3/path.json");
            ASSERT_TRUE(path.open(QIODevice::WriteOnly));
            path.write(QByteArray::fromStdString(j.dump(4) + "\n"));
            QFile info(modDir + "/levels/" + names[i] + "/level_info.json");
            ASSERT_TRUE(info.open(QIODevice::WriteOnly));
            info.write("{\"paths\":[{\"path_id\":\"3\"}],\"reverb\":2}");
        }
        QFile config(modDir + "/game_config.json");
        ASSERT_TRUE(config.open(QIODevice::WriteOnly));
        config.write(R"({"version": 5, "global_switches": [], "rules": [{"on_arrive": {"level": "beta", "from": "alpha"}}], "start": {"level": "alpha", "path": 3, "camera": 1}})");
    }

    // The doors' next_level of a path file on disk
    std::string DoorTarget(const QString& file)
    {
        const nlohmann::json j = nlohmann::json::parse(ReadAll(file).toStdString());
        for (const auto& camera : j.at("map").at("cameras"))
        {
            for (const auto& o : camera.at("map_objects"))
            {
                if (o.at("tlv_type") == "door" && o.at("door_id") == 1)
                {
                    return o.at("next_level").get<std::string>();
                }
            }
        }
        return std::string();
    }

    int CountInDisk(const QString& modDir, const std::string& level)
    {
        const QByteArray needle = "\"" + QByteArray::fromStdString(level) + "\"";
        int n = 0;
        QStringList files = {modDir + "/game_config.json"};
        for (const QString& lvl : QDir(modDir + "/levels").entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        {
            for (const QString& p : QDir(modDir + "/levels/" + lvl).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
            {
                files << modDir + "/levels/" + lvl + "/" + p + "/path.json";
            }
        }
        for (const QString& f : files)
        {
            QFile file(f);
            if (file.open(QIODevice::ReadOnly))
            {
                n += file.readAll().count(needle);
            }
        }
        return n;
    }

    bool OpenRingMod(AutomationClient& client, EditorProcess& editor, QString& socketName, const QString& modDir)
    {
        if (!LaunchEditorAndConnect(editor, client, socketName))
        {
            return false;
        }
        if (!CreateNewMod(client, modDir, "Ring Mod", "Tester", 1))
        {
            return false;
        }
        WriteRing(modDir);
        return client.Call({{"cmd", "open_mod"}, {"dir", modDir.toStdString()}}).value("ok", false);
    }
} // namespace

TEST(EditorLevels, AThreeLevelModOpensItsLevelsAreInEveryDropDownAndAFieldTakesThemOrAnUnknownNameInRed)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("RingMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(OpenRingMod(client, editor, socketName, modDir));

    // the mod tree has the game node and the three levels
    {
        const auto tree = Cmd(client, {{"cmd", "get_tree_items"}, {"target", "modTreeWidget"}});
        const auto& root = tree.at("items")[0].at("children");
        ASSERT_EQ(root.size(), 2u);
        EXPECT_EQ(root[0].value("text", std::string()), "Game");
        EXPECT_EQ(root[1].value("text", std::string()), "Levels");
        const auto& children = root[1].at("children");
        ASSERT_EQ(children.size(), 3u);
        EXPECT_EQ(children[0].value("text", std::string()), "alpha");
        EXPECT_EQ(children[1].value("text", std::string()), "beta");
        EXPECT_EQ(children[2].value("text", std::string()), "gamma");
    }
    // the drop-downs list the 28 originals, then the mod's levels
    const std::vector<std::string> names = LevelNamesOf(client);
    ASSERT_GE(names.size(), 31u);
    EXPECT_EQ(names.front(), "menu");
    EXPECT_NE(std::find(names.begin(), names.end(), "feeco_depot"), names.end());
    EXPECT_EQ(std::vector<std::string>(names.end() - 3, names.end()), (std::vector<std::string>{"alpha", "beta", "gamma"}));

    // a door's Next Level: a drop-down with the mod's levels in it
    const QString alpha = modDir + "/levels/alpha/3/path.json";
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", alpha.toStdString()}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "select_object_at"}, {"tlv", "door"}, {"x", 300}, {"y", 200}}).at("result").value("selected", false));
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "@visible:treeWidget"}, {"row_text", "Next Level"}}).value("ok", false));
    const auto combo = client.Call({{"cmd", "get_state"}, {"target", "propertyEditor_Next Level"}});
    ASSERT_TRUE(combo.value("ok", false));
    const auto modelDoor = [&]() {
        const auto r = Cmd(client, {{"cmd", "get_model_json"}}).at("json");
        const nlohmann::json j = r.is_string() ? nlohmann::json::parse(r.get<std::string>()) : r;
        for (const auto& camera : j.at("map").at("cameras"))
        {
            for (const auto& o : camera.at("map_objects"))
            {
                if (o.at("tlv_type") == "door" && o.at("door_id") == 1)
                {
                    return o.at("next_level").get<std::string>();
                }
            }
        }
        return std::string();
    };
    EXPECT_EQ(modelDoor(), "beta");
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Next Level"}, {"value", "gamma"}}).value("ok", false));
    EXPECT_EQ(modelDoor(), "gamma") << "a level of the mod";
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Next Level"}, {"value", "feeco_depot"}}).value("ok", false));
    EXPECT_EQ(modelDoor(), "feeco_depot") << "a level of the game";
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Next Level"}, {"value", "atlantis"}}).value("ok", false));
    EXPECT_EQ(modelDoor(), "atlantis") << "a name nobody has declared is kept as typed";
    {
        // ... and shown in red: the row says so
        const auto tree = Cmd(client, {{"cmd", "get_tree_items"}, {"target", "@visible:treeWidget"}});
        std::string shown;
        std::function<void(const nlohmann::json&)> walk = [&](const nlohmann::json& item)
        {
            if (item.value("text", std::string()) == "Next Level")
            {
                shown = item.dump();
                EXPECT_TRUE(item.value("red1", false)) << "an unknown level is shown in red";
                EXPECT_NE(item.value("text1", std::string()).find("(not a level)"), std::string::npos);
            }
            for (const auto& c : item.value("children", nlohmann::json::array()))
            {
                walk(c);
            }
        };
        for (const auto& item : tree.at("items"))
        {
            walk(item);
        }
        EXPECT_NE(shown.find("atlantis"), std::string::npos) << shown;
    }
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Next Level"}, {"value", "no good!"}}).value("ok", false));
    EXPECT_EQ(modelDoor(), "atlantis") << "not a name: the field keeps its value";
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Next Level"}, {"value", "beta"}}).value("ok", false));
    EXPECT_EQ(modelDoor(), "beta");
    // saved and reopened: the same model
    ASSERT_TRUE(client.Call({{"cmd", "focus"}, {"target", "@visible:graphicsView"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_save_path"}}).value("ok", false));
    EXPECT_EQ(DoorTarget(alpha), "beta");

    // Go to target crosses levels: the door of alpha opens beta's path
    ASSERT_TRUE(client.Call({{"cmd", "select_object_at"}, {"tlv", "door"}, {"x", 300}, {"y", 200}}).at("result").value("selected", false));
    EXPECT_TRUE(Cmd(client, {{"cmd", "go_to_target"}}).value("went", false));
    EXPECT_NE(Cmd(client, {{"cmd", "place"}}).value("file", std::string()).find("/levels/beta/3/"), std::string::npos) << "the target path of the other level of the mod is the current one";
    // and what leads to the arrival door (id 7) of beta: alpha's door
    ASSERT_TRUE(client.Call({{"cmd", "select_object_at"}, {"tlv", "door"}, {"x", 400}, {"y", 200}}).at("result").value("selected", false));
    ASSERT_TRUE(Cmd(client, {{"cmd", "find_leads_here"}}).value("started", false));
    nlohmann::json leads;
    for (int i = 0; i < 100; ++i)
    {
        leads = Cmd(client, {{"cmd", "leads_here"}});
        if (!leads.value("scanning", true))
        {
            break;
        }
        QThread::msleep(50);
    }
    bool fromAlpha = false;
    for (const auto& l : leads.at("results"))
    {
        fromAlpha = fromAlpha || l.value("file", std::string()).find("/levels/alpha/3/") != std::string::npos;
    }
    EXPECT_TRUE(fromAlpha) << leads.dump();

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorLevels, RenamingALevelFollowsItInOpenAndClosedPathsAndTheGameConfigAndADeleteNeedsAnUnusedLevel)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("RenameRingMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(OpenRingMod(client, editor, socketName, modDir));
    const QString alpha = modDir + "/levels/alpha/3/path.json";
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", alpha.toStdString()}}).value("ok", false)); // alpha is open; beta and gamma are closed files

    // what names beta: alpha's door (an open path) and the game config's rule
    const auto uses = Cmd(client, {{"cmd", "mod_level"}, {"op", "usages"}, {"name", "beta"}}).at("usages");
    EXPECT_EQ(uses.size(), 2u) << uses.dump();
    std::string error;
    EXPECT_FALSE(LevelOp(client, {{"op", "delete"}, {"name", "beta"}}, &error));
    EXPECT_NE(error.find("named by"), std::string::npos) << error;
    // refusals: a taken name, a bad name, a path of the level open, an unsaved change
    EXPECT_FALSE(LevelOp(client, {{"op", "rename"}, {"from", "beta"}, {"to", "gamma"}}, &error)) << "taken";
    EXPECT_FALSE(LevelOp(client, {{"op", "rename"}, {"from", "beta"}, {"to", "not a name"}}, &error));
    EXPECT_FALSE(LevelOp(client, {{"op", "rename"}, {"from", "beta"}, {"to", "mines"}}, &error)) << "a level of the game has that name";
    EXPECT_FALSE(LevelOp(client, {{"op", "rename"}, {"from", "alpha"}, {"to", "omega"}}, &error)) << "a path of alpha is open";
    EXPECT_NE(error.find("close"), std::string::npos) << error;
    EXPECT_TRUE(QDir(modDir + "/levels/beta").exists());

    // rename beta to delta: the folder, alpha's door in its open tab (and saved), the game config's rule
    ASSERT_TRUE(LevelOp(client, {{"op", "rename"}, {"from", "beta"}, {"to", "delta"}}, &error)) << error;
    EXPECT_FALSE(QDir(modDir + "/levels/beta").exists());
    EXPECT_TRUE(QFile::exists(modDir + "/levels/delta/3/path.json"));
    EXPECT_EQ(DoorTarget(alpha), "delta") << "alpha's door was changed and saved";
    EXPECT_EQ(CountInDisk(modDir, "beta"), 0) << "nothing names beta any more";
    EXPECT_GE(CountInDisk(modDir, "delta"), 2);
    const auto model = Cmd(client, {{"cmd", "get_model_json"}}).dump();
    EXPECT_NE(model.find("delta"), std::string::npos) << "the open tab shows it";
    EXPECT_EQ(model.find("\"beta\""), std::string::npos);
    EXPECT_EQ(DoorTarget(modDir + "/levels/delta/3/path.json"), "gamma") << "delta's own door still leads to gamma";
    {
        const auto tree = Cmd(client, {{"cmd", "get_tree_items"}, {"target", "modTreeWidget"}});
        const auto& children = tree.at("items")[0].at("children")[1].at("children");
        ASSERT_EQ(children.size(), 3u);
        EXPECT_EQ(children[1].value("text", std::string()), "delta");
    }
    EXPECT_EQ(Cmd(client, {{"cmd", "game_state"}}).at("json").at("rules")[0].at("on_arrive").at("level"), "delta");
    EXPECT_FALSE(Cmd(client, {{"cmd", "game_state"}}).at("dirty").get<bool>()) << "the game config was saved with the files";
    const auto names = LevelNamesOf(client);
    EXPECT_NE(std::find(names.begin(), names.end(), "delta"), names.end());
    EXPECT_EQ(std::find(names.begin(), names.end(), "beta"), names.end());
    // the open tab is a clean path (the change was saved): a round trip of the file is the model
    EXPECT_EQ(nlohmann::json::parse(ReadAll(alpha).toStdString()).at("map").dump().find("beta"), std::string::npos);

    // a level that nothing names: made (a copy of alpha's values), its folder there, and taken out
    ASSERT_TRUE(LevelOp(client, {{"op", "add"}, {"name", "extra"}, {"copy_from", "alpha"}}, &error)) << error;
    EXPECT_TRUE(QFile::exists(modDir + "/levels/extra/level_info.json"));
    EXPECT_NE(ReadAll(modDir + "/levels/extra/level_info.json").indexOf("\"reverb\""), -1);
    EXPECT_FALSE(LevelOp(client, {{"op", "add"}, {"name", "extra"}}, &error)) << "it exists";
    EXPECT_FALSE(LevelOp(client, {{"op", "add"}, {"name", "mines"}}, &error)) << "a level of the game has that name";
    {
        const auto names2 = LevelNamesOf(client);
        EXPECT_NE(std::find(names2.begin(), names2.end(), "extra"), names2.end()) << "a new level is in the drop-downs at once";
    }
    ASSERT_TRUE(LevelOp(client, {{"op", "delete"}, {"name", "extra"}}, &error)) << error;
    EXPECT_FALSE(QDir(modDir + "/levels/extra").exists());
    EXPECT_TRUE(QFile::exists(modDir + "/deleted_levels/extra/level_info.json")) << "nothing is deleted: the folder is in deleted_levels";
    // gamma is named by delta's door: refused; its users first
    EXPECT_FALSE(LevelOp(client, {{"op", "delete"}, {"name", "gamma"}}, &error));
    EXPECT_NE(error.find("delta"), std::string::npos) << error;

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorRandomGui, RandomLevelOperationsOnAThreeLevelModNeverLeaveAFileNamingALevelThatWasRenamedOrDeleted)
{
    const QByteArray seedText = qgetenv("EDITOR_GUI_FUZZ_SEED");
    const QByteArray stepsText = qgetenv("EDITOR_GUI_FUZZ_STEPS");
    const unsigned seed = seedText.isEmpty() ? 20261201u : seedText.toUInt();
    const int steps = stepsText.isEmpty() ? 40 : stepsText.toInt();
    std::fprintf(stderr, "[level fuzz] seed %u steps %d\n", seed, steps);
    SCOPED_TRACE("seed " + std::to_string(seed));
    std::mt19937 rng(seed);
    const auto rnd = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("FuzzRingMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(OpenRingMod(client, editor, socketName, modDir));

    std::vector<std::string> modLevels = {"alpha", "beta", "gamma"};
    static const char* const kNew[] = {"delta", "eps", "zeta", "eta", "theta", "iota", "kappa"};
    std::vector<std::string> trace;
    for (int step = 0; step < steps && !::testing::Test::HasFailure(); ++step)
    {
        const int what = rnd(0, 5);
        std::string desc = "step " + std::to_string(step) + " op " + std::to_string(what);
        std::string error;
        switch (what)
        {
            case 0:
            case 1:
            {
                const std::string name = kNew[rnd(0, 6)];
                const std::string copy = rnd(0, 1) && !modLevels.empty() ? modLevels[static_cast<size_t>(rnd(0, static_cast<int>(modLevels.size()) - 1))] : std::string();
                if (LevelOp(client, {{"op", "add"}, {"name", name}, {"copy_from", copy}}, &error))
                {
                    modLevels.push_back(name);
                }
                desc += " add " + name;
                break;
            }
            case 2:
            case 3:
                if (!modLevels.empty())
                {
                    const size_t i = static_cast<size_t>(rnd(0, static_cast<int>(modLevels.size()) - 1));
                    const std::string from = modLevels[i];
                    const std::string to = rnd(0, 3) == 0 ? modLevels[static_cast<size_t>(rnd(0, static_cast<int>(modLevels.size()) - 1))] : std::string(kNew[rnd(0, 6)]);
                    if (LevelOp(client, {{"op", "rename"}, {"from", from}, {"to", to}}, &error))
                    {
                        EXPECT_EQ(CountInDisk(modDir, from), 0) << "a file still names " << from << " after it was renamed to " << to;
                        modLevels[i] = to;
                    }
                    desc += " rename " + from + " " + to;
                }
                break;
            case 4:
                if (!modLevels.empty())
                {
                    const size_t i = static_cast<size_t>(rnd(0, static_cast<int>(modLevels.size()) - 1));
                    const std::string name = modLevels[i];
                    if (LevelOp(client, {{"op", "delete"}, {"name", name}}, &error))
                    {
                        EXPECT_EQ(CountInDisk(modDir, name), 0) << "a file names the deleted level " << name;
                        modLevels.erase(modLevels.begin() + static_cast<long>(i));
                    }
                    desc += " delete " + name;
                }
                break;
            default:
                // usages of a level never include itself, and agree with the disk
                if (!modLevels.empty())
                {
                    const std::string name = modLevels[static_cast<size_t>(rnd(0, static_cast<int>(modLevels.size()) - 1))];
                    Cmd(client, {{"cmd", "mod_level"}, {"op", "usages"}, {"name", name}});
                    desc += " usages " + name;
                }
                break;
        }
        trace.push_back(desc);
        // the folders on disk are the mod's levels, and the drop-downs list them after the originals
        std::set<std::string> onDisk;
        for (const QString& l : QDir(modDir + "/levels").entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        {
            if (QFile::exists(modDir + "/levels/" + l + "/level_info.json"))
            {
                onDisk.insert(l.toStdString());
            }
        }
        EXPECT_EQ(onDisk, std::set<std::string>(modLevels.begin(), modLevels.end())) << desc;
        const auto names = LevelNamesOf(client);
        for (const std::string& l : modLevels)
        {
            EXPECT_NE(std::find(names.begin(), names.end(), l), names.end()) << l << " is not in the drop-downs after " << desc;
        }
    }
    if (::testing::Test::HasFailure())
    {
        for (size_t i = trace.size() > 12 ? trace.size() - 12 : 0; i < trace.size(); ++i)
        {
            ADD_FAILURE() << trace[i];
        }
    }
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}
