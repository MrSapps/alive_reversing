# Motion preview by composition

The rule: an object's motion may be previewed in the editor only when it is a pure function of its own TLV fields (plus, where relevant, a switch state and the path's static collision or track lines): no Abe, no other object, no camera, no randomness. Everything that depends on Abe or on other objects has no preview; "Play from here" is for that.

How: the motion is a small engine-free component (state + `Step()` once per game frame, built from the TLV's fields) in shared Qt-free code (`Source/relive_lib/`, in the editor glue like `LcdLayout` and `MeterLayout`). The game's object OWNS one and delegates its motion to it; it keeps everything that touches the world (damage, sounds, sparks, the switch it writes, the save state). The editor steps the same component and draws the result.

## The drill (the first, the proof of the pattern)

* `Source/relive_lib/DrillMotion.{hpp,cpp}`: the stroke out and back, where the drill is (16.16 fixed point as raw ints, the game's arithmetic), the pause between strokes, when a stroke starts (the pause is over, or its switch says so), turns and ends, which speed it uses (on speed, or the off speed after the switch), and the switch a toggling drill writes. `Step(frame, switchOn)` returns events (`mStartedStroke`, `mTurned`, `mParked` with the pause range, `mSetSwitch`).
* `AliveLibAE/Drill.cpp` owns a `DrillMotion`. Per frame it does what it always did, in the same order: the sound if it has none and `DamageTouchingObjects()` while on a stroke, then `Step`, then the stroke-start sound and picture, the turn sound, at the end the stop-sound, the end sound, the pause roll, the picture and the switch write, then the sparks. The save state maps one to one (`mOffTimer`, `mState`, `mXYOff` = the component's offset raw, the start state), the save format is unchanged.
* The random pause: the game rolls it between the TLV's minimum and maximum after the end-of-stroke sound (so the order the random numbers are used in is kept). The component says a pause starts and the owner calls `SetOffTimer()`. The editor takes the minimum or the maximum.
* Proof the game is unchanged (`Source/Tools/placement_baseline/drill_proof.py`, engine before the change (built from the previous commit, `build-ui/old_drill/relive`) against the engine after, the same AE data, invincible Abe, the switch turned on then off):
  * the whole world hashed every frame (`hash_log full`) over a camera of each of the 28 kinds of drill in the original levels (behaviour not interactable/toggle/use, direction down/right/left, starting on or off, starting at the bottom or not, the 0.2 speed hack, an off speed, half scale): the state and save parts of every object on every frame identical (the raw memory parts hold the binary's virtual table addresses, so two binaries differ there and they are left out), 28 of 28 cameras, 230 to 340 thousand hashed lines each; and 5 screenshots per camera, 0 differing pixels;
  * the restore check (`restore_check`, a quicksave restored in the middle of the run): passes on the mines, bonewerkz 11 and 13 cameras with a drill; on brewery 12 camera 2 it fails, and fails the same way in the engine before the change (the drill's current speed and "stroke at the off speed" are not part of its save state; a real bug of the original, not touched);
  * the existing replay tests (ctest `automation_restore`, `automation_determinism`, `bot_replay` and the others) pass.
* The editor: select a drill (AE) and the dock "Motion preview" shows: the period in frames and seconds (a stroke out and back, the pause, the whole cycle), a play/pause that moves the drill picture along its travel at 30 frames a second, a scrubber, a Switch on checkbox for a drill on a switch, and Shortest or Longest pause. The scene shows the travel, white tick marks every half second along one period (the spacing reads as the speed) and the drill at the frame shown. It updates at once when a property (speed, pause, direction, rectangle, behaviour) changes, by drag, property row, undo or redo. It is view state: nothing in the model changes and no undo step is made (`MotionPreviewPanel`, `MotionPreviewItem`, `DrillPreview`).
* One thing the editor's TLV has that the game's does not: its bottom right fields are the rectangle's size, so `DrillPreview::ParamsOf` makes the game's corner from them.

## A gap in the drill's save state (pre-existing, not changed)

`DrillSaveState` (`AliveLibAE/Drill.hpp`) saves the TLV id, `mOffTimer`, `mState`, `mXYOff` and the start state flags. Two members that the motion depends on are NOT saved: the current speed of the stroke (`mCurrentSpeed`, now `DrillMotion::mCurrentSpeedRaw`) and whether the stroke is at the off speed (`mSpeedChange`, now `DrillMotion::mSpeedChange`). A drill restored in the middle of a stroke is made again with the on speed and `mSpeedChange = false`. For a drill whose off speed differs from its on speed (TLV `off_speed` > 0, behaviour "toggle", driven by a switch), a stroke made at the off speed is carried on at the on speed after a quicksave is restored, and at its end the pause is rolled from the on pause range instead of the off one.

Where it shows: `restore_check` (a quicksave restored in the middle of a run, then compared with the world that was saved) on brewery path 12 camera 2 (drills with an off speed), the script `start brewery 12 2`, `switch 104 1`, `restore_check 300`, `switch 104 0`, `restore_check 300`. The second check fails, in the engine before the drill change and after it, in the same words:

```
[restore_check] brewery 12 2: restored world differs: Drill raw words: +712 1000000050000->5000000050000, +728 100010000->10000, ; now has 1 Drill raw (hash 64842); ...
[restore_check] brewery 12 2: 300 frames on it differs: rng differs; guid_counter differs; order differs; (first at 17: Spark 00000F2B vs Particle 000011E0; ...
```

(the raw words are the drill object's memory: the stroke's 16.16 speed 0x50000 became 0x10000, and the `mSpeedChange` word). The same check passes on mines 4/24, bonewerkz 11/10 and 13/14, whose drills have no off speed. The fix would be two more fields in `DrillSaveState` (the speed raw and the flag), written by `VGetSaveState` and read in `CreateFromSaveState` into `DrillMotion` (`Restore` would take them), with a save format version bump; left for the user to decide.

## Candidates by the same rule (not converted)

Each: what the component would hold, what stays in the object.

| Type | Component would hold | Stays in the object |
|---|---|---|
| Meat saw (AE/AO) | its stroke along its track and the blade's animation phase from the TLV's speed and switch | the damage to what it touches, the sound, sparks |
| Motion detector | the sweep of the laser (position by frame from its speed and start state, on/off by switch) | seeing Abe and setting off alarms, the flare it spawns |
| Slam door / trap door | the open and close timing on its switch: the door's position and state by frame | what is on it, damage, the sound |
| Moving bomb on its track | nothing pure: it is chasing Abe | all |
| Falling item (rock/rubble spawner) | the interval and the start frame of each fall from the TLV's fields and switch (its path along the fall is gravity: pure) | the random place in its area (random), hurting things, the sound |
| Timed mine | the countdown from its time field and the frame it was started | the blast, the damage |
| Lift | the speed along its rope between its stops (pure given the stops and a "called" state) | what rides it, the stop logic that depends on Abe |
| Gas / brew / LCD counters | already shared: `LcdLayout`, `MeterLayout` | the switches they read |
| AE status light | the blink (frame % 8) and the colour by its switch and linked switches | the position (a floor raycast at run time) |
| Door flame, electric wall (zapping interval) | the interval of the zap by frame | the damage, sounds |

Anything whose behaviour depends on Abe, on other objects, or on random numbers per frame (sligs, mudokons, paramites, fleeches, bats) gets no preview.
