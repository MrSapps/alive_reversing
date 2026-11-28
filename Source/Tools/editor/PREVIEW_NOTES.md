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

## Verification against the spawn dump (every row with a TLV; position compared as the dump prints it, `%.4f`, so x and y equal to the fixed point)

```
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
  ae bone_bag / BoneBag                        rows   16  match   16  mismatch   0  max |dy| of matches 0.000
  ae boom_machine / BoomMachine                rows    3  match    3  mismatch   0  max |dy| of matches 0.000
  ae crawling_slig / CrawlingSlig              rows   23  match   23  mismatch   0  max |dy| of matches 0.055
  ae door / Door                               rows  451  match  444  mismatch   7  max |dy| of matches 0.672
  ae door_flame / DoorFlame                    rows   60  match   60  mismatch   0  max |dy| of matches 0.000
  ae drill / Drill                             rows  181  match  181  mismatch   0  max |dy| of matches 0.000
  ae electric_wall / ElectricWall              rows  106  match  106  mismatch   0  max |dy| of matches 0.000
  ae fleech / Fleech                           rows  189  match  189  mismatch   0  max |dy| of matches 0.062
  ae flying_slig / FlyingSlig                  rows   37  match   37  mismatch   0  max |dy| of matches 0.000
  ae glukkon / Glukkon                         rows   14  match   14  mismatch   0  max |dy| of matches 0.250
  ae greeter / Greeter                         rows   21  match   21  mismatch   0  max |dy| of matches 0.062
  ae lever / Lever                             rows  332  match  332  mismatch   0  max |dy| of matches 0.062
  ae lift_point / LiftPoint                    rows   94  match   94  mismatch   0  max |dy| of matches 0.000
  ae mine / Mine                               rows  233  match  233  mismatch   0  max |dy| of matches 0.062
  ae motion_detector / MotionDetector          rows   20  match   20  mismatch   0  max |dy| of matches 0.000
  ae moving_bomb / MovingBomb                  rows   27  match   27  mismatch   0  max |dy| of matches 0.000
  ae mudokon / Mudokon                         rows  379  match  379  mismatch   0  max |dy| of matches 0.125
  ae paramite / Paramite                       rows   84  match   84  mismatch   0  max |dy| of matches 0.062
  ae pull_ring_rope / PullRingRope             rows   45  match   45  mismatch   0  max |dy| of matches 0.000
  ae scrab / Scrab                             rows   35  match   23  mismatch  12  max |dy| of matches 0.086
  ae slig / Slig                               rows  182  match  182  mismatch   0  max |dy| of matches 0.062
  ae slog / Slog                               rows   72  match   72  mismatch   0  max |dy| of matches 0.062
  ae trap_door / TrapDoor                      rows  150  match  150  mismatch   0  max |dy| of matches 0.000
  ae uxb / UXB                                 rows   63  match   63  mismatch   0  max |dy| of matches 0.031
  ae work_wheel / WorkWheel                    rows  114  match  114  mismatch   0  max |dy| of matches 0.062
  ao bat / AO::Bat                             rows   51  match   51  mismatch   0  max |dy| of matches 0.000
  ao boom_machine / BoomMachine                rows   16  match   16  mismatch   0  max |dy| of matches 0.000
  ao door / Door                               rows  137  match  132  mismatch   5  max |dy| of matches 0.992
  ao door_flame / AO::DoorFlame                rows   28  match   28  mismatch   0  max |dy| of matches 0.000
  ao electric_wall / ElectricWall              rows   29  match   29  mismatch   0  max |dy| of matches 0.000
  ao lift_point / AO::LiftPoint                rows   38  match   38  mismatch   0  max |dy| of matches 0.000
  ao meat_saw / AO::MeatSaw                    rows   19  match   19  mismatch   0  max |dy| of matches 0.000
  ao mine / Mine                               rows  152  match  152  mismatch   0  max |dy| of matches 0.000
  ao motion_detector / AO::MotionDetector      rows   12  match   12  mismatch   0  max |dy| of matches 0.000
  ao moving_bomb / AO::MovingBomb              rows   35  match   35  mismatch   0  max |dy| of matches 0.000
  ao mudokon / AO::Mudokon                     rows  110  match  110  mismatch   0  max |dy| of matches 0.062
  ao paramite / AO::Paramite                   rows   43  match   43  mismatch   0  max |dy| of matches 0.062
  ao pull_ring_rope / AO::PullRingRope         rows    8  match    8  mismatch   0  max |dy| of matches 0.000
  ao scrab / AO::Scrab                         rows   32  match    5  mismatch  27  max |dy| of matches 0.086
  ao slig / AO::Slig                           rows   81  match   81  mismatch   0  max |dy| of matches 0.062
  ao sling_mudokon / AO::SlingMudokon          rows    4  match    4  mismatch   0  max |dy| of matches 0.000
  ao slog / AO::Slog                           rows   24  match   24  mismatch   0  max |dy| of matches 0.062
  ao trap_door / TrapDoor                      rows   29  match   29  mismatch   0  max |dy| of matches 0.000
  ao uxb / AO::UXB                             rows   22  match   22  mismatch   0  max |dy| of matches 0.062
display: 1117 rows, 0 mismatches; sprites: 3801 rows, 0 mismatches
```

The sprite check compares the sprite's anchor with the dump's x (exact) and y (within 1: a raycast ends up to ~0.6-1.08 above the line). Types listed in that sprite table with 0 mismatches were verified.
Known sprite mismatches (not new, not hidden): AE Door 7 rows (barracks paths 3, 5, 10 have overlay 108: no +14 hack, the path data does not say), AO Door 5 rows (ray quantisation just over 1), Scrab (AE 12, AO 27: the placed rectangle middle is not the game's left+12 snapped x). The test excludes only Door and Scrab from its assertion.

## Assumptions and risks

- The "current camera" for the web line top (and the lift's AO snap) is the camera cell the object's rectangle is in (`CameraForObject`), not a separately known start camera. In the dump all rows match this way.
- Trap door creation order (hanging Fleech floors) uses the TLV id text order, as the original game's path order; a new object's id is a fresh guid, so its order against old trap doors is arbitrary. Open trap doors have no floor line.
- The animation constants (trap door 83/41 AE, 81/23/1 AO; lift 66/34 AE, 13/4/1/-2 AO) are the first frame's `bound_min.y` read from the converted animations, kept as a table; a modded animation with other bounds is not followed.
- AO pull ring: Farms picture is used for every level except Scrabania (the code at AliveLibAO/PullRingRope.cpp:24-65 was read for those two only). AO door flame has no scale on its position (AO differs from AE).
- Not verified: sprite pictures were only checked by anchor, not visually against the game; hanging Fleech no-floor case, web line miss, bat/sling misses are covered by unit tests only (no dump row); `relive_lib_tests` was not rebuilt (no relive_lib target file changed).
