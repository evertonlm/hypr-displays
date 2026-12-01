# Changelog

## 0.3.0 — 2026-12-01

The app is rewritten in C++ with Qt Quick, the way Omarchy's own apps are
built. It does what 0.2.0 does, plus:

- **Install:** `bin/install` builds an Arch package and installs it with
  pacman. It needs `qt6-base`, `qt6-declarative` and `qt6-wayland`; Python,
  PyGObject and GTK 4 are no longer used.
- **Coming from 0.2.0:** the old `./install.sh` copies in `~/.local` run
  before the package. Remove them first: `git checkout v0.2.0`, then
  `./install.sh --uninstall`. `bin/install` warns when it finds them.
- **Window class changed** from `io.github.evertonlm.HyprDisplays` to
  `hypr-displays`. Window rules with the old class no longer match; use
  `o.window({ class = "hypr-displays" }, { float = true, center = true, size = { 1100, 700 } })`.
- Save first copies `monitors.lua` to `monitors.lua.hypr-displays.bak.<unix time>`
  and keeps the 5 newest of these copies. If the copy fails, nothing is saved.
- Save writes through a symlinked `monitors.lua`; the link stays a link.
- The window follows the Omarchy accent color, window rounding and language
  live. English and Brazilian Portuguese.
- Keyboard shortcuts, a `?` list of them, undo and redo, and a question
  before quitting with unsaved changes.
- A clear message in the window for every failure: no Hyprland, `hyprctl`
  missing, failing or not answering, no monitors, file not readable or not
  writable, backup failed, reload failed.
- Apply and Save refuse a monitor name that isn't a plain connector name.
- Turning off a monitor in the middle no longer leaves a gap: the screens
  beyond it move against the others, keeping their side and alignment.
- Apply and Save check the session before and after: they stop when the
  monitors changed outside the app (Omarchy's scale control, for example)
  and ask for Reload, and when Hyprland takes only part of an applied layout,
  Apply puts the previous one back and says which monitor differs.
- The scale list only offers scales Hyprland accepts for each resolution
  (whole logical pixels): 1.5 on a 2560x1600 screen is offered as 1.6, and a
  new resolution moves a scale that no longer fits to the nearest valid one.

## 0.2.0 — 2026-11-30

- With Omarchy's per-monitor workspace manager active, the app now leaves
  workspace assignment to Omarchy: it shows no workspace choices, does not move
  open workspaces, and Save removes older workspace rules from its block.
- Fixed: changing a display's scale, resolution or rotation left a gap (or an
  overlap) next to it, so the mouse could not cross. The displays around it now
  move with it and keep the same side and alignment.

## 0.1.0 — 2026-10-09

First release.

- Drag-and-drop monitor layout with edge snapping.
- Resolution, refresh rate, scale, rotation and enable/disable per monitor.
- Workspace 1–10 to monitor assignment.
- Apply (live session) and Save (managed block in `monitors.lua`).
- Monitor serial numbers are never shown (make + model only).
- Unit tests for the layout logic, run in CI.
