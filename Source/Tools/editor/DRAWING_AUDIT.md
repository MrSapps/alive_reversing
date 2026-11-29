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

## Re-implementation list after Stage 11 (checked on the merged tree)

Each R row of the table above, and what covers it now:

| Row | Now | What is left, and why |
|---|---|---|
| Types whose runtime place differs from the rectangle (moving bomb, flying slig, bat, sling mudokon, web line, hanging fleech, lift, trap door, pull ring, security door, glukkon switch, motion detector, meat saw, door flame, dove, door) | S: `DisplayPlacement` calls the components of `ObjectInit/` that the constructors call (`TrackLineInit`, `FixedPositionInit`, `LiftInit`, `PlatformInit`, `FleechInit::HangingSpot`, `MeatSawInit`, `DoveInit`, `DoorInit`). The drill is the other agent's component (`DrillMotion`, in the table above). | A Dove that is not pixel perfect is placed by two random numbers at run time: the editor draws it at its rectangle and says so. |
| Authored rectangle to standing position | S: `Placement::StandingOfLines` is the ray every constructor calls (`SligInit`, `SlogInit`, `ScrabInit`, ... 20 components). | `Model::StandingOf`'s filter of the platforms by TLV id order stays R: the game's order is the order its objects are made, which only the editor's saved ids can say. Tested by the 5,029-row anchor test and the placed-objects-in-game test. |
| Starting animation of Slig, Slog, Crawling Slig, UXB, Fleech, Mudokon | still R (`SpritePlacement.cpp`) | The components own position, scale, facing and sleep state, not the choice of the starting animation: that choice sits in each constructor's `Init` and is mixed with resource loading. Moving it needs each constructor to ask a component for an `AnimId`, one type per commit with a proof as before; not cheap, so not done here. |
| Level to animation tables (foot switch, slam door, AO lever, AE level index) | S: gone with Stage 10: these types are themed (`Themes`, `theme.json`, the TLV's `theme`), and the editor reads the same theme facts as the game. | none |
| Door theme and overlay hacks | S: `DoorInit` takes the theme's y adjustment as an input; the door's art is a theme. | none |
| Table driven blocks (lever, UXB, work wheel, electric wall, ...) | still R (`SpritePlacement.cpp` tables: animation name, scale, facing, offset) | Each is a copy of a constructor's choice of `AnimId`; the same reason as the starting animations. Checked by every dump row. |
| Background animation resource ids | still R (`kAeBgAnims`, `kAoBgAnims`) | The game's table is `BgAnimRec` in `AnimResources.cpp`; sharing it means compiling that whole table into the editor glue (and the CRT rule of CLAUDE.md applies). The editor's copy is 5 AE and 15 AO rows. |
| Paramite, Scrab runtime facing | still R (drawn facing right) | The facing depends on where Abe is when the object is made (a run time input of `ScrabInit`); the editor has no Abe. |

So the list is not empty: what is left is the starting animation choice, the table driven blocks and the background animation ids (all "which `AnimId`"), plus the two run time cases. A shared "which animation" function per constructor is the next piece if the user wants the list empty.

## Part 2: the editor against the game, side by side

Run by `Source/Tools/audit/drawing_audit.py` (see its header; both runs take ONE data directory: AE `editor_game_data2/ae`, AO `editor_game_data2/ao_unbaked`). Per drawn type one TLV from the spawn dump (a camera where the type has one instance if there is one):

* **The editor draws first, and says what it drew** (new automation fields `spriteAnimation`, `spriteFlipped`). The game row compared is the one of the dump whose animation is the one the editor draws (a TLV can make several objects: boom machine button and pipe, a lift and its rope, a door and its flame), found in the game by class and position (`dump_objects`).
* **The game**: the real engine, headless (`SDL_VIDEO_DRIVER=offscreen`), one engine run per type: `start`, 1 frame, `show_only <type>,eFG1` (only that object, the camera picture and the camera's FG1 layers are drawn), screenshot; and the same with `show_only eFG1` (the picture without the object). `dump_objects` at the time of the picture gives the frame, flip and animation the game shows.
* **The editor**: the real editor under `QT_QPA_PLATFORM=offscreen`, overlays off, camera layers on (new), at scale 2, cropped and resized to the game's picture (AE 640x480, AO 640x240), only the compared object drawing its sprite (`set_sprite_object`), at the frame the game shows or the next one (the dump and the picture are a frame apart; the better is reported as `frame_used`), with and without sprites.
* **The numbers**: the footprint is the pixels the object changes in a picture, inside the editor's sprite box plus 16 pixels. IoU is how much of the two footprints is shared. The gap is the distance between the footprints' centres in game pixels. "Best shift" is the shift of the editor's footprint that covers the game's best: a real offset moves the whole shape (a large shift with a much better IoU), a different frame or the game's lighting does not (a shift of 0 to 1 pixel, IoU barely better). 1 game pixel is 0.575 level units in x and 1 in y (AE 0.5).

Contact sheets (editor | game | difference per type, labelled): `build-ui/audit/ae5/contact_sheet_ae.png`, `build-ui/audit/ao5/contact_sheet_ao.png`; numbers beside them in `audit_ae.json`, `audit_ao.json`; the pictures in `rows/` and `game_*.png`.

### AE (43 types compared)

| type | IoU | gap | best shift (IoU there) | game shows | note |
|---|---|---|---|---|---|
| background_animation | 0.719 | 4.0 | [0, 1] (0.761) | BG_Mine_Fan |  |
| bone_bag | 0.886 | 0.6 | [0, 1] (0.898) | BoneBag_Idle |  |
| boom_machine | 0.84 | 1.5 | [-1, 1] (0.983) | BoomMachine_Button_On | the game shows another animation (BoomMachine_Button_On) |
| brew_machine | 0.385 | 3.0 | [0, -1] (0.392) | BrewMachine_Button |  |
| crawling_slig | 0.723 | 1.5 | [0, 0] (0.723) | CrawlingSlig_Snoozing |  |
| crawling_slig_button | 0.865 | 1.2 | [-1, 0] (0.893) | CrawlingSligButton |  |
| door | 0.0 | None | [0, 0] (-1.0) | Door_Open |  |
| door_blocker | 0.829 | 1.6 | [-1, 1] (0.893) | Door_Lock_Idle |  |
| door_flame | 0.0 | None | [0, 0] (-1.0) | Fire |  |
| drill | 0.385 | 0.9 | [-3, -1] (0.521) | Drill_Horizontal_On | the game shows another animation (Drill_Horizontal_On) |
| electric_wall | 0.93 | 1.4 | [0, 1] (0.931) | Electric_Wall |  |
| fleech | 0.521 | 2.8 | [-2, 3] (0.593) | Fleech_Idle |  |
| flying_slig | 0.062 | 35.9 | [1, 12] (0.181) | - | the object moves at run time (21.1 px between spawn and the picture) |
| foot_switch | 0.704 | 1.1 | [0, 1] (0.743) | Foot_Switch_Bonewerkz_Idle |  |
| glukkon | 0.712 | 6.0 | [2, -1] (0.736) | Glukkon_Dripik_Speak1 | the game shows another animation (Glukkon_Dripik_Speak1) |
| greeter | 0.589 | 7.9 | [6, -2] (0.777) | - | the object moves at run time (3.0 px between spawn and the picture) |
| lever | 0.839 | 1.3 | [0, -1] (0.91) | Lever_Idle |  |
| lift_point | 0.0 | None | [0, 0] (-1.0) | LiftPlatform_Mines |  |
| meat_sack | 0.893 | 1.2 | [-1, 1] (0.97) | MeatSack_Idle |  |
| mine | 0.832 | 0.5 | [0, -1] (0.919) | Mine |  |
| mine_car | 0.479 | 7.6 | [0, -1] (0.485) | Mine_Car_Open |  |
| motion_detector | 0.0 | None | [0, 0] (-1.0) | MotionDetector_Flare |  |
| moving_bomb | 0.837 | 2.6 | [-2, -1] (0.939) | MovingBomb |  |
| mudokon | 0.775 | 3.4 | [-1, 0] (0.78) | Mudokon_CrouchScrub |  |
| paramite | 0.077 | 40.6 | [-12, 1] (0.165) | Paramite_Idle | facing differs (the game turned it at run time) |
| pull_ring_rope | 0.771 | 1.2 | [0, 1] (0.872) | PullRingRope_Idle |  |
| rock_sack | 0.868 | 0.6 | [0, 0] (0.868) | RockSack_Idle |  |
| scrab | 0.486 | 15.0 | [3, 0] (0.515) | Scrab_StandToWalk | the game shows another animation (Scrab_StandToWalk) |
| security_claw | 0.744 | 1.1 | [0, 1] (0.793) | Security_Orb |  |
| security_orb | 0.862 | 1.6 | [-1, 1] (0.933) | Security_Orb |  |
| slam_door | 0.8 | 2.3 | [0, -1] (0.824) | Slam_Door_Industrial_Closed |  |
| slap_lock | 0.672 | 0.6 | [0, 1] (0.697) | SlapLock_Initiate |  |
| slig | 0.281 | 3.4 | [0, 2] (0.306) | Slig_Idle |  |
| slig_get_pants | 0.765 | 1.6 | [0, 1] (0.796) | CrawlingSligLocker_Closed |  |
| slig_get_wings | 0.719 | 0.9 | [0, 0] (0.719) | CrawlingSligLocker_Closed |  |
| slog | 0.467 | 7.3 | [-4, 1] (0.603) | Slog_Sleeping |  |
| slurg | 0.549 | 3.6 | [-2, -1] (0.651) | - |  |
| tortured_mudokon | 0.503 | 3.3 | [0, 1] (0.513) | Tortured_Mudokon |  |
| train_door | 0.775 | 1.2 | [-1, 1] (0.891) | Door_Train_Closing |  |
| trap_door | 0.882 | 1.5 | [0, 1] (0.931) | Trap_Door_Closed |  |
| uxb | 0.666 | 4.1 | [0, -1] (0.717) | UXB_Active |  |
| water | 0.0 | None | [0, 0] (-1.0) | WaterDrop |  |
| work_wheel | 0.785 | 1.3 | [0, -1] (0.862) | Work_Wheel_Idle |  |

Not compared: dove (editor draws no sprite for any candidate); falling_item (editor draws no sprite for any candidate); glukkon_switch (editor draws no sprite for any candidate); paramite_web_line (editor draws no sprite for any candidate); security_door (editor draws no sprite for any candidate); slig_bound_left (editor draws no sprite for any candidate); slig_bound_right (editor draws no sprite for any candidate); status_light (editor draws no sprite for any candidate)

### AO (35 types compared; the table of the run after the offset fix: `build-ui/audit/ao5`)

| type | IoU | gap | best shift (IoU there) | game shows | note |
|---|---|---|---|---|---|
| background_animation | 0.341 | 2.5 | [-1, -1] (0.46) | BG_Windmill1 |  |
| background_glukkon | 0.546 | 1.8 | [0, 0] (0.546) | Background_Glukkon_Idle |  |
| bat | 0.075 | 0.9 | [2, 1] (0.089) | Bat |  |
| bell_hammer | 0.612 | 0.2 | [0, 0] (0.612) | BellHammer_Idle |  |
| boom_machine | 0.827 | 1.4 | [-1, 1] (0.924) | BoomMachine_Button_On | the game shows another animation (BoomMachine_Button_On) |
| chime_lock | 0.639 | 1.1 | [-1, 0] (0.766) | - |  |
| door | 0.0 | None | [0, 0] (-1.0) | Door_Open |  |
| door_flame | 0.0 | None | [0, 0] (-1.0) | Fire |  |
| electric_wall | 0.93 | 0.6 | [0, 0] (0.93) | Electric_Wall |  |
| flint_lock_fire | 0.393 | 2.2 | [0, 0] (0.393) | FlintLock_Hammers_Disabled |  |
| foot_switch | 0.739 | 1.0 | [2, 1] (0.766) | FootSwitch_Idle |  |
| hint_fly | 0.0 | 9.7 | [-7, -6] (0.043) | HintFly |  |
| honey_sack | 0.807 | 0.9 | [-1, 0] (0.817) | HoneySack_Hanging |  |
| lever | 0.705 | 1.9 | [0, 1] (0.708) | Lever_Idle |  |
| lift_point | 0.0 | None | [0, 0] (-1.0) | Rope | the game shows another animation (Rope) |
| light_effect | 0.258 | 2.4 | [0, 1] (0.322) | GoldGlow |  |
| meat_sack | 0.877 | 1.3 | [1, 0] (0.886) | MeatSack_Hit | the game shows another animation (MeatSack_Hit) |
| meat_saw | 0.333 | 6.6 | [1, 7] (0.617) | MeatSaw_Moving | the game shows another animation (MeatSaw_Moving) |
| mine | 0.771 | 1.0 | [0, 0] (0.771) | Mine |  |
| motion_detector | 0.177 | 9.3 | [4, 1] (0.214) | MotionDetector_Flare |  |
| moving_bomb | 0.889 | 1.0 | [-1, 0] (0.958) | MovingBomb |  |
| mudokon | 0.626 | 2.3 | [1, 1] (0.661) | Mudokon_CrouchScrub |  |
| paramite | 0.085 | 37.3 | [-12, 1] (0.22) | Paramite_Idle | facing differs (the game turned it at run time) |
| pull_ring_rope | 0.056 | 18.3 | [7, -12] (0.078) | - | the object moves at run time (16.0 px between spawn and the picture) |
| rock_sack | 0.686 | 3.4 | [0, 0] (0.686) | RockSack_Idle |  |
| rolling_ball_stopper | 0.65 | 1.7 | [-3, 0] (0.848) | Stone_Ball_Stopper |  |
| scrab | 0.605 | 6.0 | [4, 0] (0.643) | Scrab_StandToWalk | the game shows another animation (Scrab_StandToWalk) |
| security_orb | 0.887 | 0.4 | [0, 0] (0.887) | Security_Orb |  |
| slig | 0.482 | 3.9 | [-2, -1] (0.548) | Slig_Idle |  |
| sling_mudokon | 0.0 | None | [0, 0] (-1.0) | Mudokon_Sling_Idle |  |
| slog | 0.693 | 3.7 | [-2, 0] (0.699) | Slog_Idle |  |
| timed_mine | 0.571 | 1.3 | [1, 0] (0.596) | TimedMine_Idle |  |
| trap_door | 0.693 | 0.4 | [0, 0] (0.693) | TrapDoor_Closed |  |
| uxb | 0.799 | 0.6 | [0, 0] (0.799) | UXB_Active |  |
| z_ball | 0.867 | 0.6 | [1, 0] (0.889) | Swinging_Ball_Normal |  |

Not compared: bee_nest (editor draws no sprite for any candidate); dove (editor draws no sprite for any candidate); falling_item (editor draws no sprite for any candidate); honey (editor draws no sprite for any candidate); lift_mudokon (editor draws no sprite for any candidate); main_menu_controller (editor draws no sprite for any candidate); ring_mudokon (editor draws no sprite for any candidate); rolling_ball (editor draws no sprite for any candidate); security_claw (no game object matched the dump row (class and position)); security_door (editor draws no sprite for any candidate); slig_bound_left (editor draws no sprite for any candidate); slig_bound_right (editor draws no sprite for any candidate); well_express (editor draws no sprite for any candidate); well_local (editor draws no sprite for any candidate)

## Gaps over 2 pixels and their causes

Fixed because the audit showed them (editor bugs):

* **AO sprites were about 2 level units too far left of the camera picture** (best shift 3 to 4 game pixels to the right on almost every AO type: lever, foot switch, rock sack, security orb, UXB, mine, z ball, timed mine, mudokon, trap door ...). The camera picture's place in AO's 1024 by 480 cell was a guess (258, 114). The game's screen starts at the camera's x minus half a screen (cell x + 440 - 184 = 256, `ScreenManager.cpp` sets 184, 120 for AO) and 115 down as measured (the origin worked out from the game's footprints of symmetric objects is 255 +- 1.5). Now `kAoPictureOffsetX/Y` = 256, 115 in `CameraGraphicsItem.hpp`; after it nearly every AO type's best shift is 0 to 1 pixel.
* **The editor drew no foreground or background layers**, so objects the game hides behind them (the AE drill, doors) were in front of them. Now drawn (below).
* The comparison chose the first dump row, not the object the editor draws (boom machine pipe for the button, lift rope for the lift, door flame for the door), and took the animation's first frame, not the game's. Both fixed in the audit (above).
* A real bug found on the way: the sprite blend. Background animations and lights were drawn opaque; now blended (below).

Explained by the comparison (the objects differ in the two pictures, not the drawing):

* The game shows another animation than the starting one the dump records, by the time of the picture: AE glukkon (speaks), scrab (Scrab_StandToWalk), drill (Drill_Horizontal_On), boom machine (button on), AO meat sack (hit), meat saw (moving), scrab.
* Run time motion or turning between the spawn and the picture: AE flying slig (falls 21 pixels in the first frames), greeter, slurg; AE and AO paramite (the game turns it to face Abe; the editor draws it facing right, the TLV has no facing).
* AE mine car: the game also draws a spiked ring (another object of the same TLV) around the car's own picture; the editor draws the car only.
* Animated objects whose frame differs by one or two between the dump and the picture, shifts of 0 to 1 pixel: AE background animation (the fan turns), brew machine (the orb pulses), electric wall (random), mudokon, slig, UXB, slam door, tortured mudokon, fleech. The game also lights and tints objects (mudokon blue in the editor, green in the game) which changes the footprint's shape, not its place.
* AE slog (best shift 4 game pixels, 2.3 units): the one AE type with a shift left after the frame and the animation are the same. Flipped; unexplained, not fixed.
* AO moving bomb, trap door, motion detector, hint fly, boom machine (y best shift 4 to 6 pixels) and the AO lights (8): the editor's sprite is lower than the game's. The display rules for these pass the dump (y within 1), so it is the sprite's own frame offset or an extra offset the game adds; the lights are additive and faint, so their footprint is the brightest part only. Not resolved.

## Foreground and background layers

The camera files `<n>fg.png`, `<n>bg.png` are masks (black where nothing is drawn): the game draws the camera picture's own pixels where the mask is not black (`Sdl3Texture::FromMask`), the background layer at ordering layer 18 (over the half scale objects, under the full scale ones) and the foreground layer at 37 (over everything), `FG1.cpp`. The editor now draws them the same way (`CameraLayersItem`: one item each in the scene, z above the half scale sprites and under the others, and above everything), with Options > Show camera layers (saved, on by default). They are drawn only with sprites on, or with the overlays off, so the rectangles and icons stay usable. The well layers are not drawn.

## Lights

AO `light_effect`: the factory makes a `DoorLight` for gold, green and flint glows and for the red/green door and hub lights, and a `LightEffect` for the star. `relive_lib/LightLayout.*` (shared: the game's `DoorLight` constructor calls it, and so does the editor) says which animation, where, how big, flipped and blended. Proof the game is unchanged: old engine against the new on six cameras (stock yards 2/3, rupture farms 18/7, rupture farms return 1/3, board room 6/1 and 6/3, paramonia temple 2/14), 3 screenshots each, 0 differing pixels; and the 32 light_effect rows of the spawn record on those cameras equal the original dump's. The star is made but never drawn by the game (`LightEffect::VRender` is empty, "the stock yard stars are missing" says its comment), so it stays a rectangle. AE has no light TLV; its status light draws nothing until a linked switch is on.

Blend: the sprite is drawn with the PSX mode the game uses (background animations: the TLV's `mIsSemiTrans`/`mSemiTransMode`; lights: mode 3, a quarter of the picture added). Qt's plus composition stands for modes 1 and 3, half opacity for 0, difference for 2 (approximate).

## The AddressSanitizer reports

Three distinct reports, all reproduced every time:

1. **`WriteListOrder` and `Engine::RunFrame` (heap-use-after-free; AE bone bag, AO pull ring rope, AE multi `start` scripts): caused by `show_only` / `hide_objects` (our automation code).** They cleared the object's drawable flag (`SetDrawable(false)`), but `BaseAnimatedWithPhysicsGameObject`'s destructor (and `Spark`'s, `Mine`'s ...) takes the object out of the drawables list and its animation out of the animation list only `if (GetDrawable())`, so a hidden object was left in the lists when it was destroyed (stack: freed in `Spark::~Spark` / `Mine::~Mine` from `Engine::RunFrame`, allocated in `Drill::EmitSparks` / `Factory::MineAO`, used in `Engine::RunFrame`'s render loop or `AnimationBase::AnimateAll`). Fixed in `Automation.cpp`: they now take the object out of `gObjListDrawables` and leave the flag set. Test: `automation_hide_and_restart` (the scripts that crashed; before the fix they crashed 3 of 3 times).
2. **`Abe::Motion_57_Dead` reading a freed `Path_Drill` (heap-use-after-free): pre-existing, not from the hiding.** Script: `start bonewerkz 1 14`, 45 frames (the drill kills Abe), `start barracks 1 6`. The old engine (`old_relive`) crashes the same, so it is not from this branch. Cause: Abe's `BaseAliveGameObjectPathTLV` iterator points into the path's TLVs, which `BaseMap::FreePathResourceBlocks` frees when another level loads; the Dead motion reads it (`Abe.cpp:5007`) without looking it up again. It can only happen through the automation's `start` while he is dying (the game restarts a death from a save). Fixed in `Automation::Start`, which clears the iterator when it moves Abe; `Abe.cpp` is not changed (a real fix would reset the iterator on a level change in `BaseAliveGameObject`; left for the user to decide). Covered by `automation_hide_and_restart`.

The AE bone bag, AO pull ring rope and trap door types the audit had to skip are compared now.

## The remaining gaps, with causes (second pass)

* **AO: every animated object is drawn 5 units below its y, except the classes that reset it. This was the cause of the y gaps of 4 to 6 pixels** (moving bomb, trap door, motion detector, boom machine). `BaseAnimatedWithPhysicsGameObject` sets `mYOffset = 5` in AO ("not yet known why AO needs an offset of 5"); `MovingBomb`, `MotionDetector`, `MeatSaw`, `SecurityDoor`, `PlatformBase` (trap door), `ParamiteWeb`, `BoomMachine`, `Rope` and AO's `BackgroundAnimation` set it back to 0. The editor drew none of them 5 lower, and the camera picture was placed at y 115 (a fit to the many objects that are 5 lower) instead of 120. Now `relive_lib/SpriteDrawOffset.*` says it (the game objects take their 0 from it, the editor draws AO sprites with it) and the picture is at (256, 120). After it: moving bomb 1.0 pixel (was 6.2), trap door 0.4 (9.5), boom machine 1.4, and the best shifts of the rest are 0 to 1.
* **AO lights (8 pixels):** a measurement artifact. The glow is additive and faint, so its footprint in the game's picture is only its brightest part; the side by side crops are the same to the pixel's eye (`build-ui/audit/ao4/contact_sheet_ao.png`, light effect). Gap now 2.4 with a best shift of (0, 1).
* **AE slog (4 game pixels, 2.3 units):** not explained. The animation and flip are the same, the best frame of a scan of the first 12 is frame 0 and the gap stays 7.3; the sprite offsets follow Animation::VRender (flipped: x minus offset minus width). It may be the game's `Slog::VRender` (not read), or the lighting changing the footprint's shape. Not fixed.
* **AO motion detector, hint fly, pull ring rope, meat saw, scrab, paramite:** another object of the TLV (the motion detector's laser, a swarm of hint flies, the rope's swing), another animation (meat saw moving, scrab starting to walk) or the game turning the object (paramite): the comparison picks one dump row and the picture has more.
* **AE and AO slig, mudokon, slog, rock sack (2 to 4 pixels, best shift 0 to 2):** the frame and the game's lighting and tint (mudokon blue in the editor, green in the game), which change the footprint's shape and not its place.

## Objects inside shadow zones: the editor with the effect against the game (AE)

`AUDIT_ZONES=1 drawing_audit.py` compares only objects that stand inside a zone (the zone's strongest colour at the object is in the table). "mean diff" is the editor crop against the game crop inside the object's box (0 to 255 per channel), with the effect on and off; nineteen types were measured before the run was stopped.

| type | zone colour at the object | mean diff, effect on | effect off | |
|---|---|---|---|---|
| background_animation | 59 | 13.2 | 8.56 | farther |
| boom_machine | 127 | 25.43 | 25.43 | same (the zone does not apply, or not to this class) |
| crawling_slig | 45 | 9.07 | 10.31 | closer |
| door | 125 | 63.0 | 63.0 | same (the zone does not apply, or not to this class) |
| door_flame | 36 | 5.78 | 11.13 | closer |
| drill | 127 | 27.75 | 27.75 | same (the zone does not apply, or not to this class) |
| electric_wall | 35 | 31.47 | 31.47 | same (the zone does not apply, or not to this class) |
| fleech | 127 | 12.09 | 18.19 | closer |
| flying_slig | 45 | 55.0 | 55.0 | same (the zone does not apply, or not to this class) |
| foot_switch | 53 | 7.17 | 4.27 | farther |
| glukkon | 124 | 1.54 | 9.75 | closer |
| greeter | 51 | 16.73 | 18.11 | closer |
| lever | 96 | 19.42 | 19.42 | same (the zone does not apply, or not to this class) |
| lift_point | 102 | 9.59 | 9.59 | same (the zone does not apply, or not to this class) |
| meat_sack | 54 | 8.83 | 8.83 | same (the zone does not apply, or not to this class) |
| mine | 80 | 14.36 | 19.36 | closer |
| mudokon | 72 | 6.52 | 22.73 | closer |
| paramite | 127 | 33.67 | 33.67 | same (the zone does not apply, or not to this class) |
| pull_ring_rope | 127 | 13.43 | 23.41 | closer |
| rock_sack | 27 | 7.64 | 7.64 | same (the zone does not apply, or not to this class) |

The effect brings the editor closer to the game for 8 types, leaves 10 unchanged (classes that do not take the colour: meat sack, boom machine, electric wall in AE; or the zone's scale does not apply) and takes it farther for 2. Biggest gains: glukkon (9.75 to 1.54), mudokon (22.7 to 6.5), pull ring rope (23.4 to 13.4), door flame (11.1 to 5.8), fleech (18.2 to 12.1).

The residual and the two that get worse:
* Objects start from 127 only in the editor; the game's classes that call `SetTint` (levels' tint tables: foot switch, drill, mine ...) start from their level's colour. Until the tint tables are data (another agent) the editor cannot be exact for them: foot switch got worse (4.3 to 7.2) because the game's base colour is not 127 there.
* The background animation got worse (8.6 to 13.2): it is drawn blended in both pictures and the editor multiplies the sprite before the blend, the game shades it with its own vertex colour; not investigated further.
* The sample point is the middle of the frame's bound box (the game's default `VGetBoundingRect`). Only two classes override it: `TrapDoor` (a stored rect from its theme's bound facts) and `ParamiteWebLine` (not drawn with a colour). A trap door inside a zone's fade could sample a few units off; none of the compared types hit that, so no per-class sample point was added to the shared code.
* Frame differences, as everywhere in this audit.

## AE slog (checked again)

The game draws a Slog 1 unit lower (2 at half scale): `Slog.cpp` sets `mYOffset` (found by dumping `mXOffset`/`mYOffset` of every object: `dump_objects` now has `draw_x_offset` and `draw_y_offset`). Now `SpriteDrawOffset::AeY` says it (the Slog takes its value from it and the editor draws with it); proof world_proof.py on bonewerkz 1/9 and 11/7. The x offset the game adds by `VStackOnObjectsOfType` (0, 3, -3, 6, -6, 2 by how many of its kind were made before it, for the AE mudokon, slog, paramite, fleech, slig and slurg and the AO slig and paramite) is 0 for this slog (`draw_x_offset` 0), so it is not the cause of its 2.3 unit shift. The frames of Slog_Sleeping all have the same x offset (-16) and width, and the flipped formula matches `Animation::VRender`, so the shift is not in the drawing arithmetic; it remains unexplained (the footprint of this dark sprite may simply be shaped differently by the game's lighting). The stacking offsets cannot be known in the editor (they depend on the order the objects are made in); the editor draws every object as the first of its kind, offset 0.
