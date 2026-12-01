# Parity check: C++ app vs. Python 0.2.0

Step 13 of the rewrite plan ([`docs/planos/reescrita-cpp-qt.md`](planos/reescrita-cpp-qt.md), section 2).
The Maker runs the installed package (`bin/install`) and goes through every line. Mark a line with
"yes" when the C++ app does it, or write what went wrong.

To try Save without touching your real config:

```bash
HYPR_DISPLAYS_CONFIG=/tmp/monitors-test.lua hypr-displays
```

## Behavior that must not change

The plan lists where each one is in the Python app.

| # | Behavior | Checked by the Maker |
| --- | --- | --- |
| B1 | Read monitors from `hyprctl monitors all -j`; show make + model, never the serial | yes (Maker, 2026-12-01) |
| B2 | Keep the current mode even when it is not in `availableModes`; a disabled monitor without a size uses its first mode | yes (automated tests) |
| B3 | Logical size = mode / scale, width and height swapped for 90° and 270° | yes (automated tests) |
| B4 | Drag a monitor; edges snap (side, above/below, aligned, centered) within 14 screen pixels | yes (Maker, 2026-12-01) |
| B5 | After a drag, shift the layout so it starts at 0,0 | yes (Maker, 2026-12-01) |
| B6 | Overlap is an error and blocks Apply and Save; a screen that touches no other is a warning | yes (Maker, 2026-12-01) |
| B7 | Changing resolution, scale or rotation keeps the screens around it joined, with the same side and alignment | yes (Maker, 2026-12-01) |
| B8 | A refresh-rate-only change (same size) moves nothing | yes (automated tests) |
| B9 | The last enabled monitor cannot be disabled | yes (Maker, 2026-12-01) |
| B10 | A monitor that is enabled again goes to the right of the others, aligned to the top | yes (Maker, 2026-12-01) |
| B11 | Scale choices: the fixed list plus the monitor's current scale | yes (Maker, 2026-12-01) |
| B12 | If Omarchy's per-monitor workspace manager is active, the app does not touch workspaces and says so | yes (Maker, 2026-12-01) |
| B13 | Otherwise, workspaces 1–10: rules first, then where they are open, then the first enabled monitor; first workspace of each monitor is `default = true` | yes (Maker, 2026-12-01) |
| B14 | Apply: `hyprctl eval` of the generated lines, then move open workspaces; changes only the session | yes (Maker, 2026-12-01) |
| B15 | Save: replace only the managed block (or append it), stop on `BEGIN` without `END`, write atomically, `hyprctl reload`, show `hyprctl configerrors`, move open workspaces | yes (Maker, 2026-12-01) |
| B16 | A monitor-only save removes old workspace rules from the block | yes (automated tests) |
| B17 | `HYPR_DISPLAYS_CONFIG` changes the file that Save writes | yes (automated tests) |
| B18 | `hypr-displays --version` works without a display and without Hyprland | yes (automated tests) |
| B19 | Reload re-reads everything from Hyprland | yes (automated tests) |
| B20 | The exact Lua text: number format (`1.25`, `60`, `59.94`), `position = "XxY"` with whole numbers, `transform` only when not 0 | yes (automated tests) |

## New behavior

| # | Behavior | Checked by the Maker |
| --- | --- | --- |
| N1 | Save copies `monitors.lua` to `monitors.lua.hypr-displays.bak.<unix time>` before writing; if the copy fails, nothing is written. Only the 5 newest of these are kept. Other `*.bak.*` files are never touched | yes (Maker, 2026-12-01) |
| N2 | Theme accent and window rounding follow Omarchy live; fallback `#FFD60A` without Omarchy | yes (Maker, 2026-12-01) |
| N3 | Keyboard shortcuts for Save, Apply and Reload, Space = Apply, a `?` overlay, `Q` to quit (asks first with unsaved changes), undo and redo | yes (Maker, 2026-12-01) |
| N4 | A clear message in the window for every failure: no Hyprland, `hyprctl` missing or failing, no monitors, file not readable or not writable, backup failed, reload failed | yes (automated tests) |
| N5 | Refuse Apply and Save when a monitor name is not a plain connector name (`^[A-Za-z0-9._-]+$`), because the name goes into Lua code | yes (automated tests) |
| N6 | Save writes through a symlinked `monitors.lua` instead of replacing the link with a file | yes (automated tests) |
| N7 | The window follows the language picked in Omarchy (`~/.config/omarchy/language`), live; English and `pt-BR` ship in the binary; any other language shows English | yes (Maker, 2026-12-01) |

## Changes found during the check (2026-12-01)

- **B11:** the scale list is no longer the fixed Python list. Each monitor shows only the scales Hyprland
  accepts for its mode (whole logical pixels on a 1/120 grid), plus the current scale.
- **New:** Apply and Save first check that the monitors did not change outside the app, and afterwards check
  that Hyprland shows the layout that was sent. A half-applied layout is put back.
