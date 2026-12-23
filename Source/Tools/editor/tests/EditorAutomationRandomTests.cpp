// Random GUI level operations through the real editor (the automation commands: add, move, property set, connect, disconnect, delete, select, undo, redo, tab switches, save, close and reopen,
// autosave then kill then recover), checking after each that what the views show matches the model dump: the scene items against the model's objects and lines, the links against the model's objects, the
// Switches panel's ids against the ids the model's fields hold. A failure prints the seed (EDITOR_GUI_FUZZ_SEED=<n>, steps EDITOR_GUI_FUZZ_STEPS; default 60). ASan stays on.

#include "EditorAutomationTestHelpers.hpp"
#include <QDir>
#include <random>
#include <set>

using namespace AutomationTest;

namespace
{
    struct Obj
    {
        std::string tlv;
        std::string guid;
        int x = 0, y = 0, w = 0, h = 0;
        nlohmann::json json;
    };

    nlohmann::json ModelDump(AutomationClient& client)
    {
        const auto resp = client.Call({{"cmd", "get_model_json"}});
        EXPECT_TRUE(resp.value("ok", false));
        const auto j = resp.at("result").at("json");
        return j.is_string() ? nlohmann::json::parse(j.get<std::string>()) : j;
    }

    std::vector<Obj> ModelObjects(const nlohmann::json& model)
    {
        std::vector<Obj> out;
        for (const auto& camera : model.at("map").at("cameras"))
        {
            for (const auto& o : camera.at("map_objects"))
            {
                Obj obj;
                obj.json = o;
                obj.tlv = o.at("tlv_type").get<std::string>();
                const auto& b = o.at("base");
                obj.guid = b.at("id").at("guid").get<std::string>();
                obj.x = b.at("top_left_x").get<int>();
                obj.y = b.at("top_left_y").get<int>();
                obj.w = b.at("bottom_right_x").get<int>() - obj.x;
                obj.h = b.at("bottom_right_y").get<int>() - obj.y;
                out.push_back(std::move(obj));
            }
        }
        return out;
    }

    // What the views show must be what the model has
    void ExpectViewsMatch(AutomationClient& client, const std::string& when)
    {
        SCOPED_TRACE(when);
        const nlohmann::json model = ModelDump(client);
        const std::vector<Obj> objects = ModelObjects(model);
        std::set<std::tuple<std::string, int, int, int, int>> expected;
        for (const Obj& o : objects)
        {
            expected.insert({o.tlv, o.x, o.y, o.w, o.h});
        }
        std::set<std::tuple<std::string, int, int, int, int>> shown;
        int lines = 0;
        const nlohmann::json items = GetSceneItems(client);
        for (const auto& i : items)
        {
            if (i.value("kind", std::string()) == "map_object")
            {
                shown.insert({i.at("tlvName").get<std::string>(), static_cast<int>(i.at("xpos").get<double>()), static_cast<int>(i.at("ypos").get<double>()), static_cast<int>(i.at("width").get<double>()), static_cast<int>(i.at("height").get<double>())});
            }
            else if (i.value("kind", std::string()) == "collision_line")
            {
                ++lines;
            }
        }
        EXPECT_EQ(shown, expected) << "the scene does not show the model's objects";
        EXPECT_EQ(lines, static_cast<int>(model.at("map").at("collisions").size())) << "the scene does not show the model's lines";

        // The links: every end is an object of the model
        const auto resp = client.Call({{"cmd", "links"}, {"mode", "all"}});
        ASSERT_TRUE(resp.value("ok", false)) << resp.dump();
        std::set<std::tuple<std::string, int, int>> positions;
        for (const Obj& o : objects)
        {
            positions.insert({o.tlv, o.x, o.y});
        }
        for (const auto& l : resp.at("result").at("switchLinks"))
        {
            for (const char* side : {"writer", "reader"})
            {
                EXPECT_TRUE(positions.count({l.at(side).at("tlv").get<std::string>(), l.at(side).at("x").get<int>(), l.at(side).at("y").get<int>()})) << "a link ends at an object that is not in the model";
            }
        }
        // The Switches panel: every id it lists is held by a switch field of the model (it is rebuilt a moment after a change)
        std::set<std::string> held;
        for (const Obj& o : objects)
        {
            for (auto it = o.json.begin(); it != o.json.end(); ++it)
            {
                if (it.value().is_number_integer() && it.value().get<int>() >= 2)
                {
                    held.insert(std::to_string(it.value().get<int>()));
                }
            }
        }
        bool consistent = false;
        std::string extra;
        for (int attempt = 0; attempt < 20 && !consistent; ++attempt)
        {
            consistent = true;
            const auto panel = client.Call({{"cmd", "switches_panel"}}).at("result");
            for (const auto& row : panel.at("rows"))
            {
                if (!held.count(row.at("id").get<std::string>()))
                {
                    consistent = false;
                    extra = row.at("id").get<std::string>();
                }
            }
            if (!consistent)
            {
                QThread::msleep(40);
            }
        }
        EXPECT_TRUE(consistent) << "the Switches panel lists id " << extra << " that no field of the model holds";
    }

    bool Act(AutomationClient& client, const char* name)
    {
        return client.Call({{"cmd", "click"}, {"target", name}}).value("ok", false);
    }
} // namespace

TEST(EditorRandomGui, RandomOperationsKeepWhatTheViewsShowEqualToTheModelAndSurviveAKill)
{
    const QByteArray seedText = qgetenv("EDITOR_GUI_FUZZ_SEED");
    const QByteArray stepsText = qgetenv("EDITOR_GUI_FUZZ_STEPS");
    const unsigned seed = seedText.isEmpty() ? 20261129u : seedText.toUInt();
    const int steps = stepsText.isEmpty() ? 60 : stepsText.toInt();
    std::fprintf(stderr, "[gui fuzz] seed %u steps %d\n", seed, steps);
    SCOPED_TRACE("seed " + std::to_string(seed));
    std::mt19937 rng(seed);
    const auto rnd = [&](int lo, int hi)
    {
        return std::uniform_int_distribution<int>(lo, hi)(rng);
    };

    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString fixtures = QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/switches");
    QDir().mkpath(dir.filePath("levels/feeco_depot/3"));
    QDir().mkpath(dir.filePath("levels/feeco_depot/4"));
    const QString path3 = dir.filePath("levels/feeco_depot/3/path.json");
    const QString path4 = dir.filePath("levels/feeco_depot/4/path.json");
    ASSERT_TRUE(QFile::copy(fixtures + "/path.json", path3));
    ASSERT_TRUE(QFile::copy(fixtures + "/other/path.json", path4));

    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    const QString recoveryDir = editor.RecoveryDirectory();
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", path3.toStdString()}}).value("ok", false));
    ExpectViewsMatch(client, "opened");

    std::vector<std::string> trace;
    for (int step = 0; step < steps && !::testing::Test::HasFailure(); ++step)
    {
        const nlohmann::json model = ModelDump(client);
        const std::vector<Obj> objects = ModelObjects(model);
        const int what = rnd(0, 13);
        std::string desc = "step " + std::to_string(step) + " op " + std::to_string(what);
        switch (what)
        {
            case 0:
            case 1:
                if (!objects.empty())
                {
                    const Obj& t = objects[static_cast<size_t>(rnd(0, static_cast<int>(objects.size()) - 1))];
                    client.Call({{"cmd", "add_object"}, {"object", t.json}, {"x", rnd(0, 700)}, {"y", rnd(0, 200)}, {"width", rnd(12, 60)}, {"height", rnd(12, 60)}});
                    desc += " add " + t.tlv;
                }
                break;
            case 2:
                if (!objects.empty())
                {
                    const Obj& t = objects[static_cast<size_t>(rnd(0, static_cast<int>(objects.size()) - 1))];
                    client.Call({{"cmd", "move_object"}, {"guid", t.guid}, {"dx", rnd(-80, 80)}, {"dy", rnd(-40, 40)}});
                    desc += " move " + t.tlv;
                }
                break;
            case 3:
            case 4:
                Act(client, "action_undo");
                break;
            case 5:
                Act(client, "action_redo");
                break;
            case 6:
                if (!objects.empty())
                {
                    const Obj& t = objects[static_cast<size_t>(rnd(0, static_cast<int>(objects.size()) - 1))];
                    if (client.Call({{"cmd", "select_object_at"}, {"tlv", t.tlv}, {"x", t.x}, {"y", t.y}}).at("result").value("selected", false))
                    {
                        Act(client, "action_delete_selected_items");
                        desc += " delete " + t.tlv;
                    }
                }
                break;
            case 7:
            case 8:
            {
                if (objects.size() > 1)
                {
                    const Obj& w = objects[static_cast<size_t>(rnd(0, static_cast<int>(objects.size()) - 1))];
                    const Obj& r = objects[static_cast<size_t>(rnd(0, static_cast<int>(objects.size()) - 1))];
                    client.Call({{"cmd", "connect_switch"}, {"writer", {{"tlv", w.tlv}, {"x", w.x}, {"y", w.y}}}, {"reader", {{"tlv", r.tlv}, {"x", r.x}, {"y", r.y}}}});
                    desc += " connect " + w.tlv + " " + r.tlv;
                }
                break;
            }
            case 9:
                if (!objects.empty())
                {
                    const Obj& t = objects[static_cast<size_t>(rnd(0, static_cast<int>(objects.size()) - 1))];
                    client.Call({{"cmd", "disconnect_switch"}, {"object", {{"tlv", t.tlv}, {"x", t.x}, {"y", t.y}}}});
                    desc += " disconnect " + t.tlv;
                }
                break;
            case 10:
                if (!objects.empty())
                {
                    // a property through the panel
                    const Obj& t = objects[static_cast<size_t>(rnd(0, static_cast<int>(objects.size()) - 1))];
                    if (client.Call({{"cmd", "select_object_at"}, {"tlv", t.tlv}, {"x", t.x}, {"y", t.y}}).at("result").value("selected", false))
                    {
                        client.Call({{"cmd", "click_tree_item"}, {"target", "@visible:treeWidget"}, {"row_text", "xpos"}});
                        client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_xpos"}, {"value", rnd(0, 700)}});
                        desc += " xpos " + t.tlv;
                    }
                }
                break;
            case 11:
            {
                // another tab and back (the model of each tab stays its own)
                const nlohmann::json before = ModelDump(client);
                client.Call({{"cmd", "open_path"}, {"path", path4.toStdString()}});
                ExpectViewsMatch(client, desc + " (other tab)");
                client.Call({{"cmd", "open_path"}, {"path", path3.toStdString()}});
                EXPECT_EQ(ModelDump(client), before) << "switching tabs changed the model";
                break;
            }
            case 12:
            {
                // save, close, open again: the same
                if (Act(client, "action_save_path"))
                {
                    const nlohmann::json saved = ModelDump(client);
                    Act(client, "action_close_path");
                    client.Call({{"cmd", "open_path"}, {"path", path3.toStdString()}});
                    EXPECT_EQ(ModelDump(client), saved) << "close and open again after a save gives another model";
                }
                break;
            }
            default:
                break;
        }
        trace.push_back(desc);
        ExpectViewsMatch(client, desc);
    }
    if (::testing::Test::HasFailure())
    {
        for (size_t i = trace.size() > 12 ? trace.size() - 12 : 0; i < trace.size(); ++i)
        {
            ADD_FAILURE() << trace[i];
        }
    }

    // Autosave, then a kill: what is recovered is what was there
    const nlohmann::json beforeKill = ModelDump(client);
    const std::string beforeText = beforeKill.dump(4);
    bool copy = false;
    for (int i = 0; i < 100 && !copy; ++i)
    {
        for (const QString& name : QDir(recoveryDir).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        {
            QFile f(QDir(recoveryDir).filePath(name + "/model.json"));
            if (f.open(QIODevice::ReadOnly) && nlohmann::json::parse(f.readAll().toStdString(), nullptr, false) == beforeKill)
            {
                copy = true;
            }
        }
        if (!copy)
        {
            QThread::msleep(50);
        }
    }
    // (a model with no change since the last save has no copy: nothing to recover then)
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
        EXPECT_EQ(ModelDump(secondClient), beforeKill) << "the recovered model is not the one before the kill";
        ExpectViewsMatch(secondClient, "recovered");
        StopEditor(second);
        ASSERT_TRUE(second.waitForFinished(5000));
    }
}
