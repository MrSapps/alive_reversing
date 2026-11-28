# Components: one implementation of a game object's init

Stage 11. A game object's constructor derives things purely from its TLV and the level's lines: where it ends up, scale, facing, its starting animation or pose. Each type that does gets a small
engine-free component in shared code (`relive_lib/data_conversion/`, also compiled into the editor glue). The constructor builds the component's input, calls it and applies the result; the editor
(`Placement`, `DisplayPlacement`, `SpritePlacement`, `Model`) calls the SAME component. No second copy of the rule.

## The shape (set by Slig)

```cpp
class SligInit final {
public:
    struct Input  { game; rect (the TLV's); scale; facing; start state flags; run time inputs (mCameraLeft) };
    struct Result { scale; Placement::Standing (x, y as fixed point, found, line index); facing; asleep };
    static Placement::FloorRule Rule();                                          // the rule of its floor ray
    static Result Run(const Input&, const PathLine* lines, s32 lineCount);        // the lines as they are: the game's own array, or the editor's
};
```

* Qt free, no engine headers, no globals, static members only. `Input` and `Result` are plain structs of primitives and the two shared types `Placement::Rect` and `Placement::Standing`.
* The floor and the snap are `Placement::StandingOfLines` (the generic ray rule over `CollisionRaycast::Cast`, the game's own maths). The component supplies the type's rule (`Rule()`), so the type
  does not appear in `Placement::RuleFor` with its own copy: `RuleFor` calls `SligInit::Rule()`.
* The constructor keeps what touches the world: the lists, the brain, sounds, switches, save state, `MapFollowMe(false)` (the camera edge handling; the snap is the component's), the shadow.
* Run time inputs a TLV and the lines cannot give are explicit fields of `Input`. The game passes the real value; the editor passes what it can know:

| Input | Game | Editor |
| --- | --- | --- |
| `mCameraLeft` (AO's grid snap is relative to the camera the object is in, and only for an x inside it) | the current camera's x | the x of the camera that holds the rectangle (`Model::CameraForObject`) |

## Table

| Type | Component | Owns | Stays in the object | Run time inputs | Proof |
| --- | --- | --- | --- | --- | --- |
| Slig (AE, AO) | `SligInit` | scale and its scale kind (AE: "any" keeps the start, AO: half), the floor ray (24 down from the TLV's top left, the floor of its scale), the standing y (as the game's fixed point), the line it stands on, the x grid snap, facing, starts asleep (sleeping and not woken-and-stays-awake) | the brain by start state, motion and animation from the pose, the points and zone, `VStackOnObjectsOfType`, shadow | camera x (AO) | see below |
