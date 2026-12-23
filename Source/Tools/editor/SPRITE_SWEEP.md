# Which pictures the editor draws for every TLV type (both games)

Written 2026-11-30 (fb1 item 13). The table is generated from `SpritePlacement.cpp` (a real game sprite at the position the game uses), `LcdPreview.cpp` (LCD text) and the types' `GetIconPath` (the small icon on the
rectangle). A type in both games is listed once. "Why not" says why a visible object has no picture, or that nothing in the game is visible for it.

Counts: 58 with a game sprite, 4 with LCD text, 61 with an icon only, 5 with nothing but the rectangle and its name.

Done in this round (and the follow-up: bird portal ring, glukkon switch, ring and lift Mudokon): security orb, security door (new), flying slig spawner (the slig it makes, dimmed, new), hoist and edge (icons follow their side), and the position-only and point types (their picture is the object).
The bird portal has no fixed picture (the game makes six orbiting doves when it updates, and the portal opens by a switch), so it keeps its rectangle (it is an area: Abe and Mudokons look it up by area) and a
dove ring is not drawn. Types marked "candidate" have a visible object and a picture that could be drawn (the Mudokon of a lift or ring, the pulley, the rolling ball, a well's leaf, the glukkon switch): left for the user to
choose which are worth it, since each needs its animation's name and position proved against the spawn dump.

| Type | Game picture in the editor | Why not, or what is left |
|---|---|---|
| abe_start | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| alarm | icon | an effect the game draws (a light, gas, particles), no sprite |
| background_animation | sprite | |
| background_glukkon | sprite | |
| bat | sprite | |
| bee_nest | icon | made later (by a switch, a state or the player): there is no fixed picture to draw |
| bee_swarm_hole | icon | made later (by a switch, a state or the player): there is no fixed picture to draw |
| bell_hammer | sprite | |
| bellsong_stone | icon | a visible stone: the picture depends on its level and its state; not done |
| bird_portal | sprite (ring of six doves at full strength, outlined as a ring; the area rectangle stays thin and grey) | The game makes the doves on the portal's first update (when its create switch is set): a static frame at the places `BirdPortalInit` gives, dimmed; the box stays (an area). Checked against a game run (see RECT_USE.md): AE barracks 14, all six doves within 0.28 units of the formula. AO shares the code, not run. |
| bird_portal_exit | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| bone_bag | sprite | |
| boom_machine | sprite | |
| brew_machine | sprite | |
| chime_lock | sprite | |
| colourful_meter | LCD text | |
| continue_point | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| crawling_slig | sprite | |
| crawling_slig_button | sprite | |
| credits_controller | nothing (a rectangle with its name) | no object in the game (a marker, controller or invisible trigger the game reads) |
| death_drop | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| demo_spawn_point | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| door | sprite | |
| door_blocker | sprite | |
| door_flame | sprite | |
| dove | icon | a visible dove: flies at run time, its start is random inside the rectangle unless pixel perfect; not done |
| drill | sprite | |
| edge | icon | invisible grab point (icon) |
| electric_wall | sprite | |
| elum | nothing (a rectangle with its name) | AO: the Elum is made by its own TLV; visible; not done (needs its idle animation and the AO start rule) |
| elum_path_trans | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| elum_start | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| elum_wall | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| enemy_stopper | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| explosion_set | icon | made later (by a switch, a state or the player): there is no fixed picture to draw |
| falling_item | icon | a visible falling item: its picture depends on the level and it is moved to the top of the screen at run time; not done |
| fleech | sprite | |
| flint_lock_fire | sprite | |
| flying_slig | sprite | |
| flying_slig_spawner | sprite | |
| foot_switch | sprite | |
| gas_count_down | LCD text | |
| gas_emitter | icon | an effect the game draws (a light, gas, particles), no sprite |
| glukkon | sprite | |
| glukkon_switch | sprite (new) | Security_Door_Idle at its X and Y (GlukkonSwitchInit; the dump matches 32 of 32 AE rows); draggable like the security door. |
| greeter | sprite | |
| hand_stone | icon | a visible stone: the picture depends on its level and its state; not done |
| hint_fly | sprite | |
| hoist | icon | invisible grab point (icon, follows its side) |
| honey | icon | made later (by a switch, a state or the player): there is no fixed picture to draw |
| honey_drip_target | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| honey_sack | sprite | |
| invisible_switch | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| invisible_zone | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| kill_unsaved_muds | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| lcd_screen | LCD text | |
| lcd_status_board | LCD text | |
| laughing_gas | icon | an effect the game draws (a light, gas, particles), no sprite |
| level_loader | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| lever | sprite | |
| lift_mover | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| lift_mudokon | sprite (new, AO) | The same, for the lift Mudokon (it rides a lift later; at spawn it stands at its rectangle); not proved by a dump row. |
| lift_point | sprite | |
| light_effect | sprite | |
| main_menu_controller | nothing (a rectangle with its name) | no object in the game (a marker, controller or invisible trigger the game reads) |
| meat_sack | sprite | |
| meat_saw | sprite | |
| mine | sprite | |
| mine_car | sprite | |
| motion_detector | sprite | |
| movie_stone | icon | a visible stone: the picture depends on its level and its state; not done |
| moving_bomb | sprite | |
| moving_bomb_stopper | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| mudokon | sprite | |
| mudokon_path_trans | nothing (a rectangle with its name) | no object in the game (a marker, controller or invisible trigger the game reads) |
| multi_switch_controller | icon | logic only |
| music_trigger | icon | an area, no picture |
| paramite | sprite | |
| paramite_web_line | icon | a web line the game draws as lines, not a sprite |
| path_transition | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| pull_ring_rope | sprite | |
| pulley | sprite (Lift_TopWheel of the lift that uses it, at x between the lift's ropes and the pulley's top) | none shown when no lift uses it (and a warning); the ropes are drawn by the lift (two lines, PulleyInit::RopesAtRest) |
| reset_path | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| ring_mudokon | sprite (new, AO) | A Mudokon in Mudokon_Idle at the bottom centre of its rectangle, facing as its TLV says (MudokonInit::RunAo); not in the dump's anchor table, so its position is not proved by a row. |
| rock_sack | sprite | |
| rolling_ball | icon | Stone_Ball at the top left, then a ray 24 down moves it onto a floor (AE RollingBall.cpp:76-96, AO the same): no shared component for that ray and no dump rows, so the position would be unproved; not done. |
| rolling_ball_stopper | sprite | |
| scrab | sprite | |
| scrab_bound_left | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| scrab_bound_right | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| scrab_no_fall | nothing (a rectangle with its name) | no object in the game (a marker, controller or invisible trigger the game reads) |
| scrab_spawner | icon | made later (by a switch, a state or the player): there is no fixed picture to draw |
| security_claw | sprite | |
| security_door | sprite | |
| security_orb | sprite | |
| shadow_zone | icon | drawn as the zone itself (its colour and rectangle) |
| slam_door | sprite | |
| slap_lock | sprite | |
| slig | sprite | |
| slig_bound_left | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| slig_bound_right | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| slig_get_pants | sprite | |
| slig_get_wings | sprite | |
| slig_persist | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| slig_spawner | icon | made later (by a switch, a state or the player): there is no fixed picture to draw |
| sling_mudokon | sprite | |
| slog | sprite | |
| slog_spawner | icon | made later (by a switch, a state or the player): there is no fixed picture to draw |
| slurg | sprite | |
| slurg_spawner | icon | made later (by a switch, a state or the player): there is no fixed picture to draw |
| soft_landing | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| start_controller | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| status_light | sprite (Status_Light_Red, shown red; the game shows it only while its switches say so) | AE: at the place StatusLightInit works out (DisplayPlacement rule status_light) |
| teleporter | icon | an effect the game draws (a light, gas, particles), no sprite |
| timed_mine | sprite | |
| timer_trigger | icon | logic only |
| tortured_mudokon | sprite | |
| train_door | sprite | |
| trap_door | sprite | |
| uxb | sprite | |
| water | sprite | |
| well_express | icon | The same as the local well: the leaf is made when the well is used. |
| well_local | icon | The well is part of the camera picture; its leaf (at the leaf X and Y) is a Leaf particle made only when Abe uses the well (Well.cpp:109): nothing is visible at spawn, so there is no picture to draw. |
| wheel_syncer | icon | logic only |
| work_wheel | sprite | |
| z_ball | sprite | |
| z_slig_cover | icon | no object in the game (a marker, controller or invisible trigger the game reads) |
| zzz_spawner | icon | made later (by a switch, a state or the player): there is no fixed picture to draw |


## Point and position-only types still drawn as an icon with a box (batch 2, 2026-11-30)

Rerun against `RectUse.cpp` (49 rows) and `SpritePlacement.cpp` / `LcdPreview.cpp`: of the types the game reads only a point of, these have no game picture in the editor. Gas countdown (LCD text, no box) and status light (sprite, no box) are done in batch 1.

| Type | Game | Why it has no picture |
|---|---|---|
| bee_nest | AO | The swarm is made later by a switch or a state (BeeNest.cpp:26): nothing is drawn at the point at the start |
| rolling_ball | both | The ball starts `eInactive` (RollingBall.cpp, state set in the constructor) and is made visible by its trigger; the first frame would be a ball that is not there. A candidate if a frame is wanted (Stone_Ball, then the 24 ray) |
| zzz_spawner | both | An emitter of "Zzz" particles (ZzzSpawner.cpp:16): an effect, no sprite |
| gas_emitter | both | An emitter of gas particles (GasEmitter.cpp:40): an effect, no sprite |
| paramite_web_line | AE | A web the game draws as lines between the track line points, not a sprite |
| falling_item | both | `FallingItem_Themed_Waiting` of the level's theme at the top of the screen; the picture needs the theme lookup the trap door has and the run time move to the top is not in the saved data. A candidate, not done |

Each keeps its box (the icon marks it) because there is no game picture that could take its place. None of this was changed in batch 2.
