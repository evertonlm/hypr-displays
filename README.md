# hypr-displays

[![tests](https://github.com/evertonlm/hypr-displays/actions/workflows/tests.yml/badge.svg)](https://github.com/evertonlm/hypr-displays/actions/workflows/tests.yml)

A small graphical tool to arrange your monitors and assign workspaces in
[Hyprland](https://hypr.land), made for the **Lua config** (Hyprland 0.56+,
as used by [Omarchy](https://omarchy.org)).

Drag the screens to where they sit on your desk, pick which monitor each
workspace opens on, and save. No more hand-editing `monitors.lua`.

![Screenshot](docs/screenshot.png)

## Why

Tools like `nwg-displays` write the old `hyprland.conf` (hyprlang) format.
Hyprland's Lua config doesn't read those files, so the layout is lost on the
next reload. `hypr-displays` writes plain `hl.monitor(...)` and
`hl.workspace_rule(...)` calls instead.

## What it does

- **Drag the monitors** on a canvas. Edges snap together: side by side,
  above or below, aligned or centered.
- **Change resolution, scale and rotation** without opening gaps between the
  screens: the screens around the one you change move with it and keep their
  side and alignment.
- **Turn a monitor off without leaving a gap:** turn off the middle one of
  three and the one beyond it moves against the others, on the same side and
  with the same alignment. Turned on again, a monitor goes to the right.
- **Pick the monitor for each workspace** (1–10), or leave that to Omarchy:
  with Omarchy's per-monitor workspace manager active, the app shows no
  workspace choices and doesn't move workspaces.
- **Try with Apply before you Save.** Apply changes only the running session;
  Save writes the config file.
- **Warnings and blocks:** overlapping screens block Apply and Save; a screen
  that doesn't touch any other gets a warning (the mouse can't cross a gap).

Also: enable or disable each monitor (never the last enabled one), choose its
refresh rate, and undo or redo every change.

## Out of scope

- Writing the old `hyprland.conf` (hyprlang) format. The app only writes Lua.

Not done yet, but planned: see [Limitations](#limitations).

## Requirements

- **Hyprland 0.56 or newer, with the Lua config** (`hyprland.lua`). It does
  not work with `hyprland.conf` (hyprlang, the format of older Hyprland
  versions): Hyprland doesn't read the `hl.monitor(...)` lines the app saves,
  and Apply sends Lua code through `hyprctl eval`. When Hyprland is not
  running, the window says so.
- Qt 6: `qt6-base`, `qt6-declarative` and `qt6-wayland`.
- **Arch and Arch-based distributions** to install: `bin/install` builds and
  installs a pacman package with `makepkg`, so it needs `base-devel` (`gcc`,
  `make`, `makepkg`). On other distributions you can build it with
  `bin/build` (needs `qmake6`, `make`, a C++17 compiler and Qt 6) and run
  `build/hypr-displays`. There is no installer and no launcher entry there.

## How to run

```bash
git clone https://github.com/evertonlm/hypr-displays.git
cd hypr-displays
bin/install          # builds, then installs the package with makepkg (asks for sudo)
hypr-displays
```

It also shows up in the app launcher as **Displays**. Uninstall with
`sudo pacman -R hypr-displays`.

### Coming from the Python version (0.2.0 or older)

The old `./install.sh` put the app in `~/.local/bin` and
`~/.local/share/applications`, which come before the package's files: the old
app keeps running. `bin/install` warns when it finds them. Remove them first,
from this checkout:

```bash
git checkout v0.2.0
./install.sh --uninstall
git checkout -
```

The window class also changed: see [Floating window](#floating-window-optional).

### Keybinding (optional)

In `~/.config/hypr/bindings.lua` (Omarchy):

```lua
-- SUPER+CTRL+D is Omarchy's monitor panel, so add SHIFT.
o.bind("SUPER + CTRL + SHIFT + D", "Displays", { launch = "hypr-displays" })
```

Plain Hyprland Lua:

```lua
hl.bind("SUPER + CTRL + SHIFT + D", hl.dsp.exec_cmd("hypr-displays"))
```

### Floating window (optional)

```lua
o.window({ class = "hypr-displays" }, { float = true, center = true, size = { 1100, 700 } })
```

Versions 0.2.0 and older used the class `io.github.evertonlm.HyprDisplays`.
Rules with that class no longer match.

## Without Omarchy

The app saves to `~/.config/hypr/monitors.lua`. Omarchy's `hyprland.lua`
already loads that file. Without Omarchy, load it from your own
`~/.config/hypr/hyprland.lua`:

```lua
-- loads ~/.config/hypr/monitors.lua (the path is relative to hyprland.lua)
require("monitors")
```

Or point the app at a file your config already loads, with
`HYPR_DISPLAYS_CONFIG` (see [How it saves](#how-it-saves)). The Hyprland wiki
explains
[loading several config files](https://wiki.hypr.land/configuring/core/).

What changes without Omarchy:

- **Accent color:** the default yellow (`#FFD60A`), since there is no Omarchy
  theme to follow. Window corners still follow Hyprland's
  `decoration:rounding`.
- **Language:** the window is in English.
- **Workspaces:** the choice of monitor for workspaces 1–10 shows up, and
  Save writes `hl.workspace_rule(...)` lines for them.
- **Keybinding and floating window:** `o.bind` and `o.window` above are
  Omarchy helpers. Use the plain `hl.bind` line instead.

## Keyboard shortcuts

| Key | Action |
| --- | --- |
| `Ctrl+S` | Save to `monitors.lua` and apply |
| `Ctrl+Enter`, `Space` | Apply to this session only |
| `Ctrl+R`, `F5` | Reload from Hyprland |
| `Ctrl+Z` | Undo the last change |
| `Ctrl+Shift+Z` | Redo the change you undid |
| `?` | Show or hide the list of shortcuts |
| `Q` | Quit (asks first when changes are not saved) |

Closing the window asks too.

## Language

The window follows the language picked in Omarchy
(`~/.config/omarchy/language`), and changes live when you switch it. It ships
in English and Brazilian Portuguese; any other language, or no Omarchy, shows
English.

## How it saves

The app owns one block inside `~/.config/hypr/monitors.lua`:

```lua
-- BEGIN hypr-displays (generated by hypr-displays; edits inside this block are overwritten)
hl.monitor({ output = "eDP-2", mode = "2560x1600@240", position = "0x0", scale = 1.25 })
hl.monitor({ output = "HDMI-A-1", mode = "1920x1080@60", position = "2048x100", scale = 1 })
hl.workspace_rule({ workspace = "1", monitor = "eDP-2", default = true })
hl.workspace_rule({ workspace = "2", monitor = "HDMI-A-1", default = true })
...
-- END hypr-displays
```

- Everything outside the block is left alone.
- If the block doesn't exist yet, it's added at the end of the file.
  Remove any old `hl.monitor(...)` lines for the same outputs, so the two
  don't fight.
- If the file has the `BEGIN` line but no `END` line, the app writes nothing
  and asks you to fix the file by hand.
- The first workspace of each monitor is marked as its `default`. When
  Omarchy manages workspaces, the block has no workspace rules.
- A monitor name that isn't a plain connector name (letters, digits, `.`,
  `_`, `-`) is never written: Apply and Save refuse it.
- If `monitors.lua` is a symlink, the app writes to its target and the link
  stays.
- After saving, the app runs `hyprctl reload`, shows any config errors and
  moves open workspaces to their new monitors.

### Backups

Before every Save over an existing file, the app copies it to
`monitors.lua.hypr-displays.bak.<unix time>`, beside it. If the copy fails,
nothing is saved. It keeps the 5 newest of these copies and deletes the older
ones. Other backups, like `monitors.lua.bak.<time>`, are never touched.

To write somewhere else, set `HYPR_DISPLAYS_CONFIG`:

```bash
HYPR_DISPLAYS_CONFIG=~/.config/hypr/displays.lua hypr-displays
```

## Limitations

- Only monitors Hyprland can see (`hyprctl monitors all`) are shown.
- Workspaces 1–10 only. Named and special workspaces aren't managed.
- No mirroring, VRR, bit depth or HDR settings yet.
- Layouts are not saved per set of monitors (e.g. "docked" vs. "laptop only").
- The window speaks English and Brazilian Portuguese only.

## Tech stack

C++17 and Qt 6 Quick (Material style), built with `qmake6` and `make`, and
installed as an Arch package with `makepkg`.

## Development

```
src/        the app: logic (layout, luaconfig), hyprctl calls (hyprland),
            config file (configfile), app state (backend) and the QML window
tests/      Qt Test tests for the C++ in src/ (not main.cpp)
bin/        build, test and install scripts
pkgbuild/   PKGBUILD, .desktop file and icon
```

```bash
bin/build                  # builds build/hypr-displays
bin/test                   # runs the tests offscreen, then checks --version
build/hypr-displays        # runs the build (needs a Hyprland session)
```

The tests need no display and no Hyprland: they use a fake `hyprctl` and
temporary files. GitHub Actions runs them on every push, in an Arch container.
New logic goes in the logic files, with a test first.

## Contributing

Issues and pull requests are welcome. Use `bin/install` to try your changes,
and make sure `bin/test` passes.

## License

[MIT](LICENSE)
