# Sprite coverage

Every TLV type of the spawn dump (both games) that has a look in the game (the dump shows an animation on its object), whether the editor draws it, and why not.

"Drawn now" types were added by the display-placement work: their anchor was checked against the dump (`tests/DisplayDumpTests.cpp`, row counts in `PREVIEW_NOTES.md`). A type that has a sprite entry but whose animation cannot be loaded shows the orange error outline, never nothing.

## Counts

| | AE | AO |
|---|---|---|
| types with a look | 51 | 49 |
| drawn before | 14 | 8 |
| drawn now | 25 | 19 |
| not drawn | 26 | 30 |

## Types with a look

| Game | TLV type | Status | Dump objects | Starting anim (most common) | Why not drawn |
|---|---|---|---|---|---|
| ae | background_animation | not drawn | 68 | BG_Mine_Fan | animation id is a TLV field mapped through the converter table: not done yet |
| ae | bone_bag | drawn before | 16 | BoneBag_Idle |  |
| ae | boom_machine | drawn before | 3 | BoomMachine_Button_Off |  |
| ae | brew_machine | not drawn | 13 | BrewMachine_Button | not done yet (animation and anchor not yet read from the constructor) |
| ae | crawling_slig | drawn before | 23 | CrawlingSlig_Snoozing |  |
| ae | crawling_slig_button | not drawn | 1 | CrawlingSligButton | not done yet (animation and anchor not yet read from the constructor) |
| ae | door | drawn before | 451 | Door_Open |  |
| ae | door_blocker | not drawn | 27 | Door_Lock_Idle | not done yet (animation and anchor not yet read from the constructor) |
| ae | door_flame | drawn now (new) | 60 | ChantOrb_Particle_Small |  |
| ae | dove | not drawn | 9 | Dove_Idle | doves are made by the Factory, count and random place at run time (a pixel perfect one is placed by DisplayPlacement but is not given a picture yet) |
| ae | drill | drawn now (new) | 181 | Drill_Vertical_Off |  |
| ae | electric_wall | drawn now (new) | 106 | Electric_Wall |  |
| ae | falling_item | not drawn | 93 | AE_FallingRock_Falling | runtime position (class c: the item falls from the top of the screen): shown as its rectangle with a tooltip |
| ae | fleech | drawn before | 189 | Fleech_Idle |  |
| ae | flying_slig | drawn before | 37 | FlyingSlig_Idle |  |
| ae | foot_switch | not drawn | 102 | Foot_Switch_Industrial_Idle | animation by the level theme (Industrial/Vault/Bonewerkz, AO Temple): not done yet |
| ae | glukkon | drawn before | 14 | Glukkon_Normal_Idle |  |
| ae | glukkon_switch | not drawn | 32 | Security_Door_Idle | built with SetRender(false): never drawn by the game |
| ae | greeter | drawn before | 21 | MotionDetector_Flare |  |
| ae | lever | drawn now (new) | 332 | Lever_Idle |  |
| ae | lift_point | drawn now (new) | 94 | AE_Rope |  |
| ae | meat_sack | not drawn | 3 | MeatSack_Idle | not done yet (animation and anchor not yet read from the constructor) |
| ae | mine | drawn before | 233 | Mine |  |
| ae | mine_car | not drawn | 4 | Mine_Car_Open | not done yet (animation and anchor not yet read from the constructor) |
| ae | motion_detector | drawn now (new) | 20 | MotionDetector_Laser |  |
| ae | moving_bomb | drawn now (new) | 27 | MovingBomb |  |
| ae | mudokon | drawn before | 379 | Mudokon_CrouchScrub |  |
| ae | paramite | drawn before | 84 | Paramite_Idle |  |
| ae | paramite_web_line | not drawn | 25 | ParamiteWeb | drawn as a line of segments (ParamiteWeb) between two heights, not one sprite |
| ae | pull_ring_rope | drawn now (new) | 45 | AE_Rope |  |
| ae | rock_sack | not drawn | 5 | RockSack_Idle | not done yet (animation and anchor not yet read from the constructor) |
| ae | scrab | drawn before | 35 | Scrab_Idle |  |
| ae | security_claw | not drawn | 2 | Security_Orb | not done yet (animation and anchor not yet read from the constructor) |
| ae | security_door | not drawn | 12 | Security_Door_Idle | built with SetRender(false): never drawn by the game |
| ae | security_orb | not drawn | 214 | Security_Orb | no scale field in the editor type; anchor is the top left: not added yet |
| ae | slam_door | not drawn | 268 | Slam_Door_Industrial_Closed | animation by the level (Industrial or Vault) and the door state: not done yet |
| ae | slap_lock | not drawn | 59 | SlapLock_Initiate | not done yet (SlapLock_Initiate at the bottom centre matches the dump) |
| ae | slig | drawn before | 182 | Slig_Idle |  |
| ae | slig_bound_left | not drawn | 90 | Slig_Idle | makes the Slig of another TLV at run time |
| ae | slig_bound_right | not drawn | 77 | Slig_Idle | makes the Slig of another TLV at run time |
| ae | slig_get_pants | not drawn | 7 | CrawlingSligLocker_Closed | not done yet (animation and anchor not yet read from the constructor) |
| ae | slig_get_wings | not drawn | 2 | CrawlingSligLocker_Closed | not done yet (animation and anchor not yet read from the constructor) |
| ae | slog | drawn before | 72 | Slog_Idle |  |
| ae | slurg | not drawn | 122 | Slurg_Move | its TLV has no scale field in the editor type; anchor (mid, bottom) matches the dump but not added yet |
| ae | status_light | not drawn | 319 | Status_Light_Red | the light is a small lamp drawn only while its switch state says so (Status_Light_Red is the construction anim, not rendered at spawn: PLACEMENT_TYPE_RULES.md) |
| ae | tortured_mudokon | not drawn | 10 | Tortured_Mudokon | not done yet (animation and anchor not yet read from the constructor) |
| ae | train_door | not drawn | 3 | Door_Train_Closing | not done yet (animation and anchor not yet read from the constructor) |
| ae | trap_door | drawn now (new) | 150 | Trap_Door_Closed |  |
| ae | uxb | drawn now (new) | 63 | UXB_Active |  |
| ae | water | not drawn | 4 | WaterDrop | not done yet (animation and anchor not yet read from the constructor) |
| ae | work_wheel | drawn now (new) | 114 | Work_Wheel_Idle |  |
| ao | background_animation | not drawn | 57 | BG_RuptureFarms_Barrel9 | animation id is a TLV field mapped through the converter table: not done yet |
| ao | background_glukkon | not drawn | 6 | Background_Glukkon_Idle | not done yet (animation and anchor not yet read from the constructor) |
| ao | bat | drawn now (new) | 51 | Bat |  |
| ao | bee_nest | not drawn | 4 | Bee_Swarm | not done yet (animation and anchor not yet read from the constructor) |
| ao | bell_hammer | not drawn | 2 | BellHammer_Idle | not done yet (animation and anchor not yet read from the constructor) |
| ao | boom_machine | drawn before | 16 | BoomMachine_Pipe_Idle |  |
| ao | chime_lock | not drawn | 13 | SmallChime | not done yet (animation and anchor not yet read from the constructor) |
| ao | door | drawn before | 137 | Door_Open |  |
| ao | door_flame | drawn now (new) | 28 | ChantOrb_Particle_Small |  |
| ao | dove | not drawn | 20 | Dove_Idle | doves are made by the Factory, count and random place at run time (a pixel perfect one is placed by DisplayPlacement but is not given a picture yet) |
| ao | electric_wall | drawn now (new) | 29 | Electric_Wall |  |
| ao | falling_item | not drawn | 21 | AO_FallingRock_Falling | runtime position (class c: the item falls from the top of the screen): shown as its rectangle with a tooltip |
| ao | flint_lock_fire | not drawn | 15 | FlintLock_Hammers_Disabled | not done yet (animation and anchor not yet read from the constructor) |
| ao | foot_switch | not drawn | 4 | Foot_Switch_Temple | animation by the level theme (Industrial/Vault/Bonewerkz, AO Temple): not done yet |
| ao | hint_fly | not drawn | 28 | HintFly | not done yet (animation and anchor not yet read from the constructor) |
| ao | honey | not drawn | 2 | Honey | not done yet (animation and anchor not yet read from the constructor) |
| ao | honey_sack | not drawn | 2 | Bee_Swarm | not done yet (animation and anchor not yet read from the constructor) |
| ao | lever | not drawn | 101 | RuptureFarms_Lever_Idle | AO: animation by level (RuptureFarms_/Lines_ prefix, AliveLibAO/Lever.cpp:51-59): not done yet |
| ao | lift_mudokon | not drawn | 1 | Mudokon_Idle | not done yet (animation and anchor not yet read from the constructor) |
| ao | lift_point | drawn now (new) | 38 | Rope_R1 |  |
| ao | light_effect | not drawn | 811 | GreenGlow | AO: glow made as a child of a door or a lamp at run time |
| ao | main_menu_controller | not drawn | 3 | MenuDoor | not done yet (animation and anchor not yet read from the constructor) |
| ao | meat_sack | not drawn | 8 | MeatSack_Idle | not done yet (animation and anchor not yet read from the constructor) |
| ao | meat_saw | drawn now (new) | 19 | MeatSaw_Idle |  |
| ao | mine | drawn before | 152 | Mine |  |
| ao | motion_detector | drawn now (new) | 12 | MotionDetector_Laser |  |
| ao | moving_bomb | drawn now (new) | 35 | MovingBomb |  |
| ao | mudokon | drawn before | 110 | Mudokon_CrouchScrub |  |
| ao | paramite | drawn before | 43 | Paramite_Idle |  |
| ao | pull_ring_rope | drawn now (new) | 8 | Pullring_Desert_Idle |  |
| ao | ring_mudokon | not drawn | 11 | Mudokon_Idle | not done yet (animation and anchor not yet read from the constructor) |
| ao | rock_sack | not drawn | 11 | RockSack_Idle | not done yet (animation and anchor not yet read from the constructor) |
| ao | rolling_ball | not drawn | 2 | Stone_Ball | not done yet (animation and anchor not yet read from the constructor) |
| ao | rolling_ball_stopper | not drawn | 1 | Stone_Ball_Stopper | not done yet (animation and anchor not yet read from the constructor) |
| ao | scrab | drawn before | 32 | Scrab_Idle |  |
| ao | security_claw | not drawn | 26 | Security_Claw_Lower_Idle | not done yet (animation and anchor not yet read from the constructor) |
| ao | security_door | not drawn | 3 | Security_Door_Idle | built with SetRender(false): never drawn by the game |
| ao | security_orb | not drawn | 24 | Security_Orb | no scale field in the editor type; anchor is the top left: not added yet |
| ao | slig | drawn before | 81 | Slig_Idle |  |
| ao | slig_bound_left | not drawn | 58 | Slig_Idle | makes the Slig of another TLV at run time |
| ao | slig_bound_right | not drawn | 33 | Slig_Idle | makes the Slig of another TLV at run time |
| ao | sling_mudokon | drawn now (new) | 4 | Mudokon_Sling_Idle |  |
| ao | slog | drawn before | 24 | Slog_Sleeping |  |
| ao | timed_mine | not drawn | 10 | TimedMine_Idle | not done yet (animation and anchor not yet read from the constructor) |
| ao | trap_door | drawn now (new) | 29 | R1_TrapDoor_Closed |  |
| ao | uxb | drawn now (new) | 22 | UXB_Active |  |
| ao | well_express | not drawn | 61 | BG_Well26 | as well_local |
| ao | well_local | not drawn | 28 | BG_Well39 | a well has no picture of its own (AO draws a BG_Well animation chosen by the path): not done yet |
| ao | z_ball | not drawn | 6 | Swinging_Ball_Normal | not done yet (animation and anchor not yet read from the constructor) |

## Types with no look at spawn (the dump shows no animation)

AE: alarm, bird_portal, colourful_meter, explosion_set, flying_slig_spawner, gas_countdown, gas_emitter, hoist, invisible_switch, laughing_gas, lcd_screen, lcd_status_board, level_loader, lift_mover, multi_switch_controller, music_trigger, scrab_spawner, shadow_zone, slig_spawner, slog_spawner, teleporter, timer_trigger, well_express, well_local, wheel_syncer, zzz_spawner

AO: bee_swarm_hole, bird_portal, gas_countdown, gas_emitter, hoist, invisible_switch, lcd_screen, lcd_status_board, lift_mover, music_trigger, shadow_zone, slig_spawner, slog_spawner, timer_trigger, zzz_spawner

These are triggers, zones, effects and spawners: they stay a named rectangle (spawners and falling items say in the tooltip that the game decides at run time).
