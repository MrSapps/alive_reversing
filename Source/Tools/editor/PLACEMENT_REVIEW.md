# Placement as level data: the review (Stage 8, final)

For the person who reviews Stage 8 of `REFACTOR_PLAN.md`, and for the user. Every number was measured on converted copies of the original AE and AO data (`/home/snake/dev/editor_game_data`) by tools
in `Source/Tools/placement_baseline/` (run lines in their headers); where something was reasoned and not measured it says so. Branch `editor-work` (the UI branch `editor-work-ui` is merged into it).
Detail files: [`PREVIEW_NOTES.md`](PREVIEW_NOTES.md) (display placement and sprites), [`SPRITE_COVERAGE.md`](SPRITE_COVERAGE.md) (every type with a look), [`WELL_BAKE_NOTES.md`](WELL_BAKE_NOTES.md) (the optional AO well bake),
[`PLACEMENT_TYPE_RULES.md`](PLACEMENT_TYPE_RULES.md) and [`PLACEMENT_SURVEY.md`](PLACEMENT_SURVEY.md) (what each constructor does), [`ARCHITECTURE.md`](ARCHITECTURE.md).

## 0. The result in one screen

- **Converted original levels are the original levels.** Every converted `path.json` equals the original conversion's but for `path_version`, `overlay_id`, the four authoring fixes and two leaf positions
  (section 4). The game's constructors are the pre-Stage-8 code. The spawn dump of the converted data is identical to the original's on every row and field, no object is drawn on another pixel row, 27
  cameras of screenshots are pixel identical, and the exits of 28 doors are identical. The user's bar ("looks and plays the same") is met on original data.
- **The editor knows what the game will do with a rectangle** (`Placement::StandingOf`, `CheckStanding`) and **places what the user adds, moves or resizes** (`Placement::Place`) so that the game's own ray
  lands it on the floor shown. This was proven through the real editor and the real game: 18 types, both games, both scales, at flat floors, a slope, trap doors, lifts, no floor and the map edge: **x and y
  identical to the game's fixed point, 0 mismatches** (section 4), and it found and fixed one bug in the rule table (the Scrab).
- The editor draws every object with a look at the position the game will give it (43 AE and 35 AO sprites, 5,029 dump rows checked), shows the LCD text, Barracks doors, and the optional AO well bake is a
  separate authoring step that is off by default and proven identical when off.
- Two things were tried and **rejected** because they changed the game: rewriting every rectangle so its bottom centre is where the thing stands ("true baking": 2,018 AE and 269 AO objects drawn a pixel row off) and
  putting only the bottom edge on the floor ("bottom on the floor": Abe's exit y after about 480 doors moved a pixel row). Section 6 has the evidence so either can be revisited.

## 1. What was implemented

**One piece of shared code** (`Source/relive_lib/data_conversion/`, built into the converter, the editor through `editor_glue_dynamic_crt`, and the tests; the engine does not run it):

| Part | Where |
|---|---|
| The game's raycast, exact | `relive_lib/CollisionRaycast.*` (`Collisions::Raycast` delegates to it) |
| The rules, one per type and game, each from its constructor (file:line in the source) | `Placement::RuleFor(game, tlvTypeName, facts)` |
| What the game will do with a rectangle as it is: x after the grid snap, y as the game's fixed point holds it, found or not (a type made with no floor is at its constructor's fallback) | `Placement::StandingOf` |
| Whether the game will find a floor from it (a pixel of slack) | `Placement::CheckStanding` |
| A rectangle as dropped or edited, made so that the same ray finds the floor shown (idempotent) | `Placement::Place` |
| The converter's and the upgrade's view of an original: says whether there is a floor, returns the rectangle as it is | `Placement::PlaceOriginal`, `PathPlacement::PlaceOriginals`, `UpgradeToCurrent` |
| Trap doors and lifts as floor lines, in the order the game makes them | `Placement::PlatformsOf` |
| Where the game puts things the editor does not place (track line types, lifts, trap doors, hanging Fleeches...) | `DisplayPlacement` (`PREVIEW_NOTES.md`) |
| The LCD text layout and message tables | `LcdLayout`, `LcdMessages`; the game and the editor call the same functions |
| Report and authoring-fix table | `PathPlacement::Report`, `placement_report.tsv` next to every `path.json`, `kAuthoringFixes` |

**The converter** changes in a converted original level: `path_version` (26), the path's `overlay_id` (the level record's overlay id: AE barracks paths 3, 5 and 10 are 108, so their doors have no +14 adjustment),
and the four authoring fixes: AE mines 9 door `{09010BE0}` (left edge 1750 to 1754), AO monsaic_lines 3 door `{03020088}`, AO scrabania 9 express well `{09080898}` and scrabania_temple 9 local well `{0909088C}`
(right edges in). The original data lets Abe use each of them from two grid positions; the door object is at one (and the well's picture at one): one side is cut so that exactly one position can use each, and the two
wells' leaf positions are written into their fields (the game works them out from the rectangle). The converter stops if another door or well can be used from more than one position or the table and the rule disagree.
Nothing else is rewritten. An older path (version below 25) is upgraded on load by the engine and the editor in the same way (its report and the fixes; no rectangle moves).

**The game.** Every object constructor is as it was before Stage 8. One difference: a door with no floor under it is made at its rectangle's bottom with a logged warning instead of aborting ("Door is floating in
the void"); `Door.cpp` reproduces the old long ray's value bit for bit (checked on all 590 door rows) and casts it from the camera cell of the TLV, not "the current camera". A script of the automation harness runs with the frame
skip off (section 4, determinism).

**The editor.**
- `Place` starts its ray at the rectangle's top, as the game's does (an original's bottom is anywhere and is not looked at). x is what the rule makes the thing's x from the left, middle or offset, put on the grid if the
  rule snaps (a Scrab snaps when it finds a floor); the bottom is on the floor the ray finds; the top is as far above as the rectangle is tall, no further than the ray reaches. **A rectangle taller than its type's ray
  is made shorter when placed** (a Slig's ray is 24: a 40 tall rectangle becomes 23). **An object a user places needs a floor within the type's reach below its top**; with none it stays where it was dropped and is flagged.
  A Mudokon (its ray runs corner to corner) gets its bottom 2 below the floor so the diagonal crosses it; a status light has the middle of its rectangle one above where its 56 long ray reaches the floor.
- **A door a user places** gets its bottom **5 below the floor** under its middle, not on it: Abe's exit from a door is a ray from the TLV's top to its bottom, cut towards its start by up to length / 256, so where the
  bottom is changes the y he comes out at; original doors end 5 below their floor most often (AE 289 of 452, AO 82 of 137; the range is 1 to 15).
- **Which platforms count** (one definition, `PlatformsMadeBefore` in `ModelMutations.cpp`, used for showing where the game puts an existing object, for flagging, and for placing): the trap doors and lifts made before
  the object, by TLV id (the game makes the things of a path in the order of their ids). An object that is added gets an id after all the path's others (`Model::AssignTlvIdIfNone`: the path and level of the others and the
  next offset), so it counts every platform: a Slig put above a trap door stands on it in the editor and in the game; a Fleech of the original data whose trap door is made after it is shown at its top, as the game
  has it (and flagged "No floor within 24 below": it falls in the original game).
- Placing: `Model` places an object when it is added, moved or resized (one undo step); a magenta outline and tooltip flag an object the game would not find a floor for (never moved by the editor); Edit > "Snap to floor"
  moves the selection onto its floors, one undo step. An unedited original is flagged only where the original data itself leaves it without a floor (section 5).
- Display (`editor-work-ui`): every type with a look is drawn with its real sprite at the position the game will give it, with its starting pose from the TLV's fields; the icon is hidden while a sprite shows;
  `overlay_id` is read for the Barracks doors; LCD screens and status boards show their text (`LcdPreview`). Details and the dump checks in `PREVIEW_NOTES.md`, `SPRITE_COVERAGE.md`.
- **The AO well bake** (optional authoring step, off by default: `WELL_BAKE_NOTES.md`): the wells' pictures are put into the camera images by `bake_ao_wells.py`; un-baked data is proven identical to the original game.

**Opt-in tools** (`Source/Tools/placement_baseline/`, they need the game data and binaries, so they are not in ctest): `run_spawn_dump.py`, `dump_diff.py`, `audit_pixel_rows.py`, `compare_shots.py`,
`tree_diff.py`, `placement_report.py`, `interaction_diff.py`, `placed_objects_in_game.py` (section 4), `door_exit_y.py` (documents the rejected bottom-on-floor rule), `bake_ao_wells.py`.

## 2. Assumptions, each with the alternative

1. **A thing counts the platforms made before it.** The game makes the things of a path in the order of their TLV ids, so a trap door made after an object is not a floor for it. Showing, flagging and placing all use this
   (section 1). Alternative: every platform counts (simpler, and wrong for the five AE Fleeches of mudanchee_vault 7 and mudomo_vault 13 that fall through a later trap door).
2. **"One grid position", not one cell; height not constrained.** For doors and wells.
3. **Originals are not rewritten, doors included.** Alternatives, both tried and rejected: section 6. **Wells are left alone** because an AO well's picture hangs off the top left of its rectangle (85 of the 89 AO
   wells draw one), so moving it would move the picture.
4. **The authoring-fix table decides nothing the rule does not.** Alternative: no table, only the rule (silent if the data changes).
5. **A well's leaf position is baked into its fields** when its rectangle changes (the two fix wells). Alternative: leave it to the rectangle (leaves move by up to 12 px).
6. **Image-less camera slots** (brewery 8 and 10, feeco_depot 8, 10 and 13/14, mines 9 slot (4,5)) are unused slots of the original data; their objects convert like any other. No image was added. (The data copy holds three blank
   images only so that the spawn dump can load them; they are not in any commit.)
7. **A hanging Fleech is not placed**; its tongue hangs from the middle of its rectangle and the Fleech is at the left of it.
8. **A Mudokon is found by the game's diagonal ray** (`CheckStanding` uses it; `Place` makes a rectangle whose diagonal crosses the floor).
9. **A placed door ends 5 below its floor** (the most common distance in the originals).
10. **The game's y is its own**: the placement fact "the floor is at y" is the rounded hit; the game's y is the hit with the fixed point's cut. `StandingOf` returns both.
11. **The sprite is drawn at `StandingOf`**, not at the rectangle's bottom centre (a Slig is at its rectangle's left, an original's bottom is anywhere).

## 3. Risks and how to check or undo them

| # | Risk | Check | Undo |
|---|---|---|---|
| 1 | Behaviour of original levels changes. None measured: section 4. | `tree_diff.py`, `dump_diff.py`, `audit_pixel_rows.py`, `compare_shots.py`, door exits. | n/a |
| 2 | An older path (below version 25) is upgraded on load: its report and the authoring fixes, no rectangle moves. A mod made with the old converter loads. | `PlacementTests` (`AnOldPathIsUpgradedOnceAndThenLeftAlone`). | none needed |
| 3 | The history holds two abandoned versions (true baking: `bbbf2422f` to `c63386edc`, `1637d2cd3`, `6b9ac1016` to `bdde792b4`; bottom on the floor: `b9b512943`), reverted by later commits. Do not bisect inside them. | `git log`. | n/a |
| 4 | Hanging Fleech and a Scrab made by a spawner are not placed. | `PlacementTests`. | n/a |
| 5 | A door with no floor under it is made at its rectangle's bottom with a warning (the old game aborted). | `Door.cpp`. | put `ALIVE_FATAL` back |
| 6 | The editor flags originals the original data leaves without a floor (data findings): AE five Fleeches (mudanchee_vault 7 at 900, 925, 975; mudomo_vault 13 at 475, 500: their floor is a trap door the game makes after them, they fall) and SlamDoor bonewerkz 9 (1350,919); AO none. | `EditorRoundTripAE/AO` assert exactly these. | n/a |
| 7 | Windows and CI are unverified: nothing here was built or run on Windows. The CRT rule was kept (shared code is in `editor_glue_dynamic_crt`, the editor links no engine object code; `LcdLayout.cpp` uses `atlas[0].mWidth * FP_GetDouble(scale)` instead of the fixed point multiply the editor cannot link: identical for the scales the LCD font uses, checked by the LCD screenshots). | The Windows CI job. | n/a |
| 8 | Leaf positions of the two AO fix wells are written into the fields. | `leaf_check.py` (the old and the new rectangle give every object, leaves included, in the same place at six frames). | remove the bake in `PathPlacement.cpp` |
| 9 | A door added or moved in the editor is placed (bottom 5 below the floor, cut down to one position); with no floor under it, or a floor below its bottom, it is flagged. A well is only cut down; a floorless well is not flagged. | `PlacementTests`, `placed_objects_in_game.py`. | n/a |
| 10 | Run-time readers of a TLV's bottom are known for doors (Abe's exit ray) and were not looked for elsewhere (Abe's overlap tests with levers and mines, for instance): originals are not rewritten, so none can differ; an object the user places gets a bottom on the floor (doors 5 below it). | `door_exit_y.py`. | n/a |
| 11 | Screenshots of a script under heavy CPU load were not deterministic (1 run in 6 got the frame after the one asked for): the game skips drawing a frame that takes long and a screenshot waits for the next drawn one. The world state (hash_log, 116 runs) was identical; the pre-Stage-8 engine does it too. A script now runs with the frame skip off (`Engine.cpp`). | `build-editor/determinism`: 60 of 60 runs identical with 8 CPU burners. | n/a |
| 12 | The editor's sprite for a placed type depends on `StandingOf`; a type whose game position depends on something the model cannot know shows where it is at spawn only (Scrab spawner shifts, falling items: `PREVIEW_NOTES.md`). | `EditorDisplayPlacementDump`. | n/a |
| 13 | The well bake is optional and a re-conversion drops it (it must be run again); the baked layers are exact on the SDL3 renderer, one level off on a few dozen pixels on OpenGL. | `WELL_BAKE_NOTES.md`. | do not run it |
| 14 | `Model::AssignTlvIdIfNone` gives an added object an id after all others; a saved path therefore has ids in the original's format with offsets above the path's highest. Two paths merged by hand could collide. | `EditorModelTests.AnObjectThatIsAddedIsMadeLastSoItStandsOnEveryTrapDoorAndIsShownThere`. | n/a |

## 4. Evidence

Reconverted from `original/` with the merged code (path version 26); all numbers below are from that tree.

- **Converted data against the original** (`tree_diff.py`, 191 `path.json`): the only differences are `path_version` (191 files, 21 to 26), `overlay_id` (191, new), the four authoring-fix rectangles (AE mines 9 door left edge; AO monsaic_lines 3 door, scrabania 9 express well and scrabania_temple 9 local well right edges) and those two wells' `leaf_x` / `leaf_y`. No other field of any of the 191 files differs.
- **Spawn dump** against the original's baseline: AE 7,778 rows and AO 3,305 rows identical to the original's on every row and every field, no tolerance (the three AO `menu` rows are not covered by the harness), including the 27 AO bound Sligs.
- **Pixel rows** (`audit_pixel_rows.py`): 0 of 4,896 AE and 0 of 2,477 AO objects are drawn on another pixel row or column (the first version of the placement: 2,018 and 269).
- **Screenshots, old engine on `original/` against this engine on converted data** (`compare_shots.py`, 14 AE and 13 AO cameras chosen for the most placed types, all 20 AE placed types and AO's 13, plus AO monsaic_lines 1 camera 3
  where a door was one row off in an abandoned version; two frames each): 0 differing pixels in all 27 cameras (54 screenshots).
- **LCD text** (19 cameras with every LCD type of both games: scrolling screens, status boards, the gas countdown, the brew machine's counter; 8 frames each at 20 to 220 frames, so the scroll is at several offsets): 0 differing pixels in every one of the 152 screenshots of the 19 cameras.
  The colourful meter's countdown only draws while its alarm runs and was not triggered: it is covered by the unit test of the layout, not by a screenshot.
- **Door exits** (`build-editor/door_exits/run.py`: Abe started on the floor at a door, Up held, the movie skipped with `hold confirm`, camera and position read 80 frames later): 28 doors (the 8 of AE mines path 2, six of them with a movie, and 10 random doors of each game; 21 full scale, 7 half scale): the old engine on `original/` and the new engine on the converted data give the same camera, x and y for every door (the old engine has no `start ... half`, so half scale ones are compared between the new engine on the two data sets). Note: running the new engine on `original/` converts it (its version is older), so the original is kept at the old engine's version by running the old engine on it once more; comparisons against "the original" are old engine on `original/` against new engine on converted data.
- **Interaction table** (922 AE and 269 AO rows): exactly the four authoring-fix objects differ (from two usable positions to one) and nothing else.
- **Round trip**: every converted path of both games opens in the editor and saves to the identical json (end bit of `tlv_flags` and the map size fields aside); placing a placed rectangle changes nothing; an unedited
  original flags only the objects of risk 6.
- **Objects placed in the editor end up in the game where the editor says** (`placed_objects_in_game.py`, the merged editor and engine). For every placed type of each game (the levels that hold them: AE brewery,
  mudanchee_vault, mines, mudomo_vault; AO paramonia_temple, stock_yards), at full and half scale where the type has a scale, a real converted path gets its own slope and flat floors of both scales added (the converted data
  has no slope), is opened in the offscreen editor and every object is added (from a real object of the type, without an id: the model gives it one) a little off and moved (`add_object`, `move_object`: what the Add dialog
  and a drag call) to a flat floor, the start of a floor line, a slope, a synthetic flat floor, a trap door, a lift, where there is no floor and the map edge. The editor's `StandingOf` (x, y as the game's fixed point holds it,
  found or not) is saved with the path, the path is put in a symlinked copy of the data and `spawn_record` runs the camera of every object. **x identical and y identical to 1/10000, and the game on a line exactly where the
  editor found a floor, for every object that could be tested: 0 mismatches.**

  | position tried | AE | AO |
  |---|---|---|
  | flat floor | 34 | 18 |
  | start of a floor line | 34 | 18 |
  | slope | 32 | 18 |
  | synthetic flat floor | 32 | 18 |
  | no floor | 32 (30 no floor in both, 2 floor found in both) | 18 (14, 4) |
  | trap door (made before the added object) | 18 | none: the AO path has lifts only |
  | lift | 16 | 8 |
  | map edge (x = 1) | 34: 33 untestable (the edge camera has no image, the game cannot start it), 1 agrees | 18 |

  | type | AE tried | agree | no floor, same in the game | untestable | mismatch | AO tried | agree | no floor, same in the game | mismatch |
  |---|---|---|---|---|---|---|---|---|---|
  | slig | 14 | 8 | 4 | 2 | 0 | 13 | 7 | 6 | 0 |
  | slog | 14 | 5 | 7 | 2 | 0 | 13 | 7 | 6 | 0 |
  | scrab | 13 | 8 | 3 | 2 | 0 | 12 | 8 | 4 | 0 |
  | paramite | 14 | 11 | 2 | 1 | 0 | 13 | 7 | 6 | 0 |
  | mudokon | 14 | 10 | 2 | 2 | 0 | 13 | 8 | 5 | 0 |
  | mine | 14 | 10 | 2 | 2 | 0 | 13 | 13 | 0 (fixed offset) | 0 |
  | uxb | 5 | 4 | 0 | 1 | 0 | 13 | 9 | 4 | 0 |
  | slurg | 13 | 9 | 2 | 2 | 0 | | | | |
  | lever | 14 | 10 | 2 | 2 | 0 | 13 | 13 | 0 (fixed offset) | 0 |
  | crawling_slig | 14 | 10 | 2 | 2 | 0 | | | | |
  | greeter | 14 | 10 | 2 | 2 | 0 | | | | |
  | work_wheel | 14 | 10 | 2 | 2 | 0 | | | | |
  | mine_car | 5 | 3 | 1 | 1 | 0 | | | | |
  | slam_door | 14 | 10 | 2 | 2 | 0 | | | | |
  | fleech | 14 | 8 | 4 | 2 | 0 | | | | |
  | glukkon | 14 | 10 | 2 | 2 | 0 | | | | |
  | status_light | 14 | 12 | 0 | 2 | 0 | | | | |
  | door | 14 | 10 | 2 | 2 | 0 | 13 | 9 | 4 | 0 |

  (An AE Slog looks at the foreground floor whatever its scale, so a half scale one over a background floor has none in the editor and in the game. Doors are compared with the Barracks and Bonewerkz adjustments and the TLV's
  offsets added to the editor's number.) **The test found one bug in the rule table, fixed:** an AE or AO Scrab's x is put on the grid when it finds a floor (OnFloor, then ToStand ends with MapFollowMe,
  `AliveLibAE/Scrab.cpp:3297`, `AliveLibAO/Scrab.cpp:388`); the rule said it never snaps, which held for the originals only because they were authored on the grid (`FloorRule::mSnapOnlyWithFloor`).
  **A door pair put in the editor** (one door in each of two cameras, each on a flat floor clear of everything else; Abe started at the first, Up held, the movie skipped): he comes out of the second at y 459.0 (AE, floor 460) and
  280.0 (AO, floor 281), the same as through the pair with the geometry of an original door (24 tall, the bottom 5 below the floor), and one pixel lower (460.0 and 281.0) through the pair with the bottoms on the floor, the
  rejected rule: the editor's bottom 5 below the floor does what an original door does. Not covered: a trap door in the AO path, an edge camera with an image, objects made only by another object.
- **Display**: `EditorDisplayPlacementDump`: 1,117 rows of runtime-placed types and 5,029 sprite rows, 0 mismatches (the 7 AE Barracks doors of overlay 108 now use `overlay_id`) (details in `PREVIEW_NOTES.md`). **Well bake**: `WELL_BAKE_NOTES.md`.
- **Tests**: all 16 ctest tests pass but `relive_lib_tests`, whose only failures are the 4 known bot tests (`BotFart` x3, `BotVault` x1; 599 of 603 pass): `placement_rules_py`, `relive_help`, the six replay-style tests (`automation_restart_path_slam_door`, `automation_restore`, `automation_determinism`, `bot_goto_ae`, `bot_goto_ao`, `bot_replay`), `relive_render_test`, `EditorAutomationTests`, `GridPlacementTests`, `EditorModelTests`, `EditorRoundTripAE/AO` (117 AE paths with 3,209 placed objects, 74 AO paths) and `EditorDisplayPlacementDump` (configured with `-DRELIVE_EDITOR_ORIGINAL_DATA` and `-DRELIVE_EDITOR_SPAWN_DUMP`, so it runs). The Windows CI job was not run.
- **Determinism** (the harness finding of risk 11): the world hash (random seed included) was identical in 116 runs of one script under load; 13 of 80 screenshots under 8 CPU burners differed before the fix, 0 of 110 after.
- **The FMV doors** (AE mines path 2, cameras 18, 21, 22, 27): the transition is a movie that a script skips with `hold confirm 60`; it never ended before only because nothing skipped it.

## 5. What the editor shows for an unedited original

No flags for placement except the six in risk 6 (data findings). Every type with a look has a sprite at the position the game will give it; a type the game decides at run time (falling item, non pixel perfect dove,
slig bounds, spawners) shows its rectangle with the reason in the tooltip. A missing track line or floor for a type that needs one is the magenta outline with the reason.

## 6. Considered and rejected, with the evidence

1. **True baking.** The converter rewrote each floor-standing thing's rectangle so its bottom centre was where the thing stands (whole numbers, x on the grid), and the engine spawned it there with a short ray. The ray's
   start (the authored top) and the unsnapped x it was cast at were gone, so the game's y (the ray's hit, cut towards its start by up to length/256) could not be reproduced: **2,018 of 4,896 AE and 269 of 2,477 AO
   objects were drawn on another pixel row**, and a door on 96 (AE 92, AO 4). The engine would have lost a raycast per object; the data would have been cleaner. Rejected for the pixels.
2. **Bottom on the floor.** Only the bottom edge of the rectangle went to the floor the ray finds, and the engine cast its old ray again. The spawn dump, the pixel rows and 27 cameras were identical. But a door's bottom is
   read at run time: Abe's exit y after a door is a ray from the TLV's top to its bottom (`Abe.cpp:7127`, AO `:9185`), cut by up to length/256, and with the bottom on the floor the ray ends on the line and the cut
   vanishes: Abe stood at (3687, 1960) after the AE mines 2 camera 18 door where the original puts him at (3687, 1959); `door_exit_y.py` models 380 of 452 AE and 102 of 137 AO doors as a row off. Other run-time readers of a TLV
   bottom were not checked. The game gained nothing from the bottom, so the data is not rewritten. (The editor's door rule of 5 below the floor keeps a placed door like an original.)
3. **The well bake as the default.** Putting the AO wells' pictures into the camera images (as AE has them) frees the well rectangle's top left, but a re-conversion drops it, it is exact on SDL3 only (one level off on a
   few dozen pixels on OpenGL), 3 scenario frames differ by up to 75 pixels for a cause not found, and it changes object lists in two cameras. It stays an authoring option (`WELL_BAKE_NOTES.md`).
4. **Placing wells like doors** (the picture hangs off the rectangle's top left: moving it moves the picture).
5. **Every platform counts for every object** (assumption 1).

## 7. Not verified, and open questions

Not verified: **Windows and CI** (nothing was built or run there); **OpenGL for baked wells** (SDL3 is exact; OpenGL is one level off in places); **the 3 unexplained baked-well scenario frames** (19, 16 and 75 pixels, deterministic,
cause not found: `WELL_BAKE_NOTES.md`); a **colourful meter countdown screenshot** (the alarm was not triggered); **a trap door in the AO placed-object test** (the AO path has lifts only); **objects made only by another
object** (children); run-time readers of a TLV's bottom other than the doors'; **sprite pictures against game screenshots** (they were checked by anchor, scale, flip and animation name against the dump, and as editor
screenshots by eye).

Open questions for the user:
1. **Per-level LCD messages.** The LCD screens' text is the engine's own tables (`LcdMessages`; 101 AE, 90 AO). The original path extension carries per-path message strings that the converter reads and nothing uses
   (`SetLcdMessagesForLvl` had no callers and was removed). Should the converter carry them into the data so a level can have its own messages (and the editor edit them)?
2. **The well bake**: apply it by default (an exact picture on SDL3, a one level difference on OpenGL, wells free of their top-left constraint) or keep it an authoring option?
3. **Revisit true baking?** It would give the cleanest data and the cheapest engine, at the cost of the pixel rows measured in section 6; it could be made exact only by keeping the authored top and x as extra fields.
4. **Run-time readers of a TLV's bottom**: should the other types' readers be audited before the editor is allowed to resize rectangles freely?
5. Commit `6b9ac1016` carries its `Co-Authored-By` trailer twice (harmless).

## 8. Types the game still places itself, or that need no placing, and why

For each type: placed by the editor (a rule in `Placement::RuleFor`), already data, or left to the game at run time. Types the editor does not place are drawn where the game will put them by `DisplayPlacement` (`PREVIEW_NOTES.md`).

| Type | Result | Why |
|---|---|---|
| Floor group (section 2), doors, AO Mine and Lever | rule in `Placement::RuleFor` | the editor places them (the rectangle is not rewritten in converted original levels) |
| Wells | left as authored (one side cut for two) | AO draws a background animation at the rectangle's top left; leaf position written into the fields where the rectangle changed |
| Hanging Fleech | not placed | its tongue hangs from the middle of the rectangle, the Fleech is at the left of it; re-centring moves the tongue by up to 12 px |
| Scrab made by a spawner | left runtime | the spawner's grid shift to the left or right is decided while the game runs |
| FallingItem | left runtime | its start depends on the top of the camera that is current |
| AO Dove (45 of 48), AO chant particle, AO main menu controller | left runtime | random or no position of their own |
| Children (ropes of lifts and pull rings, a motion detector's or greeter's laser, a boom machine's pipe, door flames) | left runtime | made from the parent at the parent's position |
| Moving bomb, flying slig, bat, sling mudokon, paramite web line | left runtime | the constructor's job is to find the track line the object then follows (a ray along the rectangle's diagonal, the first track line it hits), and the position is that line's first end point, or the hit point on it (a quantised value like 5421.96875, not a whole number). Where track lines meet at an end point a lookup from the end point can pick another line than the diagonal did and change the route; the hit points cannot be written into whole-number rectangles without moving the object. Rules verified in `PLACEMENT_TYPE_RULES.md` |
| Security door, glukkon switch, motion detector flare | already data | the position is in the TLV's own fields (`xpos`/`ypos`, `device_x`/`device_y`); the rectangle is only a trigger area |
| Drill, pull ring rope, meat saw, boom machine, bone bag, status light with `ignore_grid_snapping` (fixed offsets) | already data | the position is plain arithmetic of the authored rectangle (left + 12, bottom - offset, ...); nothing is looked up, so there is nothing to move into data without rewriting authored rectangles |
| Lift (and its rope), trap door | already data | made at the start TLV's top; platform lines are built from the rectangles by `PlatformsOf` |


## 9. Sprites and the wells

Sprites (43 AE and 35 AO types, their anchor, scale, facing and starting animation against 5,029 dump rows) and the display of runtime-placed types (1,117 rows) are in `PREVIEW_NOTES.md` and `SPRITE_COVERAGE.md`.
An AO well's picture is a background animation at the rectangle's top left; the optional bake puts it into the camera image (`WELL_BAKE_NOTES.md`), the investigation that led to it (the FG1 well layer is a mask, the engine's
own pixels are the only exact source, a headless tool step) is in that file.

## 10. Themes: assumptions and risks (Stage 10)

See `THEMES.md` for the design. What was assumed and what could be wrong:

- **Each object's old art is the theme of its level.** Where the old tables and switches of an object disagreed (AE foot switch in Bonewerkz's ender, AO lever in the stock yards), the object
  would have aborted on a missing animation, so the original data has no such object; the theme follows the switch. The spawn dump (every object of every level, its starting animation as
  `<theme>/<name>`) is the proof for the original data; a new level with such an object is the risk.
- **Lighting stays by level.** A Mines lift put in Barracks is lit as Barracks, a Barracks lift as the others; not a theme (THEMES.md 1.2).
- **Sounds stay by level**: a themed object in another level makes the sounds of that level.
- **The Barracks door adjustment** is the theme's (`yAdjust`): BarracksMetal has none, as overlay 108 had none. A mod that makes a door `Barracks` in another level gets the 14.
- **A path without a theme** (a mod from before) is upgraded on loading from the level's folder name; one that is not in a data folder of the game's names has no level and gets the default
  theme, reported once. Saved paths are not rewritten by the game.
- **`imagesFrom`** is one level deep (a theme that names another that names another is not followed).
- **The AE explosion set's falling items** have no TLV and use the default theme.

## 11. A known nondeterminism of the engine that is not in the data (evidence from Stage 10)

`monsaic_lines 1:1` in AO (the camera with the lift) differs in 3018 to 7278 pixels between the first and the second run of the SAME old binary on the SAME data (`compare_shots.py`, old against old gives the
same numbers as old against new). The state is the same: `dump_state` is identical and `dump_objects` (14 objects: position, animation id and frame, tint, layer) is identical between two runs; only the
picture differs, in a 76 x 58 box around the lift's platform and rope. So it is the drawing of that object that depends on something that is not the game frame (a first run against a second: not the data,
nothing was written in the data directory between them). Not investigated further and not fixed. `paramonia_temple 3:4` and `barracks 1:7:158` differed in one run under CPU load and never again. Pixel
comparisons that are not 0 on such a camera need the old binary against itself as a control.

## 12. `restore_check` fails on two AO cameras, before and after Stage 11 (pre-existing)

`restore_check 60` (quicksave, run, restore, compare the world with what was saved, run again, compare) fails on `paramonia 1:3` and `scrabania 1:3` with the engine from before the Slig change and with the one after it (output
below, from the engine before the change, `scrabania 1:3`; `paramonia 1:3` fails the same way). The difference is in AO's Well (`AO::Well raw` words: a counter that the restored well holds as a different value), not in
anything a Slig does: the other 29 Slig cameras pass. Not looked into further and not fixed.

```
[restore_check] scrabania 1 2: restored world differs: AO::Well raw words: +752 cf5->f4a, +784 cf6->f4b, +816 cf7->f4c, +848 cf8->f4d, ; now has 1 AO::Well raw (hash 57879); now lacks 1 AO::Well raw (hash 55879); 
[restore_check] scrabania 1 2: 60 frames on it differs: AO::Well raw words: +752 cf5->f4a, +784 cf6->f4b, +816 cf7->f4c, +848 cf8->f4d, ; now has 1 AO::Well raw (hash 12244); now lacks 1 AO::Well raw (hash 91868); 
```

## 13. More `restore_check` failures in the floor-group proof (all pre-existing)

Chain5 (floor group binary, 58 AE and 38 AO cameras) had 6 failures; each also fails, with the same message, on the engine from before Stage 11 (`stage11/relive_base`, same data, same script):
- AE `mudomo_vault 1:10`: `restored world differs: guid_counter differs; order differs; (first at 20: TimerTrigger A1160487 vs ParamiteWeb 00000031 ...)`, and the same after 60 frames. The object order and guid counter differ after a restore; no placement or position field is involved.
- AO `paramonia 1:3`, `scrabania 1:3`, `scrabania 1:2`, `monsaic_lines 1:10`, `paramonia_temple 6:4`: all `AO::Well raw words` (a counter word of the Well), the failure of section 12.
Not investigated further and not fixed. The other 57 AE and 33 AO cameras pass.

Next group proof (door, track line, fixed position, platform components; 37 AE and 32 AO cameras): three more `restore_check` failures, all also failing with the same message on `relive_base`: AE `mudomo_vault 1:4` (guid_counter and order differ, ParamiteWeb first), AO `scrabania_temple 10:1` and `monsaic_lines 1:11` (`AO::Well raw words`). The other 36 AE and 30 AO cameras pass.

Last group proof (wells, lift point, hanging Fleech, Dove, Meat saw, doors; 27 AE and 24 AO cameras): AE all 27 pass. AO 10 of 24 fail, every one with the `AO::Well raw words` difference of section 12 (they are the cameras with wells), and all 10 fail the same way on `relive_base`: `paramonia_temple_escape 9:1`, `monsaic_lines 1:10`, `1:11`, `1:16`, `2:10`, `paramonia 1:1`, `1:3`, `9:1`, `paramonia_temple 1:2`, `6:4`.

## 14. The merged tree (editor-work with editor-work-ui b5ec90c05), proof

Reference engine: `editor-work-ui` at b5ec90c05 (the commit merged), built in `alive_reversing-ref/build-ref`, copied to `build-editor/stage11/relive_ref`. New engine: the merged `editor-work` build (`build-editor/Source/relive/relive`). Data: chain8 (spawn dumps, hash, pixels, restore_check on 100 AE and 76 AO cameras) ran both engines on `editor_game_data3/{ae,ao}` (path version 30, converted by `relive_ref`; the directory turned out to be the third agent's, which is a mistake of mine); everything after it (the 8 cameras chain8 could not run, the level-change hash scripts, the drill, world and meter proofs, the placed-objects test) used `editor_game_data_m/{ae,ao}`, a copy of my own converted data converted by the merged binary (path version 30), for both engines. ctest and the editor tests use `editor_game_data_m` too (`RELIVE_AE_DATA_DIR`, `RELIVE_AO_DATA_DIR`).

Results: spawn dump AE 7641 rows (85 types) and AO 3305 rows (74 types), reference against merged, identical on every row and field; world hash 200 frames identical on 96 AE and 72 AO cameras of chain8 and the 3 AE and 4 AO that chain8 could not run (glued camera names, my union list) on `editor_game_data_m`; pixels 0 on all; restore_check: the failures are the AO::Well counter of section 12 and AE `mudomo_vault 1:10`, `1:4` (section 13), all failing on the reference engine too. ctest 17 of 18 (only `relive_lib_tests`: the 4 known bot tests), `EditorDisplayPlacementDump` passes; placed-objects test AE and AO 0 mismatches; level-change hash scripts AE `bonewerkz` 1:18, 4:25 and `barracks` 11:4 and AO `rupture_farms` 15:8 identical (AO `board_room` 6:1 and `rupture_farms_return` 11:4 abort at `start` under ASan in both engines: not exercised); drill proof 28 cameras identical hash and pixels; world proof 4 AE and 3 AO cameras identical; meter check 0 pixels.

## 15. `start` aborts at two AO cameras (pre-existing, both engines)

`start rupture_farms_return 11 4 <x> <y>` and `start board_room 6 1 <x> <y>` (a position given) abort under ASan in the reference engine (editor-work-ui b5ec90c05) and in the merged tree alike when `hash_log full` is on. The stack, both times:

```
ERROR: AddressSanitizer: heap-use-after-free  READ of size 16
  #0 BaseAliveGameObject::GetPathTlvId()  relive_lib/GameObjects/BaseAliveGameObject.cpp:445
  #1 BaseGameObject::SaveState(SerializedObjectData&)  BaseGameObject.cpp:146
  #2 HashObject  StateHash.cpp:380
  #3 StateHash::Compute(BaseMap&, bool)  StateHash.cpp:668
  #4 Automation::LogHash(BaseMap&)  Automation.cpp:2163
  #5 Automation::Update  Automation.cpp:784
```

An object keeps the pointer of the TLV it was made from (`BaseAliveGameObjectPathTLV`) after the path's TLVs were reloaded by the `start`; the hash (and a quicksave) reads it. This is the use after free the third agent saw on the AO door cameras; it is not the null movie name in `AO::Map::FMV_Camera_Change` (`CameraSwapper`) that the data agent found: that one is a null `std::string`, this one is a dangling TLV pointer. Not fixed here.

## 16. The merge of editor-work-data (f0117a887), proof

Reference engine: `editor-work-data` f0117a887 (`alive_reversing-ref/build-ref`, `build-editor/stage11/relive_ref2`) on `editor_game_data_r/{ae,ao}`; new engine: the merged `editor-work` (`stage11/relive_m2`) on `editor_game_data_n/{ae,ao}`. Both data directories are fresh copies of `editor_game_data/original`, each converted by its own engine (`-convert`; path version 31, animation 15). The reference includes the `global_switches` hash part too, so no part of the hash was left out beyond the pointer-bearing `raw` parts `hash_compare.py` always leaves out. A shorter camera list than before: every second camera of the floor group list plus all of the door, track-line, fixed-position, platform, well, lift, dove, Meat saw and Fleech cameras (79 AE, 62 AO).

Spawn dump AE 7641 rows (85 types), AO 3305 rows (74 types): identical on every row and field. World hash over 200 frames: identical on all 79 AE and 62 AO cameras. Pixels (frames 20, 60, 120): 0 differing. restore_check: AE 78 of 79 and AO 50 of 62 pass; the 13 failures are the AO::Well counter of section 12 and AE `mudomo_vault 1:4` (section 13); the one AE and five AO of them that I ran on the reference engine and its own data (`mudomo_vault 1:4`, `monsaic_lines 1:10`, `paramonia 1:3`, `paramonia_temple 1:2`, `scrabania_temple 10:1`, `paramonia 9:1`) fail there too. ctest 17 of 18 (`relive_lib_tests`: only the 4 known bot tests), the editor tests and `EditorDisplayPlacementDump` pass, with `RELIVE_AE_DATA_DIR` and `RELIVE_AO_DATA_DIR` pointing at `editor_game_data_n`; placed-objects test AE and AO: 0 mismatches.

## 17. Stage 12a and the merge of editor-work-data (c2ec01eca): proof

Reference: the data branch c2ec01eca (`alive_reversing-ref/build-ref`, `build-editor/stage11/relive_ref3`) on `editor_game_data_s`; new: editor-work with c2ec01eca merged and 12a (`relive_q`) on `editor_game_data_q`. Both data directories are conversions from scratch of `editor_game_data_raw/{ae,ao}` (the game files only, no `relive_data`, no legacy outputs), each by its own engine. 60 AE and 72 AO cameras: the 12a hack cameras and the places they are not taken, the doors, wells, lifts and the floor group types.

* Spawn dump: AE 7641 rows, AO 3305: identical but for the three Fleech rows of `mudanchee_vault` 9:4 (the Fleeches that are never made in the ender: `start` puts the game in the vault's level, not the ender's, so the old test never fired in the harness; it does in the game).
* World hash 200 frames: AO 72 of 72 identical; AE 58 of 60: `mudanchee_vault` 9:4 (the same Fleeches) and `mines` 6:1 (only the explosion set's save blob differs: it has the new fields).
* Pixels: 0, but `mudanchee_vault` 9:4.
* restore_check: AE 60 of 60 pass; AO 61 of 72 (the 11 failures are the AO::Well counter of section 12, and fail on the reference too).
* ctest: 17 of 18 with the right test configuration, `relive_lib_tests` having only the 4 known bot tests; `EditorDisplayPlacementDump` needs `RELIVE_EDITOR_ORIGINAL_DATA` to be a directory whose `../ae` is the converted data (a mistake gives a message now).
* Placed-objects test (`editor_game_data_q`): AE 232 and AO 116 placements, 0 mismatches.
* `check_pended_animations.py --convert` (a from-scratch conversion by `relive_q`): 608 requests, 0 missing.
* The data agent's story scripts (`Source/Tools/editor/repro`, run on both engines): 9 of 11 identical; `ao_portal_all_done_movies` (the `loading` flag at frame 2000 differs from run to run on each engine) and `ao_lines_well_to_temple_aborts_start_commit` (`script_frame` counts frames of a movie) are timing dependent.

## 18. The merge of editor-work-data (907361938) and the 12a leftovers: proof

Reference: the data branch 907361938 (`relive_ref4`, `editor_game_data_s2`); new: editor-work with it merged (no conflicts) and the leftovers of 12a, path version 34 (`relive_q2`, `editor_game_data_q2`). Both data directories are from-scratch conversions of `editor_game_data_raw` by their own engine. 72 AE and 120 AO cameras (the 12a hack cameras, the Mines death drops, the Necrum and vault lifts, the AO trial, hub and other doors of the temples and Rupture Farms return, and the earlier list).

* Spawn dump AE 7641 rows, AO 3305: identical but for the three Fleech rows of `mudanchee_vault` 9:4 (see section 17 and the next paragraph).
* The enders started under their own level names (`start mudanchee_vault_ender 9 4` and the other four AE enders, 75 cameras, 560 rows): reference and new identical on every row, hash of 34 cameras identical, pixels 0, `restore_check` 34 of 34; the reference makes no Fleech at 9:4 there (its level test fires) and neither does the new engine (the key). Started under the vault's name the harness gets the three Fleeches in both; started under their own names the ender paths also differ from the parent-named start in: Mudanchee ender 3 Fleeches (the test), Barracks ender 3 shadow zones and 1 boom machine less, Bonewerkz ender 2 lifts more. Path 9 of the Mudanchee Vault is entered only by one door, in path 7, whose target level is `mudanchee_vault_ender`: no door or well goes into path 9 of the vault itself.
* World hash: AE 70 of 72 identical (`mudanchee_vault` 9:4 and the explosion set's save blob at `mines` 6:1); AO 120 of 120. Pixels 0 but 9:4. `restore_check`: AE 71 of 72 (`mudomo_vault` 1:10, a known failure), AO 103 of 120 (the AO::Well counter of section 12; the new ones among them I ran on the reference: they fail there too).
* The data agent's story scripts: 10 of 11 identical, the other one a frame counter.
* `check_pended_animations.py --convert`: 608 requests, 0 missing.
* ctest: the one failure it had, `EditorRoundTripAO` (the editor dropped the path map's `kills_elum`: its kept keys list had the old text and my edit of it had not applied after the merge), is fixed; the rest as in section 17. Placed-objects test AE 232 and AO 116, 0 mismatches.
* The `Rope_Themed` warning of the second `start rupture_farms_return 7 5`: the data branch tip and this tree both log the same two warnings (animation ids 24 and 690) at that second start: nothing extra in the merged tree.

## 19. Stage 12b (tints and palettes as data): proof

Reference: the tree before it (`relive_q2` on `editor_game_data_q2`, path version 34); new: `relive_q3` on `editor_game_data_q3`, a from-scratch conversion of `editor_game_data_raw` by `relive_q3` (path version 35). 44 AE and 107 AO cameras: the hack cameras of 12a, a sample of the earlier groups and, for the tints, the cameras of each level with objects of the classes (AE 2 per level, AO 3 per level, all 57 cameras of the two Stock Yards levels).

* Spawn dump: AE 7638 rows and AO 3305, identical (the baseline is the 12a tree's own dump).
* World hash over 200 frames: AE 44 of 44 and AO 107 of 107 identical (the object's colour is in the hash).
* Pixels: AE 0; AO 0 but a 15 pixel difference at `rupture_farms` 15:3 in the run of the script, which was 0 when that camera was compared again with the same settings (noise of the loaded machine: an animation phase).
* Scenarios (`scen_run.py`: `spawn gibs_abe`, `gibs_slig`, `burst_rocks`, `burst_meat`, `burst_sparks`, `blood`, then screenshots and the hash): AO's Stock Yards cameras and others: identical hash and 0 pixels (a 38/34/33 pixel difference at `stock_yards_return` 2:3 in the run of the script is 0 in four reruns of that scenario on each engine). The AE scenarios abort in both engines (the spawned objects' animations are not pended: pre-existing), and `kill_mudokon` fails in both for AO cameras without a Mudokon, so the Mudokon and Slog gibs' palettes are covered by the unit test of the written data only.
* restore_check: AE 43 of 44 (`mudomo_vault` 1:10, a known failure); AO 97 of 107 (the AO::Well counter of section 12).
* `check_pended_animations.py --convert`: 608 requests, 0 missing. ctest 17 of 18 (`relive_lib_tests`: the 4 known bot tests), the editor tests and `EditorDisplayPlacementDump` pass, placed-objects test AE 232 and AO 116, 0 mismatches. Unit tests: the written tints and palettes of the original levels, the Stock Yards palettes, the AO Sligs' and timed mines' rows only, the credits/terminator fallbacks, and the reading and replacing of a level's and an ender path's tints.
