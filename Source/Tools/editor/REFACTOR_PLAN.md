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

**Step 2: design, once the survey is agreed**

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
  did. Show that per type with a before/after comparison of object positions (the `run-game`
  skill starts the game headless at a camera and dumps object state as JSON), and ask the user
  which further no-change check to run.
- **Sprites** come from the converted game data (`animations/`, the files `ResourceManager`
  reads). A mod is always based on converted data, so they are always there: no icon fallback
  mode. A sprite that cannot be loaded is an error shown on that object and logged. The editor
  needs a small loader for one frame of one animation plus a cache; first find out how much of
  the existing loading code can be shared through the glue library.
- **Drawing.** The rectangle stays visible and stays what the user selects, drags and resizes.
  The sprite is drawn at the object's position with its scale and facing; it can extend
  outside the rectangle, so the item's bounding rectangle must cover both. A View menu toggle
  switches sprites off.

**Order of work**

1. The survey (step 1). Stop for the user.
2. Sprite loader and drawing for objects at their saved position. This is useful on its own
   and changes no data.
3. Slig end to end: placement function, model rule, drag feedback, error state, format bump
   and upgrade, constructor simplified, game shown unchanged. Stop and report before going on.
4. The remaining position-only types in batches, most used first. One type per commit on the
   game side.
5. The "also an area" group, by whatever rule was agreed after the survey.

**Tests**

- Unit tests per placement function: floor found, no floor in range, wrong scale's floor
  ignored, sloped line, half scale.
- Model tests: placing and moving an object runs placement inside the edit, and undo restores
  the position exactly; moving a floor flags the object and does not move it; "snap to floor"
  is one undo step.
- Upgrade test: an old-version path loads, objects land where expected, and saving then
  loading again changes nothing.
- Per batch, the before/after game position comparison described above. Report any type that
  differs; do not adjust numbers until it matches.
- One automation test: move a floor line away from under a Slig and see the error state
  appear, undo and see it clear.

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
