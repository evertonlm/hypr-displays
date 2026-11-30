# Plan: saved arrangements per set of monitors

- **Date:** 2026-11-30
- **Base:** branch `missao-8` (the C++ app after step 13 of `docs/planos/reescrita-cpp-qt.md`), commit `f6193b0`
- **Status:** waiting for the Maker's approval. Open questions are in section 10.
- **Origin:** step 16 of `docs/planos/reescrita-cpp-qt.md`; Campaign item (c) in `docs/montagem/entrevista.md`
  (#12: "arranjos salvos por conjunto de monitores (dock e só notebook)"). Interview #4 lists it as "later",
  not "never". Today the README lists it as a limitation (`README.md`, "Limitations").
- **Sources read:** `src/` (all files), `docs/montagem/entrevista.md`, `docs/planos/reescrita-cpp-qt.md`, the
  `omarchy` and `omarchy-app` skills, and Omarchy's own monitor code:
  `/usr/share/omarchy/default/hypr/monitor-workspaces.lua`, `/usr/share/omarchy/bin/omarchy-hyprland-monitor-watch`,
  `/usr/share/omarchy/bin/omarchy-hyprland-monitor-clamshell`, `/usr/share/omarchy/bin/omarchy-hyprland-monitor-scaling`.

Labels: **[confirmed]** means I read it in the code or ran it on this machine. **[assumption]** means it is not
verified yet; step 1 checks every assumption before any code is written.

## 1. Context

### The problem

A laptop user has two (or more) desks: docked (laptop + external monitor) and laptop only. Each set needs its
own layout. Example: docked, the laptop panel sits under the external monitor at scale 1.25; alone, it is at
`0x0`. Some users also turn the panel off when docked.

Today the app keeps one layout only:

- `Backend::save()` (`src/backend.cpp`) writes the lines of the monitors Hyprland sees now, through
  `luaconfig::luaLines()` and `luaconfig::makeBlock()`, into one managed block. Each Save replaces the
  whole block (`luaconfig::replaceBlock()`), so the layout of the other set is lost. [confirmed]
- Each line is `hl.monitor({ output = "<connector>", ... })` (`luaconfig::monitorLua()`). A Hyprland monitor
  rule is per output, not per set: the rule for `eDP-2` is the same whether the external monitor is plugged in
  or not. Static rules cannot say "the panel goes here when the dock is plugged in, and there when it is not".
  [confirmed for the rule format; how Hyprland re-applies rules on hotplug is an assumption checked in step 1]
- Worst case: the docked layout disables the panel (`hl.monitor({ output = "eDP-2", disabled = true })`).
  Unplugging the dock then leaves no enabled monitor until the user reloads by hand, or until Omarchy's
  clamshell code turns the panel back on. [assumption, step 1]

### Expected result

- Save stores the layout as the arrangement **for the set of monitors plugged in now**, and keeps the
  arrangements of the other sets.
- When the set of plugged-in monitors changes, Hyprland applies the saved arrangement for the new set, even
  when the app is not running.
- A set with no saved arrangement behaves exactly as today.
- The window shows which arrangements are saved and lets the user delete one.

## 2. Behavior

Everything the app does today stays (the parity table B1–B20 and N1–N7 in `docs/planos/reescrita-cpp-qt.md`).
New behavior:

| # | Behavior |
| --- | --- |
| A1 | **Save** stores the current layout as the arrangement of the current set (section 4), replacing an older arrangement of the same set, and keeps all other arrangements. Nothing else changes in Save: backup, atomic write, reload and config errors stay as they are. |
| A2 | **Apply** still changes only the session. It does not store an arrangement. |
| A3 | When a monitor is plugged in or unplugged, Hyprland itself (Lua in the managed block, section 5) looks up the arrangement of the new set and applies it. The app does not need to run. |
| A4 | When Hyprland starts or reloads its config, the same lookup runs, so the right arrangement is used after boot. |
| A5 | A set with no saved arrangement keeps today's behavior: the plain `hl.monitor` lines of the last Save, then Omarchy's catch-all rule (`output = ""`). |
| A6 | The window lists the saved arrangements (each one by its monitors, for example "BOE 0x0B87 + Dell Inc. DELL P2319H"), marks the current one, and lets the user delete one. Deleting takes effect on the next Save, like every other change, so Undo and the unsaved flag work as today. |
| A7 | Arrangements never contain a serial number, in the file or in the window (rule B1). |
| A8 | An arrangement never disables every monitor of its set (rule B9 holds per set). |
| A9 | Workspaces: unchanged. With Omarchy's workspace manager active, the app does not touch them (B12). Otherwise, the `hl.workspace_rule` lines stay global, as today (see section 11). |
| A10 | If the block holds arrangements the app cannot read (edited by hand, a newer format), the app says so and refuses to Save over them, instead of losing them silently. |

## 3. Where arrangements are stored

Two options, both without a new dependency.

| | S1: only in the managed block of `monitors.lua` | S2: a JSON file in `~/.config/hypr-displays/`, plus the block |
| --- | --- | --- |
| How | The block gets a Lua table with every arrangement. The app writes it and reads it back from its own block. | `arrangements.json` (`QJsonDocument`) is what the app reads; Save writes it and then generates the Lua block from it. |
| Source of truth | One: the file Hyprland reads | Two files that must agree |
| New code | a reader for the app's own Lua table (fixed format, round-trip tests) | JSON read and write (simple), a second atomic write, a second backup |
| Failure | a hand edit inside the block makes it unreadable: A10 stops the Save | the two files drift apart (JSON saved, block write failed, or the other way round) |
| Backup | the existing `monitors.lua.hypr-displays.bak.*` (N1) covers it | needs its own backup |
| Fits the project | the app already owns the block and nothing else (`luaconfig::replaceBlock()`) | a new folder under `~/.config` |

**Recommendation: S1.** One file, one backup, and the arrangements live where Hyprland needs them. The cost is a
small reader that only reads what `luaconfig` itself writes. The Maker decides (Q1).

## 4. How the app recognizes a set of monitors

- **By the monitor, not the connector.** Omarchy found that "a dock renames its connectors between plugs"
  (comment at the top of `/usr/share/omarchy/default/hypr/monitor-workspaces.lua`) [confirmed]. A set keyed by
  connector names (`eDP-2`, `DP-5`) would miss the same dock plugged in again.
- **Identity = make + model**, the same text the app already builds in `Monitor::fromJson()`
  (`src/layout.cpp`, `m.desc`, which leaves the serial out). Omarchy uses make, model **and** serial. The app
  does not, because of rule B1/A7. The cost: two monitors of the same model look the same. They are told apart
  the way Omarchy does it: by connector order when they first appear (`#2`, `#3` added to the identity).
  Whether the serial may be used is Q2.
- **The set** = the sorted identities of every monitor Hyprland lists in `hyprctl monitors all -j`, enabled or
  disabled, except `FALLBACK` (Omarchy skips it too, in `omarchy-hyprland-monitor-clamshell`) [confirmed]. Its
  key is the identities joined with `" + "`. The same key is built in C++ (tests) and in the Lua of the block
  (hotplug).
- **Inside the arrangement**, each monitor is stored by identity, never by connector. When the arrangement is
  applied, the Lua finds the connector of each identity among the monitors plugged in now and writes
  `hl.monitor({ output = "<that connector>", ... })`.

Assumption checked in step 1: in Lua, `hl.get_monitors()` (used in Omarchy's `monitor-workspaces.lua` and
`startup-cursor.lua`) also lists disabled monitors and gives make and model. If it does not list disabled ones,
the set is built from `monitor.description` with `desc:` matching (Hyprland's monitor rules accept
`output = "desc:<description>"`, see <https://wiki.hypr.land/0.56.0/Configuring/Basics/Monitors/>), and the plan
is updated before step 2.

## 5. What changes in monitors.lua

Only the managed block, as today. Everything outside it is untouched (B15). The block becomes:

```lua
-- BEGIN hypr-displays (generated by hypr-displays; edits inside this block are overwritten)
hl.monitor({ output = "eDP-2", mode = "2560x1600@240", position = "0x0", scale = 1.25 })
hl.monitor({ output = "HDMI-A-1", mode = "1920x1080@60", position = "2048x100", scale = 1 })
hl.workspace_rule({ workspace = "1", monitor = "eDP-2", default = true })   -- only when the app manages workspaces
local hypr_displays_arrangements = {
  ["BOE 0x0B87 + Dell Inc. DELL P2319H"] = {
    { id = "BOE 0x0B87", mode = "2560x1600@240", position = "0x0", scale = 1.25 },
    { id = "Dell Inc. DELL P2319H", mode = "1920x1080@60", position = "2048x100", scale = 1 },
  },
  ["BOE 0x0B87"] = {
    { id = "BOE 0x0B87", mode = "2560x1600@240", position = "0x0", scale = 1.25 },
  },
}
-- (fixed helper, the same text on every Save: builds the key of the monitors plugged in now, finds its
--  arrangement and calls hl.monitor() for each entry; registered with hl.on("monitor.added"),
--  hl.on("monitor.removed") through a one-shot hl.timer, and run once when the config loads)
-- END hypr-displays
```

- **The plain `hl.monitor` lines stay** (today's output of `luaconfig::luaLines()`). They are the fallback for
  a set with no arrangement (A5), and Omarchy's scripts read them: `omarchy-hyprland-monitor-clamshell` looks
  for the panel's `scale` in a one-line `hl.monitor` rule, and `omarchy-hyprland-monitor-scaling` edits it
  [confirmed in both scripts]. The arrangement entries are not `hl.monitor(...)` lines, so neither script reads
  or edits them.
- **`monitor.removed` waits one tick** with `hl.timer(..., { type = "oneshot", timeout = 1 })`, as Omarchy does,
  because Hyprland reports the removal from inside the teardown (`monitor-workspaces.lua`, the
  `hl.on("monitor.removed")` handler) [confirmed].
- **Untrusted text in Lua.** Identities come from EDID (make and model). They go into Lua strings, so they are
  written through one escaping function, `luaconfig::luaString()`, with tests for quotes, backslashes, newlines
  and `]]`. Connector names keep the existing `luaconfig::isSafeName()` check (N5).
- **No new Hyprland setting, no new file, no autostart line.** The block is plain Lua that Hyprland already loads.

## 6. Architecture

Same layers as the app (`docs/planos/reescrita-cpp-qt.md`, section 3). Nothing new runs `hyprctl` or touches
files except `Hyprland` and `ConfigFile`.

| File | Change |
| --- | --- |
| `src/layout.h`, `src/layout.cpp` | `Monitor` gets `identity` (make + model, `#n` for duplicates), filled after `fromJson()` by a new `assignIdentities(QList<Monitor>&)`. Pure, tested. |
| `src/arrangements.h`, `src/arrangements.cpp` (new) | Pure: `struct Arrangement { QString key; QList<Entry> entries; }`, `setKey(monitors)`, `fromLayout(monitors)`, `upsert(list, arrangement)`, `remove(list, key)`, `apply(arrangement, monitors)` (the C++ twin of the Lua lookup, used by tests and by the window to show what Hyprland will do). |
| `src/luaconfig.h`, `src/luaconfig.cpp` | `luaString()`, `arrangementsLua(list)` (the table + the fixed helper), `parseArrangements(blockText, &error)` (reads back only the format above). `luaLines()` and `makeBlock()` keep their output for a layout with no arrangements, so the existing golden test (`tests/fixtures/expected-block.lua`) still passes. |
| `src/backend.h`, `src/backend.cpp` | `reload()` also reads the block (`ConfigFile::read()`) and parses the arrangements; a parse error sets `statusLevel` to `error` and blocks Save (A10). `save()` upserts the current set before writing. New property `arrangements` (key, label, current) and `Q_INVOKABLE removeArrangement(key)`. The arrangement list is part of `Snapshot`, so undo, redo and `unsaved` cover it. |
| `src/ArrangementPanel.qml` (new) | The list of saved arrangements in the side panel, with Delete. Strings in `qsTr()`, in `en.json` and `pt-BR.json`. |
| `src/Main.qml`, `src/resources.qrc`, `src/i18n/*.json` | Place the panel; add the new file and strings. |
| `hypr-displays.pro`, `tests/hypr-displays_tests.pro` | Add `src/arrangements.*` and `tests/arrangements_tests.cpp`. |

## 7. Tests

- `bin/test`, Qt Test, offscreen, as today.
- `tests/layout_tests.cpp`: identity from the fixture (`tests/fixtures/monitors.json`), never the serial, duplicates numbered.
- `tests/arrangements_tests.cpp` (new): set key order-independent; `upsert` replaces only the same set; `remove`;
  `apply` places each monitor by identity on whatever connector it has now; a set with no arrangement gives no change;
  an arrangement that would disable every monitor is refused (A8).
- `tests/luaconfig_tests.cpp`: `luaString` escaping; `arrangementsLua` against a new golden file
  `tests/fixtures/expected-arrangements-block.lua`; `parseArrangements(arrangementsLua(x)) == x` (round trip);
  a hand-edited block gives an error, not a partial list; the old golden block still matches.
- `tests/backend_tests.cpp`: with the fake `hyprctl` and a temporary config: Save with set A, then with set B,
  keeps both; Save with set A again replaces only A; delete + undo; an unreadable block blocks Save with a
  message; the serial of the fixture never appears in the written file.
- **The Lua helper itself.** Qt Test cannot run Lua. Two options (Q3): (a) check it by hand in Hyprland in step 8
  only; (b) run it in `bin/test` with the `lua` interpreter and a fake `hl` table that records the `hl.monitor`
  calls. `lua` 5.5 is on this machine [confirmed: `/usr/bin/lua`, package `lua` 5.5.1], but it is not part of the
  app's dependencies.

## 8. Dependencies

No new runtime or build dependency: QtCore (`QJsonDocument`, `QRegularExpression`) and Hyprland's Lua are
already used.

Only possible addition, **a question for the Maker (Q3)**: `lua` as a test-only dependency (in `bin/test` and
in the CI container), to run the Lua helper against a fake `hl`. It would not be in the `PKGBUILD`.

## 9. Steps

Each step leaves the app working and `bin/test` green. Commits in English, no prefix, only with the Maker's OK.

1. **Check the assumptions in a real Hyprland session (no code).**
   Delivers: `docs/relatorios/arranjos-verificacao.md` with the commands and their output for: does
   `hl.get_monitors()` list disabled monitors, and with which fields (name, make, model, description, serial);
   does `hl.monitor()` work inside `hl.on("monitor.added")` and inside a one-shot `hl.timer`; does a rule for an
   unplugged output apply when it is plugged in; what Omarchy's clamshell code does when an arrangement
   enables the panel with the lid shut. Every `hyprctl eval` runs only with the Maker's OK (interview #11).
   Check: each question has an answer backed by output; if an answer breaks section 4 or 5, this plan is
   updated before step 2.

2. **Monitor identity.**
   Delivers: `identity` and `assignIdentities()` in `src/layout.*`; tests in `tests/layout_tests.cpp`.
   Check: `bin/test` passes; no test or output contains `SERIAL0001` from the fixture.

3. **Arrangements as plain data.**
   Delivers: `src/arrangements.*`, `tests/arrangements_tests.cpp`, both `.pro` files.
   Check: `bin/test` passes the cases in section 7.

4. **Write arrangements into the block.**
   Delivers: `luaString()`, `arrangementsLua()` in `src/luaconfig.*`; golden file
   `tests/fixtures/expected-arrangements-block.lua`; Q3's Lua test if the Maker says yes.
   Check: `bin/test` passes; `tests/fixtures/expected-block.lua` (no arrangements) is unchanged.

5. **Read arrangements back from the block.**
   Delivers: `parseArrangements()` with round-trip and error tests.
   Check: `bin/test` passes; a block with one changed character in the table gives an error.

6. **Backend.**
   Delivers: reload reads the arrangements, save keeps them, `arrangements`, `removeArrangement`, undo and
   `unsaved` cover them, A10; tests in `tests/backend_tests.cpp`.
   Check: `bin/test` passes the cases in section 7.

7. **Window.**
   Delivers: `src/ArrangementPanel.qml`, strings in `en.json` and `pt-BR.json`, an entry in the `?` overlay if a
   shortcut is added (none planned).
   Check: the offscreen harness (scratchpad) shows the list with two arrangements from the fixture, in `en` and
   `pt-BR`; nothing clipped.

8. **Hotplug on the Maker's machine.**
   Delivers: a filled checklist in `docs/paridade.md` (or a new section): save docked, save laptop only,
   unplug, plug, reboot, lid shut while docked, an unknown monitor plugged in (A5). The real `monitors.lua`
   is written only by the Maker, through the app.
   Check: the Maker confirms each line.

9. **Documents.**
   Delivers: README section "Arrangements" (and the line removed from "Limitations"), CHANGELOG entry,
   `docs/ARCHITECTURE.md` if it exists by then.
   Check: README describes A1–A10 and the block format of section 5.

## 10. Questions for the Maker

- **Q1. Where to store the arrangements.** (S1) only in the managed block of `monitors.lua`; (S2) a JSON file
  in `~/.config/hypr-displays/` plus the block. **Recommendation: S1** (section 3).
- **Q2. Serial number in the identity.** (a) make + model only, duplicates told apart by connector order (two
  identical monitors swapped between ports look the same); (b) make + model + serial, written in
  `monitors.lua` but never shown in the window, as Omarchy does in its own state file.
  **Recommendation: (a).** It keeps rule B1 everywhere, and identical pairs are rare on a laptop dock.
- **Q3. Testing the Lua helper.** (a) by hand in step 8 only; (b) add `lua` as a test-only dependency and run
  the helper in `bin/test` with a fake `hl`. **Recommendation: (b).** The helper decides which layout the user
  gets after every plug, and rule #7 asks for tests on logic. It adds a package only to the test machine and CI.
- **Q4. Naming arrangements.** (a) no names: the window shows the monitors of each set; (b) the user can name
  them ("Desk", "Laptop"). **Recommendation: (a)** for the first version. A name can come later without
  changing the format, as an optional `name` field.
- **Q5. Lid shut while docked.** Omarchy's clamshell code disables the panel when the lid is shut with an
  external monitor on. An arrangement for the docked set that enables the panel would fight it.
  (a) when Omarchy's clamshell is active, the helper leaves the panel's enabled state alone; (b) the
  arrangement always wins. **Recommendation: (a)**, confirmed by step 1. The app must keep working without
  Omarchy (interview #2), so the check only runs when Omarchy's code is present.

## 11. Risks and what can break

| # | Risk | Impact | What reduces it |
| --- | --- | --- | --- |
| R1 | The Lua API does not behave as assumed (disabled monitors missing from `hl.get_monitors()`, `hl.monitor()` ignored inside events) | the design of sections 4–5 does not work | step 1 checks it before any code; the plan changes first |
| R2 | A bug in the helper runs on every plug, with the app closed | a wrong layout or no screen after a plug | the fallback lines stay (A5); the helper only calls `hl.monitor()` with values the app wrote; Q3 tests; Hyprland reports Lua errors in `hyprctl configerrors`, which Save already shows |
| R3 | Fights with Omarchy: clamshell (Q5), the scaling script, the workspace manager reconciling on the same events | flicker, or the panel turned on with the lid shut | arrangement entries are not `hl.monitor` lines, so the scripts ignore them; Q5; checked in step 8 |
| R4 | Identities collide (two identical monitors) | the wrong monitor gets the other's position | `#n` by connector order, as Omarchy does; Q2 |
| R5 | A hand edit inside the block | arrangements lost on the next Save | A10: the app refuses to Save over a block it cannot read and says why; the backups (N1) |
| R6 | The block grows with many sets | a longer `monitors.lua` | one entry per monitor per set; a laptop has few sets; Delete in the window |
| R7 | EDID text with quotes or Lua syntax | Lua injection into the user's config | `luaString()` escaping with tests; connector names still go through `isSafeName()` |

## 12. Out of this plan, and why

- **Workspace rules per arrangement:** the workspace map stays global (A9). With Omarchy, workspaces follow the
  physical monitor already (`monitor-workspaces.lua`). Without it, per-set workspace rules can be added later
  as one more field in each arrangement.
- **Mirroring, VRR, HDR, named workspaces:** other Campaign items (interview #12).
- **A background watcher process** (like `omarchy-hyprland-monitor-watch`): not needed, because Hyprland runs
  the Lua helper on its own events. It would also need an autostart line and the "commands for agents" that the
  Maker left for later (#23).
- **Switching arrangements by hand from the window** (for example "use the desk layout now"): Apply already
  does this for the current set; a picker for other sets is a later idea.
