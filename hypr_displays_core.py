"""Layout logic for hypr-displays: no GTK, no hyprctl calls, so it can be unit tested."""

import re

BEGIN = "-- BEGIN hypr-displays"
END = "-- END hypr-displays"
WORKSPACES = range(1, 11)
EPS = 0.5  # logical pixels; positions are rounded, sizes can be fractional with odd scales


def fmt_num(v):
    s = f"{v:.6f}".rstrip("0").rstrip(".")
    return s or "0"


def mode_label(mode):
    w, h, r = mode
    return f"{w}x{h} @ {fmt_num(round(r, 2))} Hz"


def parse_mode(s):
    m = re.match(r"(\d+)x(\d+)@([\d.]+)Hz", s)
    return (int(m[1]), int(m[2]), float(m[3])) if m else None


class Monitor:
    """One output, built from an entry of `hyprctl monitors all -j`."""

    def __init__(self, data):
        self.name = data["name"]
        # make + model only: "description" also carries the serial number
        self.desc = f'{data.get("make", "")} {data.get("model", "")}'.strip() or data.get("description", "")
        self.modes = [m for m in (parse_mode(s) for s in data.get("availableModes", [])) if m]
        current = (data["width"], data["height"], round(data["refreshRate"], 2))
        if data["width"] and data["height"]:
            match = next((m for m in self.modes if m[0] == current[0] and m[1] == current[1]
                          and abs(m[2] - current[2]) < 0.05), None)
            if not match:
                match = current
                self.modes.insert(0, current)
        else:
            match = self.modes[0] if self.modes else (1920, 1080, 60.0)
        self.mode = match
        self.x, self.y = data["x"], data["y"]
        self.scale = data["scale"] or 1.0
        self.transform = data.get("transform", 0) % 4
        self.enabled = not data.get("disabled", False)

    def size(self):
        w, h = self.mode[0] / self.scale, self.mode[1] / self.scale
        return (h, w) if self.transform % 2 else (w, h)

    def rect(self):
        w, h = self.size()
        return self.x, self.y, w, h

    def lua(self):
        if not self.enabled:
            return f'hl.monitor({{ output = "{self.name}", disabled = true }})'
        w, h, r = self.mode
        parts = [f'output = "{self.name}"', f'mode = "{w}x{h}@{fmt_num(round(r, 2))}"',
                 f'position = "{int(self.x)}x{int(self.y)}"', f"scale = {fmt_num(self.scale)}"]
        if self.transform:
            parts.append(f"transform = {self.transform}")
        return "hl.monitor({ " + ", ".join(parts) + " })"


def _spans(a, b):
    """Overlap length of two (x, y, w, h) rects on the x axis and on the y axis (negative = gap)."""
    ax, ay, aw, ah = a
    bx, by, bw, bh = b
    return min(ax + aw, bx + bw) - max(ax, bx), min(ay + ah, by + bh) - max(ay, by)


def _rects_overlap(a, b):
    sx, sy = _spans(a, b)
    return sx > EPS and sy > EPS


def _rects_touch(a, b):
    sx, sy = _spans(a, b)
    return (abs(sx) <= EPS and sy > EPS) or (abs(sy) <= EPS and sx > EPS)


def overlaps(a, b):
    return _rects_overlap(a.rect(), b.rect())


def touches(a, b):
    """True when the two screens share a piece of edge, so the mouse can cross."""
    return _rects_touch(a.rect(), b.rect())


def layout_problems(monitors):
    """(errors, warnings) for the enabled monitors. Errors block Apply/Save."""
    mons = [m for m in monitors if m.enabled]
    errors, warnings = [], []
    for i, a in enumerate(mons):
        for b in mons[i + 1:]:
            if overlaps(a, b):
                errors.append(f"{a.name} overlaps {b.name}")
    if len(mons) > 1:
        for a in mons:
            if not any(touches(a, b) for b in mons if b is not a):
                warnings.append(f"{a.name} does not touch any other display (mouse can't cross)")
    return errors, warnings


def normalize(monitors):
    """Shift the enabled monitors so the layout starts at 0,0."""
    mons = [m for m in monitors if m.enabled]
    if not mons:
        return
    mx, my = min(m.x for m in mons), min(m.y for m in mons)
    for m in mons:
        m.x, m.y = round(m.x - mx), round(m.y - my)


def resize(monitors, m, **changes):
    """Set `mode`, `scale` or `transform` on `m` and, if its logical size changed, keep the layout joined.

    Positions are absolute, so the other screens have to follow: `m` keeps its top-left corner, every
    screen that touched it (directly or through other screens) is placed again on the same side with the
    same alignment, and the layout is shifted back to start at 0,0.
    """
    before = {o: o.rect() for o in monitors if o.enabled}
    for attr, value in changes.items():
        setattr(m, attr, value)
    if m in before and m.size() != before[m][2:]:
        _reflow(m, before)
        normalize(monitors)


def _reflow(resized, before):
    """Reposition the screens around `resized`; `before` maps each enabled monitor to its old rect."""
    placed = [resized]
    # Breadth first, so each screen follows the neighbour closest to the one that changed.
    for parent in placed:  # `placed` grows while we walk it
        for m in before:
            if m not in placed and _rects_touch(before[parent], before[m]):
                wanted = _follow(before[parent], before[m], parent.rect())
                m.x, m.y = _free_spot(m, wanted, placed, before)
                placed.append(m)
    # Screens that were not connected stay where they are, unless the change put another one on top.
    for m in before:
        if m not in placed:
            m.x, m.y = _free_spot(m, (m.x, m.y), placed, before)
            placed.append(m)


def _follow(old_parent, old_child, new_parent):
    """Where a screen that touched `old_parent` goes now that the parent is at `new_parent`."""
    px, py, pw, ph = old_parent
    cx, cy, cw, ch = old_child
    nx, ny, nw, nh = new_parent
    if abs(_spans(old_parent, old_child)[0]) <= EPS:  # side by side
        x = nx + nw if cx > px else nx - cw
        y = ny + _slide(cy - py, ph, ch, nh)
    else:  # one above the other
        y = ny + nh if cy > py else ny - ch
        x = nx + _slide(cx - px, pw, cw, nw)
    return round(x), round(y)


def _slide(offset, old_len, child_len, new_len):
    """Offset of the child along the shared edge, after the parent's edge goes from old_len to new_len."""
    if new_len == old_len:
        return offset
    align = 1  # positions are whole numbers, so an alignment can be off by the rounding
    if abs(offset) <= align:  # tops (or left sides) aligned
        return 0
    if abs(offset + child_len - old_len) <= align:  # bottoms (or right sides) aligned
        return new_len - child_len
    if abs(offset - (old_len - child_len) / 2) <= align:  # centered
        return (new_len - child_len) / 2
    # Free offset: keep it, but pull the child back if it would share less edge than before.
    shared = min(old_len, offset + child_len) - max(0, offset)
    need = min(max(shared, 2), new_len, child_len)
    return min(max(offset, need - child_len), new_len - need)


def _free_spot(m, wanted, placed, before):
    """`wanted`, or the closest position next to a placed screen if `wanted` would create an overlap."""
    w, h = m.size()

    def clashes(x, y):
        # An overlap that already existed before the change is the user's, leave it alone.
        return any(_rects_overlap((x, y, w, h), o.rect()) and not _rects_overlap(before[m], before[o])
                   for o in placed)

    if not clashes(*wanted):
        return wanted
    spots = []
    for p in placed:
        px, py, pw, ph = p.rect()
        rects = [o.rect() for o in placed]
        for y in _along(py, ph, h, wanted[1], [(r[1], r[3]) for r in rects]):
            spots += [(round(px + pw), y), (round(px - w), y)]
        for x in _along(px, pw, w, wanted[0], [(r[0], r[2]) for r in rects]):
            spots += [(x, round(py + ph)), (x, round(py - h))]
    # Never empty: the right side of the rightmost placed screen is always free.
    return min((s for s in spots if not clashes(*s)),
               key=lambda s: (s[0] - wanted[0]) ** 2 + (s[1] - wanted[1]) ** 2)


def _along(start, length, size, wanted, obstacles):
    """Candidate coordinates along one edge that still share at least a quarter of the shorter side."""
    need = min(length, size) / 4
    low, high = start + need - size, start + length - need
    values = [min(max(wanted, low), high), start, start + length - size, start + (length - size) / 2]
    for s, l in obstacles:
        values += [s - size, s + l]
    return [round(v) for v in values if low - EPS <= v <= high + EPS]


def snap(m, nx, ny, others, threshold):
    """Position for `m` dragged to (nx, ny), snapped to the closest edge of `others` within threshold."""
    w, h = m.size()
    best_x, dist_x = None, threshold
    best_y, dist_y = None, threshold
    for o in others:
        if o is m or not o.enabled:
            continue
        ox, oy, ow, oh = o.rect()
        for c in (ox + ow, ox - w, ox, ox + ow - w, ox + (ow - w) / 2):
            if abs(c - nx) < dist_x:
                best_x, dist_x = c, abs(c - nx)
        for c in (oy + oh, oy - h, oy, oy + oh - h, oy + (oh - h) / 2):
            if abs(c - ny) < dist_y:
                best_y, dist_y = c, abs(c - ny)
    return round(nx if best_x is None else best_x), round(ny if best_y is None else best_y)


def initial_ws_map(monitors, rules, open_workspaces):
    """Workspace -> monitor: from workspace rules, then where it is open now, then the first enabled monitor."""
    names = [m.name for m in monitors]
    ws_map = {}
    for rule in rules:
        ws = rule.get("workspaceString", "")
        if ws.isdigit() and int(ws) in WORKSPACES and rule.get("monitor") in names:
            ws_map[int(ws)] = rule["monitor"]
    for ws in open_workspaces:
        if ws["id"] in WORKSPACES and ws["monitor"] in names:
            ws_map.setdefault(ws["id"], ws["monitor"])
    enabled = [m.name for m in monitors if m.enabled] or names
    for n in WORKSPACES:
        ws_map.setdefault(n, enabled[0])
    return ws_map


def lua_lines(monitors, ws_map):
    lines = [m.lua() for m in monitors]
    if ws_map is None:
        return lines
    seen = set()
    for n in WORKSPACES:
        mon = ws_map[n]
        default = mon not in seen
        seen.add(mon)
        lines.append(f'hl.workspace_rule({{ workspace = "{n}", monitor = "{mon}", default = {str(default).lower()} }})')
    return lines


def workspace_moves(open_workspaces, ws_map):
    """Lua dispatches that move open workspaces to their assigned monitor."""
    current = {w["id"]: w["monitor"] for w in open_workspaces}
    return [f'hl.dispatch(hl.dsp.workspace.move({{ workspace = "{n}", monitor = "{ws_map[n]}" }}))'
            for n in WORKSPACES if n in current and current[n] != ws_map[n]]


def make_block(lines):
    return "\n".join([f"{BEGIN} (generated by hypr-displays; edits inside this block are overwritten)",
                      *lines, END])


def replace_block(text, block):
    """Put `block` in place of the managed block in `text`, or append it."""
    pattern = re.compile(re.escape(BEGIN) + r".*?" + re.escape(END), re.S)
    if pattern.search(text):
        return pattern.sub(lambda _m: block, text)
    if BEGIN in text:
        raise ValueError(f"Found '{BEGIN}' without '{END}'. Fix the config file by hand first.")
    if not text.strip():
        return block + "\n"
    return text.rstrip("\n") + "\n\n" + block + "\n"
