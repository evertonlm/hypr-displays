# Plan: rewrite hypr-displays in C++ with Qt Quick

- **Date:** 2026-11-30
- **Base:** `main`, commit `bb52957`
- **Status:** waiting for the Maker's approval (decisions recorded, section 10).
- **Decision behind it:** interview question #8, `docs/montagem/entrevista.md`. Rewrite the app now in C++
  with Qt Quick, following the `omarchy` and `omarchy-app` skills exactly: qmake6 and make, one binary,
  the live Omarchy theme, an Arch package.
- **Sources read:** `docs/montagem/entrevista.md`, `docs/relatorios/levantamento-2026-11-30.md`, `README.md`,
  `CLAUDE.md`, `CHANGELOG.md`, `hypr_displays_core.py`, `hypr-displays`, `tests/`, `install.sh`,
  `hypr-displays.desktop`, `.github/workflows/tests.yml`, `~/.claude/skills/omarchy/*` and
  `~/.claude/skills/omarchy-app/*` (all files).

Labels used below: **[confirmed]** means I read it in the code or ran it on this machine.
**[assumption]** means I have not verified it yet; the step that depends on it says how to check.

## 1. Context

### The problem

Today the app is Python + GTK 4 (`hypr-displays`, 359 lines) with the logic in `hypr_displays_core.py`
(285 lines, stdlib only) and 48 `unittest` tests. The Maker decided to rewrite it the way Omarchy's own apps
are built (`omarchy-app` skill): C++17, Qt Quick with the Material style, qmake6 + make, one binary,
installed with a `PKGBUILD`.

### Expected result

- A single binary `hypr-displays` that does everything the Python app does today, with the same output in
  `monitors.lua`.
- The logic lives in plain C++ files that do not know QML or `hyprctl`. Qt Test checks it offscreen,
  without a display and without Hyprland.
- The window follows the Omarchy accent and window rounding live, follows the Omarchy language live (English and Brazilian Portuguese, Q2), has keyboard shortcuts
  and shows a clear message for every failure.
- Save makes a backup of `monitors.lua` first (the `omarchy` skill asks for it; the app does not do it today).
- The Python version leaves the repository only after the Maker confirms the C++ version does the same.

### Toolchain on this machine [confirmed]

`qmake6` 6.12.0, `qt6-base` 6.12.0, `qt6-declarative` 6.12.0, `qt6-wayland` 6.12.0, `g++`, `make`,
`makepkg`, the Material QML style, Hyprland 0.56.2. `~/.local/state/omarchy/current/theme/colors.toml` and
`~/.config/omarchy/language` exist (the language is `pt-BR`).

## 2. Behavior that must not change

This is the parity checklist. Step 13 checks every line by hand, and each logic line also has a test.

| # | Behavior | Python today |
| --- | --- | --- |
| B1 | Read monitors from `hyprctl monitors all -j`; show make + model, never the serial | `hypr_displays_core.py:26-47` |
| B2 | Keep the current mode even when it is not in `availableModes`; a disabled monitor without a size uses its first mode | `hypr_displays_core.py:34-43` |
| B3 | Logical size = mode / scale, width and height swapped for 90° and 270° | `hypr_displays_core.py:49-51` |
| B4 | Drag a monitor; edges snap (side, above/below, aligned, centered) within 14 screen pixels | `hypr_displays_core.py:216-231`, `hypr-displays:24,293-298` |
| B5 | After a drag, shift the layout so it starts at 0,0 | `hypr_displays_core.py:109-116`, `hypr-displays:300-305` |
| B6 | Overlap is an error and blocks Apply and Save; a screen that touches no other is a warning | `hypr_displays_core.py:94-106`, `hypr-displays:315-326` |
| B7 | Changing resolution, scale or rotation keeps the screens around it joined, with the same side and alignment | `hypr_displays_core.py:119-213` |
| B8 | A refresh-rate-only change (same size) moves nothing | `tests/test_core.py:168-172` |
| B9 | The last enabled monitor cannot be disabled | `hypr-displays:199-202` |
| B10 | A monitor that is enabled again goes to the right of the others, aligned to the top | `hypr-displays:204-208` |
| B11 | Scale choices: the fixed list plus the monitor's current scale | `hypr-displays:22,167-169` |
| B12 | If Omarchy's per-monitor workspace manager is active, the app does not touch workspaces and says so | `hypr-displays:36-44,135-142` |
| B13 | Otherwise, workspaces 1–10: rules first, then where they are open, then the first enabled monitor; first workspace of each monitor is `default = true` | `hypr_displays_core.py:234-261` |
| B14 | Apply: `hyprctl eval` of the generated lines, then move open workspaces; changes only the session | `hypr-displays:315-322` |
| B15 | Save: replace only the managed block (or append it), stop on `BEGIN` without `END`, write atomically, `hyprctl reload`, show `hyprctl configerrors`, move open workspaces | `hypr_displays_core.py:271-285`, `hypr-displays:324-342` |
| B16 | A monitor-only save removes old workspace rules from the block | `tests/test_core.py:276-283` |
| B17 | `HYPR_DISPLAYS_CONFIG` changes the file that Save writes | `hypr-displays:21` |
| B18 | `hypr-displays --version` works without a display and without Hyprland | `hypr-displays:48-50` |
| B19 | Reload re-reads everything from Hyprland | `hypr-displays:344-345` |
| B20 | The exact Lua text: number format (`1.25`, `60`, `59.94`), `position = "XxY"` with whole numbers, `transform` only when not 0 | `hypr_displays_core.py:11-13,57-65` |

New behavior in the rewrite (each one has a test):

| # | Behavior | Why |
| --- | --- | --- |
| N1 | Save copies `monitors.lua` to `monitors.lua.hypr-displays.bak.<unix time>` before writing; if the copy fails, nothing is written. Only the 5 newest of these are kept (Q5). Other `*.bak.*` files are never touched | `omarchy` skill, "Backup before changes" |
| N2 | Theme accent and window rounding follow Omarchy live; fallback `#FFD60A` without Omarchy | `omarchy-app` skill; interview #9 |
| N3 | Keyboard shortcuts for Save, Apply and Reload, Space = Apply, a `?` overlay, `Q` to quit (asks first with unsaved changes), undo and redo (Q4) | interview #9; `omarchy-app` "Keyboard first" |
| N4 | A clear message in the window for every failure: no Hyprland, `hyprctl` missing or failing, no monitors, file not readable or not writable, backup failed, reload failed | interview #9; `omarchy-app` "Say what's wrong" |
| N5 | Refuse Apply and Save when a monitor name is not a plain connector name (`^[A-Za-z0-9._-]+$`), because the name goes into Lua code | Omarchy does the same check in `/usr/share/omarchy/bin/omarchy-hyprland-monitor-scaling:85-90` [confirmed] |
| N6 | Save writes through a symlinked `monitors.lua` instead of replacing the link with a file | Omarchy's own script does this (`omarchy-hyprland-monitor-scaling`, `readlink -f`); the Python app replaces the link (`os.replace`, `hypr-displays:337`) |
| N7 | The window follows the language picked in Omarchy (`~/.config/omarchy/language`), live; English and `pt-BR` ship in the binary; any other language shows English | `omarchy-app` skill, "Speak the user's language"; Maker's decision on Q2 |

## 3. Architecture

### Layers

```text
Main.qml + components        layout and interaction only (no rules, no hyprctl)
        │  properties and Q_INVOKABLE calls
Backend (QObject)            app state, status message, actions; calls the three below
        │
        ├── layout + luaconfig    pure logic: no QObject, no QML, no processes, no files
        ├── Hyprland              the only code that runs hyprctl (path can be replaced in tests)
        └── ConfigFile            the only code that reads and writes monitors.lua and its backup
Theme, Translator            from the omarchy-app templates, unchanged except the attribution
```

The same split as today (`hypr_displays_core.py` is the logic; `hypr-displays` is UI + `hyprctl`), with two
more cuts: process calls and file writes each get one small class, so `Backend` can be tested with a fake
`hyprctl` and a temporary config file.

### Files (all new; `src/` stays flat, as the skill asks)

| File | Role | Replaces |
| --- | --- | --- |
| `hypr-displays.pro` | qmake project: `QT += core gui qml quick quickcontrols2`, C++17, sources, `src/resources.qrc`, `VERSION` | — |
| `bin/build` | `qmake6` + `make` into `build/hypr-displays` (template) | `python3 -m py_compile` |
| `bin/test` | builds and runs the Qt Test binary with `QT_QPA_PLATFORM=offscreen` (template), then runs `build/hypr-displays --version` without a display | `python3 -m unittest` |
| `bin/install` | `bin/build` then `makepkg -fsi` (template) | `install.sh` |
| `src/main.cpp` | handles `--version` before `QGuiApplication` exists (B18); sets name, version, `setDesktopFileName("hypr-displays")`, Material style; creates `Translator`, `Theme`, `Hyprland`, `ConfigFile`, `Backend`; loads `qrc:/Main.qml` | `hypr-displays:47-56,347-359` |
| `src/layout.h`, `src/layout.cpp` | `struct Monitor` (name, desc, modes, mode, x, y, scale, transform, enabled; `size()`, `rect()`); `Monitor::fromJson(QJsonObject)`; `parseMode`, `formatNumber`, `modeLabel`; `overlaps`, `touches`, `layoutProblems`, `normalize`, `resize` (+ the private `reflow`, `follow`, `slide`, `freeSpot`, `along`), `snap`, `enable` (B9, B10), `scaleChoices` (B11), `fitView` (the canvas transform, `hypr-displays:233-240`), `isSafeName` (N5) | `hypr_displays_core.py:8-231` and the rules now in `hypr-displays:195-209,233-240` |
| `src/luaconfig.h`, `src/luaconfig.cpp` | `monitorLua`, `initialWorkspaceMap`, `luaLines`, `workspaceMoves`, `makeBlock`, `replaceBlock` (returns an error string for `BEGIN` without `END`), `parseOmarchyCheck` (reads the `hyprctl eval` answer, `hypr-displays:39-44`) | `hypr_displays_core.py:5-7,57-65,234-285` |
| `src/hyprland.h`, `src/hyprland.cpp` | class `Hyprland(QString hyprctl = {})`: `monitors()`, `workspaces()`, `workspaceRules()`, `eval(code)`, `reload()`, `configErrors()`, `omarchyManagesWorkspaces()`. Synchronous `QProcess` with a timeout; every call returns a value or an error text. Reports "not running inside Hyprland" when `HYPRLAND_INSTANCE_SIGNATURE` is empty | `hypr-displays:27-44,338-339` |
| `src/configfile.h`, `src/configfile.cpp` | class `ConfigFile(QString path)`: `read()`, `save(block, now)` → backup (N1), replace the block, atomic write with `QSaveFile` beside the real target (N6), clear error text on every failure | `hypr-displays:21,328-337` |
| `src/backend.h`, `src/backend.cpp` | `Backend(Hyprland&, ConfigFile&)`. Properties: `monitors` (a `QVariantList` of maps for the canvas), `selected`, `workspaces`, `workspacesManagedByOmarchy`, `status`, `statusLevel` (info, warning, error), `ready`. Invokables: `reload`, `select`, `setEnabled`, `setMode`, `setScale`, `setRotation`, `setWorkspaceMonitor`, `beginDrag`, `dragTo`, `endDrag`, `apply`, `save` | the state and handlers in `hypr-displays:58-345` |
| `src/theme.h`, `src/theme.cpp` | template `Theme` (accent, readable foreground, `radius` from Hyprland) | colors fixed in `hypr-displays:154,245,317,326,332` |
| `src/translator.h`, `src/translator.cpp` | template `Translator`: follows `~/.config/omarchy/language` live, falls back `pt-BR` → `pt` → English (Q2) | — |
| `src/Main.qml` | `ApplicationWindow` 1000×640, Material dark, accent and radius from `theme`; status bar with Reload, Apply, Save; shortcuts; `?` overlay; empty and error states | `hypr-displays:58-127` |
| `src/MonitorCanvas.qml` | the drawing: one rectangle per enabled monitor, drag with snap, labels with `elide` and `textFormat: Text.PlainText` (monitor names come from EDID, so they are untrusted text) | `hypr-displays:242-305` |
| `src/MonitorPanel.qml` | the side panel: name, enabled switch, resolution, scale, rotation | `hypr-displays:92-109,160-173` |
| `src/WorkspacePanel.qml` | workspaces 1–10, or the "Managed per monitor by Omarchy." text | `hypr-displays:111-116,175-193` |
| `src/resources.qrc`, `src/i18n/en.json`, `src/i18n/pt-BR.json` | QML and catalogs compiled into the binary; `pt-BR.json` has every visible string (Q2) | — |
| `tests/hypr-displays_tests.pro` | compiles `../src/*.cpp` except `main.cpp` with the test files | `tests/*.py` |
| `tests/main.cpp` + `tests/layout_tests.cpp`, `tests/luaconfig_tests.cpp`, `tests/hyprland_tests.cpp`, `tests/configfile_tests.cpp`, `tests/backend_tests.cpp`, `tests/theme_tests.cpp` | one Qt Test class per subject, run by one binary | — |
| `tests/fixtures/monitors.json` | kept as is (made-up serial) | — |
| `tests/fixtures/expected-block.lua` | golden output, made once by the Python core from the fixture (see step 6) | — |
| `pkgbuild/PKGBUILD`, `pkgbuild/hypr-displays.desktop`, `pkgbuild/hypr-displays.svg` | package, launcher entry, icon (template) | `install.sh`, `hypr-displays.desktop` |

Choices that differ from the template, on purpose:

- **No `dbus` module and no `xdg-desktop-portal`.** The template adds them for file dialogs. This app never
  opens a file dialog.
- **Several test files in one test binary.** The template has one `.cpp`. With about 75 tests, one class per
  subject is easier to read; `tests/main.cpp` runs each class with `QTest::qExec`. It is still one binary
  and one `bin/test`.
- **`fitView` lives in C++.** It is a small calculation, but the drag freezes it (`hypr-displays:290,296`),
  so it is tested like the rest of the logic.

### Porting rules for the logic

- **Index, not identity.** Python compares objects with `is` and keys a dict by monitor
  (`hypr_displays_core.py:126,138-148`). C++ uses `QList<Monitor>` and indexes; the `before` map becomes a
  `QList<QRectF>` in the same order.
- **Same rounding as Python.** Python's `round()` rounds halves to even; `std::round` rounds them away from
  zero. Centered offsets like `(new_len - child_len) / 2` can end in `.5`. Use one helper,
  `roundHalfEven` (`std::nearbyint` in the default rounding mode), wherever Python calls `round()`.
  `int(self.x)` in `Monitor.lua` truncates: keep the truncation.
- **Same number format.** `fmt_num` is `"%.6f"` without trailing zeros: `QString::number(v, 'f', 6)` then
  strip. `round(r, 2)` for refresh rates: same helper with a factor of 100.
- **Same order.** `min()` in `_free_spot` keeps the first of equal candidates; `std::min_element` does too,
  as long as the candidate list is built in the same order.
- **Errors without exceptions.** `replace_block` raises `ValueError`; in C++ it returns
  `std::optional<QString>` plus an error string. `omarchy_manages_workspaces` raises `RuntimeError`; in C++
  `Hyprland` returns the error text and `Backend` shows it.

## 4. Tests

- **Tool:** Qt Test (`QT += testlib`), part of `qt6-base`, the tool the `omarchy-app` skill uses. Data-driven
  tests (`_data()` functions) replace the Python loops.
- **Run:** `bin/test`. It builds `build/tests/hypr-displays_tests` and runs it with
  `QT_QPA_PLATFORM=offscreen`. No display, no Hyprland. Fixtures are found with `QFINDTESTDATA`.
- **Fake `hyprctl`:** a shell script written into a `QTemporaryDir`, as in the template's rounding test. It
  prints a JSON file per sub-command and exits with a chosen code.
- **Files:** every test that reads or writes a config file uses `QTemporaryDir`. Nothing is written inside
  the repository (today `tests/test_cli.py:17-26` creates `tests/_link_test/`).

### Mapping of the 48 Python tests

| Python | Tests | C++ class | Notes |
| --- | --- | --- | --- |
| `ParsingTest` | 3 | `LayoutTests` | same names in camelCase |
| `MonitorTest` | 7 | `LayoutTests` | `test_lua` moves to `LuaConfigTests` |
| `GeometryTest` | 7 | `LayoutTests` | |
| `ResizeTest` | 15 | `LayoutTests` | `assert_joined` becomes a helper; loops become `_data()` rows |
| `SnapTest` | 4 | `LayoutTests` | |
| `WorkspacesTest` | 4 | `LuaConfigTests` | |
| `ConfigBlockTest` | 6 | `LuaConfigTests` | |
| `CliTest.test_version_runs_without_gtk_or_hyprland` | 1 | `bin/test` smoke check | runs `build/hypr-displays --version` with `WAYLAND_DISPLAY` and `DISPLAY` unset |
| `CliTest.test_finds_core_module_through_a_symlink` | 1 | dropped | a single binary has no module to find; this test has nothing left to check |

That is 47 ported, 1 dropped with a reason. New tests, at least: rounding (halves), `isSafeName`, `enable`,
`scaleChoices`, `fitView`, golden block, `Hyprland` (fake `hyprctl`: success, failure, missing tool,
timeout, Omarchy answer parsing), `ConfigFile` (backup, no backup when the file is missing, nothing written
on `BEGIN` without `END`, read-only folder, symlink), `Backend` (load, last monitor, re-enable placement,
resize, Apply and Save through fakes, every error message), `Theme` and `Translator` (template tests).

QML is not covered by unit tests (interview #7: the window stays thin and only calls the logic). It is
checked with the offscreen harness from the skill ("Loop", item 4), run from the scratchpad, plus a manual
run in Hyprland.

## 5. Dependencies (each one needs the Maker's approval, interview #10)

| Dependency | Kind | Why | Already on Omarchy? |
| --- | --- | --- | --- |
| `qt6-base` | runtime + build | QtCore, QtGui, JSON, `QProcess`, `QSaveFile`, `QFileSystemWatcher`; `qmake6`; Qt Test | yes [confirmed 6.12.0] |
| `qt6-declarative` | runtime | QML engine, Qt Quick, Quick Controls with the Material style | yes [confirmed 6.12.0] |
| `qt6-wayland` | runtime | a native Wayland window on Hyprland instead of XWayland; the skill's `PKGBUILD` lists it | yes [confirmed 6.12.0] |
| `hyprland` | runtime | `hyprctl`; the app needs it today too. Not in the `PKGBUILD` `depends` (Q8); the window reports when Hyprland is not running (N4) | yes |
| `gcc`, `make` (`base-devel`) | build | compile; `makepkg` builds the package | yes [confirmed] |
| `archlinux:latest` container | CI only | GitHub's Ubuntu runners do not ship the same Qt 6 as Arch; testing on Arch matches the users | — |

Not added, on purpose: `dbus` / `xdg-desktop-portal` (no file dialogs), `qt6-svg` (the icon is drawn by the
launcher, not by the app), `qt6-multimedia` and `ffmpeg` (no media), CMake (the skill says qmake6), any JSON,
test or Lua library (Qt has what we need).

Removed at the end (step 14): Python 3, `python-gobject`, `gtk4` (and the `python-cairo` question from the
survey goes away).

## 6. What happens to the Python version and the other files

Where the work happens (Q10): `main` keeps only the Python app until the end. Steps 2 to 14 happen on the
branch `rewrite-cpp`, in a separate copy of the repository (a `git worktree` beside this folder, for example
`~/git/hypr-displays-cpp`). The Maker merges the branch into `main` at the end of step 14. The table below
describes the branch.

| Item | During the rewrite (steps 2–13, branch `rewrite-cpp`) | After the switch (step 14, then merged into `main`) |
| --- | --- | --- |
| `hypr-displays`, `hypr_displays_core.py` | stay, unchanged; still the app users install | deleted |
| `tests/test_*.py` | stay and still run; they live beside the C++ tests (`unittest` only picks `test*.py`) | deleted |
| `install.sh` | stays (installs the Python app) | deleted; `bin/install` replaces it. README tells old users to run `./install.sh --uninstall` from 0.2.0 first (see risk R5) |
| `hypr-displays.desktop` (root) | stays | deleted; `pkgbuild/hypr-displays.desktop` replaces it |
| `.github/workflows/tests.yml` | gets a second job, `cpp`, in an Arch container (`bin/build`, `bin/test`); the Python job stays | the Python job and `bash -n install.sh` are removed |
| `CLAUDE.md` | gets the C++ commands beside the Python ones (step 2) | Python commands removed |
| `.gitignore` | adds `/build/`, `/pkgbuild/pkg/`, `/pkgbuild/src/`, `*.pkg.tar.*` | same |
| `LICENSE` | adds the template attribution line (Omacut and Monologue, MIT, David Heinemeier Hansson) in step 2 | same |
| `README.md` | unchanged until step 13 | describes the C++ app |

Bug fixes needed during the rewrite go into both versions only if the Maker asks. Otherwise the Python version
is frozen after 0.2.0. Users who install from `main` get the Python app until the merge.

## 7. New commands for `CLAUDE.md`

In English (interview #17). During the rewrite (in the `rewrite-cpp` copy; `main` keeps the Python commands, Q10):

```markdown
## Commands
- Build: `bin/build` (C++ app, into `build/hypr-displays`)
- Test: `bin/test` (run before saying you are done)
- Run: `build/hypr-displays` (needs a Hyprland session)
- Python app, until step 14 of `docs/planos/reescrita-cpp-qt.md`:
  `python3 -m unittest discover -s tests -v` and `./hypr-displays`
```

After step 14, only the first three lines. The `.claude/settings.json` lists follow (interview #11):
`bin/build`, `bin/test` and `build/hypr-displays --version` can run without asking; `bin/install` always asks
(it installs a system package with `sudo`).

## 8. Steps

Each step leaves the project working, and `bin/test` (from step 2 on) plus the Python tests (until step 14)
pass at the end of it. Commits only with the Maker's OK. Step 1 and steps 15–16 are committed on `main`
(interview #13). Steps 2–14 are committed on the branch `rewrite-cpp`, in its separate copy, and the
Maker merges it into `main` at the end of step 14 (Q10).

1. **Release 0.2.0 from the Python app (Campaign item a).**
   Delivers: `VERSION = "0.2.0"` in `hypr-displays:20`; `CHANGELOG.md` gets a `0.2.0` section with the
   resize fix and the missing Omarchy workspace manager entry (`fbacba3`); a `v0.2.0` tag after the Maker's OK.
   Check: `python3 -m unittest discover -s tests -v` passes 48 tests; `./hypr-displays --version` prints
   `hypr-displays 0.2.0`.

2. **Qt skeleton from the templates.**
   Delivers: the branch `rewrite-cpp` from `main` after step 1 and its separate copy
   (`git worktree add ~/git/hypr-displays-cpp -b rewrite-cpp`; making it is the Maker's OK, like any git
   change); in that copy: `hypr-displays.pro`, `bin/build`, `bin/test`, `src/main.cpp` (with `--version`), `src/theme.*`,
   `src/translator.*`, `src/Main.qml` (empty window with the theme and its title in `qsTr()`), `src/resources.qrc`,
   `src/i18n/en.json`, `src/i18n/pt-BR.json` (Q2), the `Translator` created in `main.cpp` so it follows
   `~/.config/omarchy/language` live, `tests/hypr-displays_tests.pro`, `tests/main.cpp`,
   `tests/theme_tests.cpp` (the template `Theme` and `Translator` tests, with a temporary language file set
   once to `en` and once to `pt-BR`: the same string comes out in English and in Portuguese),
   `.gitignore` lines, attribution in `LICENSE`, C++ commands in `CLAUDE.md`.
   Check: `bin/build` and `bin/test` pass; `build/hypr-displays --version` prints the version without a
   display; `build/hypr-displays` opens a dark window with the Omarchy accent and its title in the Omarchy
   language (Portuguese on a `pt-BR` machine); Python tests still pass.

3. **CI for the C++ code.**
   Delivers: a `cpp` job in `.github/workflows/tests.yml`, in an `archlinux:latest` container, that installs
   `base-devel qt6-base qt6-declarative` and runs `bin/build` and `bin/test`. The Python job stays.
   Check: both jobs are green on GitHub after the branch `rewrite-cpp` is pushed (the workflow runs on
   every push, `tests.yml:3-5`; Maker's OK for the push). `main` is not touched.

4. **Port the geometry logic.**
   Delivers: `src/layout.*` with `Monitor`, `parseMode`, `formatNumber`, `modeLabel`, `roundHalfEven`,
   `overlaps`, `touches`, `layoutProblems`, `normalize`, `snap`; `tests/layout_tests.cpp` with the
   `ParsingTest`, `MonitorTest` (except `test_lua`), `GeometryTest` and `SnapTest` cases, plus rounding tests.
   Check: `bin/test` shows 20 ported cases passing with the same expected values as the Python tests.

5. **Port resize and reflow.**
   Delivers: `resize`, `reflow`, `follow`, `slide`, `freeSpot`, `along` in `src/layout.cpp`; the 15
   `ResizeTest` cases (loops as `_data()` rows).
   Check: `bin/test` passes them all, including `test_every_scale_and_rotation_on_either_screen` and
   `test_grid_does_not_end_up_overlapping`.

6. **Port the Lua output and the config block.**
   Delivers: `src/luaconfig.*`; `MonitorTest.test_lua`, the 4 `WorkspacesTest` and 6 `ConfigBlockTest`
   cases; `isSafeName` (N5) with tests; `tests/fixtures/expected-block.lua`, made once with the Python core
   from `tests/fixtures/monitors.json` (one-off command written in the commit message), and a test that the
   C++ block is byte for byte the same.
   Check: `bin/test` passes; the golden test fails if a single character of the Lua output changes.

7. **The `hyprctl` boundary.**
   Delivers: `src/hyprland.*`; `parseOmarchyCheck` in `luaconfig`; `tests/hyprland_tests.cpp` with a fake
   `hyprctl` (JSON answers, eval success, eval failure, the Omarchy "absent" answer, an unexpected answer,
   missing tool, timeout, no `HYPRLAND_INSTANCE_SIGNATURE`).
   Check: `bin/test` passes; a manual call in a Hyprland session reads the same monitors as
   `hyprctl monitors all -j`.

8. **Save with a backup.**
   Delivers: `src/configfile.*`; `tests/configfile_tests.cpp`: backup has the old content; no backup when
   the file does not exist yet; after a sixth Save only the 5 newest `*.hypr-displays.bak.*` files remain, and
   a `monitors.lua.bak.<time>` made by someone else is still there; `BEGIN` without `END` writes nothing (no backup, no change); read-only folder
   gives a clear error and leaves the file as it was; a symlinked `monitors.lua` stays a symlink and its
   target gets the new text (N6). First check whether `QSaveFile` follows symlinks (its docs do not say,
   <https://doc.qt.io/qt-6/qsavefile.html>); if not, resolve the target with `QFileInfo::canonicalFilePath()`
   first.
   Check: `bin/test` passes; only temporary folders are touched.

9. **Backend.**
   Delivers: `src/backend.*` with every action from the parity table (B1–B19), `enable`, `scaleChoices`,
   `fitView` in `layout`; `tests/backend_tests.cpp` driving it with the fake `hyprctl` and a temporary config.
   Check: `bin/test` passes: load, select, last monitor refused (B9), re-enable placement (B10), resize keeps
   the layout joined (B7), Omarchy managed workspaces (B12), Apply sends the same Lua as the golden file,
   Save writes backup + block + reload, and each failure sets `statusLevel` to `error` with a message.

10. **The window in QML.**
    Delivers: `src/Main.qml`, `src/MonitorCanvas.qml`, `src/MonitorPanel.qml`, `src/WorkspacePanel.qml`;
    shortcuts `Ctrl+S` Save, `Ctrl+Return` Apply, `Ctrl+R` and `F5` Reload, Space = Apply, `?` overlay listing every
    shortcut, `Q` quit (Q4; the "ask first" part comes in step 11);
    states: loading, no Hyprland, no monitors, error. Every visible string in `qsTr()` (QML) or `tr()`
    (`Backend` messages), with `%1` placeholders, never glued sentences; `src/i18n/pt-BR.json` with every
    one of them; numbers (scale, refresh rate) through `Qt.locale()`; colors from `theme` and Material, none
    fixed in the code. A test in `tests/backend_tests.cpp` loads the `Translator` with a `pt-BR` language
    file and checks that a `Backend` error message comes out in Portuguese.
    Check: the offscreen harness from the skill (in the scratchpad, never in the repo) saves a screenshot of
    the window with the fixture; then a manual run in Hyprland with
    `HYPR_DISPLAYS_CONFIG=<scratch file> build/hypr-displays`, going through B1–B19 and N1–N7. Look at
    the window in `pt-BR` and in `en` (switching the language is the Maker's call, since it changes their
    desktop): longer Portuguese words must not clip, and nothing may stay in English in `pt-BR`. The real
    `~/.config/hypr/monitors.lua` is not touched in this step.

11. **Undo, redo and quit confirmation (decided in Q4).**
    Delivers: undo and redo (`Ctrl+Z`, `Ctrl+Shift+Z`) as a stack of layout snapshots in `Backend`; `Q`
    asks first when there are changes not applied or not saved; the shortcut table for the README.
    Check: `bin/test` covers undo, redo and the "unsaved changes" flag; manual check in the window.

12. **Package.**
    Delivers: `pkgbuild/PKGBUILD` (`depends=('qt6-base' 'qt6-declarative' 'qt6-wayland')`; no `hyprland`, decided in Q8),
    `pkgbuild/hypr-displays.desktop` (`Name=Displays`, `Name[pt_BR]=` and `Comment[pt_BR]=` in Portuguese, `Exec=hypr-displays`, `Icon=hypr-displays`,
    `StartupWMClass=hypr-displays`, `Categories=Settings;HardwareSettings;`), `pkgbuild/hypr-displays.svg`,
    `bin/install`.
    Check: `cd pkgbuild && makepkg -f` builds the package without installing it, and
    `pacman -Qlp hypr-displays-*.pkg.tar.zst` lists `/usr/bin/hypr-displays`, the `.desktop`, the icon and
    the license. Installing it (`bin/install`) is done by the Maker.

13. **Parity check and documents.**
    Delivers: `README.md` for the C++ app (screenshot from the offscreen harness with the default accent and
    the made-up fixture, requirements, `bin/install`, shortcut table, development section, floating window rule
    with the new class); `CHANGELOG.md` "Unreleased" section; `CLAUDE.md` commands; the parity table above
    filled with "checked" by the Maker.
    Check: the Maker runs the installed package on their machine, goes through the parity table and says yes.

14. **Remove the Python version and release 0.3.0.**
    Delivers: delete `hypr-displays` (the script), `hypr_displays_core.py`, `tests/test_core.py`,
    `tests/test_cli.py`, `install.sh`, the root `hypr-displays.desktop`, the Python CI job; `CLAUDE.md` keeps
    only the C++ commands; `CHANGELOG.md` `0.3.0` section with the migration note and the window class change
    (`io.github.evertonlm.HyprDisplays` → `hypr-displays`, with the updated `o.window` rule, Q3); tag `v0.3.0` after the
    Maker's OK.
    All of this on the branch `rewrite-cpp`. Then the Maker changes the required checks on `main` to the
    `cpp` job (Q7), merges `rewrite-cpp` into `main`, tags `v0.3.0` on `main` and removes the separate copy
    (`git worktree remove`) (Q10).
    Check: on the branch, `bin/build` and `bin/test` pass, CI is green and
    `git grep -n -i -E "python|gtk|install\.sh"` finds only the changelog history; after the merge, CI is
    green on `main`.

15. **Reposition the others when a middle monitor is disabled (Campaign item b).**
    Delivers: a test first (A | B | C, disable B: C moves next to A, keeping its alignment), then the fix in
    `src/layout.cpp`, reusing `reflow` from step 5, called by `Backend::setEnabled`.
    Check: the new test fails before the fix and passes after; all other tests still pass.

16. **Plan the saved arrangements per set of monitors (Campaign item c).**
    Delivers: a separate architect plan, `docs/planos/arranjos-por-conjunto.md`: where arrangements are stored,
    how the app recognizes a set of monitors (connector names or make + model, never the serial), what
    happens on hotplug, and how it lives with Omarchy's own monitor scripts
    (`omarchy-hyprland-monitor-clamshell`, `omarchy-hyprland-monitor-scaling`, which also edit
    `monitors.lua`).
    Check: the Maker approves that plan; it becomes its own chain.

### Where the Campaign items go (interview #12)

| Order | Item | Step | Why there |
| --- | --- | --- | --- |
| 1 | (a) release 0.2.0 | 1 | the resize fix is ready and tested; users get it now, not after the rewrite |
| 2 | rewrite | 2–14 | the Maker's priority |
| 3 | (b) reposition on disable | 15 | done once, in C++; doing it in Python first means writing it twice |
| 4 | (c) arrangements per set | 16, then its own chain | it is a new feature with open design questions; it needs its own plan |

## 9. Risks and what can break

| # | Risk | Impact | What reduces it |
| --- | --- | --- | --- |
| R1 | Different rounding (Python rounds halves to even) or number format gives different positions or Lua text | a saved layout moves by 1 point, or the block changes on every save | `roundHalfEven`, the ported tests with the same expected values, the golden block test (step 6) |
| R2 | The app id changes from `io.github.evertonlm.HyprDisplays` to `hypr-displays` (the skill wants one name for binary, package, `.desktop`, icon and app id) | window rules users wrote from the README (`README.md:77`) stop matching | decided (Q3): the `0.3.0` CHANGELOG section says the class changed and shows the new rule; the README rule uses `hypr-displays` |
| R3 | Omarchy's `omarchy-hyprland-monitor-scaling` also edits `monitors.lua`: it changes the scale of a one-line `hl.monitor` rule for the monitor, and our block has one-line rules [confirmed in its source, lines 99-140] | after an Omarchy scale shortcut, our block can change outside the app; the next Save overwrites it with what the app shows | the app reads the live state on start and on Reload, so it shows the new scale; documented; checked again in step 16 |
| R4 | Every Save adds a backup file; `~/.config/hypr/` already holds `monitors.lua.bak.<time>` files made by hand or by agents [confirmed] | the folder fills up, or pruning deletes backups that are not ours | decided (Q5): keep the 5 newest; the app's own name (`.hypr-displays.bak.`) means it only ever deletes its own files |
| R5 | Old users keep `~/.local/bin/hypr-displays` and `~/.local/share/applications/hypr-displays.desktop` from `install.sh`; both come before the package's files | they keep running the Python app after installing the package | README and changelog: run `./install.sh --uninstall` from 0.2.0 first; `bin/install` prints a warning when `~/.local/bin/hypr-displays` exists |
| R6 | The GitHub rule on `main` requires the three Python checks (survey, "Leis do Reino") | removing the Python job in step 14 blocks pull requests | decided (Q7): the Maker changes the required checks to the `cpp` job in step 14, before the push |
| R7 | Synchronous `hyprctl` calls block the window if Hyprland does not answer | a frozen window | a timeout (2 s) on every call and an error message (N4) |
| R8 | Drag in QML loses the mouse or the snap feels different (the skill lists traps: `preventStealing`, `ListView` positions) | worse dragging than today | `MouseArea` with `preventStealing: true`, the same 14-pixel snap in screen pixels, frozen view during the drag (as `hypr-displays:290-297`); manual check in step 10 |
| R9 | The CI image (`archlinux:latest`) changes Qt version without notice | CI breaks for reasons outside the project | acceptable; it matches what users run. Pin the image only if it becomes a problem |
| R10 | Monitor names or descriptions with markup are shown as rich text | a crafted EDID could inject markup | `textFormat: Text.PlainText` on every label (rule from the `omarchy` skill, `plugins.md`) |
| R11 | `main` changes while the branch `rewrite-cpp` is open (a Python fix, documents from the Escriba) | merge conflicts at the end of step 14 | Python is frozen after 0.2.0; merge `main` into the branch whenever `main` changes, so the final merge is small (Q10) |

## 10. Decisions

The Maker decided every open question on 2026-11-30 (Mesa questions #18 to #27, recorded in
`docs/montagem/entrevista.md`, section "Plano da reescrita"). The rest of this plan already follows them;
other sections point here as Q1 to Q10.

- **Q1. Versions (#18).** The Python app ships as 0.2.0 now (step 1); the C++ app ships as 0.3.0 (step 14).
- **Q2. Language of the window (#19).** English and Brazilian Portuguese in the rewrite. The template
  `Translator` follows `~/.config/omarchy/language` live; `src/i18n/en.json` and `src/i18n/pt-BR.json` are
  compiled in; any other language shows English (N7; steps 2 and 10). This replaces "texts in English" from
  interview #9 for the window only, and settles the conflict with the `omarchy-app` skill. README, docs,
  code and comments stay in English (interview #1).
- **Q3. App id (#20).** One name, `hypr-displays`, for binary, package, `.desktop`, icon and window class, as
  the skill asks. The `0.3.0` CHANGELOG says the class changed from `io.github.evertonlm.HyprDisplays` and
  shows the new `o.window` rule (R2; steps 12 to 14).
- **Q4. Keyboard (#21).** Everything the `omarchy-app` skill asks for: `Ctrl+S` Save, `Ctrl+Return` and Space
  Apply, `Ctrl+R` and `F5` Reload, `?` overlay, `Q` quit, asking first when there are unsaved changes, and
  undo/redo. Undo/redo and the quit question are their own step (N3; steps 10 and 11).
- **Q5. Backups (#22).** Save makes `monitors.lua.hypr-displays.bak.<unix time>` and keeps the 5 newest of
  them, deleting older ones. The app's own name means it never deletes `monitors.lua.bak.<time>` files made
  by hand or by agents, which already exist in `~/.config/hypr/` (N1, R4; step 8).
- **Q6. Agent commands (#23).** Later. The rewrite only does what the app does today: `hypr-displays` with no
  arguments opens the window, and `--version` is the only option (section 11).
- **Q7. GitHub rule on `main` (#24).** The Maker changes the required checks to the `cpp` job in step 14,
  before merging the branch that removes the Python job (R6).
- **Q8. `hyprland` in `depends` (#25).** Not listed. The window says when Hyprland is not running (N4;
  section 5; step 12).
- **Q9. Where the package goes (#26).** Local install only, with `bin/install`. The AUR is decided after
  0.3.0 (section 11).
- **Q10. Where the rewrite happens (#27).** In a separate copy: the branch `rewrite-cpp` in its own
  `git worktree`, for steps 2 to 14. `main` keeps the Python app; step 1 and steps 15–16 happen on `main`.
  The Maker merges the branch into `main` at the end of step 14 (sections 6 and 8).

## 11. Out of this plan, and why

- **Languages other than English and `pt-BR`:** each one is a single `src/i18n/<code>.json` later (Q2).
- **Agent commands (`check`, `--json`, `skill install`):** later, by the Maker's decision on Q6; a Campaign item.
- **Mirroring, VRR, HDR, named workspaces:** Campaign "later" (interview #12).
- **Design of the arrangements per set of monitors:** step 16 makes its own plan.
- **Moving monitors with the arrow keys:** not asked by the interview or the skill; can come later.
- **The skill's `~/Work/<name>` folder and `git init`:** the project already exists in this repository; the
  skill itself says "unless the user says otherwise".
- **Publishing (AUR or `omacom/omarchy-pkgs`):** local install only for now; the AUR is decided after 0.3.0, and
  `omacom/omarchy-pkgs` is Omarchy's repository, not ours (Q9).
- **`docs/ARCHITECTURE.md`, `.claude/rules/*.md`:** the interview says they wait for this plan; the Escriba
  writes them from it after approval.
