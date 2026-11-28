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
    constexpr s32 kPlacedVersion = 24;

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

    // The wells of a path whose picture is not drawn from their rectangle's top left (anim_id 0: an AE well, or an AO one whose picture was baked into its camera by
    // bake_ao_wells.py) are put on their floor like a door (see Placement::FloorRule::mWellOnFloor); a well's leaf position goes into its fields first, where the game
    // would have worked it out from the rectangle. Returns the number of wells changed. Safe to run again.
    s32 NormaliseBakedWells(nlohmann::json& root);

    // For an older path json: PlaceOriginals, then the version is the current one. Returns whether it upgraded (a path at the current version is left alone).
    bool UpgradeToCurrent(nlohmann::json& root, Report* pReport);

    // The types that have a rule (the editor places these when they are added or moved)
    bool HasRule(Placement::Game game, const std::string& tlvTypeName);
}
