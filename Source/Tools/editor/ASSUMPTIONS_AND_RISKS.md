# Assumptions and risks: start here

The review document for the editor / data-driven work on `editor-work` (cut from `bot-gstar-planner`, never pushed). It pulls together the three detailed files, which stay the reference:

- `ASSUMPTIONS_AND_RISKS_ENGINE.md`: model/undo, placement, themes, shared init components, stages 12a/12b.
- `ASSUMPTIONS_AND_RISKS_DATA.md`: sound, story rules, switches, level registry, new game at a mod start.
- `ASSUMPTIONS_AND_RISKS_EDITOR.md`: the editor UI (game node, switch names, tints, mod levels, links).

Where this file and a detailed file disagree, this file is newer (see section 6). Last brought up to date on 2026-12-01 (the merge at 72a007dec: throwable carried by Abe, sack looks as themes, per-section game config merge, the editor's second hands-on round).

## 1. The single biggest risk

**Nobody has played or used any of it.** Every claim rests on headless runs: spawn dumps, 200-frame world hashes, screenshots compared by pixel, `restore_check`, scripted story runs and offscreen GUI tests. No person has played a level, listened to the sound, watched a movie, or clicked in the editor since the early manual look. Windows, MSVC, clang, the Flatpak build and all CI were never run; the dynamic-CRT rule was followed by reading only.

A test copy of the editor is in the UI worktree: `build-ui/user_run2/` (`README.txt` has the launch command and a list of things to try).

## 2. Decisions that need you

Each was taken without you. The detailed file has the code reference.

Engine and data:

1. **Unknown level names become mod levels.** A typo in a door target or a save does not fail at load; it fails later as a missing resource. The editor shows such a name in red but saves it. Alternative: refuse at load, or refuse at save in the editor. (DATA 1, EDITOR 1)
2. **The five AE ender levels keep a built-in folder mapping.** `files_in` is read for mod levels only. Alternative: stub folders written by the converter. (DATA 1)
3. **A level with no tint entry for a class is untinted.** Before, an unknown level got the credits row (AE) or the terminator row (AO) by accident. (ENGINE A)
4. **A mod's `start` in a non-menu level begins a real new game there**, through `NewGame`, shared with the automation's `start`. An explicit `-start` wins over the config. The menus' own new game was left alone; should it use `NewGame` too? (DATA 1, EDITOR 2)
5. **Two fixes went into engine code the original games also run:** the Door "no Abe" guard (`Door.cpp`), and AO hand stones using the TLV's own level. Both are proven unchanged for the originals by hash. Say if you want these treated like the other old engine bugs and reverted.
6. **A door to a destination that does not exist still crashes** (two places, inherited). Should the engine report an error instead? (DATA 1)
7. **Old mods are upgraded in memory on load** (path versions 33 to 35 are one-way), never refused. (ENGINE A)
8. **Placement refuses positions beyond +/-30000** silently. (ENGINE B)
9. **Starting animation names stay duplicated in the editor** for about 14 object types; moving them means rewriting those constructors with the full proof again. (ENGINE A)
10. **Two level checks stay in code:** AO `Abe.cpp:6470` (needs an AO save field) and AO `PauseMenu.cpp:241` (save slot names). (ENGINE A)
11. **Stale converted-file cleanup stays opt-in** (`-clean_legacy_conversion`), as you chose. Old converted data keeps stale files until someone runs the flag.

Editor:

12. **Deleting a mod level moves it to `deleted_levels/`**, never erases.
13. **Renaming a level rewrites every JSON string under a key containing "level" or "from".** A level named under another key is not renamed. Rename is not undoable with Ctrl+Z.
14. **Save together:** saving a path while the game config has unsaved switch renames saves both, and rewrites closed paths that used the renamed switch.
15. **Level names must match `[A-Za-z0-9_]+`.**
16. **Docks show and hide with the tree selection**; a dock you closed comes back on the next click.
17. **FG1 is drawn dimmed by default**; picture budgets are 32 MiB of undo history and 256 MiB decoded, measured on this machine.
18. **Commits carry a `Co-Authored-By` line** (no session line or URL).

Decisions of 2026-11-30 and 2026-12-01 (taken without you; detail in DATA 7 to 9 and EDITOR 5):

19. **The throwable Abe carries is typed.** Sacks, bone bags and boom machines give the PATH's throwable, not their own class (62 of 62 dispensers agree in the originals); a count with no type (infinite throwables, every old save) means "the path's, at the moment of the throw"; a refused pickup of another type does nothing, no motion and no sound (DATA 7). A "no" animation would be a design choice. Not run: a sack of a foreign type in play.
20. **The look of a sack is a theme** (`SackLook`, DATA 8): chosen by the path's throwable or the TLV's `theme`; AO has no bone art (falls back to the object's own look). Three new `AnimId`s at the end; a save's old sack ids are mapped. Accepted by you: AE bone bags differ by 1/255 on SDL3.
21. **A mod's `game_config.json` is laid over the game's, section by section** (`GameConfigMerge`, DATA 9): a section the mod lacks comes from the game, an empty section means none, `global_switches` is a union (the mod's names first). A complete mod file that left a section out on purpose now gets the game's. Reverse: `ResourceManager::GameConfigText`.
22. **Path version 36 drops `map.overlay_id`**; every converted data directory must be converted again to lose it (a file with it still loads).
23. **The Abe save blob grew by 4 bytes in both games** (`mThrowableType`), with no save version bump: old saves load, new saves open in the previous engine. A bump is one line if you want old builds to refuse them. Every hash comparison of Abe across this change must leave the blob out (the classifier in `build-editor/stage11/classify3.py` does it field by field).
24. **Editor, taken for you**: the mod is the unit of work; the settings are tabs; path ids are 1 to 99; dragged link routes are stored in an `editor` block of the path json (the engine ignores it); types that only have a position have no box (`RectUse`, 14 types decided by reading constructors); the animation of objects is on by default; a refused pickup does nothing but Abe's angry word (item 25); the start form copies the engine's meaning of `start`.

25. **Refused pickup: Abe says his angry line, sound only** (DATA, `ThrowableCarry.hpp`, `Abe.cpp` of both games): once per attempt, no event, so Mudokons and Slogs do not hear it; the once-per-attempt flag is not saved (a quickload during an attempt may say it once more); nobody listened to it, only the two ctest scenarios count the sound calls (`EXPECT_PATTERN`/`EXPECT_COUNT` in `run_automation.cmake`).
26. **The AE lever keeps its rectangle** (your decision: "keep the box so we can merge"). Why it is needed and not like Abe's rule: only `Slig::FindLever` of a Slig following a Glukkon reads the rectangle, as an AREA the Slig stands in; none of the 332 original levers matches a position rule of Abe's kind (0 of 332) and 116 of 332 are a fixed zone (`RECT_USE.md`, lever section). Not run: a Glukkon-led Slig using a lever in the game (no script makes one), so that reader is read from the code, not seen. AO's lever has no box.
27. **A mod's `level_info.json` and `theme.json` stay whole-file overrides, and the editor writes a full copy** of the game's file as the start of a mod level's file (levels with no own file show the game's values; Remove override deletes it). The copy goes stale if the game's file changes later (the mod keeps the old values); the game has never been run with a copied file by me; the UI agent's tests check what the editor writes. Example mods for modders were declined.

Earlier questions still open: the dangling path TLV pointer fix, drill save-state fields, the AO well bake default, the AE `visited_*` new-game quirk, guide screenshots.

## 3. Assumptions most likely to bite

- **`SwitchId` converts to a number implicitly.** All engine code compiled unchanged, so a future use can silently do a name lookup in a hot loop. An undeclared global name resolves to "no switch" (reads 0, writes nothing) with no log line. A negative number in a hand-edited file reads as "no switch".
- **109 switch fields were converted; the many-use ones were not read line by line.** One mistake was found by test (the lift Mudokon's lift number) and reverted.
- **Only two numeric level fields were found in saves**, by grep. Another one under a different name would break mod-level saves across sessions.
- **`Model.cpp` keeps unedited path-map keys by a fixed list.** A new key not on the list is dropped when the editor saves. This already happened once (`kills_elum`).
- **Abe is made by a hook just before a camera's objects.** Anything that makes objects earlier sees no Abe.
- **The AO start checkpoint offset** (`-30 * scale`) is not proven for half scale.
- **The Start form copies the engine's parsing of `start`.** If the parser changes, the form and its warnings do not follow.
- **Class names for tints are free strings.** A typo in a mod's key is silently "no tint".
- **The game tests can convert a directory in place.** On 2026-11-30 an agent's ctest ran the engine with the user's `editor_game_data2/ae` as its working directory, and an engine whose data versions differ reconverts there. Fixed for good the same day: a cache option `RELIVE_TEST_DATA_IS_DISPOSABLE` (top `CMakeLists.txt`, text in `CLAUDE.md`); without it `RELIVE_AE_DATA_DIR`, `RELIVE_AO_DATA_DIR` and `RELIVE_EDITOR_ORIGINAL_DATA` are cleared with a warning and those tests pass without running anything. Not enforced: a script (not ctest) that runs a binary in a directory of its own choosing; the proof scripts take the directory as an argument and I used only copies made from `editor_game_data_raw`.
- **Animation of objects costs time and one thing about it is not understood.** The shared 250 ms timer redraws the view's visible rectangle (EDITOR 5 A9); the UI agent saw a hang when the stepping was made faster and did not find the cause; the default speed is the one that was not seen to hang. Nobody measured the cost on a large path.
- **Tint and recolour previews are not proven by pixels.** No tinted preview was compared with a game screenshot (EDITOR 5 batch 2); the tests only check that the preview changes with the table and comes back on undo.
- **The AO pulley rule was never run.** `PulleyInit::Find` (AE `LiftPoint::CreatePulleyIfExists`) has an AE unchanged-proof on three cameras and a unit test; AO lifts use the editor's copy of the rule and no AO game run covers it.
- **`level_info.json` and `theme.json` are overridden as whole files** by a mod, unlike `game_config.json`: a mod level folder with its own `level_info.json` that lacks `tints`, `palettes` or `mudokons` has none of them (DATA 9, last list). A mod that copies a game file and edits one line is fine; one that writes a minimal file loses the rest.
- **Tests that depend on machine load.** `LinkRoute.TheBusiestPathsLinksAreRoutedFast` is a timing test (it failed once when the machine was busy), and one `EditorAutomationTests` test failed once under load without a cause found (it passed on rerun). A red run of these on a busy machine is not evidence of a regression, and a green one does not clear them.
- **The moved game code was proven narrowly.** `BirdPortalInit` and the sine table (BirdPortal constructors, `Dove::VUpdate`), `LcdLayout::GasSecondsFromTimer`, `PulleyInit::Find`, `ShadowZoneColour`, the `StatusLightInit` display rule and `SpriteFx::ApplyMatrix` were each proven by the UI agent on a few cameras; the merge proof (section 4) is the first run over many cameras and found no difference outside the explained ones, but a path the lists do not reach is covered only by those narrow proofs.
- **Game and editor placement agree because they call the same code.** Paired doors still differ by 1 pixel in the placed-objects output; not looked into.

## 4. What the proofs do and do not show

- **"Identical" means identical to the tree before that stage**, each on its own from-scratch conversion. It is not a comparison with the original executables.
- **The camera lists are samples:** 44 AE and 107 AO cameras for hash, pixels and `restore_check`, 200 frames of idle play each. Everything else is covered only by the spawn dump (what is made, not what it then does).
- **The final merge changed every AO hash.** All 107 AO cameras differ only in the continue-point bytes of Abe's save blob (the AO start fix); 15 then diverge after Abe dies, because he now respawns at his start and not at x 0. This was classified line by line, not masked.
- **Small pixel differences (15 to 38 pixels) were called load noise** because a rerun gave 0. A real difference of that size could hide the same way.
- **Unit-tested only:** written tints and palettes for every original level, `files_in` for a mod level, the level numbering, the `SwitchId` json.
- **Gibs were proven with the harness's `spawn`,** not by killing creatures in play.
- **Sound, music and movies were not part of any proof.** The `industrial_machines` flags were never seen to change a sound.
- **Old saves:** 3 AE and 4 AO converted originals were loaded and hashed. No save from a real play session was carried across the path version bumps. Explosion-set quicksaves from before 12a were not checked.
- **The "every camera as a mod start" sweep** shows no crash in 30 frames, not that play works.
- **GUI tests run offscreen:** no real mouse, window manager, HiDPI or native dialogs. A dialog left unanswered is auto-rejected after 1 s, so a wrong prompt reads as "cancelled".
- **The merge of 2026-12-01 (72a007dec) against d0cb39a23** (`REFACTOR_PLAN.md`, last proof section): ctest 46 of 47 (only the 4 known bot failures); every AE and AO hash difference on 73 and 134 cameras classified field by field as Abe's new save field or the sacks' numeric animation id, nothing else; pixels identical except the AE bone bags (1/255, 3 cameras) and one AO camera that differs from itself; 22 gib scenarios identical in pixels; 23 AE and 30 AO converted original saves loaded in both engines (21 AE and all 30 AO load; AE `ATTR0015` and `0019`, saves made in ender levels, abort in both under the harness and are not proven); render test captures identical.
- **The merge of editor-work-data c9d5b302c and editor-work-ui 6e67e1bba** (`REFACTOR_PLAN.md`): ctest 50 of 51 (only the 4 known bot failures); world hashes of the engine before and after on the same data, over 74 AE and 134 AO cameras, byte-identical; `data_version.json` untouched. Not shown: the angry word itself (counted by two ctest scenarios, never listened to), and anything beyond 200 frames of idle play.
- **`TMPDIR` must stay short for the editor tests.** The automation socket lives in `TMPDIR` and a Unix socket path holds 107 bytes: with a long `TMPDIR` every `EditorAutomationTests` test waits 30 s and fails (an hour for the whole run). Not guarded in the test code.
- **Not proven in that merge: speed.** The render test ran while the machine had a load average of 5 to 6; the merged tree is not shown to be as fast as the old one (best of three: 31 of 60 scenes 10 to 40 % slower, in OpenGL scenes too, so more likely the machine than `SpriteFx::ApplyMatrix`). Measure again on an idle machine.
- **Proof scripts live in `build-*/`, outside git.**

## 5. Bugs found and left alone

All exist in the tree this work started from.

- **Dangling path TLV pointer (use after free):** `BaseAliveGameObject::GetPathTlvId()` after a path's TLVs are reloaded. A real quicksave in that state could read freed memory.
- **`AO::Well` counter after a restore:** `restore_check` fails on 9 AO cameras with wells.
- **AE `mudomo_vault` 1:10 / 1:4 and `mudanchee_vault` 14:7** fail `restore_check`.
- **Saving right after an ending crashes** (`QuikSave.cpp:1425`).
- **AO: dying before touching any continue point after a menu or level-select start** restores an empty checkpoint. Fixed only for the new mod start.
- **AO Lines well to the temple, and the AO Board Room door,** abort in the starting tree (movie lookup by name / null movie name).
- **AE second new game keeps `visited_*`.**
- **66 AE and 27 AO cameras cannot be started by the harness** (missing resources), plus three AO menu and credits screens.
- **Pend warnings** for animation ids 24 and 690 at `rupture_farms_return` 7:5; AE has no Meat_Gib animation.
- **AO `monsaic_lines` 1:1 lift draws differently run to run.**
- **Four `relive_lib_tests` fail** (BotFart x3, BotVault x1): the bot branch's own state.
- **AO `paramonia_temple` 2:11 fails `restore_check` on `AO::Meat`** and AO `monsaic_lines` 1:16, `paramonia` 9:2, `paramonia_temple` 6:5, `paramonia_temple_escape` 9:10, `scrabania_temple` 4:2 on `AO::Well`: all the same on the reference.
- **AO `stock_yards` 4:8 differs from itself at frame 60** (19,774 to 24,562 pixels between two runs of the same binary).
- **AE saves made in an ender level (`ATTR0015`, `ATTR0019`) abort on load** in the harness, in the old engine and the new (a missing pend / signal 11).
- **Save version:** base commit d5de33166 added `prev_input_raw` without a save version bump.

## 6. Entries in the detailed files that are out of date

- DATA 1 and 5 say the editor has no name-or-number switch field, a fixed 28-level drop-down and no Start form. All three are built (EDITOR file, `EDITOR_GUIDE.md` 3c to 3f).
- DATA 2 says the default `Visit(SwitchId&)` is in use. The editor's `SwitchIdProperty` replaced it.
- DATA 5 says a mod-start position was tried in AO only. The UI agent's tests also ran an AE start with x/y, half scale and `at`.
- ENGINE C says the editor does not edit tints or palettes. The Level node now has both tables, and previews show tints (not palette swaps).
- DATA 7 says only the AO blob grew by 4 bytes. The AE blob grew too (4 bytes; the new enum also shifts the bytes after it by alignment), measured field by field in the 2026-12-01 proof; AE hashes also differ in Abe's blob.
- DATA 7 lists a failing `ModTreeDoubleClickOnTheFarRightOfALevelRow...` test; it was a harness timing problem and passes (46 of 47 ctest tests pass).
- ENGINE E lists the mod-tree double-click test as failing. It was a harness timing problem and passes now; the residual risk is in EDITOR 3.

## 7. Known gaps for modders

- A mod's menu can only be the original screens; `menu_level` and `credits_level` only say which levels count.
- The story state machines (game enders' steps, FeeCo door timing, AO Shrykull blocks) stay code; the rules, endings and switches around them are data.
- A mod level has no music, sound environment or tints unless its `level_info.json` lists them.
- Two mods defining the same level name share one level.
- The converter, original menu and demo tables and `MapWrapper::ToAE/ToAO` are original-levels-only.
- Editor: palette swaps, gib and particle tints are not previewed; the mod tree lists only the mod's own levels; no "Pick in view" for the start position.
- The bot was not checked against mod levels or named switches.

## 8. Cleanup done (2026-12-01) and still to do

Done on your approval: the reference worktrees (`alive_reversing-ref`, `alive_reversing-editor3-base`) and every lettered data copy `editor_game_data_*` except `editor_game_data_raw` and `editor_game_data_w` (my reference data) were removed; your AE converted data was replaced by a fresh conversion, and the old one is kept at `/home/snake/dev/editor_game_data2/ae_converted_old`. The proofs after this point therefore compare the merged engine with a copy of the engine of 23a4ea717 (`build-editor/stage11/relive_ref_23a4`) on the same data, not with the original tree.

Still to do:

- Nothing of mine is left but `editor_game_data_raw`, `editor_game_data_w` and the proof files in `build-editor/stage11` (several GB: delete when the review is done).
- Branches `editor-work-ui` and `editor-work-data` are fully merged into `editor-work`.
