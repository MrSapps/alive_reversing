#include "PathProperties.hpp"
#include "EditorCamera.hpp"
#include "Model.hpp"
#include "../../relive_lib/PathInfoTypes.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"

void VisitPathProperties(const Model& model, PathProperties& properties, IReflector& r)
{
    // Facts
    r.VisitReadOnly("Game", model.Game() == GameType::eAo ? "Abe's Oddysee" : "Abe's Exoddus");
    r.VisitReadOnly("Level", model.LevelName().empty() ? std::string("(not known: the file is not in a level's folder)") : model.LevelName());
    r.VisitReadOnly("Path id", std::to_string(model.GetPathId()));
    r.VisitReadOnly("Size in cameras", std::to_string(model.XSize()) + " x " + std::to_string(model.YSize()));
    const LevelFacts& level = model.Level();
    if (level.mKnown)
    {
        r.VisitReadOnly("Level: reverb", std::to_string(level.mReverb));
        r.VisitReadOnly("Level: background music", level.mBackgroundMusic < 0 ? std::string("none") : std::to_string(level.mBackgroundMusic));
        r.VisitReadOnly("Level: Mudokons", std::to_string(level.mMudsTotal) + " (good ending " + std::to_string(level.mMudsGoodEnding) + ", bad ending " + std::to_string(level.mMudsBadEnding) + ")");
        r.Describe("Level: Mudokons", "From level_info.json: the level's Mudokons in all, and how many saved make the good ending and how many killed the bad one. Shared by every path of the level: not edited here");
    }
    if (properties.mGridWidth > 0 && properties.mGridHeight > 0)
    {
        r.VisitReadOnly("Camera size", std::to_string(properties.mGridWidth) + " x " + std::to_string(properties.mGridHeight));
        r.Describe("Camera size", "A camera's width and height in game units on this path (the converter writes it; the camera grid is not edited)");
    }
    // Properties
    r.VisitChoice("Throwable", properties.mThrowable, PathThrowableNames());
    r.Describe("Throwable", "What Abe finds to throw on this path: the throwable the game makes where a path has a throwable object (rock, meat, bone, grenade), or none");
    r.Visit("Overlay id", properties.mOverlayId);
    r.Describe("Overlay id", "The original level record's id this path was made from. Nothing in the game reads it now (the converter and the editor keep it); it stays a fact of where the path came from");
}

void VisitCameraProperties(EditorCamera& camera, IReflector& r)
{
    r.VisitReadOnly("Name", camera.mName.empty() ? std::string("(no picture)") : camera.mName);
    r.VisitReadOnly("Column", std::to_string(camera.mX));
    r.VisitReadOnly("Row", std::to_string(camera.mY));
    r.VisitReadOnly("Objects", std::to_string(camera.mMapObjects.size()));
    r.Visit("Id", camera.mId);
    r.Visit("Has Mudokon area", camera.mHasArea);
    r.Describe("Has Mudokon area", "Whether this camera belongs to a Mudokon area. The area replaces the hidden status boards: when the camera loads, its zulag number and Mudokon count are set (nothing is drawn)");
    r.Visit("Zulag number", camera.mZulagNumber);
    r.Describe("Zulag number", "Which zulag's tally the Mudokons rescued and killed in this camera count towards (the numbers the status boards show per zulag)");
    r.Visit("Mudokons in area", camera.mMudsInArea);
    r.Describe("Mudokons in area", "How many Mudokons the area has: what the status board of the camera counts the rescued against");
}
