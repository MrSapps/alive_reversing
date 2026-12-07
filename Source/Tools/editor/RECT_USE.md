# What a TLV's rectangle means to the game (RectUse)

Written 2026-11-30 for the first hands-on fixes (fb1, items 6 and 9). The data is `relive_lib/ObjectInit/RectUse.{hpp,cpp}`, per type and per game; the editor asks
`RectUse::IsNotAnArea(type, game)` and, for such a type whose picture is shown, outlines, picks, hovers and rubber-bands by the **picture**, draws no rectangle, offers no resize handles, and
drags it as a whole (the saved rectangle moves with its size kept, so the game works out the same position from it). No view code switches on type names.

## The three classes

* **area**: the size matters: a trigger, a range, bounds, a platform's width, a region a character stands in, something another object looks up by area, or a type nobody has read in detail. The default: a type not in the table is an area.
* **point**: only the top left of the rectangle is read (plus constants).
* **position only**: the size is read, but only to work out the object's one position: a middle, a bottom, a floor under it (a collision ray), a track line the rectangle is the ray for. The rule that does it
  is shared by the game and the editor (`ObjectInit/*Init`, `Placement`), so a hand edited odd size still places as the game places it, and the editor's picture is drawn where the game puts the object.

## How a type was decided

By a script over the sources (`build-ui/audit6/survey.json`: per type, the lines of its own files that read a size, the files that look it up by an area with `TLV_Get_At` / `VTLV_Get_At_Of_Type`, the
`VOnTlvCollision` bodies that name it) and then by reading the constructor lines of the candidates (the "Decided by" column). A type is **not an area** only when: no object looks it up by area; no character reacts to
standing in it; none of its own code keeps the rectangle as a region (`mTlvBottomRight`, `Width()` for a platform, a patrol range); and every read of the size derives the one position. The sizes in the real levels
agree where looked at: mines, UXBs, status lights, work wheels, orbs and LCD status boards are 24 by 24 (the editor's default) in nearly all their placed objects; levers, which are an area in AE, are 75 by 24.

## Types that do not draw a box

| Type | Game | Class | Decided by | Placed-objects proof (matches/rows against the game spawn dump) |
|---|---|---|---|---|
| background_animation | both | point (top left) | GameObjects/BackgroundAnimation.cpp:30: position = top left | AE 68/68, max abs dy 0.000; AO 57/57, max abs dy 0.000 |
| background_glukkon | AO | point (top left) | AliveLibAO/BackgroundGlukkon.cpp:52: position = top left | AO 6/6, max abs dy 0.000 |
| bee_nest | AO | point (top left) | AliveLibAO/BeeNest.cpp:26: swarm position = top left | no spawn-dump rows |
| boom_machine | both | point (top left) | GameObjects/BoomMachine.cpp:45: top left plus half a grid cell | AE 3/3, max abs dy 0.000; AO 16/16, max abs dy 0.000 |
| chime_lock | AO | point (top left) | AliveLibAO/ChimeLock.cpp:56-120: top left plus constants | AO 13/13, max abs dy 0.000 |
| flint_lock_fire | AO | point (top left) | AliveLibAO/FlintLockFire.cpp:91: position = top left | AO 15/15, max abs dy 0.000 |
| gas_emitter | both | point (top left) | GameObjects/GasEmitter.cpp:40: emitter position = top left | no spawn-dump rows |
| hint_fly | AO | point (top left) | AliveLibAO/HintFly.cpp:78: position = top left | AO 28/28, max abs dy 0.000 |
| honey_sack | AO | point (top left) | AliveLibAO/HoneySack.cpp:42: position = top left | AO 2/2, max abs dy 0.000 |
| lcd_status_board | both | point (top left) | AliveLibAE/LCDStatusBoard.cpp:39-40, AO the same: the board's screen position = top left | no spawn-dump rows |
| light_effect | AO | point (top left) | AliveLibAO/LightEffect.cpp:41: position = top left | no spawn-dump rows |
| meat_sack | both | point (top left) | AliveLibAE/MeatSack.cpp:38, AliveLibAO/MeatSack.cpp:38: position = top left | AE 3/3, max abs dy 0.000; AO 8/8, max abs dy 0.000 |
| rolling_ball | both | point (top left) | AliveLibAE/RollingBall.cpp:76, AliveLibAO/RollingBall.cpp:76: position = top left | no spawn-dump rows |
| security_orb | both | point (top left) | AliveLibAE/SecurityOrb.cpp:35, AliveLibAO/SecurityOrb.cpp:33: position = top left | AE 214/214, max abs dy 0.000; AO 24/24, max abs dy 0.000 |
| tortured_mudokon | AE | point (top left) | AliveLibAE/TorturedMudokon.cpp:35: position = top left | AE 10/10, max abs dy 0.000 |
| z_ball | AO | point (top left) | AliveLibAO/ZBall.cpp:87: position = top left | AO 6/6, max abs dy 0.000 |
| zzz_spawner | both | point (top left) | GameObjects/ZzzSpawner.cpp:16: position = top left | no spawn-dump rows |
| bat | AO | position only | AliveLibAO/Bat.cpp:40: BatInit: the rectangle is the ray that finds its track line | AO 51/51, max abs dy 0.000 |
| bone_bag | AE | position only | AliveLibAE/BoneBag.cpp:45-46: the middle and the bottom | AE 16/16, max abs dy 0.000 |
| brew_machine | AE | position only | AliveLibAE/BrewMachine.cpp:43-45: the middle; the text at top left plus 5 | AE 13/13, max abs dy 0.000 |
| crawling_slig | AE | position only | AliveLibAE/CrawlingSlig.cpp:100: the middle, CrawlingSligInit (floor) | AE 23/23, max abs dy 0.055 |
| crawling_slig_button | AE | position only | AliveLibAE/CrawlingSligButton.cpp:62-63: the middle and the bottom | AE 1/1, max abs dy 0.000 |
| door_blocker | AE | position only | AliveLibAE/DoorBlocker.cpp:23: the middle | AE 27/27, max abs dy 0.000 |
| door_flame | both | position only | AliveLibAE/DoorFlame.cpp:332: DoorFlameInit (top left plus constants) | AE 60/60, max abs dy 0.000; AO 28/28, max abs dy 0.000 |
| falling_item | both | position only | AliveLibAE/FallingItem.cpp:48-49,74-75: the middle and the bottom (where it is placed); no area read | no spawn-dump rows |
| fleech | AE | position only | AliveLibAE/Fleech.cpp:143-147: the middle for the hoist, FleechInit (floor or hanging) | AE 189/189, max abs dy 0.062 |
| flying_slig | AE | position only | AliveLibAE/FlyingSlig.cpp:205-211: the middle, then FlyingSligInit: the rectangle is the ray that finds its track line | AE 37/37, max abs dy 0.000 |
| flying_slig_spawner | AE | position only | AliveLibAE/FlyingSligSpawner.cpp:92: finds itself again by a 25 by 25 box at its top left (any size passes); the slig it makes is placed as a flying slig | no spawn-dump rows |
| foot_switch | both | position only | AliveLibAE/FootSwitch.cpp:52-53: the middle and the bottom; AO FootSwitch.cpp:45: top left plus 12 | AE 102/102, max abs dy 0.000; AO 4/4, max abs dy 0.000 |
| glukkon | AE | position only | AliveLibAE/Glukkon.cpp:1932: GlukkonInit (floor) | AE 14/14, max abs dy 0.250 |
| greeter | AE | position only | AliveLibAE/Greeter.cpp:48: GreeterInit | AE 21/21, max abs dy 0.062 |
| lever | AO | position only | AliveLibAO/Lever.cpp:38: LeverInit (floor). AE is an AREA: Slig::FindLever (AliveLibAE/Slig.cpp:6177-6192) looks the lever up by the Slig's position inside its rectangle | AE 332/332, max abs dy 0.062; AO 101/101, max abs dy 0.000 |
| meat_saw | AO | position only | AliveLibAO/MeatSaw.cpp:69: MeatSawInit (left plus 8, top less the travel) | AO 19/19, max abs dy 0.000 |
| mine | both | position only | GameObjects/Mine.cpp:51: MineInit (the floor under the rectangle); no other read | AE 233/233, max abs dy 0.062; AO 152/152, max abs dy 0.000 |
| moving_bomb | both | position only | AliveLibAE/MovingBomb.cpp:56,75: MovingBombInit: the rectangle is the ray that finds its track line | AE 27/27, max abs dy 0.000; AO 35/35, max abs dy 0.000 |
| mudokon | both | position only | AliveLibAE/Mudokon.cpp:314,561: the middle, MudokonInit (floor); AO the same | AE 379/379, max abs dy 0.125; AO 110/110, max abs dy 0.062 |
| paramite | both | position only | AliveLibAE/Paramite.cpp:103: top left plus 12, ParamiteInit (floor) | AE 84/84, max abs dy 0.062; AO 43/43, max abs dy 0.062 |
| paramite_web_line | AE | position only | AliveLibAE/ParamiteWebLine.cpp:55-59: ParamiteWebLineInit (the rectangle is the ray that finds its line) | AE 25/25, max abs dy exact (display rule) |
| pull_ring_rope | both | position only | AliveLibAE/PullRingRope.cpp:42: PullRingRopeInit (the middle, top plus 24 plus the rope) | AE 45/45, max abs dy 0.000; AO 8/8, max abs dy 0.000 |
| rock_sack | both | position only | AliveLibAE/RockSack.cpp:40-41: the middle and the bottom | AE 5/5, max abs dy 0.000; AO 11/11, max abs dy 0.000 |
| scrab | both | position only | AliveLibAE/Scrab.cpp:66,111: top left plus 12, ScrabInit (floor) | AE 35/35, max abs dy 0.086; AO 32/32, max abs dy 0.086 |
| slap_lock | AE | position only | AliveLibAE/SlapLock.cpp:55-58: the middle and the bottom | AE 59/59, max abs dy 0.000 |
| sling_mudokon | AO | position only | AliveLibAO/SlingMudokon.cpp:69: SlingMudokonInit: the rectangle is the ray that finds its track line | AO 4/4, max abs dy 0.000 |
| slog | both | position only | AliveLibAE/Slog.cpp:92-145: top left, SlogInit (floor) | AE 72/72, max abs dy 0.062; AO 24/24, max abs dy 0.062 |
| slurg | AE | position only | AliveLibAE/Slurg.cpp:55: SlurgInit (floor) | AE 122/122, max abs dy 0.062 |
| status_light | AE | position only | AliveLibAE/StatusLight.cpp:59: StatusLightInit (floor or trap door) | no spawn-dump rows; the editor draws Status_Light_Red at that place (batch 1), so no box |
| timed_mine | AO | position only | AliveLibAO/TimedMine.cpp:67,73: top left plus 12, or the middle | AO 10/10, max abs dy 0.000 |
| uxb | both | position only | AliveLibAE/UXB.cpp:155, AliveLibAO/UXB.cpp:140: UxbInit (floor) | AE 63/63, max abs dy 0.031; AO 22/22, max abs dy 0.062 |

Types with no rows in the spawn dump (bee nest, gas emitter, light effect, rolling ball, zzz spawner, falling item, flying slig spawner; the LCD status board and the status light are
verified in `PLACEMENT_TYPE_RULES.md` and by the display rules but not by this table) are decided by the code alone.

## Types that KEEP their box, and why (every other type of both games)

| Type (json name) | Why the box stays |
|---|---|
| abe_start | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| alarm | no size read in its own file but not decided (a shared Init or a spawner): left an area |
| bee_swarm_hole | its size is read in its own code (2 lines, BeeSwarmHole.cpp) |
| bell_hammer | its size is read in its own code (1 lines, BellHammer.cpp) |
| bellsong_stone | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Abe.cpp |
| bird_portal | its size is read in its own code (10 lines, BirdPortal.cpp) |
| bird_portal_exit | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| colourful_meter | no size read in its own file but not decided (a shared Init or a spawner): left an area |
| continue_point | characters react to standing in it (VOnTlvCollision): Abe.cpp, Elum.cpp |
| credits_controller | no size read in its own file but not decided (a shared Init or a spawner): left an area |
| death_drop | characters react to standing in it (VOnTlvCollision): Abe.cpp, CrawlingSlig.cpp, Elum.cpp |
| demo_spawn_point | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| door | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Abe.cpp |
| dove | no size read in its own file but not decided (a shared Init or a spawner): left an area |
| drill | its size is read in its own code (3 lines, Drill.cpp) |
| edge | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Abe.cpp |
| electric_wall | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Scrab.cpp |
| elum | its size is read in its own code (2 lines, Elum.cpp) |
| elum_path_trans | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Elum.cpp |
| elum_start | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Abe.cpp |
| elum_wall | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| enemy_stopper | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): CrawlingSlig.cpp, Fleech.cpp, Glukkon.cpp |
| explosion_set | its size is read in its own code (2 lines, ExplosionSet.cpp) |
| gas_countdown | both | point | GameObjects/GasCountDown.cpp:33-34: the digits are drawn at the top left (LcdLayout::GasCountDown); the right and bottom are never read. Its time is in frames (30 a second): 900 is 00:30 |
| glukkon_switch | its size is read in its own code (2 lines, GlukkonSwitch.cpp) |
| hand_stone | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Abe.cpp |
| hoist | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Abe.cpp, Fleech.cpp |
| honey | no size read in its own file but not decided (a shared Init or a spawner): left an area |
| honey_drip_target | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| invisible_switch | its size is read in its own code (2 lines, InvisibleSwitch.cpp) |
| invisible_zone | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): BaseAliveGameObject.cpp |
| kill_unsaved_muds | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| laughing_gas | its size is read in its own code (2 lines, LaughingGas.cpp) |
| lcd_screen | its size is read in its own code (4 lines, LCDScreen.cpp) |
| level_loader | no size read in its own file but not decided (a shared Init or a spawner): left an area |
| lever (AE only) | Slig::FindLever (AliveLibAE/Slig.cpp:6177-6192) looks the lever up by the Slig position inside its rectangle; typical size 75 by 24 |
| lift_mover | no size read in its own file but not decided (a shared Init or a spawner): left an area |
| lift_mudokon | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| lift_point | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): LiftPoint.cpp |
| main_menu_controller | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| mine_car | characters react to standing in it (VOnTlvCollision): Abe.cpp |
| motion_detector | its size is read in its own code (32 lines, MotionDetector.cpp) |
| movie_stone | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Abe.cpp |
| moving_bomb_stopper | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): MovingBomb.cpp |
| mudokon_path_trans | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| multi_switch_controller | no size read in its own file but not decided (a shared Init or a spawner): left an area |
| music_trigger | its size is read in its own code (2 lines, MusicTrigger.cpp) |
| path_transition | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): BaseAliveGameObject.cpp, BaseMap.cpp, Map.cpp |
| pulley | both | point | AliveLibAE/LiftPoint.cpp:645-700 (PulleyInit::Find): only the TLV's left (matched against the lift's platform) and top (where the wheel is) are read; AO LiftPoint.cpp:609-640 the same | the editor draws the lift's Lift_TopWheel at the game's place, so no box |
| reset_path | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Abe.cpp |
| ring_mudokon | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| rolling_ball_stopper | no size read in its own file but not decided (a shared Init or a spawner): left an area |
| scrab_bound_left | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Scrab.cpp |
| scrab_bound_right | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Scrab.cpp |
| scrab_no_fall | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Scrab.cpp |
| scrab_spawner | its size is read in its own code (2 lines, ScrabSpawner.cpp) |
| security_claw | its size is read in its own code (2 lines, SecurityClaw.cpp) |
| security_door | its size is read in its own code (4 lines, SecurityDoor.cpp) |
| shadow_zone | its size is read in its own code (2 lines, ShadowZone.cpp) |
| slam_door | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): CrawlingSlig.cpp, Fleech.cpp, Glukkon.cpp |
| slig | its size is read in its own code (2 lines, Slig.cpp) |
| slig_bound_left | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): FlyingSlig.cpp |
| slig_bound_right | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): FlyingSlig.cpp |
| slig_get_pants | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| slig_get_wings | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| slig_persist | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| slig_spawner | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): SligSpawner.cpp |
| slog_spawner | no size read in its own file but not decided (a shared Init or a spawner): left an area |
| slurg_spawner | no size read in its own file but not decided (a shared Init or a spawner): left an area |
| soft_landing | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Abe.cpp, Mudokon.cpp, Slig.cpp |
| start_controller | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): BaseAliveGameObject.cpp |
| teleporter | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Teleporter.cpp |
| timer_trigger | no size read in its own file but not decided (a shared Init or a spawner): left an area |
| train_door | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |
| trap_door | its size is read in its own code (3 lines, TrapDoor.cpp) |
| water | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Mudokon.cpp |
| well_express | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Abe.cpp |
| well_local | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Abe.cpp |
| wheel_syncer | no size read in its own file but not decided (a shared Init or a spawner): left an area |
| work_wheel | looked up by an area (TLV_Get_At / VTLV_Get_At_Of_Type): Mudokon.cpp |
| z_slig_cover | no object of its own (a marker or controller the game reads by area or position): left an area, not read in detail |

## The lever (the user asked for no box); the AE lever's rectangle checked against every original lever (2026-12-01)

A lever is position only in **AO** (`AliveLibAO/Lever.cpp:38`: LeverInit, the floor under the rectangle) and the box is gone there. The user asked why the AE lever keeps one: "surely it can work like Abe's?".

**Every reader of the AE lever TLV's rectangle (searched for `TLV_Get_At`, `VTLV_Get_At_Of_Type`, `eLever` in AliveLibAE, relive_lib and the bot):**

1. `Slig::FindLever` (`AliveLibAE/Slig.cpp:6178`), the only one that uses it as an AREA. It is called from one place, `Brain_ListeningToGlukkon` (`Slig.cpp:2864`): a Slig that follows a Glukkon, walking, stops next to a lever (`StoppingNextToLever`) when `FindLever()` holds. It holds when the point (x, y - 5) of the Slig is in NO lever rectangle and the point one grid cell in front of him (25, half scale 13; the way he faces) IS in one. The lookup is `Path::VTLV_Get_At_Of_Type`, which only looks at the TLV list of the camera cell the point is in, and the test is inclusive on the four edges.
2. The Slig's other lever work (turning to a lever, pulling it: `Slig.cpp:2710-2769, 3076, 5105`), Abe (`Abe.cpp:7805-7820`), Mudokons (`Mudokon.cpp:3440-4888`) and the Flying Slig (`FlyingSlig.cpp:3145`) look the lever OBJECT up (`FindObjectOfType`, the object's bounding rectangle from its animation frame, and the same scale): they do not read the TLV's rectangle. A Glukkon and a possessed Slig do not read it either: a possessed Slig pulls a lever by Abe's rule (point 2).
3. The bot (`relive_lib/Bot/GameView.cpp:898-905`) copies the rectangle into its world model and takes the middle x (`CentreX`) and the bottom (`mY2`) as the lever's place. That is the position LeverInit works out from the rectangle, not an area.
4. `LeverInit` (the object's own position: the middle of the rectangle snapped to the grid, then the floor under it) reads the rectangle for the position only.

**Can point 1 be the position rule? Checked on all 332 AE lever TLVs of the original paths** (`ae_m` data, the lever objects' places from the spawn dump), over every integer position a Slig can stand at in a window of 120 left and right and 60 above to 90 below the rectangle, both ways facing (35,685,962 cases, by a script in `build-data/proof`, not by sampling):

* **Abe's rule** (the lever object's bounding rectangle, `Lever_Idle` frame 0: x from -15 to +13, y from -37 to +1 around the object): **0 of 332 levers agree everywhere**; 919,086 of the cases differ (up to 5,965 for one lever, at least 722). The Slig would stop at another distance: the sprite is 29 wide, the stored rectangles 75.
* **One fixed rectangle around the lever's place** (the commonest offsets, left -37, right +39, top -20, bottom +4): 116 of 332 levers agree everywhere (median 50 differing cases, at most 2,600 for the rest). The 332 rectangles have 80 distinct offsets from their lever's place (widths 74 to 77 for most, 40 and 24 for some, heights 24, 20, 12): they were placed by hand.

So **they do not agree everywhere and nothing in the game was changed**: the rectangle of an AE lever stays what the Slig that follows a Glukkon stops by.

**The smallest option, not done (the user decides):** keep the rectangle as it is and stop SHOWING it in the editor: AE lever as "position only for the editor" (no box, no resize handles; dragging moves the whole rectangle with its size kept), the game unchanged. The costs: a new lever from the editor is 24 by 24 (the editor's default) unless the editor gives a lever the usual 76 by 24 as its default size, and a modder can no longer size a lever's Slig zone in the editor (by hand in the property panel only, if it is still shown there). That is the one line in the lever row of `kRows` in `RectUse.cpp` (games from AO only to both) plus the default size. A converter-written per-lever key would only hold the same four numbers the rectangle holds, so it is no smaller.

## Edge cases

* A not-an-area type whose picture is not shown (sprites off, no picture for the type or the theme, the picture failed to load) keeps its rectangle: it must stay selectable.
* A picture smaller than 14 screen pixels across is picked as a 14 pixel box around its centre (the box follows the zoom).
* Overlapping pictures: the smaller pick box is on top (the item's depth follows its area), so the small one is hit first. There is no Alt-click or cycling in the editor; a click on the larger one needs a place where it is not covered.
* Dragging a placed type (one with a floor rule) still snaps it to the floor as before; the rectangle's size is kept.

## Not proved

* A mod's `game_config.json` rule that reads a TLV rectangle: none exists in the shipped configs; a mod that did would not be noticed.
* The "track line" types (flying slig, moving bomb, bat, sling mudokon, paramite web line): the rectangle is the ray that finds the line, so with no box the size cannot be changed in the editor (move the object: the editor shows where
  the game puts it, or why not). The user should check these.
* Camera loading reads where a TLV is, not its size (read in `Path.cpp`/`Map.cpp`; not run for every type).

## Pictures far from their rectangle (item 10)

The game puts some objects where a rule finds them, not at their rectangle: a flying slig starts on the first end of the track line that the diagonal of its rectangle crosses (`FlyingSligInit`,
`AliveLibAE/FlyingSlig.cpp:204-222`). Brewery path 2 camera 12: the TLV is at (2150, 300), 24 by 24; the game's spawn dump has the made slig at (2350, 320) on a line, 200 units to the right,
in camera 13. The editor's picture was right (the placed-objects test matches all 37 AE flying sligs, this one included) and nothing said why.

The rule is generic, by distance, not by type: when the shown picture is more than 40 units from the rectangle (`ResizeableRectItem::SpriteFar`), a thin dashed line joins the rectangle to the picture, and
for a type that draws no rectangle a small diamond marks the anchor (the middle of the TLV's rectangle). Either end, or the line, is the object: a drag moves the TLV by the mouse's delta and the picture follows
the game's rule at once. The tooltip says why (`DisplayPlacement::Spot::mWhy`: "it starts on the first end of the track line that the diagonal of its rectangle crosses") and how far it is. The links of
the object attach to the picture, never to the anchor or the line (`ShownSceneRect`). A spawner (`flying_slig_spawner`, AE) shows the slig it will make, dimmed (`SpriteSpec::mDimmed`), where that slig would
start (the spawner makes it from its own TLV, `AliveLibAE/FlyingSligSpawner.cpp`; the dump has no row for it, so the position is the same rule's, not proved against a row). With no track line across the rectangle the game
leaves it at the rectangle: it is shown there with the "no track line" warning as before and there is nothing to join.

What the spawn dump says about how far objects are from their rectangles (objects more than 40 units away, all rows of the dump; the rest of each type is near):

| Game | Type | Objects in the spawn dump | More than 40 units from their rectangle | Farthest (units) |
|---|---|---|---|---|
| AO | main_menu_controller | 3 | 3 | 5181 |
| AO | slig_bound_right | 33 | 25 | 1247 |
| AO | slig_bound_left | 58 | 45 | 1200 |
| AO | lift_point | 114 | 41 | 972 |
| AE | slig_bound_right | 77 | 57 | 838 |
| AE | lift_point | 282 | 202 | 602 |
| AE | slig_bound_left | 90 | 67 | 563 |
| AE | flying_slig | 37 | 8 | 271 |
| AE | motion_detector | 40 | 14 | 164 |
| AE | paramite_web_line | 25 | 13 | 156 |
| AO | motion_detector | 24 | 11 | 137 |
| AO | meat_saw | 19 | 19 | 130 |
| AE | pull_ring_rope | 90 | 29 | 114 |
| AO | bell_hammer | 2 | 2 | 91 |
| AO | pull_ring_rope | 16 | 6 | 85 |
| AE | trap_door | 150 | 141 | 63 |
| AO | trap_door | 29 | 17 | 58 |
| AE | glukkon_switch | 32 | 1 | 42 |

(The Slig bounds and the main menu controller make no object of their own: their dump row is the Slig they make. Lift points include their ropes. The types with a picture among them get the line: flying slig,
meat saw, pull ring rope, bell hammer, trap door, lift point, motion detector, glukkon switch.)

## The security door: two things in the data (item 11)

The rectangle is a real area (`SecurityDoor::IsPlayerNear`: where Abe must stand); the picture is at the TLV's own X and Y (`SecurityDoorInit`, AE: a value of 0 or less means the middle of the rectangle).
Measured over every security door of the converted originals (offset of X and Y from the rectangle's top left, and from the middle of its bottom edge):

| Game | Doors | X - left | Y - top | X - bottom middle | Y - bottom |
|---|---|---|---|---|---|
| AE | 12 | 12 to 65 (62 or 65 for 7 of them) | 16 to 48 | -25 to +3 (-2 to +3 for 10 of 12) | -39 to -27 (median -36) |
| AO | 3 | 42 to 77 | -25 to -15 | -8 to +13 | -49 to -39 |

Not constant: the offset from the middle of the bottom edge is nearly constant in x for AE (ten of twelve within 3) and varies by 12 in y; from the top left it varies by 50. The positions are placed by hand, so **X and Y stay
as they are in the file** (nothing is dropped, no path version change); whether they should become an offset is for the user to decide.

In the editor: the picture is shown (`Security_Door_Idle`, both games, at the position the game uses; the game draws it only while Abe is near, the editor always) and the rectangle stays drawn (it is the area). The picture is dragged
by itself and that writes X and Y (one undo step, "Move picture of map object"); moving the rectangle moves X and Y with it (`MapObjectBase::TranslateOwnPosition`, from `Model::MoveItems`); resizing it leaves them. The context action
"Reset picture position" puts X and Y at the middle of the rectangle, 36 above its bottom (the median of the AE doors). The same API (`OwnPosition`, `SetOwnPosition`, `TranslateOwnPosition`, `DefaultOwnPosition`) is on the glukkon switch (X and Y) and the
motion detector (device X and Y), which have the same kind of field.

Other types that carry a position of their own besides the rectangle (found in `relive_tlvs.hpp`), and how the editor shows them:

| Type | Fields | Shown now |
|---|---|---|
| security door | X, Y | picture; picture draggable (new) |
| glukkon switch | X, Y | property rows; its picture is not drawn (no fixed picture yet); the same draggable API is ready |
| motion detector | device X, Y | the device's flare is drawn there; picture draggable (new); the laser's range is the rectangle |
| door | door offset X, Y | property rows only (the offset of the door's drawn part) |
| wells | exit X, Y, off dest X, Y, on dest X, Y, leaf X, Y | property rows only; the leaf is an object of the game with no picture in the editor yet (candidate) |
| teleporter | electric X, Y | property rows only (the electric effect's place) |
| rolling ball | crushed bees X, Y | property rows only (AO) |
| rock sack, meat sack, bone bag | velocity X, Y | property rows (a speed, not a place) |

## Links and the shown bounds (item 12)

For a type that does not draw its rectangle, nothing else may use it: `LinkOverlay::RectOf` is the one function ("the object's shown bounds", `ResizeableRectItem::ShownSceneRect`: the rectangle, or the picture's outline),
and every user of it (link line ends, the green highlight, tags, the connect handle, hit tests for connecting, markers, the layout's obstacle boxes) gets the same shape. Tested with a tortured mudokon linked to a lever (the line
ends within a pixel of the picture's outline and no layout box is the hidden rectangle). Selection outline, hover, rubber band and the move all read the item's `shape()` / `OutlineRect()` already.
Not changed: alignment and snapping guides (there are none that read an object's rectangle).

## The bird portal's ring of doves (item 13 follow-up)

`BirdPortalInit` (`relive_lib/ObjectInit/BirdPortalInit.cpp`) now holds the portal's constructor maths (AE `AliveLibAE/BirdPortal.cpp:52-76`, AO `AliveLibAO/BirdPortal.cpp:54-82`: x = the middle of the rectangle, AO its left; y = where the ray from the top left to the bottom right hits the floor
of its scale less 55 times the scale) and the dove ring's maths (`Dove.cpp`: x = sine times width times scale plus the centre, y = cosine times 35 times scale plus the centre; six doves at angle 42 times their number, four on
after their first update; the centre 30 times the scale below the portal). The game's `BirdPortal` constructors and `Dove::VUpdate` call it (the sine table moved to `relive_lib/MathTrig.cpp` so the editor shares it); the editor's `SpritePlacement` draws six `Dove_Flying` pictures at its results, dimmed
(the game makes them later, when the portal's create switch is set), with the box kept: the portal is an area (Abe and the Mudokons look it up by area).

Checked against a game run: AE barracks path 14, camera 8, the portal at TLV (675, 459) to (699, 483), switch 1 set while Abe walks in. The floor line under it is y 480, so the portal is at (687, 425) and the ring's centre at (687, 455). The six doves of the run, after 61 updates with an Abe ring 12 wide
(its width oscillates 0 to 30), are within 0.28 units (x and y, the fixed point's rounding) of the formula at those angles: `(690.8, 421.8) (679.3, 428.2) (698.8, 448.1) (675.1, 460.2) (695.2, 480.7) (683.8, 488.7)` against `(691.0, 422.1) (679.4, 427.9) (698.8, 448.2) (675.1, 460.1) (695.1, 480.9) (683.5, 488.5)`. The
engine change is exact: the doves of the same script before and after are bit for bit the same. The editor shows the middle of the Abe ring's width (15), a static frame. AO was not run (it shares the code).
