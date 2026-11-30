# What a TLV's rectangle means to the game (RectUse)

Written 2026-11-30 for the first hands-on fixes (fb1, item 6). The code is `relive_lib/ObjectInit/RectUse.{hpp,cpp}`; the editor asks `RectUse::Of(type)`
and, for a point type whose picture is shown, outlines, picks and drags by the picture, draws no rectangle, and offers no resize handles
(`ResizeableRectItem::OutlineRect`, `PointShown`). The saved rectangle is never changed by this: the position the game takes is the top left, which does not move.

## How a type was decided

A type is a **point type** only when all of these were read in the code (AE and AO both, where the type is in both):

1. its constructor (and every other function of its file) reads no size of the TLV: no `Width()`, `Height()`, `mBottomRight*`, `MidPoint*`;
2. no other object finds it by an area (`TLV_Get_At`, `VTLV_Get_At_Of_Type` with its type);
3. no character reacts to standing in it (`VOnTlvCollision` bodies);
4. it uses no shared `*Init` component (those compute a floor or track line from the rectangle, so the size matters).

Done by a script over the sources (`build-ui/audit6/survey.json` has the table of the run: per type, the own files, the lines that read a size, the files that query it by an area, the
`VOnTlvCollision` files) and then by reading the constructor lines of every candidate. A type with no picture in the editor is classified the same: for it the rectangle stays drawn, because
nothing else shows where it is.

## Point types (the constructor's lines)

| Type | Game | Where the game puts it |
|---|---|---|
| security orb | AE, AO | top left (`AliveLibAE/SecurityOrb.cpp:35`, `AliveLibAO/SecurityOrb.cpp:33`) |
| background animation | both | top left (`GameObjects/BackgroundAnimation.cpp:30`) |
| background glukkon | AO | top left (`BackgroundGlukkon.cpp:52`) |
| bee nest | AO | top left (`BeeNest.cpp:26`) |
| flint lock fire | AO | top left (`FlintLockFire.cpp:91`) |
| hint fly | AO | top left (`HintFly.cpp:78`) |
| light effect | AO | top left (`LightEffect.cpp:41`) |
| meat sack | both | top left (`MeatSack.cpp:38` in each) |
| rolling ball | both | top left (`RollingBall.cpp:76` in each) |
| z ball | AO | top left (`ZBall.cpp:87`) |
| zzz spawner | both | top left (`GameObjects/ZzzSpawner.cpp:16`) |
| tortured mudokon | AE | top left (`TorturedMudokon.cpp:35`) |
| honey sack | AO | top left (`HoneySack.cpp:42`) |
| gas emitter | both | emitter at top left (`GameObjects/GasEmitter.cpp:40`) |

The security orb was proved against the game: the sprite anchor test (`EditorDisplayPlacementDump`, `DisplayDumpTests.cpp`) matches every row of the game's spawn dump, 214 AE and 24 AO
orbs, on the exact x and y (max |dy| 0.000). The anchor is the TLV's top left in both games, which is what the editor draws the picture at.

## Left as an area, and why (unclear ones go to the user)

* **Only the top left is read, but not sure enough, or with extra use: left as an area, listed for the user.**
  boom machine (top left plus half a grid cell, AE; its pipe is another object made from it), chime lock (AO, top left plus offsets), slog spawner (no picture), gas count down and colourful meter
  (a screen position from the top left: the text is drawn at the TLV, not a world object), credits controller, level loader, multi switch controller, wheel syncer, timer trigger, alarm
  (no picture, rectangle is all there is), moving bomb, mine, uxb, status light, greeter, glukkon, slurg, slog, bat, sling mudokon (use a floor or track `*Init`: the size and the lines decide).
* **The size is read:** area triggers and ranges (death drop, soft landing, enemy stoppers, invisible zone/switch, music trigger, bird portal, motion detector, security door and claw, LCD screens and
  boards, drill, falling item, trap door, lift point, hoist, edge, doors and wells, water, shadow zone, teleporter, slap lock, foot switch, lever, work wheel (queried by the Mudokon), electric wall
  (queried by the Scrab), pull ring rope, meat saw, dove (random inside it), fleech, paramite, scrab, slig, mudokon, UXB, dove ...). Where `Width`/`Height`/`mBottomRight` appear in the type's
  own files or another object looks the type up by an area, the type is an area.
* **Not looked at (no object, a controller or data only):** start controller, continue point, abe start, demo spawn point, main menu controller, ring cancel, resets and path transitions.

Not proved for the point types beyond reading: that no mod's own TLV uses the size (a game_config rule that reads a TLV's rectangle, none found), and that the engine's camera loading does not use
the rectangle of a point type (it loads a TLV by the camera its top left or position is in; read, not run for every type).
