#pragma once

#include "Placement.hpp"
#include "../Types.hpp"
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <vector>

// Placement applied to a whole path json: what the converter does while it writes a path, and what loading an older path does.
// Nothing here is in the game: the game spawns at the saved rectangle.
namespace PathPlacement
{
    // The path json version that has the placement written into it (see DataVersions::kPathVersion and PathJsonVersion.hpp).
    constexpr s32 kPlacedVersion = 22;

    struct Row final
    {
        std::string mTlvId;
        std::string mTlvType;
        Placement::Rect mOriginal;
        Placement::Rect mPlaced;
        bool mHasFloor = false;
        std::string mReason;
    };

    struct Report final
    {
        std::vector<Row> mRows;
    };

    // Runs the placement of every type that has a rule over the path, by the ORIGINAL rule (the old constructors') on each rectangle, writing the placed
    // rectangle back. The path json is as the converter writes it (top left and bottom right corners). Returns the number of objects whose rectangle changed.
    s32 PlaceOriginals(nlohmann::json& root, Report* pReport);

    // For an older path json: PlaceOriginals, then the version is the current one. Returns whether it upgraded (a path at the current version is left alone).
    bool UpgradeToCurrent(nlohmann::json& root, Report* pReport);

    // The types that have a rule (the editor places these when they are added or moved)
    bool HasRule(Placement::Game game, const std::string& tlvTypeName);
}
