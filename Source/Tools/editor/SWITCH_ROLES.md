# Switch roles: what the game does with each switch field

Generated from `Source/Tools/audit/roles/switch_roles_data.py` (run `gen_switch_roles.py`); read from the engine code, not guessed from names. `SwitchStates_Get` is a READ, `SwitchStates_Set`, `SwitchStates_Do_Operation` and `SwitchStates_Add` are WRITES.

* **Reads**: the object reads the switch (an input: door, wall, lift mover, spawner...).
* **Writes**: it sets it (an output: lever, foot switch, pull ring...).
* **Both**: it reads and writes the same id (a door that also sets its own switch from its hub ids, a spawner that clears its id...).
* **NotAnId**: a field named like a switch that is not a switch id (a value, a flag, a pairing number).
* **Unused**: the TLV has the field but the object never reads it (another TLV type uses it, or nothing does).

`relive_lib/SwitchStates.cpp`: ids run 0..255 (`Get` of an id above 255 is 0 with a warning); **id 0 is always off and id 1 always on** (`Do_Operation` ignores ids below 2), so ids 0 and 1 are "no switch" and are never drawn as links. The AE map change clears ids 2..255 (`AE Map.cpp:263`) and the engine start 0..255 (`relive_lib Engine.cpp:282`).

| TLV | Field | Role | Source | Note |
| --- | --- | --- | --- | --- |
| mudokon | Rescue Switch ID | Writes | AE Mudokon.cpp:6113; AO Mudokon.cpp:2203 | Set to 1 when the Mudokon is rescued. |
| mudokon | Angry Switch ID | Reads | AE Mudokon.cpp:1895,2341,3004 | AE only: the AO Mudokon never reads it. The Mudokon gets angry when it is set. |
| bird_portal | (AE) Create Portal Switch ID | Reads | lib Factory.cpp:1983 | Read once when the portal is created: the portal exists only if it is set. |
| bird_portal | (AE) Delete Portal Switch ID | Reads | AE BirdPortal.cpp:129 | The portal goes away when it is set. |
| door | Switch ID | Both | AE Door.cpp:214,226 (Get), 204,208 (Do_Operation); AO Door.cpp:384 (Get), 389,393 (Do_Operation); lib GameObjects/Door.cpp:94,98,104,116 | Opens or closes the door. The door also WRITES it itself: when every Hub ID is set it sets the switch true, else false. Id 1 means none (Door.cpp:119, AO :94 turn it into 0). |
| door | Hub 1 ID | Reads | AE Door.cpp:202; AO Door.cpp:374 | Hub switches: the door sets its own switch when all eight are set. 1 = unused (Get(1) is always true). |
| door | Hub 2 ID | Reads | AE Door.cpp:202; AO Door.cpp:375 | See Hub 1. |
| door | Hub 3 ID | Reads | AE Door.cpp:202; AO Door.cpp:376 | See Hub 1. |
| door | Hub 4 ID | Reads | AE Door.cpp:202; AO Door.cpp:377 | See Hub 1. |
| door | Hub 5 ID | Reads | AE Door.cpp:202; AO Door.cpp:378 | See Hub 1. |
| door | Hub 6 ID | Reads | AE Door.cpp:202; AO Door.cpp:379 | See Hub 1. |
| door | Hub 7 ID | Reads | AE Door.cpp:202; AO Door.cpp:380 | See Hub 1. |
| door | Hub 8 ID | Reads | AE Door.cpp:202; AO Door.cpp:381 | See Hub 1. |
| lever | Switch ID | Writes | AE Lever.cpp:152; AO Lever.cpp:114 | Pulled: does its Action (set true, set false, toggle...) on the switch. The AO lever also reads it for its picture (AO Lever.cpp:138,219). |
| slig | Slig Spawner Switch ID | Unused | AE Slig.cpp (no use of mSligSpawnerSwitchId) | The Slig object ignores it; only the Slig spawner TLV (Path_SligSpawner) uses the field. |
| fleech | Wake Up Switch ID | Reads | AE Fleech.cpp:90,2036 | The Fleech wakes when the switch changes from its value at start. |
| fleech | Wake Up Switch Anger Value | NotAnId | AE Fleech.cpp:2828 | A number added to its anger, not an id. |
| fleech | Can Wake Up Switch ID | Reads | AE Fleech.cpp:2656 | It can only wake while this is set. |
| enemy_stopper | Switch ID | Reads | AE Slig.cpp:5926, Paramite.cpp:5620, Fleech.cpp:2008, Slog.cpp:3396, Scrab.cpp:206,4211, Glukkon.cpp:2477, CrawlingSlig.cpp:467; AO Slig.cpp:1295, Paramite.cpp:885,1875,2667, Slog.cpp:785, Scrab.cpp:2534... | Read by the enemies that walk into it (the stopper has no object of its own): stops them while the switch is set. |
| teleporter | Teleporter Switch ID | NotAnId | AE Teleporter.cpp:241,249; AE Map.cpp:473 | Not a switch: the teleporter's own number. The other teleporter is the one with this number in the target camera. |
| teleporter | Other Teleporter Switch ID | NotAnId | AE Teleporter.cpp:226,241,249 | Not a switch: the number of the teleporter this one leads to. |
| teleporter | Switch ID | Reads | AE Teleporter.cpp:43,115,120 | The teleporter fires when this switch changes. |
| lcd_screen | (AE) Toggle Message Switch ID | Reads | AE LCDScreen.cpp:49,110 | Shows the second message while it is set. AO has no such field in use (AO LCDScreen.cpp does not read it). |
| status_light | Input Switch ID | Reads | AE StatusLight.cpp:124 | The light is on while it is set. |
| status_light | Linked Status Light Switch ID 1 | Reads | AE StatusLight.cpp:93,141 | Linked lights: the light turns green when all linked switches are set (read at :126-130, :141-145). |
| status_light | Linked Status Light Switch ID 2 | Reads | AE StatusLight.cpp:142 | See 1. |
| status_light | Linked Status Light Switch ID 3 | Reads | AE StatusLight.cpp:143 | See 1. |
| status_light | Linked Status Light Switch ID 4 | Reads | AE StatusLight.cpp:144 | See 1. |
| status_light | Linked Status Light Switch ID 5 | Reads | AE StatusLight.cpp:145 | See 1. |
| work_wheel | Switch ID | Writes | AE WorkWheel.cpp:158,162,198 | Set while a Mudokon turns the wheel, cleared when it stops. Mudokon.cpp:1538,1547 read it to know the wheel is turning. |
| music_trigger | (AO) Switch ID | Reads | AO MusicTrigger.cpp:158,183 | AO only (the AE MusicTrigger.cpp does not use it): the music follows the switch when the trigger type says so. |
| soft_landing | (AE) Switch ID | Reads | AE Abe.cpp:2923 | The soft landing works only while the switch is set. |
| well_express | Switch ID | Reads | AE Well.cpp:135, Abe.cpp:5818; AO Well.cpp:179, Abe.cpp:7325 | Picks the enabled (set) or disabled (clear) destination; the well shows when it is on (id 0 = always on). |
| well_local | Switch ID | Reads | AE Well.cpp:135, Abe.cpp:5687; AO Well.cpp:179, Abe.cpp:7201 | Picks the on or off destination. |
| slam_door | Switch ID | Reads | AE SlamDoor.cpp:96,223 | Opens or closes the slam door (Start Closed says which way round). |
| hand_stone | (AE) Trigger Switch ID | Writes | AE Abe.cpp:6019,6041 | Set to 1 when Abe uses the stone. |
| movie_stone | (AE) Trigger Switch ID | Writes | AE Abe.cpp:6030,6041 | Set to 1 when Abe uses the stone. |
| laughing_gas | Laughing Gas Switch ID | Reads | AE LaughingGas.cpp:50,261 | The gas works only while it is set. |
| invisible_switch | Switch ID | Writes | lib GameObjects/InvisibleSwitch.cpp:87 | Abe or a creature walks in: does its Action on the switch. |
| water | Switch ID | Reads | AE Water.cpp:256,313,377 | The water drops while the switch is set. |
| gas_emitter | (AE) Switch ID | Reads | lib GameObjects/GasEmitter.cpp:75 | Emits gas while it is set. |
| pull_ring_rope | Switch ID | Writes | AE PullRingRope.cpp:162; AO PullRingRope.cpp:239 | Pulled: does its Action on the switch. |
| multi_switch_controller | Output Switch ID | Writes | AE MultiSwitchController.cpp:133,265 | Does the Action on this switch when the inputs are met. |
| multi_switch_controller | Input Switch ID 1 | Reads | AE MultiSwitchController.cpp:69,123 | An input; the controller also CLEARS an input id (> 1) after it has fired (:141-168). Id 1 = unused input. |
| multi_switch_controller | Input Switch ID 2 | Reads | AE MultiSwitchController.cpp:78,123 | See 1. |
| multi_switch_controller | Input Switch ID 3 | Reads | AE MultiSwitchController.cpp:87,123 | See 1. |
| multi_switch_controller | Input Switch ID 4 | Reads | AE MultiSwitchController.cpp:96,123 | See 1. |
| multi_switch_controller | Input Switch ID 5 | Reads | AE MultiSwitchController.cpp:105,123 | See 1. |
| multi_switch_controller | Input Switch ID 6 | Reads | AE MultiSwitchController.cpp:114,123 | See 1. |
| wheel_syncer | Input Switch ID 1 | Reads | AE WheelSyncer.cpp:25 | The wheels it syncs. |
| wheel_syncer | Input Switch ID 2 | Reads | AE WheelSyncer.cpp:26 | See 1. |
| wheel_syncer | Input Switch ID 3 | Reads | AE WheelSyncer.cpp:27 | See 1. |
| wheel_syncer | Input Switch ID 4 | Reads | AE WheelSyncer.cpp:28 | See 1. |
| wheel_syncer | Input Switch ID 5 | Reads | AE WheelSyncer.cpp:29 | See 1. |
| wheel_syncer | Input Switch ID 6 | Reads | AE WheelSyncer.cpp:30 | See 1. |
| wheel_syncer | Output Switch ID | Writes | AE WheelSyncer.cpp:85 | Set to whether the wheels are in sync. |
| level_loader | Switch ID | Reads | AE LevelLoader.cpp:37; AE Abe.cpp:7416 | Loads the destination when set. |
| flying_slig | Spawner Switch ID | Unused | AE FlyingSlig.cpp (no use) | The flying Slig ignores it; the spawner TLV uses the field. |
| flying_slig | Launch Grenade Switch ID | Reads | AE FlyingSlig.cpp:202,721 | Throws grenades while it is set. |
| flying_slig_spawner | Spawner Switch ID | Both | AE FlyingSligSpawner.cpp:85 (Do_Operation false), :90 (Get) | Spawns when set and clears it again. |
| flying_slig_spawner | Launch Grenade Switch ID | Reads | AE FlyingSlig.cpp:202,721 (passed to the Slig it spawns) | Handed to the spawned Slig. |
| slig_spawner | Slig Spawner Switch ID | Both | AE SligSpawner.cpp:74 (Set 0), :80 (Get); AO SligSpawner.cpp:45 (Get) | Spawns a Slig when set (the AE spawner clears it again). |
| drill | Switch ID | Reads | AE Drill.cpp:81 | The drill runs while it is set (for a drill on a switch). |
| slog | Anger Switch ID | Reads | AE Slog.cpp:1578; AO Slog.cpp:1995 | The Slog gets angry when set. |
| trap_door | Switch ID | Both | lib GameObjects/TrapDoor.cpp:69,163,244,277,305 | Opens when the switch differs from its start state; the trap door also SETS the switch itself when it opens or closes (:163,305). |
| lift_mover | Lift Mover Switch ID | Reads | AE LiftMover.cpp:65,170; AO LiftMover.cpp:74,190 | Moves the lift while it is set. |
| timer_trigger | Input Switch ID | Reads | lib GameObjects/TimerTrigger.cpp:24,44,60 | Starts the timer when it changes. |
| timer_trigger | Output Switch ID 1 | Writes | lib GameObjects/TimerTrigger.cpp:29-33 | Toggled when the timer ends. |
| timer_trigger | Output Switch ID 2 | Writes | lib GameObjects/TimerTrigger.cpp:29-33 | See 1. |
| timer_trigger | Output Switch ID 3 | Writes | lib GameObjects/TimerTrigger.cpp:29-33 | See 1. |
| timer_trigger | Output Switch ID 4 | Writes | lib GameObjects/TimerTrigger.cpp:29-33 | See 1. |
| motion_detector | Disable Switch ID | Reads | AE MotionDetector.cpp:110,186,263; AO MotionDetector.cpp:112,159,296 | The detector is off while set. |
| motion_detector | Alarm Switch ID | Writes | AE MotionDetector.cpp:311; AO MotionDetector.cpp:219; lib GameObjects/Alarm.cpp:127,218 | Handed to the Alarm it creates, which sets it to 1 while the alarm sounds and clears it after. |
| explosion_set | Switch ID | Reads | AE ExplosionSet.cpp:126 | Explodes when set (an id > 0). |
| colourful_meter | Switch ID | Reads | AE ColourfulMeter.cpp:39,80,97 | The meter fills (or empties) when the switch changes. |
| alarm | Switch ID | Both | lib GameObjects/Alarm.cpp:127,175,213,218 | The alarm sets it to 1 while it sounds and clears it again; it starts counting only when it is enabled (:19). |
| slap_lock | Target Tomb ID 1 | Writes | AE SlapLock.cpp:438 -> SlapLockWhirlWind.cpp:20,141 | Handed to the whirlwind the lock releases, which sets it. |
| slap_lock | Target Tomb ID 2 | Both | AE SlapLock.cpp:71,77,439 -> SlapLockWhirlWind.cpp:20,141 | Read to see the tomb is already open, and handed to the whirlwind, which sets it. |
| slap_lock | Toggle Switch ID | Writes | AE SlapLock.cpp:451 | Toggled when the lock is solved. |
| slurg | Switch ID (increment by 1 on death) | Writes | AE Slurg.cpp:188 (SwitchStates_Add) | A COUNTER: every Slurg that dies adds 1 (ids > 1). Not a boolean. |
| slurg_spawner | Switch ID (increment by 1 on death) | Unused | AE SlurgSpawner.cpp (not used) | Ignored by the spawner. |
| slurg_spawner | Spawner Switch ID | Reads | AE SlurgSpawner.cpp:16,46 | Spawns when set. |
| door_blocker | Switch ID | Reads | AE DoorBlocker.cpp:39,74 | Removes the blocker when set. |
| door_flame | Switch ID | Reads | AE DoorFlame.cpp:333,420,456; AO DoorFlame.cpp:324,388,427 | The flame is on while set. |
| moving_bomb | Start Moving Switch ID | Reads | AE MovingBomb.cpp:333; AO MovingBomb.cpp:372 | The bomb starts moving when set. |
| security_door | Switch ID | Writes | AE SecurityDoor.cpp:286; AO SecurityDoor.cpp:251 | Set to 1 when Abe says the right password. |
| crawling_slig | Panic Switch ID | Reads | AE CrawlingSlig.cpp:680 | The crawling Slig panics when set. |
| slig_get_pants | Slig Spawner Switch ID | Unused | AE SligGetPantsAndWings.cpp (no use) | Ignored by the object. |
| slig_get_wings | Spawner Switch ID | Unused | AE SligGetPantsAndWings.cpp (no use) | Ignored by the object. |
| slig_get_wings | Launch Grenade Switch ID | Unused | AE SligGetPantsAndWings.cpp (no use) | Ignored by the object. |
| crawling_slig_button | Switch ID | Writes | AE CrawlingSligButton.cpp:94 | Pressed: does its Action on the switch. |
| glukkon | Help Switch ID | Writes | AE Glukkon.cpp:888,1371,1503,2150,2790,2945 | Set while it calls for help, cleared again. |
| glukkon | Spawner Switch ID | Both | AE Glukkon.cpp:1878 (Get), 2811 (Do_Operation false) | Spawns when set and clears it again (ids > 1). |
| glukkon | Death Switch ID | Writes | AE Glukkon.cpp:2798 | Set when it dies. |
| glukkon | Play Movie Switch ID | Reads | AE Glukkon.cpp:1603,1639,2795 | Plays its movie when set. |
| glukkon_switch | OK Switch ID | Writes | AE GlukkonSwitch.cpp:244 | Toggled when the Glukkon answers right. |
| glukkon_switch | Fail Switch ID | Writes | AE GlukkonSwitch.cpp:269 | Set when it answers wrong. |
| gas_countdown | Start Timer Switch ID | Reads | lib GameObjects/GasCountDown.cpp:100 | The countdown starts when set. AO uses a fixed id 70 (GasCountDown.cpp:22). |
| gas_countdown | (AE) Stop Timer Switch ID | Reads | lib GameObjects/GasCountDown.cpp:100,114 | The countdown stops when set. |
| falling_item | Switch ID | Both | AE FallingItem.cpp:196 (Get), 347 (Do_Operation false); AO FallingItem.cpp:134, 271 | Falls when set; clears the id after use when "Reset Switch ID After Use" is on. |
| security_claw | Alarm Switch ID | Writes | AO SecurityClaw.cpp:332 -> lib GameObjects/Alarm.cpp:218 | Handed to the Alarm it creates. |
| electric_wall | Switch ID | Reads | lib GameObjects/ElectricWall.cpp:65,97 | The wall is on or off by the switch compared with its Start State. |
| foot_switch | Switch ID | Writes | AE FootSwitch.cpp:112; AO FootSwitch.cpp:50,72 | Stepped on: does its Action on the switch (AO also clears it at start). |
| zzz_spawner | Switch ID | Reads | lib GameObjects/ZzzSpawner.cpp:51 | Spawns Zzz while NOT set. |
| slog_spawner | Spawner Switch ID | Reads | AE SlogSpawner.cpp:51; AO SlogSpawner.cpp:51 | Spawns when set. |
| scrab_spawner | Spawner Switch ID | Both | AE ScrabSpawner.cpp:114 (false), :121 (Get) | Spawns when set and clears it again. |
| paramite | Surprise Web Switch ID | Reads | AE Paramite.cpp:1931,2886; AO Paramite.cpp:1402,1421 | Drops its web when set. |
| tortured_mudokon | Kill Switch ID | Reads | AE TorturedMudokon.cpp:125 | Dies when set. |
| tortured_mudokon | Release Switch ID | Reads | AE TorturedMudokon.cpp:210 | Is released when set. |
| bellsong_stone | Switch ID | Writes | AO Abe.cpp:7614 | Set true when Abe finishes the bellsong. |
| light_effect | Switch ID | Reads | AO DoorLight.cpp:36,44,124 | The light is lit while set. |
| bell_hammer | Switch ID | Both | AO BellHammer.cpp:80 (Get), 92 (Set 0) | Rings when set and clears it. |
| meat_saw | Switch ID | Reads | AO MeatSaw.cpp:23,99,105,115 | Runs by the switch (id 0 = always). |
| meat_saw | Switch Min Time Off | NotAnId | AO MeatSaw.cpp | A time, not an id. |
| meat_saw | Switch Max Time Off | NotAnId | AO MeatSaw.cpp | A time, not an id. |
| meat_saw | Switch Speed | NotAnId | AO MeatSaw.cpp | A speed, not an id. |
| chime_lock | Solve Switch ID | Both | AO ChimeLock.cpp:125 (Get), 410 (Do_Operation true) | Set when the lock is solved; read at start to see it is already solved. |
| chime_lock | Password Switch ID | Reads | AO ChimeLock.cpp:123 | The lock only works when this is set. |
| flint_lock_fire | Switch ID | Reads | AO FlintLockFire.cpp:150,184 | Fires while set. |
| lift_mudokon | Lift Switch ID | NotAnId | AO Mudokon.cpp:3012 | Not a switch: compared with a Lift Point ID. |
| rolling_ball | Release Switch ID | Reads | AE RollingBall.cpp:104,163; AO RollingBall.cpp:106,233 | The ball is released when set. |
| rolling_ball_stopper | Stopper Switch ID | Both | lib GameObjects/RollingBallStopper.cpp:66 (Set 0), :126 (Get) | Lets the ball through when set; cleared at start. |
| rolling_ball_stopper | Ball Switch ID | Writes | lib GameObjects/RollingBallStopper.cpp:65,116,146 | Set to 1 when the ball is stopped/released; cleared at start. |
| bee_nest | Switch ID | Both | AO BeeNest.cpp:61 (Get), 87 (Set 0) | The bees come when set; cleared again. |

## Ids the game uses itself

Not an error when an id has readers but no writer in the path:

| Id | What | Source |
| --- | --- | --- |
| 0 | always off: SwitchStates_Get(0) is 0 and Do_Operation ignores ids below 2 | lib SwitchStates.cpp:27-35,60 |
| 1 | always on: SwitchStates_Get(1) is 1; used as "none/unused" by doors, hub ids, multi switch inputs | lib SwitchStates.cpp:32-35; AE Door.cpp:119; MultiSwitchController.cpp:72 |
| 100 | AE Brewery ender: the work wheel / game ender controller | AE WorkWheel.cpp:151; GameEnderController.cpp:69 |
| 120 | AO Slig: read by the Slig (set by a path object of the original data) | AO Slig.cpp:4141 |
| 236 | AO one shot id setter: marks that it has run | AO OneShotSwitchIdSetter.cpp:25 |
| 70 | AO gas countdown: the stop id for AO | lib GameObjects/GasCountDown.cpp:22 |
| 250 | AE Door ids 30002 and friends: set by the game for ender doors (visited levels) | lib GameObjects/Door.cpp:245 |
| 251 | same | lib GameObjects/Door.cpp:251 |
| 253 | same | lib GameObjects/Door.cpp:255 |
| 254 | same (visited Barracks) | lib GameObjects/Door.cpp:223 |
| 255 | same (visited Bonewerkz) | lib GameObjects/Door.cpp:218 |

## What is unclear

* **Counters**: `Path_Slurg` "Switch ID (increment by 1 on death)" is added to (`SwitchStates_Add`), not set: a link from it shows a count, and readers of that id read "any slurg died" (value > 0).
* **Ids 0 and 1** mean "none" in most fields (Door: `AE Door.cpp:119`; MultiSwitchController inputs `:72`; Glukkon spawner `> 1`; Slurg `> 1`; ExplosionSet `> 0`). The editor treats both as no id.
* **Modes**: AE and AO objects of one TLV type differ in places (the AE `Path_Mudokon` angry id is AE only; the AO MusicTrigger id is AO only, AE LCD toggle id is AE only). The table gives the union; the Source column names the game.
* **EnemyStopper** has no object: the enemies read it from the TLV (about 15 call sites; the table names the main ones).
* **Hand/Movie stone** Trigger Switch ID: both stones set it when Abe uses them (`Abe.cpp:6019-6041`); `mHandStoneCams[1] = mTriggerSwitchId` for the movie stone is marked `TODO: Never used?` in the code.
* **OneShotSwitchIdSetter** (AO) sets a list of ids (`mIdsToClear`, `AO OneShotSwitchIdSetter.cpp:23`) and id 236; its list is not a switch field the editor shows, so it has no role row and draws no links.
* **SlapLock** target tomb ids reach a `SlapLockWhirlWind` object that sets them when it lands (`SlapLockWhirlWind.cpp:20,141`): the write belongs to the whirlwind, so the role says what the lock's switch does at one remove.
* **Operation** (`reliveSwitchOp`: set true, set false, toggle, increment, decrement): given by an "Action" field on Lever, Invisible Switch, Pull Ring, Foot Switch and Crawling Slig Button; the other writers have a fixed one (Door: set true/false, Glukkon Death: set true, GlukkonSwitch OK: toggle, TimerTrigger outputs: toggle, SlapLock toggle: toggle).
* **Global (named) switches** are coming from another agent; a field will then hold a number or a name (`SwitchId` in the editor is a small value type for that).
