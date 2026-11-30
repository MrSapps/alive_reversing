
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
