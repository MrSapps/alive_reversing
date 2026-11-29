# Components: one implementation of a game object's init

Stage 11. A game object's constructor derives things purely from its TLV and the level's lines: where it ends up, scale, facing, its starting animation or pose. Each type that does gets a small
engine-free component in shared code (`relive_lib/data_conversion/`, also compiled into the editor glue). The constructor builds the component's input, calls it and applies the result; the editor
(`Placement`, `DisplayPlacement`, `SpritePlacement`, `Model`) calls the SAME component. No second copy of the rule.

## The shape (set by Slig, revised after review)

```cpp
class SligInit final {
public:
    struct RunTime { s32 mCameraLeft; };                                             // what the TLV and the lines cannot say
    struct Result  { relive::reliveScale mScale; Placement::Standing mStanding; bool mFacingLeft; bool mAsleep; };
    static Placement::FloorRule Rule();                                              // the rule of its floor ray
    static Result Run(const relive::Path_Slig& tlv, Placement::Game, const RunTime&, const CollisionLineView& lines);
};
```

* **The component takes the TLV** (`relive::Path_Slig`, forward declared in the header; `relive_tlvs.hpp` is included only by the component's .cpp), and the interpretation of it (scale, sleeping, facing) is inside: callers pass the TLV they hold.
* **Lines** are a `CollisionLineView` (pointer and count, `Collisions.hpp`): the game passes `gCollisions->Lines()`, the editor its model's lines.
* Qt free, no engine headers, no globals, static members only. The floor and the snap are `Placement::StandingOfLines` (the generic ray rule over `CollisionRaycast::Cast`, the game's own maths). A thing made without a TLV
  at a position the game holds (a Slog a spawner makes, or a restore) uses the component's `StandAt(game, x, y, half, lines)`, which is `Placement::StandingBelow` (x and y with their fractions).
* The type's rule lives once, in the component (`Rule()`); `Placement::RuleFor` calls it.
* The constructor keeps what touches the world: the lists, the brain, sounds, switches, save state, `MapFollowMe(false)` (camera edge handling, which stays in the object), the shadow, and the per level values (tints, the AE
  Bonewerkz Slig hack): those are NOT in a component, they are explicit inputs when the queued work moves them to data.

## Where things live (`Source/relive_lib/`)

| Folder | What | Used by |
| --- | --- | --- |
| `ObjectInit/` | the components (`SligInit`, `SlogInit`, ...), `Placement` (floor rules, `StandingOf`, `StandingOfLines`, `StandingBelow`, `PlaceOriginal`), `DisplayPlacement` (where the game puts what a rectangle does not place) | the game's constructors (run time), the editor, the converter |
| `data_conversion/` | the converter and what only it (and the upgrade of older converted data on load) uses: `PathPlacement` (runs `Placement::PlaceOriginal` over a path), `ThemeSelection`, `TLVConverter`, the animation tables | the converter, `ResourceManager`'s path loading (the upgrade), the editor's model on loading |

`Placement.cpp` still holds `PlaceOriginal` (the converter's placing of the original rectangles) next to the run time `StandingOf*`: they share `FloorRule` and the spawn code, so they stay one file for now.

## Run time inputs per type

| Type | Input | Game | Editor |
| --- | --- | --- | --- |
| Slig (AO) | `mCameraLeft`: AO's x grid snap is relative to the camera it is in, and only for an x inside it | the current camera's x | the x of the camera that holds the rectangle |
| Slig (AE) | none | | |
| Slog | none (no snap); `StandAt` takes the position the game holds | the spawner's or the saved state's x, y | not used (the rectangle is its placement) |

## Table

| Type | Component | Owns | Stays in the object | Run time inputs | Proof |
| --- | --- | --- | --- | --- | --- |
| Status light (AE) | `StatusLightInit` | x = middle on the grid before the ray (or fixed at the middle if it ignores the grid), y that high above the floor (56 times scale) or the rectangle's middle | animations, switches | none | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Glukkon (AE) | `GlukkonInit` | scale, x = middle (a grid to the side for one that spawns out of a switch), ray 79, line, facing (the spawn type overrides), waits to spawn | brains, motions, tint, shadow | none (the switch state is read by the brain, not at init) | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Fleech (AE) | `FleechInit` | x = left on the grid, ray 24, line, facing; `IsPlaced` (a hanging Fleech is not placed by the editor) | tongue, brains, hanging pose | none | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Paramite (AE, AO) | `ParamiteInit` | AE x = left + 12 (on the grid), AO x = left; ray 24 from the top (20 above it for the slightly higher web spawn); the web entrances start in the air | facing Abe (a run time input: Abe), brains, platform check | Abe's position (facing) stays in the constructor | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Scrab (AE, AO) | `ScrabInit` | x = left + 12 (a grid to the side for a spawner's), ray 30, on the grid when a floor is found | stand/fall motion, platform collide, tint | the spawner's direction (`RunTime::mSpawnDirection`); AO camera x | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Mudokon (AE; AO with ring and lift) | `MudokonInit` | the diagonal ray across the rectangle (AO also hits walls), x = middle, the grid snap the job gives, a ring Mudokon's 8 to the right, facing | brains by job and emotion, voices, platform check | AO camera x | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Door (AE, AO) | `DoorInit` | the whole of `SetDoorPosition`: the ray from the middle of the top to the bottom of its camera cell (floor, ceilings, walls, AO then the other scale), the grid snap (AE absolute, AO relative to the camera), 12 * scale, the theme's yAdjust, the TLV's offsets; `Placement::StandingOf`'s door branch and `DisplayPlacement::Door` call it | animations, states, switches, sounds | AO camera x | next group (chain6): spawn dump AE 7778 / AO 3305 rows identical; hash AE 37 / AO 32 cameras identical; pixels 0 (37 and 32 cameras); restore_check 3 failures, all also on the base engine (PLACEMENT_REVIEW.md 13); ctest, anchor and placed-objects tests pass |
| Moving bomb, Flying Slig, Bat, Sling Mudokon, Paramite web line | `MovingBombInit`, `FlyingSligInit`, `BatInit`, `SlingMudokonInit`, `ParamiteWebLineInit` (`TrackLineInit.*`) | the ray across or down the rectangle against the track lines (the floor for the sling Mudokon) and the point it puts the object on; the web line's part on the screen | everything else | the web line: the camera's top (the game passes `gScreenManager->CamYPos()`, the editor its camera's) | next group (chain6): spawn dump AE 7778 / AO 3305 rows identical; hash AE 37 / AO 32 cameras identical; pixels 0 (37 and 32 cameras); restore_check 3 failures, all also on the base engine (PLACEMENT_REVIEW.md 13); ctest, anchor and placed-objects tests pass |
| Pull ring rope, Security door, Glukkon switch, Motion detector, Door flame | `PullRingRopeInit`, `SecurityDoorInit`, `GlukkonSwitchInit`, `MotionDetectorInit`, `DoorFlameInit` (`FixedPositionInit.*`) | the position formula of the TLV (AE grid snap of the ring; xpos/ypos with the AE fallback to the middle; device x/y; 12 and 15 times the scale) | animations, states | none | next group (chain6): spawn dump AE 7778 / AO 3305 rows identical; hash AE 37 / AO 32 cameras identical; pixels 0 (37 and 32 cameras); restore_check 3 failures, all also on the base engine (PLACEMENT_REVIEW.md 13); ctest, anchor and placed-objects tests pass |
| Trap door, Lift point platform | `PlatformInit` | x = the middle of the rectangle, y = top plus the first frame's bound dropped by the scale (`PlatformBase`, the editor's trap door display) | the collision line, the lift's start-point choice (`Factory`) and rope, movement | the bound: the first frame of the animation (the theme's: `ThemeFacts::mBoundMinY` in the editor) | next group (chain6): spawn dump AE 7778 / AO 3305 rows identical; hash AE 37 / AO 32 cameras identical; pixels 0 (37 and 32 cameras); restore_check 3 failures, all also on the base engine (PLACEMENT_REVIEW.md 13); ctest, anchor and placed-objects tests pass |
| Greeter (AE) | `GreeterInit` | scale, x = middle of the rectangle, the floor ray (24, no snap), the line, facing | brain, motion detector, shadow | none | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Crawling Slig (AE) | `CrawlingSligInit` | scale, x = middle, the floor ray (37, no snap), the line | brains, motions, tint, shadow, crawl direction | none | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Mine (AE, AO) | `MineInit` | AE: x = middle, floor ray 24, line; AO: fixed offset (left + 12, top + 24) | flash animation, collection rect, AO Stock Yards tint | none | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| UXB (AE, AO) | `UxbInit` | AE: x = middle, ray 24; AO: left + 12, top + 24 and the ray (stays at 24 below with no floor) | states, timers, tint | none | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Slurg (AE) | `SlurgInit` | x = middle, ray 24, the line (its own `mSlurgLine`) | movement, tint | none | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Slam door (AE) | `SlamDoorInit` | x = middle, ray 24, line | open/closed, switch, theme art | none | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Work wheel (AE) | `WorkWheelInit` | x = middle, ray 24 that also hits ceilings and walls, y = top + 20 * scale with none | state | none | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Mine car (AE) | `MineCarInit` | x = left put on the grid before the ray, ray 24, line | camera edge handling (`MapFollowMe(false)`), tread animation | none | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Lever (AE, AO) | `LeverInit` | AE: x = middle on the grid before the ray, ray 24; AO: x = middle, y = top, no floor | animations (themed), switch, sounds | none | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Slog (AE, AO) | `SlogInit` | scale, the floor ray (24 down from the top left, no snap; AE: the foreground floor and platforms, AO: the floor of its scale), standing y and line, facing, asleep | brain, motions, anger, tint, `MapFollowMe(false)`, shadow | none | floor group (chain5, binary of the "Stage 11: ScrabInit" to "MudokonInit" commits): spawn dump AE 7778 / AO 3305 rows identical; hash AE 58 / AO 38 cameras identical; pixels 0 (AE 58, AO 38 cameras); restore_check: 6 failures, all also on the base engine (PLACEMENT_REVIEW.md 12, 13); ctest, editor tests, anchor test and placed-objects test pass (Proof: floor group below) |
| Slig (AE, AO) | `SligInit` | scale and its scale kind (AE: "any" keeps the start, AO: half), the floor ray (24 down from the TLV's top left, the floor of its scale), the standing y (as the game's fixed point), the line it stands on, the x grid snap, facing, starts asleep (sleeping and not woken-and-stays-awake) | the brain by start state, motion and animation from the pose, the points and zone, `VStackOnObjectsOfType`, shadow | camera x (AO) | see Proof |

## Proof: Slig (both games)

Against the engine of the commit before it (`build-editor/stage11/relive_base`), same converted data:

* Spawn dump: 7778 AE and 3305 AO rows, every field of every row identical.
* Per frame world hash over 200 frames, 13 AE and 18 AO cameras with Sligs (`hash_compare.py`): identical line for line. The hash of the whole world has pointers in it (the objects' raw memory), so two different binaries never match;
  `hash_compare.py` compares every other part of every object (its state and its save state) of every frame instead (`hash_log ... full`, the `raw` parts and the whole-world line left out). Verified on a camera that a run of the
  same binary twice and the two binaries give the same filtered log.
* `compare_shots.py` (frames 20, 60, 120): 0 differing pixels on the same cameras.
* `restore_check 60` on the same cameras: all pass but `paramonia 1:3` and `scrabania 1:3` (AO), which fail the same way with the engine before the change (pre-existing).
* `ctest`: everything passes but the 4 known bot tests. The editor's anchor, display and placed-in-game dump tests pass unchanged (EditorDisplayPlacementDump, placement rules).

## Proof: Slog (both games) and Slig again after the review changes

Against `build-editor/stage11/relive_base`, same converted data. Done so far: the build (engine, editor, tests); the per frame world hash (`hash_compare.py`, 200 frames) on 22 AE cameras with Sligs and Slogs: identical.
Pending: the AO half of that hash, `compare_shots.py`, `restore_check`, the spawn dump (the AO dump run was cut short at the Scrabania levels: the machine was at a load of 18 from other jobs and the batch had not finished), `ctest`
including the editor's anchor and placed-in-game tests. They are being run; this table is updated when they are.

## Proof: floor group (chain5) and results of the tests

Floor group binary against `relive_base`: spawn dump AE 7778 rows (85 types) and AO 3305 rows (74 types) identical on every row and field; the 200 frame world hash (`hash_compare.py`) on 58 AE and 38 AO cameras identical; `compare_shots.py` 0 differing pixels (59 and 39 lines); `restore_check` on the same cameras: AE 57 of 58 and AO 33 of 38 pass; the 6 that fail (AE `mudomo_vault 1:10`; AO `paramonia 1:3`, `scrabania 1:3`, `scrabania 1:2`, `monsaic_lines 1:10`, `paramonia_temple 6:4`) fail with the same message on `relive_base` (PLACEMENT_REVIEW.md 12 and 13). With the later door, track line, fixed position and platform commits built: ctest 15 of 16 (`relive_lib_tests` has only the 4 known bot failures), `EditorDisplayPlacementDump` (the 5,029 row anchor test) passes, `placed_objects_in_game.py` AE and AO: 0 mismatches.

## Not converted yet, and why

Wells, the lift point's start-point choice (`Factory`), the hanging Fleech display, the Drill (the other agent's), the Dove, the Meat saw (its position moves at run time), the AO Slig/Slog second positions. Every other type of `Placement::RuleFor` has its component; the rules' branches in `RuleFor` only map facts to the component's `Rule` parameters.

## Note: `Placement.cpp`

`Placement.cpp` still holds the converter's `PlaceOriginal` beside the run time `StandingOf*`. When every type's rule lives in its component, `PlaceOriginal` reduces to the four authoring fixes and the report, and can move to `data_conversion`.
