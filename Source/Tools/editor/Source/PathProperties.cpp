#include "PathProperties.hpp"
#include "EditorCamera.hpp"
#include "Model.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"

void VisitPathProperties(const Model& model, PathProperties& properties, IReflector& r)
{
    // Facts
    r.VisitReadOnly("Game", model.Game() == GameType::eAo ? "Abe's Oddysee" : "Abe's Exoddus");
    r.VisitReadOnly("Level", model.LevelName().empty() ? std::string("(not known: the file is not in a level's folder)") : model.LevelName());
    r.VisitReadOnly("Path id", std::to_string(model.GetPathId()));
    r.VisitReadOnly("Size in cameras", std::to_string(model.XSize()) + " x " + std::to_string(model.YSize()));
    // Properties
    r.Visit("Overlay id", properties.mOverlayId);
}

void VisitCameraProperties(EditorCamera& camera, IReflector& r)
{
    r.VisitReadOnly("Name", camera.mName.empty() ? std::string("(no picture)") : camera.mName);
    r.VisitReadOnly("Column", std::to_string(camera.mX));
    r.VisitReadOnly("Row", std::to_string(camera.mY));
    r.VisitReadOnly("Objects", std::to_string(camera.mMapObjects.size()));
    r.Visit("Id", camera.mId);
}
