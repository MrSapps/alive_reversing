# Themes: per-level art as TLV data (Stage 10)

No game object picks artwork from the level it is in. An object whose look differs from level to level has a
`theme` in its TLV (as doors always had), and loads its animations from `animations/<type>/<theme>/`.
Written the first time against the old code (the survey), then the design that replaced it. Linked from
`PLACEMENT_REVIEW.md` (assumptions and risks, at the end).

## 1. Survey: what depended on the level

Where "looks" counts distinct art sets in the original data. "Rode on it" is what else the same level check decided.
Sounds are listed separately (section 1.3) and were not changed.

### 1.1 Art that is now a theme

| Type (TLV) | Game | Looks (theme names) | What else rode on the level |
| --- | --- | --- | --- |
| Door (`Path_Door`, already themed) | AE | Mines, Feeco, Barracks, BarracksMetal (overlay 108), Bonewerkz, Brewery, Mudanchee (vaults, Necrum) | y of the exit +14 (Barracks, not overlay 108) or +10 (Bonewerkz), times scale: now `yAdjust` in the theme's `theme.json` |
| Door | AO | Forest, Door_Desert, HubDoor_Forest, FinalTestDoor_Forest, HubDoor_Desert, FinalTestDoor_Desert, Lines, RuptureFarms | the door type also chose among Forest/Desert looks (already in the converter) |
| Lift (`Path_LiftPoint`) | AE | Mines (every level but the vaults), Necrum (Necrum and the four vaults) | the ropes (`AE_Rope`) |
| Lift | AO | Forest (default), Desert, Desert2 (temple and escape), RuptureFarms (+ board room, return), Lines | the rope's look (R1 or Lines) and, in the desert levels, the two ropes' x offsets (2 and 1): now `rope` and `ropeXOffsets` in `theme.json` |
| Rope (no TLV; the lift's and the pull ring's) | AE/AO | Default (AE), R1, Lines (AO) | chosen by the lift's / the pull ring's theme (`rope`) |
| Trap door (`Path_TrapDoor`) | AE | Industrial, Tribal (the four vaults, not Necrum) | none |
| Trap door | AO | RuptureFarms (R1), Lines (also the default), Desert | none |
| Slam door (`Path_SlamDoor`, AE only) | AE | Industrial, Vault (Necrum and the vaults) | none (the tint is level lighting, 1.2) |
| Foot switch (`Path_FootSwitch`) | AE | Industrial, Vault (the vaults), Bonewerkz | none |
| Foot switch | AO | Temple (one look) | none |
| Lever (`Path_Lever`) | AE | Default (one look) | none |
| Lever | AO | Default, RuptureFarms (+ stock yards, board room, return), Lines | none |
| Falling item (`Path_FallingItem`) | AE | Rock, Crate (Bonewerkz) | the crate also breaks into sticks and an air explosion when it lands: `smashDebris` in the Crate's `theme.json` |
| Falling item | AO | Rock, Meat (Rupture Farms and its return) | the meat's sounds and gibs and the Lines tint stay keyed by level (1.2) |
| Pull ring rope (`Path_PullRingRope`) | AE | Industrial (one look) | none |
| Pull ring rope | AO | Farms, Desert, Desert2 (desert temple, escape), Default (every other level) | the ring's x on its rope (-2 / +2 / 0, `xOffset`), and the rope's look (R1 for Farms and the deserts, Lines otherwise) |

Where the old tables and the switch in the same file disagreed (AE foot switch in Bonewerkz's ender, AO lever in the
stock yards) the object would have aborted on a missing animation, so the original data has no such object; the theme
follows the switch. The dump proves it (section 4).

### 1.2 Not themed, and why

The user can decide on these later; each is keyed by the level in code as before.

* **Level lighting (`SetTint(table, level)`)**: about 33 tables (Abe, Slig, Slurg, Mudokon, Paramite, Glukkon, the lift, the slam door, the mine, the moving bomb, the AO Stock Yards objects ...).
  Almost every entry is 127 (neutral). The others are the light of a level on a thing (Necrum 137, Barracks lift 107, AO Stock Yards 30/55,
  the AO Lines falling item's blue 77,120,190), not the art of the thing: the same lift art is lit differently by level. A theme could carry a tint, but then
  "Mines lift in Barracks" would need its own theme to be lit as before. Left as a level property.
* **AO Stock Yards palettes** (`Rock`, `RockSack`: `BlueRock`, `BlueRockSack` palette swaps; `Mine`: rgb 50): a palette swap by level, on objects that are not themed.
* **Falling item behaviour that is not art** (AO): the Rupture Farms "primary item" and the meat's gibs and sounds (`FallingItem.cpp`), the Lines tint. AE: the sounds.
* **Per-level logic that is not art**: the AE door switches in FeeCo (`Door::HandleFeeCoDepotSwitches`), AO RollingBall/ZBall in Forest Temple, FlintLockFire (the fire exists only in three levels).
* **The AE explosion set's falling items** have no TLV (the set makes them): they use the type's default theme (`Rock`). The set exists only in the Mines.

### 1.3 Sounds tied to the same level checks (left as they were)

AE lever / pull ring (`IndustrialTrigger`, industrial levels), AE trap door (industrial levels, line 319 of
`TrapDoor.cpp`), AO lever / pull ring (`IndustrialTrigger`, Rupture Farms), door open/close in Rupture Farms
(`Door::PlaySound`), AO falling item. They still read the level.

## 2. Design

A themed type is: a **type name** (the animation group directory), a **theme name** (the subdirectory), the
animations inside under **fixed names**, and an optional **`theme.json`** for what is not an image.

| Type | `animations/<type>/` | Animations in a theme | `theme.json` keys |
| --- | --- | --- | --- |
| door | `doors` | `Door_Closed`, `Door_Open` | `yAdjust` |
| lift | `lifts` | `Lift_Platform`, `Lift_BottomWheel`, `Lift_TopWheel` | `rope`, `ropeXOffsets` |
| rope | `ropes` | `Rope` | |
| falling item | `falling_items` | `FallingItem_Falling`, `FallingItem_Waiting` | `smashDebris` |
| trap door | `trap_doors` | `TrapDoor_Open`, `_Closed`, `_Opening`, `_Closing` | |
| slam door | `slam_doors` | `SlamDoor_Closed`, `_Closing`, `_Opening` | |
| foot switch | `foot_switches` | `FootSwitch_Idle`, `_Pressed` | |
| lever | `lever` | `Lever_Idle`, `_Pull_Left`, `_Pull_Release_Left`, `_Pull_Right`, `_Pull_Release_Right` | |
| pull ring rope | `pull_ring_rope` | `PullRingRope_Idle`, `_UseBegin`, `_UseEnd` | `xOffset`, `rope` |

* `theme.json` keys: `smashDebris` (a falling item breaks into sticks and an explosion), `yAdjust` (door exit, pixels at full scale), `xOffset` (ring x), `rope` (theme of `ropes`),
  `ropeXOffsets` (`[left, right]`), `imagesFrom` (another theme of the type whose animations this one uses: a theme that
  differs only by data, like AO's pull ring "Default").
* The TLV field is `theme` (string), the same name on every themed TLV. The converter writes it from the level (and, for
  Barracks doors, the overlay 108). A path without the field reads as an empty theme, which is an unknown theme (below).
* Shared code, Qt free, also in `editor_glue_dynamic_crt`: `Themes.hpp` (`Themes::List(fs, searchPaths, type)`,
  `Exists`, `LoadData`, `DefaultTheme`, `TypeName`). The engine side is `ResourceManager::ResolveTheme`, which reads the
  theme once per (type, name), follows `imagesFrom` and gives the lift's / pull ring's rope.
* Search order is the engine's: the mod's directory, the game's, the other game's. A mod's theme of the game's name
  replaces it; a new name is new.
* An unknown theme (no directory has it) is logged once (what the object is, its id, the theme, the type), and the type's
  default theme is used. Nothing aborts.
* The converter's one place that still knows level -> look is `data_conversion/ThemeSelection.hpp`; the animations each
  look has are rows of `kAnimRecConversionInfo` (a theme name and the fixed animation each old id maps to), as the
  doors' always were. `data_conversion.cpp: ConvertThemeData` writes the `theme.json`s.
* Versions: path 28 (`kPathVersion`, `kPathJsonVersion`), animation 15.

## 3. Mods

A theme is a directory. `Themes::List` is what the editor's drop-down shows; the refresh button runs it again.
A mod gives a new look by adding `relive_data/mods/<mod>/animations/<type>/<NewTheme>/` with the fixed animation names
and, if it needs one, a `theme.json`; a TLV whose `theme` is `NewTheme` uses it. No code change. Shown in section 5.

## 4. Proof

Everything is on both games' converted data (version 28 / 15) against the engine before the stage (`build-editor/old_relive/relive` on the original v21 data).

* **Spawn dump** (every object of every level but the menus and credits, as every earlier stage): 7778 AE rows and 3305 AO rows, none missing or new. Every field of every row is identical but the
  starting animation, which is now `<theme>/<name>` (the dump names the theme the animation was loaded with, `AnimResource::mTheme`). `Source/Tools/placement_baseline/theme_anim_check.py` maps each
  old animation name through the converter's table (old id -> theme, fixed name) and checks it is the new one: 2195 rows (lifts, their ropes, trap doors, slam doors, foot switches, levers,
  pull rings, falling items, doors), 0 wrong.
* **Pixels** (`compare_shots.py`, old engine on `original/` against the new on the converted data, headless): one camera for every (themed type, level, theme) the dump has
  (`theme_cams.py`: 36 AE and 37 AO cameras, the cover is listed by it), frames 20, 60, 120 and 200 of each; and, for every trap door, slam door and falling item switch of every level and theme, a run
  that throws the object's switch after the first picture (`theme_switch_cams.py`, `compare_shots.py` cam `level:path:cam:switch`), so doors open and close and rocks fall while pictures are taken.
  0 differing pixels in every camera but two, which are the harness and not the stage: `monsaic_lines 1:1` differs between two runs of the OLD engine on the same data (the first run of a pair differs
  from the second; the same pixels as old against new), and `paramonia_temple 3:4` and `barracks 1:7:158` differed once under load and are 0 on every rerun (old against old, new against new, old against new).
  A lift being pulled (the lift mover) and a lever pulled by Abe were not scripted: they are in the dump and the still cameras, not moving ones.
* **Door exits, interaction table, round trips, replay tests**: `ctest` in `build-editor`: 14 of 16 pass at the point of this writing with `relive_lib_tests` failing only its 4 known bot tests
  (`BotVault.AToggleFootSwitch...`, `BotFart` x3) and `EditorModelTests` (since fixed: its sprite and display tests were the level tables) passing now: 66 tests. The automation tests, replay
  and bot tests, `EditorRoundTrip*`, `EditorDisplayPlacementDump` (the same dump as above through the editor's rules: lifts and trap doors from the theme's animation json, door exits from `yAdjust`) pass.
* **Unit tests** (`relive_lib/tests/ThemesTests.cpp`): `Themes::List` (mod, game, other game, sorted, once each), `theme.json`, `ReadFacts`, `ThemeSelection`, an older path getting its themes once and
  only with a level, and `ResourceManager::ResolveTheme` with an unknown, an empty and a known theme.
* **Unknown theme**, headless: a TLV naming `Ghost` (below) runs (exit 0) and logs once `Pull ring rope {guid} has theme "Ghost" of pull_ring_rope, which no data directory has: using "Industrial"`.
* **One FileSystem in the editor**: `EditorMainWindow` owns it and passes it to `SpriteContext` (`git grep "FileSystem " Source/Tools/editor` has nothing else but the dump test's own).

## 5. Mod demonstration

`Source/Tools/placement_baseline/theme_mod_demo.py <dir with relive_data>` makes the mod `themedemo` on the data: `animations/lifts/Neon/` (the Mines lift's three animations with the colours turned round:
nothing else) and the Mines' path files with two TLVs changed: the lifts of camera 16 are `Neon`, the pull ring rope of camera 18 is `Ghost` (no such theme). No code was changed or rebuilt.
`relive -mod=themedemo -automation=...` at `mines 1 16` draws the lift pink and cyan where the game draws it yellow and black (pictures `build-editor/pixel_shots10/mod/base_16.png` and `mod_16.png`; 4420 pixels
differ, all on the lift); `Themes::List` for the lifts of the game and the mod returns `Mines, Necrum, Neon` (the first run of a mod packs its animations into pages, which takes a while).

## 6. What a mod author will hit

* **The first run of a mod packs its animations into sprite pages**, which took over two minutes for the demo mod (a lift theme of three animations) on the first start; later runs are quick (the pages are kept in the mod's directory).
  The game looks hung during it: the log says nothing for a while.
* **A mod's level is the level folder's `level_info.json` and every path json it lists, next to each other in the mod** (`levels/<level>/level_info.json`, `levels/<level>/<path id>/path.json`). A mod with
  only the one path json it changed is not read (the base path is used, silently): the level data has no fall back per path. The cameras' pictures are the game's.
* The editor's theme list (`SpriteContext::ThemeNames`, `Themes::List`) is the names of the directories in the mod, the game and the other game, merged and sorted by name: it does not say which directory
  a name is from (for the demo mod, AE lifts: `Mines Necrum Neon`). A mod theme of a game theme's name replaces it.

## 7. Original-game tables kept for conversion

What the original games hard-coded per level is still needed to convert the original data. The rule: it lives only in `Source/relive_lib/data_conversion/`, is used by the converter and by the upgrade of an older converted
path on load, and is not reachable from game object code. Checked by `grep -rl ThemeSelection Source`:

| Table | Where | What reads it |
| --- | --- | --- |
| Level (data folder name) and TLV type -> theme (`ThemeSelection::For`) | `data_conversion/ThemeSelection.hpp` | `TLVConverter.hpp` (the converter, when it makes each TLV); `PathPlacement.cpp` `AddThemes` (the upgrade of a path without themes, called by `ResourceManager`'s path loading and the editor's `Model` with the level's folder name); `tests/ThemesTests.cpp`. No game object includes it. |
| Old animation id -> theme and fixed animation name | `data_conversion/AnimConversionInfo.cpp` (`kAnimRecConversionInfo`, the theme column) | the animation converter (`data_conversion.cpp`); the old ids themselves are in `AnimResources.cpp` for the converter's source lookup |
| What is in each theme that is not an image (door yAdjust, lift rope and offsets, pull ring x, crate debris) | `data_conversion.cpp` `ConvertThemeData` | the converter, which writes `theme.json`; the game reads the `theme.json` |

The runtime has no level to theme knowledge: an object reads its TLV's `theme`; the one fallback is `Themes::DefaultTheme(type, isAo)` (a name per type and game, not per level) for a theme no data directory has.
What still asks the level in game code, and is NOT themed, is in 1.2 (tints, palettes, sounds, per-level logic): the queued work on those (single-level hacks, tints as data) is where those tables move to the converter.
