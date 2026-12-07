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

// An object the game places away from its rectangle (a flying slig starts on the first end of the track line its rectangle's diagonal crosses, here 400 units off): the picture is drawn where
// the game puts it, joined to the rectangle's anchor by a thin line, and either end drags the TLV; a spawner shows what it will make, dimmed; with no track line it stays at its rectangle with a warning.
TEST(EditorAutomationPoint, AFlyingSligFarFromItsRectangleShowsAnAnchorAndALeaderAndASpawnerItsDimmedSlig)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kPointFixtures)}));
    {
        bool on = false;
        const nlohmann::json actions = client.Call({{"cmd", "list_actions"}}).at("result");
        for (const auto& a : actions)
        {
            on = on || (a.value("objectName", std::string()) == "actionShowSprites" && a.value("checked", false));
        }
        if (!on)
        {
            client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
        }
    }
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kPointFixtures + "/far_sprite_path.json").toStdString()}}).at("result").value("opened", false));

    auto find = [&](const char* tlv, int x)
    {
        const nlohmann::json items = GetSceneItems(client);
        for (const auto& item : items)
        {
            if (item.value("kind", std::string()) == "map_object" && item.value("tlvName", std::string()) == tlv && std::abs(item.at("xpos").get<double>() - x) < 1)
            {
                return item;
            }
        }
        return nlohmann::json();
    };
    nlohmann::json slig = find("flying_slig", 500);
    ASSERT_FALSE(slig.is_null());
    ASSERT_EQ(slig.value("sprite", std::string()), "shown") << slig.dump();
    // The game's rule: x = the first end of the line (100), nowhere near the rectangle at 500
    EXPECT_LT(slig.at("spriteX").get<double>() + slig.at("spriteWidth").get<double>(), 300) << "the picture is not on the first end of the track line";
    EXPECT_TRUE(slig.value("spriteFar", false));
    EXPECT_TRUE(slig.value("anchorShown", false));
    EXPECT_FALSE(slig.value("spriteDimmed", true));
    EXPECT_NE(slig.value("tooltip", std::string()).find("first end of the track line"), std::string::npos) << slig.value("tooltip", std::string());
    // Picked by the anchor, by the picture and by the line between them
    EXPECT_NEAR(slig.at("anchorX").get<double>(), 500 + 12, 1.0);

    // A spawner shows the slig it will make, dimmed, at the same place
    nlohmann::json spawner = find("flying_slig_spawner", 600);
    ASSERT_FALSE(spawner.is_null());
    ASSERT_EQ(spawner.value("sprite", std::string()), "shown") << spawner.dump();
    EXPECT_TRUE(spawner.value("spriteDimmed", false));
    EXPECT_NEAR(spawner.at("spriteX").get<double>(), slig.at("spriteX").get<double>(), 1.0);

    // Dragging the anchor moves the TLV by the mouse's delta and the picture follows the rule (the line's first end does not change: it stays)
    ASSERT_TRUE(client.Call({{"cmd", "select_object_at"}, {"tlv", "flying_slig"}, {"x", 500}, {"y", 330}}).at("result").value("selected", false));
    DragView(client, SceneToView(client, slig.at("anchorX").get<double>(), slig.at("anchorY").get<double>()), SceneToView(client, slig.at("anchorX").get<double>() + 30, slig.at("anchorY").get<double>()));
    nlohmann::json moved = find("flying_slig", 530);
    ASSERT_FALSE(moved.is_null()) << "dragging the anchor did not move the TLV by the mouse's delta";
    EXPECT_NEAR(moved.at("spriteX").get<double>(), slig.at("spriteX").get<double>(), 1.0);
    // Dragging the thin line between them moves the TLV the same way (the spawner's dimmed picture lies on the slig's, so the line is what is grabbed here)
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "select_object_at"}, {"tlv", "flying_slig"}, {"x", 500}, {"y", 330}}).at("result").value("selected", false));
    const double ly = slig.at("anchorY").get<double>() + (slig.at("spriteY").get<double>() - slig.at("anchorY").get<double>()) * (slig.at("anchorX").get<double>() - 300) / (slig.at("anchorX").get<double>() - slig.at("spriteX").get<double>());
    DragView(client, SceneToView(client, 300, ly), SceneToView(client, 320, ly));
    EXPECT_FALSE(find("flying_slig", 520).is_null()) << "dragging the line did not move the TLV by the mouse's delta";

    // No track line across its rectangle: it stays at the rectangle, with the warning
    nlohmann::json lost = find("flying_slig", 800);
    ASSERT_FALSE(lost.is_null());
    EXPECT_NE(lost.value("placementProblem", std::string()).find("track line"), std::string::npos) << lost.value("placementProblem", std::string());
    EXPECT_FALSE(lost.value("anchorShown", true)) << "at its rectangle there is nothing to join";

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// A security door: the rectangle is the area where Abe must stand, its picture is at the TLV's own X and Y. The picture is dragged by itself (that writes X and Y), the rectangle takes the picture along
// when it moves, resizing it leaves the picture, and "Reset picture position" puts X and Y back to what the originals have.
TEST(EditorAutomationPoint, ASecurityDoorsPictureIsDraggedAloneFollowsTheRectangleWhenItMovesAndStaysWhenItIsResized)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kPointFixtures)}));
    {
        const nlohmann::json actions = client.Call({{"cmd", "list_actions"}}).at("result");
        bool on = false;
        for (const auto& a : actions)
        {
            on = on || (a.value("objectName", std::string()) == "actionShowSprites" && a.value("checked", false));
        }
        if (!on)
        {
            client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
        }
    }
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kPointFixtures + "/point_side_path_ae.json").toStdString()}}).at("result").value("opened", false));
    // The view in the middle of the door at 4x (the picture is 9 by 8 scene units): a press is a press on it
    ASSERT_TRUE(client.Call({{"cmd", "center_view"}, {"x", 380.0}, {"y", 176.0}, {"scale", 4.0}}).value("ok", false));
    auto door = [&]()
    {
        const nlohmann::json items = GetSceneItems(client);
        return ObjectNamed(items, "security_door");
    };
    auto field = [&](const char* name)
    {
        const nlohmann::json model = client.Call({{"cmd", "get_model_json"}}).at("result").at("json");
        const nlohmann::json root = model.is_string() ? nlohmann::json::parse(model.get<std::string>()) : model;
        for (const auto& camera : root.at("map").at("cameras"))
        {
            for (const auto& o : camera.at("map_objects"))
            {
                if (o.value("tlv_type", std::string()) == "security_door")
                {
                    return o.value(name, -1);
                }
            }
        }
        return -2;
    };
    nlohmann::json d = door();
    ASSERT_FALSE(d.is_null());
    ASSERT_EQ(d.value("sprite", std::string()), "shown") << d.dump();
    EXPECT_FALSE(d.value("outlinedByPicture", true)) << "the rectangle is a real area (where Abe stands): it stays drawn";
    EXPECT_EQ(field("xpos"), 360);
    EXPECT_EQ(field("ypos"), 180);
    EXPECT_NEAR(d.at("spriteX").get<double>(), 360.0 - d.at("spriteWidth").get<double>() * 0.0, 20.0) << "the picture is at the TLV's X and Y";
    const double rectX = d.at("xpos").get<double>();
    const double rectY = d.at("ypos").get<double>();

    // The picture dragged by itself: X and Y change, the rectangle does not, one undo step
    ASSERT_TRUE(client.Call({{"cmd", "select_object_at"}, {"tlv", "security_door"}, {"x", static_cast<int>(rectX)}, {"y", static_cast<int>(rectY)}}).at("result").value("selected", false));
    const double cx = d.at("spriteX").get<double>() + d.at("spriteWidth").get<double>() / 2;
    const double cy = d.at("spriteY").get<double>() + d.at("spriteHeight").get<double>() / 2;
    const auto undoBefore = GetUndoWidgetTextList(client).size();
    DragView(client, SceneToView(client, cx, cy), SceneToView(client, cx + 20, cy + 10));
    EXPECT_EQ(field("xpos"), 380);
    EXPECT_EQ(field("ypos"), 190);
    d = door();
    EXPECT_EQ(d.at("xpos").get<double>(), rectX) << "dragging the picture moved the rectangle";
    EXPECT_EQ(d.at("width").get<double>(), 126.0);
    EXPECT_EQ(GetUndoWidgetTextList(client).size(), undoBefore + 1) << "one undo step";
    EXPECT_TRUE(UndoContains(GetUndoWidgetTextList(client), "Move picture of map object"));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    EXPECT_EQ(field("xpos"), 360);
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_redo"}}).value("ok", false));
    EXPECT_EQ(field("xpos"), 380);

    // The rectangle moved (dragged by its body, away from the picture): X and Y go with it
    d = door();
    ASSERT_TRUE(client.Call({{"cmd", "select_object_at"}, {"tlv", "security_door"}, {"x", static_cast<int>(rectX)}, {"y", static_cast<int>(rectY)}}).at("result").value("selected", false));
    const double bx = rectX + 6;
    const double by = rectY + 6;
    DragView(client, SceneToView(client, bx, by), SceneToView(client, bx + 30, by));
    d = door();
    EXPECT_EQ(d.at("xpos").get<double>(), rectX + 30);
    EXPECT_EQ(field("xpos"), 410) << "the picture did not go with the rectangle";
    EXPECT_EQ(field("ypos"), 190);

    // Resizing the rectangle (its width) leaves the picture where it is
    ASSERT_TRUE(client.Call({{"cmd", "click_tree_item"}, {"target", "treeWidget"}, {"row_text", "width"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_width"}, {"value", 200}}).value("ok", false));
    EXPECT_EQ(door().at("width").get<double>(), 200.0);
    EXPECT_EQ(field("xpos"), 410) << "resizing moved the picture";

    // Reset picture position: the middle of the rectangle, 36 above its bottom (the originals' median)
    d = door();
    ASSERT_TRUE(client.Call({{"cmd", "reset_picture_position"}, {"tlv", "security_door"}, {"x", static_cast<int>(d.at("xpos").get<double>())}, {"y", static_cast<int>(d.at("ypos").get<double>())}}).at("result").value("reset", false));
    EXPECT_EQ(field("xpos"), static_cast<int>(d.at("xpos").get<double>() + 100));
    EXPECT_EQ(field("ypos"), static_cast<int>(d.at("ypos").get<double>() + 51 - 36));

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// A bird portal: an area (Abe and the Mudokons look it up by area), so its box stays; its picture is the ring of six doves the game makes on its first update at the places BirdPortalInit
// gives (the portal at the middle of the rectangle and the floor its ray finds less 55; the ring's centre 30 below that, a worker portal's ring 30 wide, 35 high).
TEST(EditorAutomationPoint, ABirdPortalShowsItsRingOfDovesAndKeepsItsBox)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(kPointFixtures)}));
    {
        const nlohmann::json actions = client.Call({{"cmd", "list_actions"}}).at("result");
        bool on = false;
        for (const auto& a : actions)
        {
            on = on || (a.value("objectName", std::string()) == "actionShowSprites" && a.value("checked", false));
        }
        if (!on)
        {
            client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
        }
    }
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (kPointFixtures + "/bird_portal_path.json").toStdString()}}).at("result").value("opened", false));
    const nlohmann::json items = GetSceneItems(client);
    const nlohmann::json portal = ObjectNamed(items, "bird_portal");
    ASSERT_FALSE(portal.is_null());
    ASSERT_EQ(portal.value("sprite", std::string()), "shown") << portal.dump();
    EXPECT_FALSE(portal.value("spriteDimmed", true)) << "the doves are drawn fully: the portal must be easy to see";
    EXPECT_FALSE(portal.value("outlinedByPicture", true)) << "the portal is an area: its box stays";
    // The ring: centre x = the middle of the rectangle (312), centre y = floor 240 - 55 + 30 = 215; the ring is 30 wide and 35 high around it, plus a dove's own size
    const double left = portal.at("spriteX").get<double>();
    const double top = portal.at("spriteY").get<double>();
    const double right = left + portal.at("spriteWidth").get<double>();
    const double bottom = top + portal.at("spriteHeight").get<double>();
    EXPECT_NEAR((left + right) / 2, 312.0, 20.0);
    EXPECT_NEAR((top + bottom) / 2, 215.0, 20.0);
    EXPECT_GT(right - left, 40.0) << "six doves around a ring 30 wide";
    EXPECT_GT(bottom - top, 55.0) << "...and 35 high";
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}
