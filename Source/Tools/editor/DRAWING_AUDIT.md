# Drawing audit

Where each fact the editor draws comes from, how it is checked, and what looks wrong. Part 1 (this file) is from reading the code and the tests as they are. Part 2, the side-by-side game against editor contact sheets with pixel differences per type, is NOT done yet (see the end).

Source classes: S = shared code the game also calls (cannot drift); R = re-implementation in the editor or glue that the game does not call, checked only by tests; E = editor-only.

| Type group | Fact | Class | Where | How checked |
|---|---|---|---|---|
| LCD screens, status boards, gas countdown, brew machine counter, colourful meter text | text layout, glyph rows, flicker | S | `LcdLayout`, `LcdMessages`, `LcdFontAtlas` | LcdLayout unit tests; game output proofs; editor zoomed screenshots by eye (`build-ui/shots/lcd_*_zoom.png`) |
| Colourful meter gauge | bar geometry, colours, initial fill, countdown possible | S | `MeterLayout` (since fec85fd5c) | game old vs new 0 px (mines 6, Bonewerkz 11); editor unit test; not yet compared against a game screenshot |
| Types whose runtime place differs from the rectangle (moving bomb, flying slig, bat, sling mudokon, web line, hanging fleech, lift, trap door, drill, pull ring, security door, glukkon switch, motion detector, meat saw, door flame, dove, door) | where the object ends up | R | `DisplayPlacement` (rules written after reading each game constructor) | `DisplayDumpTests`: every row of the spawn dump, 1,117 of 1,117, exact; needs the original data and the dump (env gated) |
| Authored rectangle to standing position | floor search, platform order, no-floor offset | S (Placement) + R (`Model::StandingOf` filter by TLV id order) | `Placement`, `ModelMutations.cpp` | 5,029 sprite anchor rows, 0 mismatches (7 AE Barracks overlay-108 doors skipped: version 21 data lacks overlay_id) |
| Starting animation of Slig, Slog, Crawling Slig, UXB, Fleech, Mudokon | which animation from TLV fields | R | `SpritePlacement.cpp` | dump rows (animation name per row) |
| Level to animation tables (foot switch, slam door, AO lever, AE level index) | which art per level | R | `SpritePlacement.cpp` `AeFootSwitchAnim`, `AeSlamDoorAnim`, `AoLeverAnim` | dump rows only; to be replaced by the shared resolver (item 4) |
| Door theme and overlay hacks | door art | R | `DisplayPlacement::Door`, `SpritePlacement.cpp` | dump rows; doors tolerance 1.1 px |
| Table driven blocks (lever, UXB, work wheel, electric wall, security orb/claw, slurg, slap lock, mine car, sacks, train door, locker, buttons, door blocker, brew machine, tortured mud, water, background animations, hint fly, locks, timed mine, bell hammer, glukkon bg) | animation name, scale, facing, offset | R | `SpritePlacement.cpp` tables | dump rows: x exact, y within 1, scale, flip, animation names |
| Background animation resource ids | id to animation | R | `kAeBgAnims`, `kAoBgAnims` | dump rows |
| Frame drawn | first frame of the starting animation, frame offsets from the converted animation json | E | `SpriteLoader` | by eye only; frame 0 is what the game shows at spawn for idle types but not for ones that start mid animation |
| AO wells | baked layer, blend | S (game draws its own baked layer) | `AO::Well` | 56/56 cameras, 48/48 animated, 490/493 scenario frames |
| Paramite, Scrab runtime facing | facing | R, drawn facing right | note in `DisplayPlacement` | not checked beyond the note |

## Things that look wrong or weak

1. R rows are only as good as the dump: types absent from the dump (or with few rows, e.g. 1 crawling_slig_button, 2 security_claw) have almost no evidence.
2. The level to animation tables are copies of game switch statements; the one place that can drift without a test failing if the game changes.
3. Frame 0 versus what the game shows: types that start on a non-zero frame or with a randomised frame are not compared anywhere.
4. Pixel level agreement of the editor's draw (scale, blend, palette) with the game's is not measured for any type yet; only anchors, scale, flip and names are.
5. Seven AE Barracks overlay-108 doors are not checked (old path data).

## Part 2: the editor against the game, side by side

Run by `Source/Tools/audit/drawing_audit.py` (see its header). Per drawn type one instance from the spawn dump (a camera where the type has one instance if there is one). The game is the real engine, headless (`SDL_VIDEO_DRIVER=offscreen`): `start` the camera, `show_only <type> x y` (only that object and the camera picture are drawn), screenshot. The editor is the real editor under `QT_QPA_PLATFORM=offscreen`, sprites on, **overlays off** (new Options > Show overlays: no rectangles, lines, camera outlines or names, camera picture opaque), at scale 2, the camera cropped and resized to the game picture (AE 640x480, AO 640x240). Both runs use the same data directory (one argument to the script): AE `editor_game_data2/ae`, AO `editor_game_data2/ao_unbaked`.

The numbers are for the **footprint**: the pixels an object changes in a picture (the picture with it against the same picture without it; game: `show_only` of nothing; editor: sprites off), inside the editor's sprite box plus 16 pixels (the editor draws every object of the camera, the game picture has only this one).

* IoU: how much of the two footprints is shared (1.0 = the same pixels).
* centre: the footprints' centres in game pixels, editor then game (a few pixels is the rounding of the sprite's place; more is a different frame or a different object).
* mean diff and "over 32": over the box of both footprints, the editor picture against the game picture (0 to 255 per channel, and the share of pixels that differ by more than 32 summed over channels). "bg": the same share for the pictures WITHOUT the object, i.e. how much of the difference is the background not matching.
* The game picture is taken 5 frames after the camera loaded: an animated object shows whatever frame it is on, the editor draws the first frame of the starting animation.

The editor draws the camera picture only. The game also draws the camera's foreground layers, its lighting and its shadows, so the background never matches to the pixel (bg is 0 to 35 percent in the tables) and an object that stands behind a foreground layer in the game is in front of it in the editor.

Contact sheets (editor | game | difference per type, labelled): `build-ui/audit/ae/contact_sheet_ae.png`, `build-ui/audit/ao2/contact_sheet_ao.png`. Numbers: `audit_ae.json`, `audit_ao.json` beside them; the editor and game pictures per type: `rows/` and `game_*.png`.

### AE

| type | game object / animation | IoU | footprint px editor / game | centre editor / game | mean diff | over 32 pct | bg over 32 pct |
|---|---|---|---|---|---|---|---|
| background_animation | BackgroundAnimation / BG_Mine_Fan | 0.719 | 4647 / 5620 | [190.5, 73.6] / [189.4, 69.9] | 8.01 | 26.5 | 5.1 |
| boom_machine | BoomMachinePipe / BoomMachine_Pipe_Idle | 0.0 | 535 / 0 | [152.1, 338.5] / None | 34.38 | 80.3 | 0.0 |
| crawling_slig | CrawlingSlig / CrawlingSlig_Snoozing | 0.672 | 668 / 875 | [67.1, 188.9] / [66.1, 189.6] | 19.5 | 58.5 | 33.7 |
| crawling_slig_button | CrawlingSligButton / CrawlingSligButton | 0.865 | 378 / 366 | [325.4, 344.6] / [324.6, 345.5] | 29.83 | 74.7 | 9.8 |
| door | Door / Door_Open | 0.0 | 491 / 0 | [107.2, 84.1] / None | 26.93 | 68.4 | 0.0 |
| door_blocker | DoorBlocker / Door_Lock_Idle | 0.529 | 3290 / 1962 | [368.9, 325.7] / [368.7, 325.9] | 18.01 | 51.8 | 9.0 |
| drill | Drill / Drill_Horizontal_Off | 0.0 | 852 / 0 | [234.7, 256.7] / None | 14.27 | 43.7 | 8.6 |
| electric_wall | ElectricWall / Electric_Wall | 0.582 | 3354 / 4352 | [566.9, 124.6] / [562.3, 122.3] | 32.81 | 69.0 | 5.8 |
| foot_switch | FootSwitch / Foot_Switch_Bonewerkz_Idle | 0.704 | 611 / 660 | [150.5, 360.5] / [151.3, 361.3] | 12.78 | 47.2 | 18.8 |
| glukkon | Glukkon / Glukkon_Dripik_Speak1 | 0.527 | 4118 / 4075 | [284.8, 129.8] / [293.4, 137.7] | 21.45 | 55.0 | 36.4 |
| lever | Lever / Lever_Idle | 0.839 | 1329 / 1280 | [585.4, 375.6] / [584.8, 374.4] | 10.7 | 28.0 | 7.8 |
| lift_point | Rope / AE_Rope | 0.0 | 719 / 0 | [437.4, 319.7] / None | 10.13 | 34.7 | 11.1 |
| mine | Mine / Mine | 0.832 | 603 / 606 | [67.6, 387.2] / [67.5, 386.7] | 20.57 | 56.4 | 22.7 |
| motion_detector | MotionDetectorLaser / MotionDetector_Laser | 0.0 | 552 / 0 | [306.0, 201.2] / None | 18.24 | 36.8 | 0.0 |
| mudokon | Mudokon / Mudokon_CrouchScrub | 0.424 | 2063 / 2053 | [460.5, 372.2] / [466.7, 379.9] | 24.91 | 63.2 | 4.0 |
| security_claw | SecurityOrb / Security_Orb | 0.744 | 437 / 505 | [433.4, 63.0] / [434.4, 62.2] | 16.68 | 52.0 | 16.4 |
| security_orb | SecurityOrb / Security_Orb | 0.927 | 578 / 576 | [170.9, 56.1] / [171.5, 55.6] | 20.95 | 74.2 | 0.0 |
| slam_door | SlamDoor / Slam_Door_Industrial_Closed | 0.76 | 2816 / 2824 | [501.4, 336.3] / [499.9, 330.5] | 9.6 | 30.5 | 17.0 |
| slig | Slig / Slig_Speak1 | 0.213 | 364 / 580 | [417.5, 51.7] / [418.2, 60.8] | 7.33 | 29.4 | 0.6 |
| slig_get_pants | SligGetPantsAndWings / CrawlingSligLocker_Closed | 0.765 | 2924 / 3332 | [582.5, 335.2] / [583.7, 336.2] | 7.33 | 20.1 | 2.0 |
| slig_get_wings | SligGetPantsAndWings / CrawlingSligLocker_Closed | 0.719 | 2934 / 3486 | [323.4, 139.2] / [324.2, 138.8] | 12.73 | 39.3 | 19.6 |
| slog | Slog / Slog_Sleeping | 0.473 | 1539 / 2341 | [508.5, 330.3] / [503.9, 335.3] | 16.39 | 50.3 | 8.0 |
| train_door | TrainDoor / Door_Train_Closing | 0.405 | 528 / 1012 | [323.5, 204.0] / [323.2, 212.3] | 54.42 | 77.3 | 5.7 |
| trap_door | TrapDoor / Trap_Door_Closed | 0.874 | 1621 / 1628 | [125.5, 215.5] / [125.4, 217.1] | 11.36 | 38.6 | 10.8 |
| work_wheel | WorkWheel / Work_Wheel_Idle | 0.785 | 1041 / 1024 | [502.2, 56.7] / [502.8, 55.5] | 13.75 | 41.7 | 7.4 |

Not compared (AE): bone_bag: FileNotFoundError(2, 'No such file or directory'); falling_item: editor draws no sprite (none); glukkon_switch: editor draws no sprite (none); security_door: editor draws no sprite (none); slig_bound_left: editor draws no sprite (none); slig_bound_right: editor draws no sprite (none); status_light: editor draws no sprite (none)

### AO

| type | game object / animation | IoU | footprint px editor / game | centre editor / game | mean diff | over 32 pct | bg over 32 pct |
|---|---|---|---|---|---|---|---|
| background_animation | BackgroundAnimation / BG_Windmill1 | 0.15 | 1245 / 334 | [115.4, 84.1] / [117.2, 81.4] | 11.35 | 43.0 | 9.4 |
| background_glukkon | AO::BackgroundGlukkon / Background_Glukkon_Idle | 0.396 | 361 / 510 | [163.7, 125.8] / [166.7, 127.3] | 8.26 | 23.3 | 3.9 |
| bat | AO::Bat / Bat_Unknown | 0.0 | 21 / 22 | [530.3, 38.9] / [522.8, 32.3] | 4.43 | 5.1 | 1.4 |
| bell_hammer | AO::BellHammer / BellHammer_Idle | 0.338 | 660 / 860 | [255.4, 92.0] / [258.7, 90.9] | 9.91 | 33.1 | 7.0 |
| boom_machine | BoomMachinePipe / BoomMachine_Pipe_Idle | 0.0 | 246 / 0 | [536.5, 72.9] / None | 29.07 | 74.2 | 4.8 |
| chime_lock | AO::Bells / SmallChime | 0.0 | 60 / 149 | [521.3, 80.8] / [527.0, 64.9] | 14.92 | 29.4 | 15.4 |
| door | Door / Door_Open | 0.0 | 96 / 0 | [535.3, 63.8] / None | 3.91 | 4.8 | 0.0 |
| door_flame | AO::DoorFlame / Fire | 0.0 | 171 / 0 | [98.8, 91.3] / None | 17.44 | 54.5 | 22.4 |
| electric_wall | ElectricWall / Electric_Wall | 0.52 | 2007 / 1572 | [470.3, 183.2] / [468.6, 178.1] | 17.15 | 43.5 | 14.6 |
| flint_lock_fire | AO::FlintLockFire / FlintLock_Hammers_Disabled | 0.293 | 807 / 1631 | [357.7, 64.2] / [358.8, 65.9] | 8.69 | 27.6 | 16.9 |
| foot_switch | AO::FootSwitch / Foot_Switch_Temple | 0.691 | 567 / 461 | [186.9, 208.0] / [191.4, 207.6] | 13.31 | 53.7 | 0.0 |
| hint_fly | AO::HintFly / HintFly | 0.0 | 10 / 287 | [418.5, 117.8] / [418.5, 127.2] | 17.05 | 31.0 | 10.0 |
| honey_sack | AO::HoneySack / HoneySack_Hanging | 0.63 | 826 / 812 | [314.2, 71.9] / [319.4, 71.4] | 28.68 | 69.5 | 36.5 |
| lever | AO::Lever / RuptureFarms_Lever_Idle | 0.277 | 743 / 516 | [396.3, 155.7] / [405.2, 167.7] | 9.18 | 23.5 | 9.8 |
| lift_point | Rope / Rope_R1 | 0.0 | 0 / 0 | None / None | 47.0 | 100.0 | 100.0 |
| meat_sack | AO::MeatSack / MeatSack_Hit | 0.716 | 3616 / 3442 | [347.3, 71.4] / [352.1, 71.7] | 9.72 | 37.7 | 5.6 |
| meat_saw | AO::MeatSaw / MeatSaw_Moving | 0.023 | 761 / 729 | [229.3, 121.7] / [234.9, 139.5] | 19.77 | 50.9 | 10.0 |
| mine | Mine / Mine | 0.676 | 285 / 305 | [496.7, 204.8] / [499.4, 204.2] | 22.92 | 67.7 | 35.3 |
| motion_detector | AO::MotionDetector / MotionDetector_Flare | 0.0 | 178 / 87 | [189.6, 70.1] / [212.2, 64.5] | 11.57 | 28.4 | 3.3 |
| moving_bomb | AO::MovingBomb / MovingBomb | 0.48 | 1318 / 1258 | [576.7, 144.7] / [579.6, 138.6] | 21.56 | 61.8 | 3.0 |
| mudokon | AO::Mudokon / Mudokon_CrouchScrub | 0.286 | 1183 / 887 | [412.5, 190.4] / [420.5, 193.5] | 16.24 | 40.2 | 15.0 |
| paramite | AO::Paramite / Paramite_Idle | 0.126 | 886 / 878 | [445.2, 189.4] / [410.0, 191.7] | 14.82 | 47.8 | 1.3 |
| rock_sack | AO::RockSack / RockSack_Idle | 0.587 | 1528 / 1837 | [58.3, 43.3] / [62.8, 45.0] | 11.83 | 47.1 | 15.9 |
| rolling_ball_stopper | RollingBallStopper / Stone_Ball_Stopper | 0.664 | 953 / 1060 | [479.2, 168.9] / [483.4, 170.2] | 3.87 | 11.0 | 1.4 |
| security_orb | AO::SecurityOrb / Security_Orb | 0.632 | 274 / 250 | [201.6, 66.6] / [204.9, 65.4] | 35.35 | 82.8 | 42.4 |
| slig | AO::Slig / Slig_Idle | 0.439 | 987 / 1455 | [354.2, 181.9] / [356.4, 185.2] | 11.5 | 41.2 | 17.6 |
| sling_mudokon | AO::SlingMudokon / Mudokon_Sling_Idle | 0.0 | 1074 / 0 | [289.6, 175.2] / None | 12.41 | 35.0 | 4.0 |
| slog | AO::Slog / Slog_Growl | 0.521 | 1526 / 1245 | [379.0, 149.7] / [370.4, 150.6] | 16.71 | 49.3 | 5.6 |
| timed_mine | TimedMine / TimedMine_Idle | 0.297 | 357 / 360 | [332.6, 197.1] / [329.5, 195.6] | 14.48 | 42.8 | 8.0 |
| uxb | AO::UXB / UXB_Active | 0.586 | 317 / 373 | [363.1, 112.7] / [367.2, 111.4] | 18.33 | 52.6 | 12.7 |
| z_ball | AO::ZBall / Swinging_Ball_Normal | 0.625 | 6953 / 7202 | [284.0, 137.5] / [289.5, 140.1] | 7.3 | 25.0 | 3.1 |

Not compared (AO): dove: editor draws no sprite (none); falling_item: editor draws no sprite (none); honey: editor draws no sprite (none); lift_mudokon: editor draws no sprite (none); light_effect: editor draws no sprite (none); main_menu_controller: editor draws no sprite (none); pull_ring_rope: FileNotFoundError(2, 'No such file or directory'); ring_mudokon: editor draws no sprite (none); rolling_ball: editor draws no sprite (none); security_door: editor draws no sprite (none); slig_bound_left: editor draws no sprite (none); slig_bound_right: editor draws no sprite (none); trap_door: FileNotFoundError(2, 'No such file or directory'); well_express: editor draws no sprite (none); well_local: editor draws no sprite (none)

## What the comparison found, and what it cannot say

* Most types draw in the right place: footprint centres within about 1 pixel in AE (background animation, crawling slig, button, door blocker, foot switch, lever, mine, security orb and claw, slam door, slig get pants and wings, trap door, work wheel, electric wall) and within about 5 in AO. The editor's AO camera offset (258, 114) is hard coded; the AO centres run a few pixels off in both directions, which a single offset would not do. Not investigated.
* Centres that are far off: AE slig (9 px in y), glukkon (8, 8), mudokon (6, 7), slog (5, 5), train door (9 in y, and the footprints differ in size: 528 against 1012 pixels), slam door (6 in y); AO lever (9, 12), meat saw (6, 18), chime lock (16 in y), paramite (35 in x: the editor draws it facing right, the game turned it), hint fly (10 in y), motion detector (22 in x). For the speaking or animated types the game picture is another frame; for the others no cause is known. They are listed, not fixed: finding the cause needs the exact frame the game shows, and the audit takes its picture 5 frames in.
* IoU 0 with a footprint on both sides (AO bat, AE and AO motion detector, AO meat saw): another frame or another object of the same TLV. A TLV can make several objects (boom machine: button and pipe; lift: lift and rope; door: door and flame), and the audit takes the first dump row that has a position, not necessarily the one the editor draws. Not a verdict on the editor.
* Game footprint 0 while the editor draws something: AE door (open: the game draws nothing), AE drill (Drill_Horizontal_Off is behind the camera's foreground layer in the game), AE lift point, AO door flame, boom machine, sling mudokon, door. Known limit: **the editor draws no foreground layers**, so an object the game hides behind one looks visible in the editor. A real difference, but not a drawing bug of the type.
* Not drawn by the editor, so not compared (on purpose, see SPRITE_COVERAGE.md): falling item, glukkon switch, security door, slig bound left and right, status light (AE); dove, falling item, honey, lift mudokon, light effect, main menu controller, ring mudokon, rolling ball, security door, slig bounds, wells (AO).
* Not compared for another reason: AE bone bag and AO pull ring rope and trap door: the engine run for the type crashed (below), so there is no game picture. 19 AE and 3 AO types of the dump had no instance the audit could match to a game object (the dump's class and position against `dump_objects`).
* Engine bugs found by this: a `start` after a `show_only` in one script run, and some AO runs, trip AddressSanitizer heap-use-after-free in the engine (`WriteListOrder` called from `QuikSave::DoQuicksave` in `Automation::Start`; `Engine::RunFrame` reading a freed object, AE bone bag and AO pull ring rope). The audit works round them with one engine run per type. Not fixed here: they are in the engine's object list handling.
* The metric is blunt: lighting and foreground layers keep the background 0 to 35 percent different. The sheets are the check to read; the numbers rank types for a closer look.
* No editor drawing bug was fixed from this: nothing in it was clear enough to fix without the exact frame. What did change in the editor: the Show overlays option and the `@visible:` automation target the audit needed, and the camera picture is opaque with overlays off.
