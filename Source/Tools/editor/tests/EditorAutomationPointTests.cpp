// A type whose game uses only a point of its rectangle (RectUse.hpp) is outlined, picked and dragged by its picture, and has no resize handles; the picture of a
// hoist and an edge follows their side. Both run in an offscreen editor.
#include "EditorAutomationTestHelpers.hpp"
#include <QTemporaryDir>
#include <QFile>
#include <algorithm>

using namespace AutomationTest;

static const QString kPointFixtures = QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/sprites");

static nlohmann::json ObjectNamed(const nlohmann::json& items, const std::string& tlvName)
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

TEST(EditorAutomationPoint, ASecurityOrbIsOutlinedPickedAndDraggedByItsPictureAndHasNoHandles)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kPointFixtures)}));
    {
        const auto actions = client.Call({{"cmd", "list_actions"}}).at("result");
        bool on = false;
        for (const auto& a : actions)
        {
            if (a.value("objectName", std::string()) == "actionShowSprites")
            {
                on = a.value("checked", false);
            }
        }
        if (!on)
        {
            client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
        }
    }
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kPointFixtures + "/point_side_path_ae.json").toStdString()}}).at("result").value("opened", false));

    nlohmann::json orb = ObjectNamed(GetSceneItems(client), "security_orb");
    ASSERT_FALSE(orb.is_null());
    ASSERT_EQ(orb.value("sprite", std::string()), "shown") << orb.dump();
    EXPECT_TRUE(orb.value("outlinedByPicture", false));
    // Picked where the picture is, not on the TLV's rectangle: the picture's box (its centre) but never smaller than 14 screen pixels (1x here) and the pen's pixel around it
    const double wantW = std::max(orb.at("spriteWidth").get<double>(), 14.0) + 2;
    const double wantH = std::max(orb.at("spriteHeight").get<double>(), 14.0) + 2;
    EXPECT_NEAR(orb.at("pickWidth").get<double>(), wantW, 1.5);
    EXPECT_NEAR(orb.at("pickHeight").get<double>(), wantH, 1.5);
    EXPECT_NEAR(orb.at("pickX").get<double>() + orb.at("pickWidth").get<double>() / 2, orb.at("spriteX").get<double>() + orb.at("spriteWidth").get<double>() / 2, 1.5);
    EXPECT_NEAR(orb.at("pickY").get<double>() + orb.at("pickHeight").get<double>() / 2, orb.at("spriteY").get<double>() + orb.at("spriteHeight").get<double>() / 2, 1.5);
    // The TLV's rectangle is kept as it was (14 by 18): only the picture is what is drawn
    EXPECT_NEAR(orb.at("width").get<double>(), 14.0, 0.001);
    EXPECT_NEAR(orb.at("height").get<double>(), 18.0, 0.001);

    // Select it by a click on its picture, then drag it: it moves, and its size stays
    const double cx = orb.at("spriteX").get<double>() + orb.at("spriteWidth").get<double>() / 2;
    const double cy = orb.at("spriteY").get<double>() + orb.at("spriteHeight").get<double>() / 2;
    ASSERT_TRUE(client.Call({{"cmd", "select_object_at"}, {"tlv", "security_orb"}, {"x", static_cast<int>(orb.at("xpos").get<double>())}, {"y", static_cast<int>(orb.at("ypos").get<double>())}}).at("result").value("selected", false));
    const double x0 = orb.at("xpos").get<double>();
    DragView(client, SceneToView(client, cx, cy), SceneToView(client, cx + 40, cy));
    orb = ObjectNamed(GetSceneItems(client), "security_orb");
    EXPECT_GT(orb.at("xpos").get<double>(), x0 + 20) << "dragging the picture did not move the object";
    EXPECT_NEAR(orb.at("width").get<double>(), 14.0, 0.001) << "the drag resized it";
    EXPECT_NEAR(orb.at("height").get<double>(), 18.0, 0.001);

    // A drag that starts on the picture's edge is still a move (there is no handle)
    const double ex = orb.at("spriteX").get<double>() + orb.at("spriteWidth").get<double>() - 0.5;
    const double ey = orb.at("spriteY").get<double>() + orb.at("spriteHeight").get<double>() / 2;
    const double x1 = orb.at("xpos").get<double>();
    DragView(client, SceneToView(client, ex, ey), SceneToView(client, ex + 24, ey));
    orb = ObjectNamed(GetSceneItems(client), "security_orb");
    EXPECT_NEAR(orb.at("width").get<double>(), 14.0, 0.001) << "the edge of the picture resized the object";
    EXPECT_GT(orb.at("xpos").get<double>(), x1 + 8);

    // Undo puts it back
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    EXPECT_NEAR(ObjectNamed(GetSceneItems(client), "security_orb").at("xpos").get<double>(), x0, 0.001);

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

static void CheckSideFollowsProperty(const char* file, const char* tlv, const char* folder)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kPointFixtures)}));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kPointFixtures + "/" + file).toStdString()}}).at("result").value("opened", false));

    auto iconOf = [&]() { return ObjectNamed(GetSceneItems(client), tlv).value("iconPath", std::string()); };
    const std::string base = std::string(":/object_images/rsc/object_images/") + folder;
    const nlohmann::json item = ObjectNamed(GetSceneItems(client), tlv);
    ASSERT_FALSE(item.is_null()) << file;
    const std::string start = iconOf();
    const std::string startSide = item.value("tlvName", std::string()) == "hoist" ? "/Left.png" : "/Right.png";
    EXPECT_EQ(start, base + startSide) << file;
    ASSERT_TRUE(client.Call({{"cmd", "select_object_at"}, {"tlv", tlv}, {"x", static_cast<int>(item.at("xpos").get<double>())}, {"y", static_cast<int>(item.at("ypos").get<double>())}}).at("result").value("selected", false));

    auto setSide = [&](const std::string& value)
    {
        ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "treeWidget"}, {"row_text", "Grab Direction"}}).value("ok", false));
        ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Grab Direction"}, {"value", value}}).value("ok", false));
    };
    setSide("Facing Right");
    EXPECT_EQ(iconOf(), base + "/Right.png") << file << ": the picture did not follow the side";
    setSide("Facing Left");
    EXPECT_EQ(iconOf(), base + "/Left.png") << file;
    setSide("Facing Any Direction");
    EXPECT_EQ(iconOf(), base + ".png") << file << ": any direction has the picture with no side";
    // Undo follows too
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    EXPECT_EQ(iconOf(), base + "/Left.png") << file << ": undo";
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    EXPECT_EQ(iconOf(), base + "/Right.png") << file << ": undo";

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorAutomationPoint, TheHoistPictureFollowsItsSideInAEAndAO)
{
    CheckSideFollowsProperty("point_side_path_ae.json", "hoist", "Hoist");
    CheckSideFollowsProperty("point_side_path_ao.json", "hoist", "Hoist");
}

TEST(EditorAutomationPoint, TheEdgePictureFollowsItsSideInAEAndAO)
{
    CheckSideFollowsProperty("point_side_path_ae.json", "edge", "Edge");
    CheckSideFollowsProperty("point_side_path_ao.json", "edge", "Edge");
}

// The zoom goes up to 32 screen pixels per scene unit, steps by a factor, and stays inside its limits however many steps are asked for. Zooming does not touch the
// pictures the store holds, and a handle stays eight screen pixels wide (not eight scene units, which at 8x would be 64 pixels).
TEST(EditorAutomationZoom, ZoomsToThirtyTwoAndBackStaysInItsLimitsAndKeepsTheHandlesScreenSized)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kPointFixtures)}));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kPointFixtures + "/point_side_path_ae.json").toStdString()}}).at("result").value("opened", false));

    auto scaleAfter = [&](int steps)
    {
        return client.Call({{"cmd", "center_view"}, {"x", 700}, {"y", 390}, {"zoom_in", steps}}).at("result").at("scale").get<double>();
    };
    const double firstStep = scaleAfter(1);
    EXPECT_NEAR(firstStep, 1.25, 0.001) << "one step is a factor of 1.25 (the old steps were 0.1 added)";
    const double memoryBefore = client.Call({{"cmd", "memory_report"}}).at("result").at("decodedBytes").get<double>();
    EXPECT_NEAR(scaleAfter(200), 32.0, 0.001) << "the most zoomed in is 32 screen pixels per scene unit";
    EXPECT_NEAR(scaleAfter(1), 32.0, 0.001) << "a step past the limit changes nothing";
    EXPECT_EQ(client.Call({{"cmd", "memory_report"}}).at("result").at("decodedBytes").get<double>(), memoryBefore) << "zooming changed what the picture store holds";
    EXPECT_NEAR(scaleAfter(-400), 0.4, 0.001) << "the most zoomed out keeps its old limit";

    // The hoist (700, 380, 24 by 24) at 8x: a press four scene units inside its left edge is 32 pixels from the edge, a body drag and not a resize
    scaleAfter(0);
    ASSERT_TRUE(client.Call({{"cmd", "center_view"}, {"x", 712}, {"y", 392}, {"scale", 8.0}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "select_object_at"}, {"tlv", "hoist"}, {"x", 700}, {"y", 380}}).at("result").value("selected", false));
    const nlohmann::json before = ObjectNamed(GetSceneItems(client), "hoist");
    DragView(client, SceneToView(client, 704, 392), SceneToView(client, 704 + 48, 392));
    const nlohmann::json after = ObjectNamed(GetSceneItems(client), "hoist");
    EXPECT_EQ(after.at("width").get<double>(), before.at("width").get<double>()) << "a press 32 screen pixels inside the edge was taken as a resize";
    EXPECT_GT(after.at("xpos").get<double>(), before.at("xpos").get<double>());

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}
