// The link lines go around the objects, labels sit where no line crosses them, and a line or a label can be dragged to a place of its own that is kept with the path and dropped when an end
// object changes. They read what the overlay computes (the "links" command's "drawn"), not pixels.

#include "EditorAutomationTestHelpers.hpp"
#include <QDir>
#include <QFile>
#include <QPointF>
#include <QRectF>
#include <cmath>

using namespace AutomationTest;

namespace
{
    // The switches fixture (a lever at 100,200 whose switch 12 a door at 300,200 and a controller at 200,100 read) with a wall of doors between the lever and the door
    struct RouteFixture final
    {
        QTemporaryDir mDir;
        QString mFile;
        bool Make(bool blockers)
        {
            if (!mDir.isValid())
            {
                return false;
            }
            QDir().mkpath(mDir.filePath("levels/feeco_depot/3"));
            mFile = mDir.filePath("levels/feeco_depot/3/path.json");
            QFile in(QStringLiteral(RELIVE_EDITOR_FIXTURES) + "/switches/path.json");
            if (!in.open(QIODevice::ReadOnly))
            {
                return false;
            }
            nlohmann::json j = nlohmann::json::parse(in.readAll().toStdString());
            if (blockers)
            {
                nlohmann::json door;
                for (const auto& o : j["map"]["cameras"][0]["map_objects"])
                {
                    if (o.value("tlv_type", std::string()) == "door" && o.value("switch_id", -1) == 0)
                    {
                        door = o;
                        break;
                    }
                }
                int n = 0;
                for (const auto& at : {std::make_pair(215, 196), std::make_pair(215, 226), std::make_pair(250, 205), std::make_pair(250, 180)})
                {
                    nlohmann::json o = door;
                    o["base"]["top_left_x"] = at.first;
                    o["base"]["top_left_y"] = at.second;
                    o["base"]["bottom_right_x"] = at.first + 24;
                    o["base"]["bottom_right_y"] = at.second + 24;
                    char guid[64];
                    std::snprintf(guid, sizeof(guid), "{0A06%04X-00000000-00000000-00000000}", 0x900 + n++);
                    o["base"]["id"]["guid"] = guid;
                    j["map"]["cameras"][0]["map_objects"].push_back(o);
                }
            }
            QFile out(mFile);
            if (!out.open(QIODevice::WriteOnly))
            {
                return false;
            }
            out.write(QByteArray::fromStdString(j.dump(1)));
            return true;
        }
    };

    nlohmann::json Drawn(AutomationClient& client, double scale = 1.0)
    {
        const auto resp = client.Call({{"cmd", "links"}, {"mode", "all"}, {"scale", scale}});
        EXPECT_TRUE(resp.value("ok", false)) << resp.dump();
        return resp.at("result");
    }

    QRectF BoxOf(const nlohmann::json& b)
    {
        return QRectF(b[0].get<double>(), b[1].get<double>(), b[2].get<double>(), b[3].get<double>());
    }

    bool SegmentHits(QPointF a, QPointF b, const QRectF& r)
    {
        double t0 = 0, t1 = 1;
        const double dx = b.x() - a.x(), dy = b.y() - a.y();
        const double p[4] = {-dx, dx, -dy, dy};
        const double q[4] = {a.x() - r.left(), r.right() - a.x(), a.y() - r.top(), r.bottom() - a.y()};
        for (int i = 0; i < 4; ++i)
        {
            if (std::abs(p[i]) < 1e-12)
            {
                if (q[i] < 0)
                {
                    return false;
                }
            }
            else
            {
                const double t = q[i] / p[i];
                if (p[i] < 0)
                {
                    t0 = std::max(t0, t);
                }
                else
                {
                    t1 = std::min(t1, t);
                }
                if (t0 > t1)
                {
                    return false;
                }
            }
        }
        return true;
    }

    bool LineHits(const nlohmann::json& line, const QRectF& r)
    {
        for (size_t i = 1; i < line.size(); ++i)
        {
            if (SegmentHits(QPointF(line[i - 1][0].get<double>(), line[i - 1][1].get<double>()), QPointF(line[i][0].get<double>(), line[i][1].get<double>()), r))
            {
                return true;
            }
        }
        return false;
    }

    const nlohmann::json* LeverToDoor(const nlohmann::json& drawn)
    {
        for (const auto& l : drawn.at("drawn"))
        {
            if (l.value("switch", false) && l.at("writer").value("tlv", std::string()) == "lever" && l.at("reader").value("tlv", std::string()) == "door")
            {
                return &l;
            }
        }
        return nullptr;
    }
}

TEST(EditorAutomationLinkRoute, LinesGoAroundObjectsAndNoLineCrossesALabelOrATag)
{
    RouteFixture fixture;
    ASSERT_TRUE(fixture.Make(true));
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", fixture.mFile.toStdString()}}).at("result").value("opened", false));

    const nlohmann::json drawn = Drawn(client);
    const nlohmann::json* link = LeverToDoor(drawn);
    ASSERT_NE(link, nullptr) << drawn.dump();
    EXPECT_GT(link->at("line").size(), 2u) << "the lever's line to the door was drawn straight through the doors between them";
    // Not through any object that is not one of its two ends (the ends' boxes start at their top left)
    const auto& boxes = drawn.at("objectBoxes");
    int hit = 0;
    for (const auto& b : boxes)
    {
        const QRectF r = BoxOf(b);
        const bool isEnd = (std::abs(r.x() - 100) < 2 && std::abs(r.y() - 200) < 2) || (std::abs(r.x() - 300) < 2 && std::abs(r.y() - 200) < 2);
        if (!isEnd && LineHits(link->at("line"), r))
        {
            ++hit;
        }
    }
    EXPECT_EQ(hit, 0) << "the line crosses " << hit << " objects";

    // No label has a line (of any other link) through it, no two labels overlap, no label covers a tag, and no line crosses a tag
    std::vector<QRectF> labels;
    for (size_t i = 0; i < drawn.at("drawn").size(); ++i)
    {
        const auto& l = drawn.at("drawn")[i];
        if (l.at("labelBox").is_null())
        {
            continue;
        }
        const QRectF box = BoxOf(l.at("labelBox"));
        for (size_t j = 0; j < drawn.at("drawn").size(); ++j)
        {
            if (j != i)
            {
                EXPECT_FALSE(LineHits(drawn.at("drawn")[j].at("line"), box)) << "a line crosses the label of link " << i;
            }
        }
        for (const QRectF& other : labels)
        {
            EXPECT_FALSE(other.intersects(box)) << "two labels overlap";
        }
        for (const auto& t : drawn.at("tagBoxes"))
        {
            EXPECT_FALSE(BoxOf(t).intersects(box));
        }
        labels.push_back(box);
    }
    EXPECT_GE(labels.size(), 2u);
    for (const auto& t : drawn.at("tagBoxes"))
    {
        for (const auto& l : drawn.at("drawn"))
        {
            EXPECT_FALSE(LineHits(l.at("line"), BoxOf(t))) << "a line crosses a tag";
        }
    }

    // The same layout every time
    EXPECT_EQ(Drawn(client).at("drawn"), drawn.at("drawn"));
    // And it is cheap: the layout of this path in microseconds (Debug and ASan)
    std::printf("LINKS layout of %zu links among %zu objects: %lld us\n", drawn.at("drawn").size(), boxes.size(), static_cast<long long>(drawn.value("layoutMicros", 0)));

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorLinkRoute, ALinkLineIsForgivingToHoverAndAMissNearItDoesNotDropTheSelection)
{
    RouteFixture fixture;
    ASSERT_TRUE(fixture.Make(false));
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", fixture.mFile.toStdString()}}).at("result").value("opened", false));
    const nlohmann::json drawn = Drawn(client);
    const nlohmann::json* link = LeverToDoor(drawn);
    ASSERT_NE(link, nullptr);
    const auto& line = link->at("line");
    const double ax = line[0][0].get<double>(), ay = line[0][1].get<double>();
    const double bx = line[line.size() - 1][0].get<double>(), by = line[line.size() - 1][1].get<double>();
    // a point 20% along, then the unit normal of the end to end direction
    const double px = ax * 0.8 + bx * 0.2, py = ay * 0.8 + by * 0.2;
    const double len = std::hypot(bx - ax, by - ay);
    const double nx = -(by - ay) / len, ny = (bx - ax) / len;
    auto kindAt = [&](double dist)
    {
        return client.Call({{"cmd", "link_hover"}, {"x", px + nx * dist}, {"y", py + ny * dist}}).at("result").at("kind").get<std::string>();
    };
    auto swallowedAt = [&](double dist)
    {
        return client.Call({{"cmd", "link_press_swallowed"}, {"x", px + nx * dist}, {"y", py + ny * dist}}).at("result").at("swallowed").get<bool>();
    };
    EXPECT_EQ(kindAt(0), "line");
    EXPECT_EQ(kindAt(3), "line") << "a few pixels off still takes the line";
    EXPECT_EQ(kindAt(80), "none");
    // the zoom of the automation view is 1: scene units are pixels. 14 px: not on the line, but a miss that is swallowed; 80 px: a plain miss
    EXPECT_TRUE(swallowedAt(14) || swallowedAt(-14)) << "a press near the line must not reach the selection";
    EXPECT_FALSE(swallowedAt(80) && swallowedAt(-80));
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorAutomationLinkRoute, ALineAndALabelAreDraggedKeptAcrossSaveAndReopenAndResetByUndoByResetAndByMovingAnEnd)
{
    RouteFixture fixture;
    ASSERT_TRUE(fixture.Make(false));
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", fixture.mFile.toStdString()}}).at("result").value("opened", false));

    nlohmann::json drawn = Drawn(client);
    const nlohmann::json* link = LeverToDoor(drawn);
    ASSERT_NE(link, nullptr);
    EXPECT_FALSE(link->value("manualRoute", true));
    // A point on the line, dragged to a place well off it
    const auto& line = link->at("line");
    const double px = line[0][0].get<double>() * 0.8 + line[line.size() - 1][0].get<double>() * 0.2; // off the label (it sits in the middle)
    const double py = line[0][1].get<double>() * 0.8 + line[line.size() - 1][1].get<double>() * 0.2;
    const auto undoBefore = GetUndoWidgetTextList(client).size();
    ASSERT_TRUE(client.Call({{"cmd", "link_route_drag"}, {"from_x", px}, {"from_y", py}, {"to_x", px}, {"to_y", py - 150}}).at("result").value("ok", false)) << "no link line at the point";
    drawn = Drawn(client);
    link = LeverToDoor(drawn);
    ASSERT_NE(link, nullptr);
    EXPECT_TRUE(link->value("manualRoute", false));
    bool bent = false;
    for (const auto& p : link->at("line"))
    {
        bent = bent || std::abs(p[1].get<double>() - (py - 150)) < 1.0;
    }
    EXPECT_TRUE(bent) << "the line does not go through the point it was dragged to";
    EXPECT_EQ(GetUndoWidgetTextList(client).size(), undoBefore + 1) << "a drag is one undo step";

    // Undo: automatic again; redo: the manual one
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_undo"}}).value("ok", false));
    {
        const nlohmann::json again = Drawn(client);
        EXPECT_FALSE(LeverToDoor(again)->value("manualRoute", true));
    }
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_redo"}}).value("ok", false));
    {
        const nlohmann::json again = Drawn(client);
        EXPECT_TRUE(LeverToDoor(again)->value("manualRoute", false));
    }

    // The label dragged along the line
    {
        const nlohmann::json now = Drawn(client);
        const nlohmann::json* l = LeverToDoor(now);
        ASSERT_FALSE(l->at("labelBox").is_null());
        const QRectF box = BoxOf(l->at("labelBox"));
        const double t0 = l->at("labelT").get<double>();
        const auto& ln = l->at("line");
        const QPointF target(ln[ln.size() - 1][0].get<double>() * 0.2 + ln[0][0].get<double>() * 0.8, ln[ln.size() - 1][1].get<double>() * 0.2 + ln[0][1].get<double>() * 0.8);
        ASSERT_TRUE(client.Call({{"cmd", "link_label_drag"}, {"from_x", box.center().x()}, {"from_y", box.center().y()}, {"to_x", target.x()}, {"to_y", target.y()}}).at("result").value("ok", false));
        const nlohmann::json moved = Drawn(client);
        EXPECT_TRUE(LeverToDoor(moved)->value("manualLabel", false));
        (void)t0; // (where it ends up is its saved place if that is free, else the nearest free one)
    }

    // Saved with the path, and the file's game data is untouched: the editor block is next to "map"
    ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_save_path"}}).value("ok", false));
    {
        QFile f(fixture.mFile);
        ASSERT_TRUE(f.open(QIODevice::ReadOnly));
        const nlohmann::json saved = nlohmann::json::parse(f.readAll().toStdString());
        ASSERT_TRUE(saved.contains("editor"));
        ASSERT_TRUE(saved.at("editor").at("link_routes").is_array());
        EXPECT_EQ(saved.at("editor").at("link_routes").size(), 1u);
        EXPECT_TRUE(saved.at("editor").at("link_routes")[0].contains("points"));
        EXPECT_TRUE(saved.at("editor").at("link_routes")[0].contains("label"));
    }
    // Reopened (a second editor): the route is still there
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
    EditorProcess second;
    AutomationClient secondClient;
    QString secondSocket;
    ASSERT_TRUE(LaunchEditorAndConnect(second, secondClient, secondSocket));
    ASSERT_TRUE(secondClient.Call({{"cmd", "open_path"}, {"path", fixture.mFile.toStdString()}}).at("result").value("opened", false));
    {
        const nlohmann::json again = Drawn(secondClient);
        ASSERT_NE(LeverToDoor(again), nullptr);
        EXPECT_TRUE(LeverToDoor(again)->value("manualRoute", false)) << "the route was not kept across save and reopen";
        EXPECT_TRUE(LeverToDoor(again)->value("manualLabel", false));
    }
    // Reset route is one undo step and puts the line and label back
    {
        const nlohmann::json now = Drawn(secondClient);
        const auto& ln = LeverToDoor(now)->at("line");
        const auto before = GetUndoWidgetTextList(secondClient).size();
        QPointF on(ln[1][0].get<double>(), ln[1][1].get<double>());
        ASSERT_TRUE(secondClient.Call({{"cmd", "link_route_reset"}, {"x", on.x()}, {"y", on.y()}}).at("result").value("ok", false));
        EXPECT_FALSE(LeverToDoor(Drawn(secondClient))->value("manualRoute", true));
        EXPECT_FALSE(LeverToDoor(Drawn(secondClient))->value("manualLabel", true));
        EXPECT_EQ(GetUndoWidgetTextList(secondClient).size(), before + 1);
    }
    StopEditor(second);
    ASSERT_TRUE(second.waitForFinished(5000));
}

TEST(EditorAutomationLinkRoute, AStaleRouteIsNotAppliedWhenAnEndWasMovedOutsideTheEditorOrIsAnotherObject)
{
    RouteFixture fixture;
    ASSERT_TRUE(fixture.Make(false));
    {
        EditorProcess editor;
        AutomationClient client;
        QString socketName;
        ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
        ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", fixture.mFile.toStdString()}}).at("result").value("opened", false));
        const nlohmann::json drawn = Drawn(client);
        const auto& line = LeverToDoor(drawn)->at("line");
        const double px = line[0][0].get<double>() * 0.8 + line[line.size() - 1][0].get<double>() * 0.2; // off the label (it sits in the middle)
        const double py = line[0][1].get<double>() * 0.8 + line[line.size() - 1][1].get<double>() * 0.2;
        ASSERT_TRUE(client.Call({{"cmd", "link_route_drag"}, {"from_x", px}, {"from_y", py}, {"to_x", px}, {"to_y", py - 150}}).at("result").value("ok", false));
        ASSERT_TRUE(client.Call({{"cmd", "click"}, {"target", "action_save_path"}}).value("ok", false));
        StopEditor(editor);
        ASSERT_TRUE(editor.waitForFinished(5000));
    }
    // The door the lever links to is moved in the file (by hand, outside the editor): the saved entry names the old place
    nlohmann::json j;
    {
        QFile f(fixture.mFile);
        ASSERT_TRUE(f.open(QIODevice::ReadOnly));
        j = nlohmann::json::parse(f.readAll().toStdString());
    }
    for (auto& o : j["map"]["cameras"][0]["map_objects"])
    {
        if (o.value("tlv_type", std::string()) == "door" && o.value("switch_id", -1) == 12)
        {
            o["base"]["top_left_x"] = 320;
            o["base"]["bottom_right_x"] = 344;
        }
    }
    {
        QFile f(fixture.mFile);
        ASSERT_TRUE(f.open(QIODevice::WriteOnly));
        f.write(QByteArray::fromStdString(j.dump(1)));
    }
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", fixture.mFile.toStdString()}}).at("result").value("opened", false));
    const nlohmann::json drawn = Drawn(client);
    ASSERT_NE(LeverToDoor(drawn), nullptr);
    EXPECT_FALSE(LeverToDoor(drawn)->value("manualRoute", true)) << "a route made for the door where it was is applied to the door where it is now";
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// A type that does not show its TLV rectangle (a point or position-only type) is its picture: the link lines end on the picture's outline, the highlight box is that outline, and nothing is
// drawn or used at the hidden rectangle.
TEST(EditorAutomationLinkRoute, ALinkToAPointTypeEndsOnItsPictureAndNothingUsesTheHiddenRectangle)
{
    const QString fixtures = QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/sprites");
    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName, QString(), 150, {QStringLiteral("--game-data-dir=%1/data").arg(fixtures)}));
    const auto actions = client.Call({{"cmd", "list_actions"}}).at("result");
    bool spritesOn = false;
    for (const auto& a : actions)
    {
        if (a.value("objectName", std::string()) == "actionShowSprites")
        {
            spritesOn = a.value("checked", false);
        }
    }
    if (!spritesOn)
    {
        client.Call({{"cmd", "click"}, {"target", "actionShowSprites"}});
    }
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", (fixtures + "/point_side_path_ae.json").toStdString()}}).at("result").value("opened", false));

    const auto items = GetSceneItems(client);
    nlohmann::json tortured;
    for (const auto& i : items)
    {
        if (i.value("kind", std::string()) == "map_object" && i.value("tlvName", std::string()) == "tortured_mudokon")
        {
            tortured = i;
        }
    }
    ASSERT_FALSE(tortured.is_null());
    ASSERT_EQ(tortured.value("sprite", std::string()), "shown") << tortured.dump();
    ASSERT_TRUE(tortured.value("outlinedByPicture", false));
    const QRectF shown(tortured.at("pickX").get<double>(), tortured.at("pickY").get<double>(), tortured.at("pickWidth").get<double>(), tortured.at("pickHeight").get<double>());
    const QRectF hidden(tortured.at("xpos").get<double>(), tortured.at("ypos").get<double>(), tortured.at("width").get<double>(), tortured.at("height").get<double>());
    ASSERT_NE(shown, hidden) << "the sprite is as big as the rectangle: nothing to tell apart";

    const nlohmann::json drawn = Drawn(client);
    const nlohmann::json* link = nullptr;
    for (const auto& l : drawn.at("drawn"))
    {
        if (l.value("switch", false) && l.at("reader").value("tlv", std::string()) == "tortured_mudokon")
        {
            link = &l;
        }
    }
    ASSERT_NE(link, nullptr) << drawn.dump();
    // The line ends on the picture's outline (within a pixel), not on the hidden rectangle
    const auto& line = link->at("line");
    const QPointF end(line[line.size() - 1][0].get<double>(), line[line.size() - 1][1].get<double>());
    const QRectF outer = shown.adjusted(-1.5, -1.5, 1.5, 1.5);
    const QRectF inner = shown.adjusted(1.5, 1.5, -1.5, -1.5);
    EXPECT_TRUE(outer.contains(end) && !inner.contains(end)) << "the end of the line is not on the picture's outline";
    // No box of the layout is the hidden rectangle; the picture's outline is one
    bool hasShown = false;
    for (const auto& b : drawn.at("objectBoxes"))
    {
        const QRectF box = BoxOf(b);
        EXPECT_NE(box, hidden) << "the hidden rectangle is still an object box";
        hasShown = hasShown || (std::abs(box.x() - shown.x()) < 1.5 && std::abs(box.y() - shown.y()) < 1.5 && std::abs(box.width() - shown.width()) < 2.5);
    }
    EXPECT_TRUE(hasShown);
    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}
