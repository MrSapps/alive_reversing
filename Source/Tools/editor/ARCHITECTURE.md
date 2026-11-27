# Editor architecture

Paths are relative to `Source/Tools/editor/`. `REFACTOR_PLAN.md` still holds the stages that have
not been done yet; this file says how the editor works now.

## The rule

**Views ask the model to change; the model changes, records the change for undo, and tells every
view.** Nothing else writes model state.

```
 input (mouse, property row, dialog, automation)
        |  request, inside a transaction
        v
     Model  -- owns all state, keeps all invariants, records before/after
        |  notifications (IModelObserver)
        v
 scene items / property tree / mod tree / camera manager   (read-only views)
```

`Model` (`Source/Model.*`, `Source/ModelMutations.cpp`, `Source/ModelEdit.hpp`) knows no widget, scene,
tab or undo stack. Its notifications are plain C++ (no Qt signals), so model tests need no event loop.

## Handles and lifetimes

- An entity is identified by its address: a map object by `MapObjectBase*`, a collision line by
  `CollisionObject*`, a camera by its grid cell `(x, y)`. Restoring an old state copies into the
  existing object (`MapObjectBase::AssignFrom`), so a handle stays valid for as long as anything can
  refer to it. An entity that is removed is kept alive by the `ModelEdit` that removed it and dies
  when that edit is destroyed (the model then sends `OnObjectDestroyed` / `OnCollisionDestroyed`).
- Invariants live in the `Model` mutation methods (`Normalize*`): objects are inside the map and at
  least `Model::kMinObjectSize` big, an object is in the camera that holds the middle of its
  rectangle, lines are inside the map with their length recalculated, a link is -1 or the id of a
  line that exists. Do not repeat these rules in a view.
- Selection is a `Selection` per tab: a set of handles with its own notification. A click or rubber
  band feeds it from the scene's items; everything else sets it and the items follow.
- Camera images are `ImageRef`s into the one `ImageStore` (see below), not pixmaps.

## Adding a new edit

1. Add a `Model` method that changes the model inside a transaction (it must call `Touch*` for what
   it changes, restore the invariants, and send notifications). Look at `SetObjectRect` or
   `SetCollisionLine` in `Source/ModelMutations.cpp`.
2. In the view or dialog: `PendingEdit pending = tab->BeginEdit("what happened");`, call the model
   method(s), `tab->CommitEdit(pending, selectionAfter);`. The text is the undo history entry; pass a
   different text to `CommitEdit` if it depends on the result. Nothing is pushed if nothing changed.
3. Add a test in `tests/EditorModelTests.cpp` (apply, undo gives the starting json exactly, redo gives
   the after json, the history text, the invariants).

There is no undo code to write: `EditCommand` (the only `QUndoCommand` that changes the model) plays
the `ModelEdit` back with `Model::Apply`. `SetSelectionCommand` is the only other command: selection
is in the undo history, as a feature. A command refers to the things it changes and nothing else:
`EditCommand` holds the `Model&` and the tab's `Selection&`, `SetSelectionCommand` the `Selection&`
(no tab, scene or widget; the views follow through notifications). The one rule that goes with this:
the tab clears its undo stack before its model and selection are destroyed (`~EditorTab`).

A drag is one edit: the first move opens the transaction, every move asks the model, the release
commits it, Escape or losing focus rolls it back (`EditorGraphicsScene::EnsureGeometryEdit`).
Property rows write with `PropertyTreeWidget::EditShown`; edits with the same merge key (the address
of the field) within a second merge into one entry.

## How views follow the model

A view implements `IModelObserver` (and `ISelectionObserver`) and updates itself from the
notifications; it does not poll commands or hold pointers into the model that outlive a
notification. What it must do:

- **An entity is removed or destroyed:** drop everything that points at it (the scene keeps the item
  for the entity's return and deletes it on destroyed; the property tree empties).
- **The model goes first** (`OnModelDestroyed`, a tab closing or the editor quitting): a view that
  outlives the tab (the mod tree, the camera manager dialog, a context menu) forgets the model and
  closes or empties itself. A view must never call `RemoveObserver` on a model it was told is gone.
- Views and dialogs that outlive a tab are children of the main window, not of the tab's widgets.

## ImageStore

`Source/ImageStore.*`. One store for the whole editor, owned (shared with every tab) by
`EditorMainWindow`. Images a model shows stay in memory. Images only an undo history refers to count
against one budget (`kImageHistoryBudgetBytes`, 32 MiB, in `EditorMainWindow.cpp`); over it, the
least recently used, across all tabs, are written as PNG to a per-tab temporary subdirectory and
loaded back when an undo or redo makes them current. Closing a tab removes its subdirectory,
quitting the whole temporary directory. A camera's PNGs are written when the image is set; its
layers file (`<camera>.json`) is written when the path is saved.

## Tests

- `EditorModelTests` (`tests/EditorModelTests.cpp`): the model and `EditCommand` merging, the
  `ImageStore`, `Selection`, without starting the editor (a mirror observer, invariant checks and a
  seeded random test of thousands of operations with undo/redo).
- `GridPlacementTests`: the placement maths.
- `EditorAutomationTests` (`tests/EditorAutomation*.cpp`): start the real editor and drive it over a
  socket; `EditorAutomationUndoRoundTripTests.cpp` compares the whole model json before an action,
  after undo and after redo for every undoable action. A test whose editor is still running when it
  ends fails.

```sh
cmake --build build -j5 --target relive-editor EditorModelTests EditorAutomationTests GridPlacementTests
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure -R 'Editor|GridPlacement'
```
