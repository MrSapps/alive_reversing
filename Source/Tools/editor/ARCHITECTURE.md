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
`EditorMainWindow`. Two budgets, both across all tabs.

**Decoded budget** (setting `memory/picture_budget_mb`, default 256 MiB): the pixels of every picture
the editor holds, shown or not. A camera picture is an `ImageRef` made by `CreateFromFile`: only the
header is read at open, and the same file is one record however many cameras or tabs use it.
`CameraGraphicsItem::paint` and `CameraLayersItem::paint` ask with `TryPixmap`: a picture that is not
decoded gives a placeholder (dark rectangle) and is decoded in an idle step of the event loop
(`ImageStoreNotifier`, at most 8 ms per step); misses in the first 25 ms of a paint burst are decoded at once instead (no flash of placeholders on a tab switch: measured 0 placeholders for 4 visible cameras), then the scene is updated. No nested event loops.
Over the budget the least recently used are dropped (`EvictToDecodedBudget`) and come back from their
file (or from the backing PNG). `SetCurrentTab` (tab switch) drops everything the current tab does not
show, so a background tab holds no decoded pictures. A picture made in the editor (`Create`) is
written to the backing PNG before its pixels are dropped, so an unsaved edited picture is never lost;
a loaded picture that an edit replaces is written there too (`BackUp`, called before the edit
overwrites its file, and `Enforce`). The model never copies camera image bytes per undo step: an undo
step holds `ImageRef` handles (a pointer to the one record), so ten steps on one picture are one
picture. The masked FG/BG copies in `CameraLayersItem` are cached only for cameras painted just now.

**History budget** (`kImageHistoryBudgetBytes`, 32 MiB, in `EditorMainWindow.cpp`): images only an undo history refers to count
against one budget; over it, the
least recently used, across all tabs, are written as PNG to a per-tab temporary subdirectory and
loaded back when an undo or redo makes them current. Closing a tab removes its subdirectory,
quitting the whole temporary directory. A camera's PNGs are written when the image is set; its
layers file (`<camera>.json`) is written when the path is saved.

## Autosave and crash recovery

`Source/RecoveryStore.*`, `Source/RecoveryManager.hpp`, `Source/RecoveryDialogs.*`, `EditorTab::WriteRecoveryCopy`.

- **Where:** `<AppDataLocation>/recovery/<document id>/` (`--recovery-dir=<dir>` overrides it, read once
  at startup; the automation tests use it). Each document has `info.json` (original path or "never
  saved", game, time, the writing process's id and start time, cameras whose layers were edited),
  `model.json` (what a save writes) and, for a path that was never saved, `images/`.
- **When it is written:** any model notification restarts the tab's timer (default 5 s, settings
  `autosave/enabled` and `autosave/delay_seconds` in `relive-editor.ini`, Options > Autosave...;
  `--autosave-delay-ms=<n>` and `--autosave=off` for tests). When it fires `WriteRecoveryCopy` writes
  `model.json` then `info.json`, each to `<name>.tmp` and then `rename`d over the old one, on the GUI
  thread. If the document is clean again (undo back to the saved state) the copy is removed.
- **When it is removed:** a successful save, closing the document however it was decided, a clean
  quit (the tab's destructor). A copy that exists at startup was left by an editor that did not close
  the document cleanly.
- **At startup** (`EditorMainWindow::OfferRecovery`, a non-modal `RecoveryDialog` opened from the
  event loop): copies whose process is gone, or whose process id is now another process (the start
  time differs: `/proc/<pid>/stat` field 22 on Linux, `GetProcessTimes` on Windows), are offered, per
  document: Recover or Discard. A live editor's copy is never offered or deleted. Recovering opens the
  document from the recovery json as modified and unsaved; the tab adopts the copy (and writes it with
  its own process id at once). The undo history and the selection are not recovered (the dialog says so).
- **A recovered document whose path file is gone, or was changed after the copy was written,** opens as
  an unsaved document (Save asks where), so recovering can never overwrite someone else's file.
- **Never-saved paths** keep their camera images (written at change time, as always, with the overwrite
  question) and layers files in their recovery directory, never in the working directory; the first
  save moves them next to the saved path (asking before overwriting files that are already there).
  Camera images of a *saved* path are still written beside it at change time.

## Sprites

A map object's rectangle is the item: what is selected, dragged and resized. On top of it the item can
draw the object's real sprite (Options > Show sprites, saved in `relive-editor.ini` as `sprites/show`).
Display only: nothing here is written to the level data.

- `SpriteLoader` reads the first frame of one converted animation (`<root>/animations/<group>/<name>.json`
  and `.png`) with Qt, and caches it (failures too, logged once). It shares nothing with the engine's
  `ResourceManager` except the file format, so the editor does not link any engine code for it.
- Where the data is: `SpriteDataLocator::FindRoots` gives the roots in the engine's search order: the open
  mod's directory, then `<dir>/relive_data/<game>`, then the other game's. `<dir>` is `--game-data-dir=`
  if given, else the folder above a mod that sits in `<dir>/relive_data/mods/`, else the working directory.
  A mod does not copy animations (it only needs its own for the ones it changes), so a mod outside
  `relive_data/mods/` needs `--game-data-dir=`.
- `SpritePlacement` says which animation and anchor a type has (with the game code's file and line in the
  comments) and does the maths of `Animation::VRender`. A type not in it stays a rectangle.
- The item loads lazily (`ResolveSprite`, the first time it is measured or painted), so opening a path reads
  each animation once. `shape()` is the rectangle only, `boundingRect()` also covers the sprite. A sprite
  that cannot be loaded gives the rectangle an orange outline and a tooltip. `SpriteContext::Generation`
  lets items that were parked out of the scene notice a change.

## Placement

Converted original levels are not rewritten: every rectangle is the original's (but for the four authoring fixes) and the game's constructors cast their own rays as they always did. What the shared code
adds is knowledge: the editor knows what the game will do with a rectangle and places what the user edits. `PLACEMENT_REVIEW.md` is the review (what is placed, assumptions, risks, evidence, what was
rejected); this is how it is wired.

- The rules live once, in `relive_lib/data_conversion/Placement.*` (`RuleFor` is the list of placed types, per game) and `PathPlacement.*` (a whole path json): `StandingOf` (where the game puts a rectangle's
  thing, x after the grid snap and y as the game's fixed point holds it, found or not; a door's object position, a no-floor type's fallback), `CheckStanding` (does the game find a floor from it), `Place`
  (a rectangle as dropped or edited, made so that the same ray lands it on the floor; idempotent), `PlaceOriginal` (the converter's and the upgrade's: says whether there is a floor, returns the rectangle as it is).
  The converter and the engine's loader of an older path run `PlaceOriginals` for the report and the four authoring fixes; the editor's `Model` runs `Place`, `StandingOf` and `CheckStanding`.
- `Model::ApplyPlacement` is called by `AddObject` and by `NormalizeObject` (after a rectangle changed), inside the transaction, so it is part of the undo step; it also sets the height (a rectangle taller than the
  ray is long gets shorter). Loading never places: a file opens as it is. Editing a line does not move objects: `Model::PlacementProblem` says what the game would not find a floor for (`ResizeableRectItem`
  draws it magenta, its tooltip says why) and Edit > Snap to floor is one undo step.
- **Which platforms count** is one function, `PlatformsMadeBefore` (`ModelMutations.cpp`), used by `StandingOf`, `PlacementProblem` and `ApplyPlacement`: the trap doors and lifts made before the object, by TLV id. An
  object that is added gets an id after all the path's others (`Model::AssignTlvIdIfNone`), so it counts every platform. Platforms are built by one function, `Placement::PlatformsOf`, for the converter and the editor.
- A type is added by one entry in `Placement::RuleFor` (the constructor's rule, with the file and line), one case in `PlacementOf` in `ModelMutations.cpp` (the typed scale and facts), and checks: a spawn dump diff
  (`Source/Tools/placement_baseline/`: `run_spawn_dump.py`, `dump_diff.py`) and `placed_objects_in_game.py` (opt-in, needs the data: it puts every placed type in the editor through its automation socket,
  `add_object`, `move_object`, `get_scene_items` with `standing`, and checks that the game puts it where `StandingOf` says).
- A door the user places gets its bottom 5 below the floor under its middle: Abe's exit from a door is a ray from the TLV's top to its bottom, so where the bottom is changes the y he comes out at, and original doors
  end 5 below their floor most often. A well is only cut down to one position (its picture hangs off the rectangle's top left).
- Sprites are drawn at `StandingOf` (placed types) or `DisplayPlacement` (types the editor does not place) with the starting pose from the TLV's fields (`SpritePlacement.cpp`, `PREVIEW_NOTES.md`).

## LCD text (shared layout)

The text the LCD font draws (scrolling LCD screens, LCD status boards, the gas countdown, the brew machine's counter, the colourful meter's countdown) is laid out by static functions
in `Source/relive_lib/LcdLayout.hpp`, which the game objects call and the editor can call (the files are in `editor_glue_dynamic_crt`; no state, no engine headers). The strings
the screens scroll are the engine's own tables, `LcdMessages.hpp` (there is no message data in the levels: a TLV holds message ids). To show "what this object shows":

- **LCDScreen** (`lcd_screen`, fields `message_id_1`, `message_rand_min_id`, `message_rand_max_id`, AE also `message_id_2` and a switch): `LcdMessages::Get(game, id)` is the string (it starts with 31
  blanks and may hold button codes, `LcdMessages::Preview` writes those out), `LcdLayout::Screen(game, tlv rect, camera x and y as FP, camera offsets (AO), scroll offset 0, 240, true)` gives
  the text's start (`mTextX`, `mTextY`, PC pixels), the right edge (`mMaxRenderWidth`, world) and the window it is clipped to (`mClipWindow`, the TLV's width, 48 high), and
  `LcdLayout::ScreenGlyphs(game, layout, string)` the glyphs (x, y, size, and the part of `lcd_font.png` each shows, from `LcdLayout::Atlas(game)`) from the first word. The sheet is
  `lcd_font.png` recoloured by a palette: `ledfont_1` for the fixed message, `ledfont_2` for the random one (AE: 2 is shown for the random message), flicker is +-40 on each glyph's colour.
  Scrolling is the game's: 3 PC pixels a frame (6 with `LCD_PS1_SPEED`), the message advances a character when the offset passes the first character's width.
- **LCDStatusBoard** (`lcd_status_board`): `LcdLayout::StatusBoardAe(x, y, mudsInLevel, mudsLeftInArea, rescued, killed)` / `StatusBoardAo(x, y, mudsLeft, killed, rescued)` give the rows (text, x, y,
  right edge); x, y are the TLV's top left less the camera, so pass the TLV's and 0 for a view in world space. The numbers are run-time counters; show the TLV's `number_of_muds` or any.
  Red digits (`ledfont_red`).
- **GasCountDown** (`gas_countdown`): `LcdLayout::GasCountDown(game, x, y, seconds)`; **BrewMachine** (`brew_machine`): `BrewMachineCounter(x + 5, y + 10, count)`; **ColourfulMeter**
  (`colourful_meter`): `MeterCountdown(x, y, frames)`. Red digits, except the colourful meter (`ledfont_colourful_meter`).
- Glyphs, row text and clip rectangles are in PC pixels (640 wide) except where `world` is said; the game's `AliveFont::DrawString` calls `LcdLayout::LayoutString` and puts each glyph in a
  primitive, so what the editor gets is what is drawn (`LcdLayoutTests` and the before and after screenshots of every type guard it).

## Tests

- `EditorModelTests` (`tests/EditorModelTests.cpp`): the model and `EditCommand` merging, the
  `ImageStore`, `Selection`, without starting the editor (a mirror observer, invariant checks and a
  seeded random test of thousands of operations with undo/redo).
- `EditorRecovery.*` in `EditorAutomationRecoveryTests.cpp` crash the editor (`EditorProcess::Crash`) and
  start another on the same recovery directory; `RecoveryStoreTests` in `EditorModelTests` cover the
  atomic write and which copies are stale.
- `GridPlacementTests`: the placement maths.
- `EditorAutomationTests` (`tests/EditorAutomation*.cpp`): start the real editor and drive it over a
  socket; `EditorAutomationUndoRoundTripTests.cpp` compares the whole model json before an action,
  after undo and after redo for every undoable action. A test whose editor is still running when it
  ends fails.

```sh
cmake --build build -j5 --target relive-editor EditorModelTests EditorAutomationTests GridPlacementTests
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure -R 'Editor|GridPlacement'
```

## The game node (game_config.json)

`Source/GameConfigDocument.*`, `Source/GameConfigPanel.*`. The mod tree has a "Game" node above the levels. It is the open mod's `game_config.json` (DATA_DRIVEN.md section 13) as a document of its own,
like a level's values (`LevelDocument`): its own undo stack (every edit swaps the whole JSON text, which is small), dirty state (`Game *` on the node and in the dock title), save (a temporary file and a
rename), autosave and recovery copy (kind `game`). Undo, Redo and Save act on it while its panel is what was selected last (`mGameIsCurrent`, as `mLevelIsCurrent`). A mod with no `game_config.json` starts
from the game's (the first data root that has one) and its first save writes the mod's own, which then replaces the game's lists. Keys the editor has no table for are kept as they are.

The panel has tabs: Switches (add, rename, delete only when unused, usages), Story rules (a table: trigger, level, from, path, camera, door id, when, unless, sets, clears, effect; effect is text:
`give <ability> [frames]; go <level> <path> <camera> <movie or -> <x> <y>; door open|closed`), Start and flow (start, menu, credits, entry greeting), Level select, Demos, Movie select (tables) and
Endings (JSON). Everything a click does is a public member taking plain values (`SetCell`, `AddSwitch`, ...) that the automation commands `game_*` call too; a refused edit says why and the table goes back
to the document. Every global switch has an identity (an id kept through renames, undo and redo). The paths' files have the names the switches had at the last save; the change they need is the difference between those names and the names now (`GameConfigDocument::Difference`, applied all at once, so a swap works). An open tab keeps the names it has been given (`EditorTab::GlobalNamesGiven`) and follows every edit, undo, redo and save of the document by the difference (`EditorMainWindow::ReconcileTabNames`, one undo step in the tab); a path opened later starts from the saved names and is brought up to date the same way. Closed path files are rewritten at the save. The rows of the tables are text in `GameConfigRows` (no widgets: `RuleFromRow`, `EndingFromRow`, ... change only the keys the cells stand for, so unknown keys are kept and an unchanged row comes back equal). The Game and Level docks that the mod tree opened hide when a path tab gets the focus and the tree selection is not their node (`HideDocksForTab`).

## Switch fields that take a global name

`SwitchId` (relive_lib/SwitchId.hpp) is a switch field that holds a level switch number or a global switch name. `IReflector::Visit(name, SwitchId&)` and `Visit(name, std::vector<SwitchId>&)` exist, so a TLV
field that changes its type to `SwitchId` is shown with no edit in `EditorMapObjects.cpp` (the three that exist today, the Glukkon's `done_switch`, the AO well's `once_switch` and the bird portal's
`movie_switches`, are reflected with roles). The property row is `SwitchIdProperty`: a drop-down you can type into that lists the game node's names (`EditorTab::GlobalSwitchNames`, set by the window); a
name the game does not declare is shown in red and kept. The editor's own switch id type for links is `SwitchRef` (a number or a name); `ReflectedInt::Kind::Switch` makes the switch machinery see these fields
(`Ref()`, `GlobalName()`). A global name is a use in the Switches panel but is not drawn as a link across the path.

## Colour tables (tints and palettes)

`ColourTables` (`LevelProperties.hpp`) is the editor's copy of a level's or an ender path's `tints` and `palettes`, read by the shared `LevelColours::Read` and written back keeping every other key. The level's tables are part of `LevelProperties` (edited as undo steps of the `LevelDocument`); an AE ender path's own tables are part of `PathProperties` (`mHasOwnTints`, `mHasOwnPalettes`, `mOwnColours`; edited by `Model::EditProperties`, so undo and redo are the model's). `ColoursEditor` is the widget (two tables, every action a public member the automation's `colours_*` commands call); the Level dock and each tab's property column hold one. `Model::ColourInfo()` is the `LevelInfo` that `LevelColours::Tint` looks classes up in (the level's tables, replaced by the path's own where it has them); `ResizeableRectItem::ColouredSprite` asks it for `LevelColours::ClassOf(tlv type)` and lets the shadow zones add on top, and the scene redraws on `OnLevelFactsChanged` and `OnPathPropertiesChanged`.

## Levels of a mod

`LevelList` (the window owns one per game) is the list every level drop-down shows: `LevelRegistry::List` over the game's data root and the open mod (never the registry's own state), read again when the mod's `levels/` changes. `LevelNameProperty` is the property row of a level field (`EReliveLevelIds`, chosen by `PropertyCreator::AddEnumProperty`'s overload); it holds the level by pointer and writes by name (`from_json` of a name), and an unknown name is shown in red. `ReflectedFields::mLevels` has the level fields of an object with where they are (a rename changes them through `RenameLevelInTab`). `ModLevels` (no widgets) makes, finds the uses of and moves out a level folder; `EditorMainWindow::AddModLevel/RenameModLevel/DeleteModLevel` do the operations with the open paths and the game config (`GameConfigDocument::PrepareSave` takes the extra files, so a rename's path files and the config are put in place together).
