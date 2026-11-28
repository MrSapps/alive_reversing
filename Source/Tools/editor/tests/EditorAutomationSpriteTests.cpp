// Sprites: a path opened with sprites on shows each object's animation on its rectangle (for a
// type that has one), the Options menu's "Show sprites" turns them off and on, and a sprite that
// cannot be loaded says why. The animations come from a tiny fixture (tests/fixtures/sprites), not
// from anyone's game data.

#include "EditorAutomationTestHelpers.hpp"

using namespace AutomationTest;

static nlohmann::json FindByName(const nlohmann::json& items, const std::string& tlvName)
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

static bool ActionChecked(AutomationClient& client, const std::string& objectName)
{
    const auto resp = client.Call({{"cmd", "list_actions"}});
    for (const auto& action : resp.at("result"))
    {
        if (action.value("objectName", std::string()) == objectName)
        {
            return action.value("checked", false);
        }
    }
    ADD_FAILURE() << "no action " << objectName;
    return false;
}

static const QString kFixtures = QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/sprites");

static void OpenFixturePath(AutomationClient& client)
{
    const auto resp = client.Call({{"cmd", "open_path"}, {"path", (kFixtures + "/slig_and_door_path.json").toStdString()}});
    ASSERT_TRUE(resp.value("ok", false));
    ASSERT_TRUE(resp.at("result").value("opened", false));
}

TEST(EditorAutomationSprites, ASligShowsItsSpriteOnItsRectangleAndTheToggleSwitchesItOff)
{
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));

    // The setting persists between runs in the editor's ini file: start from "on".
    if (!ActionChecked(client, "actionShowSprites"))
    {
        client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
    }
    ASSERT_TRUE(ActionChecked(client, "actionShowSprites"));

    OpenFixturePath(client);

    {
        const nlohmann::json items = GetSceneItems(client);
        const nlohmann::json slig = FindByName(items, "slig");
        ASSERT_FALSE(slig.is_null());
        EXPECT_EQ(slig.value("sprite", std::string()), "shown") << slig.dump();
        // The fixture's frame is 16 by 8 pixels, half scale: 16 * 23 / 40 * 0.5 by 4.
        EXPECT_NEAR(slig.at("spriteWidth").get<double>(), 16 * 23.0 / 40.0 * 0.5, 0.001);
        EXPECT_NEAR(slig.at("spriteHeight").get<double>(), 4.0, 0.001);

        // A door has a sprite by its theme; the fixture has no picture for it, which is the error outline, not nothing.
        const nlohmann::json door = FindByName(items, "door");
        ASSERT_FALSE(door.is_null());
        EXPECT_EQ(door.value("sprite", std::string()), "error");
    }

    client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
    EXPECT_FALSE(ActionChecked(client, "actionShowSprites"));
    EXPECT_EQ(FindByName(GetSceneItems(client), "slig").value("sprite", std::string()), "off");

    client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
    EXPECT_EQ(FindByName(GetSceneItems(client), "slig").value("sprite", std::string()), "shown");

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000)) << "editor did not exit";
}

TEST(EditorAutomationSprites, ASpriteThatCannotBeLoadedKeepsItsRectangleAndSaysWhy)
{
    // A data directory that has relive_data but no animations in it.
    QTemporaryDir emptyData;
    ASSERT_TRUE(emptyData.isValid());
    ASSERT_TRUE(QDir(emptyData.path()).mkpath("relive_data/ae"));

    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1").arg(emptyData.path())}));
    if (!ActionChecked(client, "actionShowSprites"))
    {
        client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
    }

    OpenFixturePath(client);

    const nlohmann::json slig = FindByName(GetSceneItems(client), "slig");
    ASSERT_FALSE(slig.is_null());
    EXPECT_EQ(slig.value("sprite", std::string()), "error");
    EXPECT_NE(slig.value("tooltip", std::string()).find("animations/slig/Slig_Idle"), std::string::npos) << slig.dump();
    // The rectangle is still what the item is.
    EXPECT_GT(slig.at("width").get<double>(), 0);

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000)) << "editor did not exit";
}

// A moving bomb is placed by the game on the track line under its rectangle (relive_lib/data_conversion/DisplayPlacement.cpp): the sprite follows the line, an edit of the line
// that leaves no line to find shows the error outline, and undo puts it back.
TEST(EditorAutomationSprites, ATrackLineObjectFollowsItsLineAndShowsTheErrorWhenTheLineIsGone)
{
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    if (!ActionChecked(client, "actionShowSprites"))
    {
        client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
    }
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kFixtures + "/bomb_and_track_path.json").toStdString()}}).value("ok", false));

    const nlohmann::json before = FindByName(GetSceneItems(client), "moving_bomb");
    ASSERT_FALSE(before.is_null());
    EXPECT_EQ(before.value("sprite", std::string()), "shown") << before.dump();
    EXPECT_EQ(before.value("placementProblem", std::string()), "") << before.dump();

    auto selectLine = [&]
    { DragView(client, SceneToView(client, 480, 368), SceneToView(client, 520, 372)); };

    auto modelJson = [&]
    { return client.Call({{"cmd", "get_model_json"}}).at("result").value("json", std::string()); };
    // Selecting is an undo step too: undo until the model is what it was
    auto undoTo = [&](const std::string& json)
    {
        for (int i = 0; i < 6 && modelJson() != json; i++)
        {
            ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
        }
        ASSERT_EQ(modelJson(), json);
    };
    const std::string savedJson = modelJson();

    // Move the line a long way down: the ray of the bomb no longer finds it
    selectLine();
    DragView(client, SceneToView(client, 500, 370), SceneToView(client, 500, 440));
    {
        const nlohmann::json moved = FindByName(GetSceneItems(client), "moving_bomb");
        EXPECT_NE(moved.value("placementProblem", std::string()), "") << moved.dump();
        EXPECT_NE(moved.at("spriteY").get<double>(), before.at("spriteY").get<double>()) << moved.dump();
    }
    undoTo(savedJson);
    {
        const nlohmann::json undone = FindByName(GetSceneItems(client), "moving_bomb");
        EXPECT_EQ(undone.value("placementProblem", std::string()), "") << undone.dump();
        EXPECT_EQ(undone.at("spriteX").get<double>(), before.at("spriteX").get<double>());
        EXPECT_EQ(undone.at("spriteY").get<double>(), before.at("spriteY").get<double>());
    }

    // Delete the line: the error outline; undo restores the sprite
    selectLine();
    ASSERT_TRUE(client.Call({{"cmd", "send_key"}, {"target", "graphicsView"}, {"key", "Delete"}}).value("ok", false));
    EXPECT_NE(FindByName(GetSceneItems(client), "moving_bomb").value("placementProblem", std::string()), "");
    undoTo(savedJson);
    {
        const nlohmann::json restored = FindByName(GetSceneItems(client), "moving_bomb");
        EXPECT_EQ(restored.value("placementProblem", std::string()), "") << restored.dump();
        EXPECT_EQ(restored.at("spriteY").get<double>(), before.at("spriteY").get<double>());
    }

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000)) << "editor did not exit";
}

// Screenshots of the cameras with the most distinct drawn types, to compare by eye with the game's. Only runs when RELIVE_EDITOR_SCREENSHOT_DIR (where the PNGs are
// written) and RELIVE_EDITOR_ORIGINAL_DATA (the converted data, with the animations) are set.
struct ShotCamera final
{
    const char* mGame;
    const char* mLevel;
    int mPath;
    int mCamX;
    int mCamY;
};

TEST(EditorAutomationSprites, ScreenshotsOfTheBusiestCameras)
{
    const QString outDir = qEnvironmentVariable("RELIVE_EDITOR_SCREENSHOT_DIR");
    const QString data = qEnvironmentVariable("RELIVE_EDITOR_ORIGINAL_DATA");
    if (outDir.isEmpty() || data.isEmpty())
    {
        std::printf("skipped: RELIVE_EDITOR_SCREENSHOT_DIR and RELIVE_EDITOR_ORIGINAL_DATA are not both set\n");
        return;
    }
    ASSERT_TRUE(QDir().mkpath(outDir));
    static const ShotCamera cameras[] = {
        {"ae", "mudomo_vault", 15, 3, 1}, {"ae", "feeco_depot", 4, 8, 1}, {"ae", "brewery", 21, 1, 1},
        {"ao", "stock_yards_return", 4, 3, 0}, {"ao", "stock_yards_return", 2, 0, 0}, {"ao", "rupture_farms", 16, 3, 2}};
    for (const ShotCamera& cam : cameras)
    {
        const bool ae = std::string(cam.mGame) == "ae";
        AutomationTest::EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/%2").arg(data, cam.mGame)}));
        if (!ActionChecked(client, "actionShowSprites"))
        {
            client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
        }
        const QString file = QStringLiteral("%1/%2/relive_data/%2/levels/%3/%4/path.json").arg(data, cam.mGame, cam.mLevel).arg(cam.mPath);
        ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", file.toStdString()}}).value("ok", false));
        const double w = ae ? 375 : 1024;
        const double h = ae ? 260 : 480;
        // A bigger window (an AO camera is 1024 wide: 2x needs 2048 pixels), then zoom in until the scale is at least 3 (AE) or 2 (AO) while the camera still fits
        const int winW = ae ? 1700 : 2500;
        const int winH = ae ? 1000 : 1300;
        const double wanted = ae ? 3.0 : 2.0;
        double scale = 0;
        for (int step = 0; step < 40; step++)
        {
            const auto r = client.Call({{"cmd", "center_view"}, {"x", (cam.mCamX + 0.5) * w}, {"y", (cam.mCamY + 0.5) * h}, {"zoom_in", step == 0 ? 0 : 1}, {"width", winW}, {"height", winH}});
            ASSERT_TRUE(r.value("ok", false));
            scale = r.at("result").at("scale").get<double>();
            const double viewW = r.at("result").at("viewWidth").get<double>();
            const double viewH = r.at("result").at("viewHeight").get<double>();
            if (scale >= wanted || w * (scale + 0.12) > viewW || h * (scale + 0.12) > viewH)
            {
                break;
            }
        }
        std::printf("ZOOM %s scale %.2f\n", cam.mLevel, scale);
        EXPECT_GE(scale, 2.0);
        const auto resp = client.Call({{"cmd", "screenshot"}, {"target", "graphicsView"}});
        ASSERT_TRUE(resp.value("ok", false));
        const QByteArray png = QByteArray::fromBase64(QByteArray::fromStdString(resp.at("result").at("png_base64").get<std::string>()));
        QFile out(QStringLiteral("%1/%2_%3_p%4_cam%5_%6_zoom.png").arg(outDir, cam.mGame, cam.mLevel).arg(cam.mPath).arg(cam.mCamX).arg(cam.mCamY));
        ASSERT_TRUE(out.open(QIODevice::WriteOnly));
        out.write(png);
        std::printf("SCREENSHOT %s\n", out.fileName().toStdString().c_str());
        StopEditor(editor);
        ASSERT_TRUE(editor.waitForFinished(5000));
    }
}

// The icon is not drawn under a sprite: it is hidden while the sprite is shown and comes back with sprites off (or when the sprite cannot be loaded).
TEST(EditorAutomationSprites, TheIconIsHiddenWhileTheSpriteIsShown)
{
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    if (!ActionChecked(client, "actionShowSprites"))
    {
        client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
    }
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kFixtures + "/bomb_and_track_path.json").toStdString()}}).value("ok", false));

    nlohmann::json wall = FindByName(GetSceneItems(client), "electric_wall");
    ASSERT_FALSE(wall.is_null());
    EXPECT_EQ(wall.value("sprite", std::string()), "shown") << wall.dump();
    EXPECT_TRUE(wall.value("hasIcon", false)) << wall.dump();
    EXPECT_FALSE(wall.value("iconShown", true)) << wall.dump();

    client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
    wall = FindByName(GetSceneItems(client), "electric_wall");
    EXPECT_EQ(wall.value("sprite", std::string()), "off");
    EXPECT_TRUE(wall.value("iconShown", false)) << wall.dump();

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000)) << "editor did not exit";
}

// A camera of AO data whose wells were baked (bake_ao_wells.py): the editor draws the camera image with the well's picture in it (and lists the well layers it
// reads), shown next to the same camera of the un-baked data. Only runs when RELIVE_EDITOR_WELL_SHOT_DIR (where the PNGs go), RELIVE_EDITOR_AO_UNBAKED and
// RELIVE_EDITOR_AO_BAKED (the two data directories) are set.
TEST(EditorAutomationSprites, ABakedWellCameraShowsItsPictureInTheEditor)
{
    const QString outDir = qEnvironmentVariable("RELIVE_EDITOR_WELL_SHOT_DIR");
    const QString unbaked = qEnvironmentVariable("RELIVE_EDITOR_AO_UNBAKED");
    const QString baked = qEnvironmentVariable("RELIVE_EDITOR_AO_BAKED");
    if (outDir.isEmpty() || unbaked.isEmpty() || baked.isEmpty())
    {
        std::printf("skipped: RELIVE_EDITOR_WELL_SHOT_DIR, RELIVE_EDITOR_AO_UNBAKED and RELIVE_EDITOR_AO_BAKED are not all set\n");
        return;
    }
    ASSERT_TRUE(QDir().mkpath(outDir));
    for (const auto& entry : {std::make_pair(unbaked, QString("unbaked")), std::make_pair(baked, QString("baked"))})
    {
        AutomationTest::EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1").arg(entry.first)}));
        const QString file = QStringLiteral("%1/relive_data/ao/levels/monsaic_lines/1/path.json").arg(entry.first);
        ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", file.toStdString()}}).value("ok", false));
        double scale = 0;
        for (int step = 0; step < 40; step++)
        {
            const auto r = client.Call({{"cmd", "center_view"}, {"x", (5 + 0.5) * 1024.0}, {"y", 0.5 * 480.0}, {"zoom_in", step == 0 ? 0 : 1}, {"width", 2500}, {"height", 1300}});
            scale = r.at("result").at("scale").get<double>();
            if (scale >= 2.0)
            {
                break;
            }
        }
        const auto resp = client.Call({{"cmd", "screenshot"}, {"target", "graphicsView"}});
        ASSERT_TRUE(resp.value("ok", false));
        const QByteArray png = QByteArray::fromBase64(QByteArray::fromStdString(resp.at("result").at("png_base64").get<std::string>()));
        QFile out(QStringLiteral("%1/ao_monsaic_lines_p1_cam11_%2.png").arg(outDir, entry.second));
        ASSERT_TRUE(out.open(QIODevice::WriteOnly));
        out.write(png);
        std::printf("SCREENSHOT %s\n", out.fileName().toStdString().c_str());
        StopEditor(editor);
        ASSERT_TRUE(editor.waitForFinished(5000));
    }
}

// An LCD screen shows its message: the text laid out by the game's own code (relive_lib/LcdLayout), clipped to the screen's window, with the message in the tooltip. Changing the message id
// changes the text and undo puts it back.
TEST(EditorAutomationSprites, AnLcdScreenShowsItsMessageAndFollowsItsMessageId)
{
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    if (!ActionChecked(client, "actionShowSprites"))
    {
        client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
    }
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kFixtures + "/lcd_screen_path.json").toStdString()}}).value("ok", false));

    auto screen = [&]
    { return FindByName(GetSceneItems(client), "lcd_screen"); };
    nlohmann::json item = screen();
    ASSERT_FALSE(item.is_null());
    EXPECT_EQ(item.value("sprite", std::string()), "shown") << item.dump();
    EXPECT_GT(item.at("spriteWidth").get<double>(), 20.0) << item.dump();
    const std::string first = item.value("tooltip", std::string());
    EXPECT_NE(first.find("equal opportunity employer"), std::string::npos) << first;
    EXPECT_NE(first.find("message 1"), std::string::npos) << first;

    // Select it and change its message id
    DragView(client, SceneToView(client, 390, 290), SceneToView(client, 530, 330));
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "treeWidget"}, {"row_text", "Message 1 ID"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Message 1 ID"}, {"value", 2}}).value("ok", false));
    item = screen();
    const std::string second = item.value("tooltip", std::string());
    EXPECT_NE(second.find("Work! Do it!"), std::string::npos) << second;
    EXPECT_EQ(second.find("equal opportunity"), std::string::npos) << second;

    for (int i = 0; i < 4 && screen().value("tooltip", std::string()) != first; i++)
    {
        ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    }
    EXPECT_EQ(screen().value("tooltip", std::string()), first);

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000)) << "editor did not exit";
}

// A camera with each type that draws LCD text (screens, status boards, counters), zoomed so one camera fills the view. Only runs when RELIVE_EDITOR_SCREENSHOT_DIR and
// RELIVE_EDITOR_ORIGINAL_DATA are set.
TEST(EditorAutomationSprites, ScreenshotsOfTheCamerasWithLcdText)
{
    const QString outDir = qEnvironmentVariable("RELIVE_EDITOR_SCREENSHOT_DIR");
    const QString data = qEnvironmentVariable("RELIVE_EDITOR_ORIGINAL_DATA");
    if (outDir.isEmpty() || data.isEmpty())
    {
        std::printf("skipped: RELIVE_EDITOR_SCREENSHOT_DIR and RELIVE_EDITOR_ORIGINAL_DATA are not both set\n");
        return;
    }
    ASSERT_TRUE(QDir().mkpath(outDir));
    struct Shot
    {
        const char* mGame;
        const char* mType;
        const char* mLevel;
        int mPath;
        int mCamX;
        int mCamY;
    };
    static const Shot shots[] = {
        {"ae", "lcd_screen", "bonewerkz", 1, 2, 2}, {"ae", "lcd_status_board", "barracks", 10, 1, 1}, {"ae", "gas_countdown", "barracks", 11, 5, 1}, {"ae", "colourful_meter", "bonewerkz", 11, 3, 1},
        {"ae", "brew_machine", "brewery", 11, 3, 1}, {"ao", "lcd_screen", "rupture_farms", 15, 1, 0}, {"ao", "lcd_status_board", "board_room", 6, 1, 3}, {"ao", "gas_countdown", "board_room", 6, 1, 0}};
    for (const Shot& shot : shots)
    {
        const bool ae = std::string(shot.mGame) == "ae";
        AutomationTest::EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/%2").arg(data, shot.mGame)}));
        if (!ActionChecked(client, "actionShowSprites"))
        {
            client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
        }
        const QString file = QStringLiteral("%1/%2/relive_data/%2/levels/%3/%4/path.json").arg(data, shot.mGame, shot.mLevel).arg(shot.mPath);
        ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", file.toStdString()}}).value("ok", false));
        const double w = ae ? 375 : 1024;
        const double h = ae ? 260 : 480;
        double scale = 0;
        for (int step = 0; step < 40; step++)
        {
            const auto r = client.Call({{"cmd", "center_view"}, {"x", (shot.mCamX + 0.5) * w}, {"y", (shot.mCamY + 0.5) * h}, {"zoom_in", step == 0 ? 0 : 1}, {"width", ae ? 1700 : 2500}, {"height", ae ? 1000 : 1300}});
            scale = r.at("result").at("scale").get<double>();
            if (scale >= (ae ? 3.0 : 2.0))
            {
                break;
            }
        }
        const auto resp = client.Call({{"cmd", "screenshot"}, {"target", "graphicsView"}});
        ASSERT_TRUE(resp.value("ok", false));
        const QByteArray png = QByteArray::fromBase64(QByteArray::fromStdString(resp.at("result").at("png_base64").get<std::string>()));
        QFile out(QStringLiteral("%1/lcd_%2_%3_%4_p%5_zoom.png").arg(outDir, shot.mGame, shot.mType, shot.mLevel).arg(shot.mPath));
        ASSERT_TRUE(out.open(QIODevice::WriteOnly));
        out.write(png);
        std::printf("SCREENSHOT %s (scale %.2f)\n", out.fileName().toStdString().c_str(), scale);
        StopEditor(editor);
        ASSERT_TRUE(editor.waitForFinished(5000));
    }
}
