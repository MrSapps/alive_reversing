# Data driven levels: what the engine used to ask the level, and where it reads it now

Work from `LEVEL_LOGIC_AUDIT.md` (findings R4 to R8, W2, T5). Pattern: `THEMES.md`. Branch `editor-work-data`, started at `2f24f5695`.

Rule kept all through: the game on the original levels must not change; every value the engine used to take from a compiled
per-level table is now a key in the converted data, written by the converter from that table (the only code that reads
the tables) and, for data converted before, added in memory when it is loaded (the same code: `data_conversion/PathMeta.cpp`).

Path json version 32 (`DataVersions::kPathVersion`, `kPathJsonVersion`): older converted data is converted again by the
game on its next start (as with every earlier bump); an older path file that is loaded by a mod or the editor is upgraded in memory by
`PathPlacement::UpgradeToCurrent` (which calls `PathMeta`).

## 0. Start here

**What is data now.** Everything below is read by the engine from the converted data (or a mod's copy of it, searched first); the converter writes it from the original games' compiled tables, which exist only in conversion code (`Source/relive_lib/data_conversion/`, `.../original_tables/`, `PathMeta`, `FmvList`, `PathAreaBoards`, `GameConfig`). Data converted before is upgraded in memory (base data directory only); a mod or the editor gets defaults and a log line, never an original's values.

| what | file (in `relive_data/<game>/`, or a mod's directory) | section |
| --- | --- | --- |
| movies and their flags | `fmvs.json` | 1 |
| throwable, camera grid, ender paths' music and Mudokon counts | `levels/<level>/<path>/path.json` `map` | 2, 3, 4 |
| level music, reverb, Mudokon counts, sound environment (music tables, overrides, industrial sounds, laugh, alarm volume), world rules (purple light, alarm flash) | `levels/<level>/level_info.json` | 4, 14 |
| the hidden status boards' area numbers | a camera's `zulag_number`, `muds_in_area` in `path.json` | 5 |
| the story: global switches, rules (arrival, while in, camera, door), start, menu and credits levels, entry greeting, level select, demos, movie select | `game_config.json` | 13 |
| the story Glukkons', the Lines wells', the AO portals' switches | `done_switch`, `once_switch`, `movie_switches` in `path.json` TLVs | 13.9 |
| progress saved with the game | a quicksave's `global_switch_states` (and the restart-path copy), by name | 13.2 |

The original tables that stay in conversion code are listed in section 6. Conversion hygiene (stale files, `-clean_legacy_conversion`, the audit of pended animations): 13.12 and section 9. The engine still reads two of the menus' own tables at run time: the debug cheats' movie list and AO's debug teleport check (`AliveLibA?/OriginalMenuTables.*`, section 13.10).

**What still asks which level it is, and who owns it.** Section 13.10 lists every site with file and line, by why: look (tints, gibs, colours: the tint/palette round), single-level object behaviour (the other agent's hacks), the AO restart counters, the menu/credits flow in object code, the ender folder mapping, the game enders. None of them is a story rule; the story is data.

**Found on the way, not fixed (details in section 9; scripts in `Source/Tools/editor/repro/`, see its README).**
* The start commit aborts when Abe takes a Lines well to a temple, and on the Board Room door with no movie (`ao_lines_well_to_temple_aborts_start_commit.txt`, `ao_board_room_door_null_movie_name.txt`): fixed here by reading movie flags by name.
* `hash_log` or any state save reads freed memory after an AO level-changing door (`ao_hash_log_use_after_free.txt`): `BaseAliveGameObjectPathTLV` outlives its path.
* Data converted before `d5de33166` cannot play a demo on the base: `prev_input_raw` was added to the save json without a version bump (section 9; fixed here by the bump).
* A second game in the same process keeps the AE story Glukkons' `visited_*` flags (`ae_new_game_keeps_visited.txt`); one-line fix in section 9, left for the user.
* Dying or restarting undoes the story flags set after the restart point, in both games, as designed (`ae_restart_path_undoes_flags.txt`): not a bug, written down because it is easy to mistake for one.
* AO: Abe at x 0 falling after a restart following `electrocute` (`ao_restart_abe_at_x0.txt`): unknown whether a real death does it.
* FIXED: a fresh conversion could not run a camera with an explosion set (`repro/ae_fresh_conversion_mines_path6_aborts.txt`, cause and the audit `Source/Tools/audit/check_pended_animations.py` in section 9).
* The audio dump (`-dump_audio`) differs run to run; pixels of a screen change with a movie in it are not repeatable (both in section 9, measured old against old as well).

**How it was proved.** Per-frame world hash, old tree against new (the start commit built with the same hooks), on scripts that drive each site; restore checks; the replay and bot ctests; unit tests (`relive_lib_tests`: 4 known failures, `BotVault.AToggleFootSwitch...` and three `BotFart.*`); mod demos on throwaway mods. Section 8, 13.8, 13.9 say for each site what was driven and what is only argued. The scripts of the proofs are in `build-data/proof/` (not in the repository); the ones that reproduce a finding are in `repro/`.

## 1. Movies (finding R7)

**What is true.** The user was half right. The TLV does hold the movie as a string (`"movie_1": "L1P3P2.DDV"`), and the game
did play that file. But before this work two compiled things stood in the way:

* `Path_Get_FMV_Record(level, name)` (`AliveLibAE/PathData.cpp`, `AliveLibAO/PathData.cpp`) looked the name up in the compiled movie
  list of the current level (AE: then of every level) and called `ALIVE_FATAL` if it was in none. A door, well, bird portal, level loader,
  Glukkon or hand stone that named a movie that is not one of the originals' ended the game. AO only looked in the current level's list.
* The list also held two flags the camera swapper reads: AE `flags == 1` and AO `flag2 == 1` ("put the display env"), and AO `flags != 0`
  ("stop the music while it plays").

**Where it lives now.** `fmvs.json` in each data directory (searched mod first, like every other file):

```json
{"version": 1, "fmvs": {"L1P3P2.DDV": {"put_disp_env": true, "stop_music": false}, "X.DDV": {"file": "Y.DDV", "stop_music": true}}}
```

* `put_disp_env`: what AE `flags == 1` / AO `flag2 == 1` was.
* `stop_music`: AO only (AE never stopped the music: the key is ignored there).
* `file`: optional, the movie file to play if it is not the name itself.
* A name that no `fmvs.json` lists is a plain movie: no flags, file looked for as named
  (`fmvs/<name>.webm`, then `fmvs/<name>`, then the working directory). A file that is not found is logged once with where it looked
  (`Movie "X" not found, skipped`) and skipped: the door still works. `ResourceManager::LookUpFmv`, `ResourceManager::FmvPath`.

Callers read it through `LookUpFmv` and no longer through `Path_Get_FMV_Record(level, name)` (deleted): `Map::FMV_Camera_Change` (both
games), AE `Abe` (hand stone), AE `Glukkon`, AO `Abe` (hand stone). `CameraSwapper` keeps its movie names as `std::string`.

**Converter.** `FmvList::Write` (`data_conversion/FmvList.cpp`) writes `fmvs.json` with the paths. AO has two movies whose flags differ
between two lists: `R1P18P1.DDV` and `R1P1P18.DDV` stop the music in the list `R6`/`R2` share (Rupture Farms return) and not in `R1`.
Nothing in a TLV could tell the two apart, so the converter gives the one that stops the music a name of its own,
`R1P18P1.DDV~STOP` (an entry of `fmvs.json` with `"file": "R1P18P1.DDV"`), in the TLVs of the levels that list it
(`FmvList::NameInTlv`, used by `ResolveFmvName_*`).

**Still compiled (and why).** The main menu's and the debug cheat's movie lists address a movie by `(level, index)`
(`AliveLibAE/MainMenu.cpp`, `AliveLibAE/DDCheat.cpp`, `AliveLibAO/MainMenu.cpp`): the lists are those menus' own data (audit P5, not done here), so
`Path_Get_FMV_Record(level, id)` and the compiled lists stay in the engine for them. Nothing reads them by name.

## 2. Throwable of a path (finding R5)

*Was:* `Path_Get_Bly_Record(level, path)->mOverlayId` indexed `gThrowableFromOverlayIdAE[252]` / `...AO[54]` (`BaseThrowable.cpp`),
read by `Make_Throwable`, `ThrowableArray::VScreenChanged` and the bot (`Bot/GameView.cpp`).

*Now:* `path.json` `map.throwable`: `"rock"`, `"meat"`, `"bone"`, `"grenade"` or `"none"` (`PathThrowable`, `PathInfoTypes.hpp`).
A game uses the ones it has (AO has no bone: it makes nothing). A name that is none of those is logged and means none.
`BinaryPath::Throwable()`; the map keeps `BaseMap::mThrowable` of the current path, set where `mOverlayId` is (see below).
The two tables are gone from the engine: `PathMeta::ThrowableForOverlayId` (conversion only) holds them as strings.

*`overlay_id` is not read at run time any more.* The audit and my first version said the Barracks metal doors read it: that was `AliveLibAE/Door.cpp`
and `AliveLibAO/Door.cpp`, which are dead files in no CMakeLists (the compiled door is `GameObjects/Door.cpp`, which never reads it; the Barracks metal doors are a door
theme). So `BaseMap::mOverlayId`, `GetOverlayId()` and `BinaryPath::OverlayId()` are gone. The key stays in `path.json` (the converter writes it, `Path_Door_Converter` uses it for the theme at conversion,
the editor's `Model::OverlayId` reads it and keeps it on save).

*Timing (same moment as before).* The old code set `mOverlayId` in `StartLoadCamera` (the start of a screen change) from the compiled record of the NEXT level and
path, and `ThrowableArray::VScreenChanged` compared the current with the next path's before that. The next level's paths are not loaded then, so
`ResourceManager::PeekThrowable(level, path)` reads that one path's `path.json` (cached per path; it applies the same default or upgrade the loader would) and
`BaseMap::NextThrowable()` uses it for another level, and the loaded path for the same level. `mThrowable` is set at the old place (`Map::StartLoadCamera`, both games), and the type
change test in `ThrowableArray` is again the real comparison (current against next).

## 3. Path geometry (finding R4)

*Was:* `mPath.Init(Path_Get_Bly_Record(level, path)->mPathData, ...)`: the camera grid (`mGridWidth`, `mGridHeight`) and the size
(`mTop`, `mBottom`, `mLeft`, `mRight`) from the compiled row `[level][path]` (`AliveLibAE/PathData.cpp`, `AliveLibAO/PathData.cpp`); a path with
no row had no grid (division by zero in `Path.cpp`).

*Now:* `path.json` `map.x_size`, `y_size` (cameras across and down: the editor already wrote them), `grid_width`, `grid_height` (a camera's
size in game units: AE 375 x 260 for most, AO 1024 x 480, others per path). `BinaryPath::Geometry()` builds the
`relive::PathData` the `Path` object always used (left and right 0, top `x_size * grid_width`, bottom `y_size * grid_height`). A file without the grid keys loads with the game's own camera size (AE 375 x 260, AO 1024 x 480) and a log note; one without `x_size`/`y_size` takes them from its cameras (as the editor does); a
grid of 0 or less stops the game with the path's name.

**Mods never get an original's values.** The original tables are consulted only for data that was converted from the originals: the loader passes `fromOriginalData` (the file is in the
base data directory, not the mod's) to `PathPlacement::UpgradeToCurrent` / `PathMeta::UpgradePathByFolderName` and `UpgradeLevelInfo`, and `ResourceManager::PeekThrowable` does the same. The editor
passes false (it cannot tell where a file is from). A mod's path with an original path's id and no keys gets the defaults and a log note, and a mod's `level_info.json` without the keys gets zero reverb, no music and no counts.

Abe's start (`mAbeStartXPos`, `mAbeStartYPos`, AE) is in the same table but only the level select cheat reads it (`MainMenu.cpp`), before any
path is loaded; it is not in the json (menus: audit P5).

## 4. Level metadata (findings R6, R8, W2)

`level_info.json` (beside `"paths"`):

```json
{"reverb": 16, "background_music": 8, "mudokons": {"total": 99, "good_ending": 50, "bad_ending": 75, "in_level": 0}, "paths": [...]}
```

* `reverb`, `background_music` (-1: none): `Map::ContinueLoadCamera` (both games) reads them from the path it loads (`BinaryPath::GetLevelInfo()`); the
  `Path_Get_Reverb`, `Path_Get_BackGroundMusicId` functions are deleted.
* `mudokons.total`, `good_ending`, `bad_ending`: the numbers `Path_GetTotalMuds`, `Path_GoodEndingMuds`, `Path_BadEndingMuds` returned
  (`AliveLibAE/PathDataExtensions.cpp`, `AliveLibAO/PathDataExtensions.cpp`: both files deleted with their `[level][99]` arrays). AE 300/150/255,
  AO 99/50/75 everywhere, as in the tables. Readers: both `GameEnderController`s, the AE pause menu, the AO status board.
* `mudokons.in_level` (AE): `Path_GetMudsInLevel` (the 15 entry table, which had nothing for the test level and the credits and was read past its end for them);
  read by the AE status board. Now 0 for those two.
* `Map::GetLevelInfo()` returns the current path's.

AE's ender levels share the folder, and `level_info.json`, of the level before them (`mudomo_vault` path 13, ...): their paths say their own level's music, reverb and
counts in their `path.json` `map` (`reverb`, `background_music`, `mudokons`), laid over the level's. The converter writes those keys for the ender paths only
(`PathMeta::RecordLevel`, the same rule the sound conversion already had).

## 5. Hidden status boards (decision 6)

**Form used: a camera property**, not a `zulag_area` TLV. `path.json` camera: `"zulag_number": N, "muds_in_area": M` (both or neither).
The 88 hidden `lcd_status_board`s of AE (of 187) are gone from the converted data; a status board is always shown, `hide_board` is removed from
`relive::Path_LCDStatusBoard`, its json, the editor's property list and `LCDStatusBoard` (`AliveLibAE/LCDStatusBoard.cpp` draws unconditionally).
`gZulagNumber` and `gMudokonsInArea` stay the globals they were (not new).

**Why the camera property can reproduce the board.** A board's constructor sets the two globals and nothing else reads them at that moment:
`Mudokon.cpp` (a death counts against `gSavedKilledMudsPerZulag[gZulagNumber]`), `QuikSave.cpp` (saves and restores them) and the visible boards' `VRender`.
A camera's objects are made in exactly one place (`Map::FinishLoadCamera`, `mPath.Loader(.., ConstructObject_0, eNone)`; the other `Loader` calls only
load resources, or AO lifts), once per screen change into it, as the board TLV was made again each time (`eClearTlvFlags_1`, `TLV_Reset` in its destructor).
`Map::FinishLoadCamera` now sets the camera's area right before that call. Differences from the board, all argued from the code and not by a run:
(1) the globals are set before the camera's other objects are made instead of when the board's TLV is reached; nothing made by a constructor reads them;
(2) a quick load: the board was made again when the camera loaded after the restore, as the camera property is, so both overwrite the saved globals with the
camera's, which are the ones that were saved.
(3) A camera with a shown board too: the shown board is made inside the loop and wins as before when it comes after the hidden one (and if it came before, the
hidden one would have won: no camera has that; the converter stops with an error if one does, `PathMeta::AreaBoardsToCameras`, and a unit test covers it).
No camera had two hidden boards.

**Converter.** The AE TLV converter turns a hidden board into a marker object (not written) and `PathMeta::AreaBoardsToCameras` takes it out of the camera's
objects and writes the two keys on the camera. The same function upgrades an older path file (`hide_board` keys) when it is loaded
(`PathPlacement::UpgradeToCurrent`, used by the game and the editor). AO's board has no such fields (`gZulagNumber` is AE only; AO's board draws
`Path_GetTotalMuds`, now `level_info.json`): nothing to do there; its `hide_board` key is dropped on upgrade.

**Engine.** `BinaryPath::CamEntry::mHasArea/mZulagNumber/mMudsInArea`; the editor's model keeps both keys through a load and save (`EditorCamera::mEngineKeys`,
a camera with only an area is kept).

## 6. Original-game tables kept for conversion

The compiled tables of the originals are needed for one reason only: the original data files do not contain these values. **They now live in conversion-only files and
no game code includes their headers.** The check: `grep -rl OriginalTables.hpp Source` lists only files under `relive_lib/data_conversion/` (the converter, `PathMeta`, `FmvList`, `AESaveConverter`, the two table files) and one test (`tests/DataDrivenTests.cpp`); no file under `AliveLibAE`, `AliveLibAO`, `relive` or the rest of `relive_lib` is in it.
This is about the two `*OriginalTables.hpp` headers. The small menu table headers `AliveLibAE/OriginalMenuTables.hpp` and `AliveLibAO/OriginalMenuTables.hpp` are runtime (the original menus' own data, see the table below), and `relive_lib/CMakeLists.txt` lists all of these files.
The game exe still links them (the game converts the original data at its first start, in the same exe), but only conversion code and the upgrade of older converted data call them.

| table | where it lives | who reads it | what replaced it at run time |
| --- | --- | --- | --- |
| camera grid rows `PathData`, level records `PathBlyRec` (overlay id), `PathRoot` (reverb, music id, sound blocks, BSQ names, CD names), collision roots, the roots `Path_Get_*` | `data_conversion/original_tables/AEOriginalTables.{cpp,hpp}`, `AOOriginalTables.{cpp,hpp}` (moved out of `AliveLibAE/PathData.cpp`, `AliveLibAO/PathData.cpp`) | `PathMeta` (writes the keys, upgrades older files), `data_conversion.cpp`, `AESaveConverter` (original saves), `relive_tlvs_conversion.hpp` (`GetPathData` for TLV conversion) | `path.json map.x_size, y_size, grid_width, grid_height, overlay_id`, `level_info.json reverb, background_music`, `sound_info` of the path |
| throwable by overlay id | `data_conversion/PathMeta.cpp` (as strings) | `PathMeta::WritePathKeys` | `path.json map.throwable` |
| Mudokon counts | `data_conversion/PathMeta.cpp` (`kAeMudsInLevel`, the constants) | `PathMeta::WriteLevelKeys` | `level_info.json mudokons` |
| movie lists with flags (`*_FmvInfo`) | in the two `OriginalTables.cpp` | `FmvList` (writes `fmvs.json`), `ResolveFmvName_*` (names in TLVs), `Path_GetAllFmvNames` (which movies are converted) | `fmvs.json`, the movie name in the TLV |
| hidden status board values | the original TLVs | the converter (`TLVConverter.hpp`, `PathAreaBoards::ToCameras`) | the camera's `zulag_number`, `muds_in_area` |
| level short codes (`"MI"`, `"\\MI.LVL;1"`) | `AliveLibAE/PathData.cpp`, `AliveLibAO/PathData.cpp` (what is left of them: a 17 / 16 row table) | `Path_Get_Lvl_Name`, `CdLvlName`, `Path_Format_CameraName` (save names, pause menu captions, demo file names, the conversion's folder names): decision 7, left alone | stays: decision 7 |
| SEQ table (`gSeqData`, AO's `g_SeqTable_4C9E70` in `AliveLibAO/Map.cpp`) | `AliveLibAE/PathData.cpp` | `Map`, `MusicController`, `Paramite`, the sound tools | stays: a table of the engine's SEQ ids (file, volume), not per level. The converted `sound_info` (`seq_files` of a path's theme) lists the files of a level's SEQs; `SND_Load_Seqs` already combines the two, and replacing the id table is a sound change not done here |
| menus' movie lists by (level, index) | `AliveLibAE/OriginalMenuTables.{cpp,hpp}`, `AliveLibAO/OriginalMenuTables.{cpp,hpp}` (names only, copied from the lists above) | the original menus: AE `MainMenu` movie select and backstory, AE `DDCheat` movie select, AO `MainMenu` movie select | stays: UI of the original games' menus. The AE debug cheat no longer changes the movie list's numbers (`Path_Get_FMV_Record(...)->mId--`) and no longer prints a frame count |
| the level select's Abe start (AE `mAbeStartXPos`, `mAbeStartYPos` of the 17 menu paths) | `AliveLibAE/OriginalMenuTables.cpp` (`kAbeStarts`) | AE `MainMenu` level select | stays: UI of the original menu (it puts Abe before the path is loaded, so it cannot read the path json) |

What changed for the code that read them:
* `AliveLibAE/PathData.{hpp,cpp}` and `AliveLibAO/PathData.{hpp,cpp}` are now the runtime part only: `LevelIds`, the level codes, `Path_Format_CameraName`, `CdLvlName`, `Path_Get_Lvl_Name`, and (AE) the SEQ table. The conversion accessors (`Path_Get_Bly_Record`, `Path_Get_FMV_Record(level, id)`, `Path_Get_PathRoot`, `GetCollisions`, `GetPathData`, ...) are declared in the `OriginalTables.hpp` headers.
* AO `DDCheat`'s teleport no longer checks that the path exists in the original tables (a path that is not there is reported by the loader).
* Removed from the engine in the earlier rounds: `Path_Get_FMV_Record(level, name)`, `Path_Get_Reverb`, `Path_Get_BackGroundMusicId`, `Path_GetMudsInLevel`, `Path_SetMudsInLevel`, `Path_GetTotalMuds`, `Path_GoodEndingMuds`, `Path_BadEndingMuds`, the throwable tables, `Map::GetOverlayId`.
* **Editor glue** (`editor_glue_dynamic_crt`): no original tables at all now. `PathPlacement::UpgradeToCurrent` takes the table upgrade as a function pointer (`OriginalUpgrade`) which the game's loader passes for the base data directory's files and the editor does not, so the editor links `PathPlacement.cpp` and `PathAreaBoards.cpp` (the hidden board migration, no tables) but not `PathData.cpp`, `PathMeta.cpp` or `FmvInfo.cpp`: checked on the linked `relive-editor` (`nm`: no `Path_Get_PathRoot`, `PathMeta::` or `Path_Get_Bly_Record`).

Runtime users of `AliveLibA?/PathData.hpp` that remain, and why: `MapWrapper.cpp` (the level numbers), `Map.cpp` of both games and `MusicController`, `Paramite` (the SEQ table, `LevelIds`), the menus and `DDCheat` (level codes, `LevelIds`, the menu tables above), `LCDScreen.hpp` of both games, AO `Path.hpp` and `SaveGame.hpp`
(`LevelIds`), the sound tool `relive_lib/Sound/SoundGold.cpp`.

## 7. What is left for the level enum to be removable

Removed here: R4, R5, R6, R7 (by name), R8 (mud tables), W2, T5, and the hidden-board part of the status boards. Still asking which level it is, from the audit
(every row's file:line is in `LEVEL_LOGIC_AUDIT.md`; this list is the audit minus what was done here):

* R1/R2/R3 (the compiled level list itself: `EReliveLevelIds`, `ToAE`/`ToAO`, `MapWrapper`, the level in saves and in every TLV `next_level`), R9, R10 (level codes: decision 7), R11 (the start screen is level menu, path 1, camera 25 / 10).
* Run time per-level rules not moved: the Barracks/FeeCo/Bonewerkz/Brewery object hacks of audit section O (Bonewerkz Slig, Fleech, Forest Temple balls, Elum, air
  explosions, AO gas timer, FeeCo doors, `WorkWheel` ender), per-level lighting tints, Stock Yards palettes, sound environment keys, story flags, the AE teleport `ToAE(n)`: decision 8, other agents.
* The menus: level select, movie select (`Path_Get_FMV_Record(level, id)`), demos (P5), pause menu level names (U1/U2), debug teleport names (D1), `sFlintLockFireData[14]` (O4).
* The SEQ tables per level (`gSeqData`, `g_SeqTable_4C9E70`) and the sound environment.
* The level-select Abe start (`mAbeStartXPos/Y`, AE).
* Whatever else the grep of the audit lists that has no row above.

## 8. Proof, mod demos, assumptions

All runs headless (`SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy`), under `systemd-run` with a 3 GB cap, on copies of the data
(`editor_game_data3/{ae,ao}_before`: converted by the start commit's engine, `{ae,ao}`: converted by this branch). Scripts and tools: `build-data/proof/` (not committed).
One build was used for the spawn dumps (`relive_m2`); items 3 to 6 and the proof tools were then added or extended (the `dump_state` fields, `give_throwables`, a log line
per level change); the tests and demos below ran on the later builds.

**Spawn dump** (`Source/Tools/placement_baseline/run_spawn_dump.py`, every camera of every path, `menu` and `credits` skipped as the tool does):

* AO: 12 levels, 3317 rows: every file byte identical to the start commit's.
* AE: 9 levels, 7737 rows (`compare_dump.py`): equal row by row except the 87 rows of the hidden status boards (read from the old data's path jsons: 88 hidden boards, one of them in a
  camera the dump cannot start in: `feeco_depot 8 1` fails to start in both engines, as do `feeco_depot 8 13` and `10 14`; `brewery 8 3` and `8 10` fail in the after run, and their levels' rows are equal
  to the before run's all the same). Before and after rows of everything else are identical on every field (a themed animation named `<theme>/<name>` in both).
  The before run of AE was killed once part way (SIGTERM, not by this work) and the levels it had not done were run again by themselves.

**Per frame world hash** (`hash_log full`, every object's part, the switches, the camera, the RNG), 341 frames, Abe running right, left, right from camera 1 of AE mines path 1 and AO
rupture farms path 15, start engine on the old data against this engine on the new data (`proof/cmp_hf.py`): AE 312003 lines and AO 200693 lines identical. Left out of the comparison:
the pointer dependent `raw` parts (different binaries), the `tlvs` aggregate and the listing of the removed boards' TLVs, and the end-of-list bit of the TLV before a removed board. The two hashes of a
frame are not equal as written (they hash a binary's pointers), so a line by line `cmp` of the logs does not hold: the parts do.
Not done: a script that kills or saves a Mudokon across a hidden board's camera (see 5).

**Hidden board areas.** `dump_state` now has `zulag_number` and `muds_in_area` (AE). `start` at every camera of the old data that had a status board (187): 185 equal the
last board's values in the old data, 1 (`brewery 4 5`) ends in the camera `13/10` by a transition and has that camera's (equal) values, 1 (`feeco_depot 8 1`) does not start in either engine.

**Movies.** Mod `movdemo`: the Feeco depot path 14 door has `"movie_1": "BRANDNEW.DDV"`, `"wipe_effect": "play_1_fmv"` and `fmvs/BRANDNEW.DDV` is a copy of `ASLIKEXP.DDV` under a name that is in no list: the log says
`FMV playback relive_data/mods/movdemo/fmvs/BRANDNEW.DDV: started ... finished` and Abe is in path 2 camera 8. Mod `movmissing` names `NOSUCHFILE.DDV`: the log has one
`Movie "NOSUCHFILE.DDV" not found, skipped. Searched:` with the places, and Abe is in path 2 camera 8. The start commit's engine on the same mod (on its own data) aborts with `ALIVE_FATAL`
(`FMV record ... not found`), confirming R7.

**Throwable.** Mod `thr_<t>`: mines path 1 `"throwable": "meat"|"bone"|"grenade"`. `give_throwables 3` then `hold throw 3`: the held throwable is an `eRock` in the unmodded game,
`eMeat`, `eBone`, `eGrenade` in the mods. The conversion is checked against the start commit's source tables (extracted from `git show HEAD:...BaseThrowable.cpp`) for all 117 AE and 74 AO converted paths: 0 mismatches
of `throwable` against the table of the path's `overlay_id`, and the `overlay_id` of every path equals the one the start commit's conversion wrote (0 differ, ender paths included).
Not done: a throw in the start engine compared with this one (the old engine has no `give_throwables`).

**Geometry.** Mod `sizedemo`: mines path 1 with `grid_width` 400, `grid_height` 300: camera 5 of the path is at world (1200, 1500) against (1125, 1300) in the game. A new path 50 (a copy of path 1 and its
camera files, listed in the mod's `level_info.json`, with a 300 x 200 grid), which has no row in the old table, loads and camera 5 is at (900, 1000). All 117 + 74 converted paths have their cameras inside `x_size` x `y_size`.

**Level metadata.** The log line `Level changed: reverb 32, background music 1, Mudokons 300 (in the level 75)` for the mines (the old tables' values: STSEQ 16/0, MISEQ 32/1, NESEQ 24/8 ...). Mod `musicdemo`:
`level_info.json` with `reverb 40`, `background_music 3`, `mudokons {total 20, in_level 7}`: the log says `reverb 40, background music 3, Mudokons 20 (in the level 7)`. Its camera 4 of mines path 1 has
`zulag_number 9`, `muds_in_area 77`: `dump_state` shows 9 and 77 against 1 and 31. A `-dump_audio` comparison was tried and does not work as a proof: the audio dump's length and content vary from run to run of the
same build (first differing sample 161408 of about 261000 between two runs of the same engine), so no byte for byte comparison of the sound was made.

**Follow-up proofs (the second round).**

* Level change timing (measured, per frame world hash, same comparison as above): AE `bonewerkz` path 4 camera 25, the door into `bonewerkz_ender` (a level change): 295737 lines identical over 367 frames,
  both engines end in `bonewerkz_ender 14 10`. AO `rupture_farms` path 15 camera 8, the door to path 16 (a path change within the level): 221983 lines identical, both end in 16/1. AO level changes
  by door could not be scripted: starting at the AO doors that change level crashes the quicksave of `start` (`GetPathTlvId` use after free) in the start commit's engine too. What Abe holds or throws
  across the change was not compared with the old engine (it has no `give_throwables`); in the new one `mThrowable` is set at the old place from the next path's file.
* Reverb, music and counts (measured): the log line of each level change, on the start commit's tree with that one line added (throwaway build) and on this one, `start` at the first camera
  of every level (9 AE, 12 AO): all 21 lines identical (`proof/lm_old.out`, `lm_new.out`), and the same for the ender door run above.
* Audio (measured, the cause not found): the dump is rendered one frame per game frame, so its length is the number of game frames run, which varies with how long the loads take (298410, 285180, 261660 sample frames for the same script).
  The sound starts at a different sample (161408, 185222, 187868) and, aligned on its first non-zero sample, two runs of the same new build differ after 45862 samples and an old and a new run after 41452;
  a shift of up to 3000 samples does not align the later part (the difference is as large as the signal). So it is content that varies, about a second after the music starts, in the old engine as well: not caused by this work.
  Sound engine code was not touched or investigated further.
* Restore (measured): `restore_check 120` on `mines 1 4` and `1 35` (former hidden-board cameras): OK in both engines; on `mines 11 22` it fails in both engines with the same TLV flag difference (pre-existing). After the checks `dump_state` has the
  camera's area (1/31, 1/31, 4/2: the old boards' values). A kill of a Mudokon was not scripted. A quicksave, a change into another area and a quickload was tried (`feeco_depot 14 2` through its door to `2 8`, areas 14/10 and 2/3), but `quickload` after a script's `start`s
  did not return to the saved camera (the last quicksave is the one `start` takes), so no quick load across two areas was compared; the frames of that run could not be compared either (the movie's timing differs). NOT exercised: Mudokon kill/save across areas,
  quick load across two areas. The values are argued as in 5.
* Final build spawn dumps (measured, `relive_m7`, the build after all changes except the later test-only ones): AO 3317 rows identical; AE 7737 rows identical but the 87 hidden-board rows, the same five cameras failing to start (`brewery 8 3`, `8 10`, `feeco_depot 8 1`, `8 13`, `10 14`).
  `menu` and `credits` cannot be started by the tool and are not covered.
* Old data dir (measured): the game on a copy converted by the start commit (`path_version 28`) reconverts at startup before anything runs (800+ `ConvertPath` log lines before the first automation line; `data_version.json` is 30 afterwards), and then plays a mod's movie.
  (A mod made from path files without `x_size`/`y_size` aborted in the first run, which led to the size being taken from the cameras.)

**Tests.** `relive_lib_tests`: 613 of 617 pass; the 4 failing are the known ones (`BotVault.AToggleFootSwitch...`, three `BotFart.*`). New: `tests/DataDrivenTests.cpp` (8 tests).
`ctest` on `build-data` configured with the AE and AO copies: `placement_rules_py`, `relive_help`, `automation_restart_path_slam_door`, `automation_restore`, `automation_determinism`, `bot_goto_ae`, `bot_goto_ao`,
`bot_replay`, `EditorAutomationTests` (105), `GridPlacementTests`, `EditorModelTests` (68, with the new `EngineDataOfAPathAndOfACameraSurvivesALoadAndSave`), `EditorRoundTripAE`, `EditorRoundTripAO`: all passed;
`relive_render_test` was not built (told not to) and shows as "Not Run". The round trip test of converted paths now erases `x_size`/`y_size` from both sides: the converter writes them.

**Assumptions and risks.**

* The movie flags per name: AO's two movies with different flags in two lists are separate entries (`~STOP`); a mod that names the plain one in Rupture Farms return will not stop the music there, as before.
* `fmvs.json` is written when the paths are converted (path version 30), found like any data file (a mod's wins); a data directory converted before has none until the game converts it again at its next start, which it does (the version changed).
  Until then a movie is plain (no flags): the camera swapper's two flags are off.
* `PeekThrowable` parses one path's json at the start of a change of level (a few tens of ms in Debug); not measured.
* A path with no `x_size`/`y_size` has 0 cameras in the game's eyes: the editor writes them.
* The hidden board as a camera property was argued, not run, for kills and quick loads across it (5).
* `ae_before` and `ao_before` data were reconverted twice by this branch's engine by mistake while comparing, and by the start engine again; the before dumps and the old path jsons used above were taken before that.
* The path json version is 30 for items 2 to 6 together: they were built and proven in one tree, so they are committed together (see the commit message), not as five series.

## 9. Found on the way, not fixed

Both are in the engine as it was at the start commit, and both were seen with that commit's own build too.

**The audio dump varies from run to run (`-dump_audio`).** The run-game notes say the WAV is rendered offline and locked to game time. Measured with `mines 1 1`, 240 frames, `SDL_AUDIO_DRIVER=dummy`:
* The length is one sound frame per game frame it renders: 298410, 285180 and 261660 sample frames in three runs of the same script and build in one session, and 299880 twice in a later pair (when no load took longer). So it follows how many game frames the script's `wait_frames` took.
* The first non-silent sample is not at the same place: 161408, 185222 and 187868 in the earlier runs, 198452 and 189632 in the later pair (6 frames apart).
* Yet `hash_log` of those two later runs is identical for every one of the 241 frames: the world is the same while the sound starts 6 frames apart. So what moves is not the game state: it follows the wall clock somewhere between the game and the mixer (the sound files are loaded on the worker threads, and the music is started when they are in).
* Aligned on the first non-silent sample, two runs of the same build differ after 45568 samples (about a second) in the later pair, 45862 in an earlier pair, and an old build against a new one after 41452. A shift of up to +-3000 samples does not make the later part equal (the difference is as large as the signal), so it is content, not delay.
* Not found: whether it is the music or the effects that differ (the dump is one mixed stream), whether the dummy driver matters (the offline render does not use the device: `SDLSoundSystem::RenderDumpFrame` calls `RenderAudio` directly), or which sound varies. One thing to try: dump the SEQ playback (the Libsnd port) and the SPU voice keys per frame beside the WAV and compare two runs.

**An engine bug for the user to decide on: objects keep an iterator to a TLV of a path that has been freed (`BaseAliveGameObjectPathTLV`), and anything that saves or hashes object state then reads freed memory.**
Not a harness problem: `FreePathResourceBlocks` (called from `StartLoadCamera` when the level changes) destroys the old paths and their TLVs (`BinaryPath::~BinaryPath`, `TlvList::~TlvList`, `Path_Door::~Path_Door`) while a live object's `BaseAliveGameObjectPathTLV` (a `TlvIterator`: a raw pointer into the old `TlvList`) still points at the TLV it stood at (the door Abe used). `BaseAliveGameObject::GetPathTlvId()` (`BaseAliveGameObject.cpp:445`, `return BaseAliveGameObjectPathTLV.GetTlv()->mId`), called by `BaseGameObject::SaveState`, reads it.
It is the same kind of fault as the one another agent found, an Abe death motion reading a freed TLV after a level change (the pointer outlives the path it points into).
* Minimal script (AO, the start commit's build and this one):
```
start board_room 6 1 565 231
hash_log hashes.txt full
wait_frames 40
hold up 10
wait_frames 60
```
* ASan: `heap-use-after-free ... READ of size 16 in BaseAliveGameObject::GetPathTlvId() (BaseAliveGameObject.cpp:445) <- BaseGameObject::SaveState (BaseGameObject.cpp:146) <- HashObject (StateHash.cpp:380) <- StateHash::Compute <- Automation::LogHash <- Automation::Update <- Engine::Game_Loop`; freed by `relive::Path_Door::~Path_Door <- TlvList::~TlvList <- BinaryPath::CamEntry::~CamEntry <- BinaryPath::~BinaryPath <- BaseMap::FreePathResourceBlocks (BaseMap.cpp:55) <- AO::Map::StartLoadCamera (AO/Map.cpp:392) <- GoTo_Camera`.
* The same script without `hash_log` runs and reaches `rupture_farms_return 11 4` (checked on the start commit's build).
* The hash saves the state of every object including the ones already marked dead; a quicksave skips the dead (`SaveToMemory_4C91A0`: `if (!pObj->GetDead())`). With the `quicksave` command run on every one of 150 frames across a door (AE: `bonewerkz` path 4 to `bonewerkz_ender`, a level change; AO: `rupture_farms` path 15 to 16, a path change) nothing crashed. So in those two doors a real quicksave did not hit it, a hash did.
* A quicksave CAN hit it: in AE, running `start` (which quicksaves) for many levels one after another in one script crashed in `Automation::Start -> DoQuicksave -> SaveState -> GetPathTlvId` (the objects of the level before were still alive with TLVs of the freed paths).
* Can the player quicksave in the frames of a door transition? The key (F5 AE, the pause menu's save AO) only sets `gQuicksave_SaveNextFrame`, and `PauseMenu::VUpdate` (AE and AO) does the save on the next frame, and the pause menu is an object that updates during a camera change; so in principle yes, in the frames between `FreePathResourceBlocks` and the old objects being destroyed. Whether such a frame exists for a live object (not a dead one) was not shown here by a keypress; only by the harness' `start` chain and the hash.
* Not fixed (the user decides). Two ways: clear (`Invalid()`) every object's TLV iterator when the paths are freed, or resolve the TLV by id (`GetPathTlvId` is already an id) instead of holding a pointer.

**Pixels and the phase of a transition are not repeatable when a movie is in it.** A door change with a movie (the Board Room's door to Rupture Farms return, wipe `unknown_8` with `R1P6P11.DDV`), 40 screenshots every 2 frames. Four runs of the start commit's own tree differ pairwise in 2, 23, 23, 22, 22 and 4 frames (two groups of runs, one screenshot of shift apart); runs of this tree differ in 21 (two runs) and 26, 27, 17 (three more). So the new tree does NOT vary more than the old one: my earlier "2 against 21" was two old runs that happened to be in the same group. Without a movie the transition is exact: a path change (Rupture Farms 15 to 16, 30 screenshots) and a level change (AE Bonewerkz to its ender, 40 screenshots) give 0 differing frames between three old runs, three new runs and old against new. What moves is the movie: it runs at its own pace on the wall clock (`Movie.cpp`: a modal that waits for the decoder and the audio), and the script's frames land on a different part of the camera swapper's work. A candidate cause in this change, the first-use parse of `fmvs.json`, was tested by reading it with the level (`PendPaths`) instead: the variance did not change (26, 27, 17), so that change was reverted.

**A second game in the same process keeps the AE story Glukkons' `visited_*` flags from the first (pre-existing, not fixed).** The three `gVisited*` globals were cleared only at process start and in a bad ending (`GameEnderController.cpp:166-168`), never when a new game begins; Abe's own trial flags were cleared because a new `Abe` is made. The global switches reproduce this exactly (measured with the old tree: `sf/ng_ae_*`: after `remove_abe` and a new `start` the trials are clear and the three `visited_*` are still set, in both builds). The one-line fix, if wanted: in the AE `Abe` constructor (`AliveLibAE/Abe.cpp`, next to the two `SwitchStates_Set(StorySwitch::Mudanchee()/Mudomo(), 0)` lines) clear `StorySwitch::VisitedBonewerkz()`, `VisitedBarracks()` and `VisitedFeecoEnder()` too. It would change a second game's FeeCo doors, so it is the user's call.

**The start commit aborts when Abe takes a Lines well to a temple (pre-existing, a player hits it; this tree does not).** `AO::Map::FMV_Camera_Change(ppBits, pMap, levelId)` is called with the NEXT level (`Map.cpp:616`, `mNextLevel`) and looks each movie name up in that level's compiled list (`AO::Path_Get_FMV_Record(levelId, name)`, `AliveLibAO/PathData.cpp:823`), which is an `ALIVE_FATAL` when the name is not in it. The converter names the Lines wells' movies `L1P2P1.DDV` (Paramonia) and `L1P1P2.DDV` (Scrabania) after the Lines list (`g_L1_Fmvs`, `PathData.cpp:589-590`: they are in no other list), so the lookup in the temple's list fails: measured with a log line added to the old tree, "FMV record 'L1P2P1.DDV' not found for lvl 3". Nothing of the automation is involved: the well is used as a player uses it (`start ... half` only places Abe on the wells' background floor), and the same code runs in normal play, so a player taking the Lines well to the temples reaches the abort in the start commit. (The same `ALIVE_FATAL` is what the Board Room door's null movie name reached before it, 14.7.) This tree reads the movie flags by name from `fmvs.json` (section 1), with no level in the lookup. For the proofs the old tree was given two throwaway patches (the lookup falls back to every list, a null name is the empty one) and a second `start` is not made while a camera swapper is still playing ("There can only be 1 active at a time" is the old tree's own fatal for that, an artefact of the script).
**AO: Abe at x 0 with a huge y after a restart (unknown, same in both builds).** After a death by the automation's `electrocute` (the normal death motion of the game, on a checkpoint that `RestoreCheckpoint` (`AliveLibAO/QuikSave.cpp`) restores, log line "Restart path: going back to the restart point" present) the dump shows Abe at x 0 and a y that grows every frame, also when a `quicksave` was taken on the ground first. The old tree does the same. Whether a real death does it I have not seen: nothing short of this command can kill Abe in a script, and the AE restart (pause menu) restores him correctly. Worth a look by whoever owns AO save/restore.

**FIXED here: a data directory converted from scratch could not run the Mines path 6 (any camera with an explosion set).** Cause: the themes commit `87d7f1adf` ("Themes: falling items", on `editor-work`, not in `bot-gstar-planner`: the base's `AnimConversionInfo` has `kNoTheme` for the rocks and crates and still writes `AE_FallingRock_Falling`) moved the converted falling items to `animations/falling_items/<Theme>/FallingItem_Falling` and made the objects ask for `FallingItem_Themed_Falling` with the theme's images, but `Factory::ExplosionSetAE` went on pending the old ids `AE_FallingRock_Falling`/`_Waiting` (and the crate's, for a Bonewerkz that has no explosion set). The converter logs "Didn't convert AE_FallingRock_Falling" for them; the pend of a file that is not there ends in `ResourceManager::FlushMissingResourceReports` `ALIVE_FATAL`. A directory converted by an older build still had the old files, so it ran, and the themed animations the explosion set's own falling items need were never pended by it (they were found only if a falling item TLV of the camera pended them). Fix at the pend: `ExplosionSetAE` pends the themed falling item of `Themes::DefaultTheme(eFallingItem)`, the theme `ExplosionSet.cpp` makes its rocks with. Proof, from scratch: both games' originals copied without `relive_data`, converted by the fixed binary (`editor_game_data3/fresh/ae`, `fresh/ao`, no legacy files): all 45 AE and 28 AO cameras that have an explosion set or a falling item, plus the first camera of every level, start with no missing-resource fatal (`sf/fi_ae.txt`, `fi_ao.txt`); the world hash over 300 frames of `mines 6 1`, `6 10`, `6 11` is identical to the build before, on the legacy-hidden data (270753, 280161 and 282190 lines). The audit that keeps this class out: `Source/Tools/audit/check_pended_animations.py --convert <relive> <AE originals> <AO originals> <work dir>` converts from scratch and checks every `AnimId` that game code passes to `PendAnimation` or `LoadAnimation` (608 requests) against the converted files by the name `AnimRecName` gives it; on the code before the fix it reports the four ids (`Factory.cpp:2648-2654`), after it 0 missing. It checks animations only: fonts, palettes, sounds and pages are not scanned.
**Files only in `ae_w`, and what they were (the 164 AE files, 455 AO files, against the from-scratch conversion).** All are legacy output of older converter versions that the converter does not delete when it moves a type to themes or a font to true colour: `animations/falling_items` (16: the old `AE_FallingRock_*`, `FallingCrate_*`), `foot_switches` (24), `lever` (20), `lifts` (24), `pull_ring_rope` (12), `ropes` (4), `slam_doors` (24), `trap_doors` (32) in AE; the same folders in AO (`lever` 60, `lifts` 60, `trap_doors` 48, `pull_ring_rope` 24, `falling_items` 16, ...); in AE root eight font files (`ledfont_*.pal`, `main_menu_font_*.pal` and `_mask.png`: the fonts are `.png` now); AO `animations/pages` `meat_sack_3*` against `menu_abe_speak_3*` (a page renamed); and AO's 221 `fmvs` files, which are movies converted on the first normal start, not by `-convert` (AE's 138 are written by `-convert`). Nothing the code asks for is among them except the one gap above (the audit passes on the from-scratch data): a gap that the legacy files hid is only the falling-rock pend. A directory should be converted again from the originals after a theme change, which `kAnimationVersion` bumps do not do for the old files.

**Data converted before commit `d5de33166` cannot play a demo (or load a converted save) on the base `bot-gstar-planner` (pre-existing, fixed on this branch by the save version bump).** That commit ("Bot that plays the games, exact save/restore and replay under it") added `prev_input_raw` to the save json (`AESaveSerialization.hpp:4089, 4180`, read with `j.at`) without raising `DataVersions::kSaveFileVersion`, so `ATTR*.SAV.json` converted earlier lack the key, are not converted again, and the engine ends in `nlohmann ... key 'prev_input_raw' not found` the first time a demo plays (`ae_before`, `repro/ae_attract_demo_from_the_menu_idle.txt` with the start commit's tree). `kSaveFileVersion` is 4 here (the global switches), which converts such data again.

## 10. Hidden boards, quick loads and kills: what was run in the third round

* `kill_mudokon` (new automation command: health 0 and taken away, so the destructor tallies it as the game does) and `dump_state` fields `killed_mudokons`, `rescued_mudokons`, `killed_per_zulag`. First measured on this build only; compared with the start commit's engine in 10b below. The first measurement: `mines 1 33` (area 1/31 from a former hidden board): after `kill_mudokon`, `killed_per_zulag[1]` is 1 and `killed_mudokons` is 1; running right into camera 34 keeps area 1/31 and the tally. (The start commit's engine had neither the command nor the fields at that time, so only the argument was available then: the tally is `gSavedKilledMudsPerZulag[gZulagNumber]++` in `Mudokon::~Mudokon`, and `gZulagNumber` was measured equal at 185 of the 187 board cameras (section 8).)
* `restore_check 200 up` (save, run 200 frames holding up, so the door is taken to another area, restore, check the restored world, run again and check it equals the first run) from `feeco_depot 14 2` (area 14/10) through the door to `2 8` (area 2/3): `OK` in the start commit's engine and in this one. This is a quick load across two areas; it does not print the areas in between. The `quicksave` + `quickload` commands could not be used for it: `quickload` after a door returned with the camera still in the second area in this build (`dump_state` showed `2 8`), and that was not looked into.
* A Mudokon saved (not killed) in such a camera was not scripted: it needs a bird portal.
* The throwable across a level change with a throwable picked up from a sack: not done (the sacks drop their rocks only to a character that jumps into them, and no compared old run was possible). With `give_throwables` on this build only: holding a bone in `bonewerkz` path 4 and going through the door to `bonewerkz_ender` path 14 (both `bone`) Abe had no throwable on the other side (`Mudokon_DunnoBegin` on a throw), whatever the door's `clear_throwables` says; not compared with the old engine.

## 11. Third round: proofs of the table split (measured, on the build `relive_m9`; each line says against what)

After the split (section 6): spawn dumps AO 3317 rows identical, AE 7737 rows identical except the 87 hidden-board rows (same five cameras fail to start); per-frame world hash AE mines 312003 lines, AO rupture_farms 200693 lines, AE `bonewerkz` door to the ender 295737 lines, AO path change 221983 lines: all identical to the start commit's runs; the reverb/music/Mudokon log line at the first camera of all 21 levels identical to the start commit's;
`relive_lib_tests` 614 pass (the 4 known failures); `ctest` 13 of 14 (`relive_render_test` not built); `relive-editor` has no original tables in it.
An earlier run of these checks in this round was on a binary that had not been relinked after the split (an include path error in a new file was missed by the build log); they were all repeated on the verified build (`nm` shows `MenuMovieName` in it).

### 10b. Old against new for the Mudokon tally (measured, both engines, third round)

The start commit's tree was rebuilt (throwaway, not committed) with the same `kill_mudokon` command and the same `dump_state` fields. Script: `start`, 40 frames, `kill_mudokon`, 10 frames, `quicksave`, `kill_mudokon`, 10 frames, `quickload`, 300 frames, `dump_state` at each step; path, camera, `zulag_number`, `muds_in_area`, `killed_mudokons`, `rescued_mudokons`, `killed_per_zulag` compared:

| area | steps a, b, c, d (start, first kill, second kill after the save, after the restore) |
| --- | --- |
| `mines 1 33`, area 1/31 from a former hidden board | all four equal; tally in zulag 1: 0, 1, 2, 1 |
| `barracks 10 5`, area 10/6 from a board that is shown | all four equal; tally in zulag 10: 0, 1, 2, 1 |
| `mines 4 27`, area 5/11, door to `4 26` (area 4/2) | all four equal, but the door stayed closed (a closed door with switch 0 does not open by `switch 0 1`), so **no crossing from one area to another was exercised with a kill**; there is no Mudokon in the cameras the open doors lead to |

The restore returns the tally of the save (1) in both engines. A rescue (bird portal) was not scripted.

### 10c. `quickload` after a door (found: the game, not the harness)
After a door, `quickload` came back in the second area because the game saves by itself there: `Abe::VUpdate` on touching a continue point sets `mDoQuicksave` (`Abe.cpp:2043`), and the next update runs `QuikSave::DoQuicksave` (`Abe.cpp:1154-1161`), which overwrites `gActiveQuicksaveData`. `feeco_depot` path 2 camera 8, where the door from path 14 leads, has a continue point right at the arrival (`continue_point` at 1175,1381). Seen in the run: after the restore Abe is at (1187, 1499), the point's place, not at the door in path 14. The harness' `quicksave` and `quickload` do what they say (`DoQuicksave` and `LoadActive`). So a script, and the bot, that relies on its own save must take a new one after a continue point is touched, or choose a door whose arrival has none. The bot (`Bot/Checkpoint.cpp`) saves for itself, and the game's own saves are the continue points.

### 10d. The three debug and menu changes of the table split, looked at again
* AE debug movie select (`DDCheat::Menu_Movies`): the old code wrapped to entry 1 when the record's `mId` was 0 or below, `Down` decremented that `mId` (editing the compiled table), `Up` played the movie, and the line showed the index, `mId` (a frame count) and the name. Now: it wraps when the entry has no name, `Up` plays, the line shows the index and the name. The `Down` edit and the frame count are gone: the edit changed a table entry only to make the entry wrap, and the frame count is conversion data (not in the menu tables). Acceptable for a developer tool; not restored.
* AO debug teleport: the check that the path exists in the original game is restored, with the same answer: `MenuPathExists` (`AliveLibAO/OriginalMenuTables.cpp`), a table of the paths of each level, and a unit test that it equals the original records (`TheAOMenuTablesAreTheOriginalTablesValues`).
* AE level select's Abe start: the same values as before, in `MenuAbeStart`; a unit test compares every one of the 15 paths against the original record (`TheAEMenuTablesAreTheOriginalTablesValues`).
* That test found a real error of the table split: the AE movie lists in `OriginalMenuTables.cpp` had been generated one entry short at the front and missed the unnamed entries, so the menu's movie numbers (the Backstory, the movie select) pointed at the next movie. Fixed and covered by the test; the commit `475339f57` has it.

## 12. Audit items a-d, fourth round: findings (survey of what in the compiled engine still asks which level)

Method: `grep` of `ToAE(`/`ToAO(`, of `mCurrentLevel ==`/`!=`, and of `field_18_level`/`field_24_currentLevelID` over `AliveLibAE`, `AliveLibAO`, `relive_lib` (without conversion, tests, tools, the dead `AliveLibAE/Door.cpp` and `AliveLibAO/Door.cpp`, the menus and `DDCheat`). Everything below is the full list of what is left; items marked OUT are tints, palettes, animation or object setup, which this round is told to stay out of.

### a. Arrays indexed by the level number
* `AliveLibAO/FlintLockFire.cpp:28` `sFlintLockFireData[14]`, read at 72, 90-96, 103, 144-159, 179-222, 240 (animation ids per level and `mIsFire`): OUT (animation and object setup). The only part that is not animation is `mIsFire` in the destructor (72): derive it from a member set in the constructor, which is the constructor; left for the single-level hacks round.
* `AliveLibAE/DDCheat.cpp:51` `sTeleportLevelNameTable[17]` and `AliveLibAO/DDCheat.cpp:43` `[16]`: indexed by the cheat's own counter, which the cheat bounds (`< eCredits_16` and `< 15u`): safe, they are the debug menus of the original games (decision 7 / P5).
* `AliveLibAO/PauseMenu.cpp:70` `gLevelNames_4CE1D4[20]` (save names) and the level codes `kLevelCodes[17|16]` (`PathData.cpp`): decision 7.
* The music tables `stru_55D1E0[17]`, `tension_55D2D0[17]`, `chase_55D314`, `possessed_55D358`, `slogTension_55D39C`, `slogChase_55D3E0`, `slogChaseTension_55D424`, `kPs1DefaultBeat[17]` (AE `MusicController.cpp`); `rec3s_4CD798[16]`, `array_1/2/3_stru_*` (AO): item b.
* Nothing else: the Mudokon tables, the throwable tables and the path rows are gone (rounds 1-3). `MapWrapper::ToAE`/`ToAO` abort on a level they do not know: that is the enum itself (R1), not done.
Result for a: no code change is left that this round may make; FlintLockFire waits for the round that is allowed into constructors.

### b. Sound and music keyed by level (to do: data in `level_info.json` `sound_environment`; proof by logging the requests)
* Music tables (above): `AliveLibAE/MusicController.cpp:701, 801, 808, 869-904` (`field_24_currentLevelID`, copied from `mMap.mCurrentLevel` at 603), `AliveLibAO/MusicController.cpp:749, 760, 969-996` (`field_18_level`, 407). Becomes: each table's row for the level, `"sound_environment": {"ambient": [[count, min, max] x3], "ambient_repeat": n, "beat": n, "records": {"tension": [seq, beat, ambient], ...}}`, copied into the controller when it sees the level change, as it copies the level now.
* AO special cases in `AliveLibAO/MusicController.cpp`: 706-720 (Abe on Elum: Lines 86/16, Forest 58/20, Desert 19/20, else none/20), 784 (intense chase in the Board Room 102/1), 819-824 and 850-855 (types 11 and 12: Forest Chase, Desert Escape). Becomes: `"overrides": {"abe_on_elum": {"seq": 86, "sync": 16}, ...}`, absent = the code's default branch.
* Industrial sounds, two sets that differ: machines (AE `FootSwitch.cpp:124`, `Lever.cpp:127-135` with the enders, `PullRingRope.cpp:145`, `relive_lib/GameObjects/TrapDoor.cpp:218-229` both games; AO `Lever.cpp:93`, `PullRingRope.cpp:121`) and footsteps/knockback (AE `Abe.cpp:275, 5457`, `Mudokon.cpp:6292, 6318`; AO `Abe.cpp:395, 6952`, `Mudokon.cpp:2239, 2261`, `Slig.cpp:3304`), plus the Rupture Farms door sound (`relive_lib/GameObjects/Door.cpp:355`). Becomes: `"sound_environment": {"industrial_machines": bool, "industrial_footsteps": bool, "door_alarm": bool}`; two flags because the sets are not the same (the enders are in one and not the other).
* `relive_lib/GameObjects/BackgroundMusic.cpp:21`: the music of "level none, path 1, camera 10" is not started (the AO menu's first screen): a `background_music: -1` of the menu level, as R6 says.
* Proof planned: a log line in the places that ask for a sound (`SND_SEQ_Play`, `SFX_Play*`, `Environment_SFX`, with id, volume, pitch) in both trees, scripted runs over several levels (a lever, a trap door, steps, a chase), the logs compared. Needs a user decision? No: the sets are reproduced exactly.

### c. World rules keyed by level
* `AliveLibAE/Map.cpp:504`, `AliveLibAO/Map.cpp:655`: no purple light effect when leaving the Board Room: `"world_rules": {"purple_light": false}` (level_info).
* `relive_lib/GameObjects/Alarm.cpp:49`: no red screen flash in the Stock Yards: `"alarm_flash": false`.
* AO `Abe.cpp:448`, `Mudokon.cpp` (RFReturn / BoardRoom), `HoistRocksEffect.cpp:21,143-180` (Rupture Farms and return: the falling rocks), `ParticleBurst.cpp:185`, `Dove.cpp:88,139`, `Gibs.cpp:223`, `Mine.cpp:92`, `Factory.cpp:371,469,491,729,755,1173` (Stock Yards), `RockSack.cpp:67`, `Rock.cpp:48`, `Factory.cpp:628` (Forest, Desert), `Factory.cpp:2493, 2660`: effects and object setup of single levels: OUT (placement, palettes, animation) except `HoistRocksEffect`, which is an effect object; these are the "single-level hacks" the other round does.
* Needs the user: which of these should be a level flag a mod can set and which should become a TLV property of the object (`FallingItem` primary item, `Mine` in the Stock Yards): a design choice, not a data move.

### d. Progression and story keyed by level
* `AliveLibAE/Abe.cpp:1289` (`mNextLevel == eMines`: the first game start), `1318-1331, 7023-7030` (Necrum and the vault enders: what the level change does to Abe), `5850` (a well to Feeco), `9036` (the Brewery ender), `2050` (the mine car only in the Mines), `1122` (Necrum); AO `Abe.cpp:947-963` (the Shrykull from the big face in Lines), `2373-2425` (continue points, the Rupture Farms return), `6479`, `7342-7358` (the hand stone's levels), `9165`; `GameEnderController` (both), `CheatController.cpp:170`, `Map.cpp` (AE 546-564, AO 719-721: the credits and the menu as the next level), `Engine.cpp:1050-1062` (the start screen), the menus' tables. Becomes: `game_config.json` in the data directory: `start`, `menu_level`, `credits_level`, `ending_levels`, `level_select`, `demos`.
* Needs the user: these are story rules (what happens in the Necrum, which level is the credits): which are a mod's to define and what a new level order should do is a design decision. Listed, not decided.

a needed no code. b and c are done (section 14). d is a design only (section 13).

## 13. Story progress as switches (d): level switches and global switches

The first design (a flag store) is dropped: the game already has the mechanism, the switch ids. "Beat X to unlock Y; Z needs X and A" is what a level designer does with switch ids inside a path; story progress is the same across levels. The first flag-store version was written, measured equal to the old tree, and is kept only as a patch outside the repository (`build-data/proof/d1_flagstore.patch`).

### 13.1 What the switches were (code facts)
* `gSwitchStates` (`relive_lib/SwitchStates.hpp`): 256 `s8`. `Get(0)` is 0 and `Get(1)` is 1 always. Ops: set, clear, toggle, increment, decrement.
* Lifetime. AE clears ids 2..255 when the LEVEL changes, not on a path or camera change and not when a quick load forces a reload (`AliveLibAE/Map.cpp:261-263`). AO clears ids 0..235 on a level change (`AliveLibAO/Map.cpp:423-426`), so AO's 236..255 survive one. The engine clears all at start and every `Abe` constructor calls `Engine::Init_GameStates` (`AliveLibAE/Abe.cpp:452`, `AliveLibAO/Abe.cpp:561`), which clears 0..255 (`Engine.cpp:282`). That quirk (AE 0 and 1 fixed, AO's 236..255 surviving) stays as it is.
* Saving. The quicksave holds `mSwitchStates` and `mRestartPathSwitchStates` (AE `QuikSave.cpp:1427`, `Abe.cpp:1156`; AO `QuikSave.cpp:160, 896`), put back by a load (AE `QuikSave.cpp:1354, 1405`, `PauseMenu.cpp:423`; AO `QuikSave.cpp:227, 929`).
* What already combines switches in a level: `Path_MultiSwitchController` (up to six inputs, all on, then sets an output; with a delay), `Path_WheelSyncer` (all on, 1 on and 2 off, 1 or 2 on, ...), `Path_TimerTrigger`, `Path_InvisibleSwitch`. A door's `switch_id` flips its start state (`Door.cpp:105-115`).

### 13.2 Two scopes, one number (BUILT in d1)
* **Level switches** are ids 0..255, exactly as before in both games.
* **Global switches** are never cleared by a level change and are saved. Global id `n` is stored as `256 + n` in the second array of the one `SwitchStates` object (`mGlobal[256]`); `SwitchStates::IsGlobal(id)`, `GlobalId(n)`, `GlobalIndex(id)` are the whole mapping, so an editor can show a field as "Level 12" or "Global 3" without knowing the encoding. `SwitchStates_Get/Set/Add/Do_Operation/ClearRange` take that one number, there is no second set of functions. An id that is neither (above 511) logs and reads 0; `SwitchStates::kNoSwitch` (a name no game declares) reads 0 and ignores writes without a log.
* **Global switches have names, not numbers.** `game_config.json` declares them as a list (`"global_switches": ["mudanchee_done", ...]`); the engine gives each the slot of its place in the list when the game starts (`SwitchStates_DeclareGlobals`, `Engine.cpp`) and code uses plain ids internally. A mod's own `game_config.json` (the first search path that has one) replaces the list; a mod without one gets the game's. Converted data from before the file gets the original game's list in memory (`GameConfig::OriginalText`, conversion code only); the converter writes the file next to `fmvs.json` (`data_conversion/GameConfig.{hpp,cpp}`, `FmvList::Write`'s neighbours).
* **Saves hold globals by name** (AE json: `global_switch_states` and `restart_path_global_switch_states`, objects name to value). Reordering or adding switches does not break a save; a name a save has that the game no longer declares is dropped with a log line; a declared name a save lacks is 0. `kSaveFileVersion` 3 to 4. A save from before has no such key: the story's switches are built from the fields it has (`UpgradeStorySwitches`: the world info's three `visited_*`, Abe's two trial flags found in the object state). The old fields keep being written from the switches, so an older engine reads a new save. AO's quicksaves are in memory only, there is nothing to upgrade.
* Hash and dumps: `StateHash` adds a `global_switches` part only while one is set (a run that sets none hashes as before); the automation's `dump_state` lists `story_flags` (names, plus `healing`) and `global_switches`; `story_flag <name> <0|1>` sets one by name; `remove_abe` removes Abe as the menu does.

### 13.3 The nine story flags (declared by the converter, in this order)
AE: `mudanchee_done`, `mudomo_done` (was Abe's saved members), `visited_bonewerkz`, `visited_barracks`, `visited_feeco_ender` (was `gVisited*` globals). AO: `paramonia_done`, `scrabania_done`, `shrykull_to_give`, `got_shrykull` (was Abe's saved members). `mHaveHealing` is an ability Abe holds (like `mHaveShrykull`), not progress: it stays in Abe's state. The engine sites that still ask are `StorySwitch::Mudanchee()` etc. (`SwitchStates.hpp`), resolved by name at game start; a game that does not declare one gets `kNoSwitch` and the site never fires (so a mod that declares `beat_a` at slot 0 cannot be mistaken for `mudanchee_done`).

CORRECTION of the earlier text: the `visited_*` globals ARE saved today: AE's quicksave world info holds `mVisitedBonewerkz/Barracks/FeecoEnder` (`QuikSave.hpp:24-26`; written `QuikSave.cpp:1586-1588`, read `1554-1556`, in the restart-path copy too; the original save converter carries them, `AESaveConverter.hpp:5168, 5198`). Moving them to switches changes no behaviour; the question to the user about saving them is closed.

### 13.4 When the global switches change wholesale, and what today's flags did (d1: each matched, measured on the old tree)
| moment | today | now | measured |
| --- | --- | --- | --- |
| process start | `gVisited*` false (static init), Abe members false (not constructed) | all zero (static init) | n/a |
| a new game from the menu (`MainMenu.cpp:1615, 1679, 1872` and `AliveLibAO/MainMenu.cpp:1674, 2933`, `Factory.cpp:1888` make `gAbe` when there is none) | a new `Abe` has his members false: the trials and the AO four are cleared. The `gVisited*` globals are NOT touched: they keep what the last game left (they are cleared only at process start and in a bad ending, `GameEnderController.cpp:166-168`) | the `Abe` constructors clear the trial and AO switches (`AliveLibAE/Abe.cpp` ctor, `AliveLibAO/Abe.cpp` ctor); the three `visited_*` are left, as today. `Engine::Init_GameStates` clears only 0..255, as before | script `ng_*`: flags set, `remove_abe` (as the menu and the credits do, `Abe.cpp:1331`), `start`: old and new both end with the trials/AO four cleared and the three `visited_*` set. **This is a pre-existing quirk: a second game in the same process keeps `visited_*` from the first.** Clearing them where a new game begins would be one line in the AE `Abe` constructor; it is not done, because the rule was to reproduce today exactly |
| while Abe is gone (menu, credits) | his members die with him | the switches stay until the next `Abe` constructor clears them; nothing reads them meanwhile | `ng_* B`: the old dump sees no flags (no Abe), the new one still lists them; no gameplay reads either |
| a level change | members and globals untouched | global switches untouched; 0..255 cleared as before | `sf/ae_*`, `sf/ao_*` hashes identical |
| quickload / load a save | `Abe::CreateFromSaveState` sets his members, `RestoreWorldInfo` sets `gVisited*` | the same calls set the switches (`CreateFromSaveState`, `RestoreWorldInfo`), and the saved global array replaces them after the camera objects (`QuikSave.cpp:1354`) | `sf/*`: flags after quickload equal; old save (no `global_switch_states`) loaded by the new build and a new save by the old build, both ways (AE `save_game`/`load_game`, `xs_*`) |
| dying, restart path | `Abe::CreateFromSaveState(mRestartPathAbeState)` and `RestoreWorldInfo(mRestartPathWorldInfo)`: the flags go back to the restart-path snapshot | `mRestartPathSwitchStates` (with the globals) is put back (`PauseMenu.cpp:423`) and the same two calls run | `rp_ae_*` (AE, the pause menu's Restart Path, driven as `restart_path_slam_door.txt` does): a "Restart path" log line shows the load ran (1 in each build), the flags set after the snapshot (`mudanchee_done`, `visited_bonewerkz`, healing) are gone after it in both. **Dying undoes "visited" and the trials past the last restart point, in both builds.** AO's restart path (`RestoreCheckpoint`) was not driven: argued |
| the automation `start` | does not construct a new `Abe` if one exists: flags stay | the same | `sf/ae_*` D lines |
| bad ending of the game ender | `gVisited*` cleared | the three switches cleared (`GameEnderController.cpp`, code, listed in 13.7) | argued, not run (the ending takes a full Brewery run to reach) |
| demo playback, attract mode | the demos play levels with the player's own `Abe`/menu objects; nothing in them touches the flags | nothing changed | argued: no site in the demo code reads or writes any of the nine |
Note: an earlier `death_*` script (a security orb on Abe) never reached the restart path (no log line): it proved nothing, `rp_ae_*` replaced it. The bad-ending clear stays argued: the ending takes a full Brewery run to reach.

### 13.5 The sites, rewritten (d2: built where marked)
Sites, rewritten as "sets switch N when ..." / "when switch N then ..." (names are the global names above):
| site | rewritten |
| --- | --- |
| BUILT: AE `Abe.cpp:1318-1325` (to Necrum from the two enders) | config rule `on_arrive {level necrum, from mudanchee_vault_ender}` sets `mudanchee_done` (and `mudomo_done` from the other) |
| BUILT: AE `Abe.cpp:1119-1128` (healing in Necrum with both done) | `on_arrive necrum when [mudanchee_done, mudomo_done]`: give healing, clear both |
| BUILT: AE `Glukkon.cpp:1617-1625` (visited by the story Glukkon) | Glukkon TLV `done_switch`: the name of a global switch (below), set by the converter by his type |
| AE `GameEnderController.cpp:166-168` | clears the three names (a field of the ender TLV, or the restart rule) |
| BUILT: AE `Abe.cpp:7015-7040` (Mudomo ender path 13 camera 14, Mudanchee ender path 11 camera 2 send Abe to Necrum path 3 camera 10 with REWARD.DDV when the other trial is done) | `on_camera {level mudomo_vault_ender, path 13, camera 14}` rule, `when [mudanchee_done]`, `go {necrum, 3, 10, REWARD.DDV, 2287, 800}`, and the same for the other. Not a door TLV: evaluated when Abe uses a door in that camera, as today |
| BUILT: AE `Door.cpp:196-260` (FeeCo doors 30000-30004) | `on_door {level feeco_depot, door_id}` rules that set the level switches 250, 251, 253, 254, 255 and the doors' start states from the three names, **evaluated where the door constructors ran, so the timing is today's exactly** (decided: not converter-inserted controllers, which would be a frame later; a mod author can still build those) |
| BUILT: AO `Abe.cpp:7342-7365` (wells into Lines) | express well TLV `once_switch`: a global name; first use sets it, a use when it is set is the local well |
| BUILT: AO `Abe.cpp:943-968` (Shrykull) | config rules: `on_arrive` lines `when [paramonia_done, scrabania_done]` sets `shrykull_to_give`; in Lines `when [shrykull_to_give] unless [got_shrykull]`: give shrykull, set `got_shrykull` |
| BUILT: AO `BirdPortal.cpp:693` (all-done movies) | portal TLV `movie_switch`: a name; the portal's path holds the `paramonia_done` AND `scrabania_done` as a controller, or the config rule sets a level switch |
| menu / credits / start / entry greeting / level select / demos | `game_config.json`: `start`, `menu_level`, `credits_level`, `entry_greeting`, `level_select`, `demos` |
Rules refer to global switches by name. A condition of several switches needs no new concept in a level (MultiSwitchController, WheelSyncer already AND); the config's `when [names]` is for the three effects no object can do: arrival, giving an ability, sending Abe to a camera.

**The switch id type of a TLV field (design; the three new fields use it from the start).** A TLV switch field is a number (a level switch, as always) or a string (a global switch name), resolved when the path loads: a small type `SwitchId` with its own json reader that accepts either and holds the resolved id (`kNoSwitch` plus a log line for a name no game declares). The three new fields (`done_switch`, `once_switch`, `movie_switch`) are built with it. Adopting it in the others is one mechanical step for later, after the first agent's merge: 66 of the 128 TLV structs in `relive_tlvs.hpp` have a switch field (106 fields), and `relive_tlvs_serialization.cpp` has 218 lines that read or write them; the step replaces each field's `s16/u16` with `SwitchId` and each line with the type's reader and writer, and the editor's model shows the field by its scope.

**Config tables, as an editor would show them** (columns): `global_switches`: one column, name (order = slot, not shown). `rules`: kind (`on_arrive`, `on_camera`), level, from (optional), path and camera (for `on_camera`), when (names), unless (names), sets (names), clears (names), effect (give ability: name; send Abe to: level, path, camera, movie, x, y). `start`: level, path, camera. `menu_level`, `credits_level`, `entry_greeting`: one level each. `level_select`, `demos`: rows of level, path, camera, movie.

### 13.6 A mod author's three-level chain, with global names
```json
// game_config.json in the mod
{"global_switches": ["beat_a", "beat_b"],
 "start": {"level": "a", "path": 1, "camera": 1},
 "rules": [{"on_arrive": {"level": "b", "from": "a"}, "sets": ["beat_a"]},
           {"on_arrive": {"level": "c", "from": "b"}, "sets": ["beat_b"]}]}
// level b path 1: a door to level c, open when both are beaten, by a controller that sees the global names
{"tlv_type": "multi_switch_controller", "input_switch_id_1": "beat_a", "input_switch_id_2": "beat_b", "output_switch_id": 20}
{"tlv_type": "door", "next_level": "c", "next_path": 1, "next_camera": 1, "start_state": "closed", "switch_id": 20}
```
(This needs the `SwitchId` type adopted by those two TLVs; until then a mod can use the three new fields, or `on_arrive` rules.) Nothing about a, b or c is in the engine; `beat_a` survives level changes and saves.

### 13.7 What does NOT fit, left as it is
The game ender's states and destinations (a state machine over cameras: fields of its TLV); AO Rupture Farms return restart counters (`gRestartRuptureFarmsSavedMuds/KilledMuds`, `Abe.cpp:2423, 6479`: counters, not switches); AE `Abe.cpp:5850, 2050`, `BaseAliveGameObject.cpp:724`, `Factory.cpp:2493, 2660`, `Map.cpp:721` and AO `Elum.cpp:3425-3429` (placement and object setup of single levels, the other round's); abilities (healing, Shrykull, invisibility) stay in Abe's state.

### 13.8 d1 proofs (measured, old tree = the start commit with the same hooks)
Scripts `build-data/proof/sf/`: per-frame world hash AE 179479 lines and AO 63571 lines identical with the `global_switches` part left out (`cmp_hf2.py`); story flags equal after set, quicksave, quickload and a second `start` in both games; restore checks 4 of 4 runs exit 0; old save into the new build and the new save into the old build, AE; new game after a finished game (13.4); death (weak). `relive_lib_tests`: 619 pass, the 4 known failures (`BotVault.AToggleFootSwitch...`, three `BotFart.*`); ctest (all but `relive_render_test`): 13 of 14, only `relive_lib_tests` failing, on those four. Not measured: a reconversion writing `game_config.json` (the file's text is what `GameConfig::OriginalText` gives, which a unit test and every run here exercise as the in-memory default), AO save file loading (AO's quicksaves are in memory), the bad-ending clear.

### 13.9 d2: what was built, how each site was proven, and the files
**The rules** (`game_config.json` version 2, the converter writes the original games' as `GameConfig::OriginalText`, 15 AE rules and 2 AO rules; the engine reads the first search path's file, a version 1 file of the base data is replaced in memory by the original's): kinds `on_arrive {level, from}`, `while_going_to {level}`, `while_in {level}`, `on_camera {level, path, camera}` (evaluated when Abe uses a door in the camera, as the original hack was), `on_door {level, door_id}` (evaluated where the door is made, so FeeCo's timing is today's exactly); fields `when`, `unless`, `sets`, `clears` (a string is a global switch, a number a level switch), `abilities [{name, ring_frames}]`, `go {level, path, camera, movie, x, y}`, `door "open"|"closed"`. Code: `relive_lib/StoryRules.{hpp,cpp}` (`StoryConfig`, held by `BaseMap::mStory`, parsed by `Engine` after the global switches are declared).
**The three TLV fields**, with the `SwitchId` type (`relive_lib/SwitchId.hpp`: a number or a global switch's name, kept as written, so the editor writes a name back as it read it; resolved where it is used): `Path_Glukkon::mDoneSwitch` (json `done_switch`), `Path_WellExpress::mOnceSwitch` (`once_switch`), `Path_BirdPortal::mMovieSwitches` (`movie_switches`, a list: all must be on, since the original needed two). Path version 31 to 32 (once, with `PathJsonVersion` 32). The converter writes them (`PathMeta::WriteStorySwitches`, run by `ConvertPath` and, for a path converted before, by `PathMeta::UpgradePath` in memory for the base data only, marked by the map's `story_switches`).
**Files (object code, minimal):** `AliveLibAE/Abe.cpp` (arrival, healing, vault-ender camera: three blocks replaced by rule calls), `AliveLibAE/Glukkon.cpp` (the three-way visited branch to one `done_switch` set), `AliveLibAO/Abe.cpp` (the Shrykull block to rule calls; the Lines wells block to the `once_switch`), `AliveLibAO/BirdPortal.cpp` and `relive_lib/GameObjects/IBirdPortal.hpp` (the movie switches), `relive_lib/GameObjects/Door.{cpp,hpp}` (`HandleFeeCoDepotSwitches` is `HandleStoryRules`). Others: `StoryRules.*`, `SwitchId.hpp`, `SwitchStates.cpp` (`SwitchId::Resolve`), `BaseMap.hpp`, `Engine.cpp`, `ResourceManager.{hpp,cpp}`, `data_conversion/{GameConfig.*, PathMeta.*, data_conversion.*, PathJsonVersion.hpp, relive_tlvs.hpp, relive_tlvs_serialization.cpp}`, editor `Model.cpp` (keeps `story_switches`).
**Proofs (measured, old = the start commit's tree with the same hooks; per-frame world hash with `cmp_hf3.py`, which leaves out the `global_switches` part, the hidden boards' objects and object indexes):**
| site | script | result |
| --- | --- | --- |
| trials set on arrival; healing in Necrum with both done | `g2_*`: `start mudanchee_vault_ender`, `start necrum` (flag set), `start mudomo_vault_ender`, `start necrum` (both done, healing, both cleared) | hash 66073 lines identical; flags equal at each step |
| the vault ender's forced return with REWARD.DDV | `g1_*`: Abe walks to the Mudanchee ender's door with `mudomo_done` set (30 frames right, up) | hash identical; both end in `necrum` 3 10 at 2287,800 with both trials done. Driven for the Mudanchee ender here, for the Mudomo ender in the next row |
| AO Shrykull | `g3_*`: paramonia set, then scrabania, `start monsaic_lines` | hash 20424 lines identical; `shrykull_to_give` and `got_shrykull` set in both |
| FeeCo doors and walls | `g4_*`: 7 flag combinations x the four cameras with the doors (path 2 cameras 3, 4, 9, 24) | hash 526526 lines identical; the walls' switches 250, 251, 253, 254, 255 are set in 593, 485, 377, 216 and 324 of the hashed frames |
| the story Glukkon's `done_switch` | `g5_*`: Abe next to the Barracks ender's Glukkon, switch 226 set, `hold chant` | hash 166307 lines identical; `visited_barracks` set in both |
| the Mudomo ender's forced return | `h13_*`: `start mudomo_vault_ender 13 14 2696 2480 half` (the doors there are on the background floor, so `half`), `mudanchee_done` set, `hold up` | hash 19963 lines identical; both end in `necrum` 3 10 at 2287,800 |
| AE restart path (pause menu) | `rp_ae_*` | see 13.4: "Restart path" log in both, flags back to the snapshot |
| AO restart path (`RestoreCheckpoint`, after a death) | `h12_*`: flags set after the start, `electrocute`, 900 frames | the "Restart path" log line appears once in each build; the flags are gone after it in both |
| AO Lines wells (`once_switch`) | `h14_*`, `h6_*`: `start monsaic_lines 6 5 <x> 316 half` (the wells are on the background floor), `switch 198 1`, `hold up` | The FIRST use is equal in the old tree (patched as section 9 says, because it aborts there) and this one: both go to `paramonia` 1 1 at x 2425.5 and set `paramonia_done`. The second use (the well is then the local one: Abe stays in Lines at 2498,320) and the Scrabania well were driven in this tree only: the old tree aborted at the next `start` of the script |
| AO portals (`movie_switches`) | `h23_*`, `repro/ao_portal_all_done_movies.txt`: `start paramonia_temple_escape 9 13 1500 250 half`, both flags set (and not), `hold chant 120` (the portal goes from state 1 to 6, active: `dump_objects` lists `portal_state` and `portal_type`), `hold right 8`, `hold hop 3` (Abe enters an AO portal by hopping into it, `VIntoBirdPortal`) | Driven, old and new: state 16 (Abe inside), then `monsaic_lines` 5 4 at 1578.2, 286.3. The movie lists the camera swapper is given (both builds log them at creation, `CameraSwapper movies:`): flags set `[PARSCAR.DDV] [L1P5C4.DDV] [ABEMORPH.DDV]`, flags not set `[PARSCAR.DDV] [L1P5C4.DDV] []`, identical in the start commit's tree and this one. The two sets ARE told apart and equal |
Reconversion: `ae_w` and `ao_w` were converted again by this build (`-convert`): `game_config.json` (version 2) and the path files with `done_switch` / `once_switch` / `movie_switches` and `story_switches` were written, `data_version.json` says path 32; every script above ran on that data. The old tree ran on `ae_before` / `ao_before`.
Unit tests: 621 pass and the 4 known failures; ctest 13 of 14 (all but `relive_render_test`, only `relive_lib_tests` failing on those four).

### 13.10 d3: start, menu, credits and the greeting from the config; the mod chain; what still asks which level it is
**Built.** `game_config.json` (now version 3; an older base-data file is replaced in memory by the original's, as before) has `start`, `menu_level`, `credits_level`, `entry_greeting` (AE: `mines`). `Engine::Run` opens the game where `start` says (the menu at camera 25/10 for the original games; a mod that names its first level skips the menu), read with `StoryConfig::ParseStart` before anything is declared. `Abe` (AE and AO) removes himself for the menu and the credits by `StoryConfig::IsMenuOrCredits`, and AE `Abe` greets in the level `IsEntryGreeting` names. `switch_names` is dropped: the names ARE the declared globals, nothing else needs a table. Not built: `level_select` and `demos` (the original menus read their own tables, `OriginalMenuTables`); the menu and the credits are still the two levels of the enum, the config only says which ones the flow treats so.
**Proof.** `st_*`: with no `start` in the script the game opens at the menu (1, 25 in AE; 1, 10 in AO) from the config of the reconverted/in-memory data; `gr_*`: Abe's greeting on entering the Mines (the "hello" sound lines of `RELIVE_MUSIC_LOG`) is identical old and new over two entries; the earlier hashes (`ae_new`, `g2`, `g3`, `g4`, `g5`) are identical again on this build. Unit test `TheGameConfigSaysWhereTheGameOpens...`.
**The menus' lists (d3, second part).** `game_config.json` (version 4) has `level_select` (15 rows in each game; AE's `abe_x`, `abe_y` are the list's position less the path's own start, which the menu used to work out with `MenuAbeStart` each time), `demos` (23 AE rows; the files `ATTR<demo_id>.SAV.json` and `PLAYBK<demo_id>.JOY.json`), `movie_select` (28 AE rows, 13 AO: name and the movie to play, empty for the credits) and `backstory_movie`. The menus (`AliveLibAE/MainMenu.cpp`, `AliveLibAO/MainMenu.cpp`) build their lists from them (`EnsureMenuLists`); the literal tables are in `GameConfig.cpp` (conversion code). `MenuMovieName` and `MenuAbeStart` are read by the conversion and by two debug cheats only (AE `DDCheat.cpp` movie select, AO `DDCheat.cpp` teleport check): they are the last run-time readers of `OriginalMenuTables`. Measured: every row (name, path, camera, demo id, Abe position) equals the old tree's compiled table (a script compared the old tree's source against the JSON the converter writes), and a unit test pins the first rows. Driven with real input (the intro movies are skipped with `hold confirm`, the cheat needs `run` held while each key is pressed new: `hold run 2`, `hold run+<key> 3`, `hold run 2`, ...; `repro/ae_cheat_level_select_entry6.txt`): the cheat opens the level select (camera 31), entry N is picked with N `down` and `confirm`, and the game starts there. Old tree against this one for entries 0, 1, 3, 6, 8, 10, 12 and 14: the same level, path, camera and Abe position (e.g. entry 6, the Mudanchee Vault Ender: 9, 4 at 1222, 299; entry 1: mines 6 10 at 2562, 1240). The attract-mode demo (the main menu left alone for 1500 frames, `repro/ae_attract_demo_from_the_menu_idle.txt`) starts the first demo (mines 8 6) and its 1501 hashed frames are identical between this branch before the merge and after; the old tree cannot play it from its own converted data (`ae_before` aborts reading a demo file: json key `prev_input_raw` missing), so the demo list is proved by the rows (equal to the old tables) and by that run, not by old against new. The code that reads the rows replaced a pointer to an array by a pointer to a vector, nothing else.
**The three-level mod chain, built and run (`chain_*`, `-mod=chain`, on `ae_w`).** A mod directory `chain` with `modinfo.json`, a `levels/barracks` copy whose path 11 camera 4 Glukkon has `"done_switch": "beat_c"` (made by `mkmod.py`), and this `game_config.json`:
```json
{"version": 3, "global_switches": ["beat_a", "beat_b", "beat_c"],
 "start": {"level": "mines", "path": 1, "camera": 4}, "menu_level": "menu", "credits_level": "credits",
 "rules": [
  {"on_arrive": {"level": "necrum", "from": "mines"}, "sets": ["beat_a"]},
  {"on_arrive": {"level": "mudomo_vault", "from": "necrum"}, "when": ["beat_a"], "sets": ["beat_b"]}]}
```
Measured: the game opens in the Mines with no `start` in the script; going to the Mudomo vault straight from the Mines sets nothing; Mines to Necrum sets `beat_a`; Necrum to the Mudomo vault with `beat_a` sets `beat_b`; chanting at the Barracks ender's Glukkon sets `beat_c` (his `done_switch`): all three are set at the end, and `story_flag mudanchee_done` fails with "no global switch is declared": the mod does not inherit the original's names or rules. Nothing of the original story ran in it.
**What still asks which level it is** (checked by search, `EReliveLevelIds::e<level>` in engine code outside conversion, tools and the bot), by why:
* *Look: tints, gibs, palettes, rings, colours by level (the tint/palette round is not mine):* the per-level tint tables of about 30 object files (`AliveLibAE/Abe.cpp:113`, `Mudokon.cpp:152`, `Glukkon.cpp:74`, `Slig.cpp:160`, `relive_lib/GameObjects/TrapDoor.cpp:16`, `Gibs.cpp:15, 38`, and the same table in `Lever`, `LiftPoint`, `FootSwitch`, `UXB`, `Scrab`, ... of both games); the Stock Yards' colours (`Factory.cpp:371, 469, 491, 729, 755, 1173`, `Dove.cpp:88, 139`, `Mine.cpp:92`, `ParticleBurst.cpp:185`, `Gibs.cpp:223`, AO `Rock.cpp:48`, `RockSack.cpp:67`); Rupture Farms' hoist rocks and falling items (AO `HoistRocksEffect.cpp:21, 143, 161, 180`, `FallingItem.cpp:46, 82, 200, 241`); the lift wheel's look (AE `LiftPoint.cpp:481-485, 572`); the Forest Temple's balls (AO `ZBall.cpp:90`, `RollingBall.cpp:111, 382`).
* *One level's object or placement behaviour (the other agent's single-level hacks):* AE `Abe.cpp:2042` (the mine car does not scream in the Mines), `5838` (a well to FeeCo path 1 camera 1), `9011` and `Mudokon.cpp:4926`, `WorkWheel.cpp:151` (the Brewery ender's wheel), `Slig.cpp:412` (Bonewerkz path 2 camera 5), `ExplosionSet.cpp:173`, `relive_lib/GameObjects/BaseAliveGameObject.cpp:724` (Necrum path 2), `Factory.cpp:2493, 2660`; AO `Elum.cpp:3425-3429`.
* *The original games' restart counters:* AO `Abe.cpp:2416, 6470, 9138`, `PauseMenu.cpp:241` (Rupture Farms return).
* *Game flow through the menu and the credits:* `Map.cpp` (AE 180, 560, 566; AO 357, 721-723: which levels keep what when the next level is the menu or the credits), the menu and credits cameras (`MainMenu.cpp`, `CreditsController.cpp`, `PauseMenu.cpp`, `GameEnderController.cpp`, `DemoPlayback.cpp` both games: they navigate the menu level's cameras by number), and the object checks "do not make this when the next level is the menu" (AE `FlyingSlig.cpp:451`, `Paramite.cpp:4974`, `CrawlingSlig.cpp:658`, `Glukkon.cpp:2772`, `Scrab.cpp:444`, `Slig.cpp:4467`, AO `Slig.cpp:310`, `relive_lib/GameObjects/ThrowableArray.cpp:54`): each could ask `StoryConfig::IsMenuOrCredits`, they are in object code and were left.
* *Where a level's files are:* `ResourceManager.cpp:115-123` (an ender level's path files live in the level it shares an LVL with), `BasePath.cpp:81`, `AliveLibAE/Path.cpp:18`.
* *The game enders:* `GameEnderController` both games (states and destinations, 13.7).
* *Dead files:* `AliveLibAE/Door.cpp` and `AliveLibAO/Door.cpp` are not in any CMake list; they still test levels and name the removed `gVisited*` globals. `relive_lib/GameObjects/Door.cpp` is the door that is built.

### 13.11 The merge of `editor-work` (0cd9ec3e5) into this branch, and what it was proved with
**Conflicts.** One textual conflict, `Source/Tools/editor/Source/Model.cpp` (the kept engine keys): resolved as `editor-work` has it (it keeps `reverb`, `background_music`, `mudokons`, `sound_environment`, `world_rules`; the camera grid keys left the list there) plus `story_switches`. Everything else merged by itself, including `Glukkon.cpp`, `BirdPortal.cpp` and `relive_lib/GameObjects/Door.cpp`: my edits are not in the constructors' placement code, which now lives in `relive_lib/ObjectInit/` (`DoorInit`, `GlukkonInit`): `Door::HandleStoryRules` is called from `Door`'s constructor after `DoorInit` as it was after the old placement, the Glukkon's `done_switch` is read where his brain sets the flag, the portal's `movie_switches` in `VGetMapChange`. No object code had to move.
**Proof, the merged tree (`relive_m28`, data converted from scratch by it: `ae_m`, `ao_m`) against my head before the merge (`relive_m27`, `ae_w`, `ao_w`).**
* Spawn dump, every level of both games: 24 of 25 level files byte identical at the first run; `ae_barracks.tsv` differed in 17 rows (4 rows of TLVs with no object, a boom machine and three shadow zones, status `gone`; 13 Mudokons `Mudokon_Idle` instead of `Mudokon_CrouchScrub`). CAUSE (found, not the merge): the dump tool runs a level in one process; in the first run on a fresh data directory the game converted the movies before the script began, the script's timeout clock (120 s by default, started with the process) ran out, the whole-level run failed and the tool fell back to one process per path, where the objects of the earlier cameras are not carried over (the `gone` rows are objects of an earlier camera of the same process). Run again on the same directory, the merged build's barracks dump is byte identical to the pre-merge one, twice (repeatable). The script clock now starts with its first command (`Automation::mClockStarted`).
* Per-frame world hash (cmp with the Abe save's stale-TLV field left out: the first agent's `start` now resets `BaseAliveGameObjectPathTLV`, the reference reads what the earlier path left): identical on `g1`, `g2`, `g3`, `g4` (FeeCo doors, 7 flag combinations), `g5` (the Glukkon), `h13` (the Mudomo ender); identical states on `h12` (AO restart), `h14` (the wells), `h23` (the portal) and on the three-level mod chain; and one camera in its own process for the first and last camera of the first and last path of every level (AE 18, AO 24 cameras): all identical.
* A conversion from scratch: `game_config.json` is written at version 4 (AE: 15 level-select rows, 23 demos, 28 movie-select rows, 15 rules; AO: 15, 13, 2 rules) and read (a changed `start` in it opened the game there).
* ctest, all but `relive_render_test` (17 tests): 16 pass, including `EditorAutomationTests`, `GridPlacementTests`, `EditorModelTests`, `EditorRoundTripAE`, `EditorRoundTripAO` (on the fresh data), `automation_start_option`, `automation_hide_and_restart`, `bot_*`. Only `relive_lib_tests` fails, on its 4 known bot tests (640 gtest tests in all, the rest pass). `EditorDisplayPlacementDump` failed at first for every lift and trap door (94 + 150 AE rows, 38 + 29 AO) and passes now: it is configuration. The test reads the themes' animation facts (the platform's bound) from the converted data NEXT to the original data directory, `<RELIVE_EDITOR_ORIGINAL_DATA>/../<game>/relive_data/<game>` (`tests/DisplayDumpTests.cpp:172`: the original path files have no themes, the animations are the converted ones), and I had pointed `RELIVE_EDITOR_ORIGINAL_DATA` at a directory with no converted data beside it, so every theme was unknown and the bound 0 (rule y 1500 where the dump has 1500 + 66). With `dcfg/original/{ae,ao}` and `dcfg/{ae,ao}` both the freshly converted data, and the merged build's own dump, all rules match all rows. The dump rows themselves equal the first agent's baseline for lifts (`LiftPoint 2087, 1566`).
**Found by this: a fresh conversion could not run a camera with an explosion set** (section 9: fixed, with the audit script). The merge proofs above ran on `ae_m`/`ao_m`, a fresh conversion with the legacy falling-rock files copied in, before the fix; the explosion-set cameras were rerun on a conversion from scratch without them.

### 13.12 Conversion hygiene: stale files, `-convert`, the AO warning, demos
**Stale converted files (`-clean_legacy_conversion`, default OFF).** A conversion never deletes what an older one wrote, so 164 AE and 455 AO files of earlier layouts stayed in `relive_data` and hid the falling-rock gap. `data_conversion/LegacyOutputs.{hpp,cpp}` removes exactly these, inside `relive_data/<game>` only, after a conversion that was not cancelled and BEFORE the sprite pages are made (a leftover's sheet would be on a page): (1) every regular file lying directly in `animations/<group>/` for `falling_items, foot_switches, lever, lifts, pull_ring_rope, ropes, slam_doors, trap_doors` (the themes moved all of a conversion's files into `<group>/<Theme>/`); (2) in the game's directory `ledfont_*.pal`, `main_menu_font_*.pal`, `main_menu_font_*_mask.png`, when the font's `.png` is there; (3) `animations/pages/meat_sack_3.png` and `_mask.png`, when `menu_abe_speak_3.png` is there; (4) `fmvs/X.DDV.webm`, when `X.webm` is there (the old encoder's name). Each removal is logged (`[conversion] removed ...`). A mod's directory, saves and settings are not in that tree and are never looked at; a file that does not match is never removed (the rule is a list of patterns, not "what this conversion did not write": `X.webm` of an earlier `-encode_webm` run, `_conversion_progress.json` and anything unknown stay). The exact lists for the legacy case as found in `ae_w` and `ao_w` are `Source/Tools/audit/legacy_outputs_ae.txt` (164) and `legacy_outputs_ao.txt` (342, plus the 2 of the page rename, which only match once the new page exists: 344 after a conversion). A recorded manifest was not built: some writers (the movie converters, `DDVAe`) do not go through `FileSystem`, and a stage that skips an unchanged output would make "in the old manifest, not rewritten" delete a valid file; the explicit list cannot. Proof, `-convert` of a copy of `ae_w`/`ao_w` with every version set to 1 and `-clean_legacy_conversion`, against `-convert` from scratch of the originals (same binary): AE: 164 removals, file list identical (6562 files), 0 files differ in bytes. AO: 342 removals, file list identical (4794 common) except 110 `fmvs/X.webm` and `_conversion_progress.json`, which an earlier `-encode_webm` run made and the rule leaves; 0 common files differ. Unit test `TheLegacyOutputsRuleFindsOnlyWhatOlderConversionsLeft`. Not enabled by default: your call after reading the list.
**`-convert` and the movies.** Not a gap between the games: `-convert` copies the movies (`fmvs/X.DDV`, 138 AE, 110 AO) in both and encodes them to webm only with `-encode_webm` (default off, slow); the 221 AO `fmvs` files that `ao_w` had beyond a fresh one are `X.DDV.webm` (legacy names), `X.webm` (an earlier encode run) and a progress file. Nothing is incomplete after a headless `-convert` (checked, correcting what I wrote before): on a conversion from scratch of either game the next normal start logs "Data is up to date, skip conversion" and repacks nothing (`ae_s2`, `ao_s2`: copies of from-scratch conversions, started once). The repack I saw at the first start of `ae_m`/`ao_m` had a cause of my own: I had copied legacy sheets into them after the conversion, and `PagesStale` compares `animations/pages/sources.txt` (the page size and the list of sheets the pages were made from) with the sheets that are there now, so any change of the sheet set makes the pages stale. Shown on purpose: two legacy files copied into a converted `ao` make the next start log "Sprite pages: stale, .../sources.txt is not what the sheets and the page size of 2048 say" and pack 652 animations again. `PagesStale` now logs which of its three tests (no pages, the manifest, a sheet newer than the oldest page) made the pages stale. The one real dependency on the machine is the page size: the game takes it from the GPU's biggest texture (`SpritePageSizeFor`), a headless `-convert` cannot know it and makes 2048; `-sprite_page_size=<n>` now says it (512 to 2048), and a start on a GPU that wants another size repacks once, as before.
**Reproducibility of a conversion.** Two from-scratch `-convert`s of the same originals with the same binary are identical in every byte: AE 6562 files, AO 4794 files, 0 differ (`ae_det1`/`ae_det2`, `ao_det1`/`ao_det2`, also against the earlier scratch run). The earlier byte differences between page images and `packed.json` came from the legacy sheets that were on the pages of the older trees and from a repack at a first start, not from the writer (the sheets are listed sorted, the packer takes them in that order; no change was needed).
**The AO "wasn't pended" warning, 1 against 2.** The extra `Rope_Themed` warning is in the merged tree, not in the data or my fix: on the same data the pre-merge build (`relive_m27`) gives 1, the merged build before my explosion-set fix (`relive_m28`) 2, after it 2; it is the second `start rupture_farms_return 7 5` of the script (the camera is visited again), a rope loaded without being pended. AE's 8 `Explosion_Stick` warnings are identical in both. A warning, not a fatal; the lift's or rope's pend of the merged `LiftInit`/`PlatformInit` is where to look (first agent).
**The audit and the other resource kinds.** `check_pended_animations.py` stays animations only: palettes, fonts, sounds, pages and cameras are not free-form names in factory code but ids of a fixed table (`PalId`, `FontType`, sound themes, level/path numbers) each with its own mapping to a file, and every camera start of the from-scratch runs above (73 cameras, no missing-resource fatal) loads them; a name table per kind would be the next step.
**Demos and `prev_input_raw`.** `ATTR*.SAV.json` converted by the current tree has the key (2 per file, `fresh/ae`); `ae_before` (converted before commit `d5de33166`, "Bot that plays the games, exact save/restore", which added it to the save json without bumping `kSaveFileVersion`) does not, and the start commit's engine aborts reading it. That is a pre-existing gap of the base (`d5de33166` is in `bot-gstar-planner`): data converted before it needs `kSaveFileVersion` raised, which this branch did (3 to 4, for the global switches), so such data is converted again. The replay ctests (`bot_replay`, `automation_*`) do not play a demo; a demo converted from scratch was played once (`dm3`, 1501 frames hashed, merged against pre-merge).

## 14. b and c, built (fourth round)

### 14.1 The data
`level_info.json` (and, for an AE ender level that shares the folder of the level before it, the ender path's `map`, which replaces the level's):
```json
"sound_environment": {
  "ambient": [[320, 103, 103], [1280, 102, 102], [-1, 101, 101]], "ambient_repeat": 1, "beat": 20,
  "records": {"tension": [seq, beat, ambient], "chase": [..], "possessed": [..], "slog_tension": [..], "slog_chase": [..], "slog_chase_tension": [..]},
  "overrides": {"abe_on_elum": [86, 16], "intense_chase": [102, 1], "type11": [69, 16], "type12": [70, 16]},
  "industrial_machines": true, "industrial_steps": true, "door_alarm": false, "laugh_variant": false},
"world_rules": {"purple_light": true, "alarm_flash": true}
```
* `ambient`: three rows (count, min, max), `ambient_repeat`, `beat` (AE): the ambient sequences and the default beat period. `records`: one row per music type (sequence, beat or beats to wait, ambient music on). `overrides` (AO): a music type that plays another sequence on this level; absent means the code's default branch. Both controllers copy the level's `sound_environment` into themselves at the moment they copy the level (`MusicController` AE `field_24_currentLevelID`, AO `field_18_level`), so what they play lags the map exactly as it did.
* `industrial_machines`: the metal clank of levers and trap doors (AE with the four ender levels; AO's Rupture Farms, Board Room and Rupture Farms return); AO pull rings too. `industrial_steps`: the metal footfalls, knockbacks and hits on the ground of Abe, Mudokons and Slig, and AE's foot switch and pull ring clank (the AE set has no enders). `door_alarm`: the Rupture Farms door sound (AO Rupture Farms and its return). `laugh_variant`: AO Abe's other laugh (Board Room, Rupture Farms return).
* `world_rules.purple_light`: false in the Board Room; `alarm_flash`: false in the two Stock Yards levels.
* `BaseMap::GetLevelInfo()` is now the info of the current level and path, taken in `ContinueLoadCamera` where `mCurrentLevel` and `mCurrentPath` become the current ones (`BaseMap::mCurrentLevelInfo`), so a flag changes at the moment the old `mCurrentLevel` test did.
* Converter: `data_conversion/original_tables/AEOriginalMusic.cpp`, `AOOriginalMusic.cpp` hold the tables moved out of the two `MusicController.cpp`; `PathMeta::WriteLevelKeys` writes the keys; `UpgradeLevelInfo` (and an ender path's upgrade) adds them to data converted before. Path version 31. Older data in a mod gets none (defaults: no music record, no flags, purple light and alarm flash on).
* The editor's model keeps `sound_environment` and `world_rules` of an ender path through a save (`Model.cpp`).

### 14.2 Files touched in object code (for the merge: each edit replaces the level test with a flag read, nothing else)
`AliveLibAE/{Abe.cpp (2 sites), FootSwitch.cpp, Lever.cpp, Mudokon.cpp (2), PullRingRope.cpp}`, `AliveLibAO/{Abe.cpp (3), Lever.cpp, Mudokon.cpp (2), PullRingRope.cpp, Slig.cpp}`, `relive_lib/GameObjects/{TrapDoor.cpp, Door.cpp (PlaySound), Alarm.cpp (constructor: the one test that hides the alarm's drawing)}`, `AliveLibA?/Map.cpp` (`mCurrentLevelInfo`, the purple light test), `AliveLibA?/MusicController.{cpp,hpp}`. Not touched: constructors' placement and animation code, tints, palettes.

### 14.3 Proof (all against the start commit's own tree, built with the same log lines)
The music and SFX requests are logged by the existing `RELIVE_MUSIC_LOG` (the controller's `MUSIC`, `FIND`, `VUPDATE`, `RAND`, `PLAY`, `STOP`, `SETVOL`, `SFXM`/`SFXS` with id, volume and pitch). Noise found and excluded: `KEYON` and `PITCH` lines (which SPU voice a note got) and `DBG` lines (they carry the music clock, which starts from the wall clock): two runs of the start commit's own tree differ in exactly those (136 lines in one script); nothing else varies.
* Music: 27 scripts (every AE level incl. all five ender levels and the Mines ender, every AO level incl. the Forest Chase and Desert Escape levels, the Board Room), each asking for every music type 0 to 13 / 16 for 150 frames: 144630 lines identical with `DBG` (data converted before: upgraded in memory) and 110317 without, on the freshly converted data too.
* Sound: 87 scripts (steps and runs in every level and ender, and a lever, a foot switch, a pull ring and a trap door where the level has one, AE 14 levels, AO 12) plus 15 (the AO doors of Rupture Farms, the Board Room and Rupture Farms return, speaking, AE speaking in 6 levels): 45024 + 7955 lines identical. The coverage of the branches is partial: the footfall branch fired in one of the AE logs; the lever, foot switch, pull ring and trap door scripts produce 4000 SFX lines in all, the door script the alarm door sound; the AE Mudokon steps and the AO laugh variant were not seen to fire (they are in the scripts' reach, the log did not show them).
* World hash: AE mines 312003 lines, AO rupture_farms 200693, the AE door to the Bonewerkz ender 295737, the AO path change 221983: identical to the start commit's. Spawn dumps on freshly converted data: AO 3317 rows identical; AE 7737 rows identical except the 87 hidden-board rows, the same five cameras failing to start.
* c, alarm: a hash over 120 frames in Stock Yards (an alarm made by an invisible switch: 55849 lines) and in Rupture Farms (90807 lines): identical, and the alarm existed in both. c, purple light: 40 screenshots over the Board Room's door change, old against new: 36 to 38 of the new run's frames are exactly among the old runs' frames; the others fall in the transition, whose phase moves between runs of the same tree (two runs of the old tree differ in 2 frames, two of the new in 21, by one screenshot of shift): not an exact proof.
* Tests: `relive_lib_tests` 617 pass (+4 known failures), `ctest` as before, `EditorRoundTripAE/AO` (the ender path's new keys had to be kept by the editor's model: found by that test).

### 14.4 Mod demos (throwaway mods on the data copy, headless)
* `snddemo` (AE mines): `sound_environment.records.tension[0]` 100 instead of the original: `music 4` plays `PLAY 126` instead of `PLAY 131` in the log; the flags `industrial_machines`/`industrial_steps` were set false in the same mod but their effect was not shown by a log (the mines lever script did not reach the clank).
* `worlddemo` (AO rupture farms): `world_rules.alarm_flash` false: with the alarm set off, the screen's mean red is 122 to 148 on the red frames of the game and 47.8 (no flash) in the mod, 153 thousand pixels differing in each of those frames.

### 14.5 Closing what was unproven in 14.3 (fifth round)
A new automation command, `take_damage <victim type> <damaging type>` (the nearest object of the first type is hit through its own `VTakeDamage` by a dummy object of the second), made the knockbacks scriptable; the start commit's tree got the same command (throwaway). 88 scripts, old against new, `KEYON`/`PITCH`/`DBG` left out as before: all identical (the first run had 3 diffs that were my script starting `mudanchee_vault` on an ender path with the base level's name: the data gives an ender path its own level's music, the old code went by the level enum; the game only enters those paths as the ender level; rerun with `mudanchee_vault_ender`, identical).
Branches that were seen to fire, in a level where the flag is true and in one where it is false, with the logged request (equal in old and new):
* `industrial_steps`, AE: Abe hit by a `eSecurityOrb` and a Mudokon hit by a `eScrab` (knock forward): the soft hit on the ground (`SFXM ... 80 -200`) is logged once in Mines, Barracks, FeeCo and Brewery and not in Necrum, Mudomo, Mudanchee or the Bonewerkz ender path. Mod: `snddemo` (Mines, `industrial_steps` false): 1 hit sound in the game, 0 in the mod.
* `door_alarm`: a closed door opened by its switch (`switch <id> 1`): the door effect SFX has volume 127 in Rupture Farms and Rupture Farms return, 90 in the Board Room and Lines.
* `laugh_variant`: Abe's laugh (`speak8`): sound 61 in the Board Room and Rupture Farms return, 60 in Rupture Farms and Lines.
Not seen to fire: AO's step branches (Abe, Mudokon, Slig knockbacks never reach frame 7 of their knockback in 120 frames, with four damaging types for Abe: the old tree shows the same), AE `Motion_46_Knockback` of a Mudokon (a Fleech hit), and `industrial_machines`: the levers, trap doors, pull rings and foot switches of the logs (all identical old and new) never showed a sound that differs by that flag (the SFX that exist only in the industrial levels also come from other things), so it has no mod demo.

### 14.6 Purple light: state, not pixels
The flag is `world_rules.purple_light`, false only in the Board Room (data checked), read where the old `!= eBoardRoom` was. A state proof was tried: `dump_objects` every 3 frames over a Board Room door change, old against new. The only Board Room door that makes the effect (`play_1_fmv`, path 6 camera 2) makes the START COMMIT'S tree abort with `std::logic_error: basic_string: construction from null` (a camera swapper made with a null movie name: this tree's `CameraSwapper` takes strings), so there is no old run to compare with; in the new tree the transition makes two `eParticle`s, a camera swapper and a movie. The Rupture Farms scripts did not cross their doors (no camera swapper in either tree). Not proven by state.

### 14.7 Risks of b and c: what was never exercised, and a crash of the start commit that this tree does not have
Code sites whose flag was never seen to change anything in any run, old or new:
* `industrial_machines`: `AliveLibAE/Lever.cpp` (the push of a lever: `IndustrialTrigger` sound), `relive_lib/GameObjects/TrapDoor.cpp` `InIndustrialLevel()` (trap door opening and closing sounds), `AliveLibAO/Lever.cpp`, `AliveLibAO/PullRingRope.cpp`. No mod demo for it.
* `industrial_steps` in AO: `AliveLibAO/Abe.cpp` (`Environment_SFX` knockback index, and the hit at frame 7 in `Motion_70_Knockback`), `AliveLibAO/Mudokon.cpp` (`Motion_46_FallLandDie` and `Motion_47_Knockback`), `AliveLibAO/Slig.cpp` (`Motion_35_Knockback`): the knockback animations did not reach the frame in 120 frames in a script. In AE: `Mudokon.cpp` `Motion_46_Knockback` (a Fleech hit) did not log the sound; `FootSwitch.cpp` and `PullRingRope.cpp` (AE) use the same flag and were not told apart in a log.
* `world_rules.purple_light` (both `Map.cpp`): proven by the data (false only in the Board Room) and by the one-to-one code replacement, not by a run: the only Board Room door that makes the effect aborts the start commit's tree.
That abort is a pre-existing crash of the start commit that this tree happens not to have: `AO::Map::FMV_Camera_Change` calls `AO::Path_Get_FMV_Record(level, "")` for the door's empty movie name, which returns null, and passes `nullptr` as the movie name to `CameraSwapper` and so to `Movie(const char_type*)`, whose `ResourceManager::FmvPath(const std::string&)` then makes a `std::string` from null: `terminate called after throwing an instance of 'std::logic_error' (basic_string: construction from null is not valid)`, reached from `start board_room 6 2 1590 330`, `switch 68 1`, `hold up 10`. This tree passes strings, so an empty name is "no movie".
