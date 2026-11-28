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
