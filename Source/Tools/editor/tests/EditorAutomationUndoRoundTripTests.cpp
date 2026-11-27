// Stage 0 safety net for the editor refactor (see REFACTOR_PLAN.md): one test per undoable
// action. Each does the action, then checks the whole model (get_model_json, the exact text
// that would be saved) is back to the starting json after undo and is the "after" json again
// after redo. Helpers and main() are in EditorAutomationTestHelpers.cpp.

#include "EditorAutomationTestHelpers.hpp"
#include <functional>

using namespace AutomationTest;

static std::string ModelJson(AutomationClient& client)
{
    const auto resp = client.Call({{"cmd", "get_model_json"}});
    EXPECT_TRUE(resp.value("ok", false));
    return resp.at("result").value("json", std::string());
}

static size_t UndoCount(AutomationClient& client)
{
    return GetUndoWidgetTextList(client).size();
}

// Runs action, then undoes every history entry it added and redoes them again, comparing the
// model json at each step. expectChange is false for actions that do not change the saved json
// (camera images live in files next to the json, not in it).
static void ExpectRoundTrip(AutomationClient& client, const std::function<bool()>& action, bool expectChange = true)
{
    const std::string base = ModelJson(client);
    const size_t countBefore = UndoCount(client);

    ASSERT_TRUE(action()) << "the action itself failed";

    const std::string after = ModelJson(client);
    const size_t added = UndoCount(client) - countBefore;
    ASSERT_GE(added, 1u) << "the action added no undo history entry";
    if (expectChange)
    {
        ASSERT_NE(base, after) << "the action did not change the model";
    }

    for (size_t i = 0; i < added; i++)
    {
        ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    }
    EXPECT_EQ(ModelJson(client), base) << "undo did not restore the starting model";

    for (size_t i = 0; i < added; i++)
    {
        ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_redo"}}).value("ok", false));
    }
    EXPECT_EQ(ModelJson(client), after) << "redo did not restore the model after the action";
}

// Rubber-band selects whatever is inside (and a bit around) the scene rect.
static void SelectRect(AutomationClient& client, double x, double y, double w, double h)
{
    DragView(client, SceneToView(client, x - 20, y - 20), SceneToView(client, x + w + 20, y + h + 20));
}

static void SelectItem(AutomationClient& client, const nlohmann::json& item)
{
    SelectRect(client, item.at("xpos").get<double>(), item.at("ypos").get<double>(), item.at("width").get<double>(), item.at("height").get<double>());
}

static bool AddMapObjectOfType(AutomationClient& client, const std::string& typeName)
{
    const int clickId = client.SendCommand({{"cmd", "click"}, {"target", "actionAdd_object"}});
    if (!client.Call({{"cmd", "set_value"}, {"target", "lstObjects"}, {"value", typeName}}).value("ok", false))
    {
        ADD_FAILURE() << "no object type " << typeName;
        return false;
    }
    if (!client.Call({{"cmd", "send_key"}, {"target", "@active_modal"}, {"key", "Return"}}).value("ok", false))
    {
        return false;
    }
    return client.WaitForResponse(clickId, 5000).value("ok", false);
}

static bool ClickPropertyRow(AutomationClient& client, const std::string& row)
{
    return client.Call({{"cmd", "click_tree_item"}, {"target", "treeWidget"}, {"row_text", row}}).value("ok", false);
}

// Launches the editor with a fresh 1x1 path.
struct EditorSession final
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;

    bool Start()
    {
        return LaunchEditorAndConnect(editor, client, socketName) && CreateNewPath(client);
    }

    ~EditorSession()
    {
        StopEditor(editor);
        editor.waitForFinished(5000);
    }
};

TEST(EditorUndoRoundTrip, AddObject)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ExpectRoundTrip(s.client, [&] { return AddMapObject(s.client); });
}

TEST(EditorUndoRoundTrip, AddCollision)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ExpectRoundTrip(s.client, [&] { return AddCollisionLine(s.client); });
}

// Three objects, delete the first one: undo must put it back where it was in the camera's list
// (it used to go to the end, so the saved order changed - plan section 1 item 8).
TEST(EditorUndoRoundTrip, DeleteObject)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    const auto objs = AddThreeAlignedMapObjects(s.client, 100, 200);
    ASSERT_EQ(objs.size(), 3u);
    SelectItem(s.client, objs[0]);
    ExpectRoundTrip(s.client, [&] { return s.client.Call({{"cmd", "send_key"}, {"target", "graphicsView"}, {"key", "Delete"}}).value("ok", false); });
}

// Same as above but with one object: no order to lose, so this half must pass today.
TEST(EditorUndoRoundTrip, DeleteOnlyObject)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddMapObject(s.client));
    SelectItem(s.client, FindKind(GetSceneItems(s.client), "map_object"));
    ExpectRoundTrip(s.client, [&] { return s.client.Call({{"cmd", "send_key"}, {"target", "graphicsView"}, {"key", "Delete"}}).value("ok", false); });
}

TEST(EditorUndoRoundTrip, DeleteCollision)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddCollisionLine(s.client));
    SelectRect(s.client, 100, 100, 100, 0);
    ExpectRoundTrip(s.client, [&] { return s.client.Call({{"cmd", "send_key"}, {"target", "graphicsView"}, {"key", "Delete"}}).value("ok", false); });
}

// Cut is a delete: same order check as DeleteObject.
TEST(EditorUndoRoundTrip, CutObject)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    const auto objs = AddThreeAlignedMapObjects(s.client, 100, 200);
    ASSERT_EQ(objs.size(), 3u);
    SelectItem(s.client, objs[0]);
    ExpectRoundTrip(s.client, [&] { return s.client.Call({{"cmd", "click"}, {"target", "actionCut"}}).value("ok", false); });
}

TEST(EditorUndoRoundTrip, CutOnlyObject)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddMapObject(s.client));
    SelectItem(s.client, FindKind(GetSceneItems(s.client), "map_object"));
    ExpectRoundTrip(s.client, [&] { return s.client.Call({{"cmd", "click"}, {"target", "actionCut"}}).value("ok", false); });
}

TEST(EditorUndoRoundTrip, PasteObject)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddMapObject(s.client));
    SelectItem(s.client, FindKind(GetSceneItems(s.client), "map_object"));
    ASSERT_TRUE(s.client.Call({{"cmd", "click"}, {"target", "actionCopy"}}).value("ok", false));
    ExpectRoundTrip(s.client, [&] { return s.client.Call({{"cmd", "click"}, {"target", "actionPaste"}}).value("ok", false); });
}

TEST(EditorUndoRoundTrip, PasteCollision)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddCollisionLine(s.client));
    SelectRect(s.client, 100, 100, 100, 0);
    ASSERT_TRUE(s.client.Call({{"cmd", "click"}, {"target", "actionCopy"}}).value("ok", false));
    ExpectRoundTrip(s.client, [&] { return s.client.Call({{"cmd", "click"}, {"target", "actionPaste"}}).value("ok", false); });
}

TEST(EditorUndoRoundTrip, MoveObject)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddMapObject(s.client));
    const auto obj = FindKind(GetSceneItems(s.client), "map_object");
    SelectItem(s.client, obj);
    const double x = obj.at("xpos").get<double>();
    const double y = obj.at("ypos").get<double>();
    ExpectRoundTrip(s.client, [&] { DragView(s.client, SceneToView(s.client, x + 10, y + 10), SceneToView(s.client, x + 70, y + 50)); return true; });
}

TEST(EditorUndoRoundTrip, ResizeObject)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddMapObject(s.client));
    const auto obj = FindKind(GetSceneItems(s.client), "map_object");
    SelectItem(s.client, obj);
    const double x = obj.at("xpos").get<double>() + obj.at("width").get<double>();
    const double y = obj.at("ypos").get<double>() + obj.at("height").get<double>();
    ExpectRoundTrip(s.client, [&] { DragView(s.client, SceneToView(s.client, x, y), SceneToView(s.client, x + 25, y + 10)); return true; });
}

// Moving three objects as a group must leave them in the same order in their camera, through
// undo and redo (the old move command appended each to the end of its camera on redo).
TEST(EditorUndoRoundTrip, MoveMultipleObjects)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    const auto objs = AddThreeAlignedMapObjects(s.client, 100, 100);
    ASSERT_EQ(objs.size(), 3u);
    SelectRect(s.client, 100, 100, 200 + objs[2].at("width").get<double>(), objs[2].at("height").get<double>());
    ExpectRoundTrip(s.client, [&] { DragView(s.client, SceneToView(s.client, 110, 110), SceneToView(s.client, 150, 160)); return true; });
}

TEST(EditorUndoRoundTrip, MoveCollisionLine)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddCollisionLine(s.client));
    SelectRect(s.client, 100, 100, 100, 0);
    ExpectRoundTrip(s.client, [&] { DragView(s.client, SceneToView(s.client, 150, 100), SceneToView(s.client, 190, 140)); return true; });
}

TEST(EditorUndoRoundTrip, ResizeCollisionLineEndpoint)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddCollisionLine(s.client));
    SelectRect(s.client, 100, 100, 100, 0);
    ExpectRoundTrip(s.client, [&] { DragView(s.client, SceneToView(s.client, 200, 100), SceneToView(s.client, 260, 160)); return true; });
}

static void RunPropertyTest(const std::string& typeName, const std::function<bool(AutomationClient&)>& edit)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddMapObjectOfType(s.client, typeName));
    SelectItem(s.client, FindKind(GetSceneItems(s.client), "map_object"));
    ExpectRoundTrip(s.client, [&] { return edit(s.client); });
}

TEST(EditorUndoRoundTrip, PropertyInteger)
{
    RunPropertyTest("Lift Point", [](AutomationClient& c)
        {
            return ClickPropertyRow(c, "xpos") && c.Call({{"cmd", "set_value"}, {"target", "propertyEditor_xpos"}, {"value", 300}}).value("ok", false);
        });
}

TEST(EditorUndoRoundTrip, PropertyIntegerOtherField)
{
    RunPropertyTest("Lift Point", [](AutomationClient& c)
        {
            return ClickPropertyRow(c, "Lift Point ID") && c.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Lift Point ID"}, {"value", 7}}).value("ok", false);
        });
}

TEST(EditorUndoRoundTrip, PropertyBool)
{
    RunPropertyTest("Lift Point", [](AutomationClient& c)
        {
            return c.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Start Point"}, {"value", true}}).value("ok", false);
        });
}

TEST(EditorUndoRoundTrip, PropertyEnum)
{
    RunPropertyTest("Shadow Zone", [](AutomationClient& c)
        {
            return ClickPropertyRow(c, "Scale") && c.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Scale"}, {"value", 1}}).value("ok", false);
        });
}

TEST(EditorUndoRoundTrip, PropertyString)
{
    RunPropertyTest("Movie Hand Stone", [](AutomationClient& c)
        {
            return ClickPropertyRow(c, "Movie Name")
                && c.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Movie Name"}, {"value", "abc"}}).value("ok", false)
                && c.Call({{"cmd", "send_key"}, {"target", "propertyEditor_Movie Name"}, {"key", "Return"}}).value("ok", false);
        });
}

TEST(EditorUndoRoundTrip, PropertyColour)
{
    RunPropertyTest("Shadow Zone", [](AutomationClient& c)
        {
            return ClickPropertyRow(c, "RGB") && c.Call({{"cmd", "set_value"}, {"target", "propertyEditor_RGB"}, {"value", "#102030"}}).value("ok", false);
        });
}

TEST(EditorUndoRoundTrip, ConnectCollisions)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddCollisionLine(s.client));
    ASSERT_TRUE(AddCollisionLine(s.client));
    // Move the most recently added line (still selected) clear of the first.
    DragView(s.client, SceneToView(s.client, 150, 100), SceneToView(s.client, 270, 105));
    SelectRect(s.client, 100, 100, 230, 10);
    ExpectRoundTrip(s.client, [&] { return s.client.Call({{"cmd", "click"}, {"target", "actionConnect_collisions"}}).value("ok", false); });
}

static bool SaveTo(AutomationClient& client, const QString& path)
{
    const auto resp = client.Call({{"cmd", "save_path_as"}, {"path", path.toStdString()}});
    return resp.value("ok", false) && resp.at("result").value("saved", false);
}

static bool SetCameraImage(AutomationClient& client, const QString& imagePath, const char* layer)
{
    const auto resp = client.Call({{"cmd", "set_camera_image"}, {"x", 0}, {"y", 0}, {"layer", layer}, {"image_path", imagePath.toStdString()}});
    return resp.value("ok", false) && resp.at("result").value("ok", false);
}

static bool WriteImage(const QString& path, QColor colour)
{
    QImage img(64, 24, QImage::Format_RGB32);
    img.fill(colour);
    return img.save(path);
}

TEST(EditorUndoRoundTrip, NewCamera)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    ASSERT_TRUE(WriteImage(dir.filePath("main.png"), QColor(200, 40, 40)));
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(SaveTo(s.client, dir.filePath("p.json")));
    ExpectRoundTrip(s.client, [&] { return SetCameraImage(s.client, dir.filePath("main.png"), "main"); });
}

// The camera deletion swaps the camera for a placeholder; with several cameras the saved camera
// order changes on undo, with one camera it does not. One camera here, so this must pass today.
TEST(EditorUndoRoundTrip, DeleteCamera)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    ASSERT_TRUE(WriteImage(dir.filePath("main.png"), QColor(80, 80, 200)));
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(SaveTo(s.client, dir.filePath("p.json")));
    ASSERT_TRUE(SetCameraImage(s.client, dir.filePath("main.png"), "main"));
    ASSERT_TRUE(AddMapObject(s.client));
    ExpectRoundTrip(s.client, [&] { return DeleteCameraViaContextMenu(s.client, SceneToView(s.client, 10, 10)); });
}

// Two cameras, delete the first: the cameras stay in their cells (a deleted camera is an empty
// cell, not a removed object), so the saved camera order does not change.
TEST(EditorUndoRoundTrip, DeleteFirstOfTwoCameras)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    ASSERT_TRUE(WriteImage(dir.filePath("main.png"), QColor(80, 80, 200)));
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(CreateNewPath(client, 2, 1));
    ASSERT_TRUE(SaveTo(client, dir.filePath("p.json")));
    for (int x = 0; x < 2; x++)
    {
        const auto resp = client.Call({{"cmd", "set_camera_image"}, {"x", x}, {"y", 0}, {"layer", "main"}, {"image_path", dir.filePath("main.png").toStdString()}});
        ASSERT_TRUE(resp.at("result").value("ok", false));
    }
    ExpectRoundTrip(client, [&] { return DeleteCameraViaContextMenu(client, SceneToView(client, 10, 10)); });
    StopEditor(editor);
    editor.waitForFinished(5000);
}

TEST(EditorUndoRoundTrip, ChangeCameraId)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    ASSERT_TRUE(WriteImage(dir.filePath("main.png"), QColor(80, 80, 200)));
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(SaveTo(s.client, dir.filePath("p.json")));
    ASSERT_TRUE(SetCameraImage(s.client, dir.filePath("main.png"), "main"));
    ExpectRoundTrip(s.client, [&]
        {
            AutomationClient& client = s.client;
            const QPoint viewPos = SceneToView(client, 10, 10);
            const int contextMenuId = client.SendCommand({{"cmd", "context_menu"}, {"target", "graphicsView"}, {"x", viewPos.x()}, {"y", viewPos.y()}});
            const int editCameraClickId = client.SendCommand({{"cmd", "click"}, {"target", "actionEditCamera"}});
            bool ok = client.Call({{"cmd", "get_state"}, {"target", "CameraManager"}}).value("ok", false);
            ok = ok && client.Call({{"cmd", "set_value"}, {"target", "spnCameraId"}, {"value", 5}}).value("ok", false);
            ok = ok && client.Call({{"cmd", "click"}, {"target", "btnSetCameraId"}}).value("ok", false);
            ok = client.Call({{"cmd", "close"}, {"target", "CameraManager"}}).value("ok", false) && ok;
            ok = client.WaitForResponse(editCameraClickId, 5000).value("ok", false) && ok;
            if (client.Call({{"cmd", "get_state"}, {"target", "graphicsViewContextMenu"}}).value("ok", false))
            {
                client.Call({{"cmd", "send_key"}, {"target", "graphicsViewContextMenu"}, {"key", "Escape"}});
            }
            return client.WaitForResponse(contextMenuId, 5000).value("ok", false) && ok;
        });
}

TEST(EditorUndoRoundTrip, ChangeCameraImage)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    ASSERT_TRUE(WriteImage(dir.filePath("main.png"), QColor(80, 80, 200)));
    ASSERT_TRUE(WriteImage(dir.filePath("fg.png"), QColor(40, 200, 40)));
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(SaveTo(s.client, dir.filePath("p.json")));
    ASSERT_TRUE(SetCameraImage(s.client, dir.filePath("main.png"), "main"));
    // Camera images are files next to the json, not in it, so the json does not change.
    ExpectRoundTrip(s.client, [&] { return SetCameraImage(s.client, dir.filePath("fg.png"), "foreground"); }, false);
    EXPECT_TRUE(FindKind(GetSceneItems(s.client), "camera").value("hasForegroundLayer", false)) << "redo did not bring the layer back";
}

TEST(EditorUndoRoundTrip, ChangeMapSizeGrow)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ExpectRoundTrip(s.client, [&] { return SetMapSize(s.client, 2, 2); });
}

TEST(EditorUndoRoundTrip, ChangeMapSizeShrinkWithObjectsAndLines)
{
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(CreateNewPath(client, 2, 2));
    ASSERT_TRUE(AddMapObject(client));
    const auto obj = FindKind(GetSceneItems(client), "map_object");
    // Park the object in the bottom-right corner (the drag clamps to the map).
    DragView(client, SceneToView(client, obj.at("xpos").get<double>() + 10, obj.at("ypos").get<double>() + 10), SceneToView(client, 1'000'000, 1'000'000));
    ASSERT_TRUE(AddCollisionLine(client));
    ExpectRoundTrip(client, [&] { return SetMapSize(client, 1, 1); });
    StopEditor(editor);
    editor.waitForFinished(5000);
}

// The old pointer based commands (move, property edit, delete camera, map size) have not been
// converted yet and share the undo stack with the edit commands. They hold scene items, so the
// scene has to keep the same item for an object across a delete and its undo. Run under ASan, a
// stale item pointer shows up as a crash here.
struct Step final
{
    size_t mUndoCount;
    std::string mJson;
};

static Step Snapshot(AutomationClient& client)
{
    return Step{UndoCount(client), ModelJson(client)};
}

// Undoes back to each recorded step in turn (newest first), then redoes forward again.
static void WalkHistory(AutomationClient& client, const std::vector<Step>& steps)
{
    size_t current = steps.back().mUndoCount;
    for (size_t i = steps.size() - 1; i-- > 0;)
    {
        for (; current > steps[i].mUndoCount; current--)
        {
            ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
        }
        EXPECT_EQ(ModelJson(client), steps[i].mJson) << "undo to step " << i;
    }
    for (size_t i = 1; i < steps.size(); i++)
    {
        for (; current < steps[i].mUndoCount; current++)
        {
            ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_redo"}}).value("ok", false));
        }
        EXPECT_EQ(ModelJson(client), steps[i].mJson) << "redo to step " << i;
    }
}

TEST(EditorUndoRoundTrip, MoveThenDeleteThenUndoAndRedoAll)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    std::vector<Step> steps;
    steps.push_back(Snapshot(s.client));

    ASSERT_TRUE(AddMapObject(s.client));
    steps.push_back(Snapshot(s.client));

    const auto obj = FindKind(GetSceneItems(s.client), "map_object");
    const double x = obj.at("xpos").get<double>();
    const double y = obj.at("ypos").get<double>();
    DragView(s.client, SceneToView(s.client, x + 10, y + 10), SceneToView(s.client, x + 70, y + 50));
    steps.push_back(Snapshot(s.client));

    SelectItem(s.client, FindKind(GetSceneItems(s.client), "map_object"));
    ASSERT_TRUE(s.client.Call({{"cmd", "send_key"}, {"target", "graphicsView"}, {"key", "Delete"}}).value("ok", false));
    steps.push_back(Snapshot(s.client));
    EXPECT_EQ(CountKind(GetSceneItems(s.client), "map_object"), 0);

    WalkHistory(s.client, steps);
    EXPECT_EQ(CountKind(GetSceneItems(s.client), "map_object"), 0) << "redo of the delete";
}

TEST(EditorUndoRoundTrip, PropertyEditThenDeleteThenUndoAndRedoAll)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddMapObjectOfType(s.client, "Lift Point"));
    SelectItem(s.client, FindKind(GetSceneItems(s.client), "map_object"));
    std::vector<Step> steps;
    steps.push_back(Snapshot(s.client));

    ASSERT_TRUE(s.client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_Start Point"}, {"value", true}}).value("ok", false));
    steps.push_back(Snapshot(s.client));
    ASSERT_TRUE(ClickPropertyRow(s.client, "xpos") && s.client.Call({{"cmd", "set_value"}, {"target", "propertyEditor_xpos"}, {"value", 300}}).value("ok", false));
    steps.push_back(Snapshot(s.client));

    ASSERT_TRUE(s.client.Call({{"cmd", "send_key"}, {"target", "graphicsView"}, {"key", "Delete"}}).value("ok", false));
    steps.push_back(Snapshot(s.client));

    WalkHistory(s.client, steps);
}

TEST(EditorUndoRoundTrip, PasteThenDeleteThenUndoAndRedoAll)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddMapObject(s.client));
    ASSERT_TRUE(AddCollisionLine(s.client));
    std::vector<Step> steps;
    steps.push_back(Snapshot(s.client));

    SelectRect(s.client, 0, 0, 1000, 450);
    ASSERT_TRUE(s.client.Call({{"cmd", "click"}, {"target", "actionCopy"}}).value("ok", false));
    ASSERT_TRUE(s.client.Call({{"cmd", "click"}, {"target", "actionPaste"}}).value("ok", false));
    steps.push_back(Snapshot(s.client));
    EXPECT_EQ(CountKind(GetSceneItems(s.client), "map_object"), 2);
    EXPECT_EQ(CountKind(GetSceneItems(s.client), "collision_line"), 2);

    // The paste left its items selected: delete them again.
    ASSERT_TRUE(s.client.Call({{"cmd", "send_key"}, {"target", "graphicsView"}, {"key", "Delete"}}).value("ok", false));
    steps.push_back(Snapshot(s.client));
    EXPECT_EQ(CountKind(GetSceneItems(s.client), "map_object"), 1);

    WalkHistory(s.client, steps);
}

static bool HasUndoText(AutomationClient& client, const std::string& text)
{
    return UndoContains(GetUndoWidgetTextList(client), text);
}

// The history says what the drag did, chosen when it ends.
TEST(EditorUndoRoundTrip, DragAndResizeHistoryTexts)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddMapObject(s.client));
    const auto obj = FindKind(GetSceneItems(s.client), "map_object");
    SelectItem(s.client, obj);
    const double x = obj.at("xpos").get<double>();
    const double y = obj.at("ypos").get<double>();
    const double w = obj.at("width").get<double>();
    const double h = obj.at("height").get<double>();

    DragView(s.client, SceneToView(s.client, x + 10, y + 10), SceneToView(s.client, x + 70, y + 50));
    EXPECT_TRUE(HasUndoText(s.client, "Move map object"));
    DragView(s.client, SceneToView(s.client, x + 60 + w, y + 40 + h), SceneToView(s.client, x + 80 + w, y + 70 + h));
    EXPECT_TRUE(HasUndoText(s.client, "Resize map object"));

    ASSERT_TRUE(AddCollisionLine(s.client));
    SelectRect(s.client, 100, 100, 100, 0);
    DragView(s.client, SceneToView(s.client, 150, 100), SceneToView(s.client, 190, 140));
    EXPECT_TRUE(HasUndoText(s.client, "Move collision"));
    DragView(s.client, SceneToView(s.client, 190 + 50, 140), SceneToView(s.client, 290, 200));
    EXPECT_TRUE(HasUndoText(s.client, "Move collision point"));
}

// Escape while dragging puts everything back and leaves no history entry.
TEST(EditorUndoRoundTrip, EscapeDuringDragRollsItBack)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddMapObject(s.client));
    const auto obj = FindKind(GetSceneItems(s.client), "map_object");
    SelectItem(s.client, obj);
    const double x = obj.at("xpos").get<double>();
    const double y = obj.at("ypos").get<double>();
    const std::string before = ModelJson(s.client);
    const size_t countBefore = UndoCount(s.client);

    const QPoint start = SceneToView(s.client, x + 10, y + 10);
    ASSERT_TRUE(SendMouseEvent(s.client, "down", start));
    ASSERT_TRUE(SendMouseEvent(s.client, "move", SceneToView(s.client, x + 90, y + 60)));
    EXPECT_NE(ModelJson(s.client), before) << "the drag changes the model live";
    EXPECT_DOUBLE_EQ(FindKind(GetSceneItems(s.client), "map_object").at("xpos").get<double>(), x + 80) << "and the item follows the model";

    ASSERT_TRUE(s.client.Call({{"cmd", "send_key"}, {"target", "graphicsView"}, {"key", "Escape"}}).value("ok", false));
    EXPECT_EQ(ModelJson(s.client), before);
    EXPECT_DOUBLE_EQ(FindKind(GetSceneItems(s.client), "map_object").at("xpos").get<double>(), x);

    // The rest of the same drag does nothing.
    ASSERT_TRUE(SendMouseEvent(s.client, "move", SceneToView(s.client, x + 150, y + 90)));
    ASSERT_TRUE(SendMouseEvent(s.client, "up", SceneToView(s.client, x + 150, y + 90)));
    EXPECT_EQ(ModelJson(s.client), before);
    EXPECT_EQ(UndoCount(s.client), countBefore);
}

// ---- Views that outlive the tab they were opened for -----------------------------------------

// Opens CameraManager on the camera at the scene position the way a user does (right-click, Edit
// camera). Both the menu and the dialog run their own event loops, so the two requests are only
// answered once those end; the caller gets the two ids.
struct OpenedCameraManager final
{
    int mContextMenuId = 0;
    int mEditCameraId = 0;
};

static bool OpenCameraManager(AutomationClient& client, OpenedCameraManager& out)
{
    const QPoint viewPos = SceneToView(client, 10, 10);
    out.mContextMenuId = client.SendCommand({{"cmd", "context_menu"}, {"target", "graphicsView"}, {"x", viewPos.x()}, {"y", viewPos.y()}});
    out.mEditCameraId = client.SendCommand({{"cmd", "click"}, {"target", "actionEditCamera"}});
    return client.Call({{"cmd", "get_state"}, {"target", "CameraManager"}}).value("ok", false);
}

TEST(EditorUndoRoundTrip, ClosingTheTabWhileTheCameraManagerIsOpenIsSafe)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddMapObject(s.client));
    OpenedCameraManager opened;
    ASSERT_TRUE(OpenCameraManager(s.client, opened)) << "CameraManager did not open";

    // Close the path (it has unsaved changes, so it asks) while the dialog is up.
    const int closeId = s.client.SendCommand({{"cmd", "click"}, {"target", "action_close_path"}});
    ASSERT_TRUE(s.client.Call({{"cmd", "click"}, {"target", "@active_modal_button:Yes"}}).value("ok", false)) << "no close prompt";
    EXPECT_TRUE(s.client.WaitForResponse(closeId, 5000).value("ok", false));

    // The dialog went with its tab: the click that opened it returns.
    EXPECT_TRUE(s.client.WaitForResponse(opened.mEditCameraId, 5000).value("ok", false));
    EXPECT_FALSE(s.client.Call({{"cmd", "get_state"}, {"target", "CameraManager"}}).value("ok", false)) << "the dialog is still there";
    DismissMenuIfStillOpen(s.client, "graphicsViewContextMenu");
    s.client.WaitForResponse(opened.mContextMenuId, 5000);

    EXPECT_TRUE(s.client.Call({{"cmd", "ping"}}).value("ok", false)) << "the editor is not answering any more";
    EXPECT_EQ(s.editor.state(), QProcess::Running);
}

TEST(EditorUndoRoundTrip, QuittingWhileTheCameraManagerIsOpenIsSafe)
{
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(AddMapObject(s.client));
    OpenedCameraManager opened;
    ASSERT_TRUE(OpenCameraManager(s.client, opened)) << "CameraManager did not open";

    const int exitId = s.client.SendCommand({{"cmd", "click"}, {"target", "action_exit_application"}});
    ASSERT_TRUE(s.client.Call({{"cmd", "click"}, {"target", "@active_modal_button:Discard"}}).value("ok", false)) << "no unsaved-changes prompt";
    s.client.WaitForResponseUnlessDisconnected(exitId, 5000);

    ASSERT_TRUE(WaitForEditorExit(s.editor, 10000)) << "editor did not exit";
    EXPECT_EQ(s.editor.exitStatus(), QProcess::NormalExit);
    EXPECT_EQ(s.editor.exitCode(), 0);
}

TEST(EditorUndoRoundTrip, ClosingTheLastTabOfAModPathLeavesTheModTreeWorking)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    AutomationTest::EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(CreateModWithLevelAndOpenPath(client, tempDir.filePath("MyMod")));
    ASSERT_TRUE(AddMapObject(client));
    ASSERT_TRUE(AddCollisionLine(client));

    const int closeId = client.SendCommand({{"cmd", "click"}, {"target", "action_close_path"}});
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "@active_modal_button:Yes"}}).value("ok", false)) << "no close prompt";
    EXPECT_TRUE(client.WaitForResponse(closeId, 5000).value("ok", false));

    // The tree no longer lists cameras under the closed path, and still answers.
    EXPECT_TRUE(client.Call({{"cmd", "get_tree_items"}, {"target", "modTreeWidget"}}).value("ok", false));
    EXPECT_TRUE(client.Call({{"cmd", "ping"}}).value("ok", false));

    // Quit with the mod open and no tab left.
    const int exitId = client.SendCommand({{"cmd", "click"}, {"target", "action_exit_application"}});
    client.WaitForResponseUnlessDisconnected(exitId, 5000);
    ASSERT_TRUE(WaitForEditorExit(editor, 10000));
    EXPECT_EQ(editor.exitStatus(), QProcess::NormalExit);
    EXPECT_EQ(editor.exitCode(), 0);
}

// Which files a camera's images leave on disk, and when. The PNGs are written when the image is
// set (as they always were); the layers file ("<camera>.json", the list of layers the camera has) is
// written when the path is saved, from what the camera has then - not on every undo and redo - and
// only for cameras whose layers were edited.
TEST(EditorUndoRoundTrip, LayersFileIsWrittenWhenThePathIsSaved)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    ASSERT_TRUE(WriteImage(dir.filePath("main.png"), QColor(80, 80, 200)));
    ASSERT_TRUE(WriteImage(dir.filePath("fg.png"), QColor(40, 200, 40)));
    EditorSession s;
    ASSERT_TRUE(s.Start());
    ASSERT_TRUE(SaveTo(s.client, dir.filePath("p.json")));

    const auto layers = [&]() -> std::vector<std::string>
    {
        QFile f(dir.filePath("0.json"));
        EXPECT_TRUE(f.open(QFile::ReadOnly | QFile::Text));
        std::vector<std::string> names;
        const nlohmann::json json = nlohmann::json::parse(f.readAll().toStdString());
        for (const auto& name : json.at("layers"))
        {
            names.push_back(name.get<std::string>());
        }
        return names;
    };

    ASSERT_TRUE(SetCameraImage(s.client, dir.filePath("main.png"), "main"));
    EXPECT_TRUE(QFile::exists(dir.filePath("0.png"))) << "the main image is written when it is set";
    EXPECT_FALSE(QFile::exists(dir.filePath("0.json"))) << "a camera with no layer edits has no layers file";
    ASSERT_TRUE(SaveTo(s.client, dir.filePath("p.json")));
    EXPECT_FALSE(QFile::exists(dir.filePath("0.json"))) << "and still has none after a save";

    ASSERT_TRUE(SetCameraImage(s.client, dir.filePath("fg.png"), "foreground"));
    EXPECT_TRUE(QFile::exists(dir.filePath("0fg.png"))) << "a layer image is written when it is set";
    EXPECT_FALSE(QFile::exists(dir.filePath("0.json"))) << "the layers file waits for the save";
    ASSERT_TRUE(SaveTo(s.client, dir.filePath("p.json")));
    ASSERT_TRUE(QFile::exists(dir.filePath("0.json")));
    EXPECT_EQ(layers(), std::vector<std::string>({"0fg.png"}));

    // Undo the layer and save: the file follows the camera (the png of the undone layer stays, as it
    // always did).
    ASSERT_TRUE(s.client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    ASSERT_TRUE(SaveTo(s.client, dir.filePath("p.json")));
    EXPECT_TRUE(layers().empty());
    EXPECT_TRUE(QFile::exists(dir.filePath("0fg.png")));

    ASSERT_TRUE(s.client.Call({{"cmd", "click"}, {"target", "action_redo"}}).value("ok", false));
    ASSERT_TRUE(SaveTo(s.client, dir.filePath("p.json")));
    EXPECT_EQ(layers(), std::vector<std::string>({"0fg.png"}));
}
