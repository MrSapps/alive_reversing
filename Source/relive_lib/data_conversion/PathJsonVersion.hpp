#pragma once

#include "../Types.hpp"

// Version of the editor's path json format (its "path_version" field).
// Increment when a breaking change to the json is made.
// 32: the story Glukkons have "done_switch", the AO wells to the temples "once_switch", AO bird portals "movie_switches": a number (a level switch) or the name of a global switch.
// 31: level_info.json and an ender path's map have "sound_environment" (the level's music tables).
// 30: the path's map has "grid_width", "grid_height", "x_size", "y_size", "throwable" (and an ender path's "reverb", "background_music", "mudokons"); a camera may have
// "zulag_number" and "muds_in_area" (AE: what a hidden status board said; no status board has "hide_board" any more).
// 29: AO's two movies the lists treat differently by level have a name of their own (see FmvList.hpp); a movie's behaviour is in fmvs.json.
// 28: falling items have a "theme" too.
// 27: lifts, trap doors, slam doors, foot switches, levers and pull ring ropes have a "theme" (see Themes.hpp); the doors always had.
// 26: the path's map has "overlay_id" (the level record's id: the Barracks doors' adjustment depends on it); a background_animation TLV may be on the well layers ("well", "well_half"): AO's baked wells (see Source/Tools/editor/WELL_BAKE_NOTES.md).
// 25: no original rectangle is rewritten (only one side of the four authoring-fix objects); the placement is the editor's: what the game will do with a rectangle as it is, and where an edited one goes.
// 24: a placed floor-standing thing keeps its rectangle as authored but for its bottom (dropped).
// 23: doors and wells are placed too (a door's rectangle is one grid position wide, its bottom on the floor; a well with a floor is one position; a well's
// leaf position is in its fields).
// 22: the placement is in the json (see PathPlacement.hpp); the same number as DataVersions::kPathVersion, as converted paths and the editor's share the format.
// 32: the story switches (see DATA_DRIVEN.md section 13).
// 33: the TLV fields of the single-level hacks (see DataVersions::kPathVersion 33).
// 34: more TLV fields of the single-level hacks, and the AO path map's "kills_elum" (see DataVersions::kPathVersion 34).
// 35: the level's "tints" and "palettes" (see DataVersions::kPathVersion 35).
// 36: the path's map has no "overlay_id" any more (the original's level record id was only an input of the conversion: its throwable is "throwable", its door theme the door's "theme"); an older file keeps it until the editor saves it, nothing reads it.
// 37: express wells' movies against both destinations, AO local wells' velocities (see DataVersions::kPathVersion 37).
// 38: a hidden AE status board is an object of its camera again, with "hide_board": true (see DataVersions::kPathVersion 38).
constexpr s32 kPathJsonVersion = 38;
