# Editor refactor plan: one model, views that follow it, undo for free

Audience: the agent implementing this. Read the whole file before starting. Work in this
worktree (`/home/snake/dev/alive_reversing-editor`, branch `editor-work`, build dir
`build-editor/`). All paths below are relative to `Source/Tools/editor/` unless they start with
`Source/`.

## 1. What is wrong today

The editor has a `Model`, but it is not the source of truth. State lives in three places that
copy into each other, and every undo command hand-wires that copying.

1. **Two-way sync between views and model.** `ResizeableRectItem::SyncToMapObject` writes the
   graphics item's geometry into the model on every `itemChange`. `SyncFromMapObject` reads it
   back, clamps it, and writes the clamped value into the model again. The same pair exists in
   `ResizeableArrowItem`. Property widgets write model fields through raw pointers and then call
   `IGraphicsItem::SyncInternalObject()` so the graphics item can fix the value up.
2. **The model's rules live in the views.** "Objects stay inside the map and are at least 10 px"
   is enforced in `ResizeableRectItem::SyncFromMapObject`, again in
   `ForceItemsInsideMapBounds` (`ChangeMapSizeDialog.cpp`), again in `PasteItemsCommand`,
   `AddCollisionCommand`, `ItemPositionData::ClampToMapBounds` and
   `ClampSelectedItemsToMapBounds`. Which camera holds an object is worked out by
   `ItemPositionData::AddRect` as a side effect of saving positions.
3. **Commands point at views.** Every `QUndoCommand` holds `QGraphicsItem*`,
   `PropertyTreeWidget*`, `EditorTab*` or a raw field pointer. Commands own graphics items while
   they are out of the scene (`mAdded` / `mPasted` flags, deletes in destructors).
4. **Selection on the undo stack is load-bearing for memory safety.** The property commands do
   `mTreeWidget->FindObjectPropertyByKey(ptr)->Refresh()` with no null check
   (`ChangeBoolPropertyCommand.cpp`, `ChangeBasicTypePropertyCommand.cpp`,
   `ChangeStringPropertyCommand.cpp`, `EnumProperty.cpp`). That only works because
   `SetSelectionCommand` replays selection in step, so the tree happens to show the right object
   when the command runs. Nothing states or checks this.
5. **"Change first, push after" commands.** `SetSelectionCommand` and `MoveItemsCommand` skip
   their first `redo()` with an `mFirst` flag. `ChangeBasicTypePropertyCommand::PushIfEffective`
   runs `redo()` twice, and the command rewrites its own old/new values inside `undo()`/`redo()`.
6. **Refresh is hand-wired per command.** Each command calls some mix of `scene.update()`,
   `EditorTab::SyncPropertyEditor()`, `SelectionSaver`, and
   `GetCameraManagerDialog()->OnCameraIdChanged()`. `ModTreeWidget` listens to
   `QUndoStack::indexChanged` and `dynamic_cast`s the command to guess what changed
   (`ModTreeWidget.cpp:167`).
7. **Nothing below the GUI can be tested.** `GridPlacementTests` covers pure maths. Everything
   else is `EditorAutomationTests`, which launches the real editor and drives it over a socket.
   No test can build a model, apply an edit and undo it.
8. **Smaller problems found on the way** (fix them in the stage that touches the code):
   - `EditPathDataCommand` and `ChangeMessagesCommand` have empty `undo()`/`redo()` bodies but
     are still pushed, so they add a do-nothing history entry and mark the path modified.
   - `Model::IndexOfCollisionId` is never called. `Model::ToJson` writes `mNext`/`mPrevious` as
     ids, and load assigns ids from indices. So after a line is deleted, saved links probably
     point at the wrong lines. Not run: confirm with a model test in stage 1, then fix.
   - Undoing a delete appends the objects at the end, so delete + undo changes the saved order.
   - `ChangeCameraImageCommand` writes a layers json file to disk inside `undo()`/`redo()`.
   - `Model.cpp` creates its own `FileSystem`, and `CollisionConnect.cpp` uses an anonymous
     namespace. Both break the rules in the repo's `CLAUDE.md`.

## 2. Target design

One rule: **views ask the model to change; the model changes, records the change for undo, and
tells every view.** Nothing else writes model state.

```
 input (mouse, property widget, dialog, automation)
        |  request, inside a transaction
        v
     Model  -- owns all state, enforces all invariants, records before/after
        |  change notifications
        v
 scene items / property tree / mod tree / camera manager   (read-only views)
```

### 2.1 Model

`Model` stays the class name. It must not include or know about any widget, scene, tab or undo
stack.

- **Handles.** A map object is identified by its `MapObjectBase*`, a collision line by its
  `CollisionObject*`, a camera by its grid cell `(x, y)`. Addresses stay valid for as long as
  anything can refer to them, because:
  - restoring an object's old state copies into the existing object (add
    `virtual void AssignFrom(const MapObjectBase&)` next to `Clone()` in
    `Source/relive_lib/data_conversion/EditorMapObjects.hpp`; in `MapObjectBaseInterface` it is
    `mTlv = static_cast<const DerivedType&>(rhs).mTlv`), and
  - an object that is removed is kept alive by the edit that removed it.
  This is what lets old pointer-based commands and new edits share one undo stack while the
  stages land one at a time. Do not replace handles with ids.
- **Mutation API.** Every change is a `Model` method. No caller writes `mBaseTlv`, `mLine`,
  `mMapObjects`, `CollisionItems()` or camera fields directly once its stage is done. Roughly:
  `AddObject`, `RemoveObject`, `SetObjectRect`, `MoveItems(handles, dx, dy)` (clamps the group's
  union box as one unit), `EditObject(obj, fn)` for property writes, `AddCollision`,
  `RemoveCollision`, `SetCollisionLine`, `SetCollisionLinks`, `SetCamera(cell, state)`,
  `SetMapSize`. Pick final names when writing it.
- **Invariants in one place.** A private `Normalize` step runs inside those methods: minimum
  size, inside the map, containing camera recalculated when geometry changes, collision length
  recalculated. It uses `GridPlacement`, which is already unit tested. After a stage converts a
  caller, delete that caller's own copy of the rule.
- **Transactions.** `auto tx = model.Begin(text)` then mutations, then `tx.Commit()` or
  `tx.Rollback()`. The model snapshots each entity the first time a transaction touches it.
  `Commit()` snapshots the after state, drops entities that did not change, and returns a
  `ModelEdit` (or nothing, if no entity changed). A mutation outside a transaction is a bug:
  assert.
- **`ModelEdit`.** A list of per-entity before/after states (state of an object = its values,
  its camera cell and its index in that camera; "absent" on one side means added or removed),
  plus old/new map size. `model.Apply(edit, Forward | Backward)` sets each entity to that side's
  state. Applying a side that is already current changes nothing and notifies nobody. That
  replaces every `mFirst` flag and `PushIfEffective`.
- **Notifications.** A plain C++ observer interface (no Qt signals, so model tests need no
  event loop): object added / removed / changed, collision added / removed / changed, camera
  changed, map size changed. Sent by the mutation methods and by `Apply`, so a view cannot tell
  an edit from an undo.

### 2.2 Undo

Keep `QUndoStack` (the history view, clean state and undo limit all use it). Add one
`EditCommand : QUndoCommand` that holds a `ModelEdit` and text; `redo()` and `undo()` call
`Model::Apply`. `EditorTab` gets one helper that commits a transaction and pushes the result.
`mergeWith` merges two edits with the same non-zero merge key made within 1 second (the spin box
case); take the clock as a parameter so a test can drive it.

When all stages are done, `EditCommand` is the only `QUndoCommand` subclass that changes the
model. A new feature needs no undo code.

**History text.** One command class does not mean one generic label. Every history entry says
what happened, as specifically as today: "Move and resize map object", "Change property xpos
from 10 to 25", "Delete camera at 2,1", "Paste 3 item(s)". The caller gives the text at
`Begin(text)` and may replace it at `Commit(text)`, because some texts depend on the result
(the property text must show the value after clamping; the move text depends on whether size,
position or both changed). A merged edit rebuilds its text from the first "from" and the last
"to". `Begin` with an empty text is a bug: assert. Add a model test per operation that checks
the text.

### 2.4 Memory held by undo

Object and collision snapshots are a few hundred bytes each, so with the 100-entry undo limit
they need no special handling. Camera images are the only large thing an edit can hold (each is
an uncompressed pixmap, five per camera). `QPixmap` is shared by reference, so an image held by
both the model and an edit costs nothing extra; the cost is images that exist *only* in the
undo history (replaced images, images of deleted cameras).

- Edits and camera state do not hold `QPixmap` directly. They hold an `ImageRef` from the
  `ImageStore`, which is the one place that knows where the pixels are.
- There is **one** `ImageStore` for the whole editor, shared by every tab, so the budget is a
  single total however many paths are open. `EditorMainWindow` owns it and passes it to each
  `EditorTab` (not a global).
- The store has one byte budget for images that only undo histories reference. Over budget, it
  writes the least recently used of those, across all tabs, to a temporary directory as PNG and
  drops the pixels; it loads them back when an undo or redo makes one current again. Images a
  model currently shows always stay in memory and do not count against the budget.
- Each tab has its own subdirectory in the temporary directory. Closing a tab releases its
  images and removes its subdirectory; quitting removes the whole directory. Use the
  `FileSystem` that is passed around, not a new one.
- Stage 5 builds this. First measure: log the store's bytes after 100 image changes and after
  deleting and resizing away cameras, and put the numbers in the stage's report.

### 2.3 Views

- `EditorGraphicsScene` keeps a handle-to-item map and creates, deletes and updates items from
  model notifications. The scene always owns its items. Commands never hold one.
- **Dragging.** On the first move after a press, the scene opens a transaction. Each mouse move
  computes the snapped rectangle (snapping is an input rule, it stays in the view) and calls the
  model. The model clamps and notifies; the item takes its geometry from the notification, with
  a guard flag so that does not loop back through `itemChange`. Release commits, Escape or focus
  loss rolls back. The property tree keeps updating live during the drag, as it does today.
- `PropertyTreeWidget` shows one handle. It refreshes its rows on "changed" for that handle and
  clears on "removed". Rows write through `Model::EditObject`. Field pointers stay valid because
  of `AssignFrom`.
- `ModTreeWidget` and `CameraManager` observe the model. Remove the `indexChanged` /
  `dynamic_cast` handler and the `GetCameraManagerDialog()` calls from commands.
- **Selection** is view state held as a set of handles per tab. It stays on the undo stack
  through this refactor so behaviour and the existing tests do not change (see stage 6).

## 3. Rules for the implementer

- **No behaviour change** unless a stage says so. Undo history texts stay word for word: the
  automation tests read them (`GetUndoWidgetTextList`).
- One stage per commit series. After each stage: build, run every test, tree stays shippable.
  Do not start a stage with the previous one red.
- Follow the repo `CLAUDE.md`: no new globals, no anonymous namespaces, no new `FileSystem`
  objects, no nested event loops. Windows: editor targets link only `*_dynamic_crt` libs.
- Commit on `editor-work` after each stage, once that stage's tests pass (one or a few commits
  per stage, each building and passing). Never put a `Claude-Session:` line or any session URL
  in a commit message. Do not push.
- Memory is tight on this machine. Wrap every build and test run, one at a time, and check
  first that no other build is running (another agent works in `/home/snake/dev/alive_reversing`):

  ```sh
  systemd-run --user --scope -p MemoryMax=2G -p MemorySwapMax=0 \
      cmake --build build-editor -j2 --target relive-editor EditorModelTests EditorAutomationTests GridPlacementTests
  QT_QPA_PLATFORM=offscreen ASAN_OPTIONS=detect_leaks=0 systemd-run --user --scope -p MemoryMax=2G -p MemorySwapMax=0 \
      ctest --test-dir build-editor --output-on-failure -R 'Editor|GridPlacement'
  ```

  If a 2 GB cap kills a compile, drop to `-j1` before raising the cap, and tell the user.
- After adding or removing `tr()` strings, run the `update_translations` target.

## 4. Stages

### Stage 0: safety net (no production behaviour change)

1. Add an automation command `get_model_json` that returns `Model::ToJson()` for the active tab.
2. Add automation tests, one per existing undoable action (add object, add collision, delete,
   cut, paste, move, resize, each property type, connect collisions, new/delete camera, change
   camera id and image, change map size): do it, undo, compare the json with the start; redo,
   compare with the json after the action. Where one fails today (delete + undo order is
   expected to), keep the test, mark it disabled with a comment naming the cause, and re-enable
   it in the stage that fixes it.
3. Add the `EditorModelTests` gtest target: `Model.cpp`, `CollisionObject.cpp`, linked to
   `editor_glue_dynamic_crt` and `googletest_dynamic_crt`. `EditorCamera` holds `QPixmap`s, so
   link `Qt5::Gui` and create a `QGuiApplication` in the test `main` (the tests already run with
   `QT_QPA_PLATFORM=offscreen`). First tests: new path and load/save round trip.

Done when: the new tests run in `ctest`, and each disabled one has a written reason.

### Stage 1: model core (additive, UI not switched yet)

Build section 2.1: `AssignFrom`, the mutation API, `Normalize`, transactions, `ModelEdit`,
`Apply`, observers. The old direct-access paths keep working beside it.

Tests in `EditorModelTests`:
- Per operation: apply, check json; `Apply(Backward)` gives the starting json exactly; `Forward`
  gives the after json exactly; applying the same side twice sends no notification.
- A mirror observer that rebuilds the set of live handles only from notifications, compared with
  the model after every step. This catches a missing notification, which is the stale-view bug.
- Invariants after every operation: every object inside the map and at least minimum size, each
  object in exactly one existing camera, collision links are -1 or an existing line.
- Seeded random test: a few thousand random operations mixed with random undo/redo, checking the
  invariants and the mirror each step, then undo everything and compare with the starting json.
- The collision link save bug from section 1: write the test, then fix save to write indices.
- A transaction that changes nothing returns no edit. Rollback restores the json.

Done when: those pass and the editor still builds and passes the stage 0 tests unchanged.

### Stage 2: scene follows the model; add and remove go through transactions

- Scene builds its items from the model and from notifications (handle-to-item map). Replace the
  item creation loop in the `EditorTab` constructor.
- Convert to transactions + `EditCommand`: add object (`AddObjectDialog.cpp`), add collision,
  delete, cut, paste. Delete `AddCollisionCommand`, `DeleteItemsCommand`, `PasteItemsCommand`,
  `AddNewObjectCommand`.
- `SetSelectionCommand` and `SelectionSaver` store handles, not `QGraphicsItem*`, and resolve
  them through the scene's map, skipping handles that are no longer in the model. This must land
  in the same stage, because items are now recreated on undo.
- Fixes delete + undo order: re-enable that stage 0 test.

### Stage 3: geometry

- Dragging and resizing as in section 2.3. Connect collisions and its command become one
  transaction.
- Delete `MoveItemsCommand`, `ItemPositionData` (keep its two free clamp helpers only if still
  called; otherwise move the logic into `Model::MoveItems`), `CollisionConnectCommand`,
  `SyncToMapObject`, and the clamping in `SyncFromMapObject`. Items only read the model.
- Add model tests for group move clamping and single-edge resize clamping, ported from the
  cases the automation multi-select tests cover.

### Stage 4: properties

- Rows write through `Model::EditObject` in a transaction and refresh from notifications.
  Integer edits use the merge key so spin box steps still merge within 1 second.
- Delete the five `Change*PropertyCommand` classes, the `Linked*Property` and
  `*PropertyChangeData` structs, `ISyncPropertiesToTree`, `IGraphicsItem::SyncInternalObject`
  and `PropertyTreeWidget::FindObjectPropertyByKey`.
- The list of about 75 enum types is written out three times (`IReflector`, `PropertyCreator`,
  `PropertyFieldCollector`). Put it in one X-macro header and use it in all three. Per the build
  time notes in `CLAUDE.md`, keep it out of widely included headers.
- A value the model clamps must show clamped in the open spin box, and a change the model fully
  absorbs must add no history entry. Both are covered by existing automation tests; keep them
  green and add the same two cases as model tests.

### Stage 5: cameras, map size, remaining observers

- Camera create / delete / id / image become `SetCamera(cell, state)` in a transaction. Deleting
  a camera clears that cell's state and removes its objects in the same edit; no placeholder
  camera or graphics item swap.
- Map size becomes `SetMapSize` in a transaction: the edit carries removed cameras and objects
  and every object or line the new bounds forced to move. Delete `ForceItemsInsideMapBounds`.
- Build the `ImageStore` from section 2.4, with tests for: budget exceeded spills only
  history-only images, the budget is shared (two tabs together over budget spill, the least
  recently used goes first whichever tab it is in), undo reloads a spilled image with identical
  pixels, closing a tab removes only that tab's subdirectory.
- Move the layers json write out of undo/redo: write it when the path is saved. Until then the
  unsaved images live in the `ImageStore`. If that changes what a user sees on disk before
  saving, stop and ask the user first.
- `CameraManager` and `ModTreeWidget` observe the model. Delete the `indexChanged` handler,
  `EditorTab::GetUndoStack` if unused, and the camera manager pokes.
- `EditPathDataCommand` and `ChangeMessagesCommand`: stop pushing them while their bodies are
  empty. Do not implement the features here.

### Stage 6: selection

- Selection is a per-tab set of handles with its own change notification. The scene, the mod
  tree and the property tree follow it. `SetSelectionCommand` stays, as the one non-model
  command, with the same texts.
- Delete `SelectionSaver`: after an undo or redo, select the entities the edit touched that
  still exist. Check each existing automation test that asserts selection after undo; where the
  generic rule gives a different result from today, keep today's result and note it.
- Selection stays in the undo history. The user wants it there: do not remove it or propose
  removing it. After stage 4 nothing depends on it for safety any more, so it is a plain
  feature.

### Stage 7: clean up and write it down

- Grep for leftovers: `mFirst`, `mAdded`, `SyncInternalObject`, `QUndoCommand` subclasses other
  than `EditCommand` and `SetSelectionCommand`, direct writes to `mBaseTlv` / `mLine` outside
  `Model`.
- Fix the two `CLAUDE.md` violations from section 1.
- Replace this file with a short `ARCHITECTURE.md` stating the rule in section 2 and how to add
  a new edit (a model method plus a test; no undo code).

### Stage 8: placement as level data, shown in the editor (new feature, after the refactor)

**Status: done (2026-11-29). The decisions below were revised by what was measured**: the saved rectangle of an original is NOT rewritten (true baking moved 2,018 AE and 269 AO objects a pixel row; putting
only the bottom on the floor moved Abe's exit y after about 480 doors), so converted original levels are the original levels (but for the four authoring fixes, `overlay_id` and the version). The placement logic is
still one implementation in `relive_lib/data_conversion/` used by the converter, the editor and the tests, but it says what the game will do with a rectangle (`StandingOf`, `CheckStanding`) and places what
the user adds, moves or resizes (`Place`); the game runs its own rays as before. Everything else (survey, sprites, display of runtime-placed types, LCD text, the optional well bake) is described and proven
in `PLACEMENT_REVIEW.md`; the plan text below is the original plan.

Goal: an object is saved where the game will actually put it, and the editor draws it there
with its real sprite. Today many game objects work out their final position when they spawn
(for example `Slig.cpp` raycasts 24 px down onto the floor for its scale), so the saved
rectangle is only a hint and the editor cannot show the truth.

The decisions, made with the user:

- **The saved rectangle is the placement.** No separate "spawn position" fields. Placement
  logic runs when the level is authored, and its result is written into the object's ordinary
  position.
- **One implementation of the placement logic**, in the level conversion code under
  `Source/relive_lib/data_conversion/`, which the editor already builds through
  `editor_glue_dynamic_crt`. It runs in two places: when original game levels are converted,
  and in the editor when the user places or moves an object. The game does not run it: a
  converted game object spawns at its saved position. This is why the editor does not need to
  link game object code, and why the CRT rule is not affected.
- **The user sees it happen.** Placing or dragging an object in the editor runs the placement
  for that object's type, so the object visibly lands where the game will have it. If it cannot
  be placed (no floor in range), it stays where it was dropped and is shown as an error.

This comes last on purpose. Placement depends on the object and on the collision lines near
it, and it changes the object, so it has to be a model operation inside a transaction. After
stages 1 to 5 that is a few lines; before them it is another hand-wired sync.

**Step 1: survey, before any code. Report to the user and wait.**

The rectangle is not only a position. The game also uses it as an area, for example to find
which door, well or lever Abe is standing in. Moving a rectangle to bake in the placement could
change that. For every object type in both games, read its constructor and its uses of the TLV
rectangle and record:

1. How the constructor turns the rectangle into a final position (none, fixed offset, raycast:
   from where, how far, which line types, by scale).
2. Whether anything uses the rectangle as an area after spawning.
3. Whether the placement depends on things that only exist at run time (lifts, trap doors,
   other objects, randomness). Those types keep their runtime placement and are out of scope.

The user's intended end state is that every type is one of two kinds:

- **A thing** (Slig, security orb, door, lever): it has a position and a sprite. Anything that
  needs its extent uses the object's own sprite or collision rectangle, not the TLV rectangle.
- **An area** (invisible zone, shadow zone, Z cover, gas): the rectangle *is* the object, and
  it has no placement logic.

A thing whose TLV rectangle the game also uses as an area (the expected cases are things Abe
interacts with by standing in them, such as doors and wells) is treated as a defect inherited
from the original engine. The game is grid based, so the rule to move to is: **such a thing
occupies exactly one grid cell, the cell at its position, at its scale's grid size.** Abe can
use it when he stands in that cell. The hand-drawn rectangle is then redundant, and a thing in
the editor snaps to a cell and has no resizable rectangle.

This is expected to match the original levels but has not been checked. Measure it:

4. For each thing that also uses its rectangle as an area, across every original level of both
   games: does the authored rectangle select exactly the one grid cell at the object's placed
   position, for every grid position Abe can stand at? Report per type the number of instances
   and the number that differ, with the level, path and rectangle of each exception. The
   converter can dump this.

Group the types: areas; things with a position-only rectangle (bake by moving the rectangle);
things that also use the rectangle as an area, split into "always one cell" (switch to the
one-cell rule) and "has exceptions" (list them: the user decides per type whether the
exceptions are authoring mistakes to normalise or behaviour to keep); runtime only (left
alone). Put the table in the report. The remaining steps depend on it.

The survey has been done: `PLACEMENT_SURVEY.md` in this directory. It was produced by an agent
reading the code; five central claims were spot-checked and held, the other rows were not, and
it lists its own unverified cells. Re-read the code for any row you rely on. What is still
missing is the data half (item 4 above and the conversion report in step 3), which needs a
converter run.

**Step 2: design**

- **What a rectangle means, by kind** (subject to the conversion report in step 3):
  - **Area** (zones, shadows, Z cover, gas, and the marker types that have no game object and
    are read by position: Hoist, Edge, HandStone, MovieStone, BellsongStone): the rectangle is
    the object. No placement. Unchanged.
  - **Floor-standing thing** (Slig, Mudokon, Scrab, mines, ...): **the bottom centre of the
    rectangle is where it stands.** The game spawns it there with no raycast. The different
    spawn raycasts in today's constructors (24, 30, 37, 79 px down; along the rectangle's
    diagonal for Mudokons and bird portals) are needed once, at conversion, to work out where
    the original game put each object; after that there is one rule.
  - **Door: the rectangle is the doorway.** One grid cell wide at the door's scale, bottom
    edge on the floor. The door's position is the bottom centre less its sprite offset. Abe
    can use the door when he stands in that cell, lines up on its centre, and exits at the
    bottom edge. This replaces the raycast to the bottom of the current camera, the "door is
    floating in the void" fatal, and Abe's own second raycast
    (`Source/relive_lib/GameObjects/Door.cpp`, `Abe.cpp` door states). Check before relying on
    it: the per-level Y adjustments (Barracks, Bonewerkz) and the AO hub door rules noted in
    `Door.cpp`. If they compensate for artwork they become a sprite offset; if they do
    something else, stop and report.
  - **Measured (2026-11-28, `Source/Tools/placement_baseline`, both games' original levels):**
    the rule that holds is **one grid position**, not one 24x24 cell. Brew and boom machines
    are taller than a cell and many half-scale rectangles are 12 to 15 wide, but every one
    with a floor is usable from exactly one grid x at one floor height. No object is usable
    from two floor heights. So the convention is: the rectangle marks one grid column; its
    height is not constrained to a cell.
  - **Authoring fixes are an explicit list, not a heuristic.** Where an original rectangle
    covers more than one grid position, the converter narrows it to one, from a table keyed by
    level, path and TLV id, each entry with the reason and the evidence. Nothing is narrowed
    that is not in the table; an unlisted multi-position object fails the conversion report.
    First entry, decided by the user: AO `monsaic_lines` path 3 door
    `{03020088-...}` (rect 304,296..351,320, two cells wide over one wide cave-mouth doorway;
    tested in game: Abe enters from x=315 and x=340) keeps the **left cell, x=315**, which is
    the one centred in the doorway (screenshots in `build-editor/door_check/`). This is a
    deliberate behaviour change: the right-hand position stops working.
  - **Other things used by standing in them** (wells, lever, boom machine, brew machine, work
    wheel): one grid cell, as for the door. Wells also need Abe's exit point (today the
    rectangle's mid X and bottom edge), which the one-cell rectangle must still give.
  - **Things on a track line, things hanging from above, and anything whose floor is a lift
    or trap door**: no convention chosen yet. Propose one from the survey and the conversion
    report, per group, and ask the user.
- **Placement is a model rule.** `Model`'s normalise step (section 2.1) calls the placement
  function for the object's type when the object is added or its position changes. So it runs
  inside the transaction, is undone with the move, and has one caller. A placement function is
  pure: object values and collision lines in, new position or a failure reason out.
- **Raycasting** is the engine's own maths (`Collisions::Raycast` in
  `Source/relive_lib/Collisions.hpp`), built into the shared code. If `Collisions.cpp` cannot
  be built into the glue library without dragging in the engine, move the line intersection
  into a small shared file that both use. Do not write a second implementation.
- **While dragging**, show where the object will land before the button is released (a ghost
  at the placed position, or the object following the floor: pick one and keep it for all
  types). Releasing commits the placed position.
- **Editing a floor does not move objects.** An object that no longer sits on a floor after a
  collision line changes is flagged, not moved: the rectangle gets an error outline, a short
  text ("No floor within 24 px below") and the full reason as a tooltip. Add a "snap to floor"
  action for the selection that re-runs placement in one transaction. The flag is computed
  from the model, never stored.
- **Level format.** Bump the path json version. Loading an older path runs placement once for
  every object and marks the path modified. Converting original game data runs the same
  functions.
- **Game side.** For each type that is baked, remove the placement code from its constructor
  so it spawns at the saved position. It still has to find the line it stands on (a lookup at
  its own position), so the game and the editor agree on "on a floor". **The game must not
  change:** converted original levels must put every object exactly where the old constructor
  did. Step 3 says how that is shown.
- **Sprites** come from the converted game data (`animations/`, the files `ResourceManager`
  reads). A mod is always based on converted data, so they are always there: no icon fallback
  mode. A sprite that cannot be loaded is an error shown on that object and logged. The editor
  needs a small loader for one frame of one animation plus a cache; first find out how much of
  the existing loading code can be shared through the glue library.
- **Drawing.** The rectangle stays visible and stays what the user selects, drags and resizes.
  The sprite is drawn at the object's position with its scale and facing; it can extend
  outside the rectangle, so the item's bounding rectangle must cover both. A View menu toggle
  switches sprites off.

- **Decisions of 2026-11-28 (with the user, after the measurements in `PLACEMENT_SURVEY.md`'s addenda):**
  1. An object that stands on a trap door or lift at spawn counts the platform's resting line as a floor
     when authoring: the line is at the top of the trap door's or lift's TLV rectangle (verified for all
     68 such objects in both games); the object is stored standing there.
  2. Multi-position objects are an explicit authoring-fix table (converter), keyed by level, path and TLV id,
     each with reason and evidence. The rule is where the object itself is: a door keeps its object's snapped x,
     a well (no object position) keeps the grid position nearest its rectangle's middle. Entries: AO monsaic_lines
     path 3 door -> 315; AE mines path 9 door -> 1766; AO scrabania path 9 express well -> 1568; AO
     scrabania_temple path 9 local well -> 1321. An unlisted multi-position object with a floor fails the report.
  3. A well with a floor in its rectangle is a one-position thing. A floorless well keeps its rectangle (in AE it is
     verified to catch Abe across its full width when he falls in, so it is an area as well as a thing). AO differs:
     falling through does not catch him; Up held while running or jumping does (Abe.cpp RunTryEnterWell).
  4. The rule is "one grid position", not one 24x24 cell; height is not constrained.
  5. Camera slots without an image (brewery 8/10, feeco_depot 8/13 and 10/14, the unnamed mines 9 slot (4,5)) are
     treated as unused slots of the original data; objects in them are converted like any other and noted as
     unreachable as far as known. The loader aborting on a neighbouring image-less camera is an existing engine
     issue, left alone.
  6. Rules found by the checks that placement must reproduce exactly (they are not obvious from the survey):
     x is often snapped to the grid at the end of the constructor (MapFollowMe(true)); AE Mudokon snaps only for the
     chisel and sit-scrub jobs unless its emotion is wired (Mudokon.cpp:478-516, 603-605); AO Sligs made through a
     Slig bound TLV are not snapped while AO Sligs made from their own TLV are; AO Paramites and Levers are not
     snapped; AE Slog stands on the foreground floor whatever its scale; doors: mid x snapped, ray down the door
     scale's lines (AO also the other scale's), y = hit - 12 * scale + Barracks 14 * scale (7 doors without: overlay
     108) / Bonewerkz 10 * scale + the TLV offsets (all 451 AE and 137 AO doors agree).

**Step 3: proving the game is still the same**

"It looks right" is not evidence. Four checks, each exhaustive over the original levels of
both games, each producing a file that can be diffed. Build 1 and 2 **before** changing any
constructor, on the unchanged game, and keep their output as the baseline.

1. **Spawn dump (the main check).** Add a headless mode to the game (alongside `-convert`,
   or as an automation script command: see the `run-game` skill for what exists) that, for
   every level, path and camera, loads the camera from a fresh state, steps one frame, and
   writes one line per object created from level data: level, path, the TLV's id, type, x, y,
   scale, facing, starting animation, and whether it is standing on a line. Sort the output so
   it is stable. Run it on the unchanged game to get the baseline. After each type is
   converted, run it again: **the diff must be empty.** A non-empty diff is either a bug or an
   object whose placement depended on something at run time (a lift, a trap door); report it,
   do not adjust until it matches.
   - Limits, to state in the report: it covers spawning from a fresh level, not objects
     recreated from saved state, and not what an object does after its first frame.
2. **Interaction table (for doors, wells and the other things used by standing in them).**
   The spawn dump does not show where Abe can use something. In the converter, for every such
   object in every original level, compute with the old rules and with the new: the set of
   grid positions Abe can use it from, the X he lines up on, and his exit point. Write both
   and diff. Every row that differs is listed for the user with level and path; that list is
   the answer to "is the one-cell rule true for the original data".
3. **Conversion report.** For every object of a converted type: where the old rule put it
   (using static lines only), the rectangle written, and any object the old rule could not
   place without a lift or trap door. Also check placement is stable: running it on an
   already placed object changes nothing. An original level converted, opened in the editor
   and saved without edits must produce identical json.
4. **A played-through run.** Positions matching at spawn does not prove a level still plays.
   The repo has recorded-input bot runs that are deterministic; a run that passes through
   doors and wells and still ends in the same state is the end-to-end check. Ask the user
   which run to use and how to run it without disturbing other work. Do this once per batch,
   not per type.

Everything in the engine tests and `ctest` must also pass, but those alone do not show this.

**Order of work**

1. Sprite loader and drawing for objects at their saved position. This is useful on its own
   and changes no data.
2. The spawn dump and the interaction table on the unchanged game. Commit the tools; keep the
   baselines out of the source tree (`build-*/`). Send the user the interaction table's
   differences and the conversion report's unplaceable objects, and wait.
3. Slig end to end: placement function, model rule, drag feedback, error state, format bump
   and upgrade, constructor simplified, spawn dump diff empty. Stop and report before going on.
4. The remaining floor-standing types in batches, most used first. One type per commit on the
   game side, spawn dump diff empty for each.
5. Door, then the other things used by standing in them: spawn dump and interaction table
   both clean, or the differences approved by the user.
6. The groups with no convention yet, once the user has chosen one.

**Tests**

- Unit tests per placement function: floor found, no floor in range, wrong scale's floor
  ignored, sloped line, half scale.
- Model tests: placing and moving an object runs placement inside the edit, and undo restores
  the position exactly; moving a floor flags the object and does not move it; "snap to floor"
  is one undo step.
- Upgrade test: an old-version path loads, objects land where expected, and saving then
  loading again changes nothing.
- The four checks in step 3, per type or per batch as stated there.
- Door unit tests: one cell wide at full and half scale, bottom edge on the floor, no floor
  below gives the error state and no crash.
- One automation test: move a floor line away from under a Slig and see the error state
  appear, undo and see it clear.

**Status of stage 8 (2026-11-29).** Done: the shared placement code and report/authoring-fix table, the editor side (placement in the model, flags, snap to floor, sprites), and the floor
group (Slig, Slog, Scrab, Paramite, Mudokon, Mine, UXB, Slurg, Lever, CrawlingSlig, Greeter, WorkWheel, MineCar, SlamDoor, Fleech, Glukkon, StatusLight; AO Mine and Lever as fixed offsets),
doors and wells (left as authored unless more than one position can use them). Doors are placed by their bottom (floor) only; wells are cut down to one position and otherwise left; track-line types are left to the game (it picks the line); the types whose position is already
data or plain arithmetic of the rectangle need nothing. Changed from the text above: a door's rectangle is not made one grid position wide (only cut down where two positions can use it); a hanging Fleech is not placed.
See `PLACEMENT_REVIEW.md`.

### Stage 9: autosave and crash recovery (new feature; independent of stage 8)

Goal: if the editor crashes, is force closed, or the machine goes down, the user gets their
unsaved work back when they next start it, the way a word processor does. It also gives
unsaved work a proper home: nothing the user has not saved should be written beside the path
or into the current working directory.

**Design**

- **A recovery directory per user**, in the platform's application data location
  (`QStandardPaths::AppDataLocation`), not the working directory, not the temp directory (it
  must survive a reboot) and not beside the path. One subdirectory per open document, holding:
  a small info file (the path file it belongs to, or "never saved"; the game; the time; the
  editor's process id), the model as path json, and any camera images that are not yet on disk
  where the saved path expects them.
- **When it is written.** After a committed edit, undo or redo, start a short timer (a few
  seconds, restarted by further edits); when it fires, write the recovery copy. So it is one
  write after a burst of edits, not one per edit. Write to a temporary name and rename, so a
  crash mid-write never leaves a half file as the only copy. Writing is `Model::ToJson()`, the
  same as a save; do it off the GUI thread only if measuring shows a stall on a large path.
- **When it is removed.** On a successful save, on closing the document after the user chose
  to save or to discard, and on a clean quit. So a recovery copy that exists at startup means
  the editor did not close that document cleanly.
- **At startup.** If recovery copies exist whose process is no longer running, list them (path
  name, time) and offer per document: recover, or discard. Recovering opens the document from
  the recovery json as a modified, unsaved document that still knows its original path file,
  so Save writes to the real location. Nothing is written to the real location until the user
  saves. A second running editor must not offer or delete the first one's live recovery
  copies: that is what the process id is for.
- **Never-saved paths.** Their images and layers have nowhere to live until the first save.
  They go in the recovery directory until then, and the first save moves them to the chosen
  location. First find out what is written where today for a never-saved path (camera PNGs,
  layers json, anything else) and report it; stage 5 already stopped the layers json going to
  the working directory.
- **Not recovered:** the undo history and the selection. Say so in the recovery prompt's
  help text, not as a surprise.
- **Settings.** On by default, with an option to turn it off and to set the delay. Keep them
  with the editor's other settings.

**Tests**

- Model-level: the recovery json loads back to an identical model.
- Automation: edit, wait for the autosave, kill the editor process (not a clean quit), start
  it again, recover, and compare the model json with the one before the kill. The same for a
  never-saved path with a camera image. Discard removes the copy. A clean save, a clean close
  and a clean quit each leave no recovery copy. Two editors running: neither sees the other's
  live copy.
- A crash during the recovery write leaves the previous copy intact (test the write-then-rename
  helper directly).

### Stage 10: per-level art becomes a TLV theme (engine and converter, then the editor's use of it)

No game object picks artwork from the level it is in. Lifts (and their ropes), trap doors, slam doors, foot switches, levers, pull ring ropes and falling items have a `theme`
in their TLV as doors had; the art is `animations/<type>/<theme>/<fixed names>` and what is not an image (the door's y adjustment, a lift's rope and rope offsets, a pull ring's x,
a crate's debris) is the theme's `theme.json`. Survey, design, what is not themed and why: `THEMES.md`.

- Shared, Qt free: `relive_lib/Themes.hpp` (`Themes::List`, `Exists`, `LoadData`, `ReadFacts`, `DefaultTheme`), `data_conversion/ThemeSelection.hpp` (level to theme, the only place left that knows),
  `ResourceManager::ResolveTheme` (an unknown theme is reported once and falls back to `DefaultTheme`).
- Converter: path 28, animation 15; an older path gets its themes from its level on load (`PathPlacement::UpgradeToCurrent`).
- Editor: one `FileSystem` owned by `EditorMainWindow`, passed to `SpriteContext`; the sprite and display tables by level are gone (sprites and bounds come from the theme).
- Proof: spawn dump, `compare_shots.py` pixels, interaction table, door exits, tests, a mod with a new theme (THEMES.md sections 4 and 5).
- Later: the game objects calling the shared placement and starting-pose code, so the editor and the game share one implementation.

### Stage 11: one implementation of init and placement (components)

A game object is composed with a small engine-free component that owns what its constructor derives from its TLV and the level's lines (where it ends up, scale, facing, starting animation or pose).
The constructor calls it and applies the result; the editor calls the same one. One type per commit, the old shared rule of the type deleted. The shape, the per type table (what the component owns, what stays
in the object, the run time inputs, the proof) are in `COMPONENTS.md`. Proof per type: spawn dump identical, the per frame world hash old against new on cameras with the type, `compare_shots.py` 0 pixels,
replay tests, `restore_check`; and the editor's anchor, display and placed-in-game tests unchanged.

Status: every type that has a game constructor with a derived position has its component (the table in `COMPONENTS.md`), including wells, the lift point's start-point choice, the hanging Fleech, the Dove and the Meat saw.
The converter's `PlaceOriginal` is in `data_conversion` (`PathPlacement::PlaceOriginal`); `Placement::RuleFor` only maps a type name to its component's rule. What is left and why is at the end of `COMPONENTS.md`.

### Stage 12a: single-level hacks inside game objects become TLV fields

Each test an object made of the level it is in (`mCurrentLevel == ...`, with a path and camera sometimes) is a field of the TLV the converter writes with the original value, so a mod's objects and the editor
say what they want. The converter (`PathMeta::WriteObjectKeys`, called when a path is converted) and the in-memory upgrade of an older original path file (the same function, only for the missing keys, only for
data converted from the originals) write them; path version 33. Done:

| Was | Now |
| --- | --- |
| AE Slig.cpp: Bonewerkz path 2 camera 5, the Sligs have no eyes x offset | `no_eyes_x_offset` on `slig` and on the `slig_bound_left/right` and `slig_persist` of that camera (the Sligs are made by the bounds) |
| AE Factory: no Fleech in the Mudanchee Vault ender path 9 camera 4 | Fleech `disabled` |
| AO RollingBall: Forest Temple path 2 ends crushed under the bees at (2522, 1300) | `ends_as_crushed_bees`, `crushed_bees_x`, `crushed_bees_y` |
| AO ZBall: Forest Temple start frames, pitches, the centre and out ball ids | `use_start_pos_effects` |
| AE ExplosionSet: air explosions in the Mines; the preloaded falling item art by level (Bonewerkz crate, but the rock was spawned) | `air_explosions`; `falling_item_theme` (the preload and the spawn use the same one now); both saved in the object's save state |
| AO HoistAO / HoistRocksEffect: Rupture Farms rocks | hoist `rocks` ("RuptureFarms" or default) |
| AO FallingItem: blue tint in Monsaic Lines | `tinted`, `tint_r`, `tint_g`, `tint_b` |
| AO GasCountDown: the board room's stop switch 70 and 3600 ticks | the TLV's `stop_timer_switch_id` and `gas_countdown_timer` (AO's converter writes them) |
| AO FlintLockFire `sFlintLockFireData[14]` | gone: it is always a fire (the only three levels it exists in had a row) |
| Factory.cpp: seven empty `if level == Stock Yards / Forest or Desert` blocks | deleted |

Placement entry points answer "not found" for positions outside the game's coordinates (+/-30000) before any ray is cast (`Placement::InRange`).
The leftovers (path version 34): `death_drop` `silent_for_mine_car` (the Mines), an AO trial or hub door's `exit_half_scale` (Abe's scale coming out of it), an AE lift's `wheel_squeaks_every_frame` and `wheel_in_front_of_lift` (Necrum and the two vaults), the AO path map's `kills_elum` (Monsaic Lines' paths and the Desert's path 9: read from the destination path, `BaseMap::NextPathKillsElum`), and the menu/credits checks of the objects ask `BaseMap::IsMenuLevel/IsCreditsLevel`.
Not in 12a: the Mines greeting (the data branch's `entry_greeting`), AO `Abe.cpp` respawn that keeps the Shrykull ring timer at Rupture Farms return path 6 (it needs a field in the AO save), the AO save slot name table (`PauseMenu.cpp`), the story hacks (the data branch's), the starting animation names in the `*Init::Result` structs (each constructor mixes the choice with its state), and the tints and palettes (12b).

### Stage 12b: per-level tints and palettes are data

Each object's colour by the level it is made in (a `TintEntry` table in 33 object files, `SetTint(table, level)`) and the Stock Yards' palettes and colours are in the level's data. Path version 35.

* `level_info.json` (and an AE ender path's `map`, which replaces the level's) has `"tints": {class: [r, g, b]}` and `"palettes": {class: "<name>.pal"}`. A class is a lower case name ("abe", "slig", "lift_point", "rock", "dove"...). A level that has no entry for a class leaves the object as it is made (no tint): an unknown (mod) level no longer gets the credits row of the AE tables or the terminator row of the AO ones, which was an accident of the original's tables.
* The tables of the originals live only in `data_conversion/original_tables/OriginalTints.{hpp,cpp}` (conversion only, like the music tables): the converter writes them for every level (`PathMeta::WriteLevelKeys`), an older converted level_info.json or ender path gets them in memory when loaded (`UpgradeLevelInfo`, the ender path's upgrade).
* One engine free reader, `relive_lib/LevelColours.{hpp,cpp}` (`Read`, `Tint`, `Palette`, over `LevelInfo::mTints` / `mPalettes`), is what the objects (`SetLevelTint("class")`, `SetLevelTintOfLevel("abe", mNextLevel)` for what Abe takes on the way into the next level, read before it is loaded by `ResourceManager::PeekLevelColours`, `LevelPalette("class")`) and the editor's preview both ask. The shadow zones then scale an object's colour as before (`ShadowZoneColour.hpp`, shared).
* The Stock Yards' looks that were level tests in the objects are data: the AO Sligs' and timed mines' palettes (only a level with a row, as the original), the blue rocks and rock sacks, the Abe, Mudokon and Slog gibs' palettes, the doves' and the particle bursts' colour.
* Objects with a tint table: 33 files lost their table; `TintEntry`, `SetTint(table)` and `SetTintTerminated` are gone.

### Stage 12b proof gap closed: the spawn commands pend what they spawn

The automation `spawn` command (`AutomationSpawn::Pend`, run by `Automation.cpp` before the object is made) asks for the animations of what it makes and asks the main loop for its own loading wait (`RequestLoadingWait`: no game frame runs while it loads, no nested loop, no event pump in the command); the command is asked again after it and makes the object at the same frame whatever the load time. New spawns `gibs_mud` and `gibs_slog` make the Mudokon and Slog gibs, with the palettes of 12b. `burst_meat` stays AO only: AE has no Meat_Gib animation (the known warning, id 24). Test harness only: no game behaviour changes.

Proof: the reference is the 12a tree (05c162f60) plus the identical four harness files (uncommitted, throwaway worktree), on data converted by it (`editor_game_data_q2`); the new side is this tree on `editor_game_data_q3`. Per camera: spawn all gibs, bursts and blood, then `take_damage eMudokon eAirExplosion` or `eSlog eAirExplosion` where the camera has one; full hash log and four screenshots. 9 AE cameras (all nine spawns) and 13 AO cameras (6 with a Mudokon, 8 with a Slog; AO has burst_meat): 22 of 22 identical in hash and in pixels, and every run draws the effects (thousands of pixels differ between the first and second screenshot). A first version that waited a few frames gave differences even between two runs of the reference (the spawn frame depended on thread timing); the loading wait fixes that. After the change: full ctest passes except the 4 known bot tests, 22 of 22 scenarios identical, and the plain 200-frame world hash of 4 AE and 4 AO cameras is identical to before.

### Merge of editor-work-ui (94441b8ac) into editor-work: proof

Merge commit 478343f23, no conflicts. Merged tree (converted from raw into `editor_game_data_t` by itself) against the trunk before it (4e5f47e82, `editor_game_data_q3`): spawn dump identical (AE 7638 rows, 85 types; AO 3305 rows, 74 types); 200-frame world hash identical on 44 AE and 107 AO cameras; the 22 gib scenarios identical in hash and pixels; pixels at frames 20, 60, 120 identical (0 differing pixels); `check_pended_animations.py --convert`: 622 requests, 0 missing; placed-objects test output unchanged. restore_check: AE only mudomo_vault 1:10, AO nine cameras (monsaic_lines, paramonia, scrabania, scrabania_temple), all the known `AO::Well` counter difference, identical to the trunk before the merge. Data agent's story scripts: all identical except `ao_lines_well_to_temple_aborts_start_commit` (only `script_frame` differs, the known timing-dependent one). ctest: `relive_lib_tests` has only the 4 known bot failures; `EditorAutomation.ModTreeDoubleClickTogglesLevelAndOpensPathWithoutDuplicating` fails on the merged tree, and also with the editor-work-ui worktree's own binary run offscreen here (the double-click on the level row has no effect), so it is not from the merge.

### Merge of editor-work-ui (bc5570c2f) into editor-work: proof

Merge commit 423dfa11d, no conflicts (`Automation.cpp` and `.hpp` merged by themselves; the spawn loading wait works with the new NewGame start). The merged tree (converted from raw into `editor_game_data_u` by itself) against the trunk before it (423dfa11d's first parent, `editor_game_data_t`):

* Spawn dump identical: AE 7638 rows (85 types), AO 3305 rows (74 types). AE world hash over 200 frames: 44 of 44 cameras identical.
* AO world hash: all 107 cameras differ, and every differing line was classified (`classify_ao.py`, bytes mapped with the compiler's layout of `AO::AbeSaveState`): 92 cameras differ only in Abe's save blob bytes 172 to 199 (the continue point fields, from the AO start fix in `NewGame::Finish`) in every one of 201 frames; 15 cameras do that until Abe dies and is restarted, where the old engine put him at x 0, path -1, level 2000 and the new one puts him at his real place (the restart fix), and the rest of the run then follows a different world (`board_room` 6:4 and 6:5, `paramonia_temple` 1:3, 3:5 and escape 9:11, `rupture_farms` 15:15, `scrabania_temple` 1:4, `stock_yards` 1:1, 1:6, 3:4, 3:6, 4:5, `stock_yards_return` 2:4, 4:1, 4:5). No other kind of differing line before the first restart.
* The 22 gib scenarios: 0 differing pixels; AE hash identical, AO hash differs only in the same continue point bytes.
* restore_check: AE only `mudomo_vault` 1:10; AO the same 9 `AO::Well` cameras as before; no die-at-start camera newly passes.
* Story scripts: AE identical; AO differ in `continue_point` (camera, level, path from -1/2000/-1 to real values), in `ao_restart_abe_at_x0` also Abe's camera 16 to 1 and x 0 to 1464 (the fix itself), and the known `script_frame` timing in `ao_lines_well_to_temple_aborts_start_commit`.
* `check_pended_animations.py --convert`: 622 requests, 0 missing. Placed-objects test output unchanged. ctest after `cmake .`: 19 of 20, the failure being `relive_lib_tests` with only the 4 known bot tests (658 passed).

### Merge of editor-work-ui (d21c8411e) into editor-work: proof

Merge commit b0ed1a107, no conflicts; editor tests, the two new automation ctests and docs only. Build, `cmake .`, full ctest: 21 of 22 pass (the mod-tree double-click test and `automation_start_wins_over_config_start_ao` and `_xy` pass); the one failure is `relive_lib_tests` with only the 4 known bot tests.

### Merge of editor-work-ui (72a007dec, with editor-work-data 5a0f03126) into editor-work: proof (2026-12-01)

Fast-forward from d0cb39a23 (32 commits): the throwable Abe carries (`ThrowableCarry`, AE and AO Abe save state, path version 36), the look of sacks as a theme (`SackLook`, `kAnimationVersion` 16), the per-section merge of a mod's `game_config.json` (`GameConfigMerge`), and the code the UI agent moved out of game classes (`BirdPortalInit`, `MathTrig`, `LcdLayout::GasSecondsFromTimer`, `PulleyInit::Find`, `SpriteFx::ApplyMatrix`, `ShadowZoneColour`, the `StatusLightInit` display rule, `RectUse`). Reference: d0cb39a23 built in `alive_reversing-ref` (`relive_r26`, converted into `editor_game_data_v`); new: the merged tree (`relive_m26`, converted into `editor_game_data_w`); both converted from `editor_game_data_raw` by their own binary. Scripts and logs: `build-editor/stage11/chain26.sh` and the files it names (`classify3.py`, `sackblobs.py`, `lay2/`).

* **ctest** (after `cmake .` on `editor_game_data_w`): 46 of 47 pass; `relive_lib_tests` fails only the 4 known bot tests (671 pass).
* **Spawn dump**: AE 7638 rows and AO 3305 rows, none missing or extra; every difference is the `anim` column of the sack, bone bag and meat sack rows (AE 25 rows, AO 19), which now reads `<Theme>/Sack_*`.
* **200-frame world hash**, AE 73 cameras and AO 134 (the 44 and 107 of the earlier lists plus up to 38 and 35 more with sacks, bone bags, bird portals, gas countdowns, pulleys, status lights, meters and LCD boards, one camera per type and level), every difference line classified field by field (the compiler's layout of both versions of `AbeSaveState`, `lay2/*.json`): (A) every camera of both games differs ONLY in Abe's save blob, by the new field `mThrowableType` (value 0 in all the ~40,800 blobs of the hash logs) and the size in the header; every other field of every blob is equal (in AE the new enum shifts the bytes after `mBaseThrowableCount` by alignment, so a byte compare does not show this, the field compare does); (B) the sack objects: AE 3 bone bag, 1 rock sack and 1 meat sack cameras, AO 10 rock sack and 2 meat sack cameras differ in `anim_id` only (the three old sack ids all become the new themed id 0x419, the soft hits 0x41a) and in the same two bytes of their save blob (offset 160 in AE, 204 in AO); nothing else, no other object type, no length difference. Nothing is unexplained.
* **Pixels at frames 20, 60 and 120** on the same cameras: 0 differing pixels except (1) the AE bone bags: 3 cameras (`bonewerkz` 1:14, `brewery` 14:4, `feeco_depot` 2:4), 93 to 97 pixels in a 59 x 21 box, largest channel difference 1 (the known 1/255 of the page glow state on SDL3); (2) AO `stock_yards` 4:8 at frame 60 (and in a rerun at frames 60 and 120): 19774 to 36972 pixels, but the control run of the reference binary against itself gives the same numbers, so it is the old nondeterminism of that camera, not the merge.
* **Gib scenarios**: 22 of 22 identical in pixels; hashes differ only in Abe's blob (and the AO meat sack's id in one camera), classified the same way.
* **restore_check** (run on the merged tree): AE only `mudomo_vault` 1:10; AO 15 cameras: the 9 `AO::Well` cameras, `paramonia` 9:2, `paramonia_temple` 6:5, `paramonia_temple_escape` 9:10 and `scrabania_temple` 4:2 (all `AO::Well`, the same on the reference), and `paramonia_temple` 2:11 (`AO::Meat`, the same on the reference).
* **Story scripts**: identical except `dm3_hash_new.txt` and `g4_hash_old.txt` (Abe's blob; the second also the bone bag id) and the known `script_frame` of `ao_lines_well_to_temple_aborts_start_commit`.
* **Old saves**: the 23 converted AE saves and 30 AO saves were loaded in both engines and the world hashed: AE 21 and AO 30 load and differ only as above (the AO saves with a rock sack, ATTR0010 and 0012, in the sack id: an old sack id is mapped); AE `ATTR0015` and `ATTR0019` (saves made in an ender level) abort in BOTH engines in the harness (a missing pend, signal 11), so those two are not proven. The ctest fixtures of the data agent (`old_save_sack`, `rock_idle`, `meat_idle`) pass.
* **`check_pended_animations.py --convert`**: 604 requests, 0 missing. **Placed-objects test**: output identical to the last run (AE and AO).
* **Render test** (`relive_render_test -auto`, offscreen software GL; the reference's captures as the baseline): both renderers' captures identical (0 failed, no `baseline_diff` files; the 2 warnings are the existing "frame that draws nothing" ones). Draw calls and uploads per frame are equal in every scene. Time: not proven faster or equal. The machine was busy (load average 5 to 6); three runs of each binary give means of 2.43, 2.95 and 2.45 ms (reference) against 2.87, 2.72 and 3.01 ms (merged), and the best of three of 31 of 60 scenes is 10 to 40 % slower on the merged tree, in OpenGL scenes that never call `SpriteFx::ApplyMatrix` as much as in SDL3 ones. A slowdown from the merge is possible and should be measured again on an idle machine.

### Merge of editor-work-data (c9d5b302c) and editor-work-ui (6e67e1bba) into editor-work: proof (2026-12-01)

Merge commits 5e2cae32b and 379ee9549, no conflicts of any kind. Engine change: Abe says his angry word at a refused throwable pickup (`ThrowableCarry.hpp`, `Abe.cpp` of both games, sound only) and the test script runner gained `EXPECT_PATTERN`/`EXPECT_COUNT`; the rest is editor and docs. Reference: a copy of the engine of 23a4ea717 (`build-editor/stage11/relive_ref_23a4`); the same data copy `editor_game_data_w` for both (no reconversion: `data_version.json` of both games has the same md5 and modification time before and after all runs).

* **ctest** (`-DRELIVE_TEST_DATA_IS_DISPOSABLE=ON`, own data): 50 of 51 pass; the one failure is `relive_lib_tests` with only the 4 known bot tests (672 of 676 pass).
* **200-frame world hash**, reference binary against merged binary: AE 74 cameras and AO 134 (the whole lists of the last proof), byte-identical over every frame and object (the hash logs with the pointer-bearing `raw` lines left out, as before). Nothing to classify.
* Not shown by the hash: the new sound at a refused pickup (only the two ctest scenarios `throwable_refusal_speaks_once_*` count its calls) and anything that is not idle play.
* A first ctest run on the merged tree hung in `EditorAutomationTests` for an hour: every test waited 30 s for the editor's automation socket. Cause: I had set `TMPDIR` to a path under `build-editor/stage11`, and Qt puts the socket named `relive-editor-automation-test-<pid>-<id>` in `TMPDIR`; a Unix socket path is limited to 107 bytes, so `listen` failed with error 22. With a short `TMPDIR` (a link `/home/snake/dev/.rt` to a directory under `build-editor`) the test passes in 98 s. Anyone who redirects `TMPDIR` for the editor tests must keep it short.

### Known warnings (not changed)

A from-scratch start of `rupture_farms_return 7 5` twice logs two "wasn't pended" warnings, for animation ids 24 (`Meat_Gib` by the enum order) and 690 (`Explosion_Stick`): they are the same on the data branch before the merges and on this tree, and the AE `Explosion_Stick` ones are older. Not changed on purpose.

### Deferred

* The starting animation names in the `*Init::Result` structs (so the editor can drop its copy for Mudokon, Fleech, Glukkon, UXB, Crawling Slig, lever, slurg, work wheel, status light, mine car, slam door, the draw offsets, flying Slig and sling Mudokon): each constructor mixes the choice of the animation with its state machine and its resources (UXB's four branches, the Mudokon's job and emotion), so it needs a restructure per type with the proof of Stage 11 each: not done. Slig and Slog already share their sleeping choice.
* AO `Abe.cpp` respawn that keeps the ring timer at Rupture Farms return path 6 (needs a field in the AO save game) and the AO save slot name table (`PauseMenu.cpp`): documented gaps.

## 5. Finished means

- Every model change goes through a `Model` method inside a transaction; grep shows no other
  writer.
- No command holds a widget, scene item or tab pointer.
- `EditorModelTests` covers every operation with undo/redo round trips, the mirror observer and
  the seeded random test, and runs without starting the editor.
- All of `ctest` passes in `build-editor`, with no test disabled.
- Undo history texts and behaviour are unchanged, apart from fixes listed in section 1.
  Selection is still undoable, and every history entry still names what happened.
- Images held only by the undo history stay within the `ImageStore` budget.
