# Placement as level data: review

Written for the person who reviews Stage 8 of `REFACTOR_PLAN.md`. Every number here was measured on the converted copies of the original AE and AO data
(`/home/snake/dev/editor_game_data`), by the tools in `Source/Tools/placement_baseline/`. Where something was reasoned and not measured it says so.

Branch `editor-work`. The commits of this work run from `acfc08f0d` (platforms in one function) to the last one before this document.

## 1. What was implemented (final state, 2026-11-28)

**In one paragraph.** The game's object constructors are back to their pre-Stage-8 code: each finds its floor with the ray it always cast, from the rectangle's left, right and top as
authored, and puts x on the grid as it always did. The game is therefore bit-identical to before, not just "close": every row and field of the spawn dump of the converted data equals the
baseline of the original data, and old and new engines draw 54 screenshots pixel for pixel the same. What Stage 8 adds is in the data and the editor: **for a floor-standing thing
the converter changes one number, the BOTTOM edge of its rectangle, to the floor its ray finds; left, right and top stay as authored.** The level thereby states "this thing stands on the
floor at y", which the editor shows, checks and keeps true when an object is added or moved. One piece of code does the working out, `Source/relive_lib/data_conversion/Placement.cpp`
(rules, one entry per type and game in `Placement::RuleFor`) and `PathPlacement.cpp` (a whole path json), built into the converter, into the editor (through
`editor_glue_dynamic_crt`) and into the tests.

**What the editor does.**

- `Placement::Place(rule, rect, ...)`: a rectangle as dropped or edited gives the rectangle the game's ray will find the floor from: x is what the rule makes the thing's x from the
  left, middle or offset and is put on the grid if the rule snaps; the bottom is on the floor the ray finds below; the top is as far above as the rectangle is tall, but no further
  than the ray reaches. **A rectangle taller than its type's ray is made shorter when it is placed** (the bottom stays on the floor): a Slig's ray is 24 long, so a 40 tall rectangle
  becomes 23 tall. **An object a user places must have a floor within the type's reach below its top**; with none it stays where it was dropped and is flagged.
  A Mudokon (its ray runs corner to corner of the rectangle) is placed with its bottom 2 below the floor so the diagonal crosses it; a status light has the middle of its rectangle one
  above where its 56 long ray reaches the floor.
- `Placement::CheckStanding`: what the game would do from this rectangle, with a pixel of slack (a floor one beyond the ray, one just above the top, or a bottom one off the floor is not a
  flag). An unedited original is never flagged for placement except where the original data itself leaves the thing without a floor (section 3, risk 6). The editor flags an object whose
  floor a later edit moved away, and never moves it by itself; Edit > "Snap to floor" does, as one undo step.
- `Placement::StandingOf`: where the game will put the thing from a rectangle (x after the grid snap, y the floor's whole number). The rectangle's bottom centre is no longer that
  (left, right and top are as authored), so display code should ask this.

| Part | Where |
|---|---|
| Exact copy of the game's raycast, shared by the engine and the editor | `relive_lib/CollisionRaycast.*` (`Collisions::Raycast` delegates to it) |
| The rules | `Placement::RuleFor(game, tlvTypeName, facts)`; `Placement::PlaceOriginal` (the converter and the upgrade of an older path), `Placement::Place` (the editor, idempotent), `CheckStanding`, `StandingOf` |
| Platforms (trap doors and lifts as floor lines, in the order the game made them) | `Placement::PlatformsOf`; a lift is made at its start point's top by the first of its TLVs |
| A whole path | `PathPlacement::PlaceOriginals`, `UpgradeToCurrent` (path json version 24; an older path is placed again, in memory, by the engine's loader and by the editor on load) |
| Spawn in the engine | each constructor as before Stage 8; nothing placement specific (the shared helper `SpawnAtPlacedPosition` of the first version is gone) |
| Editor | `Model` places an object when it is added, moved or resized; a flag (magenta outline and tooltip) says when an edit moved its floor away; Edit > "Snap to floor" |
| Report and authoring-fix table | `PathPlacement::Report`, `placement_report.tsv` next to every `path.json`, `kAuthoringFixes` |

**Types placed** (the rule is in `Placement::RuleFor`):

- Floor rule, both games where the type exists: Slig, Slog, Scrab, Paramite, Mudokon (AE, and AO with ring and lift Mudokons), Mine (AE; AO is a fixed offset), UXB, Slurg,
  Lever (AE; AO is a fixed offset), CrawlingSlig, Greeter, WorkWheel, MineCar, SlamDoor, Fleech (not a hanging one), Glukkon, StatusLight. The bottom goes to the floor, except for
  Mudokon and StatusLight (the whole rectangle stays: the ray uses all of it) and an original whose floor is at or above its top (no bottom can be put on it).
- Fixed offset (no floor looked for, the constructor puts the thing at an offset from the rectangle, which is left as authored): AO Mine, AO Lever.
- Doors: left, right and top as authored (but for the one cut below); the bottom is the floor under the middle of the rectangle. 414 of 452 AE doors and 136 of 137 AO doors have
  their bottom moved. One AE door's left edge and one AO door's right edge move in (the authoring fixes). The door constructor casts the long ray it always did, but from the
  camera cell of the TLV (not "the current camera"), through the shared `CollisionRaycast`; with no floor it puts the door at the rectangle's bottom and logs a warning
  (it used to abort with "Door is floating in the void").
- Wells (AO draws a background animation at a well's top left, so a well is a fixed-offset thing): left as authored, cut down on one side only if more than one grid position can use
  it: two wells.

**The one engine difference left:** a door with no floor under it is made at its rectangle's bottom with a logged warning instead of aborting. Nothing else in the game differs: the constructors are the
pre-Stage-8 ones, and `Door.cpp` reproduces the old ray's value bit for bit (checked on all 590 door rows).

**Not placed, in the engine as it was** (the reason for each is in section 5): hanging Fleeches, a Scrab made by a spawner, falling items, AO doves, the AO chant
particle, the AO menu, children of other objects, the track-line types (section 5) and the types whose position already is a pure function of their own fields.

**The first version, and why it was dropped.** It baked the placement into the rectangle: every floor-standing thing's rectangle was rewritten so its bottom centre was where the
thing stands (whole numbers, x on the grid), and the engine spawned it there with a short ray. That is the cleaner data, and the engine would have lost a raycast per object. But the
ray's start (the authored top) and the unsnapped x it was cast at were gone, so the game's y (the ray's hit, cut towards its start by up to length/256) could not be reproduced, and
2,018 AE and 269 AO objects (of 4,896 and 2,477) were drawn on another pixel row, and a door on 96 (AE 92, AO 4). Converted original levels must look pixel-identical, so true baking with
whole-number rectangles was rejected; "bottom on the floor, the rest as authored" keeps the statement the editor needs and loses nothing.

**Tests that guard it:** `Placement*` and `PathPlacement*` in `relive_lib_tests`; the strict round trip of every converted path (`EditorRoundTripAE/AO`, which also asserts the exact list of
objects an unedited original may flag: section 3, risk 6); `EditorModelTests`, `EditorAutomationTests`, `GridPlacementTests`, `placement_rules_py`; the six replay-style tests
(`automation_restart_path_slam_door`, `automation_restore`, `automation_determinism`, `bot_goto_ae`, `bot_goto_ao`, `bot_replay`) on the converted copies. The four failures of
`relive_lib_tests` (`BotFart`, `BotVault`) are known and unrelated (they fail on the branch's base too).

## 2. Assumptions, each with the alternative

1. **A platform counts as a floor by creation order when converting, always in the editor.** A trap door or lift made after an object was not a floor for it in the original
   game. The converter reproduces that (so the original levels keep their behaviour), the editor counts every platform (so a thing dropped on a trap door stands on it). One
   function with a flag. Alternative: the editor also keeps the order (confusing for a user), or the converter counts every platform (changes about 70 original objects (AE Mudokon 55, Fleech 6, Slog 2; AO Mudokon 1, Scrab 4)).
2. **"One grid position", not one cell; height not constrained.** Used for doors and wells.
3. **Doors get their floor, nothing else.** Left, right and top as authored, the bottom is the floor. Alternative: the plan's "doorway rectangle one grid position wide" (moves every
   door's left and right, no gain for the game). **Wells are left alone** because an AO well's picture hangs off the top left of its rectangle (85 of the 89 AO wells draw one), so moving it
   would move the picture. Alternative: place them like doors; rejected for that reason.
4. **The authoring-fix table decides nothing the rule does not.** It asserts: the four objects, the position each keeps. The converter stops if another object can be used from
   more than one position, or if the rule and the table disagree. Alternative: no table, only the rule (silent if the data changes).
5. **A well's leaf position is baked into its fields** when its rectangle changes (the game works it out from the rectangle when the fields are 0). Alternative: leave it to the
   rectangle (leaves would move by up to 12 px for the two AO wells).
6. **Image-less camera slots** (brewery 8 and 10, feeco_depot 8, 10 and 13/14, mines 9 slot (4,5)): treated as unused slots of the original data. Their objects convert like any
   other. No image was added to the data. The data copy holds three blank images only so that the dump can load them; they are not in any commit.
7. **A hanging Fleech is not placed.** Its tongue hangs from the middle of its rectangle and the Fleech is at the left of it; a bottom on the floor would be wrong for it.
8. **Mudokon in the editor uses a vertical ray to find the floor, the game a diagonal one.** The converter uses the game's and keeps the rectangle; `Place` makes a rectangle whose
   diagonal crosses the floor (bottom 2 below it).
9. **The placed fact is the floor's whole number y (rounded); the game's own y is the ray's hit, which is what it always was** (cut towards the start by up to length/256), so the fact and
   the game's y can differ by under a pixel; the editor allows a pixel.

## 3. Risks and how to check or undo them

| # | Risk | Check | Undo |
|---|---|---|---|
| 1 | Behaviour changes of original levels: none measured. The spawn dump of the converted data equals the baseline on every row and field, in both games, including the 27 AO bound Sligs. | `dump_diff.py` against `placement_baseline/final`; `audit_pixel_rows.py` (0 of 4,896 AE, 0 of 2,477 AO objects on another pixel row or column); `compare_shots.py` (27 cameras, 2 frames each, 0 differing pixels). | n/a |
| 2 | An older path (version below 24) is placed on load in the engine. A mod made with the old converter is placed, not rejected. | Loaded mines 9 (version 21) in the real engine: the log says it was placed. | None needed. |
| 3 | The engine commits of the first version are in the history and were reverted by the last commit: do not bisect inside the series (`bbbf2422f` to `c63386edc`, `1637d2cd3`, `6b9ac1016` to `bdde792b4`). | `git log`. | n/a |
| 4 | Hanging Fleech is not placed (above). Scrab spawner's Scrab is not placed. | `PlacementTests`. | n/a |
| 5 | A door in a level with no floor under it is made at its rectangle's bottom with a warning (the old game aborted). | `Door.cpp`. | Put `ALIVE_FATAL` back. |
| 6 | The editor flags objects the original data leaves without a floor (a data finding): AE: Fleech mudanchee_vault 7 (900,800), (925,800), (975,800); Fleech mudomo_vault 13 (475,280), (500,280); SlamDoor bonewerkz 9 (1350,919), all "No floor within 24 below" (the Fleeches' floor is a trap door the game made after them, so they fall). AO: none (the Mudokon and Paramite flagged by the first version no longer are: a Mudokon keeps its rectangle, a Paramite's rule has its own start). | `EditorRoundTripAE/AO` assert exactly these. | n/a |
| 7 | The editor counts a platform made after an object as its floor (assumption 1), so an object standing where the converter put it next to a later lift is accepted either way. | `PlacementTests`. | n/a |
| 8 | Windows and CI are unverified: nothing here was built or run on Windows. The CRT rule was kept (shared code is in `editor_glue_dynamic_crt`, the editor links no engine object code). | The Windows CI job. | n/a |
| 9 | Leaf positions of the two AO wells that changed are written into the fields. | `leaf_check.py`: each of four wells run twice in the game as a mod, with the old rectangle and 0 fields and with the new rectangle and the baked fields: every object, leaves included, in the same place at six frames. | Remove the bake in `PathPlacement.cpp`. |
| 10 | Image-less slots: the engine aborts loading when a neighbouring camera has no image (existing, not caused here). | Geometry only; not walked. | n/a |
| 11 | A door added or moved in the editor is placed (bottom on the floor below, cut down to one position); with no floor under it it is flagged. A well is only cut down; a floorless well is not flagged. | `PlacementTests`. | n/a |
| 12 | The editor draws a placed thing at the bottom centre of its rectangle (`SpritePlacement`), which is no longer where the game puts it (left, right and top are as authored: a Slig is at its rectangle's left, a Mudokon's rectangle is whole). It should draw at `Placement::StandingOf`. | Display only; the other branch. | n/a |
| 13 | **Abe's y after a door exit moved a pixel row for 380 of 452 AE and 102 of 137 AO doors.** The exit is a ray from the door TLV's top to its bottom (AE `Abe.cpp:7127`, AO `Abe.cpp:9185`), so its length is the TLV's height, and the hit is cut towards the start by up to length/256: with the authored bottom 4 below the floor the y is 359.97, with the bottom on the floor it is 360.0 (the ray ends on the line), and the whole number part differs. Seen in the game: AE mines 2 camera 18 door, Abe stands at (3687, 1959) in the old engine and (3687, 1960) in the new. `door_exit_y.py` lists the doors (a model of the fixed point cast). The spawn dump does not see it. | `door_exit_y.py`; `build-editor/fmv_doors`. | Not fixed. Options: give a door back its authored bottom (the data then does not say where the floor is), or have the exit cast to a length that reproduces the old cut (not recoverable from the new data: the old bottom is lost), or accept the one pixel. |
| 14 | Screenshots of a script under heavy CPU load were not deterministic (1 in 6 runs got the frame after the one asked for): the game skips drawing a frame that takes long and a screenshot waits for the next drawn one. The world state (hash_log, 116 runs) was identical in every run; the old engine does it too (1 of 60). A script now runs with the frame skip off (`Engine.cpp`); 60 of 60 runs identical with 8 CPU burners. | `build-editor/determinism`. | n/a |

## 4. Evidence

Reconverted from `original/` with the committed code (path version 24), spawn dump (`build-editor/placement_baseline/e3_ae`, `e3_ao`):

- **Spawn dump:** AE 7,778 rows and AO 3,305 rows identical to `final` on every row and every field, no tolerance (the three AO `menu` rows are not covered by the harness).
- **Pixel rows:** `audit_pixel_rows.py`: 0 of 4,896 AE and 0 of 2,477 AO objects drawn on another pixel row or column (first version: 2,018 and 269).
- **Screenshots:** `compare_shots.py`, old engine (before Stage 8, `build-editor/old_relive/relive`) on `original/` against this engine on the converted data, two frames per camera: 14 AE and 13
  AO cameras chosen for the most placed types (all 20 AE placed types are covered; AO's 13) and AO monsaic_lines 1 camera 3 (the door pair), 0 differing pixels.
- **Interaction table, old and new** (922 AE and 269 AO rows): the placement changes the set of positions Abe can use something from for exactly the four authoring-fix objects (from two
  positions to one) and nothing else.
- **Round trip.** Every converted path of both games opens in the editor and saves to the identical json (end bit of `tlv_flags` and the map size fields aside); placement is
  stable (placing a placed rectangle changes nothing); an unedited original flags only the objects in risk 6.
- **Replay-style tests** pass on the converted copies.
- **Door exits in the game** (`door_exit_check.py`, earlier run with doors placed by their bottom): 37 AE and 30 AO doors; 34 of 37 AE and 28 of 30 AO exit exactly where the original rule says,
  the others are artefacts of the test (doors of other cameras that share a door id, Abe moving). Since the door constructor now reproduces the old y exactly this is the original behaviour.
- **Doors, one grid position beside:** 43 of 49 stayed outside (the 6 others were an FMV door that started to enter, a ramp scale change, a fall without a floor and jumps).
- **Wells run at with Up held** (AO, 8 wells): two were entered, six run past; no before/after comparison exists (the old rectangles are the same width as the new ones, the rules
  differ for four objects only).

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

1. The 96 doors drawn one pixel row off (risk 5): accept, or encode the long ray's fraction (a per-door offset field) to make them exact? The offset would be an authored field the user sees.
2. The six AE mines path 2 doors with a movie (cameras 18, 21, 22, 27 and 27/10): **answered.** The transition is an FMV that a script skips with `hold confirm 60` (a pad's confirm, back or pause skips it; the movie
   ignores the key that started it and runs at its own pace on the wall clock, so it never ended in 600 s because nothing skipped it). Run with the old engine on `original/` and the new one on the converted data
   (`build-editor/fmv_doors/doors.py`): the full scale doors of camera 18 and camera 27 come out at the target door as the rule says (3687, 1960) and (1537, 1140); the half scale ones come out at the target door's x
   and floor (3511, 1621), (3511, 1740), (3511, 1920) with Abe knocked back a step by something in those cameras in two of them. **But see risk 13: Abe's y differs by a pixel after exits of the doors whose bottom moved.**
3. The sample of AO wells run at is small and not before/after.
4. Commit `6b9ac1016` carries the `Co-Authored-By` trailer twice (harmless).
5. Sub-pixel: `y` of placed Sligs and others is the line's y, the original game's hit was cut by up to length/256. Visible only as sub-pixel; the truncation of the drawn y can differ by one pixel row in
   a few rows. Not measured on screen.
