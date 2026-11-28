# Placement rules for the unmodelled (TLV type, object class) entries

Read-only research, 2026-11-28, branch editor-work. Every rule below is what the code does at spawn, with file:line
(`Source/` relative). Every rule was run against the spawn dump (`build-editor/placement_baseline/final/*.tsv`, 11,109 object
lines) with the path json's TLV fields and collision lines. The scratch scripts are in
`build-editor/type_rules_scratch/` (`h.py` holds the helpers; `drill.py`, `fleech.py`, ... one per entry).

Classes: (a) pure function of this TLV and the static collision lines; (b) also needs other level data; (c) depends on runtime
state level data cannot give; (d) child made by another object.
Status: VERIFIED (n/n rows), PARTLY (k/n), NOT CHECKED.

## Summary

| Game | TLV type | Class | Instances | Class. | Status |
|---|---|---|---|---|---|
| AE | door | Door | 453 | b (+overlay id per path) | VERIFIED 451/451 (2 rows no TLV); 7 need overlay 108 |
| AE | drill | Drill | 181 | a (anim: c) | VERIFIED 181/181 position; anim 179/181 |
| AE | fleech | Fleech | 189 | a/b (closed trap door made earlier) | VERIFIED 189/189 |
| AE | trap_door | TrapDoor | 150 | a | VERIFIED 150/150 |
| AE | slig_bound_left | Slig | 90 | b | VERIFIED position 90/90; pick of candidate PARTLY |
| AE | slig_bound_right | Slig | 77 | b | VERIFIED position 77/77; pick of candidate PARTLY |
| AE | status_light | StatusLight | 319 | a/b (trap door) | VERIFIED 317/317 (2 rows no TLV) |
| AE | lift_point | LiftPoint | 94 | b (+c current camera) | VERIFIED 94/94 |
| AE | lift_point | Rope | 188 | d | VERIFIED 188/188 |
| AE | falling_item | FallingItem | 93 | c (current camera top) | VERIFIED 93/93 |
| AE | paramite_web_line | ParamiteWebLine | 25 | b + c (camera top) | VERIFIED 25/25 |
| AE | pull_ring_rope | PullRingRope | 45 | a | VERIFIED 45/45 |
| AE | pull_ring_rope | Rope | 45 | d | VERIFIED 45/45 |
| AE | security_door | SecurityDoor | 12 | a | VERIFIED 12/12 |
| AE | glukkon | Glukkon | 14 | a/b (trap door) | VERIFIED 14/14 (spawn-facing x shift unexercised) |
| AE | glukkon_switch | GlukkonSwitch | 32 | a | VERIFIED 32/32 |
| AE | motion_detector | MotionDetector | 20 | a | VERIFIED 20/20 |
| AE | motion_detector | MotionDetectorLaser | 20 | d | VERIFIED 20/20 |
| AE | greeter | MotionDetector | 21 | d | VERIFIED 21/21 |
| AE | greeter | MotionDetectorLaser | 21 | d | VERIFIED 21/21 |
| AE | boom_machine | BoomMachinePipe | 3 | d | VERIFIED 3/3 |
| AE | door_flame | FlameSparks | 60 | d | VERIFIED 60/60 |
| AE | moving_bomb | MovingBomb | 27 | b | VERIFIED 27/27 |
| AE | flying_slig | FlyingSlig | 37 | b | VERIFIED 37/37 |
| AE | dove | Dove | 9 | a (pixel perfect; random ones: c) | VERIFIED 9/9 (all pixel perfect) |
| AO | door | AO::Door | 137 | b (+c current camera for the snap) | VERIFIED 137/137 |
| AO | trap_door | TrapDoor | 29 | a | VERIFIED 29/29 |
| AO | slig_bound_left | AO::Slig | 58 | b + c (camera snap) | VERIFIED position 58/58; pick PARTLY |
| AO | slig_bound_right | AO::Slig | 33 | b + c (camera snap) | VERIFIED position 33/33; pick PARTLY |
| AO | lift_point | AO::LiftPoint | 38 | b + c | VERIFIED 38/38 |
| AO | lift_point | Rope | 76 | d | VERIFIED 76/76 |
| AO | pull_ring_rope | AO::PullRingRope | 8 | a | VERIFIED 8/8 |
| AO | pull_ring_rope | Rope | 8 | d | VERIFIED 8/8 |
| AO | security_door | AO::SecurityDoor | 3 | a | VERIFIED 3/3 |
| AO | motion_detector | AO::MotionDetector | 12 | a | VERIFIED 12/12 |
| AO | motion_detector | AO::MotionDetectorLaser | 12 | d | VERIFIED 12/12 |
| AO | boom_machine | BoomMachinePipe | 16 | d | VERIFIED 16/16 |
| AO | moving_bomb | AO::MovingBomb | 35 | b | VERIFIED 35/35 |
| AO | bat | AO::Bat | 51 | b | VERIFIED 51/51 |
| AO | meat_saw | AO::MeatSaw | 19 | a | VERIFIED 19/19 |
| AO | sling_mudokon | AO::SlingMudokon | 4 | b | VERIFIED 4/4 |
| AO | dove | Dove | 48 | c (random for 45) | VERIFIED 3/3 pixel perfect; PARTLY 45/45 in range |
| AO | ring_mudokon | AO::Mudokon | 11 | b/c (first update) | VERIFIED 11/11 |
| AO | mudokon | Particle | 3 | c, d | PARTLY (range only 3/3) |
| AO | main_menu_controller | AO::Menu | 3 | c (no placement) | VERIFIED (0,0) 3/3 |

45 entries, 2829 object rows. Classification counts (an entry with two letters counts for its first): a 15, b 15, c 4, d 11.
Status: PARTLY 6, VERIFIED 39 (an entry with both VERIFIED and PARTLY parts counts as PARTLY).


## Conventions used by every section

**Raycast, exactly.** `Collisions::Raycast` (`relive_lib/Collisions.cpp:161-262`) works in 24.8 fixed point: the endpoints are
`FP / 256`, the hit is the line with the smallest `t` (`t` is a 24.8 value cut by an integer division, 1/256 of the ray), and the
hit point is `start + diff * t / 256` (lines 252-259). So the hit's y is NOT the line's y at x: it is quantised in steps of
(ray length)/256 and cut towards the start. A 24 px ray gives y up to 0.09 above the line (e.g. a floor at 460 gives 459.9688),
a long ray (a door's) up to ~0.6. Lines also need to pass a bounding box test of the ray (lines 190-208). Any "hit y" below is
that function, not an interpolation: `h.rc()` in the scratch `h.py` is a line by line port, and with it the y's match to 1e-3.
Masks (`Collisions.hpp:120-137`): `kFgFloor` = floor + dynamic line (type 32), `kBgFloor` = background floor + type 36 (and
`1 << (type % 32)` makes 32 act as 0 and 36 as 4). So a floor ray also hits the dynamic lines of platforms (see below).

**Dynamic lines and creation order.** `TrapDoor` adds a floor line `(left,top)-(right,top)` (type 32, or 36 when half scale) in
`PlatformBase::AddDynamicCollision` (`relive_lib/GameObjects/PlatformBase.cpp:120-125`, `TrapDoor.cpp:199-203`) while it is closed
(an open door clears it, `TrapDoor.cpp:308-313`). An object whose spawn ray runs after the trap door's constructor stands on
it; one made before does not. Objects of one path are made in TLV order, which is the order of the TLV id (the id's low part
is the path offset): a trap door's line counts for an object iff the trap door's TLV id is lower (verified on Fleech and
StatusLight below; helper `trap_lines2`). The same holds for LiftPoint platforms (they move) and any other dynamic line.
This is classification (b) for the object, plus order.

**MapFollowMe.** AE: `BaseAliveGameObject::MapFollowMeAE(true)` (`relive_lib/GameObjects/BaseAliveGameObject.cpp:1094-1103`) sets
`x = SnapToXGrid_AE(scale, x)` unconditionally (the later branches only move the camera of a controlled object). AO:
`MapFollowMeAO(true)` (`BaseAliveGameObject.cpp:982-1004,1062-1067`): the snap happens ONLY if the object's level and path are
the map's current ones and `camLeft < x < camLeft + 1024` (strict) where `camLeft = camIdxX * 1024` of the CURRENT camera
(`BaseMap::GetCurrentCamCoords`, `BaseMap.cpp:254`); then `x = camLeft + SnapToXGrid_AO(scale, x - camLeft)`. Otherwise (object in
another camera than the current one) x stays raw. So in AO the snapped x depends on which camera is current when the object is made:
class (c) (well defined for "the level is entered at camera K": the dump's `camera` column; this check used it and matched).
The helper is `h.ao_follow`.

**VStackOnObjectsOfType.** (`relive_lib/GameObjects/BaseAnimatedWithPhysicsGameObject.cpp:337-370`) only sets `mXOffset`
(a render offset 0, 3, -3, 6, -6, 2, times scale in AE) from how many live objects of that type exist. It never moves `mXPos` or
`mYPos`; the dump positions do not include it. Anything baked from the dump must leave `mXOffset` out (runtime state: the number
of live objects of the type).

**TLVs missing from the path json.** 57 AE rows of the dump (mine 32, shadow_zone 10, lever 3, status_light 2, ...) name a TLV id
that is not in the converted `path.json`; those rows cannot be checked and are left out of every count below ("n/n" is over the
rows that have a TLV).

---

## AE `door` -> `Door` (451) and AO `door` -> `AO::Door` (137)

Both games build `relive_lib/GameObjects/Door.cpp` (the `AliveLibAE/Door.cpp` file is not in any CMake list: dead code; its
different variant must not be used). Position is `Door::SetDoorPosition` (`Door.cpp:261-360`), called from the constructor.

1. Scale from the TLV: full = 1.0 (Fg masks), half = 0.5 (Bg masks).
2. Ray from `(mid, top)` to `(mid, rayEndY)`, `mid = left + (right-left)/2` (`MidPointX`, `Door.cpp:266`), `top = TLV top` (`:289`).
   `rayEndY` = bottom of the CURRENT camera's world rect (`:269-282`): AE `camY*260 + 240` (`AliveLibAE/Map.cpp:103-109`),
   AO `camY*480 + 360 + 120` (`AliveLibAO/Map.cpp:284-292`, `+120` at `Door.cpp:281`). Mask `kFg/BgFloorCeilingOrWalls` (`:292-293`):
   floor, ceiling, both walls of the scale (plus the dynamic line type). The ray length matters for the quantised y (see Conventions),
   so the exact end is needed: it is `camY*gridHeight + 240` (AE) or `+480` (AO) of the camera that is current. This was checked with
   both the dump's start camera and the TLV's own camera: both give the same answer on every row (the floor is always hit well
   before the end, and the end only changes the quantisation, which is the same for the two cameras of one path row here).
3. AO only: on a miss the ray is repeated with the other scale's masks (`:296-307`). Never needed in the dump rows.
4. On a hit: AE `x = SnapToXGrid_AE(scale, int(hitX))` (`:316`); AO `x = camLeft + SnapToXGrid_AO(scale, int(hitX) - camLeft)` with
   `camLeft = camX*1024` of the current camera (`:320-321`; unconditional here: not the MapFollowMe rule). `y = hitY - 12*scale` (`:324`).
   On a miss the game aborts (`ALIVE_FATAL`, `:331`): no fallback.
5. `yAdjustHack` (`:335-352`): Barracks / Barracks_Ender and `mMap.mOverlayId != 108`: `+14*scale`; Bonewerkz / Bonewerkz_Ender: `+10*scale`.
   `mOverlayId` is the per-path overlay id of the level's Bly record (`AliveLibAE/Map.cpp:47,196`): static data per path, not in the path json.
6. `x += door_offset_x`, `y += door_offset_y` (the TLV, `:354-356`).
7. Facing: never flipped (dump: right in all 590 rows); scale column = the TLV's scale in every row (full 1.00, half 0.50); anim: Door_Themed_Open/Closed from `mCurrentState` (`Door.cpp:64-136`): the TLV's
   start state XOR `SwitchStates_Get(mSwitchId)` (switch id 1 is treated as 0, `:75`), FeeCo Depot switch special case
   (`HandleFeeCoDepotSwitches`), and an Abe that is entering/leaving this door forces it open (`:128-134`). The anim is state, not position.

Classification: (b): the TLV, the static lines, plus the path's overlay id (only the Barracks hack) and the TLV's camera (ray end,
which only quantises). With dynamic lines (trap doors) on the path a ray could stop on one; none did.

Check (`door.py`; ray end taken from the dump's start camera): AE 451/451 rows with a TLV (2 rows have none): 444 exact on x, y to
1e-3 with the Barracks hack; the other 7 exact only WITHOUT the Barracks hack: barracks paths 10 (2), 3 (1), 5 (4), and in every one
of those paths ALL doors lack the hack while all doors of barracks paths 1, 2, 4, 7, 9, 11, 13-16 have it, so those three paths are
overlay 108. AO 137/137 exact on x and y.
Status: VERIFIED AE 451/451 (given the per-path overlay flag, which the data does not contain: 3 paths found by this check,
barracks 3, 5, 10) and AO 137/137.
Open: the overlay id of a path must be added to the level data; the AE x only needs the grid snap (verified the same function).

---

## AE `drill` -> `Drill` (181)

`Drill::Drill` (`AliveLibAE/Drill.cpp:57-230`). The constructor never raycasts. With `D = bottom-top` for `down`, `right-left` otherwise,
and `xyoff = 0` if `start_position_bottom` else `D` (`:122-128,148-154,176-182`):
- `down` (`:106-130`): `x = left + 12`; `y = bottom - xyoff`; anim `Drill_Vertical_*`.
- `right` (`:132-156`): `x = left + 12 + xyoff`; `y = bottom`; anim `Drill_Horizontal_*`.
- `left` (`:158-184`): flip X; `x = right - 12 - xyoff`; `y = bottom`; anim `Drill_Horizontal_*`.
- Scale from the TLV (`:76-88`). Anim is the `*_On` variant iff `mToggleStartState_StartOn`, which is `SwitchStates_Get(switch_id) && !start_state_on` (`:67-74`).
Classification: (a) for x, y, scale, facing and the Off anim; the `On` anim (not position) is (c): it needs the switch state at spawn
(0 for a fresh level, so Off). The first update moves the drill (`mXYOff` is animated, `:275-330`), so a baked y is the start value only.
Check (`drill.py`): 179/181 on x, y, scale, facing, anim; the two others have exactly the same position, only the anim is `*_On`:
bonewerkz path 9 `{09081318-...}` and mudanchee_vault path 7 `{070411BC-...}` (switch id 1, start_state_on false): the switch was
already on when the dump was taken. Status: VERIFIED for position (181/181), 179/181 incl. anim (the two are the (c) case above).

---

## AE `fleech` -> `Fleech` (189)

`Fleech::Fleech` (`AliveLibAE/Fleech.cpp:77-155`), `Fleech::Init` (`:1507-1567`).
1. `x = left`, `y = top` (`:100-101`); scale from the TLV (`:105-112`).
2. `Init()` (called at `:115`, BEFORE the hanging branch): ray `(x, y)` to `(x, y+24)`, mask `kFgFloor`/`kBgFloor` by scale (`:1546-1554`);
   hit: `y = hitY`, miss: `y` stays at the top (`:1557`). Then `MapFollowMe(true)` (`:1560`) = AE snap of x.
3. Flip X iff facing left (`:117`).
4. If `hanging` (`:138-146`): `y -= (top - bottom)`, i.e. `y += (bottom - top)` of the TLV, applied AFTER the ray, to whatever y
   step 2 left. Motion SleepingWithTongue -> anim `Fleech_SleepingWithTongue`. Else if `asleep`: anim `Fleech_Sleeping`; else `Fleech_Idle`.
5. Dynamic line: an unhit y falls on a closed trap door's line if the door was made earlier (TLV id lower): see Conventions.
Classification: (b): the static lines + the trap door TLVs of the path (6 rows stand on one; 5 rows have a closed trap door below that was
made later and so is not stood on). Facing/anim are TLV fields.
Check (`fleech.py`): 189/189 exact (x, y to 1e-3, scale, facing, anim) with the trap-door-line-if-made-earlier rule; 62 hanging, 37 asleep, 90 awake.
Without the creation order rule 5 rows fail, without trap lines 6 fail. Status: VERIFIED 189/189.
Open: if a trap door starts open (`start_state == open` and switch 0) its line is cleared and does not count: handled (only `closed` ones used).

---

## AE `trap_door` -> `TrapDoor` (150) and AO `trap_door` -> `TrapDoor` (29)

`TrapDoor::TrapDoor` (`relive_lib/GameObjects/TrapDoor.cpp:147-243`), `PlatformBase::AddDynamicCollision` (`PlatformBase.cpp:85-133`).
1. Anim: Open iff `SwitchStates_Get(switch_id) == start_state` (`:177-185`; enum open = 0, closed = 1), so fresh (switch 0): open iff start_state == open.
2. `AddDynamicCollision`: `x = (left + right)/2` (`:118`); `y = top + FP_NoFractional(-boundMin.y_of_closed_anim_frame0 * scale)` (`:117`).
   The frame's boundMin.y is anim data: measured offsets `y - top`: AE 83 (full) and 41 (half) for every theme (Trap_Door and
   Trap_Door_Tribal); AO per anim set: R1_TrapDoor 81 (rupture_farms, rupture_farms_return, board_room), Lines_TrapDoor 23
   (paramonia, paramonia_temple_escape), Desert_TrapDoor 1 (scrabania_temple, _escape) (`TrapDoor.cpp:84-90` picks the anim by level;
   AO levels not in the AO table: default Lines).
3. Collision line: `(left,top)-(right,top)` type 32 (36 when half) (`PlatformBase.cpp:120-125`, `TrapDoor.cpp:199-203`). Removed when open (`Open()`).
4. Scale from the TLV (`:187-196`); flip X iff `direction == right` (`:211-214`), so the dump's facing is `left` for direction right.
5. Render offset `mTrapDoorXOffset = x_off`, applied only in `VRender` (`:245-249`), not to `mXPos`.
Classification: (a). The anim-frame constants (81/23/1, 83/41) come from the converted animation data, they are not in the path json.
Check (`trap2.py`): AE 150/150, AO 29/29 exact on x, y, scale, facing and the Open/Closed anim. Status: VERIFIED.

---

## AE `slig_bound_left` / `slig_bound_right` -> `Slig` (90 + 77) and AO the same -> `AO::Slig` (58 + 33)

Factory `SligBoundLeftAE` (`relive_lib/Factory.cpp:2209-2240`, `SligBoundRightAE` = same at `:2350`), AO `:1024-1060`. The bound makes
no object itself: for `camX_idx = -2..2` it scans the TLVs of the camera at that X offset from the current camera
(`Get_First_TLV_For_Offsetted_Camera`) for the first `slig` TLV with the same `slig_bound_id` that is not yet Destroyed, marks it
Created+Destroyed and constructs a `Slig` from THAT TLV (`:2230-2233`; AO `:1051-1053`). The Slig's position rule is the Slig rule:
1. `x = left`, `y = top` of the SLIG TLV (`AliveLibAE/Slig.cpp:357-358`; AO `AliveLibAO/Slig.cpp:244-245`).
2. Ray `(x,y)` to `(x,y+24)`, mask by scale (AE `Slig.cpp:391-400`, AO `:277-286` with `GetSpriteScale() != 0.5` meaning Fg); hit: `y = hitY` (motion Idle), miss: y = top (motion Falling).
3. `MapFollowMe(true)` (AE `:406`, AO `:292`): AE unconditional snap, AO the camera-conditional snap (Conventions).
Each bound makes one Slig and marks that Slig TLV Destroyed, so with n bounds and n Slig TLVs of one id every bound takes the next unused one. The dump has one row per bound TLV (167 AE, 91 AO).
Classification: (b) (the Slig TLV with the same bound id, the first non-destroyed in camera order -2..+2 then TLV order) and for AO also (c) the current camera (the conditional snap).
Several `slig` TLVs may share a bound id (rows with 2 candidates: AE 24, AO 7; with 3: AE 4, AO 3; with 4: AE 6). A simulation that gives each bound (in TLV id order) the first unused candidate scanning cameras -2..+2 of the dump's start camera reproduces 158 of 167 AE rows and 89 of 91 AO rows (`bound3.py`); the other 11 rows (e.g. barracks 1 `{01060B14-...}`, barracks 7 `{07060B4C-...}`, brewery 9 `{09091538-...}`, feeco_depot 11 and 13, AO rupture_farms_return 9 `{090D03D8-...}`, scrabania 7 `{07080A90-...}`) take another candidate: the order in which bounds of different cameras run was not reproduced.
Check (`bound.py`, `bound2.py`): AE 167/167 rows have a Slig TLV with that bound id whose Slig rule (snapped x, ray, scale, facing) gives
the dump's x, y; AO 91/91 with the camera-conditional snap using the dump's start camera. Status: VERIFIED (AE 167/167, AO 91/91) as
"position = Slig rule of a matching Slig TLV (same bound id)"; PARTLY for the pick of the candidate (158/167 AE, 89/91 AO).
Facing and scale: for all 167 AE and 91 AO rows some candidate Slig TLV has the dump's facing and scale (the Slig's own TLV fields), so they follow the Slig TLV as well. `anim` not checked.

---

## AE `status_light` -> `StatusLight` (319)

`StatusLight::StatusLight` (`AliveLibAE/StatusLight.cpp:20-90`).
1. `x = (left + right)/2` integer division (`:56`); if not `ignore_grid_snapping`: `x = SnapToXGrid_AE(scale, x)` (`:58-61`).
2. `y = (top + bottom)/2` (`:63`).
3. Ray `(x,y)` to `(x, y + 56*scale)`, mask Fg/Bg floor by scale (`:65-77`); if it hit AND not `ignore_grid_snapping`: `y = hitY - 56*scale` (`:79-83`); otherwise y stays the middle.
4. `VUpdate` re-sets x/y from the "untweaked" copy (`:121`): no movement. Anim is `Status_Light_Red` at spawn, not rendered.
Classification: (b) when it hits a dynamic line (a closed trap door made earlier); otherwise (a).
Check (`sl.py`): 317/317 rows with a TLV exact (x, y to 1e-3, scale, anim Red); 133 ignore-snap with no ray used, 63 with a hit, 3 snapped without a hit. 2 rows have no TLV in the json. Status: VERIFIED 317/317.
Open: note `buckets.txt`'s "offset by the link" explanation was wrong: the link fields do not matter, `ignore_grid_snapping` does.

---

## AE `lift_point` -> `LiftPoint` (94) + `Rope` (188, two per lift)

Factory `LiftPointAE` (`relive_lib/Factory.cpp:1745-1850`), `LiftPoint::LiftPoint` (`AliveLibAE/LiftPoint.cpp:98-222`).
1. If a live LiftPoint with the same `lift_point_id`, on this level and path, whose x lies in the TLV's left..right, exists: no object, the TLV is only reset (`Factory.cpp:1788-1803`). (c) at spawn of a second TLV of one lift.
2. Which TLV builds the lift: this TLV if `mTlvSpecificMeaning & 2` or (`== 0` and `is_start_point`) (`:1805`; meaning is 0 in fresh data); otherwise the first
   lift TLV found by scanning the cameras at Y offsets `0, +1, -1, +2, -2, +3, -3` from the CURRENT camera (same X) (`:1815-1844`, offset = `pointNumber/2 * (odd ? -1 : 1)`)
   with `|left - this.left| < 5`, the same `lift_point_id`, `is_start_point` and a meaning of 0 or &2; if none: this TLV (`:1849`). So a non start point TLV makes the lift at the start TLV's place (the dump's TLV rect then
   is not where the lift is: 35 of 94).
3. From the source TLV `S`: scale (`LiftPoint.cpp:77-87`); `AddDynamicCollision` (`PlatformBase.cpp:85-133`): `x = (S.left + S.right)/2`;
   `y = S.top + FP_NoFractional(-boundMin.y of frame 0 of the platform anim * scale)`: measured 66 (full) / 33 (half) for `LiftPlatform_Mines` (every level but the vaults), 34 for `LiftPlatform_Necrum` (necrum, mudomo_vault, mudanchee_vault and their enders) (`LiftPoint.cpp:60-90` chooses the anim by level).
   Floor line `(S.left, S.top)-(S.right, S.top)`, type 32 (36 half) (`PlatformBase.cpp:120-125`), with x offsets later shifted by the snap (`LiftPoint.cpp:140-148`).
4. `MapFollowMe(true)` (`:140`): `x = SnapToXGrid_AE(scale, x)`. y unchanged.
5. Ropes (`:176-197`), each a `Rope(left,top=0,bottom,scale)` whose `mXPos = left`, `mYPos` set after: `rope1.x = int(13*scale + x)`, `rope2.x = int(-10*scale + x)`;
   `v29 = FP_FromRaw(int(y*1.5*scale) % (ropeLength*65536))` (a tiny fraction < 0.06), `rope2.y = int(y + v29 + 25*scale + L)`, `rope1.y = int(y + v29 - 25*scale + L)`, `L = 15` (scale 1) or `7` (half) (`Rope.cpp:88-99`). The first `VUpdate` of the lift overwrites both y's (`LiftPoint.cpp:844-845`): they are state, not placement.
   Rope scale: the rope's sprite scale is the lift's, except half scale in AE which is 0.7 (`Rope.cpp:101-105`).
Classification: LiftPoint (b): the source TLV (its start-point twin of the same id up to 3 camera rows away from the current camera, so also (c) in the current camera) and the animation constant. Rope (d): from the lift as above. A baked y for the lift is the start (before the first update).
Check (`lift2.py`): LiftPoint 94/94 exact x,y (59 from their own TLV, 35 from the start TLV found by the scan); Ropes 188/188 exact (x, y, per lift both ropes). Status: VERIFIED both. The rule for which camera is current (rows -3..+3) used the dump's start camera: with all 94 matching.
Open: the anim constants 66/33/34 are frame data, not in the json; the half scale (33) occurs in 3 rows.

## AO `lift_point` -> `AO::LiftPoint` (38) + `Rope` (76)

Factory `LiftPointAO` (`Factory.cpp:231-340`), `AO::LiftPoint::LiftPoint` (`AliveLibAO/LiftPoint.cpp:113-222`). Same as AE with these differences:
1. The existing-lift test has no `lift_point_id` condition (`Factory.cpp:286-296`); the scan accepts any lift TLV within 5 x with meaning flags (`&2`, or `0` and `is_start_point`) (`:317-330`), no id check.
2. `y = S.top + dy`, dy by platform anim (level): RuptureFarms 13 (rupture_farms, board_room, rupture_farms_return), Lines 4 (monsaic_lines), Forest 1 (paramonia, paramonia_temple, _escape), Desert -2 (scrabania), Desert2 -2 (scrabania_temple, _escape) (`LiftPoint.cpp:32-48`).
3. `MapFollowMe(true)` is AO's (`:154`): snap only when the lift is in the current camera's X range: `x = camLeft + SnapToXGrid_AO(x - camLeft)`, else x raw (Conventions).
4. Rope x: `rope1.x = int(13*scale + off1 + x)`, `rope2.x = int(-10*scale + off2 + x)`, with `(off2, off1) = (2, 1)` for the desert levels (scrabania, scrabania_temple, scrabania_temple_escape) else 0 (`LiftPoint.cpp:50-66,190-201`); y as in AE.
Classification: LiftPoint (b)+(c): source TLV, and the current camera for the snap. Rope (d).
Check (`lift3.py`): LiftPoint 38/38 exact, Rope 76/76 exact, with the dump's start camera for the snap. Status: VERIFIED.

---

## AE `falling_item` -> `FallingItem` (93)

`FallingItem::FallingItem(Path_FallingItem*)` (`AliveLibAE/FallingItem.cpp:59-109`).
1. `x = left`, `y = top` (`:92-93`).
2. `if (y > gScreenManager->CamYPos()) y = CamYPos` (`:95-98`): the item is never made below the top of the screen. `CamYPos()` is the screen's top
   (`ScreenManager.hpp:38`). With the camera at cell row `cy` this is `cy * 260` (fits all 93 rows). So: `y = min(top, camY*260)`.
3. Scale from the TLV (`:79-90`); `mStartYPos = y` (`:100`). No raycast, no grid snap, no facing flip (dump: right).
4. The item then falls from y; the shadow is made (`CreateShadow`).
Classification: (c): depends on the camera that is current when it is made (`y` = camera top for a TLV inside the current camera, which is 60 of 93 rows, = TLV top when the camera is below the TLV). Well-defined for a fresh level entered at camera K: `min(top, cy*260)`; a baked "authored" position would be the TLV top (x = left, y = top) and the camera clamp is a runtime step.
Check (`fall.py`): 93/93 on x = left, y = min(top, camY*260) with the dump's start camera, scale 1.00/0.50 from the TLV. Status: VERIFIED 93/93 (the camera cell height 260 is what fits; the screen manager's real value was not read, it is the AE grid height `PathData`).
Open: AO has no `FallingItem` entry in the unmodelled list (AO's rule not read).

---

## AE `paramite_web_line` -> `ParamiteWebLine` (25)

`ParamiteWebLine::ParamiteWebLine` (`AliveLibAE/ParamiteWebLine.cpp:31-130`).
1. `x = left`, `y = top` (`:54-55`). Scale (`:36-52`): full = sprite scale 1 (Fg), half = sprite scale 0.7 (Bg) (the dump's scale column: 1.00 / 0.70).
2. Ray `(x,y)` to `(x+20, y+20)` against type 8 lines only (`trackline`) (`:57-66`). On a hit: `x = line.x1` (first end of the hit line, `:67`); `top = max(line.y1, camTop)`; `bottom = min(line.y2, camTop + 240)` with `camTop = gScreenManager->CamYPos()` (`:68-85`); `y = bottom` (`:88`).
   On a miss the object is killed (`SetDead(true)`, `:91`) and the position stays `(left, top)`.
3. Segment count etc. are not position.
Classification: (b) (the track line of the path) + (c) (the current camera's top: it clamps the line's ends to the screen).
Check (`web.py`): 25/25 exact on x, y with `camTop = camY*260` of the dump's start camera (all 25 are hits). Status: VERIFIED 25/25.
Open: the miss branch (dead object, y = top) does not occur in the dump.

---

## AE `pull_ring_rope` -> `PullRingRope` (45) + `Rope` (45); AO the same -> `AO::PullRingRope` (8) + `Rope` (8)

AE `PullRingRope::PullRingRope` (`AliveLibAE/PullRingRope.cpp:46-97`):
1. `x = (left + right)/2`, `y = top + 24` (`:54-55`); `y += rope_length` (TLV field) (`:62`); scale from the TLV (`:64-76`); `x = SnapToXGrid_AE(scale, x)` (`:78`).
2. Rope child (`:84-93`): `Rope(left = int(x + 2), top = int(y) - rope_length, bottom = int(y), scale)`; then `rope.y = FP_NoFractional(y - 16*scale)` (`:92`), `rope.x = int(x+2)`. The rope's scale: 1.0, or 0.7 for half in AE (`Rope.cpp:101-105`).
AO `AO::PullRingRope::PullRingRope` (`AliveLibAO/PullRingRope.cpp:44-98`): `x = left + 12`, `y = top + 24 + rope_length` (`:79-80,92`), no snap; the anim and `lvl_x_off` by level: rupture_farms/board_room/rupture_farms_return -2, desert (scrabania) +2, else 0 (`:46-70`);
rope: `Rope(left = int(x + lvl_x_off + 1), top = int(y) - rope_length, bottom = int(y + mYOffset))` with `mYOffset = 5` in AO (`BaseAnimatedWithPhysicsGameObject.cpp:135-139`), so `rope.x = int(x+off+1)`, `rope.y = int(y + 5)` (Rope's ctor sets `mYPos = bottom`, `Rope.cpp:96`).
Classification: PullRingRope (a). Rope (d) child of the ring: from the ring as above (needs `rope_length`, which is in the ring's TLV).
Check (`pull.py`): AE ring 45/45 and rope 45/45 exact (x, y, rope scale 0.7 for the 4 half ones); AO ring 8/8 and rope 8/8 exact. Status: VERIFIED.
Open: AE's `rope.y` is `y - 16*scale` floored to an integer; it only matters at spawn (the pulling code rewrites it, `:238`).

---

## AE `security_door` -> `SecurityDoor` (12) and AO `security_door` -> `AO::SecurityDoor` (3)

AE `SecurityDoor::SecurityDoor` (`AliveLibAE/SecurityDoor.cpp:22-82`): `x = TLV.xpos`, `y = TLV.ypos` (the TLV's own position fields, not the rectangle) (`:56-57`);
if `x <= 0` then `x = (left + right)/2` and if `y <= 0` then `y = (top + bottom)/2` (`:59-67`). Scale from the TLV (`:38-47`); no raycast, no snap. AO (`AliveLibAO/SecurityDoor.cpp:72-73`): `x = xpos`, `y = ypos` with no fallback. Not rendered at spawn (`SetRender(false)`).
Classification: (a). Check: AE 12/12, AO 3/3 exact (x, y, scale 1.00). Status: VERIFIED. (The `xpos`/`ypos` fields are positive in every row, the fallback branch is unexercised.)

---

## AE `glukkon` -> `Glukkon` (14)

`Glukkon::Glukkon` (`AliveLibAE/Glukkon.cpp:284-328`) calls `Init()` (`:1947-2038`).
1. `x = (left + right)/2`, `y = top` (`:1955-1956`). Anim `Glukkon_<Type>_Idle` by `glukkon_type` (normal/aslik/dripik/phleg) (`:296-323`).
2. Flip X iff `facing == left` (`:1958-1961`). If `spawn_switch_id != 0`: `spawn_type == facing_left`: `x -= 25` (a grid size of the sprite scale at that moment, which is still 1 because the scale is set after, `:1967`) and no flip; `facing_right`: `x += 25`, flip (`:1963-1974`); and the Glukkon is not drawable with type `eNone` until its switch fires (the object still exists).
3. Scale (`:1989-2000`).
4. Ray `(x,y)` to `(x, y+79)`, mask Fg/Bg floor (`:2002-2016`); hit: `y = hitY`, miss: y = top. No MapFollowMe.
Classification: (a), with (b) when a closed trap door made earlier is under it (`trap_lines2`; none was needed in the dump). The switch/spawn state is (c) but does not change the position except the `facing_left/right` x shift.
Check (`fleech.py`-style, in the notes above): 14/14 exact (x, y to 1e-3, scale, facing, anim `Glukkon_*_Idle`). Status: VERIFIED 14/14. NOT exercised: `spawn_type facing_left/facing_right` with a `spawn_switch_id` (no dump row has it; the dump's spawn types are only regular_spawn and full_spawn_effects).

## AE `glukkon_switch` -> `GlukkonSwitch` (32)

`GlukkonSwitch::GlukkonSwitch` (`AliveLibAE/GlukkonSwitch.cpp:23-80`): `x = TLV.xpos`, `y = TLV.ypos`; if `<= 0` the middle of the rectangle (`:54-65`); scale from the TLV (`:36-45`); anim `Security_Door_Idle`, not rendered. Same shape as SecurityDoor.
Classification (a). Check: 32/32 exact (x, y, scale). Status: VERIFIED.

---

## AE `motion_detector` -> `MotionDetector` (20) + `MotionDetectorLaser` (20); AO -> `AO::MotionDetector` (12) + `AO::MotionDetectorLaser` (12)

AE `MotionDetector::MotionDetector` with no owner (`AliveLibAE/MotionDetector.cpp:55-123`):
1. Scale from the TLV (`:62-67`). Flare position: if `device_x != 0`: `(device_x, device_y)`, else `(left, top)` (`:74-83`).
2. The laser (a separate object, `MotionDetectorLaser(xpos, ypos, scale)`, `:22-33`) is made at: `initial_move_direction == left`: `(right, bottom)`; `== right`: `(left, bottom)` (`:88-97`). Same scale. (d): the laser is a child, placed from the TLV rectangle.
3. No raycast, no snap. The sweep (`mTopLeftX..mBottomRightX`) is stored from the TLV; the first update moves the flare along it.
AO `AO::MotionDetector::MotionDetector` (`AliveLibAO/MotionDetector.cpp:26-110`): flare `(device_x, device_y)` with no `device_x == 0` fallback (`:58-59`); laser: direction right `(left, bottom)` (`:77-78`), left `(right, bottom)` (`:97-98`); scale from the TLV.
Classification (a) for both (the laser (d)). Check: AE flare 20/20, laser 20/20; AO flare 12/12, laser 12/12 (x, y, scale exact). Status: VERIFIED.
Open: the first update moves the flare along its track (its x changes), so the baked value is the start state.

## AE `greeter` -> `MotionDetector` (21) and `MotionDetectorLaser` (21)

`Greeter::Greeter` (`AliveLibAE/Greeter.cpp:36-135`): the greeter's own position (x = middle, y = ray 24 down from top; `:76-92`; verified by the earlier tool) and then `MotionDetector(nullptr, {}, this, ...)` (`:94`).
The owner branch (`MotionDetector.cpp:125-147`): scale = the greeter's; flare `(g.x, g.y - 20*scale)` (`:133-134`); laser `(g.x, g.y)` (`:139`) (a child of the child).
Classification (d). Check: 21/21 flares and 21/21 lasers exact against the dump's Greeter row of the same TLV (x, y, scale). Status: VERIFIED.

---

## AE `boom_machine` -> `BoomMachinePipe` (3) and AO (16)

`BoomMachine::BoomMachine` (`relive_lib/GameObjects/BoomMachine.cpp:25-70`, shared by both games): machine `x = left + ScaleToGridSize(scale)/2` (12.5 full, 6.5 half), `y = top` (`:43-44`). Pipe (`BoomMachinePipe(x, y, scale, grenades)`, ctor `BoomMachinePipe.cpp:12-24`)
at `x = machine.x + (pipe_side == left ? -1 : +1) * 30 * scale`, `y = machine.y - 30 * scale` (`:49-55`), flipped iff `pipe_side == left` (`:61`). (Skipped when the object is made from a save.)
Classification (d) (pure function of the same TLV). Check: AE 3/3, AO 16/16 pipes exact on x, y, scale, facing (and the machines 3/3 AE with a TLV, 16/16 AO). Status: VERIFIED.

## AE `door_flame` -> `FlameSparks` (60)

`DoorFlame::DoorFlame` (`AliveLibAE/DoorFlame.cpp:309-351`): flame `x = left + 12*scale`, `y = top + 15*scale` (`:330-331`; 60/60 exact, also checked); then `FlameSparks(flame.x, flame.y)` (`:346`) whose ctor sets `mXPos/mYPos` to those and sprite scale 0.3 always (`:117-150`; the dump shows 0.30).
Classification (d). Check: 60/60 sparks at the DoorFlame's x, y with scale 0.30. Status: VERIFIED. (The sparks animate around the start point afterwards.)

---

## AE `moving_bomb` -> `MovingBomb` (27); AO `moving_bomb` -> `AO::MovingBomb` (35)

AE `MovingBomb::MovingBomb` (`AliveLibAE/MovingBomb.cpp:45-107`), AO `AliveLibAO/MovingBomb.cpp:61-95` (same):
1. `x = left`, `y = top` (`:72-73`); scale from the TLV.
2. Ray `(x,y)` to `(x+24, y+24)` against track lines only (type 8) (`:90-100`). On a hit BOTH coordinates become the hit point: `x = hitX`, `y = hitY` (`:102-103`): a point on the line (quantised, e.g. `5421.96875, 319.96875`), not its endpoint. On a miss: left, top.
Classification (b): the path's track lines. Check: 27/27 AE and 35/35 AO exact (x and y to 1e-3 using the exact raycast; all rows hit). Status: VERIFIED. Facing right in the dump.

## AE `flying_slig` -> `FlyingSlig` (37)

`FlyingSlig::FlyingSlig` (`AliveLibAE/FlyingSlig.cpp:203-222`): `x = (left+right)/2`, `y = top` (`:204-205`); ray from `(left, top)` to `(right, bottom)` (the TLV diagonal) against track lines only (`:207-218`); if it hits a line: `x = line.x1`, `y = line.y1`, the line's FIRST end point (`:221-222`) (not the hit point), `sub_4348A0` only sets the line state. Miss: x = middle, y = top. Flip X iff facing left (`:185`); scale from the TLV (`:187-199`).
Classification (b) (track lines). Check: 37/37 exact (x, y, scale, facing). Status: VERIFIED. All 37 rows hit a line; the miss branch is unexercised.

## AO `bat` -> `AO::Bat` (51)

`Bat::Bat` (`AliveLibAO/Bat.cpp:27-77`): diagonal ray `(left,top)-(right,bottom)` against track lines (`:42-52`); on a hit `x = line.x1`, `y = line.y1` (first end point, `:56-57`); on a miss `x`, `y` are never set (0, 0). Scale from the TLV (`:63-75`).
Classification (b). Check: 51/51 exact, all hits. Status: VERIFIED.

## AO `meat_saw` -> `AO::MeatSaw` (19)

`MeatSaw::MeatSaw` (`AliveLibAO/MeatSaw.cpp:41-155`): `x = left + 8` (`:66`), `y = top - y_travel_distance` (`:67,135`). Scale from the TLV. `start_at_bottom` only changes the render offset (`mRenderYOffset`, `:138-142`), not `mYPos`.
Classification (a). Check: 19/19 exact. Status: VERIFIED.

## AO `sling_mudokon` -> `AO::SlingMudokon` (4)

`SlingMudokon::SlingMudokon` (`AliveLibAO/SlingMudokon.cpp:46-111`): ray from `(left,top)` to `(right,bottom)` (the TLV diagonal), mask chosen by `GetSpriteScale() != 0.5 ? Fg : Bg` floor (`:69-78`) at a time when the sprite scale is still the default 1 (the TLV's scale is set after, `:84-93`), so it is always the FOREGROUND floor. Hit: `x = hitX`, `y = hitY` (a point on the diagonal, `:80-81`). Miss: stays (0, 0).
Classification (b). Check: 4/4 exact (hit points like `5421.9688, 319.9688`). Status: VERIFIED. (A half-scale TLV would still use the Fg mask; none in the dump.)

---

## AE `dove` -> `Dove` (9); AO `dove` -> `Dove` (48)

Not in the constructor: `Factory::DoveAE` (`relive_lib/Factory.cpp:1865-1890`) / `DoveAO` (`:354-390`) make `dove_count` doves from the one TLV. Each: scale 0.5 or 1 from the TLV (the `Dove` ctor, `GameObjects/Dove.cpp:54-100`).
1. `pixel_perfect`: `x = left`, `y = top + 10` (every dove of the TLV the same).
2. else: `x = left + width * Math_NextRandom() / 256`, `y = top + 10 + height * Math_NextRandom() / 256` (integer arithmetic).
3. Facing: flip iff `mVelX < 0` with `mVelX = Math_NextRandom()/12 - 11` (random); frame = `Math_NextRandom() % 8` (`Dove.cpp:82-86`).
Classification: pixel perfect (a); otherwise (c): `Math_NextRandom` is the game's table-driven RNG with a global index: not level data. Position is a pure function of the RNG index at that moment, in range `[left, left + width*255/256] x [top+10, top+10+height*255/256]`; facing is random too.
Check (`dove` inline): AE 9/9 (all pixel perfect: exact); AO 48/48 (3 pixel perfect exact; 45 random ones all inside the range, integer x and y, scale from the TLV). The exact random values were not reproduced. Status: VERIFIED for pixel perfect (12 rows), PARTLY for random (45/45 in range, values not derived). Note the AO class name in the dump is `Dove` (no `AO::`).

---

## AO `ring_mudokon` -> `AO::Mudokon` (11)

`Mudokon::Mudokon` (`AliveLibAO/Mudokon.cpp:141-357`), ring Mudokon branch (`:207-240`):
1. Facing: flip X iff `facing == left` (`:213`); scale from the TLV (`:284-296`); `mSnapToGrid = false` (`:235`), brain 2, so no grid snap (`MapFollowMe` is only called for brains 8/9, `:326-331`).
2. Ray `(left,top)` to `(right,bottom)` (the TLV diagonal), mask floor + walls of the scale (`:299-307`); hit: `y = hitY` (the hit point of the diagonal, not at x); x does not depend on it. `x = (left+right)/2` (`:309`). A hit on a dynamic line (`type 32/36`) additionally runs `CheckPlatformCollision` (`:311-321`, only sets the platform). Miss: y stays 0.
3. `action == set_true` ("pull switch", `field_188 == 6`): `x += 8` (`:345`).
4. `VUpdate()` is run once at the end of the constructor (`:353`); the dump's position is after it (idle: no movement in the rows).
Classification (b) (+ (c) for a dynamic line it might hit). Check (`ring` inline): 11/11 exact (x, y to 1e-3, scale, facing). Status: VERIFIED.
Open: the first update could move another brain; for ring Mudokons it did not.

## AO `mudokon` -> `Particle` (3)

Not placed: a `ChantOrb_Particle` made by a `sit_chant` Mudokon (crouch chant) in its first `VUpdate` (`AliveLibAO/Mudokon.cpp:2505-2522`, `New_TintChant_Particle`, `Particle.cpp:176-179`) at `(mud.x + scale*(30*rand/256 - 10), mud.y - scale*(20*rand/256 + 10))`, scale = the Mudokon's. Random (RNG index): class (c) / (d) (child of the Mudokon, random offset).
Check: offsets from the Mudokon (+3, -5.5), (+3, -10), (+9.5, -5.5) at scale 0.5: all within `x in [-5, 9.5]`, `y in [-14.5, -5]`. Status: PARTLY (range only, 3/3 inside). Should not be baked: it is a particle.

## AO `main_menu_controller` -> `AO::Menu` (3)

`Menu::Menu(Path_TLV* /*pTlv*/ ...)` (`AliveLibAO/MainMenu.cpp:371-`): the TLV is not used, `mXPos`/`mYPos` are never set in the constructor: position (0, 0), scale 1, right (all 3 rows). The anim (`MenuDoor`, `MenuAbeSpeak_Idle`) follows the menu page (state). Classification (c) (no placement; the menu is driven by the camera/page). Status: VERIFIED as "(0,0)" (3/3 rows, constant); the anim by page not derived.

---

## Things that make a baked position differ from the game (all entries)

1. **The first update.** Several objects run `VUpdate` before the dump's "constructed" position is taken or move at once: AO `Mudokon` calls `VUpdate()` at the end of its constructor (`AliveLibAO/Mudokon.cpp:353`); `MotionDetector` flares sweep; `Drill` and `LiftPoint` move later (the rope y's are rewritten on the lift's first update, `LiftPoint.cpp:844-845`); `FallingItem` falls from `mStartYPos`. Baked values here are the constructed ones.
2. **Current camera at spawn.** AE: `FallingItem` (y = min(top, camY*260)), `ParamiteWebLine` (line clamped to camTop..camTop+240), the camera cell of the `Door` ray end (only quantises y). AO: the conditional `MapFollowMeAO` snap (x snapped only when the object's x is in `(camLeft, camLeft+1024)` of the current camera), the `Door` snap (`cam.x` of the current camera), `LiftPoint`'s snap, the Slig bound's Slig. All checks used the dump's start camera. A level author that bakes these needs the camera the player enters at; for AO an object made from a neighbouring camera's TLV is not snapped at all (x raw).
3. **Creation order within a path (dynamic lines).** A floor ray also hits type 32/36 lines, which closed `TrapDoor`s (and `LiftPoint` platforms) add in their constructors. Objects whose TLV id is lower than the trap door's do not see it (proved on Fleech 189/189, Glukkon, StatusLight). So a baked y for an object standing on a trap door is its "closed door line" y, and an object placed before the door in TLV order is baked on the static floor under it.
4. **Switch state at spawn.** `Drill` (`*_On` anim), `TrapDoor` (Open/Closed anim, and thereby the line), `Door` (open/closed anim) read `SwitchStates_Get`; a fresh level has all switches 0, the dump was sometimes taken with one set (Drill: 2 rows).
5. **Random.** `Dove` (not pixel perfect: x, y, facing, frame), the AO chant `Particle` use `Math_NextRandom`, a global table index.
6. **Render offsets.** `VStackOnObjectsOfType` sets `mXOffset` (0, 3, -3, 6, -6, 2 times scale) from the number of live objects of the type; it is not in `mXPos` and not in the dump; `TrapDoor::mTrapDoorXOffset` (`x_off`) is added only at render.
7. **Per-path overlay id.** AE `Door`: barracks paths 3, 5, 10 have `mOverlayId == 108` (found by the check, not in the path json): no +14*scale hack there.
8. **AE vs AO.** `Door` (AO has the other-scale retry and the camera snap), `MotionDetector` (AE: `device_x == 0` falls back to the rectangle's top left; AO never), `SecurityDoor` (AE: fallback to the middle when `xpos`/`ypos` <= 0; AO none), `LiftPoint` (AE needs the same `lift_point_id` for the start TLV, AO does not; AO rope x offsets in the desert), `PullRingRope` (AE x = middle snapped, AO x = left + 12 unsnapped, AO rope `y + 5`), `Dove` identical code, `MovingBomb` identical.
9. **Dead code.** `AliveLibAE/Door.cpp` is not in the build (the compiled one is `relive_lib/GameObjects/Door.cpp`); its fallback "couldn't glue to the floor" is not what the game does (the compiled one aborts on a miss).

---

## Not verified / unresolved

- **Slig bound -> which Slig TLV** (AE 158/167, AO 89/91 reproduced by "next unused candidate, cameras -2..+2"): the position rule itself is verified on every row (some candidate gives the dump's x, y), the order in which bounds of several cameras consume candidates is not. 11 rows take another candidate (listed in that section).
- **AO `Dove` and AO chant `Particle`:** random (RNG index); only ranges checked (45/45 and 3/3 inside). Not derivable from level data.
- **Animation-frame constants** (`TrapDoor` 83/41 AE and 81/23/1 AO, `LiftPoint` 66/33/34 AE and 13/4/1/-2/-2 AO) come from the converted animation data (frame 0's bounding-box min y of the platform animation): measured from the dump, not recomputed from the animation files (they are not in the path json). The AE half-scale lift value 33 and half-scale trap door value 41 are each seen in 1-4 rows only.
- **AE `Door` overlay id:** the three paths (barracks 3, 5, 10) were identified by the check; the data to derive them (the Bly record's overlay id per path) was not read.
- **Branches with no row in the dump**, so not exercised: `Glukkon` `spawn_type facing_left/right` x shift, `ParamiteWebLine` miss (dead object), `SecurityDoor`/`GlukkonSwitch` `xpos <= 0` fallback, `Bat`/`FlyingSlig`/`SlingMudokon` misses (position 0,0 / middle,top), `Door` AO retry with the other scale and the fatal miss, `LiftPoint` default to own TLV when no start point is within +-3 camera rows.
- **`FallingItem` camera assumption:** `CamYPos()` was taken as `camY*260` because it fits all 93 rows, without reading how the screen manager sets its camera position during a camera change.
- **AO `FallingItem`, AO `Glukkon`/`GlukkonSwitch`, AO `StatusLight`, AO `Drill`, AO `Fleech`:** not on the unmodelled list; not read.
- **Dump rows without a TLV in `path.json`:** 57 AE rows (mine 32, shadow_zone 10, lever 3, status_light 2, door 2, hoist 2, ...); none of the entries' counts includes them except where stated (door 2, status_light 2).
- **Mudokon / Slig / Greeter "needs_dynamic" rows of the earlier survey:** the creation-order trap-door rule explains Fleech, Glukkon and StatusLight; it was not run on Mudokon, Slig, Paramite (those entries are not on this list). It is the likely explanation of their `needs_dynamic` rows (stand-on-trap-door cases such as mudomo_vault 13/15), not shown here.
- **First-update and runtime state** (switch state, `mXOffset`) are not part of any rule above.
