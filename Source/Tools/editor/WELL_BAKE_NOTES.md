# AO wells baked into the camera images (notes)

## Read first: the bake is an optional authoring step

* **A player's data is never baked.** The converter (the engine's first run) writes AO's wells as they always were: every well TLV keeps its `anim_id` and `AO::Well` draws its picture itself, the two animated ones included.
  Un-baked data has no `background_animation` TLV on a well layer value and no `fg_well` / `bg_well` file (checked: 0 of each in a freshly converted data set; the baked set has 2 and 68).
  The conversion never runs the bake and a reconversion (a version change) drops it.
* **What triggers the baked behaviour** is only the data: `AO::Well` with `anim_id` 0 whose camera has the well layer of its scale (`<cam>fg_well.png` for a full scale well, `<cam>bg_well.png` for a half scale one, listed in
  `<cam>.json`) draws that layer instead of a picture. A well with `anim_id` 0 and no such layer draws nothing, as before (AO's 4 wells that never had a picture); a well with an `anim_id` draws its picture as before.
  The two animated wells become `background_animation` TLVs on the layer values `well` / `well_half` only through `bake_ao_wells.py animated`.
* **For a mod author** who wants AO wells the AE way: the converter does not touch a mod's own data (`relive_data/mods/<name>`: `ConvertAll` converts the base game's data, a mod is only ensured a directory), and the engine
  looks for a camera's image, FG1 manifest and layers in the mod's directory first (`ResourceManager` search paths, `Fg1LoaderJob`), so a mod that ships baked cameras (the camera image with the pictures in it, the layer files,
  the manifest, and the well TLVs' `anim_id` 0 in its path.json) keeps them across reconversions of the base data. The tool works on a data tree laid out like the base data: run it on a copy of the base data with the mod's paths in
  place and put the resulting `path.json`, camera images, `*fg_well.png` / `*bg_well.png` and `<cam>.json` files into the mod. A mod with un-baked wells needs nothing.
* **Proof that the default is exactly the original game** (`engine_compare.py`: the pre-change engine, a copy of `old_relive`, on data it converted (path version 21, nothing placed or baked) against this engine on data it converted, un-baked):
  every one of the 57 AO cameras with a well (3 screenshots each, 20 game frames apart, camera checked, same game frames): **0 differing pixels in 168 of 168** (one camera, scrabania_temple path 4 camera 3, shows camera 4 in
  both engines whatever Abe's position, so it was not compared); 7 AE cameras with wells (21 screenshots): **0 differing pixels** (barracks 1/8 could not be kept as the wanted camera). The AO spawn dump of this engine on un-baked data against the
  other agent's baseline `placement_baseline/final/ao_*.tsv`: 3,308 rows, **every column identical except the TLV rectangle column** (that column differs where the converter's placement of the day rewrote a rectangle: not the wells' objects).
  The code paths: `Fg1Resource::AnyOutsideWells` is the same as `Any` when a camera has no well layer (AO has none un-baked), `FG1::VRender` only skips well layers AO does not have, `AO::Well::InitBakedLayer` only reads the camera's resource.

## Known inexactness of baked data

* SDL3 (the default renderer): 56 of 56 cameras and the 2 animated wells (48 frames) are exact; of 493 scenario frames 490 are exact. The 3 that are not (19, 16 and 75 px, a 4x7 to 10x11 px object near the well in one frame; deterministic: the same in
  every re-run, and baked and un-baked data are each deterministic): not Abe, a leaf, the fly, the lever or the animated picture (hiding each leaves the difference); the object list and every object's position and animation are identical in both runs at that frame; the
  cause is **not found** (diff images and crops in `build-ui/p_sc3`, the run scripts next to them).
* OpenGL: one level on a few dozen pixels (see below). **Inherent for one baked image**: the two renderers draw the same sprite one level apart in places even un-baked (677 px of monsaic_lines 1/11), and the baked pixel is what one renderer drew.
  To be exact on both the baked layer would have to be drawn with each renderer's own sprite blend (the picture's raw colours in the layer and the renderers' `src + dst * a` on them), i.e. a renderer feature (a "well picture" draw mode in both
  renderers plus the raw colours instead of the screenshot's), not done.

---

Branch `editor-work-ui`. What was done, how it is repeated, what was proven and what is left. The evidence (screenshots, diff images, logs) is under `build-ui/` of the
worktree (`p_cams`, `p_anim`, `p_sc3`, `spawn_u2` / `spawn_b2`, `proof_cams_fg1_object_approach.log`), not committed.

## What the bake does

An AO well (`AO::Well`, `AliveLibAO/Well.cpp`) draws a background animation at its rectangle's top left on the well layer (`eLayer_Well_23` full scale,
`eLayer_Well_Half_4` half scale). AE has no such picture: the artwork is part of the camera image and the camera's `fg_well` / `bg_well` layer redraws it above what is
drawn below. The bake gives AO the same. Run once after the converter, on the converted AO data (it changes that copy):

```
bake_ao_wells.py <relive binary> <AO data dir> <work dir>      (BAKE_ORIGINAL=<un-baked copy of the data dir>, see the file; the whole game takes about 30 minutes with two runs in parallel using BAKE_LEVELS)
bake_ao_wells.py fixup <baked data dir> <un-baked data dir>      (done by the first command when it runs for the whole game)
bake_ao_wells.py animated <AO data dir>
well_proof.py cams|anim|scenarios <binary> <un-baked dir> <baked dir> <out dir> [sdl3|opengl] [level path camera]
```

1. Per camera with wells whose picture is one frame: the game is run headless on the camera twice with a solid colour camera image (magenta, green), once with only one
   well drawn (`show_only eWell <x> <y>`, a new automation command: every object but the screen manager, and the FG1 layers, off) and once with nothing drawn. A pixel that
   differs from the nothing-drawn shot is covered by the well: the well's opaque footprint.
2. The camera is run with the real image and all its wells drawn (`show_only eWell`), two screenshots seven frames apart that must agree on the footprint (a leaf made after the
   command moves). Those pixels are written into the camera image (the screenshot and the camera image are the same 640x240 space), except under the camera's own FG1
   layers (`fixup`: a camera's `fg` layer redraws the camera's pixels above both well layers and its `bg` layer above a half scale well, so there the original pixel stays).
3. The footprint is `<cam>fg_well.png` (full scale) / `<cam>bg_well.png` (half scale), listed in `<cam>.json` (white = redraw the camera's own pixel).
4. The well's `anim_id` is set to 0: `AO::Well` then draws no animation (as the four wells that never had one) and keeps its leaves, switch and the rock safety.

**The well draws its own layer.** `AO::Well` (`InitBakedLayer`, `VRender`) reads its camera's well layer (`ResourceManager::LoadFg1`, already loaded for the camera) and adds the
same polygon `FG1::VRender` would (`Well.cpp`), at RGB 128 where the animation was, on the well layer of its scale. `Fg1Resource::AnyOutsideWells` /
`Camera::CreateFG1` / `FG1::VRender`: in AO no FG1 object is made for a camera that has only well layers, and an FG1 object does not draw well layers. Reason (measured): an FG1 object
added to a camera that had none moves the objects of the camera in the object list (the first object of the camera went to the end), which changes the order in
which the objects that use the random numbers run: chant orbs, doves, fireflies and Paramites of the camera were then somewhere else (the first full run of the
camera proof with an FG1 object per camera had 5 of 40 cameras differing, 1 to 825 pixels, `proof_cams_fg1_object_approach.log`; a black layer alone, with the wells untouched, did the same).
Nothing like it is left: object lists, ids and counts are identical (spawn dump below).

**The one level difference.** A sprite drawn by the game over a pixel leaves a 1/255 share of what was under it in that pixel (the picture's pixels are plus or minus one level by
the pixel under them). So a baked pixel is exact when what is under the well is the camera image (the bake takes the pixel with the real camera under it, and with the other wells
under it for a well drawn over another one) and may be one level off where something else is drawn below the picture (Abe, a leaf), which the old picture mixed in. In the
measurements below that case did not occur as a difference of one level once: the only differences left are listed. (The FG1 layer tint was not the cause: AO's well layers use 128 as the animation did.)

## The two animated wells

BG_Well9 (scrabania path 1 camera 1) and BG_Well54 (paramonia path 1 camera 1) are now ordinary `background_animation` objects (`bake_ao_wells.py animated`): a TLV with the
same animation id at the well's top left (+5 in y: `AO::Well`'s default `mYOffset` is 5, `BackgroundAnimation` sets 0), `layer` `well` / `well_half`
(`Path_BackgroundAnimation::Layer::eWell` / `eWellHalf`, new, serialised, shown by the editor), silent. `BackgroundAnimation.cpp` puts such an object on `eLayer_Well_23` /
`eLayer_Well_Half_4`, RGB 128, not blended, no shadow zone colour, as `AO::Well` drew it (frame timing and start frame are the animation's own: the two start in phase).
Existing background animations are untouched (layers 0 and 2; the spawn dump shows no other change). The TLV id is the well's with 4 added to its offset in the path (unique-checked).
The well itself draws nothing. Adding the object is one more object in two cameras: object lists differ there by that object (see the scenario results).

## Camera selection

`start <level> <path> <cam>` with no position puts Abe 448/180 into the camera's cell. Where there is no floor under that he falls into the next cell and the camera changes
(scrabania path 9 camera 3 has only a background floor in its cell: cameras 3 and 4 both showed 4). Every script of the bake and of `well_proof.py` starts Abe on a floor line of the wanted
cell (a background floor with `half`), takes `dump_state` before and after every screenshot and checks the camera number, the path and `camera_world_pos`, and repeats
the run (other positions) if it is not the wanted one. `well_proof.py` also checks that the un-baked and the baked run took every screenshot at the same game frame (a screenshot is
sometimes captured one frame later, which moves everything after it by a frame and made ambient creatures differ: before that check paramonia path 9 camera 1 showed 2,400 and 5,100
differing pixels per scenario; with it, none).

## Proofs (SDL3 renderer, 640x240 framebuffer, un-baked against baked data converted by the same binary)

| | Result |
|---|---|
| Wells baked | 83 static wells in 55 cameras (monsaic_lines, paramonia, paramonia_temple, paramonia_temple_escape, scrabania, scrabania_temple, scrabania_temple_escape) + the 2 animated wells; every well with a picture now draws nothing itself (85 of 85) |
| Every camera that shows a baked well (56), one screenshot each | **0 differing pixels** in 56 of 56 (`p_cams.log`) |
| The two animated wells, 24 screenshots every 4 game frames (more than a loop of 8 frames at rate 4 and of 7 frames) | **0 differing pixels** in 48 of 48 (`p_anim_a.log`, `p_anim_b.log`) |
| Scenarios (Abe standing in front, walking past, going up into the well and out; leaves visible; a frame every few game frames), 10 cameras with 17 wells of every kind: full and half scale, local and express (monsaic_lines 1/10, 1/11; paramonia 1/1 (the animated well), 1/3, 9/1, 9/2; scrabania 1/1 (three wells), scrabania_temple 9/1; paramonia_temple_escape 9/9 (four wells)) | 47 scripts of 48 ran with the wanted camera (`p_scen3.log`), 493 frames, **490 identical**. The 3 frames that differ: scrabania 1/1 full local walking: 19 px; scrabania 1/1 full local going up: 16 px; paramonia_temple_escape 9/9 half express going up: 75 px. Each is a small object (4x7 to 10x11 px) near the well in one frame, the same in every re-run; for the first it is not Abe, a leaf, the fly or the lever (hiding each leaves it) and not the animated picture; the cause is not found. One script (scrabania 1/1 half express going up) did not keep the wanted camera in its retries |
| Spawn dump, AO, every camera (`run_spawn_dump.py`, un-baked / baked) | 3,308 / 3,310 rows. The only differences: the `anim` column of the 85 wells (a picture name / `-`) and 2 new `BackgroundAnimation` rows (the two animated wells' replacements). Every other row (positions, ids, scales, facings, animations, the state a frame later) is identical |
| `relive_lib_tests` | 586 passed, the 4 known bot failures (BotVault..., 3 BotFart.*) |
| `automation_restart_path_slam_door`, `automation_restore`, `automation_determinism`, `bot_goto_ae`, `bot_goto_ao`, `bot_replay` (AO data: the baked copy; AE data: a converted copy) | 6 of 6 passed |
| Editor (`ctest -R 'Editor|GridPlacement|placement'`) | passed; `EditorAutomationSprites.ABakedWellCameraShowsItsPictureInTheEditor` (opt-in, writes `build-ui/well_editor_shots/*`) shows the baked camera with the well's picture in it and the original next to it |

The OpenGL renderer (`-renderer=opengl`, headless, `p_gl.log`): 6 sampled cameras, one frame each, un-baked against baked: paramonia 1/1 0 px; monsaic_lines 1/11 73 px, scrabania 9/3 35 px,
paramonia 9/1 4 px, scrabania 1/1 112 px, paramonia_temple_escape 9/9 71 px, **every differing pixel by exactly one level**. The baked pixels are what the SDL3 renderer drew; OpenGL
draws the sprites' pixels one level differently on its own (un-baked OpenGL against un-baked SDL3: 677 px in monsaic_lines 1/11), so an exact result for both is not possible with one
baked image without making the renderers agree. SDL3 (the default) is exact.

## Things to know

* The engine converts data whose version is older than the binary's when it runs on it. Running the new binary on a data copy to keep un-baked at the old version converted
  it (and baked data would lose its bake): keep the un-baked copy at the binary's version, bake a copy of it.
* Path version is now 26 (`editor-work`'s 25, no original rectangle rewritten, plus the `overlay_id` / well layer values). A data set must be converted and then baked with the same binary version;
  a re-conversion drops the bake (`bake_ao_wells.py` has to be run again; the conversion does not run it).
* The two renderers give the same camera and FG1 pixels but their sprites differ by one level in places on their own (OpenGL against SDL3, un-baked: 677 pixels of monsaic_lines path 1 camera 11).
  The bake takes its pixels with SDL3 (the default).
* Not done: the well rectangles are not normalised (the normalisation code that was drafted for it, `NormaliseBakedWells`, `-place_baked_wells` and `FloorRule::mWellOnFloor`, was removed again: wells keep their authored rectangles).
* After merging `editor-work` (`Placement::StandingOf`): placed sprites are drawn at `StandingOf`; against the dump, 5 AE Fleeches standing on a trap door made before them
  and 11 AO UXBs (a fixed offset type) are drawn 20 / 24 px off: the Model's rectangle for them is not what the game's constructor is given; for the placement owner. The AE Barracks doors of overlay 108
  need `overlay_id`, which the original (version 21) data does not have, so the test skips those 7 rows.
