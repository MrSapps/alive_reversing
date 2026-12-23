# Sprite coverage

Every TLV type of the spawn dump (both games) that has a look in the game (the dump shows an animation on its object), whether the editor draws it, and why not.

"Drawn now" types were added by the display-placement work: their anchor, scale, facing and animation were checked against every dump row by `tests/DisplayDumpTests.cpp` (counts in `PREVIEW_NOTES.md`). A sprite whose animation cannot be loaded shows the orange error outline, never nothing. Animations that depend on the level use `Model::LevelName()` and the same level tables as the game object (file:line in `SpritePlacement.cpp`).

## Counts

| | AE | AO |
|---|---|---|
| types with a look | 51 | 49 |
| drawn before | 14 | 8 |
| drawn now (including before) | 43 | 35 |
| not drawn | 8 | 14 |

## Types with a look

| Game | TLV type | Status | Dump objects | Starting anim (most common) | Why not drawn |
|---|---|---|---|---|---|
| ae | background_animation | drawn now (new) | 68 | BG_Mine_Fan |  |
| ae | bone_bag | drawn before | 16 | BoneBag_Idle |  |
| ae | boom_machine | drawn before | 3 | BoomMachine_Button_Off |  |
| ae | brew_machine | drawn now (new) | 13 | BrewMachine_Button |  |
| ae | crawling_slig | drawn before | 23 | CrawlingSlig_Snoozing |  |
| ae | crawling_slig_button | drawn now (new) | 1 | CrawlingSligButton |  |
| ae | door | drawn before | 451 | Door_Open |  |
| ae | door_blocker | drawn now (new) | 27 | Door_Lock_Idle |  |
| ae | door_flame | drawn now (new) | 60 | ChantOrb_Particle_Small |  |
| ae | dove | not drawn | 9 | Dove_Idle | made by the Factory as `dove_count` doves at random places in the rectangle unless pixel perfect (Factory.cpp:1865-1890); shown as its rectangle with a tooltip |
| ae | drill | drawn now (new) | 181 | Drill_Vertical_Off |  |
| ae | electric_wall | drawn now (new) | 106 | Electric_Wall |  |
| ae | falling_item | not drawn | 93 | AE_FallingRock_Falling | its place is run time state: the game puts it at min(top, top of the current camera) and it then falls (AliveLibAE/FallingItem.cpp:92-98); shown as its rectangle with a tooltip |
| ae | fleech | drawn before | 189 | Fleech_Idle |  |
| ae | flying_slig | drawn before | 37 | FlyingSlig_Idle |  |
| ae | foot_switch | drawn now (new) | 102 | Foot_Switch_Industrial_Idle |  |
| ae | glukkon | drawn before | 14 | Glukkon_Normal_Idle |  |
| ae | glukkon_switch | not drawn | 32 | Security_Door_Idle | the game builds it with SetRender(false): it has no picture on screen (AliveLibAE/GlukkonSwitch.cpp:23-80) |
| ae | greeter | drawn before | 21 | MotionDetector_Flare |  |
| ae | lever | drawn now (new) | 332 | Lever_Idle |  |
| ae | lift_point | drawn now (new) | 94 | AE_Rope |  |
| ae | meat_sack | drawn now (new) | 3 | MeatSack_Idle |  |
| ae | mine | drawn before | 233 | Mine |  |
| ae | mine_car | drawn now (new) | 4 | Mine_Car_Open |  |
| ae | motion_detector | drawn now (new) | 20 | MotionDetector_Laser |  |
| ae | moving_bomb | drawn now (new) | 27 | MovingBomb |  |
| ae | mudokon | drawn before | 379 | Mudokon_CrouchScrub |  |
| ae | paramite | drawn before | 84 | Paramite_Idle |  |
| ae | paramite_web_line | not drawn | 25 | ParamiteWeb | it is a line of web segments from the top to the bottom of the screen (ParamiteWebLine.cpp:88-130), not one animation at one point; its end point is previewed by DisplayPlacement (tooltip only) |
| ae | pull_ring_rope | drawn now (new) | 45 | AE_Rope |  |
| ae | rock_sack | drawn now (new) | 5 | RockSack_Idle |  |
| ae | scrab | drawn before | 35 | Scrab_Idle |  |
| ae | security_claw | drawn now (new) | 2 | Security_Orb |  |
| ae | security_door | not drawn | 12 | Security_Door_Idle | the game builds it with SetRender(false): it has no picture on screen (AliveLibAE/SecurityDoor.cpp:22-82, PLACEMENT_TYPE_RULES.md) |
| ae | security_orb | drawn now (new) | 214 | Security_Orb |  |
| ae | slam_door | drawn now (new) | 268 | Slam_Door_Industrial_Closed |  |
| ae | slap_lock | drawn now (new) | 59 | SlapLock_Initiate |  |
| ae | slig | drawn before | 182 | Slig_Idle |  |
| ae | slig_bound_left | not drawn | 90 | Slig_Idle | makes no object: the Slig of the Slig TLV with the same bound id is made at run time (Factory.cpp:2209-2240); shown as its rectangle with a tooltip |
| ae | slig_bound_right | not drawn | 77 | Slig_Idle | as slig_bound_left (Factory.cpp:2350) |
| ae | slig_get_pants | drawn now (new) | 7 | CrawlingSligLocker_Closed |  |
| ae | slig_get_wings | drawn now (new) | 2 | CrawlingSligLocker_Closed |  |
| ae | slog | drawn before | 72 | Slog_Idle |  |
| ae | slurg | drawn now (new) | 122 | Slurg_Move |  |
| ae | status_light | not drawn | 319 | Status_Light_Red | AE status lights draw nothing by themselves: `StatusLight::VUpdate` turns the picture on only while a linked switch is on and then blinks it (a green or red lamp), so there is no idle picture to show (a candidate for the motion preview: MOTION_PREVIEW.md) |
| ae | tortured_mudokon | drawn now (new) | 10 | Tortured_Mudokon |  |
| ae | train_door | drawn now (new) | 3 | Door_Train_Closing |  |
| ae | trap_door | drawn now (new) | 150 | Trap_Door_Closed |  |
| ae | uxb | drawn now (new) | 63 | UXB_Active |  |
| ae | water | drawn now (new) | 4 | WaterDrop |  |
| ae | work_wheel | drawn now (new) | 114 | Work_Wheel_Idle |  |
| ao | background_animation | drawn now (new) | 57 | BG_RuptureFarms_Barrel9 |  |
| ao | background_glukkon | drawn now (new) | 6 | Background_Glukkon_Idle |  |
| ao | bat | drawn now (new) | 51 | Bat |  |
| ao | bee_nest | not drawn | 4 | Bee_Swarm | makes a BeeSwarm (Bee_Swarm) at run time when its switch fires; nothing is on screen at spawn from the TLV itself |
| ao | bell_hammer | drawn now (new) | 2 | BellHammer_Idle |  |
| ao | boom_machine | drawn before | 16 | BoomMachine_Pipe_Idle |  |
| ao | chime_lock | drawn now (new) | 13 | SmallChime |  |
| ao | door | drawn before | 137 | Door_Open |  |
| ao | door_flame | drawn now (new) | 28 | ChantOrb_Particle_Small |  |
| ao | dove | not drawn | 20 | Dove_Idle | as AE: random places and facings from the game RNG (Factory.cpp:354-390); shown as its rectangle with a tooltip |
| ao | electric_wall | drawn now (new) | 29 | Electric_Wall |  |
| ao | falling_item | not drawn | 21 | AO_FallingRock_Falling | its place is run time state, as in AE (the item is made at the top of the current screen, then falls); shown as its rectangle with a tooltip |
| ao | flint_lock_fire | drawn now (new) | 15 | FlintLock_Hammers_Disabled |  |
| ao | foot_switch | drawn now (new) | 4 | Foot_Switch_Temple |  |
| ao | hint_fly | drawn now (new) | 28 | HintFly |  |
| ao | honey | not drawn | 2 | Honey | made by a Honey Sack at run time (AliveLibAO/Honey.cpp:26-27 takes the sack's position), not from a TLV of its own |
| ao | honey_sack | drawn now (new) | 2 | Bee_Swarm |  |
| ao | lever | drawn now (new) | 101 | RuptureFarms_Lever_Idle |  |
| ao | lift_mudokon | not drawn | 1 | Mudokon_Idle | a Mudokon whose y is the hit point of a ray along the rectangle's diagonal (AliveLibAO/Mudokon.cpp:299-309), up to 3 px from the saved bottom; the Mudokon sprite itself is drawn for AO Mudokons already |
| ao | lift_point | drawn now (new) | 38 | Rope_R1 |  |
| ao | light_effect | drawn now (new) | 811 | GreenGlow | gold, green and flint glows and the red/green door and hub lights are drawn from `LightLayout` (`relive_lib/LightLayout.*`: the game's `DoorLight` calls it too, and the editor): centred on the TLV corner, stretched to its size field, blended as the game does (PSX mode 3: a quarter of the picture added). The Star is made by the game but never drawn (`LightEffect::VRender` is empty), so it stays a rectangle with a tooltip. Switchable lights show their switch-off colour (red) |
| ao | main_menu_controller | not drawn | 3 | MenuDoor | the menu object is never placed (position 0,0) and its animation follows the menu page (AliveLibAO/MainMenu.cpp:371-) |
| ao | meat_sack | drawn now (new) | 8 | MeatSack_Idle |  |
| ao | meat_saw | drawn now (new) | 19 | MeatSaw_Idle |  |
| ao | mine | drawn before | 152 | Mine |  |
| ao | motion_detector | drawn now (new) | 12 | MotionDetector_Laser |  |
| ao | moving_bomb | drawn now (new) | 35 | MovingBomb |  |
| ao | mudokon | drawn before | 110 | Mudokon_CrouchScrub |  |
| ao | paramite | drawn before | 43 | Paramite_Idle |  |
| ao | pull_ring_rope | drawn now (new) | 8 | Pullring_Desert_Idle |  |
| ao | ring_mudokon | not drawn | 11 | Mudokon_Idle | as lift_mudokon: y from the diagonal ray (Mudokon.cpp:299-309), x moved 8 for a pull-switch ring (:345) |
| ao | rock_sack | drawn now (new) | 11 | RockSack_Idle |  |
| ao | rolling_ball | not drawn | 2 | Stone_Ball | its y is the hit of a ray at run time and one ball is moved to a fixed (2522, 1300) (AliveLibAO/RollingBall.cpp:78-115) |
| ao | rolling_ball_stopper | drawn now (new) | 1 | Stone_Ball_Stopper |  |
| ao | scrab | drawn before | 32 | Scrab_Idle |  |
| ao | security_claw | drawn now (new) | 26 | Security_Claw_Lower_Idle |  |
| ao | security_door | not drawn | 3 | Security_Door_Idle | the game builds it with SetRender(false): it has no picture on screen (AliveLibAO/SecurityDoor.cpp) |
| ao | security_orb | drawn now (new) | 24 | Security_Orb |  |
| ao | slig | drawn before | 81 | Slig_Idle |  |
| ao | slig_bound_left | not drawn | 58 | Slig_Idle | makes no object: the Slig of the Slig TLV with the same bound id is made at run time (Factory.cpp:1024-1060) |
| ao | slig_bound_right | not drawn | 33 | Slig_Idle | as slig_bound_left |
| ao | sling_mudokon | drawn now (new) | 4 | Mudokon_Sling_Idle |  |
| ao | slog | drawn before | 24 | Slog_Sleeping |  |
| ao | timed_mine | drawn now (new) | 10 | TimedMine_Idle |  |
| ao | trap_door | drawn now (new) | 29 | R1_TrapDoor_Closed |  |
| ao | uxb | drawn now (new) | 22 | UXB_Active |  |
| ao | well_express | not drawn | 61 | BG_Well26 | as well_local |
| ao | well_local | not drawn | 28 | BG_Well39 | AO well pictures are being moved into the camera image by the placement work; left alone on purpose |
| ao | z_ball | drawn now (new) | 6 | Swinging_Ball_Normal |  |

## Types with no look at spawn (the dump shows no animation)

AE: alarm, bird_portal, colourful_meter, explosion_set, flying_slig_spawner, gas_countdown, gas_emitter, hoist, invisible_switch, laughing_gas, lcd_screen, lcd_status_board, level_loader, lift_mover, multi_switch_controller, music_trigger, scrab_spawner, shadow_zone, slig_spawner, slog_spawner, teleporter, timer_trigger, well_express, well_local, wheel_syncer, zzz_spawner

AO: bee_swarm_hole, bird_portal, gas_countdown, gas_emitter, hoist, invisible_switch, lcd_screen, lcd_status_board, lift_mover, music_trigger, shadow_zone, slig_spawner, slog_spawner, timer_trigger, zzz_spawner

These are triggers, zones, effects and spawners: they stay a named rectangle (spawners and falling items say in the tooltip that the game decides at run time).

## Types that draw text rather than a sprite (LCD font)

Drawn by `LcdPreview` (the layout is `relive_lib/LcdLayout` and the strings `relive_lib/LcdMessages`, the game's own: the game objects call the same code), cut out of the converted data's coloured
font sheets (`ledfont_1`, `ledfont_2`, `ledfont_red`, `ledfont_colourful_meter`). Scrolling screens show the message as it reads once scrolled in (from its first word, clipped to the screen's window);
counters show digits. The tooltip says which message / that the game fills the numbers in at run time. Changing the message id updates the preview, undo restores it.

| Game | TLV type | What is drawn | Notes |
|---|---|---|---|
| AE, AO | lcd_screen | the fixed message (message 1; the first of the random range if there is none), `ledfont_1` | AE's second message (switch) is in the tooltip; flicker and the scroll are not drawn |
| AE, AO | lcd_status_board | the board's rows (AE: four counts "%3d"; AO: three "%02d"), `ledfont_red` | the counts are run time: the TLV's number of Mudokon and zeros |
| AE, AO | gas_countdown | "mm:ss" from the TLV's time (90 s when it has none), `ledfont_red` | |
| AE | brew_machine | the bottle count, `ledfont_red`, above the machine's sprite | |
| AE | colourful_meter | the explosion countdown from the mines alarm countdown, `ledfont_colourful_meter` | |
