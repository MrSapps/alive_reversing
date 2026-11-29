# Robustness tests: undo, redo and the views staying equal to the model

## What they cover

**`ModelRandomReal.LongRandomSequencesOnRealPathsOfBothGames`** (`tests/EditorModelTests.cpp`, no GUI). From a seed, on real paths (given at configure time with `-DRELIVE_EDITOR_FUZZ_PATHS=<json>:<json>...`, or at run time with `EDITOR_FUZZ_PATHS`; the switches fixture is always run) it applies random transactions of one to four operations of every kind the editor makes: objects added (every registered type of both games), removed, moved (groups with lines), resized by edges, rectangles set; every reflected field type changed through the object's json (ints, bools, enums, strings; themes are left out, see below); collision lines added, removed, moved, an end moved, links set; a camera's properties and its name and id; the path's properties; the map size; a switch connected or disconnected (`SwitchConnect`); one transaction in ten rolled back. They are mixed with random undo and redo. After EVERY step:

* the model's invariants (objects inside the map, at least the minimum size, one camera per cell; a created or edited line inside the map with its length recalculated, links to lines that exist), relaxed for what a loaded file may have until it is edited (see "Findings");
* the **shadow model** built only from the observer notifications (`MirrorObserver`) equals the real model: a view that listens cannot drift;
* nothing selected that is gone (a selection tracked as a tab tracks it) and every selected object is in the model.

Every 40 steps **save -> load -> save is byte stable**. At the end: redo everything and note the bytes, undo everything and the bytes are the start's, redo everything and the bytes are what they were before the undo.

**`EditorRandomGui.RandomOperationsKeepWhatTheViewsShowEqualToTheModelAndSurviveAKill`** (`tests/EditorAutomationRandomTests.cpp`): the same through the real editor, as a user would: add, move (the model's move command), delete, property through the panel (`xpos`), connect, disconnect, undo, redo, tab switches (the other tab opens and the first one's model is unchanged), save then close then open again (same model). After every step: the scene's map objects and lines equal the model's (type and rectangle), every link ends at an object of the model, every id the Switches panel lists is held by a field of the model. At the end the autosave copy is waited for, the editor is killed, a second editor recovers it and its model equals the one before the kill. ASan stays on in all of it. Not covered: level-node edits (they need a mod; `EditorLevel.*` covers edit, undo, save and recovery of a level), drags with the mouse (`EditorUndoRoundTrip.*` and `EditorAutomation.*Drag*` do those).

**`ModelMemory.AMoveOfOneObjectKeepsOneObjectInTheEditAndTheHistoryDoesNotGrowWithThePath`**: an edit of one object keeps at most two objects (not the path's).

## How to run

```sh
# in ctest (EditorModelTests and EditorAutomationTests run them with small numbers: 150 steps per path, 60 GUI steps)
# a long run: more steps, other seeds, other paths
EDITOR_FUZZ_STEPS=100000 EDITOR_MODEL_TEST_SEED=7 EDITOR_FUZZ_PATHS=/data/ae/relive_data/ae/levels/mines/4/path.json:/data/ao/... \
  build/Source/Tools/editor/EditorModelTests --gtest_filter='ModelRandomReal*'
EDITOR_GUI_FUZZ_STEPS=1000 EDITOR_GUI_FUZZ_SEED=3 build/Source/Tools/editor/EditorAutomationTests --gtest_filter='EditorRandomGui*'
```
Each path takes the seed, then the next path seed + 1 and so on; the seed and path are printed (`[fuzz] <path> seed <n> steps <m>`) and are in the trace of a failure with the last twenty operations. The seed of the GUI run is printed as `[gui fuzz] seed <n>`. A step costs 10 to 80 ms on the biggest paths (a full `ToJson` and the mirror check each), so 150 steps on four paths take about 40 s.

Runs made for this file: seeds 101, 202 and 303 with 1200 steps on brewery 17, board_room 6, mines 4, rupture_farms 15 and the fixture (15 paths x 1200 steps, no failure); seeds 20261129 .. 20261132 and 7 and 12345 on the same paths at 150 to 800 steps; GUI seeds 11, 22, 33, 44 with 150 steps and the default with 60 (no failure, ASan clean).

## Findings

1. **A new themed object had no theme** (seed 20261129, `mines/4`, step 239, found by save -> load -> save): an object added with an empty `theme` (falling item, lever, ...) was saved with `"theme": ""` and loaded back as the level's theme (`ThemeSelection`, the upgrade of older files), so the model and the file disagreed until the next load. **Fixed**: `Model::AddObject` gives a themed type with no theme the theme the loader would give it. Themes are left out of the random string edits since an arbitrary string is not a theme (the drop-down picks from what is on disk; `ThemeProperty` keeps an unknown name and marks it).
2. **Real data breaks rules the model keeps for what it makes** (seeds 20261130, 20261132; not bugs): an object that a file lists in a camera other than the one that holds its middle (the game lists a TLV in the camera the original data says; only a change of the rectangle moves it, `Model::EditObject`), a line whose length is not |dx + dy| (original lengths), lines outside the map, and in the AO board room 6 a line that is its own neighbour. The invariants of the test apply to those only for what an edit made (`Harness::SetCheckCamera(false)` for loaded files); the loaded ones are kept as they are until edited.
3. **Signed overflow in the game's fixed point maths** (seeds 20261129 `mines/4`, 103, 204; UBSan, not a test failure): `Source/relive_lib/CollisionRaycast.cpp:60` (`Fixed_24_8 operator-`) overflows for extreme operands when placement casts a ray against a line that the random edits made almost vertical and very long. It is the game's own function (the original wraps on the PlayStation; here it is undefined behaviour). Not changed: shared game code; no effect seen beyond the report. Listed for the first agent.
4. The existing `ModelRandom.*` test (a fresh path, 3000 operations) and `EditorUndoRoundTrip.*` stay.

## Memory (measured 2026-11-29, Debug + ASan build, so about 2 to 3 times a release build)

* Ten biggest AE paths open in tabs at once (`audit/tour/t_memory.py`): the editor starts at 64 MiB; each tab adds 25 to 120 MiB (mines 4: +314 MiB for the first, the rest 25 to 120: the camera pictures held as pixmaps in the `ImageStore`, 2 to 5 MiB of PNG on disk per path becoming 22 to 44 cameras of 368 x 240 pixels and more); **ten tabs: 790 MiB**.
* The `ImageStore` budget (32 MiB, `kImageHistoryBudgetBytes`) is for images that **only the undo histories** hold (a camera picture that an edit replaced); the pictures a model shows are always in memory and are not part of the budget. So the budget cannot be what bounds ten open paths: they are bounded by the paths. The history is what the budget protects.
* Undo history after edits (`audit/tour/t_memory2.py`, ASan quarantine off): 2000 edits of one object on mines 4: RSS 148 MiB after opening, +68 MiB after the first 500 edits, +19 for the next 500, +8, then +0 (the first edits fill caches of sprites and the property panel); undoing 1000 of them: no change. Every edit keeps at most two objects (`ModelMemory`). **Nothing grows without bound that this measured.** With the default ASan quarantine the same run grows about 200 KiB per edit up to the quarantine's 256 MiB limit: that is freed memory ASan has not reused yet.

## Memory after the global decoded-picture budget (measured 2026-11-29, `audit/tour/t_memory3.py`)

Ten biggest AE paths open in tabs, Debug + ASan with the quarantine off (`quarantine_size_mb=0`; ASan still inflates heap numbers about 2 to 3 times compared with a release build). "Before" is the same binary with `RELIVE_EDITOR_EAGER_PICTURES=1`, which decodes every picture at open and never drops any (the old behaviour). Before this change every shown picture was held and the budget covered undo history only.

| | before (eager) | after (lazy, 256 MiB budget) |
|---|---|---|
| decoded pictures after ten tabs (store accounting) | 264.3 MiB (451 pictures) | 12.3 MiB (21; the tab on screen only) |
| RSS after ten tabs (quarantine off) | 463.6 MiB | 208.1 MiB |
| after scrolling the last path end to end | 264.3 MiB decoded | 18.2 MiB decoded |
| open time of the biggest path (mines 4, 44 cameras) | 1.37 s | 1.74 s (one run; 1.10 s in the first measurement: noise is about 0.3 s, so the same) |

What held the memory per path before: the camera pictures (368 x 240 x 4 = 345 KiB each, so 15 MiB for 44 cameras), plus up to four layer pictures per camera and the masked copy `CameraLayersItem` kept per camera; sprites are 0.7 to 0.9 MiB for the whole editor (shared); the model keeps no copies of the image bytes (undo steps hold handles). The decoded budget bounds the pictures; the rest of the RSS (Qt, scene items, ASan metadata) is per object and is not a picture. Tests: `ImageStoreDecodedBudget.*` (store accounting, sharing, tab switch, placeholder, unsaved edit survives eviction, moved files) and `EditorMemory.*` (a 24 camera path scrolled end to end stays within a 5 MiB budget, a left tab holds nothing decoded and gets its pictures back, an edited picture survives a budget of zero and is saved).

## Modals and the automated editor (2026-11-29)

A modal that nobody answers used to hang an automated editor inside `exec()` (found: the "overwrite existing camera image?" box under `set_camera_image`). Now every modal goes through `Source/Dialogs.hpp`. Normally each function is the Qt call it replaces. With `--automation-socket` the watchdog is on (1000 ms, `set_dialog_timeout_ms` changes it): a modal that no automation command has touched for that long is rejected (a box counts as Escape: Cancel, else No), and the command that opened it returns `ok: false` with `not answered, closed by the watchdog: <dialog>`. Every command counts as activity, so a test that answers a dialog by clicking its widgets (the existing way) is unaffected. Test: `EditorDialogs.AnUnansweredDialogMakesTheCommandFailWithinAFewSeconds`.

Audit of every modal in `Source/` (all through `Dialogs`, none left raw; `grep -n "\.exec()\|QMessageBox::\(critical\|warning\|question\)\|QFileDialog::get\|QInputDialog::get" Source/*.cpp` finds only `Dialogs.cpp`):

| Where | What | Automation | Could become non-modal later |
|---|---|---|---|
| `EditorMainWindow` close/quit prompts (Save/Discard/Cancel, "Close without saving?"), level save prompt | `ExecBox`, `Question` | answered by clicking its buttons; unanswered: Cancel | yes (a banner with the buttons) |
| `EditorMainWindow` errors (could not write, key missing from json, bad modinfo, recovery copy unreadable, AO/AE paste, Play from here errors) | `Critical`/`Warning` | unanswered: closed, command fails | yes (status bar / toast; the Play errors are already results of a process) |
| `EditorMainWindow` Open path/mod, Play settings (file and directory pickers), autosave settings, New path size/id/game (`GetInt`/`GetItem`), New mod, About | file/input dialogs, `Exec` | closed by the watchdog, command fails; tests drive them with clicks or use `open_path`, `new_path` | file pickers no (OS dialogs); the small value dialogs could become docked forms |
| `EditorMainWindow` About Qt | skipped under automation | none | no |
| `EditorTab` save as (file picker), overwrite camera files, "select two lines", save failed, Transparency, Map size, Add object | `SaveFileName`, `Question`, `Critical`, `Exec` | as above | Add object and Map size could be non-modal panels |
| `CameraManager` (camera editor `Exec`, overwrite camera image, invalid image, no free ids, id in use, image file picker) | modal | as above; `set_camera_image` reports the unanswered overwrite box as an error | the overwrite question could be a result of the command (replace flag) |
| `ModTreeWidget` new level/path (`GetText`, `GetInt`), duplicate errors, camera editor, context menu | modal | as above | yes |
| `EditorGraphicsView` / `LinkOverlay` context menus, dropped image errors, Edit camera | `ExecMenu` closes the menu | as above | menus are the Qt idiom; keep |
| `NewModDialog` pickers and validation warnings | modal | as above | validation could be inline |
| `ProgressDialog` (conversion, runs the work in a thread and closes itself) | `Exec(dialog, exempt)` | never closed by the watchdog | yes: a progress bar in the status bar |
| `EditorMainWindow` fatal error box (Unrecoverable error, ends the process) | `Critical` | same watchdog; the handler exits afterwards | no |
| `RecoveryDialogs`, `ColourPickerProperty` | `open()`/shown, not `exec()` | clicked like any widget | already non-modal |

The "could become non-modal" column is for the nested-loop rule in CLAUDE.md; nothing was rewritten.

Also in this round: the `ModTreeDoubleClickTogglesLevelAndOpensPathWithoutDuplicating` failure (one full-suite run, not reproduced since: 50 runs alone and 6 full suites at once with four busy loops, 130 tests each, 0 failures). The failing run's log shows the first double-click on the level row had no effect and the second took it (`expanded` was true after the first, false after the second). `click_tree_item` aimed at `columnViewportPosition + columnWidth - 10`, which lies outside the viewport when the column is wider than it (a window still being laid out, a horizontal scrollbar): such a click hits no row and is silently lost. It now clamps the point into the viewport and runs `doItemsLayout()` first. This is the cause that fits the log; it is not proven by a reproduction.

## The game node (2026-11-29)

* `GameConfigDocument.RandomOperationsKeepTheInvariantsAndUndoAllTheWayBack` (model test, 20 seeds x 150 operations): add, rename, delete, use in a rule, remove a rule, undo, redo, save and reload. After each: switch names valid and unique, every name a rule or an ending uses is declared, a save reads back as the document; undoing everything gives the starting document.
* `EditorRandomGui.RandomGameConfigOperationsKeepTheTablesEqualToTheDocumentSaveRoundTripAndSurviveAKill` (the real editor, `EDITOR_GUI_FUZZ_SEED`, `EDITOR_GUI_FUZZ_STEPS`; default 80 steps): the same operations plus rule cells with right and wrong text (a wrong one is refused and the table goes back), list cells, the flow, endings; after each step every table and the flow widgets show what the document has, the file after a save is the document; then autosave, a kill, and the recovery brings back the document as it was (modified). 6 seeds x 200 steps run without a failure.
* `EditorGame.*`: the game node as a document (undo through the real Undo action, dirty marker on the node, first save writes the mod's file), a rename that changes the open path's tab at once and the closed paths' files when saved, and the switch field (a name from the list, a number, nonsense refused, an undeclared name kept; the overlay tag and the Switches panel row show the name).
* Found while writing them: the editor's own `SwitchId` class had the name of the new relive_lib type (renamed `SwitchRef`); `std::vector<SwitchId>` fields have no element to reflect when empty (the reflection records the list's label in `ReflectedFields::mSwitchLists`); the mod tree's first child is now the game node (tests that took `children[0]` as the level take `[1]`).
* Renames (a switch keeps an id; the files have the names of the last save and a save applies the difference): covered by `EditorGame.APathOpenedAfterARename...`, `AnUndoOfASavedRename...`, the random tests above (the open path follows every rename, undo and redo; a closed path file has the current name after a save) and a model test of the difference (swap, undo after save, rename and back). Left: a path tab saved before the game config is saved and then closed, followed by an undo of the rename, keeps the new name in its file; a recovered game config does not know what was renamed before the crash.\n* The shipped `game_config.json` of both games (AE 15 rules and 4 endings with their screens, AO 2 rules and its lists, copied from a reconversion into `tests/fixtures/game/`) go through the tables: every rule, ending, step and list row comes back equal (`GameConfigRows.*`), and in the real panel every cell set to its own text changes nothing (`EditorGame.TheShipped...`). `RELIVE_EDITOR_SHIPPED_CONFIGS` (colon separated files) adds the converted data of the machine.

## Tints and palettes (2026-11-30)

* `Colours.*` (model): a level's tables round trip with every other key and every unknown class kept; an emptied table is `{}` where the file had the key and a file that never had one gets none; an ender path's own tables replace the level's key by key (`Model::ColourInfo`); a level document edits them as undo steps and saves them.
* `EditorColours.*` (the real editor): the Level panel's tables (add, colour, class, palette, refusals with a reason, the whole history undone and redone, the file after a save); a pixel check that the slig preview goes dark when its class gets a tint, is untouched by the tint of another class, and comes back on undo and goes again on redo; an AE ender path's own tables (marker, edit, undo, taking the colours away shows the level's read only, giving them back copies them); a path that is no ender path has no tables. `EditorRandomGui.RandomColourTableOperations...` (6 seeds x 200 steps): after every step the tables show what the level has and a save writes them with the unknown keys kept.
* `DataDriven.TheKnownTintClassesAreUnique...` (relive_lib): `LevelColours::KnownClasses` lists every class the converter writes for any level of either game, and every class `ClassOf` gives is known.
* **Gap: palettes.** The editor shows and edits the palette table but its previews do not apply palette swaps: the sprites are the converted pictures (full colour), not paletted ones, so a palette file chosen for a class (the Stock Yards' slig and mine) changes nothing in the view. Only the tints are previewed. Making the previews show a swap needs the animation's palette (the converter's `.pal`) applied to the picture's indexed colours, which the converted data does not keep.
* **Gap: class of an object.** `LevelColours::ClassOf` knows the classes of 25 TLV types. An object whose class the engine chooses by something other than its TLV type (gibs, the dove's and rock's effects, particle bursts) has no preview tint: they are not placed objects.
