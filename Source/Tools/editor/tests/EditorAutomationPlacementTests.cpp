// Placement: a Slig stands on the floor under it, and an object that is not where its type's rule puts it is shown as an error with the reason.

#include "EditorAutomationTestHelpers.hpp"

using namespace AutomationTest;

static nlohmann::json FindSlig(AutomationClient& client)
{
    for (const auto& item : GetSceneItems(client))
    {
        if (item.value("kind", std::string()) == "map_object" && item.value("tlvName", std::string()) == "slig")
        {
            return item;
        }
    }
    return nlohmann::json();
}

TEST(EditorAutomationPlacement, AnOlderPathIsPlacedOnLoadAndMovingTheFloorFlagsTheSligUntilUndone)
{
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/sprites/data").arg(QStringLiteral(RELIVE_EDITOR_FIXTURES))}));

    // The fixture is a version 21 path: the half scale Slig's original rectangle is (541,387)-(553,400), 13 above the background floor at y 400
    const auto resp = client.Call({{"cmd", "open_path"}, {"path", (QStringLiteral(RELIVE_EDITOR_FIXTURES) + "/sprites/slig_and_door_path.json").toStdString()}});
    ASSERT_TRUE(resp.value("ok", false));
    ASSERT_TRUE(resp.at("result").value("opened", false));

    nlohmann::json slig = FindSlig(client);
    ASSERT_FALSE(slig.is_null());
    // Placed on load: its bottom edge is on the floor, and it is not flagged
    EXPECT_EQ(slig.at("ypos").get<double>() + slig.at("height").get<double>(), 400.0) << slig.dump();
    EXPECT_EQ(slig.value("placementProblem", std::string("?")), "") << slig.dump();

    // Move the floor away from under it: the Slig stays where it is and is flagged, with a reason
    nlohmann::json floor;
    for (const auto& item : GetSceneItems(client))
    {
        if (item.value("kind", std::string()) == "collision_line")
        {
            floor = item;
        }
    }
    ASSERT_FALSE(floor.is_null());
    // A point of the floor away from the Slig (it is at the floor's middle, and a rectangle that keeps its authored left is on top of it there)
    const double midX = floor.at("x1").get<double>() + (floor.at("x2").get<double>() - floor.at("x1").get<double>()) * 0.8;
    const double midY = floor.at("y1").get<double>() + (floor.at("y2").get<double>() - floor.at("y1").get<double>()) * 0.8;
    DragView(client, SceneToView(client, midX, midY), SceneToView(client, midX, midY + 60));

    const nlohmann::json after = FindSlig(client);
    EXPECT_EQ(after.at("ypos").get<double>(), slig.at("ypos").get<double>()) << "the object followed the floor";
    EXPECT_NE(after.value("placementProblem", std::string()), "") << "no flag after the floor moved away: " << after.dump();

    // Undo the floor's move: the flag goes
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    EXPECT_EQ(FindSlig(client).value("placementProblem", std::string("?")), "");

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000)) << "editor did not exit";
}
