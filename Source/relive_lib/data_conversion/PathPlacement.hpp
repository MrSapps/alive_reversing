#pragma once

#include "../ObjectInit/Placement.hpp"
#include "../Types.hpp"
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <vector>

// Placement applied to a whole path json: what the converter does while it writes a path, and what loading an older path does.
// Nothing here is in the game: the game spawns at the saved rectangle.
namespace PathPlacement
{
    // The path json version that has the placement written into it (see DataVersions::kPathVersion and PathJsonVersion.hpp).
    constexpr s32 kPlacedVersion = 25;

    // The original game's placement of an original rectangle by the type's rule: whether the game finds a floor for it (the shared ray: Placement::StandingOf) and, for a door or a well,
    // the cut to the one position that is the authoring fixes. The rectangle itself stays as authored. cameraLeft: the world x of the left of the camera the TLV belongs to (AO's grid snap is
    // relative to it); platforms: the trap doors and lifts of the path, which only count if they were made before the object (mOrderKey lower than objectKey) when asOriginalOrder;
    // cameraBottom: the world y the camera the TLV is in ends at, where a door's ray ends (0: the rule's length)
    Placement::Result PlaceOriginal(Placement::Game game, const Placement::FloorRule& rule, bool halfScale, const Placement::Rect& original, s32 cameraLeft, const std::vector<PathLine>& lines,
                                    const std::vector<Placement::Platform>& platforms = {}, const std::string& objectKey = std::string(), bool asOriginalOrder = true, s32 cameraBottom = 0);

    struct Row final
    {
        std::string mTlvId;
        std::string mTlvType;
        Placement::Rect mOriginal;
        Placement::Rect mPlaced;
        bool mHasFloor = false;
        std::string mReason;
        // The authoring fix that decided where it is (see the table in PathPlacement.cpp), and what is wrong with the row if anything
        std::string mFix;
        std::string mProblem;
    };

    struct Report final
    {
        std::vector<Row> mRows;
        // The rows that fail the report: an object that can be used from more than one position and is not in the authoring table, or a table entry the rule
        // does not agree with
        std::vector<std::string> mProblems;

        // One line per placed object: id, type, original and placed rectangles, whether a floor was found, the reason if not, the fix and the problem
        std::string ToTsv() const;
    };

    // Runs the placement of every type that has a rule over the path, by the ORIGINAL rule (the old constructors') on each rectangle, writing the placed
    // rectangle back. The path json is as the converter writes it (top left and bottom right corners). Returns the number of objects whose rectangle changed.
    s32 PlaceOriginals(nlohmann::json& root, Report* pReport);

    // For an older path json: PlaceOriginals, then the version is the current one; and every lift, trap door, slam door, foot switch, lever and pull ring rope that has no theme
    // is given the one the old code gave it in this level (levelName is the level's data folder, "mines"; with none the themes are left out: ThemeSelection.hpp). Returns whether
    // it upgraded (a path at the current version, with its themes, is left alone).
    // Fills in what a path converted from the original game lacks from the original tables (PathMeta::UpgradePathByFolderName); given only for the base data directory's own files, so a mod's
    // path or a file of unknown origin never gets another level's values. The editor passes none, so it does not link the tables.
    using OriginalUpgrade = bool (*)(nlohmann::json& root, const std::string& levelName);
    bool UpgradeToCurrent(nlohmann::json& root, Report* pReport, const std::string& levelName = std::string(), OriginalUpgrade fromOriginalData = nullptr);

    // The types that have a rule (the editor places these when they are added or moved)
    bool HasRule(Placement::Game game, const std::string& tlvTypeName);
}
