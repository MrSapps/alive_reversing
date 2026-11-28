# Drawing audit

Where each fact the editor draws comes from, how it is checked, and what looks wrong. Part 1 (this file) is from reading the code and the tests as they are. Part 2, the side-by-side game against editor contact sheets with pixel differences per type, is NOT done yet (see the end).

Source classes: S = shared code the game also calls (cannot drift); R = re-implementation in the editor or glue that the game does not call, checked only by tests; E = editor-only.

| Type group | Fact | Class | Where | How checked |
|---|---|---|---|---|
| LCD screens, status boards, gas countdown, brew machine counter, colourful meter text | text layout, glyph rows, flicker | S | `LcdLayout`, `LcdMessages`, `LcdFontAtlas` | LcdLayout unit tests; game output proofs; editor zoomed screenshots by eye (`build-ui/shots/lcd_*_zoom.png`) |
| Colourful meter gauge | bar geometry, colours, initial fill, countdown possible | S | `MeterLayout` (since fec85fd5c) | game old vs new 0 px (mines 6, Bonewerkz 11); editor unit test; not yet compared against a game screenshot |
| Types whose runtime place differs from the rectangle (moving bomb, flying slig, bat, sling mudokon, web line, hanging fleech, lift, trap door, drill, pull ring, security door, glukkon switch, motion detector, meat saw, door flame, dove, door) | where the object ends up | R | `DisplayPlacement` (rules written after reading each game constructor) | `DisplayDumpTests`: every row of the spawn dump, 1,117 of 1,117, exact; needs the original data and the dump (env gated) |
| Authored rectangle to standing position | floor search, platform order, no-floor offset | S (Placement) + R (`Model::StandingOf` filter by TLV id order) | `Placement`, `ModelMutations.cpp` | 5,029 sprite anchor rows, 0 mismatches (7 AE Barracks overlay-108 doors skipped: version 21 data lacks overlay_id) |
| Starting animation of Slig, Slog, Crawling Slig, UXB, Fleech, Mudokon | which animation from TLV fields | R | `SpritePlacement.cpp` | dump rows (animation name per row) |
| Level to animation tables (foot switch, slam door, AO lever, AE level index) | which art per level | R | `SpritePlacement.cpp` `AeFootSwitchAnim`, `AeSlamDoorAnim`, `AoLeverAnim` | dump rows only; to be replaced by the shared resolver (item 4) |
| Door theme and overlay hacks | door art | R | `DisplayPlacement::Door`, `SpritePlacement.cpp` | dump rows; doors tolerance 1.1 px |
| Table driven blocks (lever, UXB, work wheel, electric wall, security orb/claw, slurg, slap lock, mine car, sacks, train door, locker, buttons, door blocker, brew machine, tortured mud, water, background animations, hint fly, locks, timed mine, bell hammer, glukkon bg) | animation name, scale, facing, offset | R | `SpritePlacement.cpp` tables | dump rows: x exact, y within 1, scale, flip, animation names |
| Background animation resource ids | id to animation | R | `kAeBgAnims`, `kAoBgAnims` | dump rows |
| Frame drawn | first frame of the starting animation, frame offsets from the converted animation json | E | `SpriteLoader` | by eye only; frame 0 is what the game shows at spawn for idle types but not for ones that start mid animation |
| AO wells | baked layer, blend | S (game draws its own baked layer) | `AO::Well` | 56/56 cameras, 48/48 animated, 490/493 scenario frames |
| Paramite, Scrab runtime facing | facing | R, drawn facing right | note in `DisplayPlacement` | not checked beyond the note |

## Things that look wrong or weak

1. R rows are only as good as the dump: types absent from the dump (or with few rows, e.g. 1 crawling_slig_button, 2 security_claw) have almost no evidence.
2. The level to animation tables are copies of game switch statements; the one place that can drift without a test failing if the game changes.
3. Frame 0 versus what the game shows: types that start on a non-zero frame or with a randomised frame are not compared anywhere.
4. Pixel level agreement of the editor's draw (scale, blend, palette) with the game's is not measured for any type yet; only anchors, scale, flip and names are.
5. Seven AE Barracks overlay-108 doors are not checked (old path data).

## Part 2: not done

The contact sheets (editor crop beside game crop per drawn type per game) and the per type pixel differences need: an option to hide rectangles and lines in the editor, game screenshots with a verified camera for one camera per type, and a QImage composer. None of this exists yet, so no numbers are reported and nothing was found by it.
