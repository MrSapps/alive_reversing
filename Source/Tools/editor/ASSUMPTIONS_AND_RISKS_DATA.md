# Assumptions, decisions and risks: the data-driven branch (`editor-work-data`)

Written by the data-driven agent for the user's final review. Ordered by risk, highest first. Each bullet has where it is encoded or written down. `DDM` is `Source/Tools/editor/DATA_DRIVEN.md`. Everything was run headless (offscreen SDL, dummy audio, Linux Debug with ASan) and judged by world hashes, state dumps and logs: nobody played it, listened to it or looked at the pictures except where a screenshot is named.

## 1. Needs the user's decision

- **Should a level name nobody declared be an error or a new level?** Today ANY json that names an unknown level (a door, a save) makes a mod level (`LevelRegistry::FromName`, `from_json(EReliveLevelIds)` in `LevelRegistry.cpp`). A typo therefore does not fail at load: it fails later as a missing resource when the level is loaded. The config and the automation use `Find` instead (`StoryRules.cpp` `LevelFromJson`, `Automation.cpp` `LevelFromName`). Chosen so the editor never loses a level it does not know (DDM 13.13 (a)).
- **The five AE ender levels' folder mapping is built in** (`kOriginalLevels` in `LevelRegistry.cpp`), and `files_in` in `level_info.json` is read for mod levels only. The alternative (stub folders written by the converter) was rejected: every tool listing `levels/` would show empty levels, and old data would need reconversion (DDM 13.13 (a) "DECISION"). Agreed in the coordinator's message, not by the user.
- **The stale converted-file cleanup (`-clean_legacy_conversion`) stays opt-in, default off, not wired into the editor/UI conversion path.** The user's choice (DDM 13.12). Consequence: data converted by an older converter keeps stale files unless a person runs the flag.
- **How a mod says "new game here".** `start` of `game_config.json` that is not the menu or credits level now begins a new game (DDM 13.15, `NewGame.cpp`, `Engine.cpp` `mNewGameStage`). I decided: both switch ranges are cleared, the camera default or `x`/`y`/`at`/`scale` places Abe, a checkpoint is taken at the start. The menus' new game was left alone (it does the same things in its own order, `MainMenu.cpp`). Open: should the menu's new game use `NewGame` too?
- **A door whose destination does not exist crashes** (no validation): `Abe.cpp:7042` (AE, target door id) and `Map.cpp:242` (AE, path 0). Inherited from the original game, reachable in a state play never produces (DDM 9). Open: should the engine report an error instead of crashing?
- **Level numbers.** Mod levels are numbered from 3000 in name order for one set of data and mods; a number is only good for one session (`LevelRegistry.hpp`). Anything that stores a level as a number outside the two save fields I found would break across sessions (see 3.).
- **The editor's level drop-down is still the fixed 28** (`ReflectedEnumProperties.hpp`); the UI agent builds the widget (DDM 13.13 (a), `LevelRegistry::List`).

## 2. Assumptions that carry real risk

- **`SwitchId` converts to `u16` implicitly** (`SwitchId.hpp`: `operator u16`, `SwitchId(s32)`). Every engine use compiled unchanged, which is also the risk: a future use can silently call `Resolve()` (a name lookup) in a hot loop, or pass a name-less 0xFFFF where a switch is expected. A negative number of a hand-edited file reads as 0xFFFF (`kNoSwitch`); the converted data has none. A name nobody declares resolves to `kNoSwitch` (reads 0, writes nothing) with no log line at the use.
- **The editor must not call `SwitchId::Resolve`**: it links no name registry, so it is a link error. Only `ModelMutations.cpp` and `GlukkonInit.cpp` touch a switch there (use `mId`/`mName`/`IsSet`).
- **`IReflector::Visit(SwitchId&)` default** shows the number as a plain `u16` and a name read-only (`EditorMapObjects.hpp`). The UI agent replaces it; until then a named switch cannot be edited in the editor.
- **Global switches** are ids 256 to 511, declared by name in `game_config.json` (`SwitchStates_DeclareGlobals`, `SwitchStates.hpp`). A wholesale change of the declared names between a save and a load is not handled except by the by-name save (DDM 13).
- **AO checkpoint at a start** (`NewGame::Finish`, AO branch): the start is made the continue point (camera, path, level, top left = Abe's start less 30 at his scale, flip) before `SaveCheckpoint`. Reason: AO's respawn goes to the continue point and restores the checkpoint over what the dying Abe worked out (`Abe.cpp` Motion_61 states 0 and 1). The `-30 * scale` follows state 1's `+30 * scale`; not proved for half scale.
- **`NewGame::Finish` default position** for a config start is the automation's: AE camera + (184, 60), AO + (448, 180), then Abe falls. `at: "continue_point"`/`"start"` put him in the middle of the TLV's rectangle on its bottom; the scale of a continue point is copied, a start controller has none (`NewGame.cpp`). Tried in one AO camera each; the AE keys were not tried.
- **`mBeforeCameraObjects`** (`BaseMap.hpp`, both `FinishLoadCamera`s) runs once before the camera's TLV objects exist and makes Abe there, because his constructor reads the loaded path. If a future change makes objects before that point, they see no Abe.
- **Door with no Abe** (`Door.cpp`): "no Abe" means "not in the door"; `TrainDoor::VUpdate` treats it as "Abe left". No other object was guarded: the new game makes Abe instead.
- **A start in a level clears `SwitchStates_ClearRange(0, kTotal - 1)`** in `Engine::Game_Run`. `Engine::Init_GameStates` clears only 0 to 255 (the globals are zero by static init), so a second game in one process (not possible today) would keep globals.
- **Tints and palettes absent from a level's data mean "no tint"** (127 each) and a level the object tables do not know takes the table's terminating default row (`LevelColours.hpp`, `SetTint`); not mine (Stage 12b) but a mod level relies on it.
- **AO hand stones use the TLV's own level** (`AliveLibAO/Abe.cpp`, the stone's cameras): the old code converted to the original `LevelIds` and back. A stone naming a mod level was run once (Rupture Farms return 1/1 to a mod level).
- **Level info of base data is upgraded in memory** for data converted before (`PathMeta::UpgradeLevelInfo`, `UpgradePath`, marker `story_switches` = 2): assumed that data converted by an older converter equals what the upgrade makes. Proven for the cameras and levels I ran, by conversion-vs-upgrade compare of AE 6562 files (DDM 13.12), not for every mod.

## 3. Unverified claims and what was only unit-tested or not run

- **The switch fields**: 109 `SwitchId` fields. For the 108 that are switches I read the engine use of those with few uses (`mPasswordSwitchId`, `mLaunchGrenadeSwitchId`, `mDeathSwitchId`, `mAngrySwitchId`, the timers, the Glukkon ones, ...); the many-use ones (`mSwitchId` and the multi-switch inputs) I did not read line by line (DDM 13.5). The role table (`SWITCH_ROLES.md`) lives on `editor-work-ui` and I did not check it.
- **Numeric level fields in saves**: I found two (`AnimatedObjectSaveState`/`EffectBaseSaveState` `level`) by grepping `s16`/`u16` names with "level". A numeric level in another integer type or under another name could exist (`AESaveSerialization.hpp`, `LevelRegistry::SaveNumber`).
- **Unit test only**: the `SwitchId` json (`DataDrivenTests.cpp`), the registry, `List`, `ParseStartSpec`, the level numbering, `SaveNumber`/`LoadNumber`. `files_in` for a mod level was only unit-tested, not run in a game.
- **Not run**: a Windows or MSVC or clang build (the dynamic CRT rule of `CLAUDE.md`: `LevelRegistry.cpp` was added to `editor_glue_dynamic_crt`; the implicit `SwitchId` conversions and braced `s16` arrays in `Bot/GameView.cpp` are narrowing warnings in GCC and errors elsewhere, I cast them); the editor with a named switch or a mod level in the UI; the pause menu's save in a mod level by key press (the automation's `save_game` was used); AO `save_game` after the menu; a mod `game_config.json` with `rules` (`on_arrive`, `on_camera`) in a level started by `NewGame`; real audio and pictures (hashes and state only; the purple light of the Board Room was never proven by state, DDM 14.6).
- **Proof noise**: `loading` and `script_frame` of `dump_state` differ between two runs of one binary; I compared without them. `restore_check` messages carry random hash numbers; I compared the verdict words only. The world hash skips lines the script `cmp_hf5.py` lists (flags bit 4, statics, Abe save raw, order lines): the comparison is "identical by that script", not every byte of memory.
- **Proof set**: the camera list is 18 AE + 24 AO cameras (one per process), `restore_check` ran on 40 to 43 of them, the story scripts are the ones named in DDM 13.10 and 13.14. Other cameras were covered by the spawn dump (what the level data makes), not by a hash of their play.
- **The sweep** (every camera as a mod start, 30 frames) proves "does not crash in 30 frames", not that play works.
- **Old saves**: 3 converted AE originals and 4 AO ones were loaded and hashed; a mid-ending old save was crafted from a new save (DDM 13.13 (c)), not taken from a real old game.

## 4. Pre-existing bugs found and not fixed

- **A door's destination is not validated** (see 1.): `g1_0` and `h13_0` crash in the start commit's tree too (DDM 9).
- **AO: a game with no continue point touched** has an empty checkpoint: the menu's new game takes none (no `SaveCheckpoint` in `AliveLibAO/MainMenu.cpp`), so dying before touching one restores nothing sensible. The original's first camera has a continue point, so play does not meet it; a level-select start in the middle of a level might. Fixed only for `NewGame` (see 2.).
- **`save_game` right after an ending crashes** in both trees (`QuikSave.cpp:1425`, `gAbe` null) (DDM 13.13 (c)).
- **`hash_log` with `start` repeated across AO level changes** is a use after free on a stale TLV (`repro/ao_hash_log_use_after_free.txt`); my proofs run one camera per process because of it.
- **AO Board Room door with a null movie name** aborts the start commit's tree (`repro/ao_board_room_door_null_movie_name.txt`); this tree passes strings (DDM 14.7).
- **66 AE and 27 AO cameras cannot be started** (missing resources: the spawn dump's `*_failed.txt`; the same cameras abort under the automation's `start`). Also AO `credits 1 25`, `credits 1 26` and `menu 1 23` abort under `start`.
- **`restore_check` fails** for the AO `Well` counters (10 cameras) and AE `mudanchee_vault 14 7`, in the old tree too (`PLACEMENT_REVIEW.md` 12, 13).
- **`industrial_machines` flags** (`level_info.json` `sound_environment`) were never seen to change a sound in any run (DDM 14.7): the code replacement is one-to-one, the effect is unproven.

## 5. Known gaps for modders

- **No editor UI** for: a name-or-number switch, the level list including mod levels, the game node's Start form (the UI agent's to-do is in DDM 13.5, 13.13 (a), 13.15).
- **Original-only places** for a mod level (they use the original game's level numbers): the converter, `PathData` camera and demo names, `OriginalMenuTables`, the menu's demo list; mod menus cannot be built from them. `MapWrapper::ToAE/ToAO` is `ALIVE_FATAL` for a mod level (`MapWrapper.cpp`).
- **A mod level has no music or sound environment record unless its `level_info.json` says so** (defaults: none, DDM 14.1); no tints unless it lists them.
- **A mod's menu** can only be the original screens (`MainMenu`, `CreditsController`, `PauseMenu` camera numbers stay code, DDM 13.13 (d)); the config's `menu_level` and `credits_level` only say which levels count as the menu.
- **A mod cannot change the story's state machines** (the game enders' steps, FeeCo's door timing, the AO Shrykull blocks): the ending list, rules and switches are data, the controllers stay code (DDM 13.13 (c), 13.7).
- **The bot** (`Source/relive_lib/Bot`) was not checked against mod levels or `SwitchId` names (it compiles; it reads `.Resolve()` values).
- **A `game_config.json` `start` on a level with no continue point and no `x`/`y`** puts Abe at the camera default, which can be above nothing (he falls).
- **Mod level folders are found by name only** (`levels/<name>/level_info.json`); two mods defining the same level name share one level (the first folder in the search order wins).

## 6. Decisions I took earlier in the branch, all written down in DDM

- Story progress is switches: level switches 0 to 255 and a global band 256 to 511 named in the config; `StorySwitch::X()` resolves the nine original story names (DDM 13). FeeCo's doors are config rules that keep the original timing (13.10).
- `done_switch`, `once_switch` and `movie_switches` TLV fields added, written by the converter and added in memory to older data (13.3). One path-version step each time the on-disk form changed; `kSaveFileVersion` 4.
- The endings, the sound channel mask (`keep_sound_channels`), the tally snapshot (`snapshot_muds`), the throwable per path, the hidden boards, the menu lists are data (13.13 (b), (c), (d)); the original tables moved to conversion-only files (`data_conversion/original_tables`).
- The AE restart-tally pair and a never-assigned vestige were deleted (13.13 (b)); a save that holds them ignores them.
- Names are the key of a level and of a global switch in data and saves; numbers only inside a session (13.13 (a)).

## 7. The throwable Abe carries (2026-11-30; DDM 15)

Decisions I took (the user asked for the behaviour, not for these details):
- **Sacks, bone bags and boom machines give the PATH's throwable**, not their own class, when the path has one (`SackThrowable`, `BaseThrowable.cpp`; the six dispensers). A rock sack in a meat path gives meat under a rock sack's picture. Where the path has none ("none") the sack keeps its own kind. In all converted data the two agree (62 of 62 dispensers), so no original changes. Agreed by the coordinator.
- **A count with no type** (infinite throwables, `give_throwables` without a type, every old save) means "the path's, at the moment of the throw": the old rule. So an old save carried into another path of a different type still changes type, exactly as it did. The type is only kept from the first pickup after the change (`ThrowableCarry.hpp`).
- **A thrown item keeps no memory**: it is its own class (`eMeat`...). The type of the carried count stays after the last one is thrown (a cancelled throw gives it back with the same type) and is replaced by the first pickup with nothing carried (`OnPickedUp`).
- **A refused pickup does nothing** (no motion, no sound): the candidate loop skips the item (`PickUpThrowabe_Or_PressBomb`, both games). The user did not say what Abe does; a "no" animation would be a design choice.
- **The HUD counter (`ThrowableArray::mCount`) has no type**: it counts what he carries and what lies of his; a sack waits while it is above 0, as before. Its type-change bookkeeping (`VScreenChanged`, `mThrowableTypeChanged`) is a no-op in effect and was left alone so no hash of the originals moves.
- **The overlay id key was removed from the data** (path version 36) although only the editor read it; the converter keeps the original's table as input (throwable, Barracks door theme). Every converted data dir must be converted again to lose the key; a file with it still loads (the editor drops it at its next save; the engine never read it). Asked for by the coordinator on the user's behalf.
- **No save version bump**: the type is an optional key written only when something is carried (`AESaveSerialization.hpp`, `AOSaveSerialization.hpp`); old saves read as before, new saves open in the previous engine. If the user wants "new saves must not load in an old build", a bump is a one line change.

Assumptions and what is not proven:
- **Only the cases listed in DDM 15.2 change.** Proven by: from-scratch conversions equal but for the removed key and the version, spawn dumps, 200-frame hashes and `restore_check` on the 44 AE and 107 AO cameras equal (DDM 15.7); the cases that change were run for AE (Brewery, Mudanchee "none" paths) and by the scenarios for AO's Paramonia Temple, but the OLD AO engine cannot be scripted to carry (no `give_throwables` for AO there), so the AO "before" is read from the code, not run.
- **Not run**: a rock/meat/bone sack of a path of another type in a game (a mod demo of a sack giving the path's type was run on a throwaway mod only, see DDM 15.7); a boom machine giving a non-grenade; AE bones in AO (AO has no bone: `Make_Throwable_AO` returns null for it, so an AO path marked bone makes nothing, as before); a human throwing, picking up and re-collecting in play (all through the automation's key holds); Elum or other objects holding a throwable.
- **The scenarios drive pickups with the crouch** (`hold down`): in AE a pick up happens when Abe crouches onto the item or one grid ahead of him; a script cannot try "walk over it".
- **Bot**: it counts any carried throwable as a rock and marks Slog pens by the path's bone, DDM 15.5; not run against the new rule (Brewery, the one level where it matters, was not played).
- **Editor**: the "Overlay id" row and `OverlayId()` are gone; the merge with the UI agent's branch (which may still have tests that edit it) is the coordinator's; files in DDM 15.6.
- **A pre-existing crash stays for a count with no type** carried into a path of no throwable (`give_throwables 2` without a type in Mudanchee Vault 7, then a throw): `Make_Throwable` returns null and Abe dereferences it (AE `Abe.cpp` throw sites). With a type it throws what it is. Not fixed (the old engine crashes there for every carried count).
