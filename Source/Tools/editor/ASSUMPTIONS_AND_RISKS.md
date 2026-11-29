# Assumptions and risks: start here

The review document for the editor / data-driven work on `editor-work` (cut from `bot-gstar-planner`, never pushed). It pulls together the three detailed files, which stay the reference:

- `ASSUMPTIONS_AND_RISKS_ENGINE.md`: model/undo, placement, themes, shared init components, stages 12a/12b.
- `ASSUMPTIONS_AND_RISKS_DATA.md`: sound, story rules, switches, level registry, new game at a mod start.
- `ASSUMPTIONS_AND_RISKS_EDITOR.md`: the editor UI (game node, switch names, tints, mod levels, links).

Where this file and a detailed file disagree, this file is newer (see section 6).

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
- **Save version:** base commit d5de33166 added `prev_input_raw` without a save version bump.

## 6. Entries in the detailed files that are out of date

- DATA 1 and 5 say the editor has no name-or-number switch field, a fixed 28-level drop-down and no Start form. All three are built (EDITOR file, `EDITOR_GUIDE.md` 3c to 3f).
- DATA 2 says the default `Visit(SwitchId&)` is in use. The editor's `SwitchIdProperty` replaced it.
- DATA 5 says a mod-start position was tried in AO only. The UI agent's tests also ran an AE start with x/y, half scale and `at`.
- ENGINE C says the editor does not edit tints or palettes. The Level node now has both tables, and previews show tints (not palette swaps).
- ENGINE E lists the mod-tree double-click test as failing. It was a harness timing problem and passes now; the residual risk is in EDITOR 3.

## 7. Known gaps for modders

- A mod's menu can only be the original screens; `menu_level` and `credits_level` only say which levels count.
- The story state machines (game enders' steps, FeeCo door timing, AO Shrykull blocks) stay code; the rules, endings and switches around them are data.
- A mod level has no music, sound environment or tints unless its `level_info.json` lists them.
- Two mods defining the same level name share one level.
- The converter, original menu and demo tables and `MapWrapper::ToAE/ToAO` are original-levels-only.
- Editor: palette swaps, gib and particle tints are not previewed; the mod tree lists only the mod's own levels; no "Pick in view" for the start position.
- The bot was not checked against mod levels or named switches.

## 8. Cleanup still to do

- Throwaway worktrees: `/home/snake/dev/alive_reversing-ref`, `/home/snake/dev/alive_reversing-editor3-base`.
- Data copies: `/home/snake/dev/editor_game_data*` (many, several GB each); keep `editor_game_data_raw`.
- Branches `editor-work-ui` and `editor-work-data` are fully merged into `editor-work`.
