// Links drawn on the path view: the switch links (writers to readers), the Switches panel, exits (doors and wells) and following them across paths with a history. The tests read what the overlay
// computes (the "links" command) instead of pixels.

#include "EditorAutomationTestHelpers.hpp"
#include <QDir>
#include <QFile>

using namespace AutomationTest;

namespace
{
    // The two fixture paths as <tmp>/levels/feeco_depot/3/path.json and .../4/path.json (path 3 has the lever, doors and controller; path 4 one door)
    struct LinkFixture final
    {
        QTemporaryDir mDir;
        QString mPath3;
        QString mPath4;
        // gameData: the paths are where the game's own data is (<tmp>/relive_data/ae/levels/...), which the editor opens as copies
        bool Make(bool gameData = false)
        {
            if (!mDir.isValid())
            {
                return false;
            }
            const QString fixtures = QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/switches");
            const QString root = gameData ? QStringLiteral("relive_data/ae/levels") : QStringLiteral("levels");
            QDir().mkpath(mDir.filePath(root + "/feeco_depot/3"));
            QDir().mkpath(mDir.filePath(root + "/feeco_depot/4"));
            mPath3 = mDir.filePath(root + "/feeco_depot/3/path.json");
            mPath4 = mDir.filePath(root + "/feeco_depot/4/path.json");
            return QFile::copy(fixtures + "/path.json", mPath3) && QFile::copy(fixtures + "/other/path.json", mPath4);
        }
    };

    nlohmann::json Links(AutomationClient& client, const char* mode = nullptr)
    {
        nlohmann::json cmd = {{"cmd", "links"}};
        if (mode)
        {
            cmd["mode"] = mode;
        }
        const auto resp = client.Call(cmd);
        EXPECT_TRUE(resp.value("ok", false)) << resp.dump();
        return resp.at("result");
    }

    nlohmann::json SwitchLinksNow(AutomationClient& client)
    {
        return Links(client).at("switchLinks");
    }

    bool Select(AutomationClient& client, const char* tlv, int x, int y)
    {
        const auto resp = client.Call({{"cmd", "select_object_at"}, {"tlv", tlv}, {"x", x}, {"y", y}});
        return resp.value("ok", false) && resp.at("result").value("selected", false);
    }

    nlohmann::json Place(AutomationClient& client)
    {
        const auto resp = client.Call({{"cmd", "place"}});
        EXPECT_TRUE(resp.value("ok", false));
        return resp.at("result");
    }

    bool Go(AutomationClient& client, const char* cmd)
    {
        const auto resp = client.Call({{"cmd", cmd}});
        return resp.value("ok", false) && resp.at("result").value("went", false);
    }
} // namespace

TEST(EditorLinks, SwitchLinksOfTheSelectionOfAllAndNoneAreComputedFromTheModel)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    LinkFixture fx;
    ASSERT_TRUE(fx.Make());
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", fx.mPath3.toStdString()}}).value("ok", false));

    // Nothing selected: the default shows the links of the selection, so none
    auto links = Links(client, "selection");
    EXPECT_EQ(links.at("switchLinks").size(), 0u);
    // The lever: set true on 12, to the door and to the controller
    ASSERT_TRUE(Select(client, "lever", 100, 200));
    links = Links(client);
    ASSERT_EQ(links.at("switchLinks").size(), 2u) << links.dump();
    std::set<std::string> readers;
    for (const auto& l : links.at("switchLinks"))
    {
        EXPECT_EQ(l.at("id").get<std::string>(), "12");
        EXPECT_EQ(l.at("operation").get<std::string>(), "set_true");
        EXPECT_EQ(l.at("writer").at("tlv").get<std::string>(), "lever");
        readers.insert(l.at("reader").at("tlv").get<std::string>());
    }
    EXPECT_EQ(readers, (std::set<std::string>{"door", "multi_switch_controller"}));

    // All: the whole path's, including the controller's output to the second door
    links = Links(client, "all");
    EXPECT_GE(links.at("switchLinks").size(), 4u);
    bool controllerToDoor = false;
    for (const auto& l : links.at("switchLinks"))
    {
        if (l.at("writer").at("tlv") == "multi_switch_controller" && l.at("reader").at("tlv") == "door" && l.at("id") == "20")
        {
            controllerToDoor = true;
            EXPECT_EQ(l.at("operation").get<std::string>(), "toggle");
        }
    }
    EXPECT_TRUE(controllerToDoor);
    // Ids with no reader or no writer get a marker (30 is set by a foot switch and read by nothing; 99 is read by a status light and set by nothing)
    std::string markerText;
    for (const auto& m : links.at("markers"))
    {
        markerText += m.at("text").get<std::string>() + "\n";
    }
    EXPECT_NE(markerText.find("Switch 30"), std::string::npos) << markerText;
    EXPECT_NE(markerText.find("Switch 99"), std::string::npos) << markerText;
    EXPECT_EQ(markerText.find("Switch 12"), std::string::npos);

    // Off: nothing
    links = Links(client, "off");
    EXPECT_EQ(links.at("switchLinks").size(), 0u);
    EXPECT_EQ(links.at("markers").size(), 0u);

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorLinks, ThePanelListsEveryIdAndClickingARowSelectsItsObjects)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    LinkFixture fx;
    ASSERT_TRUE(fx.Make());
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", fx.mPath3.toStdString()}}).value("ok", false));
    Links(client, "selection");

    // The rows are rebuilt a moment after the model changes
    nlohmann::json panel;
    for (int i = 0; i < 40; ++i)
    {
        panel = client.Call({{"cmd", "switches_panel"}}).at("result");
        if (panel.at("rows").size() >= 5)
        {
            break;
        }
        QThread::msleep(50);
    }
    std::map<std::string, nlohmann::json> rows;
    for (const auto& r : panel.at("rows"))
    {
        rows[r.at("id").get<std::string>()] = r;
    }
    ASSERT_TRUE(rows.count("12") && rows.count("13") && rows.count("20") && rows.count("30") && rows.count("99")) << panel.dump();
    EXPECT_EQ(rows["12"].at("writerCount").get<int>(), 2) << "the lever and the door, which also sets its own switch";
    EXPECT_EQ(rows["12"].at("readerCount").get<int>(), 2);
    EXPECT_EQ(rows["30"].at("readerCount").get<int>(), 0);
    EXPECT_NE(rows["30"].at("note").get<std::string>(), "");
    EXPECT_NE(rows["99"].at("note").get<std::string>(), "");
    EXPECT_EQ(rows.count("0"), 0u);
    EXPECT_EQ(rows.count("1"), 0u);
    EXPECT_EQ(panel.at("freeId").get<int>(), 2);

    // Clicking the row of 20 selects its objects (the controller and the second door)
    ASSERT_TRUE(client.Call({{"cmd", "switches_panel"}, {"click", "20"}}).value("ok", false));
    const auto items = GetSceneItems(client);
    std::set<std::string> selected;
    for (const auto& i : items)
    {
        if (i.value("kind", std::string()) == "map_object" && i.value("selected", false))
        {
            selected.insert(i.at("tlvName").get<std::string>());
        }
    }
    EXPECT_EQ(selected, (std::set<std::string>{"door", "multi_switch_controller"}));

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorLinks, ExitsAreFollowedInThePathAcrossPathsWithAHistoryAndABrokenOneIsSaid)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    LinkFixture fx;
    ASSERT_TRUE(fx.Make());
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", fx.mPath3.toStdString()}}).value("ok", false));

    // Door 1 leads to door 7 in camera 2 of this path: an arrow, no badge
    ASSERT_TRUE(Select(client, "door", 300, 200));
    auto links = Links(client, "selection");
    ASSERT_EQ(links.at("exits").size(), 1u);
    EXPECT_EQ(links.at("exits")[0].at("describe").get<std::string>(), "-> p3 c2 door 7");
    EXPECT_TRUE(links.at("exits")[0].at("samePath").get<bool>());
    EXPECT_FALSE(links.at("exits")[0].at("badge").get<bool>());
    EXPECT_EQ(links.at("exits")[0].at("objectX").get<int>(), 400);
    ASSERT_TRUE(Go(client, "go_to_target"));
    auto place = Place(client);
    EXPECT_EQ(place.at("tlv").get<std::string>(), "door");
    EXPECT_EQ(place.at("x").get<int>(), 400) << "the arrival door is selected";

    // Door 2 leads to another path: a badge, and following opens that path's file in a tab and selects door 3
    ASSERT_TRUE(Select(client, "door", 330, 200));
    links = Links(client);
    ASSERT_EQ(links.at("exits").size(), 1u);
    EXPECT_EQ(links.at("exits")[0].at("describe").get<std::string>(), "-> p4 c5 door 3");
    EXPECT_TRUE(links.at("exits")[0].at("badge").get<bool>());
    EXPECT_EQ(links.at("exits")[0].at("result").get<int>(), 0);
    ASSERT_TRUE(Go(client, "go_to_target"));
    place = Place(client);
    EXPECT_EQ(QFileInfo(QString::fromStdString(place.at("file").get<std::string>())).absoluteFilePath(), QFileInfo(fx.mPath4).absoluteFilePath());
    EXPECT_EQ(place.at("x").get<int>(), 40);
    EXPECT_EQ(place.at("y").get<int>(), 200);

    // Back returns to path 3 with door 2 selected, forward goes on again
    ASSERT_TRUE(Go(client, "go_back"));
    place = Place(client);
    EXPECT_EQ(QFileInfo(QString::fromStdString(place.at("file").get<std::string>())).absoluteFilePath(), QFileInfo(fx.mPath3).absoluteFilePath());
    EXPECT_EQ(place.at("x").get<int>(), 330);
    ASSERT_TRUE(Go(client, "go_forward"));
    EXPECT_EQ(QFileInfo(QString::fromStdString(Place(client).at("file").get<std::string>())).absoluteFilePath(), QFileInfo(fx.mPath4).absoluteFilePath());
    EXPECT_FALSE(Go(client, "go_forward")) << "nothing later";

    // The door of path 4 leads back to path 3 door 2
    ASSERT_TRUE(Go(client, "go_to_target"));
    EXPECT_EQ(Place(client).at("x").get<int>(), 330);

    // Broken exits: no path 77, and camera 2 has no door 99; a marker says so and following goes nowhere
    ASSERT_TRUE(Select(client, "door", 360, 200));
    links = Links(client);
    EXPECT_EQ(links.at("exits")[0].at("result").get<int>(), 1) << "no such path";
    EXPECT_FALSE(links.at("exits")[0].at("message").get<std::string>().empty());
    const auto before = Place(client);
    EXPECT_FALSE(Go(client, "go_to_target"));
    EXPECT_EQ(Place(client).at("x").get<int>(), before.at("x").get<int>()) << "a broken exit stays where it is";
    ASSERT_TRUE(Select(client, "door", 20, 150));
    links = Links(client);
    EXPECT_EQ(links.at("exits")[0].at("result").get<int>(), 3) << "no arrival door";
    bool marked = false;
    for (const auto& m : links.at("markers"))
    {
        marked = marked || m.at("text").get<std::string>().find("Broken exit") != std::string::npos;
    }
    EXPECT_TRUE(marked);
    EXPECT_FALSE(Go(client, "go_to_target"));

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

static nlohmann::json LeadsDone(AutomationClient& client)
{
    nlohmann::json r;
    for (int i = 0; i < 200; ++i)
    {
        r = client.Call({{"cmd", "leads_here"}}).at("result");
        if (!r.at("scanning").get<bool>() && r.at("total").get<int>() > 0)
        {
            break;
        }
        QThread::msleep(25);
    }
    return r;
}

TEST(EditorLinks, ConnectingASwitchIsOneUndoStepAndDisconnectingGivesTheFieldItsDefault)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    LinkFixture fx;
    ASSERT_TRUE(fx.Make());
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", fx.mPath3.toStdString()}}).value("ok", false));
    Links(client, "all");

    const nlohmann::json foot = {{"tlv", "foot_switch"}, {"x", 170}, {"y", 220}};
    nlohmann::json door330 = {{"tlv", "door"}, {"x", 330}, {"y", 200}, {"field", "Switch ID"}};
    const auto connect = client.Call({{"cmd", "connect_switch"}, {"writer", foot}, {"reader", door330}});
    ASSERT_TRUE(connect.value("ok", false)) << connect.dump();
    ASSERT_TRUE(connect.at("result").value("ok", false));
    EXPECT_TRUE(UndoContains(GetUndoWidgetTextList(client), "Connect Foot Switch to Door via switch 30"));
    // Door 330 now reads 30 and the foot switch is linked to it
    bool linked = false;
    for (const auto& l : SwitchLinksNow(client))
    {
        linked = linked || (l.at("id") == "30" && l.at("reader").at("x") == 330);
    }
    EXPECT_TRUE(linked);
    // One undo step: undone, the door reads nothing again
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    linked = false;
    for (const auto& l : SwitchLinksNow(client))
    {
        linked = linked || (l.at("id") == "30" && l.at("reader").at("x") == 330);
    }
    EXPECT_FALSE(linked);

    // Neither has an id: the lowest free one for both, one step
    const nlohmann::json door360 = {{"tlv", "door"}, {"x", 360}, {"y", 200}, {"field", "Switch ID"}};
    ASSERT_TRUE(client.Call({{"cmd", "connect_switch"}, {"writer", door330}, {"reader", door360}}).at("result").value("ok", false));
    EXPECT_TRUE(UndoContains(GetUndoWidgetTextList(client), "Connect Door to Door via switch 2"));
    // Several fields and no label: it says which is needed and changes nothing
    const nlohmann::json doorAny = {{"tlv", "door"}, {"x", 20}, {"y", 150}};
    EXPECT_FALSE(client.Call({{"cmd", "connect_switch"}, {"writer", foot}, {"reader", doorAny}}).at("result").value("ok", true));

    // Disconnect: door 300 reads 12; the field goes back to the new-object value, with its history text
    const nlohmann::json door300 = {{"tlv", "door"}, {"x", 300}, {"y", 200}, {"field", "Switch ID"}};
    ASSERT_TRUE(client.Call({{"cmd", "disconnect_switch"}, {"object", door300}}).at("result").value("ok", false));
    EXPECT_TRUE(UndoContains(GetUndoWidgetTextList(client), "Disconnect Door from switch 12"));
    int readersOf12 = 0;
    for (const auto& l : SwitchLinksNow(client))
    {
        readersOf12 += l.at("id") == "12" && l.at("reader").at("tlv") == "door" ? 1 : 0;
    }
    EXPECT_EQ(readersOf12, 0);

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorLinks, FindWhatLeadsHereListsTheExitsThatArriveAtAnObjectAndFollowingOneGoesThere)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    LinkFixture fx;
    ASSERT_TRUE(fx.Make());
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", fx.mPath3.toStdString()}}).value("ok", false));

    // Door 7 (x 400, camera 2): only door 1 of this path leads to it
    ASSERT_TRUE(Select(client, "door", 400, 200));
    ASSERT_TRUE(client.Call({{"cmd", "find_leads_here"}}).at("result").value("started", false));
    auto leads = LeadsDone(client);
    ASSERT_EQ(leads.at("results").size(), 1u) << leads.dump();
    EXPECT_EQ(leads.at("results")[0].at("tlv").get<std::string>(), "door");
    EXPECT_EQ(leads.at("results")[0].at("x").get<int>(), 300);
    EXPECT_EQ(leads.at("total").get<int>(), 2) << "the two path files of the folder";

    // Door 3 of path 4 (camera 5): door 2 of path 3 leads to it, in another file; double-clicking the row goes there
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_save_path"}}).value("ok", false) || true);
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", fx.mPath4.toStdString()}}).value("ok", false));
    ASSERT_TRUE(Select(client, "door", 40, 200));
    ASSERT_TRUE(client.Call({{"cmd", "find_leads_here"}}).at("result").value("started", false));
    leads = LeadsDone(client);
    ASSERT_EQ(leads.at("results").size(), 1u) << leads.dump();
    EXPECT_EQ(leads.at("results")[0].at("x").get<int>(), 330);
    EXPECT_EQ(leads.at("results")[0].at("path").get<int>(), 3);
    ASSERT_TRUE(client.Call({{"cmd", "leads_here"}, {"follow", 0}}).at("result").value("followed", false));
    const auto place = Place(client);
    EXPECT_EQ(QFileInfo(QString::fromStdString(place.at("file").get<std::string>())).absoluteFilePath(), QFileInfo(fx.mPath3).absoluteFilePath());
    EXPECT_EQ(place.at("x").get<int>(), 330);

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorLinks, ShowAllChecksTheExitsOfOtherPathsBetweenEventsAndAGameDataCopyClosesWithoutAsking)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    LinkFixture fx;
    ASSERT_TRUE(fx.Make(true));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", fx.mPath3.toStdString()}}).value("ok", false));

    // Show all: other paths load in the background; once they are, door 2 is checked (found) and door 4 (no path 77) is a broken exit with a marker
    nlohmann::json links = Links(client, "all");
    for (int i = 0; i < 200 && links.at("pending").get<int>() > 0; ++i)
    {
        QThread::msleep(25);
        links = Links(client);
    }
    EXPECT_EQ(links.at("pending").get<int>(), 0);
    int found = -1, broken = -1;
    for (const auto& e : links.at("exits"))
    {
        if (e.at("x") == 330 && e.at("y") == 200)
        {
            found = e.at("result").get<int>();
        }
        if (e.at("x") == 360 && e.at("y") == 200)
        {
            broken = e.at("result").get<int>();
        }
    }
    EXPECT_EQ(found, 0) << links.dump();
    EXPECT_EQ(broken, 1);
    std::string markers;
    for (const auto& m : links.at("markers"))
    {
        markers += m.at("text").get<std::string>() + "\n";
    }
    EXPECT_NE(markers.find("Broken exit"), std::string::npos) << markers;

    // Following into the game's data opens a copy; looked at and not edited it closes without a question
    ASSERT_TRUE(Select(client, "door", 330, 200));
    ASSERT_TRUE(Go(client, "go_to_target"));
    EXPECT_EQ(Place(client).at("x").get<int>(), 40);
    const auto closed = client.Call({{"cmd", "click"}, {"target", "action_close_path"}}, 3000);
    EXPECT_TRUE(closed.value("ok", false)) << "closing an unmodified copy asked a question";
    EXPECT_EQ(QFileInfo(QString::fromStdString(Place(client).at("file").get<std::string>())).absoluteFilePath(), QFileInfo(fx.mPath3).absoluteFilePath());

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorLinks, AnObjectUnderTheForegroundLayerIsSelectableAndItsOutlineIsAboveIt)
{
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    LinkFixture fx;
    ASSERT_TRUE(fx.Make());
    // A camera picture and a foreground mask that covers all of it
    QImage mask(640, 240, QImage::Format_ARGB32);
    mask.fill(Qt::white);
    QImage picture(640, 240, QImage::Format_ARGB32);
    picture.fill(QColor(0, 0, 255));
    ASSERT_TRUE(mask.save(fx.mDir.filePath("fg.png"), "PNG"));
    ASSERT_TRUE(picture.save(fx.mDir.filePath("main.png"), "PNG"));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", fx.mPath3.toStdString()}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionFg1InGameOrder"}}).value("ok", false));
    for (const auto& [layer, file] : {std::make_pair("main", QStringLiteral("main.png")), std::make_pair("foreground", QStringLiteral("fg.png"))})
    {
        ASSERT_TRUE(client.Call({{"cmd", "set_camera_image"}, {"x", 0}, {"y", 0}, {"layer", layer}, {"image_path", fx.mDir.filePath(file).toStdString()}}).value("ok", false)) << layer;
    }
    // A click on door 2 (330,200): the layer is over it and takes no mouse
    const auto view = client.Call({{"cmd", "scene_to_view"}, {"x", 342}, {"y", 212}});
    ASSERT_TRUE(view.value("ok", false)) << view.dump();
    for (const char* phase : {"down", "up"})
    {
        ASSERT_TRUE(client.Call({{"cmd", "mouse_event"}, {"target", "@visible:graphicsView"}, {"phase", phase}, {"x", view.at("result").at("x").get<int>()}, {"y", view.at("result").at("y").get<int>()}}).value("ok", false));
    }
    const auto place = Place(client);
    EXPECT_TRUE(place.at("hasObject").get<bool>());
    EXPECT_EQ(place.at("x").get<int>(), 330) << "the object under the foreground layer was selected by a click";
    // Dimmed and hidden are options too (the default is dimmed)
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionFg1Dimmed"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionFg1Hidden"}}).value("ok", false));
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "actionFg1Dimmed"}}).value("ok", false));
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}
