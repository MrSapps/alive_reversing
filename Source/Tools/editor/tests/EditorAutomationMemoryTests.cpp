// The one bounded store for every picture the editor shows: a big path scrolled end to end stays within the decoded budget, tabs that are left hold nothing decoded and get their pictures back,
// an edited picture that was not saved is never lost by eviction, and a save writes it.

#include "EditorAutomationTestHelpers.hpp"
#include <QDir>
#include <QImage>

using namespace AutomationTest;

namespace
{
    nlohmann::json Memory(AutomationClient& client, int budgetMb = -1)
    {
        nlohmann::json cmd = {{"cmd", "memory_report"}};
        if (budgetMb >= 0)
        {
            cmd["budget_mb"] = budgetMb;
        }
        const auto resp = client.Call(cmd);
        EXPECT_TRUE(resp.value("ok", false)) << resp.dump();
        return resp.at("result");
    }

    // A path of 6 x 4 cameras, each with a 640 x 480 picture (1.2 MiB decoded) next to the file
    bool MakeBigPath(const QString& dir, QString& pathFile)
    {
        QFile f(QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/switches/path.json"));
        if (!f.open(QIODevice::ReadOnly))
        {
            return false;
        }
        nlohmann::json j = nlohmann::json::parse(f.readAll().toStdString());
        j["map"]["x_size"] = 6;
        j["map"]["y_size"] = 4;
        nlohmann::json cameras = nlohmann::json::array();
        for (int i = 0; i < 24; ++i)
        {
            cameras.push_back({{"id", i + 1}, {"name", std::to_string(i + 1)}, {"x", i % 6}, {"y", i / 6}, {"map_objects", nlohmann::json::array()}});
            QImage image(640, 480, QImage::Format_RGB32);
            for (int y = 0; y < 480; ++y)
            {
                for (int x = 0; x < 640; ++x)
                {
                    image.setPixel(x, y, qRgb((x + i * 7) & 255, (y * 3 + i) & 255, (x ^ y) & 255));
                }
            }
            if (!image.save(dir + "/" + QString::number(i + 1) + ".png", "PNG"))
            {
                return false;
            }
        }
        j["map"]["cameras"] = cameras;
        pathFile = dir + "/path.json";
        QFile out(pathFile);
        return out.open(QIODevice::WriteOnly) && out.write(QByteArray::fromStdString(j.dump(4))) > 0;
    }

    void Settle(AutomationClient& client)
    {
        for (int i = 0; i < 6; ++i)
        {
            client.Call({{"cmd", "ping"}});
            QThread::msleep(40);
        }
    }
} // namespace

TEST(EditorMemory, ScrollingABigPathEndToEndStaysWithinTheDecodedBudgetAndTabsHoldNothingWhenLeft)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    QString bigPath;
    ASSERT_TRUE(MakeBigPath(dir.path(), bigPath));
    QDir().mkpath(dir.filePath("small"));
    const QString smallPath = dir.filePath("small/path.json");
    ASSERT_TRUE(QFile::copy(QStringLiteral(RELIVE_EDITOR_FIXTURES) + QStringLiteral("/switches/other/path.json"), smallPath));

    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", bigPath.toStdString()}}).value("ok", false));
    constexpr qint64 kBudget = 5 * 1024 * 1024;
    constexpr qint64 kPicture = 640 * 480 * 4;
    auto report = Memory(client, 5);
    EXPECT_EQ(report.at("records").get<int>(), 24) << "every camera's picture is known";
    EXPECT_LE(report.at("decodedBytes").get<qint64>(), kBudget + kPicture);

    // Scrolling over every camera: the ones in view are decoded (not before), the total never passes the budget by more than the picture being used
    const auto items = GetSceneItems(client);
    int scrolled = 0;
    qint64 most = 0;
    for (const auto& item : items)
    {
        if (item.value("kind", std::string()) != "camera")
        {
            continue;
        }
        client.Call({{"cmd", "center_view"}, {"x", item.at("sceneX").get<double>() + 184}, {"y", item.at("sceneY").get<double>() + 130}, {"scale", 1.0}, {"width", 700}, {"height", 500}});
        Settle(client);
        report = Memory(client);
        most = std::max<qint64>(most, report.at("decodedBytes").get<qint64>());
        EXPECT_LE(report.at("decodedBytes").get<qint64>(), kBudget + kPicture) << "over the budget at camera " << scrolled;
        ++scrolled;
    }
    EXPECT_EQ(scrolled, 24);
    EXPECT_GT(most, kPicture) << "the pictures in view were decoded";
    EXPECT_LT(report.at("decodedCount").get<int>(), 24) << "pictures that are not in view are dropped again";

    // Another tab on screen: the big path's tab holds nothing decoded; back on it, the pictures it shows return
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", smallPath.toStdString()}}).value("ok", false));
    Settle(client);
    report = Memory(client);
    EXPECT_EQ(report.at("decodedCount").get<int>(), 0) << "a background tab holds no decoded pictures";
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", bigPath.toStdString()}}).value("ok", false));
    Settle(client);
    report = Memory(client);
    EXPECT_GE(report.at("decodedCount").get<int>(), 1) << "the pictures came back";

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

TEST(EditorMemory, AnEditedPictureThatWasNotSavedSurvivesEvictionAndASaveWritesIt)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    QImage green(640, 240, QImage::Format_RGB32);
    green.fill(QColor(10, 200, 30));
    const QString greenFile = dir.filePath("green_source.png");
    ASSERT_TRUE(green.save(greenFile, "PNG"));

    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(CreateNewPath(client));
    ASSERT_TRUE(AddMapObject(client));
    // the camera at 0,0 gets its picture: an edit, not saved
    const auto set = client.Call({{"cmd", "set_camera_image"}, {"x", 0}, {"y", 0}, {"layer", "main"}, {"image_path", greenFile.toStdString()}});
    ASSERT_TRUE(set.value("ok", false));
    ASSERT_TRUE(set.at("result").value("ok", false));
    // a budget of nothing: every decoded picture is dropped; the edited one is kept in the backing file
    Memory(client, 0);
    Settle(client);
    const auto report = Memory(client);
    EXPECT_LE(report.at("decodedBytes").get<qint64>(), 640 * 240 * 4) << "within the budget but for the one picture being drawn";
    // the save writes the edited picture next to the path
    ASSERT_TRUE(client.Call({{"cmd", "save_path_as"}, {"path", dir.filePath("p.json").toStdString()}}).at("result").value("saved", false));
    const QImage saved(dir.filePath("0.png"));
    ASSERT_FALSE(saved.isNull()) << "the edited picture was not written";
    EXPECT_EQ(QColor(saved.pixel(100, 100)), QColor(10, 200, 30));

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}

// A modal that nothing answers must never hang an automated editor: the watchdog closes it and the command that opened it fails, naming the dialog.
TEST(EditorDialogs, AnUnansweredDialogMakesTheCommandFailWithinAFewSeconds)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    QString bigPath;
    ASSERT_TRUE(MakeBigPath(dir.path(), bigPath));
    QImage green(640, 240, QImage::Format_RGB32);
    green.fill(QColor(10, 200, 30));
    const QString greenFile = dir.filePath("green_source.png");
    ASSERT_TRUE(green.save(greenFile, "PNG"));

    EditorProcess editor;
    AutomationClient client;
    QString socketName;
    ASSERT_TRUE(LaunchEditorAndConnect(editor, client, socketName));
    ASSERT_TRUE(client.Call({{"cmd", "open_path"}, {"path", bigPath.toStdString()}}).value("ok", false));

    // Camera 1 already has its picture on disk: replacing it asks "overwrite?", and nobody answers
    QElapsedTimer timer;
    timer.start();
    const auto resp = client.Call({{"cmd", "set_camera_image"}, {"x", 0}, {"y", 0}, {"layer", "main"}, {"image_path", greenFile.toStdString()}});
    EXPECT_FALSE(resp.value("ok", true)) << resp.dump();
    EXPECT_NE(QString::fromStdString(resp.value("error", std::string())).indexOf("existing camera image"), -1) << resp.dump();
    EXPECT_LT(timer.elapsed(), 3000) << "the watchdog (1 s) did not close the dialog in time";
    // the editor is alive and answers
    EXPECT_TRUE(client.Call({{"cmd", "ping"}}).value("ok", false));
    // and the file was not overwritten (the unanswered box counts as No)
    EXPECT_EQ(QImage(dir.filePath("1.png")).size(), QSize(640, 480));

    StopEditor(editor);
    ASSERT_TRUE(editor.waitForFinished(5000));
}
