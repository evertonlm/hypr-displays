# Changelog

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
