// The colour tables (tints and palettes) of a level and of an AE ender path: edited as undo steps, saved with the level or the path, previews of the objects drawn with the tint (a pixel check),
// and a random run of operations on the level's tables.

#include "EditorAutomationTestHelpers.hpp"
#include <QDir>
#include <QFile>
#include <QThread>
#include <random>
#include <set>

using namespace AutomationTest;

namespace
{
    const QString kFixtures = QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/sprites");

    nlohmann::json Colours(AutomationClient& client, const char* target, const nlohmann::json& extra = nlohmann::json::object())
    {
        nlohmann::json cmd = extra;
        cmd["target"] = target;
        if (!cmd.contains("cmd"))
        {
            cmd["cmd"] = "colours_state";
        }
        const auto resp = client.Call(cmd);
        EXPECT_TRUE(resp.value("ok", false)) << cmd.dump() << " -> " << resp.dump();
        return resp.value("ok", false) ? resp.at("result") : nlohmann::json::object();
    }

    // the editor's answer to an edit: ok or not (a refusal says why)
    bool Edit(AutomationClient& client, const char* target, const nlohmann::json& cmd, std::string* error = nullptr)
    {
        nlohmann::json c = cmd;
        c["target"] = target;
        const auto resp = client.Call(c);
        EXPECT_TRUE(resp.value("ok", false)) << c.dump() << " -> " << resp.dump();
        const nlohmann::json r = resp.value("ok", false) ? resp.at("result") : nlohmann::json::object();
        if (error)
        {
            *error = r.value("error", std::string());
        }
        return r.value("ok", false);
    }

    // A mod with a level "mines" and the fixture path with a slig and a door as its path 1
    bool MakeMod(AutomationClient& client, const QString& modDir, const std::function<void(nlohmann::json&)>& changePath = nullptr, const QByteArray& levelInfo = "{\"paths\":[{\"path_id\":\"1\"}]}")
    {
        if (!CreateNewMod(client, modDir, "Colour Mod", "Tester", 1))
        {
            return false;
        }
        QDir().mkpath(modDir + "/levels/mines/1");
        QFile src(kFixtures + "/slig_and_door_path.json");
        if (!src.open(QIODevice::ReadOnly))
        {
            return false;
        }
        nlohmann::json j = nlohmann::json::parse(src.readAll().toStdString());
        if (changePath)
        {
            changePath(j);
        }
        QFile path(modDir + "/levels/mines/1/path.json");
        QFile info(modDir + "/levels/mines/level_info.json");
        if (!path.open(QIODevice::WriteOnly) || path.write(QByteArray::fromStdString(j.dump(1))) < 0 || (!levelInfo.isEmpty() && (!info.open(QIODevice::WriteOnly) || info.write(levelInfo) < 0)))
        {
            return false;
        }
        return true;
    }

    nlohmann::json FindByName(const nlohmann::json& items, const std::string& tlvName)
    {
        for (const auto& item : items)
        {
            if (item.value("kind", std::string()) == "map_object" && item.value("tlvName", std::string()) == tlvName)
            {
                return item;
            }
        }
        return nlohmann::json();
    }
} // namespace

TEST(EditorColours, TheLevelNodeEditsTintsAndPalettesAsUndoStepsAndSavesThemKeepingUnknownKeys)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("ColourMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    ASSERT_TRUE(MakeMod(client, modDir, nullptr, "{\"paths\":[{\"path_id\":\"1\"}],\"future\":{\"a\":1},\"tints\":{\"mystery_class\":[1,2,3]},\"reverb\":4}"));
    // the mod tree does not know the level yet (it was written after the mod): open the mod's folder again through the recent mods
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (modDir + "/levels/mines/1/path.json").toStdString()}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "show_level"}, {"level", "mines"}}).value("ok", false));

    nlohmann::json s = Colours(client, "level");
    ASSERT_TRUE(s.at("visible").get<bool>());
    EXPECT_TRUE(s.at("editable").get<bool>());
    EXPECT_EQ(s.at("tints").at("mystery_class"), nlohmann::json::array({1, 2, 3})) << "a class the editor does not know is shown";
    EXPECT_NE(s.at("note").get<std::string>().find("level_info.json"), std::string::npos);

    // a table row: add (a free class is chosen), colour, class, a bad value is refused and says why
    std::string error;
    ASSERT_TRUE(Edit(client, "level", {{"cmd", "colours_add_tint"}, {"class", "slig"}}));
    ASSERT_TRUE(Edit(client, "level", {{"cmd", "colours_set_tint"}, {"class", "slig"}, {"r", 60}, {"g", 90}, {"b", 120}}));
    EXPECT_FALSE(Edit(client, "level", {{"cmd", "colours_set_tint"}, {"class", "slig"}, {"r", 300}, {"g", 1}, {"b", 1}}, &error));
    EXPECT_NE(error.find("0 to 255"), std::string::npos) << error;
    EXPECT_FALSE(Edit(client, "level", {{"cmd", "colours_add_tint"}, {"class", "slig"}}, &error)) << "one row per class";
    ASSERT_TRUE(Edit(client, "level", {{"cmd", "colours_set_tint_class"}, {"from", "slig"}, {"to", "abe"}}));
    ASSERT_TRUE(Edit(client, "level", {{"cmd", "colours_add_palette"}, {"class", "slig"}}));
    EXPECT_FALSE(Edit(client, "level", {{"cmd", "colours_set_palette"}, {"class", "slig"}, {"file", "not_a_palette.png"}}, &error));
    ASSERT_TRUE(Edit(client, "level", {{"cmd", "colours_set_palette"}, {"class", "slig"}, {"file", "stock_yards_slig.pal"}}));
    s = Colours(client, "level");
    EXPECT_EQ(s.at("tints").at("abe"), nlohmann::json::array({60, 90, 120}));
    EXPECT_FALSE(s.at("tints").contains("slig"));
    EXPECT_EQ(s.at("palettes").at("slig"), "stock_yards_slig.pal");
    EXPECT_EQ(s.at("shownTints").dump(), nlohmann::json::array({nlohmann::json::array({"abe", "60", "90", "120"}), nlohmann::json::array({"mystery_class", "1", "2", "3"})}).dump()) << "the table shows what the tables have";
    // The note under the Palettes table says previews show tints only: it is in the widget (found by its name)
    EXPECT_TRUE(client.Call({{"cmd", "get_state"}, {"target", "@visible:coloursPaletteNote"}}).value("ok", false));

    // Every edit was an undo step of the level (the real Undo acts on the level panel): the whole history back, the level clean again
    int undone = 0;
    while (undone < 20)
    {
        const auto before = Colours(client, "level").dump();
        ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
        if (Colours(client, "level").dump() == before)
        {
            break;
        }
        ++undone;
    }
    EXPECT_GE(undone, 5);
    s = Colours(client, "level");
    EXPECT_EQ(s.at("tints").size(), 1u);
    EXPECT_TRUE(s.at("palettes").empty());
    for (int i = 0; i < undone; ++i)
    {
        ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_redo"}}).value("ok", false));
    }
    s = Colours(client, "level");
    EXPECT_EQ(s.at("tints").at("abe"), nlohmann::json::array({60, 90, 120}));

    // Save: level_info.json has the tables, and every other key is kept
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_save_path"}}).value("ok", false));
    QFile f(modDir + "/levels/mines/level_info.json");
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    const nlohmann::json saved = nlohmann::json::parse(f.readAll().toStdString());
    EXPECT_EQ(saved.at("tints").at("abe"), nlohmann::json::array({60, 90, 120}));
    EXPECT_EQ(saved.at("tints").at("mystery_class"), nlohmann::json::array({1, 2, 3}));
    EXPECT_EQ(saved.at("palettes").at("slig"), "stock_yards_slig.pal");
    EXPECT_EQ(saved.at("future").at("a"), 1);
    EXPECT_EQ(saved.at("reverb"), 4);

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorColours, ASpritePreviewChangesWhenATintRowIsEditedAndComesBackOnUndo)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("PixelMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    ASSERT_TRUE(MakeMod(client, modDir));
    // the sprites on, only what the game draws, no shadow zones
    const auto actionChecked = [&](const char* name)
    {
        const auto resp = client.Call({{"cmd", "list_actions"}});
        for (const auto& a : resp.at("result"))
        {
            if (a.value("objectName", std::string()) == name)
            {
                return a.value("checked", false);
            }
        }
        return false;
    };
    if (!actionChecked("actionShowSprites"))
    {
        client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
    }
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (modDir + "/levels/mines/1/path.json").toStdString()}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionShowOverlays"}}).value("ok", false));
    const nlohmann::json slig = FindByName(GetSceneItems(client), "slig");
    ASSERT_FALSE(slig.is_null());
    ASSERT_EQ(slig.value("sprite", std::string()), "shown");
    ASSERT_TRUE(client.Call({{"cmd", "center_view"}, {"x", slig.at("spriteX").get<double>() + 6.0}, {"y", slig.at("spriteY").get<double>() + 2.0}, {"scale", 12.0}, {"width", 900}, {"height", 600}}).value("ok", false));
    // The fixture's slig picture has green and red pixels: a quarter in from the left is one of them
    const auto sample = [&]()
    {
        client.Call({{"cmd", "show_path"}}); // (the level's settings are a tab: the path comes back to the front to be looked at)
        client.Call({{"cmd", "ping"}});
        const auto resp = client.Call({{"cmd", "screenshot"}, {"target", "@visible:graphicsView"}});
        QImage image;
        EXPECT_TRUE(image.loadFromData(QByteArray::fromBase64(QByteArray::fromStdString(resp.at("result").at("png_base64").get<std::string>()))));
        const auto at = client.Call({{"cmd", "scene_to_view"}, {"x", slig.at("spriteX").get<double>() + slig.at("spriteWidth").get<double>() * 0.25}, {"y", slig.at("spriteY").get<double>() + slig.at("spriteHeight").get<double>() / 2}}).at("result");
        return image.pixelColor(at.at("x").get<int>(), at.at("y").get<int>());
    };
    const QColor plain = sample();
    EXPECT_GT(std::max(plain.red(), plain.green()), 100) << "the picture's own colour";

    // The level's tint for the class of the object: the preview is multiplied by it (the same colour the game gives the object)
    ASSERT_TRUE(client.Call({{"cmd", "show_level"}, {"level", "mines"}}).value("ok", false));
    ASSERT_TRUE(Edit(client, "level", {{"cmd", "colours_add_tint"}, {"class", "slig"}}));
    ASSERT_TRUE(Edit(client, "level", {{"cmd", "colours_set_tint"}, {"class", "slig"}, {"r", 20}, {"g", 20}, {"b", 20}}));
    const QColor tinted = sample();
    EXPECT_LT(std::max(tinted.red(), tinted.green()), 50) << "the sprite is drawn with the level's tint: dark";
    // A tint of another class does not touch it
    ASSERT_TRUE(Edit(client, "level", {{"cmd", "colours_set_tint_class"}, {"from", "slig"}, {"to", "mudokon"}}));
    const QColor otherClass = sample();
    EXPECT_GT(std::max(otherClass.red(), otherClass.green()), 100) << "the tint is for another class";
    ASSERT_TRUE(Edit(client, "level", {{"cmd", "colours_set_tint_class"}, {"from", "mudokon"}, {"to", "slig"}}));
    EXPECT_LT(std::max(sample().red(), sample().green()), 50);
    // Undo: the colour comes back (the Undo action acts on the level's settings tab, which is brought back: the sampling showed the path)
    ASSERT_TRUE(client.Call({{"cmd", "show_level"}, {"level", "mines"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false)); // class back to mudokon
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false)); // class slig, tint 20
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false)); // tint 127 (the row added)
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false)); // no row
    EXPECT_TRUE(Colours(client, "level").at("tints").empty());
    const QColor back = sample();
    EXPECT_GT(std::max(back.red(), back.green()), 100) << "after undo the preview is as it was";
    EXPECT_EQ(back.name(), plain.name());
    ASSERT_TRUE(client.Call({{"cmd", "show_level"}, {"level", "mines"}}).value("ok", false));
    for (int i = 0; i < 4; ++i)
    {
        ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_redo"}}).value("ok", false));
    }
    EXPECT_LT(std::max(sample().red(), sample().green()), 50) << "redo tints it again";

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorColours, AnAeEnderPathHasItsOwnTablesThatReplaceTheLevelsAndAPathWithoutShowsTheLevelsReadOnly)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("EnderMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    // an ender path: it has values of its own (a reverb), and tints of its own
    ASSERT_TRUE(MakeMod(client, modDir, [](nlohmann::json& j)
        {
            j["map"]["reverb"] = 5;
            j["map"]["tints"] = {{"slig", {40, 50, 60}}};
        }, "{\"paths\":[{\"path_id\":\"1\"}],\"tints\":{\"slig\":[100,100,100],\"abe\":[110,110,110]}}"));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (modDir + "/levels/mines/1/path.json").toStdString()}}).value("ok", false));
    nlohmann::json s = Colours(client, "path");
    ASSERT_TRUE(s.at("visible").get<bool>());
    EXPECT_TRUE(s.at("editable").get<bool>());
    EXPECT_TRUE(s.at("overridden").get<bool>());
    EXPECT_NE(s.at("note").get<std::string>().find("OWN"), std::string::npos) << "a clear marker that it replaces the level's: " << s.at("note");
    EXPECT_EQ(s.at("tints").at("slig"), nlohmann::json::array({40, 50, 60}));
    EXPECT_FALSE(s.at("tints").contains("abe")) << "the path's table replaces the level's as a whole";

    // an edit is an undo step of the path and a change of its map
    ASSERT_TRUE(Edit(client, "path", {{"cmd", "colours_set_tint"}, {"class", "slig"}, {"r", 1}, {"g", 2}, {"b", 3}}));
    auto model = [&]() {
        const auto r = client.Call({{"cmd", "get_model_json"}}).at("result").at("json");
        return r.is_string() ? nlohmann::json::parse(r.get<std::string>()) : r;
    };
    EXPECT_EQ(model().at("map").at("tints").at("slig"), nlohmann::json::array({1, 2, 3}));
    ASSERT_TRUE(client.Call({{"cmd", "focus"}, {"target", "@visible:graphicsView"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    EXPECT_EQ(model().at("map").at("tints").at("slig"), nlohmann::json::array({40, 50, 60}));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_redo"}}).value("ok", false));
    // Taking the colours of its own away: the path uses the level's, shown read only
    ASSERT_TRUE(Edit(client, "path", {{"cmd", "colours_override"}, {"on", false}}));
    s = Colours(client, "path");
    EXPECT_FALSE(s.at("overridden").get<bool>());
    EXPECT_FALSE(s.at("editable").get<bool>());
    EXPECT_EQ(s.at("tints").at("abe"), nlohmann::json::array({110, 110, 110})) << "the level's colours";
    EXPECT_NE(s.at("note").get<std::string>().find("level's"), std::string::npos);
    EXPECT_FALSE(model().at("map").contains("tints"));
    EXPECT_FALSE(Edit(client, "path", {{"cmd", "colours_set_tint"}, {"class", "slig"}, {"r", 1}, {"g", 2}, {"b", 3}}));
    // and giving it its own again starts from a copy of the level's
    ASSERT_TRUE(Edit(client, "path", {{"cmd", "colours_override"}, {"on", true}}));
    s = Colours(client, "path");
    EXPECT_TRUE(s.at("editable").get<bool>());
    EXPECT_EQ(s.at("tints").at("abe"), nlohmann::json::array({110, 110, 110}));
    EXPECT_TRUE(model().at("map").at("tints").contains("abe"));

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorColours, APathThatIsNotAnEnderPathHasNoColourTablesOfItsOwn)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("PlainMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    ASSERT_TRUE(MakeMod(client, modDir));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (modDir + "/levels/mines/1/path.json").toStdString()}}).value("ok", false));
    const nlohmann::json s = Colours(client, "path");
    EXPECT_FALSE(s.at("visible").get<bool>()) << "only an AE ender path carries colours of its own: the level's tables are the level node's";
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorRandomGui, RandomColourTableOperationsKeepTheTablesEqualToTheLevelAndTheFileAfterASave)
{
    const QByteArray seedText = qgetenv("EDITOR_GUI_FUZZ_SEED");
    const QByteArray stepsText = qgetenv("EDITOR_GUI_FUZZ_STEPS");
    const unsigned seed = seedText.isEmpty() ? 20261130u : seedText.toUInt();
    const int steps = stepsText.isEmpty() ? 80 : stepsText.toInt();
    std::fprintf(stderr, "[colour fuzz] seed %u steps %d\n", seed, steps);
    SCOPED_TRACE("seed " + std::to_string(seed));
    std::mt19937 rng(seed);
    const auto rnd = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };

    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("FuzzColourMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    ASSERT_TRUE(MakeMod(client, modDir, nullptr, "{\"paths\":[{\"path_id\":\"1\"}],\"tints\":{\"unknown_class\":[9,9,9]},\"future\":1}"));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (modDir + "/levels/mines/1/path.json").toStdString()}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "show_level"}, {"level", "mines"}}).value("ok", false));

    static const char* const kClasses[] = {"slig", "abe", "mudokon", "lever", "slog", "unknown_class", "paramite"};
    static const char* const kFiles[] = {"a.pal", "stock_yards_slig.pal", "bomb.pal", "bad.png", "x"};
    const auto pick = [&]() { return std::string(kClasses[rnd(0, 6)]); };
    std::vector<std::string> trace;
    const auto check = [&](const std::string& when)
    {
        SCOPED_TRACE(when);
        const nlohmann::json s = Colours(client, "level");
        // the tables show what the level has
        nlohmann::json expected = nlohmann::json::array();
        for (auto it = s.at("tints").begin(); it != s.at("tints").end(); ++it)
        {
            expected.push_back(nlohmann::json::array({it.key(), std::to_string(it.value()[0].get<int>()), std::to_string(it.value()[1].get<int>()), std::to_string(it.value()[2].get<int>())}));
        }
        EXPECT_EQ(s.at("shownTints").dump(), expected.dump()) << "the tints table does not show the level's tints";
        nlohmann::json expectedPal = nlohmann::json::array();
        for (auto it = s.at("palettes").begin(); it != s.at("palettes").end(); ++it)
        {
            expectedPal.push_back(nlohmann::json::array({it.key(), it.value().get<std::string>()}));
        }
        EXPECT_EQ(s.at("shownPalettes").dump(), expectedPal.dump());
        for (auto it = s.at("tints").begin(); it != s.at("tints").end(); ++it)
        {
            for (const auto& c : it.value())
            {
                EXPECT_GE(c.get<int>(), 0);
                EXPECT_LE(c.get<int>(), 255);
            }
        }
    };
    check("opened");
    for (int step = 0; step < steps && !::testing::Test::HasFailure(); ++step)
    {
        const int what = rnd(0, 10);
        std::string desc = "step " + std::to_string(step) + " op " + std::to_string(what);
        switch (what)
        {
            case 0: case 1:
                Edit(client, "level", {{"cmd", "colours_add_tint"}, {"class", pick()}});
                break;
            case 2: case 3:
                Edit(client, "level", {{"cmd", "colours_set_tint"}, {"class", pick()}, {"r", rnd(-5, 260)}, {"g", rnd(0, 255)}, {"b", rnd(0, 255)}});
                break;
            case 4:
                Edit(client, "level", {{"cmd", "colours_remove_tint"}, {"class", pick()}});
                break;
            case 5:
                Edit(client, "level", {{"cmd", "colours_set_tint_class"}, {"from", pick()}, {"to", pick()}});
                break;
            case 6:
                Edit(client, "level", {{"cmd", "colours_add_palette"}, {"class", pick()}});
                break;
            case 7:
                Edit(client, "level", {{"cmd", "colours_set_palette"}, {"class", pick()}, {"file", kFiles[rnd(0, 4)]}});
                break;
            case 8:
                client.Call({{"cmd", "click"}, {"target", rnd(0, 1) ? "action_undo" : "action_redo"}});
                break;
            case 9:
                Edit(client, "level", {{"cmd", "colours_remove_palette"}, {"class", pick()}});
                break;
            default:
                if (client.Call({{"cmd", "click"}, {"target", "action_save_path"}}).value("ok", false))
                {
                    // the file has the tables, and the keys the editor does not know
                    const nlohmann::json s = Colours(client, "level");
                    QFile f(modDir + "/levels/mines/level_info.json");
                    EXPECT_TRUE(f.open(QIODevice::ReadOnly));
                    const nlohmann::json saved = nlohmann::json::parse(f.readAll().toStdString());
                    EXPECT_EQ(saved.value("tints", nlohmann::json::object()).dump(), s.at("tints").dump()) << "the file's tints are not the table's";
                    EXPECT_EQ(saved.value("palettes", nlohmann::json::object()).dump(), s.at("palettes").dump());
                    EXPECT_EQ(saved.at("future"), 1) << "an unknown key was lost";
                    desc += " save";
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
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// A mod's level_info.json REPLACES the game's whole (the engine does not merge them): a level of the mod that has none shows the game's, and the first save writes a full copy with the edit in it
TEST(EditorColours, ALevelOfTheModWithNoLevelInfoShowsTheGamesAndTheFirstSaveWritesAFullCopyWithOnlyTheEdit)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString modDir = tempDir.filePath("CopyMod");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    ASSERT_TRUE(MakeMod(client, modDir, nullptr, QByteArray())); // no level_info.json in the mod
    ASSERT_FALSE(QFile::exists(modDir + "/levels/mines/level_info.json"));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (modDir + "/levels/mines/1/path.json").toStdString()}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "show_level"}, {"level", "mines"}}).value("ok", false));
    // the path tab's level rows are the game's values too (the same lookup as the Level tab)
    {
        const auto values = client.Call({{"cmd", "level_values"}});
        ASSERT_TRUE(values.value("ok", false));
        EXPECT_EQ(values.at("result").value("reverb", -1), 5) << values.dump();
        EXPECT_EQ(values.at("result").value("backgroundMusic", -1), 7);
    }
    // the game's values, and the note says so
    EXPECT_EQ(Colours(client, "level").at("tints").at("mudokon"), nlohmann::json::array({90, 80, 70}));
    EXPECT_EQ(Colours(client, "level").at("palettes").at("slig"), "stock_yards_slig.pal");
    ASSERT_TRUE(Edit(client, "level", {{"cmd", "colours_add_tint"}, {"class", "slig"}}));
    ASSERT_TRUE(Edit(client, "level", {{"cmd", "colours_set_tint"}, {"class", "slig"}, {"r", 60}, {"g", 90}, {"b", 120}}));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_save_path"}}).value("ok", false));
    QFile saved(modDir + "/levels/mines/level_info.json");
    ASSERT_TRUE(saved.open(QIODevice::ReadOnly));
    const nlohmann::json mine = nlohmann::json::parse(saved.readAll().toStdString());
    QFile game(kFixtures + "/data/relive_data/ae/levels/mines/level_info.json");
    ASSERT_TRUE(game.open(QIODevice::ReadOnly));
    nlohmann::json expected = nlohmann::json::parse(game.readAll().toStdString());
    expected["tints"]["slig"] = {60, 90, 120};
    // the mod's folder holds path 1 only: `paths` is what the folder holds (not the game's list of 1 and 2) and `files_in` (the game's level that holds the files) is gone, as Copy level from the game does
    expected["paths"] = nlohmann::json::array({{{"path_id", "1"}}});
    expected.erase("files_in");
    EXPECT_EQ(mine, expected) << "the saved file is the game's file except for the one tint and the path list: " << mine.dump();
    // remove override: the mod's file goes, the game's is what the level is again
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "levelRemoveOverride"}}).value("ok", false));
    EXPECT_FALSE(QFile::exists(modDir + "/levels/mines/level_info.json"));
    EXPECT_FALSE(Colours(client, "level").at("tints").contains("slig"));
    EXPECT_EQ(Colours(client, "level").at("tints").at("mudokon"), nlohmann::json::array({90, 80, 70}));
    // the editor never writes a theme.json: a themed object of the mod is only a name in its path
    EXPECT_FALSE(QDir(modDir).entryList({"theme.json"}, QDir::Files).size() > 0);
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}
