# Preview notes: runtime-placed things and sprite coverage (branch editor-work-ui)

For merging into PLACEMENT_REVIEW.md / ARCHITECTURE.md / REFACTOR_PLAN.md later. Nothing here changes saved data, the converter output or any engine code.

## What was implemented

- `relive_lib/data_conversion/DisplayPlacement.{hpp,cpp}` (in `editor_glue_dynamic_crt`): `DisplayPlacement::Where(object, scene)` is the display-only "where the game will put it".
  It is separate from `Placement::*` (which changes saved rectangles) and uses only `CollisionRaycast::Cast` (the game's maths) and `Placement::PlatformsOf/LinesSeenBy`.
  Outcomes: `eAt` (position, 16.16), `eNoHit` (the game's lookup finds nothing: reason), `eRuntime` (the game decides at run time: reason), `eNone`.
  Rules (file:line in the .cpp): moving bomb (AE, AO), flying slig (AE), bat (AO), sling mudokon (AO), paramite web line (AE), hanging Fleech (AE), lift point (AE, AO, with the start-point scan),
  trap door (AE, AO), drill (AE), pull ring rope, security door, glukkon switch (AE), motion detector flare, meat saw (AO), door flame, pixel perfect dove.
  Run time: falling item, non pixel perfect dove, slig bounds, spawners.
- `Model::DisplaySpot(object)` (`ModelDisplay.cpp`) fills the rule's input from the typed TLV, the model's lines, trap doors and lifts. `Model::LevelName()` is read from the file path (`.../levels/<level>/<n>/path.json`)
  because AO's trap door and lift pictures and AE's vault lifts depend on the level; empty for a new path (the game's default is then used).
- `SpritePlacement::SpecFor(..., const Model*)` draws those types at the spot; new sprites: AE lever, UXB, work wheel, electric wall (both), trap door, lift point, drill, moving bomb, door flame,
  pull ring rope, motion detector flare (both), meat saw, bat, sling mudokon, hanging Fleech and flying slig at their spot.
- Scene: `EditorGraphicsScene::DisplayDependenciesChanged` re-resolves the items drawn from a spot when a collision line is added, removed or changed, or a trap door / lift is added, removed or changed.
  `ResizeableRectItem` shows a missing track line / floor as the existing magenta placement-problem outline with the reason as tooltip, and a run time type's reason in the tooltip.
- Tests: `tests/DisplayDumpTests.cpp` (dump check; skipped unless `RELIVE_EDITOR_ORIGINAL_DATA` and `RELIVE_EDITOR_SPAWN_DUMP` are set; registered in ctest as `EditorDisplayPlacementDump` only when configured
  with both cmake variables), unit tests in `tests/SpriteTests.cpp`, automation test `EditorAutomationSprites.ATrackLineObjectFollowsItsLineAndShowsTheErrorWhenTheLineIsGone` (fixture `bomb_and_track_path.json`).

## Verification against the spawn dump (every row with a TLV; run `EditorDisplayPlacementDump`)

Display rules (position compared as the dump prints it, `%.4f`, so x and y are equal to the fixed point):

```
DISPLAY RULES (type / class: rows, exact matches, run time, mismatches)
  ae door_flame / DoorFlame                    rows   60  match   60  runtime   0  mismatch   0
  ae door_flame / FlameSparks                  rows   60  match   60  runtime   0  mismatch   0
  ae dove / Dove                               rows    9  match    9  runtime   0  mismatch   0
  ae drill / Drill                             rows  181  match  181  runtime   0  mismatch   0
  ae fleech / Fleech                           rows   62  match   62  runtime   0  mismatch   0
  ae flying_slig / FlyingSlig                  rows   37  match   37  runtime   0  mismatch   0
  ae glukkon_switch / GlukkonSwitch            rows   32  match   32  runtime   0  mismatch   0
  ae lift_point / LiftPoint                    rows   94  match   94  runtime   0  mismatch   0
  ae motion_detector / MotionDetector          rows   20  match   20  runtime   0  mismatch   0
  ae moving_bomb / MovingBomb                  rows   27  match   27  runtime   0  mismatch   0
  ae paramite_web_line / ParamiteWebLine       rows   25  match   25  runtime   0  mismatch   0
  ae pull_ring_rope / PullRingRope             rows   45  match   45  runtime   0  mismatch   0
  ae security_door / SecurityDoor              rows   12  match   12  runtime   0  mismatch   0
  ae trap_door / TrapDoor                      rows  150  match  150  runtime   0  mismatch   0
  ao bat / AO::Bat                             rows   51  match   51  runtime   0  mismatch   0
  ao door_flame / AO::DoorFlame                rows   28  match   28  runtime   0  mismatch   0
  ao door_flame / AO::FlameSparks              rows   28  match   28  runtime   0  mismatch   0
  ao dove / Dove                               rows   48  match    3  runtime  45  mismatch   0
  ao lift_point / AO::LiftPoint                rows   38  match   38  runtime   0  mismatch   0
  ao meat_saw / AO::MeatSaw                    rows   19  match   19  runtime   0  mismatch   0
  ao motion_detector / AO::MotionDetector      rows   12  match   12  runtime   0  mismatch   0
  ao moving_bomb / AO::MovingBomb              rows   35  match   35  runtime   0  mismatch   0
  ao pull_ring_rope / AO::PullRingRope         rows    8  match    8  runtime   0  mismatch   0
  ao security_door / AO::SecurityDoor          rows    3  match    3  runtime   0  mismatch   0
  ao sling_mudokon / AO::SlingMudokon          rows    4  match    4  runtime   0  mismatch   0
  ao trap_door / TrapDoor                      rows   29  match   29  runtime   0  mismatch   0

```

Sprite anchors (anchor on the dump's x exactly and y within 1; the Model loads the ORIGINAL path json and upgrades it (places it) exactly as the editor does):

```
ae background_animation / BackgroundAnimation rows 68 match 68 mismatch 0 max |dy| of matches 0.000
ae bone_bag / BoneBag rows 16 match 16 mismatch 0 max |dy| of matches 0.000
ae boom_machine / BoomMachine rows 3 match 3 mismatch 0 max |dy| of matches 0.000
ae brew_machine / BrewMachine rows 13 match 13 mismatch 0 max |dy| of matches 0.000
ae crawling_slig / CrawlingSlig rows 23 match 23 mismatch 0 max |dy| of matches 0.055
ae crawling_slig_button / CrawlingSligButton rows 1 match 1 mismatch 0 max |dy| of matches 0.000
ae door / Door rows 451 match 444 mismatch 7 max |dy| of matches 0.672
ae door_blocker / DoorBlocker rows 27 match 27 mismatch 0 max |dy| of matches 0.000
ae door_flame / DoorFlame rows 60 match 60 mismatch 0 max |dy| of matches 0.000
ae drill / Drill rows 181 match 181 mismatch 0 max |dy| of matches 0.000
ae electric_wall / ElectricWall rows 106 match 106 mismatch 0 max |dy| of matches 0.000
ae fleech / Fleech rows 189 match 189 mismatch 0 max |dy| of matches 0.062
ae flying_slig / FlyingSlig rows 37 match 37 mismatch 0 max |dy| of matches 0.000
ae foot_switch / FootSwitch rows 102 match 102 mismatch 0 max |dy| of matches 0.000
ae glukkon / Glukkon rows 14 match 14 mismatch 0 max |dy| of matches 0.250
ae greeter / Greeter rows 21 match 21 mismatch 0 max |dy| of matches 0.062
ae lever / Lever rows 332 match 332 mismatch 0 max |dy| of matches 0.062
ae lift_point / LiftPoint rows 94 match 94 mismatch 0 max |dy| of matches 0.000
ae meat_sack / MeatSack rows 3 match 3 mismatch 0 max |dy| of matches 0.000
ae mine / Mine rows 233 match 233 mismatch 0 max |dy| of matches 0.062
ae mine_car / MineCar rows 4 match 4 mismatch 0 max |dy| of matches 0.031
ae motion_detector / MotionDetector rows 20 match 20 mismatch 0 max |dy| of matches 0.000
ae moving_bomb / MovingBomb rows 27 match 27 mismatch 0 max |dy| of matches 0.000
ae mudokon / Mudokon rows 379 match 379 mismatch 0 max |dy| of matches 0.125
ae paramite / Paramite rows 84 match 84 mismatch 0 max |dy| of matches 0.062
ae pull_ring_rope / PullRingRope rows 45 match 45 mismatch 0 max |dy| of matches 0.000
ae rock_sack / RockSack rows 5 match 5 mismatch 0 max |dy| of matches 0.000
ae scrab / Scrab rows 35 match 35 mismatch 0 max |dy| of matches 0.086
ae security_claw / SecurityOrb rows 2 match 2 mismatch 0 max |dy| of matches 0.000
ae security_orb / SecurityOrb rows 214 match 214 mismatch 0 max |dy| of matches 0.000
ae slam_door / SlamDoor rows 268 match 268 mismatch 0 max |dy| of matches 0.062
ae slap_lock / SlapLock rows 59 match 59 mismatch 0 max |dy| of matches 0.000
ae slig / Slig rows 182 match 182 mismatch 0 max |dy| of matches 0.062
ae slig_get_pants / SligGetPantsAndWings rows 7 match 7 mismatch 0 max |dy| of matches 0.000
ae slig_get_wings / SligGetPantsAndWings rows 2 match 2 mismatch 0 max |dy| of matches 0.000
ae slog / Slog rows 72 match 72 mismatch 0 max |dy| of matches 0.062
ae slurg / Slurg rows 122 match 122 mismatch 0 max |dy| of matches 0.062
ae tortured_mudokon / TorturedMudokon rows 10 match 10 mismatch 0 max |dy| of matches 0.000
ae train_door / TrainDoor rows 3 match 3 mismatch 0 max |dy| of matches 0.000
ae trap_door / TrapDoor rows 150 match 150 mismatch 0 max |dy| of matches 0.000
ae uxb / UXB rows 63 match 63 mismatch 0 max |dy| of matches 0.031
ae water / Water rows 4 match 4 mismatch 0 max |dy| of matches 0.000
ae work_wheel / WorkWheel rows 114 match 114 mismatch 0 max |dy| of matches 0.062
ao background_animation / BackgroundAnimation rows 57 match 57 mismatch 0 max |dy| of matches 0.000
ao background_glukkon / AO::BackgroundGlukkon rows 6 match 6 mismatch 0 max |dy| of matches 0.000
ao bat / AO::Bat rows 51 match 51 mismatch 0 max |dy| of matches 0.000
ao bell_hammer / AO::BellHammer rows 2 match 2 mismatch 0 max |dy| of matches 0.000
ao boom_machine / BoomMachine rows 16 match 16 mismatch 0 max |dy| of matches 0.000
ao chime_lock / AO::ChimeLock rows 13 match 13 mismatch 0 max |dy| of matches 0.000
ao door / Door rows 137 match 137 mismatch 0 max |dy| of matches 1.074
ao door_flame / AO::DoorFlame rows 28 match 28 mismatch 0 max |dy| of matches 0.000
ao electric_wall / ElectricWall rows 29 match 29 mismatch 0 max |dy| of matches 0.000
ao flint_lock_fire / AO::FlintLockFire rows 15 match 15 mismatch 0 max |dy| of matches 0.000
ao foot_switch / AO::FootSwitch rows 4 match 4 mismatch 0 max |dy| of matches 0.000
ao hint_fly / AO::HintFly rows 28 match 28 mismatch 0 max |dy| of matches 0.000
ao honey_sack / AO::HoneySack rows 2 match 2 mismatch 0 max |dy| of matches 0.000
ao lever / AO::Lever rows 101 match 101 mismatch 0 max |dy| of matches 0.000
ao lift_point / AO::LiftPoint rows 38 match 38 mismatch 0 max |dy| of matches 0.000
ao meat_sack / AO::MeatSack rows 8 match 8 mismatch 0 max |dy| of matches 0.000
ao meat_saw / AO::MeatSaw rows 19 match 19 mismatch 0 max |dy| of matches 0.000
ao mine / Mine rows 152 match 152 mismatch 0 max |dy| of matches 0.000
ao motion_detector / AO::MotionDetector rows 12 match 12 mismatch 0 max |dy| of matches 0.000
ao moving_bomb / AO::MovingBomb rows 35 match 35 mismatch 0 max |dy| of matches 0.000
ao mudokon / AO::Mudokon rows 110 match 110 mismatch 0 max |dy| of matches 0.062
ao paramite / AO::Paramite rows 43 match 43 mismatch 0 max |dy| of matches 0.062
ao pull_ring_rope / AO::PullRingRope rows 8 match 8 mismatch 0 max |dy| of matches 0.000
ao rock_sack / AO::RockSack rows 11 match 11 mismatch 0 max |dy| of matches 0.000
ao rolling_ball_stopper / RollingBallStopper rows 1 match 1 mismatch 0 max |dy| of matches 0.000
ao scrab / AO::Scrab rows 32 match 32 mismatch 0 max |dy| of matches 0.086
ao security_claw / AO::SecurityClaw rows 26 match 26 mismatch 0 max |dy| of matches 0.000
ao security_orb / AO::SecurityOrb rows 24 match 24 mismatch 0 max |dy| of matches 0.000
ao slig / AO::Slig rows 81 match 81 mismatch 0 max |dy| of matches 0.062
ao sling_mudokon / AO::SlingMudokon rows 4 match 4 mismatch 0 max |dy| of matches 0.000
ao slog / AO::Slog rows 24 match 24 mismatch 0 max |dy| of matches 0.062
ao timed_mine / TimedMine rows 10 match 10 mismatch 0 max |dy| of matches 0.000
ao trap_door / TrapDoor rows 29 match 29 mismatch 0 max |dy| of matches 0.000
ao uxb / AO::UXB rows 22 match 22 mismatch 0 max |dy| of matches 0.062
ao z_ball / AO::ZBall rows 6 match 6 mismatch 0 max |dy| of matches 0.000
display: 1117 rows, 0 mismatches; sprites: 5029 rows, 0 mismatches
```

Anchor rules decided this round: a **Scrab** is drawn at the grid-snapped middle of its (placed) rectangle, because the game's first update calls MapFollowMe (AE `Scrab.cpp:1563` ...; AO `Scrab.cpp:380`, conditional on the camera): the dump's x was the snapped one on all 67 rows, the rectangle itself stays the unsnapped placement (a spawner's Scrab keeps its runtime grid shift and has no sprite offset). AO Door's y is within 1.1 (the long ray ends up to 1.08 above the floor).
The final assertion excludes only AE Door (7 rows: barracks paths 3, 5, 10 are overlay 108, no +14 hack; waits for the per-path overlay field). Nothing else is excluded.

Scale, facing and starting animation per row (the sprite against the dump's columns). The starting animation now follows the TLV fields, each with the constructor's file:line in `SpritePlacement.cpp`: Slig start state and stay-awake flag (AE Slig.cpp:4326-4334, AO :364-373), Slog asleep (AE :172, AO :118), Crawling Slig start state (CrawlingSlig.cpp:117-133), UXB start state with the saved meaning (AE UXB.cpp:125-165, AO :114-150), Fleech asleep/hanging (Fleech.cpp:138-146), Mudokon job and emotion (AE Mudokon.cpp:455-560, AO :141-240). Rows that still differ:

```
ae drill / Drill: scale differs 0, facing differs 0 of 181, animation differs 2 of 181
ae mudokon / Mudokon: scale differs 0, facing differs 0 of 379, animation differs 90 of 379
ae paramite / Paramite: scale differs 0, facing differs 47 of 84, animation differs 0 of 84
ae slam_door / SlamDoor: scale differs 0, facing differs 0 of 268, animation differs 1 of 268
ao paramite / AO::Paramite: scale differs 0, facing differs 24 of 43, animation differs 0 of 43
```

Reasons: AE Mudokon (90 of 379): the constructor ends on Idle and the brain moves a scrubbing or chiselling Mudokon to its job animation on its first update; the dump caught some before and some after that update, with no TLV field that tells them apart (checked on all the sit_scrub/normal rows), so the job animation (the state a moment later) is drawn. Drill (2): the `_On` animation needs the switch state at spawn. Slam door (1): open/closed is XORed with the switch state. Paramite facing (47 AE, 24 AO): it turns toward Abe at run time; drawn facing right and its tooltip says so (the same for a Scrab). A Train Door and a Slurg are flipped as the dump says (a Slurg is never flipped when made, a right Train Door is the flipped one).

Screenshots (offscreen, sprites on, from `EditorAutomationSprites.ScreenshotsOfTheBusiestCameras`, written to `$RELIVE_EDITOR_SCREENSHOT_DIR`; the cameras are the ones with the most distinct drawn types): AE mudomo_vault path 15 camera (3,1); AE feeco_depot path 4 camera (8,1); AE brewery path 21 camera (1,1); AO stock_yards_return path 4 camera (3,0); AO stock_yards_return path 2 camera (0,0); AO rupture_farms path 16 camera (3,2). The `_zoom` files are taken with the window resized (`center_view` takes `width`/`height` and returns the view's scale) and zoomed to 2.5x (AE) / 2x (AO) so one camera cell fills the view; the files without it show the whole path.

An object whose sprite is shown no longer draws its icon: the rectangle is an outline with a light translucent fill; the icon comes back with sprites off or when the sprite cannot be loaded (`EditorAutomationSprites.TheIconIsHiddenWhileTheSpriteIsShown`).

## Assumptions and risks

- The "current camera" for the web line top (and the lift's AO snap) is the camera cell the object's rectangle is in (`CameraForObject`), not a separately known start camera. In the dump all rows match this way.
- Trap door creation order (hanging Fleech floors) uses the TLV id text order, as the original game's path order; a new object's id is a fresh guid, so its order against old trap doors is arbitrary. Open trap doors have no floor line.
- The animation constants (trap door 83/41 AE, 81/23/1 AO; lift 66/34 AE, 13/4/1/-2 AO) are the first frame's `bound_min.y` read from the converted animations, kept as a table; a modded animation with other bounds is not followed.
- AO pull ring: Farms picture in the three Rupture Farms levels, Desert in every other (AliveLibAO/PullRingRope.cpp:18-40, the default branch). AO door flame has no scale on its position (AO differs from AE).
- Not verified: the sprite pictures were checked by anchor, scale, flip and animation name against the dump, and as editor screenshots by eye only here, not against game screenshots (blend mode and layer of a background animation are not drawn); hanging Fleech no-floor case, web line miss, bat/sling misses are covered by unit tests only (no dump row); `relive_lib_tests` was not rebuilt (no relive_lib target file changed).


## LCD text (editor side)

`LcdPreview` (editor `Source/LcdPreview.*`) turns `LcdLayout` glyphs into rectangles of the coloured font sheets (`SpriteLoader::Sheet`) and of the scene (the font is drawn 640 wide for 368 world
units: x is 23/40 of the font's pixels). `ResizeableRectItem::ResolveSprite` fetches it with the sprite and `paint` draws the glyphs above the sprite, clipped to the screen's window; a type
with only text counts as having its sprite shown (the icon is hidden). Tests: `LcdPreview.*` (layout, ids, counters), `EditorAutomationSprites.AnLcdScreenShowsItsMessageAndFollowsItsMessageId` (the text changes with the
message id, undo restores it; fixture `lcd_screen_path.json` and `ledfont_1.png`), `ScreenshotsOfTheCamerasWithLcdText` (opt-in, `build-ui/shots/lcd_*_zoom.png`). One engine file was touched: `LcdLayout.cpp` line 153 used an FP
multiplication (`Math_FixedPoint_Multiply`, which the editor cannot link); it is now `atlas[0].mWidth * FP_GetDouble(scale)` (the same for the scales the LCD font uses, 1).

## Display of doors, trap doors and the standing order (after the merge of editor-work 949804ba8)

The sprites of placed types use `Placement::StandingOf` on the authored rectangle (the trap doors and lifts the game had made first only: `PlatformsMadeBefore` in `ModelMutations.cpp` filters the platforms by TLV id order for showing, flagging and placing, so
a Fleech 20 px above a trap door that is made after it stays at its top as the dump says; an object that is added gets an id after all the others and counts every platform). `Placement::StandingOf` itself gives the position of a type that stays at an offset from its top with no floor (AO's UXB: top + 24; the workaround that was in `Model::StandingOf` is gone). Doors: `DisplayPlacement::Door` (the door's own ray from the middle of the top to the camera's bottom, `Door.cpp:261-360`)
draws the door sprite; the dump test then has no skipped rows but the 7 AE Barracks doors of overlay 108, which the original (version 21) data cannot tell (no `overlay_id`).

## Overlays off, the drawing audit, Play from here (2026-11-28)

* Options > Show overlays (`actionShowOverlays`, not saved): off draws only the camera pictures and the sprites (no rectangles, lines, camera outline or name; the camera picture opaque). New items follow the setting. Automation: `center_view` takes `scale` (exact), and the target `@visible:<objectName>` picks the shown one of several tabs' widgets.
* `DRAWING_AUDIT.md`: sources of every drawn fact, and the side by side numbers (`Source/Tools/audit/drawing_audit.py`; sheets under `build-ui/audit/`). Every comparison script refuses to compare two engines on different data directories unless `COMPARE_DIFFERENT_DATA=<why>` says so (engine_compare.py; meter_check.py and drawing_audit.py take one data directory).
* Play from here (see `PlayFromHere.hpp`): the engine option `-start=<level>,<path>,<camera>[,<x>,<y>]` begins at a camera with no menus, then plays as always (the automation's `start` command run by `Automation` in play mode: none of automation mode's frame skip off, settings not saved, joystick hotplug ignored, sound debug script frame, timeout). Choice for the unsaved path: a temporary mod `relive_data/mods/_editor_play_<pid>_<time>` holding the editor's path.json, with the path's own files and the open mod's files linked in (copied where links fail), removed when the game exits (stale ones older than a day are removed at the next start). Why a mod: the engine reads mods first (`ResourceManager::BuildSearchPaths`) and nothing else it can be given reads a path from elsewhere; the user's saved file, recovery copies and mods are never written. Engine and data directory: Options > Play from here settings (stored in the editor's ini), `--engine-path=`, defaults: `relive` beside the editor or the build tree's `../../relive/relive`; data: the setting, `--game-data-dir`, the open mod's (`<data>/relive_data/mods/<name>`), the engine's directory. A missing engine or data directory is a message saying what to set. A game that exits with an error shows its last 15 log lines. The running game does not reload when the editor saves: the engine has no listener for `SendLevelChanged`; each Play starts a new game with the current edit. A camera picture (and layers) changed or added in the editor and not saved is written into the temporary mod where it differs from the file on disk (`PlayFromHere::Request::mImages`), so Play from here shows it.

## Camera layers, blend, lights, AO picture offset (2026-11-28)

* Options > Show camera layers (`actionShowLayers`, saved, on): the camera's `fg`/`bg` mask files cut the camera picture and are drawn over the sprites in the game's order (`CameraLayersItem`; half scale sprites z 1.2, background layer 1.5, everything else, foreground layer 2,000,000). Shown with sprites on or overlays off.
* Sprites are blended (`SpriteSpec::mBlend`, `ResizeableRectItem::DrawSprite`): background animations by their TLV, AO lights by `LightLayout`.
* AO camera picture offset is `kAoPictureOffsetX/Y` = 256, 115 (was 258, 114).
* Audit automation: `set_sprite_frame`, `set_sprite_object`, scene item fields `spriteAnimation`, `spriteFlipped`; engine `show_only` takes `type,eFG1,...`.

## Motion preview (drill) (2026-11-28)

`MOTION_PREVIEW.md`: the engine-free `DrillMotion` the game's Drill owns and the editor steps; the dock "Motion preview" (`MotionPreviewPanel`), `MotionPreviewItem`, `DrillPreview`; automation `motion_preview`. Left in the sprite drawing path for the later per-sprite colour modulation (shadow zones and tints): sprites are drawn in `ResizeableRectItem::DrawSprite`, the place to apply it.

## The theme drop-down (item 4)

`IReflector::VisitTheme(name, field, ThemedType)` (a string field chosen from what is on disk): the editor's `ThemeProperty` row is a drop-down (not free text) of `SpriteContext::ThemeNames` (Themes::List: the mod's, the game's, the other game's) with a Refresh button that scans again and keeps the field's value. A value no theme on disk has stays in the list, last, shown red as "(not found)", and the row's text says so; it is never dropped. A pick goes through `PropertyTreeWidget::EditShown` like the enum rows: one undo step "Change property Theme from X to Y", not merged with the next edit, the object's sprite follows (its model change resyncs the item). All eight themed TLVs use it (door, lever, slam door, lift, pull ring, trap door, falling item, foot switch); `Themes::List` is the list, so the level-to-animation tables are gone (the other agent's merge). Tests: `ThemeProperty.*`, `SpriteContext.TheFixtureHasThreeDoorThemes...`, `EditorAutomationTheme.*` (list, change, history text, sprite, Refresh finds a theme added on disk).

## Shadow zones, AO draw offset, FG1 test (2026-11-29)

* `relive_lib/ShadowZoneColour.*` (shared, game and editor): `Prepare` (the zone's constructor), `Amount` (GetColourAmount), `Applies`, `Add`, `Clamp`, `Calculate` (the editor's whole sum over the path's zones) and `ObjectApplies(type, isAe)` (the classes that call SetApplyShadowZoneColour(false) now take their value from it). The game's `ShadowZone` holds a `Prepared`. The FP multiply and divide moved from `AliveLibAE/Math.cpp` to `relive_lib/FixedPointMath.cpp` (bodies unchanged) so the glue can use the FP operators. Proof the game is unchanged: `placement_baseline/world_proof.py` (engine before against after, same data, the world hashed every frame and screenshots, Abe walking through the camera): AE barracks 1/2 (half and both, -127), barracks 10/6 (full), barracks 3/15, mines 1/1 and AO board_room 6/3, monsaic_lines 1/2, 1/7 (-270) and 2/2: 8 of 8 identical, 0 pixels.
* Editor: Options > Show shadow zone colours (`actionShowShadowZones`, saved, on). A sprite is drawn with the colour the game gives it (`ResizeableRectItem::ColouredSprite`): start from 127 (a level's tint multiplies in there, the place is marked), every zone of the path added at the sprite's x and the middle of its frame's bound box (the game's default VGetBoundingRect: the frame's bound_min/max scaled and added to its y; classes that override it differ a little), clamped; the picture is multiplied by the colour over 127.5 as the renderer does. The scene rebuilds its zone list on every add, remove or change of a zone, so dragging or resizing a zone or changing its colour recolours the sprites at once; the zone's rectangle stays an ordinary object.
* AO sprite offset: `relive_lib/SpriteDrawOffset.*`: AO draws an animated object 5 units below its y unless the class resets mYOffset to 0 (moving bomb, motion detector, meat saw, security door, trap door, paramite web, boom machine, rope, background animation); the game objects take their 0 from `SpriteDrawOffset::AoY`, the editor draws AO sprites with it, and AO's camera picture is at (256, 120) in its cell. Proof: world_proof.py on the six AO cameras with those types, 6 of 6 identical.
* Test of the layer order: `EditorAutomationLayers.*` (fixture `layers_path.json`: a half scale and a full scale slig under a background mask and another pair under a foreground mask; the camera picture all blue).

## The home of path and camera properties (2026-11-29)

* With nothing selected the property panel shows the path's properties; a camera cell is selected by clicking its name label (`CameraGraphicsItem::mousePressEvent`: only the label takes the press, so object selection and the rubber band are unaffected, and the rubber band never selects a camera; it is also not a scene item). `SelectionHandle::mCamera`; `EditorTab::SelectCamera`. A camera stays selected through its edits and their undo.
* Path facts (Game, Level, Path id, Size in cameras) are read only (`IReflector::VisitReadOnly`); properties are rows through pointers into the model like an object's: `PathProperties` (the model's, `Overlay id` so far) and the camera's own fields (`Id`). The reflection is one function each in `PathProperties.cpp` (`VisitPathProperties`, `VisitCameraProperties`): a new field is a member, its json reading and writing in `Model`, and one `r.Visit(...)` line.
* Edits go through the model with undo: `Model::EditProperties` (a `PathChange` in `ModelEdit`, undone, redone, never merged) and `Model::EditCamera` (the camera's existing before/after state), history text "Change property <name> from <a> to <b>".
* Removed: `PathDataEditorDialog` (a dead shell: it edited nothing) and `MessageEditorDialog` with their menu entries (Edit HintFly messages, Edit LCDScreen messages, Edit path data). The LCD screens' and hint flies' messages are engine tables (`LcdMessages`, compiled into the engine), not level data, so there is nothing in a path file for such a dialog to edit; if they ever become data they get a panel of their own.

## The data driven keys in the properties home (2026-11-29, after the merge of `editor-work-data`)

Merged `editor-work-data` (08c8bb539). The path json version is **30** (`kPathVersion`, `kPathJsonVersion`): the data branch's 29 and 30 are on top of this branch's 28 (themes), and this branch added no format change beyond 28 (its own additions since 26 are in the editor and the engine's drawing), so no number above 30 was needed; an older file loaded by the editor is upgraded by `PathPlacement::UpgradeToCurrent` (which calls `PathMeta`) for both sides' changes.

* Path properties (the panel with nothing selected): **Throwable** (a drop-down of `PathThrowableNames()` from `relive_lib/PathInfoTypes.cpp`, the one table `PathThrowableFromString` uses too; a new generic row, `IReflector::VisitChoice`, which also takes the fixed lists), **Camera size** (the path's `grid_width` x `grid_height`, a fact), **Overlay id** (read by the converter and the editor only, kept as a fact of where the path came from; nothing in the game reads it now: it is editable only because it was, and the tooltip says it does nothing), and the Level facts below. Every edit is one undo step "Change property Throwable from none to meat" and so on; the file always has `throwable` now (a file without it is "none", as the game takes it). The ender paths' own `reverb`, `background_music` and `mudokons` stay as they are in the file (kept, not shown).
* Camera properties: **Has Mudokon area**, **Zulag number**, **Mudokons in area** (the keys `zulag_number` and `muds_in_area`, written together or not at all). The tooltips say what they are: which zulag's tally the Mudokons saved and killed in the camera count towards, and how many Mudokons the area has; they replace the hidden status boards. `EditorCamera::mHasArea`, `mZulagNumber`, `mMudsInArea` replace the data branch's `mEngineKeys` blob; the camera's edit state has them, so undo restores them.
* Hide board is gone from the status board's properties (the data branch removed `hide_board` from the TLV); an older path with it loads (upgraded: the hidden board becomes its camera's area) and saves without it (`ModelLoad.AnOlderPathWithAHiddenStatusBoardLoadsWithoutIt`).
* **Level values (`level_info.json`: reverb, background music, the Mudokon totals and thresholds): shown as read-only facts "Level: ..." with the path's properties, not edited.** They belong to the level, shared by every path of it and saved in a file of their own; editing them needs a decision that was not taken here. The options: (a) a "Level" section of the same panel whose edits go to a level object shared by every open tab of that level, saved when any tab of the level is saved, written to `level_info.json` by the same temp-file-and-rename the path uses, with a dirty flag on the level and a prompt when two tabs disagree; (b) the mod tree's level node opens a small panel (a level has its own history, saved on its own with File > Save level); (c) keep them out of the editor and edit `level_info.json` by hand. (a) is the most natural but touches tab lifetime (the level object outlives the tabs); (b) is the simplest and correct. Stopped here: both need the level's file written from a mod directory the editor knows (a path of the base data cannot be saved there), which is the part that wants a decision.

## The level as a document of its own (2026-11-29, decision: a level node in the mod tree)

The user's decision for the level values (`level_info.json`: reverb, background music, Mudokon totals and thresholds; later the tint, `sound_environment`, level-wide rule flags): a **Level panel opened by the level's node in the mod tree**, not rows of every path.

* `LevelProperties` (`LevelProperties.hpp/.cpp`, the old `LevelFacts` is an alias): the values, `FromFile`, `FromJsonText`, `ToJsonText(existing)` (the file's other keys kept; a key the file lacks is written only if not the default) and `VisitLevelProperties(...)`, **one `LevelRow(...)` line a field** (an editable row, or a fact whose tooltip says why it is read only). A new level field is: a member, its two lines in `LevelProperties.cpp`, one row line. Unknown keys (e.g. `sound_environment` before it has a row) survive a save because the save merges into the file as it is on disk.
* `LevelDocument` (`QObject`): the values, its own `QUndoStack` (`LevelEditCommand`, merges same-field edits within a second, history text "Change property Reverb from 5 to 9"), `Edit`, `Save` (temporary file and rename, only that file, never a path; the recovery copy goes), `ReadOnlyReason()` (given when made, or the file is not writable), `ReloadIfClean` (the file is read again when the level is shown and nothing is unsaved, e.g. after a path was recorded in it), recovery (`WriteRecoveryCopy` after the autosave delay; `RecoveryInfo::mKind == "level"`, `model.json` holds the file's text; `EditorMainWindow::RecoverDocument` applies it as modified and unsaved). Docs live in `EditorMainWindow::mLevelDocs` (by `level_info.json`), made when a level is shown or a path of a level of the open mod is opened, dropped when the mod changes (after the Save/Discard/Cancel prompt, `ResolveUnsavedLevels`).
* The panel is a dock (`levelDockWidget`: note, a `PropertyTreeWidget` in level mode, `QUndoView`). `PropertyTreeWidget::ShowLevel`: `EditShown` goes to the document, rows follow its `Changed`. Selecting (or clicking) the level node (`ModTreeWidget`) shows it. **Undo, Redo and Save act on the level while it is current** (`mLevelIsCurrent`: set by showing it or focusing the panel, cleared by focusing a tab, a tab change or `MakeTabCurrent`); Save all saves the dirty levels; closing the window prompts (Save/Discard/Cancel) with unsaved levels.
* Dirty state: the node's text "mines *" (`ModTreeWidget::SetLevelDirty`), the dock title "Level mines*", the window title "(level mines*)".
* Every open path of the level: `Model::SetLevelFacts(values, hint)` on each tab (no undo step, the path is not modified); `IModelObserver::OnLevelFactsChanged` makes the path panel's rows again. **The "Level: ..." rows of the path panel stay** (read only facts that follow the level; their tooltip says where to edit, or why not: base data, no mod).
* Ender paths: `PathProperties::mHasOwn*` / `mOwn*` (the path file's own `reverb`, `background_music`, `mudokons`) are rows "Reverb (this path)" and so on, editable, with a tooltip saying they replace the level's; only shown where the file has the key; written over the kept keys (a key of `mudokons` the panel does not edit is kept).
* Base data and paths outside a mod: no node to select; **Edit > Show this path's level** (`ShowLevelOfCurrentTab`) shows a read only panel that says why (the editor never writes the base data).
* Play from here: `Request::mLevelInfoJson` (the document's text when it has unsaved changes) is written into the temporary mod's `levels/<level>/level_info.json` (the link to the user's file replaced first, never written through).
* The mod tree dock has a minimum width (200): with the right-hand docks asking for room it had been squeezed to 69 px, so its rows could not be clicked.
* Automation: `show_level` (`level` or `of_tab`), `level_state`, `level_values`; widgets `levelPropertyEditor`, `levelUndoHistory`, `levelNote`. Tests: `EditorLevel.*` (edit, history text, undo, redo, dirty node, save writes only `level_info.json` and keeps other keys, two paths follow, read only outside the mod, recovery after a kill, close prompt Cancel/Discard), `ModelEdits.AnEnderPathsOwnLevelValues...`, `LevelProperties.*`, `PlayFromHere.TheLevelsUnsavedValues...`. Screenshot: `tour_ae_level_panel_window.png`.

## Links on the path view: design note (2026-11-29, first hand-back: A1-A3, B1-B2)

Editor-only (nothing in relive_lib or the engine changed). The roles table is in the editor, not in `IReflector`, because `EditorMapObjects.cpp` is shared code under the merge freeze; moving it to a per-field attribute (`SwitchRole` next to `Visit`) is mechanical after the merge: `SwitchRoles::Find(tlv, label)` is the one place that would read it.

* **Roles (A1).** `Source/Tools/audit/roles/switch_roles_data.py` is the source (type, field label, Reads/Writes/Both/NotAnId/Unused, engine file:line, note), found by reading each TLV's engine class (`SwitchStates_Get` = read; `_Set`, `_Do_Operation`, `_Add` = write); `gen_switch_roles.py` writes `Source/SwitchRolesTable.inc` (compiled in `SwitchRoles.cpp`) and `SWITCH_ROLES.md` (the table, the ids the game uses itself: 100, 120, 236, 70, 250-255, ids 0 and 1, and what is unclear: counters, ids 0/1, game differences, the AO `OneShotSwitchIdSetter` id list). 124 rows. Test `SwitchRoles.EveryFieldNamedLikeASwitch...` goes through every registered object type of both games and fails on a field with "switch" in its label that has no row (or a row for a field that is not there): it already caught the Electric Wall. Things found: the Door and the Trap Door both read and write their own switch id; EnemyStopper has no object (about 15 enemy call sites read it); the SlapLock target ids reach a whirlwind object that writes them.
* **Reading fields (`ReflectedFields`).** An `IReflector` that collects each object's integer fields (with a pointer to write one), enums as the file's strings and strings: the links and exits need "which fields are switches/doors" without a second copy of every TLV's layout.
* **Switch graph (`SwitchGraph`, `SwitchId`).** Rebuilt from the model when it changes (an `IModelObserver`; the graph is dropped at once so no pointer dangles and rebuilt at the next question): `Uses()` per id (writers and readers), `LinksOf(object)`, `AllLinks()`, `Problems()`, `LowestFreeId()`. `SwitchId` is a small value type (a number, or later a name), ids 0 and 1 and above 255 are "none" (never linked); a global (named) id gets no arrow (`IsGlobal`; a badge is planned). Cost: the biggest path (AE Mines 4: 335 objects, 236 endpoints) builds in about 7 ms; AO Rupture Farms 15 (249 objects) similar. Every object is reflected once per rebuild; a drag marks the graph dirty but only a question rebuilds it, and only while links are shown.
* **Overlay (`LinkOverlay`).** A `QGraphicsItem` over everything in the path view, cosmetic 2.5 px pens (scale independent), culled by the exposed rectangle, bent arrows with the id and operation (an Action field, or the fixed one: `SwitchGraph.cpp` `FixedOperation`), a "!" marker per object with a problem. Modes: off / selection (default) / all (Options > Show links, Show all links, toolbar button, saved as `links/mode`); hidden with Show overlays off. It changes nothing in the model. Markers are also what the automation `links` command returns, so the tests read the computed links, not pixels.
* **Panel (`SwitchesPanel`).** A dock per tab (hidden until Options > Switches panel), rows rebuilt 60 ms after a model change; a row click selects and frames (`EditorTab::SelectObjects`, one `SetSelectionCommand` like the mod tree's).
* **Exits (B1, `LinkTargets`).** For door, teleporter, express well, local well, bird portal, level loader, path transition, Elum and Mudokon path transitions: the target's level/path/camera and the arrival rule, from the engine: **Door**: the Door in the target camera with `Door ID == Target Door ID`, first one found (`AE Abe.cpp:7084`, `AO Abe.cpp:9137`; none is fatal: "Couldn't find target door", `Abe.cpp:7091`); **Teleporter**: the Teleporter in the camera with `Teleporter Switch ID == Other Teleporter Switch ID` (`AE Map.cpp:473`, `Teleporter.cpp:226`); **Well**: any WellLocal or WellExpress in the camera whose `Other Well ID` equals the enabled/disabled Well ID of the source (`AE Abe.cpp:5823-5830,5891`; an express well has both, picked by its switch); **Local well**: a point of the path (Enabled/Disabled XPos/YPos); **Bird portal**: the first BirdPortalExit TLV of the exit camera (`AE BirdPortal.cpp:638`; the portal's exit level is hidden in the editor, taken to be this level); level loader and path transitions: the camera only. Camera "number" = the camera's name in the path file as an integer (checked on the real data: Mines 6 door to path 10 camera 18).
* **Resolving (`TargetResolver`).** Same path: searched in the open model. Other path: the file is found (open mod, then beside the tab's own levels folder, then the game data) and loaded into a `Model` kept for the next question (by file and mtime); only for the selected object (show all names destinations without loading). A missing path, camera or arrival object is a result with a message (status bar) and a red "!" on the object.
* **Following (B2).** `EditorMainWindow::GoToTargetOf`: resolve, open the target (`OpenTargetFile`: the mod's file with `onOpenPath`; game data as a **copy that is saved with Save As** so the game's own file can never be overwritten, its pictures read from where they are), select the arrival object by its TLV and top left in that tab (`SelectObjectAt`) or frame the camera. Double-click on the badge (`EditorGraphicsScene::mouseDoubleClickEvent`), Ctrl+G, and the context menu entries "Go to target -> ...". Back/forward: a list of places (file, selected object) like a browser (Alt+Left/Right).
* **Tests.** `SwitchTests.cpp` (roles, graph on `fixtures/switches/path.json`, targets across two files), `EditorAutomationLinksTests.cpp` (links of selection/all/off, markers, panel rows and click, follow in the path, across paths, back/forward, broken exits). The fixture comes from `Source/Tools/audit/roles/make_switch_fixture.py`. Automation: `links`, `switches_panel`, `select_object_at`, `go_to_target`, `go_back`, `go_forward`, `place`. Screenshots: `tour_ae_links_*`, `tour_ae_exit_*`, `tour_ao_links_*` (`audit/tour/t_links.py`).
* **Not done yet (second hand-back):** A4 connecting (drag from a writer's handle / "Connect to..."), B3 "who leads here" (reverse index across the mod: cost is one `Model` load per path file of the level, so on demand), the global switch badge, and the broken-exit check across paths for "show all" (only the selected object loads other paths).

## Second round: connecting, what leads here, the limits, the user's three items (2026-11-29)

* **Connect (A4).** `SwitchConnect` (no UI): `Connect(graph, writer, label, reader, label)` -> a `SwitchPlan` (the fields to change, the history text); a writer with no id takes the reader's, else the lowest free id for both; `Disconnect` gives the field what a new object of the type has (`ReflectedFields::DefaultOf`: 0, hub ids and multi switch inputs 1). `EditorTab::ConnectSwitch/DisconnectSwitch` apply it as one transaction ("Connect Lever to Door via switch 12"). UI: link handle drag, context menu "Connect <field> to..." then a click, "Disconnect <field>". The role table is now authoritative (a hub id has no "switch" in its label and is still an endpoint).
* **What leads here (B3).** `LeadsHere.*`: `QueryFor(object)` (kind, id, camera) and `LeadsHereScanner` (one path file a turn of the event loop through a timer, a `Model` per file, matched with `LinkTargets::Of`); a dock lists the results, double-click goes there (`FollowLead`, in the history). Roots: the folder the tab's path is in, the open mod, the game's data; the first root with a (level, path) wins. Cost: one model load per path (5 to 20 ms), all ~170 AE paths in a few seconds without blocking.
* **Limits.** (a) a game-data copy tab is `SetGameDataCopy`: `IsClean` ignores that it is a temp file, selection commands do not dirty it (`EditorTab::AddCommand`), Save passes when clean, the name says "(game data copy)". (b) "show all": `TargetResolver::Resolve(allowLoad=false)` returns `Pending` and queues the path; `LinkOverlay` loads one per timer tick and repaints; `QFileSystemWatcher` drops a model when its file changes. (c) local well destinations are **absolute path positions**: `Abe::Calc_Well_Velocity_45C530(xSrc, ySrc, xDest, yDest)` uses `xDest - xSrc` (`AE Abe.cpp:8760-8790`, called with `mOnDestX/Y`, `mOffDestX/Y` at `:5692-5701`). (d) the bird portal's exit level is the TLV's `exit_level`; the editor's reflection has it commented out since the first version (`EditorMapObjects.cpp:223`, no reason recorded), so it is read from `SerializeObject()`. (4) short links: an arc over the objects (when the gap is under 60 pixels), outlines on both ends; the Switches panel has tooltips and wider columns.
* **Recent lists.** `[recent] mods=, paths=` in `relive-editor.ini` of the working directory (QSettings `recent/mods`, `recent/paths`, string lists); `AddRecent` on a mod switch and on opening a path; menus rebuilt on show; welcome page lists. Automation `recent_lists` (with `clear`). Pre-populate by writing that file before launching.
* **FG1.** `EditorInfoLayer` (z 2.5M, above the foreground layer 2M; the link overlay 3M, the motion preview 2.6M) draws again, only while the layers are on: the object outlines (`ResizeableRectItem::PaintOutline`, with a light halo), the collision lines and the camera outlines and labels (`CameraGraphicsItem::PaintInfo`). The layers take no mouse, so objects under them were already clickable (test). `EditorGraphicsScene::SetForegroundMode`: Options > Foreground layer (FG1): in game order / dimmed (default, 45 percent) / hidden; setting `sprites/fg1`. The FG ordering test selects "in game order" first.
* **Zoom.** `LinkOverlay` works in screen pixels from the painter's scale (`mUnit` = scene units per pixel): labels (13 px, never over another), arrow heads (12 px, at most a third of the arrow), bends, "!" marks, handles, badges; far out (scale under 0.25) "show all" leaves the labels out, under 0.2 a badge is a dot, and arcs for short links only above half size. `CameraGraphicsItem` labels are 80 x 20 pixels, no larger than a third of the camera's width (the click area follows). World-scaled (part of the level): sprites, LCD text, object names in rectangles.

## Third round: components, roles in the reflection, reflection coverage, far zoom (2026-11-29)

* **Components (DRAWING_AUDIT.md rows 11, 13).** `SpritePlacement.cpp` now takes scale, facing (and sleeping) of Mudokon (AE and AO), Fleech and Glukkon from `MudokonInit`, `FleechInit`, `GlukkonInit` (as Slig, Slog and Greeter already did); the editor's own `tlv.mFacing == ...` copies are deleted. `EditorDisplayPlacementDump` (1,117 rows with facing) is unchanged and passes. Not regenerated: the contact sheets (nothing they show changed: the dump covers facing). **Missing from the components, for the first agent:** the starting animation NAME (Mudokon job/emotion, Fleech asleep, Glukkon type, Slig/Slog asleep names, UXB/Crawling Slig/lever/slurg/work wheel/status light/mine car/slam door names): the `*Init::Result` has scale, standing, facing and `mAsleep` only, so the tables in `SpritePlacement.cpp` (animation names, offsets, the AO/AE draw offsets) stay as the editor's copy; also the flying Slig and sling Mudokon facing/pose (`TrackLineInit` gives the spot only) and `Placement::PlatformsOf` vs `Model`'s `PlatformsMadeBefore` filter (the editor's TLV-id-order rule).
* **Roles are attributes of the fields.** `IReflector::Role(label, SwitchRole, source, note)` (`EditorMapObjects.hpp`; the enum moved there): 124 lines `r.Role(...)` after the `r.Visit` of each switch field in `EditorMapObjects.cpp`. `SwitchRoles::All/Find` collect them from every object type; `PropertyCreator::Role` adds what the game does to the row's tooltip. `SwitchRolesTable.inc` and `switch_roles_data.py` are gone; `gen_switch_roles.py` makes `SWITCH_ROLES.md` from the code. The completeness test stays (every int field with "switch" in its label has a role).
* **Fields the panel did not show** (found by `ReflectionCoverage.EverySerializedFieldOfEveryTlvIsShownOrOnTheListWithAReason`: each serialized key of a default object is changed in the json, the object read back, the reflections compared; a string that names an enum value counts as shown if the object reflects a field with that value): bird portal **exit level** (commented out in the first version, no reason recorded), the **Slig bound id and disabled resources** of Slig bound left, right and persist (the reflection showed nothing of them, so a bound could not be tied to its Sligs), express well **disabled XPos/YPos** and local well **disabled level/path** (AO fields kept in the data, not used by the game for that well type: tooltips say so). No field is on the exclusion list (`kNotShown` is empty).
* **Far zoom.** Below a quarter of the size, "show all" draws only the exits and the warnings (the switch links, their labels and outlines are left out: the cluster was unreadable); the switch links return from a quarter up.
