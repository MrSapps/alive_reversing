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
| Pull ring rope (`Path_PullRingRope`) | AE | Industrial (one look) | none |
| Pull ring rope | AO | Farms, Desert, Desert2 (desert temple, escape), Default (every other level) | the ring's x on its rope (-2 / +2 / 0, `xOffset`), and the rope's look (R1 for Farms and the deserts, Lines otherwise) |

Where the old tables and the switch in the same file disagreed (AE foot switch in Bonewerkz's ender, AO lever in the
stock yards) the object would have aborted on a missing animation, so the original data has no such object; the theme
follows the switch. The dump proves it (section 4).

### 1.2 Not done in this stage (named, so they are not mistaken for missed)

* **Falling items** (AE `FallingItem`: rock or Bonewerkz crate + an air explosion; AO: rock or meat, with Lines and
  Rupture Farms sounds/behaviour in the same checks). The art and the behaviour are the same check, so they need their
  own pass.
* **Level lighting (`SetTint(table, level)`)**: about 33 tables. Almost all are 127 (neutral). Non-neutral are creature
  and Abe lighting (Necrum 137 etc.), the AE lift (Barracks 107), AO Stock Yards values. It is light of the level, not the
  art of a thing; it stays keyed by level. Flagged because a lift of the Mines theme placed in Barracks gets the Barracks light.
* **AO Stock Yards palettes** (`Rock`, `RockSack`: BlueRock, BlueRockSack pal swaps; `Mine`: rgb 50). Pal swaps by level.
* Per-level logic that is not art: AE door in FeeCo (switch handling), AO RollingBall/ZBall in Forest Temple, FlintLockFire
  (the fire exists only in three levels), AE FallingItem in Bonewerkz. Not themes.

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
| trap door | `trap_doors` | `TrapDoor_Open`, `_Closed`, `_Opening`, `_Closing` | |
| slam door | `slam_doors` | `SlamDoor_Closed`, `_Closing`, `_Opening` | |
| foot switch | `foot_switches` | `FootSwitch_Idle`, `_Pressed` | |
| lever | `lever` | `Lever_Idle`, `_Pull_Left`, `_Pull_Release_Left`, `_Pull_Right`, `_Pull_Release_Right` | |
| pull ring rope | `pull_ring_rope` | `PullRingRope_Idle`, `_UseBegin`, `_UseEnd` | `xOffset`, `rope` |

* `theme.json` keys: `yAdjust` (door exit, pixels at full scale), `xOffset` (ring x), `rope` (theme of `ropes`),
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
* Versions: path 27 (`kPathVersion`, `kPathJsonVersion`), animation 14.

## 3. Mods

A theme is a directory. `Themes::List` is what the editor's drop-down shows; the refresh button runs it again.
A mod gives a new look by adding `relive_data/mods/<mod>/animations/<type>/<NewTheme>/` with the fixed animation names
and, if it needs one, a `theme.json`; a TLV whose `theme` is `NewTheme` uses it. No code change. Shown in section 5.

## 4. Proof

(Filled in when the stage is proven: spawn dump, pixel comparison, tests.)

## 5. Mod demonstration

(Filled in when the stage is proven.)
