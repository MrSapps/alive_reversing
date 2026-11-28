# Placement as level data: review

Written for the person who reviews Stage 8 of `REFACTOR_PLAN.md`. Every number here was measured on the converted copies of the original AE and AO data
(`/home/snake/dev/editor_game_data`), by the tools in `Source/Tools/placement_baseline/`. Where something was reasoned and not measured it says so.

Branch `editor-work`. The commits of this work run from `acfc08f0d` (platforms in one function) to the last one before this document.

## 1. What was implemented

**The idea.** Where a floor-standing thing stands is worked out once, when a level is converted or edited, and written into its rectangle (the bottom centre of
the rectangle is where it stands). The game spawns it at the saved rectangle and finds the line under it with a short ray. One piece of code does the working out,
`Source/relive_lib/data_conversion/Placement.cpp` (rules, one entry per type and game in `Placement::RuleFor`) and `PathPlacement.cpp` (a whole path json), built into
the converter, into the editor (through `editor_glue_dynamic_crt`) and into the tests.

| Part | Where |
|---|---|
| Exact copy of the game's raycast, shared by the engine and the editor | `relive_lib/CollisionRaycast.*` (`Collisions::Raycast` delegates to it) |
| The rules | `Placement::RuleFor(game, tlvTypeName, facts)`; `Placement::PlaceOriginal` (the original game's rule on an original rectangle: converter and upgrade) and `Placement::Place` (editor, from the rectangle's own top and middle, idempotent) |
| Platforms (trap doors and lifts as floor lines, in the order the game made them) | `Placement::PlatformsOf`; a lift is made at its start point's top by the first of its TLVs |
| A whole path | `PathPlacement::PlaceOriginals`, `UpgradeToCurrent` (path json version 23; an older path is placed again, in memory, by the engine's loader and by the editor on load) |
| Spawn in the engine | `BaseAnimatedWithPhysicsGameObject::SpawnAtPlacedPosition` (bottom centre of the rectangle, line found within half a pixel) |
| Editor | `Model` places an object when it is added, moved or resized; a flag (magenta outline and tooltip) says when an edit moved its floor away; Edit > "Snap to floor"; sprites drawn at the placed position |
| Report and authoring-fix table | `PathPlacement::Report`, `placement_report.tsv` next to every `path.json`, `kAuthoringFixes` |

**Types placed** (each in its own engine commit; the rule is in `Placement::RuleFor`):

- Floor rule, both games where the type exists: Slig, Slog, Scrab, Paramite, Mudokon (AE, and AO with ring and lift Mudokons), Mine (AE; AO is a fixed offset), UXB, Slurg,
  Lever (AE; AO is a fixed offset), CrawlingSlig, Greeter, WorkWheel, MineCar, SlamDoor, Fleech (not a hanging one), Glukkon, StatusLight.
- Fixed offset (no floor looked for, the rectangle is moved so its bottom centre is the position the constructor gave): AO Mine, AO Lever.
- One position (a door or a well is left as authored and cut down only if more than one grid position can use it): all doors and wells; four objects change.

**Not placed, in the engine as it was** (the reason for each is in section 5): hanging Fleeches, a Scrab made by a spawner, falling items, AO doves, the AO chant
particle, the AO menu, children of other objects, and every type that was never in the list (see section 6 for what remains to be done).

**Tests that guard it:** `Placement*` and `PathPlacement*` in `relive_lib_tests`; the strict round trip of every converted path (`EditorRoundTripAE/AO`, which also asserts the exact list of
objects an unedited original may flag: section 4); `EditorModelTests`, `EditorAutomationTests`, `GridPlacementTests`, `placement_rules_py`; the six replay-style tests
(`automation_restart_path_slam_door`, `automation_restore`, `automation_determinism`, `bot_goto_ae`, `bot_goto_ao`, `bot_replay`) on the converted copies.

## 2. Assumptions, each with the alternative

1. **A platform counts as a floor by creation order when converting, always in the editor.** A trap door or lift made after an object was not a floor for it in the original
   game. The converter reproduces that (so the original levels keep their behaviour), the editor counts every platform (so a thing dropped on a trap door stands on it). One
   function with a flag. Alternative: the editor also keeps the order (confusing for a user), or the converter counts every platform (changes about 70 original objects (AE Mudokon 55, Fleech 6, Slog 2; AO Mudokon 1, Scrab 4)).
2. **"One grid position", not one cell; height not constrained.** Used for doors and wells.
3. **A door or well that satisfies the rule is not touched.** The first version rewrote almost every door and well rectangle (bottom on the floor, one grid wide) and moved door
   objects by up to a pixel and AO wells by up to 66 (an AO well draws a background animation at its top left). It was thrown away. Now only the four objects that can be used from two
   positions change, by moving one edge in; their top left (where it matters) did not move. Alternative: the "doorway rectangle with its bottom on the floor" of the plan; it
   needs the door's y fraction (the game's long ray cut) in the data to avoid a one pixel shift of every door (see risk 5).
4. **The authoring-fix table decides nothing the rule does not.** It asserts: the four objects, the position each keeps. The converter stops if another object can be used from
   more than one position, or if the rule and the table disagree. Alternative: no table, only the rule (silent if the data changes).
5. **A well's leaf position is baked into its fields** when its rectangle changes (the game works it out from the rectangle when the fields are 0). Alternative: leave it to the
   rectangle (leaves would move by up to 12 px for the two AO wells).
6. **Image-less camera slots** (brewery 8 and 10, feeco_depot 8, 10 and 13/14, mines 9 slot (4,5)): treated as unused slots of the original data. Their objects convert like any
   other. No image was added to the data. The data copy holds three blank images only so that the dump can load them; they are not in any commit.
7. **A hanging Fleech keeps the old engine placement.** Its tongue hangs from the middle of its rectangle and the Fleech is at the left of it; re-centring the rectangle on the
   Fleech would move the tongue by up to 12 px. This is a deliberate exception and its reason. That the tongue anchor is unchanged is true by construction (the code and the
   rectangle are the old ones and every hanging Fleech row of the dump is identical); it was not measured separately.
8. **Mudokon in the editor uses a vertical ray, the game a diagonal one.** The converter uses the game's. Cost: the editor can disagree with the converter about an object it did
   not place; only one AO Mudokon is flagged for it (a data finding, below).
9. **y is the line's whole number y.** The game's own y is the ray's hit, cut towards the start by up to length/256 (24 px ray: 0.09; 79 px: 0.31). The placed y is the line's
   (rounded), so rows differ from the baseline by up to that. 2/32 is the rule on flat floors for the 24 px ray; the others have their own limit (section 4).

## 3. Risks and how to check or undo them

| # | Risk | Check | Undo |
|---|---|---|---|
| 1 | Behaviour changes of original levels: every placed type moved by a sub-pixel y (see the table in section 4) and the 27 AO bound Sligs moved in x (their x is now snapped in their own camera, not in the camera that made them; -11..+12). | `diff_d3_*.summary` against `placement_baseline/final`. | Revert the type's engine commit and reconvert (path version). |
| 2 | An older path (version below 23) is placed on load in the engine. A mod made with the old converter is placed, not rejected. | Loaded mines 9 (version 21) in the real engine: the log says it was placed and all 37 spawn rows equal the converted copy's. | None needed. |
| 3 | The commits of the floor series are not self-consistent. The rule table and the editor came first, each type's engine commit after. Bisect only at series boundaries (`bbbf2422f` to `c63386edc` is one series, `1637d2cd3` one, and so on). | `git log`. | n/a |
| 4 | Hanging Fleech is not placed (above). Scrab spawner's Scrab keeps its runtime x shift. | `PlacementTests`. | n/a |
| 5 | Door objects are left as they were (this is why the 1 px risk of the first version does not exist now). A door the user adds in the editor is not placed (no floor is looked for): its position is whatever the game's ray finds under it at spawn, as always. | Spawn dump: every door row identical in both games. | n/a |
| 6 | The editor flags objects the original data leaves without a floor (a data finding): AE: Fleech mudanchee_vault 7 (900,774), (925,774), (975,774); Fleech mudomo_vault 13 (475,256), (500,256); SlamDoor bonewerkz 9 (1350,895). AO: Mudokon monsaic_lines 2 (7624,673) (the rectangle starts at the line, the game's diagonal missed it); Paramite paramonia_temple_escape 9 (269,1174) (it starts 19 px under its floor). | `EditorRoundTripAE/AO` assert exactly these. | n/a |
| 7 | The editor counts a platform made after an object as its floor (assumption 1), so an object standing where the converter put it next to a later lift is accepted either way (the check passes with or without the platforms). | `PlacementTests`. | n/a |
| 8 | Windows and CI are unverified: nothing here was built or run on Windows. The CRT rule was kept (shared code is in `editor_glue_dynamic_crt`, the editor links no engine object code). | The Windows CI job. | n/a |
| 9 | Leaf positions of the two AO wells that changed are written into the fields. | `leaf_check.py`: each of four wells (AE local full, AE express half, AO local half, AO express half; the AE ones with their rectangle cut down by hand) run twice in the game as a mod, with the old rectangle and 0 fields and with the new rectangle and the baked fields: every object, leaves included, in the same place at six frames. | Remove the bake in `PathPlacement.cpp`. |
| 10 | Image-less slots: the engine aborts loading when a neighbouring camera has no image (existing, not caused here). Floor lines run into brewery 8 (6,0) and (0,1) and mines 9 (4,5) from a neighbouring camera, so they can be walked into if they loaded; mines 9 (4,5) is the slot of the two position door. | Geometry only; not walked. | n/a |
| 11 | The editor flags nothing by itself for doors and wells; a door or well with two usable positions made by an edit is shown "not standing" until Snap to floor. | `PlacementTests`. | n/a |

## 4. Evidence

Reconverted from `original/` with the final code and dumped with the spawn dump (`build-editor/placement_baseline/d3_ae`, `d3_ao`, summaries `diff_d3_*.summary`):
every row of every type without a rule is identical (64 AE and 63 AO types). Doors and wells: identical in both games, including the authoring-fix door.
The rule for a placed row: x, scale, facing, animation, on-line and frame-1 on-line identical; y within the ray's quantisation (limit in the table) except the 27 AO bound-Slig
x rows. Per type (rows / identical / differ / largest y change):

| AE | rows | identical | differ | dy | | AO | rows | identical | differ | dy |
|---|---|---|---|---|---|---|---|---|---|---|
| slig / bound left / right | 182 / 90 / 77 | 31 / 21 / 5 | 151 / 69 / 72 | 0.0625 | | slig | 81 | 30 | 51 | 0.0625 |
| slog | 72 | 11 | 61 | 0.0625 | | bound left / right | 58 / 33 | 18 / 6 | 40 / 27 | x 11 / 12 |
| scrab | 35 | 0 | 35 | 0.0859 | | slog | 24 | 8 | 16 | 0.0625 |
| paramite | 84 | 37 | 47 | 0.0625 | | scrab | 32 | 0 | 32 | 0.0859 |
| mudokon | 379 | 56 | 323 | 0.125 | | paramite | 43 | 28 | 15 | 0.0625 |
| mine | 265 | 6 | 259 | 0.0625 | | mudokon / ring / lift | 110 / 11 / 1 | 31 / 7 / 0 | 79 / 4 / 1 | 0.0625 |
| uxb | 63 | 0 | 63 | 0.0312 | | uxb | 22 | 17 | 5 | 0.0625 |
| slurg | 122 | 2 | 120 | 0.0625 | | | | | | |
| lever | 335 | 22 | 313 | 0.0625 | | | | | | |
| crawling_slig | 23 | 0 | 23 | 0.0547 | | | | | | |
| greeter (+ detector, laser) | 21 each | 2 | 19 | 0.0625 | | | | | | |
| work_wheel | 114 | 3 | 111 | 0.0625 | | | | | | |
| mine_car | 4 | 0 | 4 | 0.0312 | | | | | | |
| slam_door | 268 | 44 | 224 | 0.0625 | | | | | | |
| fleech | 189 | 93 | 96 | 0.0625 | | | | | | |
| glukkon | 14 | 0 | 14 | 0.25 (79 px ray) | | | | | | |
| status_light | 321 | 308 | 13 | 0.156 (56 px ray) | | | | | | |

The tolerance used by the table tool is 0.09 and per type for the long rays: glukkon 0.32, status_light 0.23, crawling_slig 0.15, scrab 0.13, mudokon 0.14. No row is outside it
except the 27 AO bound-Slig x rows.

- **Interaction table, old and new** (922 AE and 269 AO rows): the placement changes the set of positions Abe can use something from for exactly the four authoring-fix objects (from two positions to one) and
  nothing else. Door lines-up-on-x and exits: unchanged.
- **Round trip.** Every converted path of both games opens in the editor and saves to the identical json (end bit of `tlv_flags` and the map size fields aside); placement is
  stable (placing a placed rectangle changes nothing); an unedited original flags only the objects in risk 6.
- **Replay-style tests** pass on the converted copies after each batch.
- **Door exits in the game** (placed levels; `door_exit_check.py`): AO: 18 of 19 long-wait exits at the model's place; the remaining one (paramonia_temple_escape 9, camera 13, door 1) reads
  (440,318) at 12 and 30 frames after the exit, the model is (440,319), and Abe walks away afterwards. AE: barracks 1 (two doors) and mudomo_vault 1 exit where the model says;
  mudanchee_vault 6 door 1 exits at the upper of two doors with the same id (the game takes the first), as it does on the original data. AE mines 2: see section 7.
- **Doors, one grid position beside:** 43 of 49 stayed outside (the 6 others were an FMV door that started to enter, a ramp scale change, a fall without a floor and jumps).
- **Wells run at with Up held** (AO, 8 wells): two were entered, six run past; no before/after comparison exists (the old rectangles are the same width as the new ones, the rules
  differ for four objects only).

## 5. What stays runtime-placed, and why

- **Scrab made by a Scrab spawner**: the spawner's grid shift to the left or right is decided while the game runs; the spawner's own rectangle is not placed.
- **Hanging Fleech**: section 2, assumption 7.
- **FallingItem**: its start depends on the camera's top (the game's own camera at spawn); not a function of the level data.
- **AO Dove (45 of 48)**: random positions; **AO chant particle** (mudokon "sit_chant" particle), **AO main menu controller**: no position of their own or runtime.
- **Children of other objects**: ropes of a lift or pull ring, the laser of a motion detector or greeter, a boom machine's pipe, door flames: made from their parent at its position.
- **Lift start state** and anything that depends on a switch at spawn: state, not a position.

## 6. What this round did not do

These were asked for and are **not implemented**; the rules are verified and written down in `PLACEMENT_TYPE_RULES.md`.

- Track-line types (moving bomb, flying slig, bat, sling mudokon, paramite web line): a position on a track line from a ray along the rectangle.
- Field-dependent types (drill, security door, glukkon switch, pull ring rope, lift point and its rope, meat saw, motion detector): the security door, glukkon switch and motion
  detector take their position from their own fields (nothing to place); drill, pull ring rope and meat saw are fixed offsets that can be baked.
- Sprites: Door is not drawn (its animation depends on the level's theme, which the editor does not look up); the other types that are drawn use the placed anchor.

## 7. Open questions

1. Should a door added in the editor be placed (rectangle with its bottom on the floor, one grid wide)? It cannot be without the y fraction of the game's long ray or a one pixel shift of drawn doors.
2. AE mines path 2 doors play FMVs. With `draw 0` they never finish headless. With drawing on (`DOOR_DRAW=1`) the movie plays through, and the one door run that way (mines 2, camera 18, door 0) left Abe at (3312, 2020) in camera 31, which is not the position the exit model gives, and is the same spot every other mines 2 FMV door ended at in the earlier runs. I did not find why (the doors are identical in the dump and the exit code is unchanged by this work), so these exits are not confirmed. The AO door that was still moving was read properly: Abe is at (440,318) 12 to 30 frames after the exit, the model says (440,319).
3. The sample of AO wells run at is small and not before/after.
4. Commit `6b9ac1016` carries the `Co-Authored-By` trailer twice (harmless).
5. Sub-pixel: `y` of placed Sligs and others is the line's y, the original game's hit was cut by up to length/256. Visible only as sub-pixel; the truncation of the drawn y can differ by one pixel row in
   a few rows. Not measured on screen.
