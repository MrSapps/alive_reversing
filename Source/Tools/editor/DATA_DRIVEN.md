# Data driven levels: what the engine used to ask the level, and where it reads it now

Work from `LEVEL_LOGIC_AUDIT.md` (findings R4 to R8, W2, T5). Pattern: `THEMES.md`. Branch `editor-work-data`, started at `2f24f5695`.

Rule kept all through: the game on the original levels must not change; every value the engine used to take from a compiled
per-level table is now a key in the converted data, written by the converter from that table (the only code that reads
the tables) and, for data converted before, added in memory when it is loaded (the same code: `data_conversion/PathMeta.cpp`).

Path json version 30 (`DataVersions::kPathVersion`, `kPathJsonVersion`): older converted data is converted again by the
game on its next start (as with every earlier bump); an older path file that is loaded by a mod or the editor is upgraded in memory by
`PathPlacement::UpgradeToCurrent` (which calls `PathMeta`).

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

The compiled tables of the originals are needed for one reason only: the original data files do not contain these values. After this work:

| table | where it is | who reads it | what replaced it at run time |
| --- | --- | --- | --- |
| throwable by overlay id (`gThrowableFromOverlayIdAE[252]`, `...AO[54]`) | `data_conversion/PathMeta.cpp` (as strings) | `PathMeta::WritePathKeys` (converter, and the upgrade of older files) | `path.json map.throwable` |
| camera grid rows `PathData` (`[level][path]`) and overlay id (`PathBlyRec`) | `AliveLibAE/PathData.cpp`, `AliveLibAO/PathData.cpp` | `PathMeta` (converter, upgrade), `AESaveConverter` (original saves) | `path.json map.x_size, y_size, grid_width, grid_height, overlay_id` |
| reverb and music id (`PathRoot::mReverb`, `mBgMusicId`) | same | `PathMeta::WriteLevelKeys` | `level_info.json reverb, background_music` |
| Mudokon counts (`sMudExtData`, `sMudsInLevelCount`) | `PathMeta.cpp` (`kAeMudsInLevel` and the constants); the two `PathDataExtensions` files are deleted | `PathMeta::WriteLevelKeys` | `level_info.json mudokons` |
| movie lists (`*_FmvInfo`) and their flags | `PathData.cpp` of each game | `FmvList` (converter), `ResolveFmvName_*` (TLV conversion), `Path_GetAllFmvNames` (which movies are converted) | `fmvs.json`, the movie name in the TLV |
| hidden board values | the original TLVs | the converter | the camera's `zulag_number`, `muds_in_area` |

These are in `data_conversion/` (`PathMeta.*`, `FmvList.*`) or still in `PathData.cpp` of each game (the tables themselves were not moved: the files also hold
other tables, see below). Everything above that reads them is conversion; no game object, `Map`, `Path` or `MusicController` reads one of these values.

**What was done to make it checkable.** The runtime files that read these tables are gone or changed (`Map.cpp` of both games, `Path.cpp`, `QuikSave.cpp`,
`ThrowableArray.cpp`, `BaseThrowable.cpp`, the status boards, both `GameEnderController`s, the AE pause menu, `Abe`/`Glukkon` movie calls, `Bot/GameView.cpp`).
**Not done: moving the tables out of the two `PathData.cpp` files.** They hold the level roots (sound blocks, SEQ names, level codes, the menus' lists) in the same arrays as the conversion tables, and the runtime still reads those: splitting them is a separate piece of work. The editor's glue gets `PathMeta.cpp` and `FmvInfo.cpp`: `PathPlacement.cpp` (needed by the editor) calls `PathMeta`, which reads the tables in `PathData.cpp`; `FmvInfo.cpp` because `PathData.cpp` calls `CollectUniqueFmvNames`. The editor passes `fromOriginalData = false`, so it never uses a table at run time, but the link needs them. Not trimmed (the converter's functions that `PathPlacement.cpp` now calls); it already had `PathData.cpp`.
Include sites of `AliveLibAE/PathData.hpp` / `AliveLibAO/PathData.hpp` (grep `PathData.hpp`) at the end of this work:

* conversion: `relive_lib/data_conversion/{PathMeta.cpp, FmvList.cpp, fmv_converter.cpp, data_conversion.cpp, data_conversion.hpp, relive_tlvs_conversion.hpp, AESaveConverter.hpp}`;
  tests `relive_lib/tests/{DataDrivenTests.cpp, SoundGoldTests.cpp}`, `Tools/sound_gold/Main.cpp`, `relive_lib/Sound/SoundGold.cpp` (the sound tool).
* still in the engine (so NOT fully isolated; each says why): `relive_lib/MapWrapper.cpp` (level enum conversions); `AliveLibAE/Map.cpp`, `AliveLibAO/Map.cpp`
  (`gSeqData`, the SEQ tables, level codes); `AliveLibAE/MusicController.cpp`, `Paramite.cpp` (`gSeqData`: the SEQ table, a per level thing of the sound: audit S-findings, not done);
  `AliveLibAE/LCDScreen.hpp`, `AliveLibAO/LCDScreen.hpp` (both: the header uses the types it pulls in); (the include lines of `AE/{Bone, Meat, FootSwitch, LiftPoint, Path, QuikSave}.cpp` and `AO/{Meat, HintFly, LCDScreen}.cpp` were removed: they built without it); `AliveLibAE/MainMenu.*`, `DDCheat.cpp`, `AliveLibAO/MainMenu.cpp`, `DDCheat.cpp`
  (the cheat menus: `Path_Get_Bly_Record` for the Abe start of the level select (AE `mAbeStartXPos`), `Path_Get_FMV_Record(level, id)` for the movie select, `Path_Get_Lvl_Name`:
  audit P5/D1); `AliveLibAE/PauseMenu.cpp`, `AliveLibAO/PauseMenu.cpp` (`Path_Format_CameraName`, decision 7); `AliveLibAO/Path.hpp`, `SaveGame.hpp`.
* removed from the engine in this work: `Path_Get_FMV_Record(level, name)`, `Path_Get_Reverb`, `Path_Get_BackGroundMusicId`, `Path_GetMudsInLevel`, `Path_SetMudsInLevel`,
  `Path_GetTotalMuds`, `Path_GoodEndingMuds`, `Path_BadEndingMuds`, the two throwable tables, `Map::GetOverlayId` (now `BaseMap`, from the path's data).

Needed at run time for a reason other than conversion: the menus' movie/level lists (`Path_Get_FMV_Record(level, index)`, the Abe start of the level select),
the SEQ tables (`gSeqData`, AO `g_SeqTable_4C9E70`), the level short codes (decision 7).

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
