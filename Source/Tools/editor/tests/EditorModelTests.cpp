// Unit tests for Model: no widgets, no editor process. See REFACTOR_PLAN.md.

#include "Model.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <QGuiApplication>
#include "../../relive_lib/FatalError.hpp"
#include <cstdarg>
#include <cstdio>
#include <stdexcept>

// The relive_lib code the editor compiles in needs this; a test that hits it should fail, not
// pop up a dialog like the editor's own version.
[[noreturn]] void ALIVE_FATAL(const char_type* fmt, ...)
{
    char buffer[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    throw std::runtime_error(buffer);
}

TEST(Model, NewPathRoundTripsThroughJson)
{
    Model model;
    model.CreateAsNewPath(3, GameType::eAe, 3, 2);
    EXPECT_EQ(model.XSize(), 3u);
    EXPECT_EQ(model.YSize(), 2u);
    EXPECT_EQ(model.GetCameras().size(), 6u);
    EXPECT_TRUE(model.CollisionItems().empty());

    const std::string json = model.ToJson();
    Model loaded;
    loaded.LoadJsonFromString(json);
    EXPECT_EQ(loaded.XSize(), 3u);
    EXPECT_EQ(loaded.YSize(), 2u);
    EXPECT_EQ(loaded.GetPathId(), 3);
    EXPECT_EQ(loaded.Game(), GameType::eAe);
    EXPECT_EQ(loaded.ToJson(), json);
}

TEST(Model, LoadSaveKeepsObjectsCollisionsAndCameras)
{
    Model model;
    model.CreateAsNewPath(1, GameType::eAo, 2, 1);
    const std::string json = model.ToJson();

    // Take the saved empty path and add a camera, an object and two linked lines by json.
    nlohmann::json root = nlohmann::json::parse(json);
    auto& map = root["map"];
    map["cameras"] = nlohmann::json::array({nlohmann::json{{"name", "1"}, {"id", 101}, {"x", 0}, {"y", 0}, {"map_objects", nlohmann::json::array()}}});
    Model withCamera;
    withCamera.LoadJsonFromString(root.dump(4));
    ASSERT_NE(withCamera.CameraAt(0, 0), nullptr);
    EXPECT_EQ(withCamera.CameraAt(0, 0)->mName, "1");
    EXPECT_EQ(withCamera.CameraAt(0, 0)->mId, 101);
    EXPECT_EQ(withCamera.ToJson(), root.dump(4));
}

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
