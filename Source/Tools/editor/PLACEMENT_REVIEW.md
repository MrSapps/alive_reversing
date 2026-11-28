# Placement as level data: review

Written for the person who reviews Stage 8 of `REFACTOR_PLAN.md`. Every number here was measured on the converted copies of the original AE and AO data
(`/home/snake/dev/editor_game_data`), by the tools in `Source/Tools/placement_baseline/`. Where something was reasoned and not measured it says so.

Branch `editor-work`. The commits of this work run from `acfc08f0d` (platforms in one function) to the last one before this document.

## 1. What was implemented

**The idea (revised 2026-11-28: no object may be drawn on another pixel row than before).** The level states one fact about a floor-standing thing: the BOTTOM of its
rectangle is on the floor its constructor's ray finds. Left, right and top stay as authored, and the game casts its old ray again from them (the same start, x, reach, mask and
snap, through the shared `CollisionRaycast`), so the y it gets, with the fixed point's cut of the hit, and the x, with the grid snap, are bit for bit what they always were. The
first version rewrote the rectangle so that its bottom centre was where the thing stood and spawned it there with a short ray: that moved 2,018 AE and 269 AO objects by a
sub-pixel amount that put them on another pixel row (the ray's start was lost), and it was dropped. One piece of code does the working out,
`Source/relive_lib/data_conversion/Placement.cpp` (rules, one entry per type and game in `Placement::RuleFor`) and `PathPlacement.cpp` (a whole path json), built into
the converter, into the editor (through `editor_glue_dynamic_crt`) and into the tests. `Placement::StandingOf` gives the position the game will put a rectangle's thing at, for drawing it.

A Mudokon (its ray runs from corner to corner of the rectangle) and a status light (its ray starts at the middle) keep their whole rectangle: changing the bottom would change
the ray. The editor's `Place` makes a rectangle for them that the same ray finds the floor from.

| Part | Where |
|---|---|
| Exact copy of the game's raycast, shared by the engine and the editor | `relive_lib/CollisionRaycast.*` (`Collisions::Raycast` delegates to it) |
| The rules | `Placement::RuleFor(game, tlvTypeName, facts)`; `Placement::PlaceOriginal` (the original game's rule on an original rectangle: converter and upgrade) and `Placement::Place` (editor, from the rectangle's own top and middle, idempotent) |
| Platforms (trap doors and lifts as floor lines, in the order the game made them) | `Placement::PlatformsOf`; a lift is made at its start point's top by the first of its TLVs |
| A whole path | `PathPlacement::PlaceOriginals`, `UpgradeToCurrent` (path json version 24; an older path is placed again, in memory, by the engine's loader and by the editor on load) |
| Spawn in the engine | each constructor as it was before levels were placed (its own ray from the rectangle's left, right and top); nothing placement specific |
| Editor | `Model` places an object when it is added, moved or resized; a flag (magenta outline and tooltip) says when an edit moved its floor away; Edit > "Snap to floor"; sprites drawn at the placed position |
| Report and authoring-fix table | `PathPlacement::Report`, `placement_report.tsv` next to every `path.json`, `kAuthoringFixes` |

**Types placed** (each in its own engine commit; the rule is in `Placement::RuleFor`):

- Floor rule, both games where the type exists: Slig, Slog, Scrab, Paramite, Mudokon (AE, and AO with ring and lift Mudokons), Mine (AE; AO is a fixed offset), UXB, Slurg,
  Lever (AE; AO is a fixed offset), CrawlingSlig, Greeter, WorkWheel, MineCar, SlamDoor, Fleech (not a hanging one), Glukkon, StatusLight.
- Fixed offset (no floor looked for, the constructor puts the thing at an offset from the rectangle, which is left as authored): AO Mine, AO Lever.
- Doors: left, right and top of the rectangle as authored (but for the one cut below); the bottom is the floor under the middle of the rectangle (the game's constructor then
  looks the line up in a short ray there instead of casting to the bottom of the camera). 414 of 452 AE doors and 136 of 137 AO doors have their bottom moved (AE up
  1 to 10, AO 1 to 14, 38 AE and 1 AO were on the floor already); one AE door's left edge and one AO door's right edge move in (the authoring fixes).
- Wells (AO draws a background animation at a well's top left, so a well is a fixed-offset thing): left as authored, cut down on one side only if more than one
  grid position can use it: two wells.

**Not placed, in the engine as it was** (the reason for each is in section 5): hanging Fleeches, a Scrab made by a spawner, falling items, AO doves, the AO chant
particle, the AO menu, children of other objects, the track-line types (section 5) and the types whose position already is a pure function of their own fields.

**Tests that guard it:** `Placement*` and `PathPlacement*` in `relive_lib_tests`; the strict round trip of every converted path (`EditorRoundTripAE/AO`, which also asserts the exact list of
objects an unedited original may flag: section 4); `EditorModelTests`, `EditorAutomationTests`, `GridPlacementTests`, `placement_rules_py`; the six replay-style tests
(`automation_restart_path_slam_door`, `automation_restore`, `automation_determinism`, `bot_goto_ae`, `bot_goto_ao`, `bot_replay`) on the converted copies.

## 2. Assumptions, each with the alternative

1. **A platform counts as a floor by creation order when converting, always in the editor.** A trap door or lift made after an object was not a floor for it in the original
   game. The converter reproduces that (so the original levels keep their behaviour), the editor counts every platform (so a thing dropped on a trap door stands on it). One
   function with a flag. Alternative: the editor also keeps the order (confusing for a user), or the converter counts every platform (changes about 70 original objects (AE Mudokon 55, Fleech 6, Slog 2; AO Mudokon 1, Scrab 4)).
2. **"One grid position", not one cell; height not constrained.** Used for doors and wells.
3. **Doors get their floor, nothing else.** The first version rewrote almost every door rectangle (bottom on the floor, one grid wide, centred) and moved door objects by up to a
   pixel; a second one left doors alone and did not place them at all. The final one keeps left, right and top as authored and sets the bottom to the floor. Alternative: the plan's
   "doorway rectangle one grid position wide" (moves every door's left and right, no gain for the game).
   **Wells are left alone** because an AO well's picture hangs off the top left of its rectangle (85 of the 89 AO wells draw one), so moving it would move the picture. Alternative: place
   them like doors; rejected for that reason.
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
| 5 | A door's y moves a little. The game's long ray (to the bottom of the camera) cut its hit by up to a pixel, the short lookup cuts it by 0.014: x is identical on all 590 rows, y is within 0.67 (AE) and 1.07 (AO) of before, and the drawn pixel row is the same on 497 of 590. **96 doors are drawn one pixel row off**: AE 92 (91 of them had a baseline y that was a whole number, the long ray's cut was 0, so they are now one row higher; list in `door_pixel_rows_ae.txt`, by level: barracks 16, bonewerkz 11, brewery 24, brewery_ender 1, feeco_depot 5, mines 13, mudanchee_vault 7, mudomo_vault 12, necrum 3) and AO 4 (monsaic_lines 1 `{01021244}`, paramonia_temple_escape 9 `{090E1120}`, rupture_farms_return 11 `{0B0D01F0}` and 14 `{0E0D06C0}`: on a slope the bottom is the lower floor under Abe's grid position, a pixel lower than at the middle). Not looked at on screen. | `diff_d5_*.summary`, `door_rows_dy_*.txt`, `door_pixel_rows_*.txt` in `build-editor/placement_baseline`. | Revert `Door.cpp` and the door rule: the game rays as it did. |
| 6 | The editor flags objects the original data leaves without a floor (a data finding): AE: Fleech mudanchee_vault 7 (900,774), (925,774), (975,774); Fleech mudomo_vault 13 (475,256), (500,256); SlamDoor bonewerkz 9 (1350,895). AO: Mudokon monsaic_lines 2 (7624,673) (the rectangle starts at the line, the game's diagonal missed it); Paramite paramonia_temple_escape 9 (269,1174) (it starts 19 px under its floor). | `EditorRoundTripAE/AO` assert exactly these. | n/a |
| 7 | The editor counts a platform made after an object as its floor (assumption 1), so an object standing where the converter put it next to a later lift is accepted either way (the check passes with or without the platforms). | `PlacementTests`. | n/a |
| 8 | Windows and CI are unverified: nothing here was built or run on Windows. The CRT rule was kept (shared code is in `editor_glue_dynamic_crt`, the editor links no engine object code). | The Windows CI job. | n/a |
| 9 | Leaf positions of the two AO wells that changed are written into the fields. | `leaf_check.py`: each of four wells (AE local full, AE express half, AO local half, AO express half; the AE ones with their rectangle cut down by hand) run twice in the game as a mod, with the old rectangle and 0 fields and with the new rectangle and the baked fields: every object, leaves included, in the same place at six frames. | Remove the bake in `PathPlacement.cpp`. |
| 10 | Image-less slots: the engine aborts loading when a neighbouring camera has no image (existing, not caused here). Floor lines run into brewery 8 (6,0) and (0,1) and mines 9 (4,5) from a neighbouring camera, so they can be walked into if they loaded; mines 9 (4,5) is the slot of the two position door. | Geometry only; not walked. | n/a |
| 11 | A door added or moved in the editor is placed (bottom on the floor below, cut down to one position); with no floor under it it is flagged. A well is only cut down; a floorless well is not flagged. | `PlacementTests`. | n/a |

## 4. Evidence

Reconverted from `original/` with the final code and dumped with the spawn dump (`build-editor/placement_baseline/d3_ae`, `d3_ao`, summaries `diff_d3_*.summary`):
every row of every type without a rule is identical (64 AE and 63 AO types). Wells: identical (AO::Well rows too). Doors: see below.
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

- **Doors** (final data, `diff_d5_*`): the door object's x is identical on all 453 AE and 137 AO rows, and y differs on every row (see risk 5: 333 AE and 131 AO rows by more than 2/32, up to 0.66 and 1.07; those
  lists are in `door_rows_dy_*.txt`). Bottoms moved: AE 414 of 452 (0 to 10 up), AO 136 of 137 (up to 14).
- **Interaction table, old and new** (922 AE and 269 AO rows): the placement changes the set of positions Abe can use something from for exactly the four authoring-fix objects (from two positions to one) and
  nothing else. Door lines-up-on-x, uses-from and exits: unchanged on every row; only the door object's y column differs.
- **Round trip.** Every converted path of both games opens in the editor and saves to the identical json (end bit of `tlv_flags` and the map size fields aside); placement is
  stable (placing a placed rectangle changes nothing); an unedited original flags only the objects in risk 6.
- **Replay-style tests** pass on the converted copies after each batch.
- **Door exits in the game, final data** (`door_exit_check.py`, doors placed by their bottom): 37 AE and 30 AO doors, those that read where the model says on the earlier runs and the
  earlier long-wait ones. 34 of 37 AE and 28 of 30 AO exit exactly where the original rule says. The five others: AO paramonia_temple_escape 9 camera 13 (Abe is walking away: read
  at (440,318) 12 to 30 frames after the exit, model (440,319)), and four that are selection artefacts of the test (doors of other cameras that share a door id with the intended
  one: bonewerkz 2 camera 10 (Abe moving), bonewerkz 2 camera 14, bonewerkz 1 camera 18 and paramonia_temple_escape 9 camera 11, no exit read in the time). mudanchee_vault 6 door 1 exits at the upper of
  two doors with the same id (the game takes the first), as it does on the original data. AE mines 2: see section 7.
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
2. The six AE mines path 2 doors (cameras 18, 21, 22, 27 and 27/10; the other doors with id 0 are cam 31): the earlier "Abe ends at (3312, 2020) in camera 31" was a fault of the test: its output files were named by door id and
   five doors of the path have id 0, so each result was overwritten by the last, the camera 31 door (a PROPHECY box-out door that does not leave: (3312, 2020) is its own position, 3300 + 12 and 2000 + 20). Named by
   camera as well now. Abe does enter these doors (AE motion 114 after Up in the probe), and the target camera loads fine when started directly (Abe at the door on its floor); the
   transition itself is an FMV (`play_1_fmv`, MI*.DDV) that does not finish headless in 600 s, so the exit of those six is **not read**, and the model is not shown wrong by it. The AE door exit code is the same for all
   doors and was read on 17 other AE doors and 18 AO doors.
3. The sample of AO wells run at is small and not before/after.
4. Commit `6b9ac1016` carries the `Co-Authored-By` trailer twice (harmless).
5. Sub-pixel: `y` of placed Sligs and others is the line's y, the original game's hit was cut by up to length/256. Visible only as sub-pixel; the truncation of the drawn y can differ by one pixel row in
   a few rows. Not measured on screen.
