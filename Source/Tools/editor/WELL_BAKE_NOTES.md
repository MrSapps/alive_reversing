# AO wells baked into the camera images (notes)

Branch `editor-work-ui`. What was done, how it is repeated, what was proven and what is left. Evidence directories are under `build-ui/` of the worktree (not committed).

## What the bake does

An AO well (`AO::Well`, `AliveLibAO/Well.cpp`) draws a background animation at its rectangle's top left on the well layer (`eLayer_Well_23` full scale,
`eLayer_Well_Half_4` half scale). AE has no such picture: the artwork is part of the camera image and the camera's `fg_well` / `bg_well` layer redraws it
above what is drawn below. The bake gives AO the same.

`Source/Tools/placement_baseline/bake_ao_wells.py <relive binary> <converted AO data dir> <work dir>` (run once after the converter, on the converted data):

1. Per camera with wells whose picture is one frame: the game is run headless on the camera twice with a solid colour camera image (magenta, green), once with only
   one well drawn (`show_only eWell <x> <y>`: new automation command, every other object and the FG1 layers off) and once with nothing drawn
   (`show_only eWell 99999 99999`). A pixel that differs from the nothing-drawn shot is covered by the well: the well's opaque footprint.
2. The camera is run with the real image and all its wells drawn (`show_only eWell`), two screenshots seven frames apart that must agree on the footprint. Those pixels
   are written into the camera image (the screenshot and the camera image are the same 640x240 space).
3. The footprint is written as `<cam>fg_well.png` (full scale well) or `<cam>bg_well.png` (half scale well), listed in `<cam>.json` (white = redraw the camera's own pixel).
4. The well's `anim_id` is set to 0: `AO::Well` then draws nothing, as for the four wells that never had a picture (its leaves, switch and the rock safety are as before).

`bake_ao_wells.py animated <data dir>` makes the two wells whose picture animates (BG_Well9 scrabania path 1 camera 1, BG_Well54 paramonia path 1 camera 1: foliage
swaying over the well mouth) ordinary `background_animation` objects: a TLV with the same animation id at the well's top left (+5 in y: AO::Well's default
`mYOffset` is 5, a background animation's 0), on the new layer values `well` / `well_half` (`Path_BackgroundAnimation::Layer::eWell/eWellHalf`), and the well's `anim_id` is 0.
`BackgroundAnimation.cpp` puts such an object on `eLayer_Well_23` / `eLayer_Well_Half_4`, RGB 128, not blended, no shadow zone colour, as `AO::Well` drew it.
Existing background animations (layers 0 and 2) are not touched. The new TLV's id is the well's with 4 added to its offset in the path (unique-checked).

The AO well layers are drawn at RGB 128 (`FG1.cpp`, AO only; AE stays 127): the well picture was drawn at 128 (no tint), the other FG1 layers at 127.

## Camera selection (item 4 of the brief)

`start <level> <path> <cam>` with no position puts Abe 448/180 into the camera's cell. Where there is no floor under that he falls into the next cell and the camera
changes (scrabania path 9 camera 3 has only a background floor in its cell: cameras 3 and 4 both showed 4). Every script of the bake and of `well_proof.py` now starts Abe on a floor line
of the wanted cell (a background floor with `half`), and takes `dump_state` before and after every screenshot and checks the camera number, the path and `camera_world_pos`;
a run that shows another camera is repeated with the next position.

## The one-level difference

A sprite the game draws on a camera pixel is `src + dst * a` in the SDL3 renderer, with a = 1/255 for a solid texel: every pixel of a picture holds a 1/255 share of what was
under it. So a well pixel is its colour plus or minus one level by the pixel under it. That is the difference the first experiment saw "only where Abe overlaps the picture".
Consequences, measured below:

* what is under the picture is the camera image alone: the baked pixel is exact (taken with the real camera image, not computed);
* what is under it is another well's picture (a half scale well under a full scale one): the bake takes the pixel with all the wells drawn, so it is exact;
* what is under it is something that moves (Abe on a lower layer, a leaf, a bird): the old picture mixed a 1/255 share of it in, the baked one cannot: up to one level on those pixels.

The two renderers also differ by one level from each other on sprites in general (OpenGL's shader rounds differently), baked or not: OpenGL unbaked against SDL3 unbaked
differs on 677 pixels of monsaic_lines path 1 camera 11 by one level. The bake takes its pixels with SDL3 (the default renderer).

(Results of the proofs, spawn dump, tests: see the end of this file.)
