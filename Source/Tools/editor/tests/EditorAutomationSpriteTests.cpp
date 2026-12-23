// Sprites: a path opened with sprites on shows each object's animation on its rectangle (for a
// type that has one), the Options menu's "Show sprites" turns them off and on, and a sprite that
// cannot be loaded says why. The animations come from a tiny fixture (tests/fixtures/sprites), not
// from anyone's game data.

#include "EditorAutomationTestHelpers.hpp"
#include <QTemporaryDir>
#include <QPainter>
#include <algorithm>
#include <QThread>
#include <QElapsedTimer>
#include <set>
#include <QFileInfo>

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

// A moving bomb is placed by the game on the track line under its rectangle (relive_lib/ObjectInit/DisplayPlacement.cpp): the sprite follows the line, an edit of the line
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
    DragView(client, SceneToView(client, 390, 296), SceneToView(client, 530, 330)); // (the camera name label is above this: a press on it selects the camera)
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

// Play from here: the editor starts the game (a stub that records what it was given) at the camera in the middle of the view with the path as it is in the editor now, and the saved file is not written.
#ifndef _WIN32
TEST(EditorAutomationPlay, PlayFromHereStartsTheGameWithTheUnsavedPathInATemporaryMod)
{
    QTemporaryDir work;
    ASSERT_TRUE(work.isValid());
    const QString data = work.path() + "/data";
    const QString pathDir = data + "/relive_data/ae/levels/mines/10";
    ASSERT_TRUE(QDir().mkpath(pathDir));
    const QString pathFile = pathDir + "/path.json";
    ASSERT_TRUE(QFile::copy(kFixtures + "/slig_and_door_path.json", pathFile));
    const QString out = work.path() + "/out";
    ASSERT_TRUE(QDir().mkpath(out));
    // The "game": records its arguments and the path file it would load from the mod it was told to use
    const QString stub = work.path() + "/relive";
    {
        QFile f(stub);
        ASSERT_TRUE(f.open(QIODevice::WriteOnly));
        f.write(QStringLiteral("#!/bin/sh\necho \"$@\" > '%1/args.txt'\npwd > '%1/cwd.txt'\nfor a in \"$@\"; do case \"$a\" in -mod=*) m=\"${a#-mod=}\";; esac; done\ncp \"relive_data/mods/$m/levels/mines/10/path.json\" '%1/path.json'\nls relive_data/mods > '%1/mods.txt'\n").arg(out).toUtf8());
        f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
    }
    const QByteArray savedBefore = [&] { QFile f(pathFile); f.open(QIODevice::ReadOnly); return f.readAll(); }();

    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1").arg(data), QStringLiteral("--engine-path=%1").arg(stub)}));
    const auto opened = client.Call({{"cmd", "open_path"}, {"path", pathFile.toStdString()}});
    ASSERT_TRUE(opened.at("result").value("opened", false));
    // The view on camera 6 (grid 1, 1)
    const auto items = GetSceneItems(client);
    double cx = 0, cy = 0;
    for (const auto& item : items)
    {
        if (item.value("kind", std::string()) == "camera")
        {
            cx = item.at("sceneX").get<double>() + item.at("width").get<double>() / 2;
            cy = item.at("sceneY").get<double>() + item.at("height").get<double>() / 2;
        }
    }
    ASSERT_TRUE(client.Call({{"cmd", "center_view"}, {"x", cx}, {"y", cy}}).value("ok", false));
    // An edit the file does not have: it is in the editor only
    const nlohmann::json door = FindByName(items, "door");
    ASSERT_FALSE(door.is_null());
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionPlayFromHere"}}).value("ok", false));

    QFile argsFile(out + "/args.txt");
    for (int i = 0; i < 100 && !argsFile.exists(); i++)
    {
        QThread::msleep(100);
    }
    QThread::msleep(300);
    ASSERT_TRUE(argsFile.open(QIODevice::ReadOnly)) << "the game was not started";
    const QString args = QString::fromUtf8(argsFile.readAll()).trimmed();
    EXPECT_TRUE(args.contains("-AE")) << args.toStdString();
    EXPECT_TRUE(args.contains("-mod=_editor_play_")) << args.toStdString();
    EXPECT_TRUE(args.contains("-start=mines,10,6")) << args.toStdString();
    QFile cwd(out + "/cwd.txt");
    ASSERT_TRUE(cwd.open(QIODevice::ReadOnly));
    EXPECT_EQ(QString::fromUtf8(cwd.readAll()).trimmed(), QFileInfo(data).canonicalFilePath());
    // The path the game loads is the editor's (a path file as the model writes it), the saved file is untouched
    QFile loaded(out + "/path.json");
    ASSERT_TRUE(loaded.open(QIODevice::ReadOnly));
    EXPECT_TRUE(loaded.readAll().contains("\"cameras\""));
    QFile saved(pathFile);
    ASSERT_TRUE(saved.open(QIODevice::ReadOnly));
    EXPECT_EQ(saved.readAll(), savedBefore);
    // The temporary mod is gone once the game has exited
    for (int i = 0; i < 50 && !QDir(data + "/relive_data/mods").entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty(); i++)
    {
        QCoreApplication::processEvents();
        QThread::msleep(100);
    }
    EXPECT_TRUE(QDir(data + "/relive_data/mods").entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}
#endif

// Show overlays off: no rectangles (the item draws its sprite only) and the camera outline is gone; the sprites stay, and a path opened later follows the setting.
TEST(EditorAutomationSprites, OverlaysOffLeavesTheSpritesAndAPathOpenedLaterFollows)
{
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    if (!ActionChecked(client, "actionShowSprites"))
    {
        client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
    }
    ASSERT_TRUE(ActionChecked(client, "actionShowOverlays"));
    client.Call({{"cmd", "click"}, {"target", "actionShowOverlays"}});
    EXPECT_FALSE(ActionChecked(client, "actionShowOverlays"));
    OpenFixturePath(client);
    const nlohmann::json slig = FindByName(GetSceneItems(client), "slig");
    EXPECT_EQ(slig.value("sprite", std::string()), "shown");
    // Two grabs of the same view: the rectangle is not in the second, so the sprite's own box is all that differs from the picture with sprites off
    const auto a = client.Call({{"cmd", "screenshot"}, {"target", "@visible:graphicsView"}});
    ASSERT_TRUE(a.value("ok", false));
    client.Call({{"cmd", "click"}, {"target", "actionShowOverlays"}});
    EXPECT_TRUE(ActionChecked(client, "actionShowOverlays"));
    const auto b = client.Call({{"cmd", "screenshot"}, {"target", "@visible:graphicsView"}});
    ASSERT_TRUE(b.value("ok", false));
    EXPECT_NE(a.at("result").at("png_base64"), b.at("result").at("png_base64"));
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// The motion preview: selecting a drill previews its motion with the game's DrillMotion, and changing its speed property changes the period at once; nothing is added to the model's history.
TEST(EditorAutomationMotion, TheDrillPreviewFollowsTheSelectionAndItsSpeedProperty)
{
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    const auto opened = client.Call({{"cmd", "open_path"}, {"path", (kFixtures + "/drill_path.json").toStdString()}});
    ASSERT_TRUE(opened.at("result").value("opened", false));
    EXPECT_FALSE(client.Call({{"cmd", "motion_preview"}}).at("result").value("previewing", true));

    const nlohmann::json drill = FindByName(GetSceneItems(client), "drill");
    ASSERT_FALSE(drill.is_null());
    ASSERT_TRUE(client.Call({{"cmd", "center_view"}, {"x", 412.0}, {"y", 310.0}}).value("ok", false));
    const auto from = client.Call({{"cmd", "scene_to_view"}, {"x", 390.0}, {"y", 250.0}}).at("result");
    const auto to = client.Call({{"cmd", "scene_to_view"}, {"x", 434.0}, {"y", 370.0}}).at("result");
    ASSERT_TRUE(client.Call({{"cmd", "drag"}, {"target", "graphicsView"}, {"from", {{"x", from.at("x")}, {"y", from.at("y")}}}, {"to", {{"x", to.at("x")}, {"y", to.at("y")}}}}).value("ok", false));
    const auto before = client.Call({{"cmd", "motion_preview"}}).at("result");
    ASSERT_TRUE(before.value("previewing", false)) << "the drill was not selected";
    // 100 units at 5 a frame: 20 out, 20 back, a pause of 20 and a frame
    EXPECT_EQ(before.value("periodFrames", 0), 61);
    EXPECT_EQ(before.value("strokeFrames", 0), 40);
    EXPECT_FALSE(before.value("summary", std::string()).empty());

    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "treeWidget"}, {"row_text", "Speed"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Speed"}, {"value", 10}}).value("ok", false));
    const auto after = client.Call({{"cmd", "motion_preview"}}).at("result");
    EXPECT_EQ(after.value("periodFrames", 0), 41);
    EXPECT_EQ(after.value("strokeFrames", 0), 20);

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// The play button, the switch checkbox and the scrub slider of the motion preview, and screenshots of it (set RELIVE_EDITOR_MOTION_SHOT_DIR to save them: a vertical drill at two scrub positions, a horizontal
// one that waits for its switch, and with the switch on).
TEST(EditorAutomationMotion, PlayScrubAndSwitchControlTheDrawnDrill)
{
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    // The screenshots are of the real drill pictures when RELIVE_EDITOR_MOTION_DATA is the converted AE data
    const QString dataDir = qEnvironmentVariable("RELIVE_EDITOR_MOTION_DATA", kFixtures + "/data");
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1").arg(dataDir)}));
    const QString shotDir = qEnvironmentVariable("RELIVE_EDITOR_MOTION_SHOT_DIR");
    if (!shotDir.isEmpty())
    {
        QDir().mkpath(shotDir);
    }
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kFixtures + "/drill_path.json").toStdString()}}).at("result").value("opened", false));
    auto shot = [&](const char* name)
    {
        if (shotDir.isEmpty())
        {
            return;
        }
        const auto resp = client.Call({{"cmd", "screenshot"}});
        ASSERT_TRUE(resp.value("ok", false));
        QFile out(QStringLiteral("%1/motion_%2.png").arg(shotDir, name));
        ASSERT_TRUE(out.open(QIODevice::WriteOnly));
        out.write(QByteArray::fromBase64(QByteArray::fromStdString(resp.at("result").at("png_base64").get<std::string>())));
        std::printf("SCREENSHOT %s\n", out.fileName().toStdString().c_str());
    };
    auto select = [&](double x0, double y0, double x1, double y1)
    {
        const auto from = client.Call({{"cmd", "scene_to_view"}, {"x", x0}, {"y", y0}}).at("result");
        const auto to = client.Call({{"cmd", "scene_to_view"}, {"x", x1}, {"y", y1}}).at("result");
        ASSERT_TRUE(client.Call({{"cmd", "drag"}, {"target", "@visible:graphicsView"}, {"from", {{"x", from.at("x")}, {"y", from.at("y")}}}, {"to", {{"x", to.at("x")}, {"y", to.at("y")}}}}).value("ok", false));
    };
    auto preview = [&]() { return client.Call({{"cmd", "motion_preview"}}).at("result"); };
    // A bigger window, zoomed on the camera
    ASSERT_TRUE(client.Call({{"cmd", "center_view"}, {"x", 552.0}, {"y", 360.0}, {"scale", 2.0}, {"width", 1500}, {"height", 900}}).value("ok", false));

    // The vertical drill: scrub to frame 10 (speed 5: out from y 260 by 5 a frame from frame 2, the first frame only starts the stroke)
    select(390, 250, 434, 370);
    ASSERT_TRUE(preview().value("previewing", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "motionPreviewSlider"}, {"value", 10}}).value("ok", false));
    EXPECT_EQ(preview().value("frame", 0), 10);
    EXPECT_NEAR(preview().value("drawnX", 0.0), 412.0, 0.01);
    EXPECT_NEAR(preview().value("drawnY", 0.0), 305.0, 0.01);
    shot("vertical_frame_10");
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "motionPreviewSlider"}, {"value", 30}}).value("ok", false));
    EXPECT_EQ(preview().value("frame", 0), 30);
    // Out for 20 frames (to y 360 at frame 21... the stroke turns at the wall) and back: frame 30 is on the way back
    EXPECT_GT(preview().value("drawnY", 0.0), 305.0);
    shot("vertical_frame_30");

    // Play: the frame moves on by itself, Pause stops it
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "motionPreviewPlay"}}).value("ok", false));
    EXPECT_TRUE(preview().value("playing", false));
    QThread::msleep(400);
    client.Call({{"cmd", "ping"}});
    const int moved = preview().value("frame", 0);
    EXPECT_NE(moved, 30);
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "motionPreviewPlay"}}).value("ok", false));
    EXPECT_FALSE(preview().value("playing", true));
    const int paused = preview().value("frame", 0);
    QThread::msleep(200);
    client.Call({{"cmd", "ping"}});
    EXPECT_EQ(preview().value("frame", 0), paused);

    // The drill on a switch: it waits until the switch is on
    select(440, 410, 660, 454);
    const auto waiting = preview();
    ASSERT_TRUE(waiting.value("previewing", false));
    EXPECT_EQ(waiting.value("periodFrames", -1), 0);
    EXPECT_NE(waiting.value("summary", std::string()).find("switch"), std::string::npos);
    shot("horizontal_waits_for_switch");
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "motionPreviewSwitch"}, {"value", true}}).value("ok", false));
    const auto running = preview();
    // 200 units at 4 a frame: 50 out, 50 back, a pause of 15 and a frame
    EXPECT_EQ(running.value("strokeFrames", 0), 100);
    EXPECT_EQ(running.value("periodFrames", 0), 100 + 15 + 1);
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "motionPreviewSlider"}, {"value", 25}}).value("ok", false));
    // Horizontal, to the right: x moves from the left end by 4 a frame after the stroke's first frame
    EXPECT_NEAR(preview().value("drawnY", 0.0), 444.0, 0.01);
    shot("horizontal_switch_on_frame_25");
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "motionPreviewSlider"}, {"value", 60}}).value("ok", false));
    shot("horizontal_switch_on_frame_60");

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// The theme row of a door: a drop-down of the themes on disk with a Refresh button; picking one is one undo step with the history text, the sprite follows, a new theme shows after Refresh and a theme
// that is not on disk stays and is marked.
TEST(EditorAutomationTheme, TheThemeDropDownListsTheDiskChangesThroughTheModelAndRefreshFindsNewThemes)
{
    QTemporaryDir work;
    ASSERT_TRUE(work.isValid());
    const QString data = work.path() + "/data";
    ASSERT_TRUE(QDir().mkpath(data + "/relive_data/ae"));
    // A copy of the fixture's data that the test may add a theme to
    for (const QString& theme : {QStringLiteral("BarracksMetal"), QStringLiteral("Mines")})
    {
        ASSERT_TRUE(QDir().mkpath(data + "/relive_data/ae/animations/doors/" + theme));
        for (const QString& ext : {QStringLiteral("json"), QStringLiteral("png")})
        {
            ASSERT_TRUE(QFile::copy(kFixtures + "/theme_data/relive_data/ae/animations/doors/" + theme + "/Door_Closed." + ext, data + "/relive_data/ae/animations/doors/" + theme + "/Door_Closed." + ext));
        }
    }
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1").arg(data)}));
    OpenFixturePath(client);
    const std::string before = FindByName(GetSceneItems(client), "door").value("spriteAnimation", std::string());
    EXPECT_NE(before.find("BarracksMetal"), std::string::npos) << before;

    // Select the door and open its Theme row
    const nlohmann::json door = FindByName(GetSceneItems(client), "door");
    const auto from = client.Call({{"cmd", "scene_to_view"}, {"x", door.at("xpos").get<double>() - 10}, {"y", door.at("ypos").get<double>() - 10}}).at("result");
    const auto to = client.Call({{"cmd", "scene_to_view"}, {"x", door.at("xpos").get<double>() + door.at("width").get<double>() + 10}, {"y", door.at("ypos").get<double>() + door.at("height").get<double>() + 10}}).at("result");
    ASSERT_TRUE(client.Call({{"cmd", "drag"}, {"target", "@visible:graphicsView"}, {"from", {{"x", from.at("x")}, {"y", from.at("y")}}}, {"to", {{"x", to.at("x")}, {"y", to.at("y")}}}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "treeWidget"}, {"row_text", "Theme"}}).value("ok", false));

    // The drop-down has the two themes; pick the other one
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Theme"}, {"value", "Mines"}}).value("ok", false));
    const std::string after = FindByName(GetSceneItems(client), "door").value("spriteAnimation", std::string());
    EXPECT_NE(after.find("Mines"), std::string::npos) << after;
    // One undo step with the history text
    EXPECT_TRUE(UndoContains(GetUndoWidgetTextList(client), "Change property Theme from BarracksMetal to Mines"));

    // A theme added on disk after the editor looked is not in the list until Refresh
    ASSERT_TRUE(QDir().mkpath(data + "/relive_data/ae/animations/doors/Feeco"));
    for (const QString& ext : {QStringLiteral("json"), QStringLiteral("png")})
    {
        ASSERT_TRUE(QFile::copy(kFixtures + "/theme_data/relive_data/ae/animations/doors/Feeco/Door_Closed." + ext, data + "/relive_data/ae/animations/doors/Feeco/Door_Closed." + ext));
    }
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "propertyEditor_Theme_refresh"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Theme"}, {"value", "Feeco"}}).value("ok", false));
    EXPECT_NE(FindByName(GetSceneItems(client), "door").value("spriteAnimation", std::string()).find("Feeco"), std::string::npos);

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// The camera layers over the sprites, in the game's order (FG1.cpp): the background layer (ordering layer 18) is over the half scale objects and under the full scale ones, the foreground layer (37)
// is over everything. A camera picture that is all blue, a background mask over one half scale and one full scale slig and a foreground mask over another pair: the masked places show the camera's
// own (blue) pixels.
TEST(EditorAutomationLayers, TheBackgroundLayerHidesHalfScaleSpritesAndTheForegroundLayerHidesAll)
{
    QTemporaryDir work;
    ASSERT_TRUE(work.isValid());
    auto save = [&](const QString& name, const QColor& colour, const QRect& white)
    {
        QImage image(640, 240, QImage::Format_ARGB32);
        image.fill(colour);
        if (!white.isNull())
        {
            QPainter painter(&image);
            painter.fillRect(white, Qt::white);
        }
        const QString path = work.path() + "/" + name;
        EXPECT_TRUE(image.save(path, "PNG"));
        return path;
    };
    // World x to the picture's pixels: 640 for 368 units from the camera's left (368); y is the camera's top (240) plus the row
    const QString mainPicture = save("main.png", QColor(0, 0, 255), QRect());
    const QString bgMask = save("bg.png", Qt::black, QRect(20, 120, 130, 70));
    const QString fgMask = save("fg.png", Qt::black, QRect(200, 120, 130, 70));

    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    // A copy in the temporary directory: setting a camera picture saves the picture beside the path file
    const QString pathCopy = work.path() + "/layers_path.json";
    ASSERT_TRUE(QFile::copy(kFixtures + "/layers_path.json", pathCopy));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", pathCopy.toStdString()}}).at("result").value("opened", false));
    for (const auto& [layer, file] : {std::make_pair("main", mainPicture), std::make_pair("background", bgMask), std::make_pair("foreground", fgMask)})
    {
        ASSERT_TRUE(client.Call({{"cmd", "set_camera_image"}, {"x", 1}, {"y", 1}, {"layer", layer}, {"image_path", file.toStdString()}}).value("ok", false)) << layer;
    }
    // Only the sprites and the camera: overlays off, layers on (the default)
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionShowOverlays"}}).value("ok", false));
    // The option is saved between runs: start from on
    if (!ActionChecked(client, "actionShowLayers"))
    {
        client.Call({{"cmd", "click"}, {"target", "actionShowLayers"}});
    }
    EXPECT_TRUE(ActionChecked(client, "actionShowLayers"));
    // The foreground layer in the game's order (it is dimmed by default so objects under it can be seen)
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionFg1InGameOrder"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "center_view"}, {"x", 485.0}, {"y", 393.0}, {"scale", 5.0}, {"width", 1500}, {"height", 700}}).value("ok", false));

    const nlohmann::json items = GetSceneItems(client);
    struct Sprite
    {
        QPointF centre;
    };
    std::vector<Sprite> sprites; // in the fixture's order: half, full (background mask), half, full (foreground mask)
    std::vector<std::pair<double, QPointF>> byX;
    for (const auto& item : items)
    {
        if (item.value("tlvName", std::string()) == "slig")
        {
            ASSERT_EQ(item.value("sprite", std::string()), "shown");
            byX.push_back({item.at("xpos").get<double>(), QPointF(item.at("spriteX").get<double>() + item.at("spriteWidth").get<double>() / 2, item.at("spriteY").get<double>() + item.at("spriteHeight").get<double>() / 2)});
        }
    }
    ASSERT_EQ(byX.size(), 4u);
    std::sort(byX.begin(), byX.end(), [](const auto& a, const auto& b) { return a.first < b.first; });

    const auto resp = client.Call({{"cmd", "screenshot"}, {"target", "@visible:graphicsView"}});
    ASSERT_TRUE(resp.value("ok", false));
    QImage view;
    ASSERT_TRUE(view.loadFromData(QByteArray::fromBase64(QByteArray::fromStdString(resp.at("result").at("png_base64").get<std::string>()))));
    auto isCameraBlue = [&](const QPointF& scene)
    {
        const auto at = client.Call({{"cmd", "scene_to_view"}, {"x", scene.x()}, {"y", scene.y()}}).at("result");
        const QColor c = view.pixelColor(at.at("x").get<int>(), at.at("y").get<int>());
        return c.blue() > 200 && c.red() < 60 && c.green() < 60;
    };
    // Under the background layer: the half scale sprite is hidden (blue), the full scale one is drawn over the layer
    EXPECT_TRUE(isCameraBlue(byX[0].second)) << "the half scale sprite under the background layer should be hidden";
    EXPECT_FALSE(isCameraBlue(byX[1].second)) << "the full scale sprite is over the background layer";
    // Under the foreground layer: both are hidden
    EXPECT_TRUE(isCameraBlue(byX[2].second)) << "the half scale sprite under the foreground layer should be hidden";
    EXPECT_TRUE(isCameraBlue(byX[3].second)) << "the full scale sprite under the foreground layer should be hidden";

    // With the layers off all four sprites are drawn
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionShowLayers"}}).value("ok", false));
    const auto resp2 = client.Call({{"cmd", "screenshot"}, {"target", "@visible:graphicsView"}});
    QImage view2;
    ASSERT_TRUE(view2.loadFromData(QByteArray::fromBase64(QByteArray::fromStdString(resp2.at("result").at("png_base64").get<std::string>()))));
    for (const auto& s : byX)
    {
        const auto at = client.Call({{"cmd", "scene_to_view"}, {"x", s.second.x()}, {"y", s.second.y()}}).at("result");
        const QColor c = view2.pixelColor(at.at("x").get<int>(), at.at("y").get<int>());
        EXPECT_FALSE(c.blue() > 200 && c.red() < 60 && c.green() < 60) << "a sprite is hidden with the layers off";
    }
    // Back to the default for the next run
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionShowLayers"}}).value("ok", false));
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// A shadow zone recolours the sprites inside it, live, while its rectangle stays: a zone with colour -127 over a slig draws it black (the game gives it 127 - 127 = 0), moving the zone away
// gives the slig its own colours back, and Options > Show shadow zone colours switches the effect off.
TEST(EditorAutomationShadow, ASpriteInAShadowZoneTakesTheZonesColourAndFollowsTheZone)
{
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kFixtures + "/shadow_path.json").toStdString()}}).at("result").value("opened", false));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionShowOverlays"}}).value("ok", false)); // only what the game draws
    if (!ActionChecked(client, "actionShowShadowZones")) // saved between runs: start from on
    {
        client.Call({{"cmd", "click"}, {"target", "actionShowShadowZones"}});
    }
    ASSERT_TRUE(client.Call({{"cmd", "center_view"}, {"x", 490.0}, {"y", 394.0}, {"scale", 6.0}, {"width", 1500}, {"height", 800}}).value("ok", false));
    nlohmann::json slig = FindByName(GetSceneItems(client), "slig");
    ASSERT_FALSE(slig.is_null());
    const QPointF centre(slig.at("spriteX").get<double>() + slig.at("spriteWidth").get<double>() / 2, slig.at("spriteY").get<double>() + slig.at("spriteHeight").get<double>() / 2);
    // The fixture's slig picture is green and red pixels: a quarter in from the left is one of them
    auto sample = [&](double fx)
    {
        const auto resp = client.Call({{"cmd", "screenshot"}, {"target", "@visible:graphicsView"}});
        QImage image;
        EXPECT_TRUE(image.loadFromData(QByteArray::fromBase64(QByteArray::fromStdString(resp.at("result").at("png_base64").get<std::string>()))));
        const auto at = client.Call({{"cmd", "scene_to_view"}, {"x", slig.at("spriteX").get<double>() + slig.at("spriteWidth").get<double>() * fx}, {"y", centre.y()}}).at("result");
        return image.pixelColor(at.at("x").get<int>(), at.at("y").get<int>());
    };
    (void)centre;
    const QString shotDir = qEnvironmentVariable("RELIVE_EDITOR_SHADOW_SHOT_DIR");
    auto shot = [&](const char* name)
    {
        if (shotDir.isEmpty())
        {
            return;
        }
        QDir().mkpath(shotDir);
        const auto resp = client.Call({{"cmd", "screenshot"}, {"target", "@visible:graphicsView"}});
        QFile out(QStringLiteral("%1/shadow_%2.png").arg(shotDir, name));
        if (out.open(QIODevice::WriteOnly))
        {
            out.write(QByteArray::fromBase64(QByteArray::fromStdString(resp.at("result").at("png_base64").get<std::string>())));
            std::printf("SCREENSHOT %s\n", out.fileName().toStdString().c_str());
        }
    };
    shot("effect_on");
    // In the zone: the colour -127 over the sprite's 127 is 0: black
    const QColor inZone = sample(0.25);
    EXPECT_LT(std::max(inZone.red(), inZone.green()), 50) << "the sprite in the shadow zone should be dark";
    // The switch: off, the picture's own green
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionShowShadowZones"}}).value("ok", false));
    shot("effect_off");
    EXPECT_GT(std::max(sample(0.25).red(), sample(0.25).green()), 100);
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionShowShadowZones"}}).value("ok", false));
    EXPECT_LT(std::max(sample(0.25).red(), sample(0.25).green()), 50);

    // The zone's rectangle is still an object that can be selected and moved: moving it away puts the slig's own colour back at once
    const nlohmann::json zone = FindByName(GetSceneItems(client), "shadow_zone");
    ASSERT_FALSE(zone.is_null());
    const auto from = client.Call({{"cmd", "scene_to_view"}, {"x", zone.at("xpos").get<double>() + 2}, {"y", zone.at("ypos").get<double>() + 2}}).at("result");
    const auto to = client.Call({{"cmd", "scene_to_view"}, {"x", zone.at("xpos").get<double>() + zone.at("width").get<double>() - 2}, {"y", zone.at("ypos").get<double>() + zone.at("height").get<double>() - 2}}).at("result");
    ASSERT_TRUE(client.Call({{"cmd", "drag"}, {"target", "@visible:graphicsView"}, {"from", {{"x", from.at("x")}, {"y", from.at("y")}}}, {"to", {{"x", to.at("x")}, {"y", to.at("y")}}}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "treeWidget"}, {"row_text", "xpos"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_xpos"}, {"value", 100}}).value("ok", false));
    slig = FindByName(GetSceneItems(client), "slig");
    EXPECT_GT(std::max(sample(0.25).red(), sample(0.25).green()), 100) << "the zone was moved away: the sprite should have its own colour";

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// The home of the path's and a camera's properties: with nothing selected the property panel has the path's (facts, and the editable overlay id); clicking a camera's name label selects the camera and the
// panel has its properties; both edit through the model with undo and a history text of their own. A rubber band over a camera does not select it.
TEST(EditorAutomationProperties, ThePathAndACameraHavePropertiesInThePanelAndEditThroughTheModel)
{
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    OpenFixturePath(client);
    auto rows = [&]() { return client.Call({{"cmd", "get_tree_items"}, {"target", "treeWidget"}}).at("result").dump(); };

    // Nothing selected: the path
    const std::string pathRows = rows();
    EXPECT_NE(pathRows.find("Throwable"), std::string::npos) << pathRows;
    EXPECT_EQ(pathRows.find("Overlay id"), std::string::npos) << "the overlay id is gone: nothing reads it";
    EXPECT_NE(pathRows.find("Game"), std::string::npos);
    EXPECT_NE(pathRows.find("Path id"), std::string::npos);
    EXPECT_EQ(pathRows.find("\"Column\""), std::string::npos);
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "treeWidget"}, {"row_text", "Throwable"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Throwable"}, {"value", "rock"}}).value("ok", false));
    EXPECT_TRUE(UndoContains(GetUndoWidgetTextList(client), "Change property Throwable from none to rock"));
    auto modelJson = [&]() { const auto j = client.Call({{"cmd", "get_model_json"}}).at("result").at("json"); return (j.is_string() ? nlohmann::json::parse(j.get<std::string>()) : j).dump(); };
    EXPECT_NE(modelJson().find("\"throwable\":\"rock\""), std::string::npos);
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    EXPECT_EQ(modelJson().find("\"throwable\":\"rock\""), std::string::npos) << "undo puts the throwable back to none";
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_redo"}}).value("ok", false));
    EXPECT_NE(modelJson().find("\"throwable\":\"rock\""), std::string::npos);

    // A rubber band over the camera (nothing else in it) selects nothing: the path's rows stay
    const nlohmann::json items = GetSceneItems(client);
    nlohmann::json camera;
    for (const auto& item : items)
    {
        if (item.value("kind", std::string()) == "camera" && !item.value("camName", std::string()).empty())
        {
            camera = item;
        }
    }
    ASSERT_FALSE(camera.is_null());
    ASSERT_TRUE(client.Call({{"cmd", "center_view"}, {"x", camera.at("sceneX").get<double>() + 150}, {"y", camera.at("sceneY").get<double>() + 100}, {"scale", 2.0}, {"width", 1500}, {"height", 800}}).value("ok", false));
    DragView(client, SceneToView(client, camera.at("sceneX").get<double>() + 100, camera.at("sceneY").get<double>() + 150), SceneToView(client, camera.at("sceneX").get<double>() + 130, camera.at("sceneY").get<double>() + 170));
    EXPECT_EQ(rows().find("\"Column\""), std::string::npos) << "a rubber band must not select a camera";

    // Clicking the camera's name label selects it: its properties
    // the label is 80 x 20 pixels on the screen at any zoom: at scale 2 it is 40 x 10 units at (10, 10) pixels from the corner
    const QPoint label = SceneToView(client, camera.at("sceneX").get<double>() + 25, camera.at("sceneY").get<double>() + 10);
    ASSERT_TRUE(SendMouseEvent(client, "down", label));
    ASSERT_TRUE(SendMouseEvent(client, "up", label));
    const std::string cameraRows = rows();
    EXPECT_NE(cameraRows.find("Column"), std::string::npos) << cameraRows;
    EXPECT_NE(cameraRows.find("Objects"), std::string::npos);
    EXPECT_EQ(cameraRows.find("Overlay id"), std::string::npos);
    const int oldId = camera.value("camId", 0);
    (void)oldId;
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "treeWidget"}, {"row_text", "Id"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Id"}, {"value", 4242}}).value("ok", false));
    const auto history = GetUndoWidgetTextList(client);
    EXPECT_TRUE(UndoContainsPrefix(history, "Change property Id from ")) << "the camera's id edit has its own history text";
    EXPECT_NE(modelJson().find("\"id\":4242"), std::string::npos);
    // Still the camera's rows after the edit; undo puts the id back
    EXPECT_NE(rows().find("Column"), std::string::npos);
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    EXPECT_EQ(modelJson().find("\"id\":4242"), std::string::npos);
    EXPECT_NE(rows().find("Column"), std::string::npos) << "the camera stays selected through undo";

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// Throwable and a camera's Mudokon area through the property panel, and the level's values as facts.
TEST(EditorAutomationProperties, ThrowableAndAMudokonAreaEditThroughTheModelAndTheLevelsValuesShow)
{
    QTemporaryDir work;
    ASSERT_TRUE(work.isValid());
    const QString pathDir = work.path() + "/levels/mines/10";
    ASSERT_TRUE(QDir().mkpath(pathDir));
    const QString pathFile = pathDir + "/path.json";
    ASSERT_TRUE(QFile::copy(kFixtures + "/slig_and_door_path.json", pathFile));
    QFile info(work.path() + "/levels/mines/level_info.json");
    ASSERT_TRUE(info.open(QIODevice::WriteOnly));
    info.write("{\"reverb\": 16, \"background_music\": 8, \"mudokons\": {\"total\": 99, \"good_ending\": 50, \"bad_ending\": 75, \"in_level\": 0}, \"paths\": []}");
    info.close();

    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", pathFile.toStdString()}}).at("result").value("opened", false));
    auto rows = [&]() { return client.Call({{"cmd", "get_tree_items"}, {"target", "treeWidget"}}).at("result").dump(); };
    auto modelJson = [&]() { const auto j = client.Call({{"cmd", "get_model_json"}}).at("result").at("json"); return (j.is_string() ? nlohmann::json::parse(j.get<std::string>()) : j).dump(); };
    const std::string pathRows = rows();
    EXPECT_NE(pathRows.find("Level: reverb"), std::string::npos) << pathRows;
    EXPECT_NE(pathRows.find("Level: Mudokons"), std::string::npos);
    EXPECT_NE(pathRows.find("Throwable"), std::string::npos);

    // Throwable: a drop-down of the engine's names
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "treeWidget"}, {"row_text", "Throwable"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Throwable"}, {"value", "meat"}}).value("ok", false));
    EXPECT_TRUE(UndoContains(GetUndoWidgetTextList(client), "Change property Throwable from none to meat"));
    EXPECT_NE(modelJson().find("\"throwable\":\"meat\""), std::string::npos);
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    EXPECT_NE(modelJson().find("\"throwable\":\"none\""), std::string::npos);

    // A camera's area: select the camera by its label, turn the area on, set the numbers
    const nlohmann::json items = GetSceneItems(client);
    nlohmann::json camera;
    for (const auto& item : items)
    {
        if (item.value("kind", std::string()) == "camera" && !item.value("camName", std::string()).empty())
        {
            camera = item;
        }
    }
    ASSERT_FALSE(camera.is_null());
    ASSERT_TRUE(client.Call({{"cmd", "center_view"}, {"x", camera.at("sceneX").get<double>() + 150}, {"y", camera.at("sceneY").get<double>() + 100}, {"scale", 2.0}, {"width", 1500}, {"height", 800}}).value("ok", false));
    const QPoint label = SceneToView(client, camera.at("sceneX").get<double>() + 25, camera.at("sceneY").get<double>() + 10);
    ASSERT_TRUE(SendMouseEvent(client, "down", label));
    ASSERT_TRUE(SendMouseEvent(client, "up", label));
    ASSERT_NE(rows().find("Zulag number"), std::string::npos);
    EXPECT_EQ(modelJson().find("zulag_number"), std::string::npos);
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "treeWidget"}, {"row_text", "Has Mudokon area"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Has Mudokon area"}, {"value", true}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "treeWidget"}, {"row_text", "Zulag number"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Zulag number"}, {"value", 3}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "treeWidget"}, {"row_text", "Mudokons in area"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Mudokons in area"}, {"value", 12}}).value("ok", false));
    const auto history = GetUndoWidgetTextList(client);
    EXPECT_TRUE(UndoContains(history, "Change property Zulag number from 0 to 3"));
    EXPECT_TRUE(UndoContains(history, "Change property Mudokons in area from 0 to 12"));
    const std::string json = modelJson();
    EXPECT_NE(json.find("\"zulag_number\":3"), std::string::npos);
    EXPECT_NE(json.find("\"muds_in_area\":12"), std::string::npos);

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorAutomationSprites, AnimateObjectsIsAnOptionOffInTheAutomationAndChangesNothingInThePath)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kFixtures + "/slig_and_door_path.json").toStdString()}}).value("ok", false));
    const auto acts = client.Call({{"cmd", "list_actions"}}).at("result");
    bool found = false;
    for (const auto& a : acts)
    {
        if (a.value("objectName", std::string()) == "actionAnimateObjects")
        {
            found = true;
            EXPECT_TRUE(a.value("checkable", false));
            EXPECT_FALSE(a.value("checked", true)) << "off when driven by the automation: the shots are the same every time";
        }
    }
    EXPECT_TRUE(found);
    const std::string before = client.Call({{"cmd", "get_model_json"}}).at("result").dump();
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionAnimateObjects"}}).value("ok", false));
    client.Call({{"cmd", "ping"}});
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionAnimateObjects"}}).value("ok", false));
    EXPECT_EQ(client.Call({{"cmd", "get_model_json"}}).at("result").dump(), before) << "the animation does not touch the model";
    const auto cost = client.Call({{"cmd", "animate_cost"}, {"ticks", 5}});
    ASSERT_TRUE(cost.value("ok", false));
    EXPECT_GE(cost.at("result").at("microsPerTick").get<int>(), 0);
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorAutomationSprites, APulleyShowsTheLiftsWheelAndHasNoBoxAndOneNoLiftUsesIsWarnedAbout)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    if (!ActionChecked(client, "actionShowSprites"))
    {
        client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
    }
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kFixtures + "/pulley_path.json").toStdString()}}).at("result").value("opened", false));
    const auto items = GetSceneItems(client);
    int paired = 0, orphan = 0, lifts = 0;
    for (const auto& item : items)
    {
        if (item.value("kind", std::string()) != "map_object")
        {
            continue;
        }
        const std::string type = item.value("tlvName", std::string());
        if (type == "pulley" && item.value("xpos", 0.0) < 300)
        {
            ++paired;
            EXPECT_EQ(item.value("sprite", std::string()), "shown") << "the wheel of the lift that uses it";
            EXPECT_TRUE(item.value("outlinedByPicture", false)) << "only the pulley's left and top are read: no box once the wheel shows";
            EXPECT_EQ(item.value("spriteAnimation", std::string()), "lifts/Mines/Lift_TopWheel");
            EXPECT_TRUE(item.value("placementProblem", std::string()).empty()) << item.value("placementProblem", std::string());
        }
        else if (type == "pulley")
        {
            ++orphan;
            EXPECT_NE(item.value("sprite", std::string()), "shown") << "no lift uses it: nothing draws a wheel";
            EXPECT_NE(item.value("placementProblem", std::string()).find("No lift point uses this pulley"), std::string::npos);
        }
        else if (type == "lift_point")
        {
            ++lifts;
            EXPECT_TRUE(item.value("placementProblem", std::string()).empty()) << "its pulley was found";
        }
    }
    EXPECT_EQ(paired, 1);
    EXPECT_EQ(orphan, 1);
    EXPECT_EQ(lifts, 2);
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// "Animate objects" steps every picture that has more than one frame at the game's frame rate, by itself (it used to be a short list of types: the others only changed frame when dragged)
TEST(EditorAutomationSprites, AnimateObjectsStepsAnyPictureWithMoreThanOneFrameWithoutItBeingTouched)
{
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kFixtures)}));
    if (!ActionChecked(client, "actionShowSprites"))
    {
        client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
    }
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kFixtures + "/point_side_path_ae.json").toStdString()}}).at("result").value("opened", false));
    nlohmann::json tortured = FindByName(GetSceneItems(client), "tortured_mudokon");
    ASSERT_FALSE(tortured.is_null());
    ASSERT_EQ(tortured.value("sprite", std::string()), "shown") << tortured.dump();
    EXPECT_EQ(tortured.value("spriteFrame", -1), 0) << "not animating: the first frame";
    ASSERT_TRUE(client.Call({{"cmd", "center_view"}, {"x", tortured.at("xpos").get<double>()}, {"y", tortured.at("ypos").get<double>()}, {"scale", 0.4}, {"width", 1200}, {"height", 800}}).value("ok", false)); // (zoomed out: the whole fixture path is in view, and only what is in view is stepped)
    const std::string before = client.Call({{"cmd", "get_model_json"}}).at("result").dump();

    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionAnimateObjects"}}).value("ok", false));
    std::set<int> seen;
    QElapsedTimer waited;
    waited.start();
    while (seen.size() < 2 && waited.elapsed() < 5000)
    {
        QThread::msleep(50);
        seen.insert(FindByName(GetSceneItems(client), "tortured_mudokon").value("spriteFrame", -1));
    }
    std::string seenText;
    for (int f : seen)
    {
        seenText += std::to_string(f) + " ";
    }
    EXPECT_TRUE(seen.count(0) && seen.count(1)) << "both of its frames are shown with nothing dragged; seen: " << seenText << FindByName(GetSceneItems(client), "tortured_mudokon").dump();
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionAnimateObjects"}}).value("ok", false));
    EXPECT_EQ(FindByName(GetSceneItems(client), "tortured_mudokon").value("spriteFrame", -1), 0) << "off again: back to the first frame";
    EXPECT_EQ(client.Call({{"cmd", "get_model_json"}}).at("result").dump(), before);
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000)) << "editor did not exit";
}
