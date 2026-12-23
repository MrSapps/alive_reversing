# Editor guide: what the editor shows and does now

A short guide for people who use the level editor. The pictures are real screens of the editor on converted game data;
they are made by `Source/Tools/audit/tour/run_tour.sh` (offscreen, nothing is shown on a desktop) and are found in
`<build dir>/shots/tour_*.png` (here: `build-ui/shots/`). The links below point there.

## 1. The window

![The editor with the path's properties](../../../build-ui/shots/tour_ae_path_properties_window.png)

The map in the middle, the **Property editor** at the right (it shows what is selected), the **Undo history** under it.
Everything you change is one step in the undo history with a name ("Change property Throwable from none to meat");
Ctrl+Z and Ctrl+Y walk through them.

## 2. The Options menu

| Entry | What it does |
| --- | --- |
| Toggle grid, Toggle bring selection to front, Item transparency | Help with placing; they only change what you see |
| **Show sprites** | Draws each object with its real picture from the game's animations, where the game would draw it, not just a rectangle. Off: rectangles and icons only |
| **Show overlays** | Rectangles, lines and the camera outlines and names. Off shows only the camera pictures and the sprites, as the game draws them (see the third picture below) |
| **Show camera layers** | The foreground and background layers of a camera picture are drawn over the sprites, as in the game, so an object behind a wall is hidden by it |
| **Show shadow zone colours** | Sprites inside a shadow zone get the colour the game gives them (see 7) |
| **Play from here** | Starts the game at the camera in the middle of the view (see 8) |
| **Play from here settings...** | Where the game and its data are |
| **Autosave...** | Whether a recovery copy of unsaved work is kept, and how soon after a change (see 9) |

The Show options are remembered. The **Theme** menu next to Options is the editor's own colour scheme (dark), not
the themes of the objects (see 5).

Hover over a menu entry or a property row: most have a tooltip that says what it does.

![A camera of AE with sprites, layers and shadow zone colours on](../../../build-ui/shots/tour_ae_busy_camera_all_on.png)

![The same camera with overlays off: what the game draws](../../../build-ui/shots/tour_ae_busy_camera_overlays_off.png)

![An AO camera with everything on](../../../build-ui/shots/tour_ao_busy_camera_all_on.png)

## 3. Path and camera properties

**The path:** click an empty place of the map (or press Escape) and the Property editor shows the path itself.

* Game, Level, Path id, Size in cameras, Camera size: facts, not editable.
* **Level: reverb, background music, Mudokons:** the values of the level's `level_info.json`, shown as facts here (they belong to
  the whole level, not to one path, and follow the level at once when it is edited: see 3a). The tooltip says how to edit them, or why they cannot be.
* **Reverb (this path), Background music (this path), Mudokons... (this path):** only on the ender paths, which carry values of
  their own in the path file. They replace the level's for this path and are edited here.
* **Throwable:** which throwable the path gives Abe at the start (none, rock, meat, bone, grenade; the game's own list).
  A drop-down: pick one and it is one undo step.
* **Overlay id:** only a record of where the path came from; nothing in the game reads it.

![Path properties, the Throwable drop-down open](../../../build-ui/shots/tour_ae_path_throwable_dropdown.png)

**A camera:** click the camera's **name label** (the small box with its number in the top left corner of the camera).
Clicking anywhere else in the camera selects objects or starts a rubber band, as before.

* Name, Column, Row, Objects: facts. Id: the camera's id.
* **Has Mudokon area**, **Zulag number**, **Mudokons in area:** a camera can be a Mudokon area. The Mudokons saved and
  killed in it count towards the tally of that zulag (a status board shows it), and "Mudokons in area" is how many it
  has. Turning "Has Mudokon area" off removes both numbers from the file. These replace the old hidden status boards.

![A camera selected by its label, with its Mudokon area fields](../../../build-ui/shots/tour_ae_camera_area_window.png)

## 3a. The level's own values

Click a **level** in the mod tree (a mod's level, left side) and the **Level** panel opens at the right with that level's
values from its `level_info.json`: reverb, background music, how many Mudokons in all, the good and bad ending thresholds and how
many are in the level. Tooltips say what each is. A level is a document of its own:

* Its edits have their own undo history (the "Level undo history" under the rows) with the usual texts ("Change property Reverb
  from 32 to 41"). **Undo, Redo and Save act on the level while the Level panel (or the level's node) is what you used last**, and on the
  path when you click into a path again.
* A level with unsaved values shows a star on its node in the mod tree ("mines *"), on the panel's title and in the window title.
  Save writes its `level_info.json` (every key the editor does not edit is kept); Save all does it too, and the editor asks before
  you close it or change the mod with unsaved level values. The level's values are never written into a path.
* Every open path of the level shows the new values at once (the "Level:" rows), and **Play from here** starts the game with
  them, saved or not.
* A recovery copy is kept like a path's: after a crash the editor offers to recover the level's values too.
* Only levels of the open mod can be edited. The base game's levels (a path opened from the game's data, or a folder outside the
  mod) show their values as facts that say why they are read only: the editor never writes the base data. Put the path in a mod's
  level to edit them (Edit > Show this path's level shows such a level's panel).

![The Level panel of a mod's level with an unsaved change](../../../build-ui/shots/tour_ae_level_panel_window.png)

## 3c. The game node: the game's story as data

Above the levels, the mod tree has a **Game** node. It is the mod's `game_config.json` (DATA_DRIVEN.md section 13): what the game
used to hard-code about its story. Click it and the **Game** panel opens at the right. Like a level, it is a document of its own: its
own undo history ("Game undo history"), a star on the node ("Game *") and on the panel title when it has unsaved changes, **Save**
writes `game_config.json` (**Undo, Redo and Save act on it while its panel is what you used last**), Save all and the close prompts
include it, and a crash leaves a recovery copy the editor offers next time. A mod with no `game_config.json` of its own starts from the
game's values (the panel says so) and its first save writes the mod's own file, which then **replaces** the game's lists for that mod.
Keys the editor has no column for are kept as they are.

![The Story rules tab, on the game's shipped AE config](../../../build-ui/shots/tour_game_ae_rules.png)

* **Switches.** The game's *global switches*: named, never cleared by a level change, saved with the game. **Add**, **Rename**, **Delete**.
  A name is letters, digits and `_`, not starting with a digit. **Rename** changes the name in every rule and ending, in the paths of the
  mod that are open (one undo step in each tab), and in the paths that are closed when you save the game config. **Delete** is refused while
  anything uses the switch; select a switch and "Used by" lists the rules, endings and paths (path name, how many places) that name it.
  A switch is tied to the paths that name it once it has been saved: a switch added in this session and renamed changes no path.
  A path that is opened after a rename but before the save already shows the new name, and an undo of a rename after the save puts the old
  name back in the files at the next save.
* **Story rules.** One row per rule. **Trigger** is one of `on_arrive` (the change of screen to the level, optionally from a level),
  `while_going_to`, `while_in` (every update while the next or the current level is the level), `on_camera` (Abe uses a door in the camera:
  path and camera) and `on_door` (a door of the level is made: its id). **When** and **Unless** are lists of switches that must be on or off;
  **Sets** and **Clears** are switches the rule turns on and off. A switch in a list is the name of a global switch, or a number from 2 to 255
  (a level switch). **Effect** is text, several effects separated by `;` (hover the column header or a cell for this help):
  `give <ability> [frames]`, `go <level> <path> <camera> <movie or -> <x> <y>`, `door open` or `door closed`.
  A cell with a mistake is refused with the reason in the status bar and goes back to what it was.
* **Start and flow.** Where the game starts (level, path, camera), which levels are its menu and credits, and the level where Abe greets.
* **Level select**, **Demos** and **Movie select**: the menus' lists, one row each.
* **Endings.** One row per ending, in the order they are tried (the first whose condition holds is played): the name, **Rescued at least**
  (a number, `total` or `good`), **Killed at least** (a number or `bad`), the first screen (level, path, camera, movies separated by commas),
  and flags (`yes`, `no`, or empty for "not in the file"): free animations, Abe invincible, infinite throwables, kill Abe, clear and restore
  the restart tally, remove the pause menu, stop the gas, give a throwable; and the switches it clears. The table under it lists the screens
  that follow each key press of the selected ending.

The Game and Level panels belong to their nodes: they open when you select the node and **go away when a path tab gets the focus and the
tree selection is another row**. While their node stays selected they stay.

![The Endings tab: an ending and the screens after its key presses](../../../build-ui/shots/tour_game_ae_endings.png)

![The Switches tab with the rules and paths that use a switch](../../../build-ui/shots/tour_game_ae_switches.png)

![The same on Abe's Oddysee's config](../../../build-ui/shots/tour_game_ao_rules.png)

## 3d. Switch fields: a number or a global name

Every switch field of an object (a Glukkon's **Done Switch**, an AO well's **Once Switch**, a bird portal's **Movie Switches**, and the
ones the data side moves to the same type) takes a **level switch number** (2 to 255; 0 and 1 are no switch) or the **name of a global
switch**. The value is a drop-down you can type into; it lists the names of the Game node. Press Enter (or pick a name) to set it. Nonsense
(`no good!`, 300) is refused and the field keeps its value; a name the game does not declare is kept but shown in red ("not declared": the
engine reads it as no switch). A bird portal's movie switches are a list: type them separated by commas, or pick a name to add it.

A global switch is not a link inside a path (it is set and read in other levels), so the link overlay does not draw an arrow for it:
the object carries a **tag with the name** under it ("sets beat_a", "reads beat_a") and the Switches panel has a row with that name, who
sets it and who reads it. The connect and disconnect tools leave a global name alone; change it in the property panel.

![A Glukkon's Done Switch set to a global name, with the tag under him](../../../build-ui/shots/tour_game_ae_switch_field_view.png)

## 3e. Colours: tints and recolours of a level and of an ender path

The objects of the games are made with a colour that depends on the level (the original games had a table of it in each object's code):
the level says it now, in `level_info.json` (`tints`: a class of objects and a colour; `palettes`: a class and a `.pal` file), and the
engine and the editor read it with the same code (`LevelColours`). Select a **level** in the mod tree: under its values the Level panel has
a **Tints** table and a **Recolours** table (the data still calls the key `palettes`: see below).

![The Level panel's tint and palette tables](../../../build-ui/shots/tour_tint_level_panel.png)

* **Tints.** One row per class ("slig", "mudokon", "lift_point", "abe"...). The class is chosen from the classes the games ask a level
  about (a class the file has that the editor does not know is kept and shown). **Red, Green, Blue** are 0 to 255 and **127 means "no
  change"** (the renderer multiplies a sprite by colour / 127.5: 255 is twice as bright, 64 half). The **Colour** cell is a swatch; click it
  for a colour picker. **A class with no row has no tint**: the object is made as it is. Add tint / Remove tint add and remove rows.
* **Recolours.** One row per class and the name of an effect file (`.pal`) of the mod's or the game's data (the drop-down lists them; a name that no data root has is red). Sprites are true colour now, so a `.pal` file is no longer a palette: it is a 3 by 4 colour change matrix (`SpriteFx`) that takes the class's sprite to the colours the old palette gave it (the Stock Yards Slig, the blue rock sack, the Mudokon moods). **The previews apply it** with the renderers' own sum (`SpriteFx::ApplyMatrix`), first, then the level tint and the shadow zone's colour as the shading, less where the sheet's glow mask says the pixel glows (the Slig's eyes): the same order as `Sdl3Texture::ConvertTexel`. The data keeps the old names (`palettes` in `level_info.json`, the `.pal` extension, `PalId`).
* Like the level's other values, every change is **one undo step of the level** ("Change tint slig to 255, 40, 40", "Add tint abe"), the star
  on the level's node and the panel says it is not saved, **Save writes `level_info.json`** and keeps every key the editor has no table for.
* **The previews follow at once.** An object on the path view is drawn with the level's tint for its class, then the shadow zones add theirs on
  top, as the game does; edit a row (or undo it) and the sprites change in the view.

![The slig's preview before a tint](../../../build-ui/shots/tour_tint_before_view.png)

![After a tint for the class "slig" of 255, 40, 40](../../../build-ui/shots/tour_tint_after_view.png)

**AE ender paths.** An ender path (the paths of the Mudomo Vault, Mudanchee Vault, FeeCo, Barracks, Bonewerkz and Brewery enders, and
the game's ender) carries values of its own in its path file, and the colours too. Open one: under its properties the same two tables
appear, marked **"This path's OWN colours: they replace the level's colours for this path"**. They replace the level's tables as a whole
(a class that the path's table does not have has no tint on this path, whatever the level says). Tick or clear "This path has colours of
its own": clearing takes them away (the path then uses the level's, shown read only), ticking gives it a copy of the level's to change. A
path that is not an ender path shows no tables: its colours are the level's.

![An ender path's own tables, next to the level's](../../../build-ui/shots/tour_tint_ender_path.png)

## 3e2. A mod's level_info.json is the game's file with your changes

The engine uses a mod's `level_info.json` for a level **whole**: it does not add the game's file to it (music, sound, tints, recolours, the Mudokon counts come only from the file it uses). So the editor never starts the mod's file from nothing. A level of the mod that has no `level_info.json` of its own, but whose name the game has, shows the game's values in its Level tab, and the first save writes the mod's own **full copy of the game's file** with your change in it (the same for New Path, which adds a path number to that copy, and for Add path / Copy level from the game, which copy the file). The Level tab says which it is; **Remove override (use the game's file)** deletes the mod's copy (when nothing is unsaved) and the level is the game's again. The copy does not follow later changes of the game's file: after an update of the game's data a copy keeps the old values until you remove it and make it again. The editor does not write `theme.json` at all (a themed object only names its theme).

## 3f. The levels of a mod

A **level** is a folder `levels/<name>/` of the mod with a `level_info.json` and its paths in numbered subfolders. The game has 28 of its own;
every folder of a mod's `levels/` (or of the game's data) that has a `level_info.json` is another level, and doors, wells, bird portals and
hand stones name the level they lead to **by its name** in the files.

![A three-level ring: alpha, beta and gamma are the mod's levels, a door of alpha leads to beta](../../../build-ui/shots/tour_levels_ring_tree_and_door.png)

* **Every level drop-down lists the mod's levels.** A door's **Next Level**, a well's destinations, a bird portal's exit level, a hand stone's
  levels and every level cell of the game node (start, menu, credits, entry greeting, the rules' level and from, the endings and their screens, the
  level select and demos) are a drop-down you can type into. It lists the original 28, then the levels of the game's data and of the open mod
  (a level made in the mod's folder by hand shows up at once). The editor never loses a name: **a level that no level has** (a typo, a level
  of another mod) is **kept as typed and shown in red** ("not a level"), like an undeclared global switch; a name with a space or other
  characters is refused and the field keeps its value.
* **New Level** (right-click the mod): makes `levels/<name>/` with a `level_info.json` of the defaults, all at once (the folder is made
  beside it and renamed into place, so a failure leaves nothing). **New Level Based On...** copies the values (reverb, music, Mudokon counts, tints,
  palettes...) of another level, the mod's or the game's, and none of its paths. A name a level of the mod or of the game has is refused.
* **Rename Level** (right-click a level): the folder is renamed and **every place that names the level follows**: the doors, wells, portals and hand
  stones of the mod's paths (the open paths change as one undo step each and are saved; the closed path files are rewritten), and the game config's
  rules, endings and lists. The files are written together as temporary files and put in place together; if something fails the folder goes back
  and nothing is changed. It is refused while a path of the level is open, while an open path, the level's panel or the game config has unsaved
  changes, and when the new name is taken.
* **Delete Level** (right-click a level): only a level that **nothing names**. "Used by" says where it is named (the open paths, the closed files,
  the game config) and the delete is refused until those are changed. A level that can go is not deleted: its folder is moved to
  `deleted_levels/<name>` in the mod.
* **Go to target** (Ctrl+G), the exit arrows and **Find what leads here** work across the mod's levels: a door of alpha opens beta's path, and
  beta's arrival door lists alpha's door. A level whose files are in another level's folder (`files_in` in its `level_info.json`, as AE's five ender
  levels) is found there.

![An unknown level in the game node's rules is kept and shown in red](../../../build-ui/shots/tour_levels_game_node_unknown_red.png)

![After renaming beta to delta: the tree, the open path's door and the rule follow](../../../build-ui/shots/tour_levels_after_rename.png)

## 3b. Links: switches, doors and wells

Switch ids and exits are drawn **on the path view** (the level is the graph's layout), not in a window of their own.

* **Options > Show links** (toolbar button, on by default): select an object and arrows are drawn from every object that **writes** the switch it uses to it, and from it to every object that **reads** the switch it writes, across cameras, each labelled with the switch id and the operation (set true, set false, toggle...). Green arrows are switch links. **Options > Show all links** draws the whole path's.
* Which fields write and which read is taken from the game's code, not guessed (`SWITCH_ROLES.md` lists every field with the engine line). Ids 0 and 1 are never switches (0 is always off, 1 always on).
* A **yellow "!"** at an object means a switch problem: an id that is set but nothing in the path reads, or read and nothing sets (an id the game sets itself is not one; another path of the level may set it). Hover the object for the text. The same warnings are in the Switches panel.
* **Options > Switches panel**: one row per switch id the path uses, with who writes and who reads it, a note for the problems, and the lowest free id. Click a row to select and frame those objects.
* **Exits** (violet): a door, express well, teleporter, bird portal, level loader or path transition shows where it leads. In the same path an arrow goes to the arrival object (the door with the Target Door ID in the target camera, the well with the matching Other Well ID, the teleporter with the Other Teleporter ID, the bird portal exit of the camera) or, with none, to the camera (dashed); to another path it has a **badge** such as `-> mines p4 c2 door 3`. A local well draws an arrow to the point it throws Abe to (dashed for the disabled one).
* **Follow an exit:** double-click its badge, or select the object and press **Ctrl+G** (Edit > Go to target), or right-click the object > "Go to target ...". The target path opens in a tab (the mod's if the mod has it; the game's own data opens as a copy you can only Save As, so it is never overwritten), the camera is framed and the arrival object selected. A target that does not exist (no such path, no such camera, no door with that number: the game would stop there) is said in the status bar and the exit is drawn red with a "!".
* **Back and forward** (Alt+Left, Alt+Right in the Edit menu) go through the places you followed, like a browser. Following is a selection like any other.

![Switch links of a selected lever](../../../build-ui/shots/tour_ae_links_selection.png)

![Show all links on an AE path](../../../build-ui/shots/tour_ae_links_show_all.png)

![A door's exit badge](../../../build-ui/shots/tour_ae_exit_badge.png)

![After following it: the arrival door of the target path is selected](../../../build-ui/shots/tour_ae_exit_followed.png)

![An AO path with all links](../../../build-ui/shots/tour_ao_links_show_all.png)

**Connecting:** select an object that sets a switch (a lever, foot switch, pull ring...): a green **link handle** appears at its right; drag it onto an object that reads a switch (a door, wall, lift mover...). Or right-click the writer > "Connect <field> to..." and click the reader (Escape cancels). The reader's switch field gets the writer's id; a writer with no id yet takes the reader's, and when neither has one both get the lowest free id (2 to 255). It is one undo step ("Connect Lever to Door via switch 12"). When an object has several switch fields (a door has its Switch ID and the hub ids, a timer trigger four outputs) a small menu asks which. Right-click a reader > "Disconnect <field> (switch N)" sets the field to what a new object has there (0, or 1 for hub ids and inputs): "Disconnect Door from switch 12".

**What leads here:** select a door, well, teleporter or bird portal exit and choose Edit > "Find what leads here" (or right-click). The editor looks through the path files of the mod, the folder the path is in and the game's data, a file at a time so it stays responsive, and lists every exit that arrives at the object; double-click a row to go there (it joins the back/forward history).

**Show all** checks the exits of other paths too, in the background, and a broken one shows its red "!" without selecting it. Following into the game's own data opens a copy that is named "(game data copy)", closes without a question while you have not changed it, and is only ever saved with Save As.

**Link lines go around objects (fb1).** A switch link or a same-path exit is a straight line when nothing is in the way; otherwise it is a bent line (horizontal and vertical parts) around the shown bounds of the other objects and
around the tags, the same every time for the same layout. Parallel links between the same two objects are told apart. Labels are placed on their own line where no object, tag, other label or other line touches them (a label with no free place is
left out). The picture is the shown bounds of a type that draws no rectangle.

**Dragging a link (fb1).** Press on a switch link's line (not over an object) and drag: the line takes a bend point there (a bend point that already exists is moved); press on the label and drag it along the line. Each drag is one
undo step; right-click the line or label > **Reset route** (one undo step) puts the link back. The routes are saved in the path file next to "map", in an `editor` block the game never reads (`link_routes`, `LinkRouteStore.hpp`):
each entry names the two objects by their TLV ids and the labels of their switch fields and holds where the two were; it applies only while both are still there, so moving, deleting or making again either end puts the link back to the
automatic route, and a stale entry is dropped the next time the routes are written.

**Pictures far from their rectangle (fb1).** Where the game puts an object away from its rectangle (a flying slig on the end of a track line a camera away, a lift's platform, a trap door), a thin dashed line joins the rectangle (or a small diamond
for a type that draws no rectangle) to the picture. Drag the diamond, the line or the picture: the rectangle moves by the mouse's delta and the picture follows the game's rule. A spawner shows the creature it makes, dimmed. The tooltip says why.

**The security door's picture (fb1).** The picture is at the TLV's own X and Y, the rectangle is the area where Abe must stand. Drag the picture to change X and Y, drag the rectangle to move both, resize it to leave the picture;
right-click > **Reset picture position** puts X and Y where the originals have them. (RECT_USE.md has the measurement.)

**Zoom:** all annotations (link labels, arrows' heads, exit badges, "!" marks, the link handles and the camera name labels) keep the same size on the screen at every zoom; the objects' own pictures, LCD text and names are part of the level and scale with it. Zoomed far out, labels of "show all" are left out (the arrows stay) and a badge becomes a dot; labels never cover each other.


## 2a. The mod is the unit of work, recent mods, and the foreground layer

* **File menu:** New Mod..., Open Mod..., Recent mods, Close Mod, Save, Save All, Close tab, Quit. There is no Open path or New path: **a path is always edited as part of its mod** (it needs the mod's game config, switch names and levels). Paths are opened by double-clicking them in the mod tree and created from a level's right-click menu. One mod is open at a time; **Close Mod** closes its tabs (one question if anything is unsaved) and returns to the start page.
* **The tree** shows the mod as *Game* (its pages are its children: double-click a page to open that page of the Game tab) and *Levels* (each level, and under it its paths). A single click only selects. **Double-click or Enter** opens the thing as a tab: the Game tab, a level's settings tab ("Level mines", one tab that follows whichever level you open) or a path. The arrow expands. The settings tabs sit next to the path tabs, close like them, and ask Save / Discard / Cancel when closed with unsaved changes.
* **Opening a path file any other way** (a link to another path, the tests' strict `open_path`): the mod it lies in is found from the folder layout `<mod>/levels/<level>/<n>/path.json` (with a `modinfo.json` three folders up), that mod is opened, then the path. A file in no mod is **not opened**: the editor says so and offers *New mod from this path* (a new mod, the path copied in under a level name you give; the file itself is not changed). **Mod > New mod from a path file...** does the same on purpose.
* **The game's own paths:** **Mod > Add path from the game...** and **Copy level from the game...** copy a path (or a level with all its paths and its level_info) from the game's converted data into the open mod, which you then edit. The game's data is never opened for editing, so it cannot be saved into. A read-only view of a base path without copying was not built (it needs a second kind of tab).
* **Recent mods** are in **File > Recent mods** only (the last ten, most recent first, each as its **full path**; one that is no longer there is shown disabled; **Clear** empties the list). The start pane with no mod open has no lists: a line saying no mod is open and the **New Mod** and **Open Mod** buttons (the File menu's own actions). There are no recent paths: a path belongs to its mod. They are kept in `relive-editor.ini` (in the folder the editor is started from): `[recent]` `mods=<dir>, <dir>`; an old `paths=` key is ignored and dropped.
* **Options > Foreground layer (FG1):** the foreground layer of a camera picture is a preview of the game's drawing order for the sprites. *In game order* covers them completely (a background animation under it cannot be seen), *Dimmed* (the default) is semi-transparent so what is behind shows, *Hidden* does not draw it. Whatever the choice, the objects' outlines, the collision lines, the camera outlines and names and the links are drawn above it, and an object under it can be clicked. Example: FeeCo path 1 camera 1 has a background animation completely under FG1.

![FeeCo, FG1 in game order](../../../build-ui/shots/tour_feeco_fg1_in_game_order.png)
![FeeCo, FG1 dimmed (the default)](../../../build-ui/shots/tour_feeco_fg1_dimmed.png)

## 4. Placing and the displays

Select an object to see its properties. Some objects draw more than their picture:

* **LCD screens, status boards and counters** show their text (the font the game uses).

  ![An LCD screen](../../../build-ui/shots/tour_ae_lcd_screen_window.png)
  ![A status board](../../../build-ui/shots/tour_ae_status_board_window.png)

* **Colourful meters** show the bars as the game draws them (the number of bars, and "Start Filled").

  ![A meter in Bonewerkz that starts filled](../../../build-ui/shots/tour_ae_bonewerkz_meter_start_filled_window.png)
  ![A meter in Mines path 6](../../../build-ui/shots/tour_ae_mines6_meter_window.png)

* **Lights** (AO) are drawn blended, as in the game.

  ![A Rupture Farms camera with lights](../../../build-ui/shots/tour_ao_rupture_farms_lights.png)

## 5. Themes

Some objects (doors, levers, slam doors, lifts, pull rings, trap doors, falling items, foot switches) look different from
level to level. Their look is the **Theme** row, the last row of their properties: a drop-down of every theme found in the
game data and in the open mod, with a **Refresh** button that looks again (the value stays). A theme that does not
exist is kept, shown as "(not found)" in red, and the object gets an orange outline (see 10); pick one from the list.
A change is one undo step and the picture follows at once.

![The Theme drop-down of a door](../../../build-ui/shots/tour_ae_door_theme_dropdown.png)

**Adding a theme:** a theme is a folder. In a mod, add
`relive_data/mods/<mod>/animations/<object type>/<NewTheme>/` with the pictures under the fixed animation names (copy
an existing theme's folder and change the pictures) and, if the object needs one, a `theme.json` (see `THEMES.md`).
Open the mod (Mod > Open mod), press Refresh, and `NewTheme` is in the list. No code change.

## 6. Motion preview

Select a drill (AE). The **Motion preview** panel shows how it moves: the period in frames and seconds, a Play button, a
scrubber, "Switch on" for a drill that waits for a switch, and Shortest or Longest pause. In the map the drill's travel
is drawn with white ticks every half second (closer ticks mean slower) and the drill's picture at the frame you are on.
It updates at once when you change speed, pause, direction or the rectangle (also by dragging, undo or redo). It only
shows; it changes nothing in the path and adds no undo step. Only things that move by themselves have a preview;
for everything that depends on Abe or other objects use Play from here.

![The motion preview of a drill](../../../build-ui/shots/tour_ae_motion_preview_window.png)

## 7. Shadow zones

Shadow zones darken or tint what is inside them, fading towards the edge. With **Show shadow zone colours** on, the
sprites in a zone are drawn with the colour the game gives them, so you see the result as you size or move a zone or
change its colour: the sprites follow at once. The zone's own rectangle stays an ordinary object you can drag and
resize. Off shows the sprites plain (compare the two pictures).

![The same AE camera with the shadow zone colours off](../../../build-ui/shots/tour_ae_busy_camera_shadow_off.png)

(A few things the game never tints, such as lights, status lights, sacks, boom machines and electric walls; the editor leaves them out too. A level's own overall tint
is not in the editor yet: sprites start from the plain colour.)

## 8. Play from here

Put the view over a camera and choose **Options > Play from here** (or the well icon in the toolbar). The game starts at
that camera with the path **as it is now in the editor**, saved or not. Nothing is saved or changed on disk: the game
gets a temporary copy that is removed when it exits. A camera picture you changed and did not save is used too.
Each Play starts a new game; the editor's edits after that are not seen by a running game.

**Play from here settings...** says where the game (`relive`) and the data directory (the one with `relive_data` in
it) are. Empty means: next to the editor, and the editor's data directory or the open mod's. If something is missing a
message says what to set; if the game stops with an error the last lines of its log are shown.

## 9. Autosave and recovery

While you work, a recovery copy of each document with unsaved changes is written a few seconds after the last change
(**Options > Autosave...**: on or off, and how many seconds). It is removed when you save, close the document or quit
normally. If the editor stops without that (a crash, a power cut), the next start shows **Recover unsaved work**: for
each document, **Recover** opens it as an unsaved document (the undo history and the selection are not recovered) or
**Discard** drops it; **Decide later** leaves them for the next start. A recovered path whose file has gone or changed
since asks where to save, so recovering can never overwrite someone else's file.

## 10. What the outlines mean

* **Red dashed:** selected.
* **Magenta:** the object is not where its type's rule puts it (for example no floor under it, or the floor moved).
  Hover over it: the tooltip says why. **Edit > Snap to floor** with the object selected puts it right.
* **Orange:** its picture could not be loaded (for example a theme that is not found). The tooltip says why. The object
  and its values are kept.
* No outline beyond the rectangle: nothing wrong.
* **Objects with only a point** (the security orb, a meat sack, a rolling ball, background animations and a few others: `RECT_USE.md`): the game puts these at the top left of
  the TLV's rectangle and never reads its size, so no rectangle is drawn. What is outlined, picked, hovered and rubber-banded is the **picture**, there are no resize handles, and dragging
  the picture moves the object. The saved rectangle is left as it is. An object of such a type whose picture is not shown (sprites off, no picture) keeps its rectangle.

**Zoom (fb1):** the view goes from 0.4x to 32x (one screen pixel per camera pixel is 1x; **Ctrl + wheel** or View > Zoom in/out step by a factor of 1.25, **Zoom reset** returns to 1x).
Outlines, collision lines and their arrows, resize handles and the camera frame stay a few screen pixels wide at every zoom past 1x; the pictures scale. Zooming does not change what
the picture store keeps decoded.

**Pictures that follow a side:** a hoist's and an edge's picture shows the side it is grabbed from (left, right, or the plain one for any direction) and changes at once with the
property, and with undo. Of the types with a direction, side or facing, the pictures of the slig, slog, mudokon, fleech, glukkon, greeter, flying slig, drill, train door, rolling ball
stopper and (AO) bell hammer follow it. The crawling slig crawls a random way when made, so its picture is not tied to its direction; a slurg is made facing right whatever its facing; the
door's exit direction, a meat sack's fall direction, the boom machine's pipe side and the trap door, motion detector, explosion set and rolling ball directions have no picture of their own to turn
(the unit test `SpritePlacement.EveryPictureWhoseTypeHasADirectionFollowsItOrIsListed` prints the list).

## 11. Making the pictures again

`Source/Tools/audit/tour/run_tour.sh` makes all of the pictures above again on the converted data directories
(`TOUR_AE_DATA`, `TOUR_AO_DATA`; the editor must be built in `build-ui`, or set `TOUR_BUILD`).
