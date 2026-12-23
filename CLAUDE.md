# R.E.L.I.V.E. — build & run notes

Open-source engine replacement for Oddworld: Abe's Oddysee (AO) and Abe's Exoddus (AE).
C++17, CMake, SDL3; the editor uses Qt 5.

## Build (Linux)

Use the existing `build/` directory. It **must be a Debug build**: Release builds
(`-O3`) are far too slow to compile for iteration. `build-release/` holds a separate
Release config; only use it when asked.

```sh
# Configure (only needed once, or after CMakeLists changes)
# SDL3 is a local build, not a system package, so a fresh build dir needs SDL3_DIR.
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug \
      -DSDL3_DIR=/home/snake/dev/SDL3-3.4.14/build/install/lib/cmake/SDL3/

# Build everything
cmake --build build -j5

# Build a single target
cmake --build build -j5 --target relive           # engine
cmake --build build -j5 --target relive-editor    # Qt editor
cmake --build build -j5 --target relive_lib_tests # unit tests
```

- Build with `-j5`. Higher parallelism runs out of memory.
- Under a 2 GB memory cap (`systemd-run --user --scope -p MemoryMax=2G`) `-j5` is too much for a Debug build: use `-j2` for
  `relive_lib` and `-j1` for the test binaries, whose bot tests are big. A capped build that ends with "Terminated" (exit 143)
  has hit the cap: lower `-j`.
- On Linux, Debug builds have ASan and UBSan on (see top-level `CMakeLists.txt`). Quitting
  the game should give no ASan leak report, so a new one means something leaks. UBSan's
  `vptr`, `alignment`, `null` and `pointer-overflow` checks are off because they made Debug
  builds several times slower. Configure with `-DRELIVE_FULL_UBSAN=ON` to turn them back on.
- Editor translations: the build only compiles the `.ts` files, it never changes them.
  After adding or removing `tr()` strings, run
  `cmake --build build --target update_translations` and commit the updated `.ts` files.
- Flatpak builds: `flatpak-builder` ignores the job-count env var. Pass `--jobs=5`
  and run it under a `systemd-run` memory cap to avoid OOM.

## Code style (new code)

- No new globals. Keep state in the object that owns it (e.g. the display settings live in
  `IRenderer`), or in a file-scope `static` when it really is file-local.
- No anonymous namespaces: use file-scope `static` for file-local functions and data.
- Don't create new `FileSystem` objects: use the one that's passed around (e.g. `Engine::mFs`),
  passing it down to whatever needs it.
- Avoid global free functions where a class fits: prefer member or static member functions
  (e.g. `IniFile::Parse`, `DisplaySettings::Load`). File-scope `static` helpers are fine.
- Don't call `exit()` (or `quick_exit`/`_exit`) to quit. Unwind instead: break out of the loop
  and return, so shutdown code runs and `main` returns. Only the fatal error and crash handlers
  may end the process directly.
- Events are only pumped by the main loop (`Engine::Game_Loop`). Don't write nested loops that
  wait for input or play something out: make the object modal (`BaseGameObject::StartModal`)
  and do one step per `VModalUpdate()`.

## Build time

Keep template-heavy code out of widely included headers. The worst offenders were the
nlohmann json (de)serializers and the per-TLV editor types: every file that included them
instantiated them again. Put that code in one `.cpp`, and give callers a small header that
only declares what they call (e.g. `data_conversion/AEQuicksaveJson.hpp`). Don't reach for
pimpl.

UBSan was the biggest single cost: on `Abe.cpp`, full UBSan + ASan took 7.7 s to compile
against 2.0 s for ASan alone, and made `relive` ~475 MB (mostly check data and its
relocations). Measure before re-enabling expensive sanitizer checks.

The build is throughput-bound at `-j5`: wall time is roughly total compile time / 5, so only
cutting total CPU helps a clean build. Splitting a big file only helps incremental builds of
that file. PCH findings (measured per file, with and without): `relive_lib`'s PCH saves ~40%,
the editor's and the editor tests' are small net wins, and a target with one or two files
shouldn't have one.

To find hot spots: build in a separate dir with
`CC=clang-14 CXX=clang++-14 ... -DCMAKE_CXX_FLAGS=-ftime-trace`. Clang writes a `<obj>.json`
trace next to each object file. Sum the `Source` (header) and `InstantiateClass`/
`InstantiateFunction` events across all files.

## Windows / MSVC CRT rule

The engine uses the static CRT. The editor uses the dynamic CRT, because Qt does.
MSVC can't mix the two in one binary:
- Every target defaults to the static CRT (`CMAKE_MSVC_RUNTIME_LIBRARY`, set in the
  top-level `CMakeLists.txt`).
- `Source/Tools/editor` switches its whole directory to `RELIVE_DYNAMIC_CRT`. Its targets
  may only link `*_dynamic_crt` libs (or DLL/INTERFACE ones such as SDL3 and Qt), never
  `relive_lib`.
- Code that both sides need is compiled twice. In `3rdParty/CMakeLists.txt` each lib's
  sources go in a variable, with an explicit `<lib>_dynamic_crt` copy. Engine code the
  editor needs goes in `editor_glue_dynamic_crt`.
- Never add `/MT`, `/MD` or `/MDd` compile options by hand.

These rules can't be checked on Linux. The Windows CI jobs are the only check.

## Test

**Every change must at least be verified by building and running all the tests.** Report
failures with their output. Don't call a change done until the tests pass.

```sh
# All tests, headless (EditorAutomationTests launches the real editor)
QT_QPA_PLATFORM=offscreen ASAN_OPTIONS=detect_leaks=0 ctest --test-dir build --output-on-failure
# or run a test binary directly
build/Source/relive_lib/relive_lib_tests
build/Source/Tools/editor/GridPlacementTests
build/Source/Tools/editor/EditorAutomationTests
```

The game tests (`automation_*`, `relive_*`, `EditorRoundTrip*`, `EditorDisplayPlacementDump`) run the engine with a
game data directory as the working directory, and an engine whose data versions differ **converts that directory in
place**. Never point them at a directory anyone plays or edits with. Make a copy for the tests (from the original game
files with `-convert`), then configure with
`-DRELIVE_TEST_DATA_IS_DISPOSABLE=ON -DRELIVE_AE_DATA_DIR=<copy>/ae -DRELIVE_AO_DATA_DIR=<copy>/ao
-DRELIVE_EDITOR_ORIGINAL_DATA=<copy>/orig` (`orig` holds `ae` and `ao` links to the converted data). Without the first
option the three variables are cleared with a warning and those tests pass without running anything.

## Run

Binaries:
- Engine: `build/Source/relive/relive`
- Editor: `build/Source/Tools/editor/relive-editor`

The engine loads game data from the **current working directory**, so run it from a
directory that holds the original game files:

```sh
cd /path/to/AE/game/data && /home/snake/dev/alive_reversing/build/Source/relive/relive       # Abe's Exoddus (default)
cd /path/to/AO/game/data && /home/snake/dev/alive_reversing/build/Source/relive/relive -AO   # Abe's Oddysee
```

Renderer changes: `build/Source/Tools/render_test/relive_render_test` draws test scenes with
both renderers and needs no game data. `-auto` checks for leaks, times each scene and saves
captures. See `Source/Tools/render_test/README.md`.

For any rendering change, save a baseline **before** touching the code, then compare against it
after, for both visuals and speed:

```sh
# On the unchanged code (build it first)
build/Source/Tools/render_test/relive_render_test -auto -out=rt_baseline
# After the change
build/Source/Tools/render_test/relive_render_test -auto -out=rt_after -baseline=rt_baseline
```

`-baseline` fails on any capture that changed and saves `baseline_diff_*.png`: check each one is
intended. `-renderer_checks` (the game takes it too) makes OpenGL check every call for errors;
it's off by default because `glGetError` can stall the driver.

If the screen is locked, the X session's GLX calls block, so the render test hangs creating its
window. `SDL_VIDEO_DRIVER=offscreen` runs it without X, on software GL: fine for captures, but
its timings only compare with another offscreen run. Compare `rt_after/perf.csv` with `rt_baseline/perf.csv` (average and p95 frame time,
draw calls, uploads per scene) and report any scene that got slower. Use the same machine and
build type for both runs, and keep the output dirs out of the source tree (`build-*/` is ignored).

`-convert` converts the game data (as the first run does) without opening a window, then exits:
use it to convert headless or from a script.

To check a sound change against the real game data, see `Source/relive_lib/Sound/SOUND_FORMATS.md`.

AE needs `st.lvl` and `mi.lvl` in that directory. AO needs `s1.lvl` and `r1.lvl`.
If they are missing, the game shows an error and logs a listing of the directory.

## Source layout

- `Source/relive` — engine executable (`Exe.cpp` holds `main`)
- `Source/relive_lib` — shared engine code and `relive_lib_tests`
- `Source/relive_lib/Sound` — the sound: an emulated PS1 SPU (`Spu/`) driven by a libsnd port (`Libsnd`),
  `GameSound` (`Midi.cpp`: what the games call, VAB/SEQ loading), `SDLSoundSystem` (device, mixing, movie
  `AudioStream`s). One engine for both games, no separate PC path. See `SOUND_FORMATS.md`.
- `Source/relive_lib/Bot` — the bot that plays the games (nav graph, planner, checkpoints). Read its
  `BOT_DESIGN.md` first: it says what is built, what was measured and what is next. Run scripts are in
  `Source/Tools/bot_runs`.
- `Source/AliveLibAO`, `Source/AliveLibAE` — game logic for each game
- `Source/Tools/editor` — Qt level editor
- `options.cmake` — gameplay and behaviour feature toggles
