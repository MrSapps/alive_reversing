# Placement as level data: review

Written for the person who reviews Stage 8 of `REFACTOR_PLAN.md`. Every number here was measured on the converted copies of the original AE and AO data
(`/home/snake/dev/editor_game_data`), by the tools in `Source/Tools/placement_baseline/`. Where something was reasoned and not measured it says so.

Branch `editor-work`. The commits of this work run from `acfc08f0d` (platforms in one function) to the last one before this document.

## 1. What was implemented (final state, 2026-11-28)

**In one paragraph.** The converted original levels are not rewritten and the game is not changed. Every object's rectangle in the converted data is the one the original game had (the
converter changes the one side of the four authoring-fix objects, below, and nothing else), and the game's object constructors are the pre-Stage-8 code: each finds its floor with the ray
it always cast and puts x on the grid as it always did. The spawn dump, the pixel rows and 27 cameras of screenshots equal the original's, and so do the exits of the doors tested
(section 4). What Stage 8 adds is knowledge, in shared code that the converter, the editor and the tests all use: **`Placement` knows exactly what the game will do with a rectangle as it is**
(`StandingOf`, `CheckStanding`), and, when the user adds, moves or resizes an object, **makes the rectangle the game's own rule puts on the floor shown** (`Place`). So the editor places and
checks what the user edits and leaves every original as it was authored.

**What the editor does.**

- `Placement::Place(rule, rect, ...)`: a rectangle as dropped or edited gives the rectangle the game's ray will find the floor from. The ray starts at the rectangle's top, as the game's
  does (the bottom of an original can be anywhere and is not looked at). x is what the rule makes the thing's x from the left, middle or offset and is put on the grid if the rule snaps; the
  bottom is on the floor the ray finds below; the top is as far above as the rectangle is tall, but no further than the ray reaches. **A rectangle taller than its type's ray is made shorter
  when it is placed** (the bottom stays on the floor): a Slig's ray is 24 long, so a 40 tall rectangle becomes 23 tall. **An object a user places must have a floor within the type's reach
  below its top**; with none it stays where it was dropped and is flagged. A Mudokon (its ray runs corner to corner of the rectangle) is placed with its bottom 2 below the floor so the
  diagonal crosses it; a status light has the middle of its rectangle one above where its 56 long ray reaches the floor.
- **A door a user places** gets its bottom **5 below the floor** under its middle, not on it: Abe's exit from a door is a ray from the TLV's top to its bottom, cut towards its start by up to
  its length / 256, so where the bottom is changes the y he comes out at. Original doors end 5 below their floor most often (AE 289 of 452, AO 82 of 137; the range is 1 to 15), so 5 gives a placed door
  the exit behaviour of an original one.
- `Placement::CheckStanding`: what the game would do from this rectangle, with a pixel of slack (a floor one beyond the ray, or one just above the top, is not a flag). An unedited original
  is never flagged except where the original data itself leaves the thing without a floor (section 3, risk 6): the editor says "no floor" for exactly those. The editor flags an object whose
  floor a later edit moved out of the game's reach, and never moves it by itself; Edit > "Snap to floor" does, as one undo step. A door is flagged when the long ray finds no floor or the
  floor is below its bottom. Where the rectangle's bottom is does not matter for a floor-standing thing.
- `Placement::StandingOf`: where the game will put the thing from a rectangle (x after the grid snap, y the floor's whole number). The rectangle's bottom centre is not that, so display code
  should ask this.

| Part | Where |
|---|---|
| Exact copy of the game's raycast, shared by the engine and the editor | `relive_lib/CollisionRaycast.*` (`Collisions::Raycast` delegates to it) |
| The rules | `Placement::RuleFor(game, tlvTypeName, facts)`; `Placement::PlaceOriginal` (the converter and the upgrade of an older path: says whether there is a floor, returns the rectangle as it is), `Placement::Place` (the editor, idempotent), `CheckStanding`, `StandingOf` |
| Platforms (trap doors and lifts as floor lines, in the order the game made them) | `Placement::PlatformsOf`; a lift is made at its start point's top by the first of its TLVs |
| A whole path | `PathPlacement::PlaceOriginals`, `UpgradeToCurrent` (path json version 25: an older path gets its report and the authoring fixes, no rectangle is rewritten) |
| Spawn in the engine | each constructor as before Stage 8; nothing placement specific |
| Editor | `Model` places an object when it is added, moved or resized; a flag (magenta outline and tooltip) says when an object has no floor the game would find; Edit > "Snap to floor" |
| Report and authoring-fix table | `PathPlacement::Report`, `placement_report.tsv` next to every `path.json`, `kAuthoringFixes` |

**What the converter changes in the data:** `path_version`, and the four authoring-fix objects (below). `tree_diff.py` compares all 191 converted `path.json` with the originals and lists every
differing field: that is all (the fix objects' one rectangle edge, two leaf positions).

- Authoring fixes: AE mines 9 door `{09010BE0}` (left edge 1750 to 1754), AO monsaic_lines 3 door `{03020088}`, AO scrabania 9 express well `{09080898}` and scrabania_temple 9 local well
  `{0909088C}` (right edges in): one side is cut so that exactly one grid position can use each (Abe can use them from two positions in the original data; the door object is at one). The two
  wells' leaf positions are written into their fields (the game would work them out from the rectangle, which moved).
- The converter stops if another door or well can be used from more than one position, or the rule and the table disagree.

**Types the editor places** (the rule is in `Placement::RuleFor`): Slig, Slog, Scrab, Paramite, Mudokon (AE, and AO with ring and lift Mudokons), Mine (AE; AO is a fixed offset), UXB, Slurg,
Lever (AE; AO is a fixed offset), CrawlingSlig, Greeter, WorkWheel, MineCar, SlamDoor, Fleech (not a hanging one), Glukkon, StatusLight, doors; wells are only cut down (their picture hangs off the
rectangle's top left).

**The one engine difference:** a door with no floor under it is made at its rectangle's bottom with a logged warning instead of aborting ("Door is floating in the void"). `Door.cpp` reproduces
the old ray's value bit for bit (checked on all 590 door rows) and does not read the rectangle's bottom except in that fallback.

**Not placed, in the engine as it was** (the reason for each is in section 5): hanging Fleeches, a Scrab made by a spawner, falling items, AO doves, the AO chant particle, the AO menu, children of
other objects, the track-line types (section 5) and the types whose position already is a pure function of their own fields.

**Considered and rejected, so that the user can revisit either:**

1. *True baking* (the first version): the converter rewrote each floor-standing thing's rectangle so its bottom centre was where it stands (whole numbers, x on the grid) and the engine spawned it
   there with a short ray. The ray's start (the authored top) and the unsnapped x it was cast at were gone, so the game's y (the ray's hit, cut towards its start by up to length/256) could not be
   reproduced: **2,018 of 4,896 AE and 269 of 2,477 AO objects were drawn on another pixel row**, and a door on 96 (AE 92, AO 4).
2. *Bottom on the floor* (the second): the converter changed only the bottom edge of the rectangle to the floor its ray finds, and the game cast its old ray again. The spawn dump, the pixel rows
   and 27 cameras were identical. But a door's bottom is read at run time: **Abe's exit y after a door is a ray from the TLV's top to its bottom** (AE `Abe.cpp:7127`, AO `Abe.cpp:9185`), cut
   by up to length/256, and with the bottom on the floor the ray ends on the line and the cut vanishes: Abe stood at (3687, 1960) after the AE mines 2 camera 18 door where the original puts him at
   (3687, 1959), and `door_exit_y.py` models 380 of 452 AE and 102 of 137 AO doors as a row off. Other run-time readers of an object's TLV bottom (Abe's overlap tests with levers, mines...)
   were not checked. Since the game gained nothing from the bottom, the data is not rewritten.

**Tests that guard it:** `Placement*` and `PathPlacement*` in `relive_lib_tests`; the strict round trip of every converted path (`EditorRoundTripAE/AO`, which also asserts the exact list of objects an
unedited original may flag: section 3, risk 6); `EditorModelTests`, `EditorAutomationTests`, `GridPlacementTests`, `placement_rules_py`; the six replay-style tests (`automation_restart_path_slam_door`,
`automation_restore`, `automation_determinism`, `bot_goto_ae`, `bot_goto_ao`, `bot_replay`) on the converted copies. The four failures of `relive_lib_tests` (`BotFart`, `BotVault`) are known and unrelated.

## 2. Assumptions, each with the alternative

1. **A platform counts as a floor by creation order when converting, always in the editor.** A trap door or lift made after an object was not a floor for it in the original
   game. The converter's report reproduces that (it says "no floor" for the original game's view), the editor counts every platform (so a thing dropped on a trap door stands on it, and the five
   Fleeches that fell through a later trap door in the original levels are not flagged). One function with a flag. Alternative: the editor also keeps the order (confusing for a user).
2. **"One grid position", not one cell; height not constrained.** Used for doors and wells.
3. **Originals are not rewritten, doors included.** Alternatives, both tried: baking (section 1) and the bottom on the floor (section 1): each changed what the game draws or does. **Wells are left
   alone** because an AO well's picture hangs off the top left of its rectangle (85 of the 89 AO wells draw one), so moving it would move the picture.
4. **The authoring-fix table decides nothing the rule does not.** It asserts: the four objects, the position each keeps. The converter stops if another object can be used from
   more than one position, or if the rule and the table disagree. Alternative: no table, only the rule (silent if the data changes).
5. **A well's leaf position is baked into its fields** when its rectangle changes (the game works it out from the rectangle when the fields are 0): the two AO fix wells. Alternative: leave it to the
   rectangle (leaves would move by up to 12 px).
6. **Image-less camera slots** (brewery 8 and 10, feeco_depot 8, 10 and 13/14, mines 9 slot (4,5)): treated as unused slots of the original data. Their objects convert like any
   other. No image was added to the data. The data copy holds three blank images only so that the dump can load them; they are not in any commit.
7. **A hanging Fleech is not placed.** Its tongue hangs from the middle of its rectangle and the Fleech is at the left of it.
8. **Mudokon in the editor uses a vertical ray to find the floor, the game a diagonal one.** `CheckStanding` uses the game's; `Place` makes a rectangle whose diagonal crosses the floor
   (bottom 2 below it).
9. **A placed door ends 5 below its floor** (the most common distance in the originals; see section 1).

## 3. Risks and how to check or undo them

| # | Risk | Check | Undo |
|---|---|---|---|
| 1 | Behaviour changes of original levels: none measured. Every converted `path.json` equals the original's but for `path_version`, the four authoring fixes and the two leaf positions. The spawn dump equals the baseline on every row and field in both games, including the 27 AO bound Sligs. | `tree_diff.py`; `dump_diff.py` against `placement_baseline/final`; `audit_pixel_rows.py` (0 of 4,896 AE, 0 of 2,477 AO objects on another pixel row or column); `compare_shots.py` (27 cameras, 2 frames each, 0 differing pixels); door exits (section 4). | n/a |
| 2 | An older path (version below 25) is upgraded on load in the engine and the editor: its report and authoring fixes, no rectangle is rewritten. | `PlacementTests` (`AnOldPathIsUpgradedOnceAndThenLeftAlone`). | None needed. |
| 3 | The engine commits of the first and second versions are in the history and were reverted: do not bisect inside the series (`bbbf2422f` to `c63386edc`, `1637d2cd3`, `6b9ac1016` to `bdde792b4`, `b9b512943`). | `git log`. | n/a |
| 4 | Hanging Fleech is not placed (above). Scrab spawner's Scrab is not placed. | `PlacementTests`. | n/a |
| 5 | A door in a level with no floor under it is made at its rectangle's bottom with a warning (the old game aborted). | `Door.cpp`. | Put `ALIVE_FATAL` back. |
| 6 | The editor flags objects the original data leaves without a floor (a data finding): AE: SlamDoor bonewerkz 9 (1350,919), "No floor within 24 below". AO: none. (The first version also flagged five AE Fleeches, a Mudokon and a Paramite; under this rule they are not.) | `EditorRoundTripAE/AO` assert exactly this. | n/a |
| 7 | The editor counts a platform made after an object as its floor (assumption 1). | `PlacementTests`. | n/a |
| 8 | Windows and CI are unverified: nothing here was built or run on Windows. The CRT rule was kept (shared code is in `editor_glue_dynamic_crt`, the editor links no engine object code). | The Windows CI job. | n/a |
| 9 | Leaf positions of the two AO fix wells are written into the fields. | `leaf_check.py`: each of four wells run twice in the game as a mod, with the old rectangle and 0 fields and with the new rectangle and the baked fields: every object, leaves included, in the same place at six frames. | Remove the bake in `PathPlacement.cpp`. |
| 10 | Image-less slots: the engine aborts loading when a neighbouring camera has no image (existing, not caused here). | Geometry only; not walked. | n/a |
| 11 | A door added or moved in the editor is placed (bottom 5 below the floor under its middle, cut down to one position); with no floor under it, or a floor below its bottom, it is flagged. A well is only cut down; a floorless well is not flagged. | `PlacementTests`. | n/a |
| 12 | The editor draws a placed thing at the bottom centre of its rectangle (`SpritePlacement`), which is not where the game puts it (a Slig is at its rectangle's left, an original's bottom is anywhere). It should draw at `Placement::StandingOf`. | Display only; the other branch. | n/a |
| 15 | Not covered by the placed-objects test: a trap door in the AO path (it has lifts only), a map edge camera that has an image (the edge camera had none in every path used), objects that can only be made from another object's spawn (children). | `placed_objects_in_game.py` summary. | n/a |
| 13 | Run-time readers of a TLV's bottom were found for doors (Abe's exit ray) and not looked for elsewhere: originals are not rewritten, so none can differ; an object the user places gets a rectangle whose bottom is on the floor (floor types) or 5 below it (doors). | `door_exit_y.py`. | n/a |
| 14 | Screenshots of a script under heavy CPU load were not deterministic (1 in 6 runs got the frame after the one asked for): the game skips drawing a frame that takes long and a screenshot waits for the next drawn one. The world state (hash_log, 116 runs) was identical in every run; the old engine does it too. A script now runs with the frame skip off (`Engine.cpp`); 60 of 60 runs identical with 8 CPU burners. | `build-editor/determinism`. | n/a |

## 4. Evidence

Reconverted from `original/` with the committed code (path version 25), spawn dump (`build-editor/placement_baseline/e4_ae`, `e4_ao`):

- **Converted data against the original** (`tree_diff.py`, 191 `path.json`): the only differences are `path_version` (191 files), the four authoring-fix rectangles (AE mines 9 door left edge, AO monsaic_lines 3
  door, scrabania 9 express well and scrabania_temple 9 local well right edges) and those two wells' `leaf_x`/`leaf_y`.
- **Spawn dump:** AE 7,778 rows and AO 3,305 rows identical to `final` on every row and every field, no tolerance (the three AO `menu` rows are not covered by the harness).
- **Pixel rows:** `audit_pixel_rows.py`: 0 of 4,896 AE and 0 of 2,477 AO objects drawn on another pixel row or column.
- **Screenshots:** `compare_shots.py`, old engine (before Stage 8, `build-editor/old_relive/relive`) on `original/` against this engine on the converted data, two frames per camera: 14 AE and 13 AO
  cameras chosen for the most placed types (all 20 AE placed types are covered; AO's 13) and AO monsaic_lines 1 camera 3, 0 differing pixels.
- **Door exits** (`build-editor/door_exits/run.py`; Abe started on the floor at a door, Up held, the movie skipped with `hold confirm`, his camera and position read 80 frames after): 28 doors,
  the 8 of AE mines path 2 (the six with a movie among them) and 10 random doors of each game: the old engine on `original/`, the new engine on `original/` and the new engine on the converted data
  give the same camera, x and y for every door (21 full scale, 7 half scale: the old engine has no `start ... half`, so those compare the new engine on the two data sets). The camera 18 door of mines 2 that
  put Abe at 1960 with the bottom on the floor puts him at 1959 again.
- **Objects placed in the editor end up in the game where the editor says** (`Source/Tools/placement_baseline/placed_objects_in_game.py`, opt-in: it needs the converted data, the editor and the engine, so it is
  not in ctest). For every placed type of each game (the levels that hold them: AE brewery, mudanchee_vault, mines, mudomo_vault; AO paramonia_temple, stock_yards), at full and half scale where the type has a
  scale, a real converted path gets its own slope and flat floors of both scales added (the converted data has no slope), is opened in the offscreen editor and each object is added (from a real object of
  the type) a little off and moved (`add_object` and `move_object` automation commands: the model calls the add dialog and a drag make) to: a flat floor, the start of a floor line, a slope, a synthetic flat
  floor, a trap door, a lift, where there is no floor, and the map edge. The editor's `StandingOf` (x, y as the game's fixed point holds it, found or not) is saved with the path, the path is put in a
  symlinked copy of the data and `spawn_record` runs the camera of every object. **x and y identical to the fixed point (y to 1/10000), and the game on a line exactly where the editor found a floor.**
  Positions tried, AE (full and half scale): flat floor 34, floor line start 34, slope 32, synthetic flat 32, no floor 32, trap door 18, lift 16, map edge 34 (33 untestable: the camera at the map's edge
  has no image, so the game cannot start it); AO: flat floor 18, floor line start 18, slope 18, synthetic flat 18, no floor 18, lift 8, map edge 18. No trap door in the AO path.

  | type | AE tried | agree | no floor, same in the game | untestable (edge) | mismatch | AO tried | agree | no floor, same in the game | mismatch |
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

  (A Slog of AE looks at the foreground floor whatever its scale, so a half scale one over a background floor has none in the editor and in the game; AE and AO doors are compared with the level's Barracks and
  Bonewerkz adjustments and the TLV's offsets added to the editor's number.) **The test found one bug in the rule table, fixed:** an AE or AO Scrab's x is put on the grid when it finds a floor (OnFloor, then
  ToStand ends with MapFollowMe, AliveLibAE/Scrab.cpp:3297, AliveLibAO/Scrab.cpp:388); the rule said it never snaps, which held for the originals only because they were authored on the grid. A Scrab put
  at x 1005 was at 1012 in the game and 1005 in the editor; `StandingOf` and `Place` now snap it when a floor is found (`FloorRule::mSnapOnlyWithFloor`).
- **A door pair put in the editor** (one door in each of two cameras, each on a flat floor clear of everything else; Abe started at the first, Up held, the movie skipped): he comes out of the second at
  y 459.0 (AE, floor 460) and 280.0 (AO, floor 281), the same as through the pair with the geometry of an original door (24 tall, the bottom 5 below the floor), and **one pixel lower (460.0 and 281.0)
  through the pair with the bottoms on the floor**, the rejected rule: the editor's bottom 5 below the floor does what an original door does.
- **Interaction table, old and new** (922 AE and 269 AO rows): exactly the four authoring-fix objects differ (from two usable positions to one) and nothing else.
- **Round trip.** Every converted path of both games opens in the editor and saves to the identical json (end bit of `tlv_flags` and the map size fields aside); placing a placed rectangle changes
  nothing; an unedited original flags only the object in risk 6.
- **Replay-style tests** pass on the converted copies.
- **Wells run at with Up held** (AO, 8 wells): two were entered, six run past; no before/after comparison exists (the four fix wells aside the rectangles are the originals).

## 5. Types the game still places itself, or that need no placing, and why

For each type: baked (a rule in `Placement::RuleFor`), already data, or left runtime.

| Type | Result | Why |
|---|---|---|
| Floor group (section 1), doors, AO Mine and Lever | baked | the constructor's raycast or arithmetic is in the rectangle now |
| Wells | left as authored (cut down for two) | AO draws a background animation at the rectangle's top left; leaf position written into the fields where the rectangle changed |
| Hanging Fleech | left runtime | its tongue hangs from the middle of the rectangle, the Fleech is at the left of it; re-centring moves the tongue by up to 12 px |
| Scrab made by a spawner | left runtime | the spawner's grid shift to the left or right is decided while the game runs |
| FallingItem | left runtime | its start depends on the top of the camera that is current |
| AO Dove (45 of 48), AO chant particle, AO main menu controller | left runtime | random or no position of their own |
| Children (ropes of lifts and pull rings, a motion detector's or greeter's laser, a boom machine's pipe, door flames) | left runtime | made from the parent at the parent's position |
| Moving bomb, flying slig, bat, sling mudokon, paramite web line | left runtime | the constructor's job is to find the track line the object then follows (a ray along the rectangle's diagonal, the first track line it hits), and the position is that line's first end point, or the hit point on it (a quantised value like 5421.96875, not a whole number). Where track lines meet at an end point a lookup from the end point can pick another line than the diagonal did and change the route; the hit points cannot be written into whole-number rectangles without moving the object. Rules verified in `PLACEMENT_TYPE_RULES.md` |
| Security door, glukkon switch, motion detector flare | already data | the position is in the TLV's own fields (`xpos`/`ypos`, `device_x`/`device_y`); the rectangle is only a trigger area |
| Drill, pull ring rope, meat saw, boom machine, bone bag, status light with `ignore_grid_snapping` (fixed offsets) | already data | the position is plain arithmetic of the authored rectangle (left + 12, bottom - offset, ...); nothing is looked up, so there is nothing to move into data without rewriting authored rectangles |
| Lift (and its rope), trap door | already data | made at the start TLV's top; platform lines are built from the rectangles by `PlatformsOf` |

## 6. Sprites in the editor

Drawn at the placed position (the bottom centre of the rectangle): Slig, Slog, Mudokon, Scrab, Paramite, Mine, Greeter, CrawlingSlig, Fleech (not hanging), Glukkon (by its type), BoomMachine, BoneBag,
FlyingSlig, and **Door**. A door's animation is `animations/doors/<theme>/Door_Open` (or `Door_Closed` for a closed start) where the theme is a field of the door TLV
(`Path_Door::mTheme`, as `Door.cpp:37-38` loads it), at the snapped middle of its rectangle (AE/AO snap as the game does, AO relative to the camera) and 12 * scale above the bottom, plus the Barracks
(14 * scale) and Bonewerkz (10 * scale) adjustments by theme and the TLV's offsets. The Barracks adjustment does not apply to the three barracks paths that are overlay 108; the editor cannot know
and draws their doors 14 px low. A door with a theme that has no picture shows the error outline. Everything else stays a rectangle with its name.

## 6b. AO well graphics into the camera's well layer (investigated, not done)

The user asked for the AO well pictures to be composited into the camera's `fg_well` / `bg_well` image, as AE has them, so an AO well's rectangle no longer has to keep its top left. What was found:

1. **The pictures.** 85 of the 89 AO wells have a background animation (`anim_id` != 0; 4 are invisible), 84 distinct `BG_Well<n>` animations (one is shared by two wells). 83 are a single static frame (PC sizes like 87x82; frame offsets in level units, the
   picture's width is `sprite_width * 23 / 40` level units, y is 1:1), **two animate** (BG_Well9, 8 frames, anim id 3052, scrabania path 1 camera 1 at (4665,720); BG_Well54, 7 frames, anim id 1200, paramonia path 1 camera 1 at (290,659)).
   The animated ones would have to stay as they are (an exception).
2. **Drawing order.** The animation is on render layer `eLayer_Well_23` (full) or `eLayer_Well_Half_4` (half): `AO::Well::WellLocal_Init` and `WellExpress_Init`. `FG1::VRender` puts the camera's `fg_well` and `bg_well` images on the same two layers
   (`FG1.cpp:55-70`), RGB 127 (the animation's is 128, with no shadow zone colour), so both end up under Abe (layers 13 and 32), leaves (layers 3 and 22) and ropes. The order between a well
   animation and the FG1 well polygon inside one layer was not read. AO already uses the same `FG1` object as AE, but **none of the 89 AO well cameras has a `fg_well` or `bg_well` image today** (the
   few AO `*_fg_well.png` files belong to cameras without a well), so the converter would create them.
3. **Cross-camera.** By the camera cell (1024 x 480) none of the 85 pictures leaves its camera's cell; by the visible window it was not measured.
4. **Run time.** Nothing hides or moves the picture: the switch id only controls leaves, the tint is fixed (128, no shadow zone colour).
5. **What the experiment found (2026-11-29, `build-editor/well_px/`).** (a) The FG1 well layer is **not a picture layer**: `Sdl3Texture::FromMask` (and the OpenGL equivalent) turn an FG1 image into a *mask over the camera's own pixels* (black = not drawn); the layer re-draws camera pixels
   on `eLayer_Well_23` / `eLayer_Well_Half_4` so that they cover what is drawn below. So an AO well picture cannot be "put into" `fg_well`: it would have to be painted into the camera image itself, and the layer would be the mask of its pixels. (b) I drew scrabania path 9 camera 3 twice with the same
   script, once as it is and once with the AO well objects not drawing (a throwaway environment switch in `AO::Well::VRender`, not committed): two runs of the unchanged game are byte identical (0 differing pixels), and the second differs in 3455 pixels, which are the wells' pictures: that
   is an exact ground truth. (c) The pixels the animation draws are **not the sheet's pixels**: for `BG_Well84` the sheet has (8,8,8) where the screen has (24,16,8) over a camera pixel of (32,20,8), and the colour of the picture follows the camera pixel under it, so the draw is not an opaque copy
   of the sheet. The sheet is drawn through the renderer's true colour sheet path (tint, mask flags, blend); reproducing it in the converter means reproducing that path per pixel, and what lies under the well at run time (leaves, ropes below it) is part of the result. I did not find the formula.
   (d) Consequence: a converter that composites the sheet cannot be shown exact by reading the code alone. The route that can be exact is to take the pixels from the engine: draw each well camera with and without the wells (as in (b)) and bake the difference (the pixels and their mask)
   into the camera image and `fg_well` / `bg_well`, which is a headless tool step of its own, plus the pixel comparison for every well camera and Abe mid-well. That was not done.
6. **Not done, and why.** The compositing has to produce the animation's pixels in the layer image exactly (palette and mask, the 128 against 127 modulation, the order inside the layer), and the pixel comparison of every
   well camera, with Abe mid-way through a well, has not been built. I did not start it: a half done version would leave wells drawn twice or not at all. The consequence in this change: AO wells keep their rectangle (top left) as authored,
   cut down on one side only for the two fixed wells. If it is done, wells would follow the same rule as doors (bottom on the floor, one position), and AE wells could (their rectangle top left is not used, only the leaf position, which is baked).

## 7. Open questions

1. (Closed.) The 96 doors drawn one pixel row off and Abe's door-exit shift were both caused by rewriting rectangles; nothing is rewritten now.
2. The six AE mines path 2 doors with a movie: **answered.** The transition is an FMV that a script skips with `hold confirm 60` (a pad's confirm, back or pause skips it; the movie ignores the key that
   started it and runs at its own pace on the wall clock, so it never ended in 600 s because nothing skipped it). Their exits are read in section 4 and equal the old engine's.
3. The sample of AO wells run at is small and not before/after.
4. Commit `6b9ac1016` carries the `Co-Authored-By` trailer twice (harmless).
5. (Closed.) The game's own y is what it always was (its constructors are as before): nothing is sub-pixel different.
