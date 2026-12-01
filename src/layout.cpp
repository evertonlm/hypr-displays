// Ported from hypr_displays_core.py (tag v0.2.0). Keep the same rounding, number format and
// order of candidates, so both versions place screens on the same points.

#include "layout.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonValue>
#include <QPointF>
#include <QRegularExpression>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <numeric>

namespace layout {

namespace {

// Fixed-point format as the 0.2.0 app wrote it: the exact binary value rounded to the
// nearest decimal, ties to even. std::to_chars does the same and, unlike
// printf, never uses the locale's decimal comma (pt-BR would write "1,25"
// into the Lua config).
QString fixed(double value, int digits)
{
    char buffer[512];
    const auto result = std::to_chars(buffer, buffer + sizeof buffer, value, std::chars_format::fixed, digits);
    return QString::fromLatin1(buffer, int(result.ptr - buffer));
}

// Overlap length of two rects on the x axis and on the y axis (negative = gap).
std::pair<double, double> spans(const Rect &a, const Rect &b)
{
    return {std::min(a.x + a.width, b.x + b.width) - std::max(a.x, b.x),
            std::min(a.y + a.height, b.y + b.height) - std::max(a.y, b.y)};
}

}  // namespace

double roundHalfEven(double value)
{
    // nearbyint uses the current rounding mode, which is to-nearest-even by
    // default. Adding 0.0 turns -0 into 0: the 0.2.0 app's round() gave an int,
    // which has no negative zero.
    return std::nearbyint(value) + 0.0;
}

double roundTo(double value, int digits)
{
    const QByteArray text = fixed(value, digits).toLatin1();
    double result = 0;
    std::from_chars(text.constData(), text.constData() + text.size(), result);
    return result;
}

QString formatNumber(double value)
{
    QString text = fixed(value, 6);
    while (text.endsWith('0'))
        text.chop(1);
    while (text.endsWith('.'))
        text.chop(1);
    return text.isEmpty() ? QString("0") : text;
}

QString modeLabel(const Mode &mode)
{
    return QString("%1x%2 @ %3 Hz").arg(mode.width).arg(mode.height).arg(formatNumber(roundTo(mode.refresh, 2)));
}

std::optional<Mode> parseMode(const QString &text)
{
    // Anchored at the start only, like the 0.2.0 app's re.match.
    static const QRegularExpression pattern(R"(^(\d+)x(\d+)@([\d.]+)Hz)");
    const auto match = pattern.match(text);
    if (!match.hasMatch())
        return std::nullopt;
    bool ok = false;
    const double refresh = match.captured(3).toDouble(&ok);
    if (!ok)
        return std::nullopt;
    return Mode{match.captured(1).toInt(), match.captured(2).toInt(), refresh};
}

Monitor Monitor::fromJson(const QJsonObject &data)
{
    Monitor m;
    m.name = data.value("name").toString();
    // make + model only: "description" also carries the serial number.
    m.desc = QString("%1 %2").arg(data.value("make").toString(), data.value("model").toString()).trimmed();
    if (m.desc.isEmpty())
        m.desc = data.value("description").toString();
    for (const auto &value : data.value("availableModes").toArray())
        if (const auto mode = parseMode(value.toString()))
            m.modes.append(*mode);

    const int width = data.value("width").toInt(), height = data.value("height").toInt();
    const Mode current{width, height, roundTo(data.value("refreshRate").toDouble(), 2)};
    if (width && height) {
        const auto match = std::find_if(m.modes.cbegin(), m.modes.cend(), [&](const Mode &mode) {
            return mode.width == current.width && mode.height == current.height
                && std::abs(mode.refresh - current.refresh) < 0.05;
        });
        if (match != m.modes.cend()) {
            m.mode = *match;
        } else {
            m.mode = current;
            m.modes.prepend(current);
        }
    } else {
        m.mode = m.modes.isEmpty() ? Mode{1920, 1080, 60.0} : m.modes.first();
    }
    m.x = data.value("x").toDouble();
    m.y = data.value("y").toDouble();
    m.scale = data.value("scale").toDouble();
    if (m.scale == 0)
        m.scale = 1.0;
    // A remainder that is never negative, like the 0.2.0 app's %.
    m.transform = ((data.value("transform").toInt() % 4) + 4) % 4;
    m.enabled = !data.value("disabled").toBool();
    return m;
}

Size Monitor::size() const
{
    const double w = mode.width / scale, h = mode.height / scale;
    return transform % 2 ? Size{h, w} : Size{w, h};
}

Rect Monitor::rect() const
{
    const Size s = size();
    return {x, y, s.width, s.height};
}

bool rectsOverlap(const Rect &a, const Rect &b)
{
    const auto [sx, sy] = spans(a, b);
    return sx > EPS && sy > EPS;
}

bool rectsTouch(const Rect &a, const Rect &b)
{
    const auto [sx, sy] = spans(a, b);
    return (std::abs(sx) <= EPS && sy > EPS) || (std::abs(sy) <= EPS && sx > EPS);
}

bool overlaps(const Monitor &a, const Monitor &b)
{
    return rectsOverlap(a.rect(), b.rect());
}

bool touches(const Monitor &a, const Monitor &b)
{
    return rectsTouch(a.rect(), b.rect());
}

Problems layoutProblems(const QList<Monitor> &monitors)
{
    QList<Monitor> mons;
    for (const auto &m : monitors)
        if (m.enabled)
            mons.append(m);
    Problems problems;
    for (int i = 0; i < mons.size(); ++i)
        for (int j = i + 1; j < mons.size(); ++j)
            if (overlaps(mons[i], mons[j]))
                problems.errors.append(QCoreApplication::translate("Layout", "%1 overlaps %2").arg(mons[i].name, mons[j].name));
    if (mons.size() > 1) {
        for (int i = 0; i < mons.size(); ++i) {
            bool touchesAny = false;
            for (int j = 0; j < mons.size() && !touchesAny; ++j)
                touchesAny = j != i && touches(mons[i], mons[j]);
            if (!touchesAny)
                problems.warnings.append(
                    QCoreApplication::translate("Layout", "%1 does not touch any other display (mouse can't cross)")
                        .arg(mons[i].name));
        }
    }
    return problems;
}

void normalize(QList<Monitor> &monitors)
{
    double mx = std::numeric_limits<double>::infinity(), my = mx;
    for (const auto &m : monitors) {
        if (m.enabled) {
            mx = std::min(mx, m.x);
            my = std::min(my, m.y);
        }
    }
    if (std::isinf(mx))
        return;
    for (auto &m : monitors) {
        if (m.enabled) {
            m.x = roundHalfEven(m.x - mx);
            m.y = roundHalfEven(m.y - my);
        }
    }
}

namespace {

// The rect of every monitor that was enabled before the change, by index;
// empty for the others. Same order as the monitors, like the 0.2.0 app's dict.
using Before = QList<std::optional<Rect>>;

// Offset of the child along the shared edge, after the parent's edge goes from oldLen to newLen.
double slide(double offset, double oldLen, double childLen, double newLen)
{
    if (newLen == oldLen)
        return offset;
    const double align = 1;  // positions are whole numbers, so an alignment can be off by the rounding
    if (std::abs(offset) <= align)  // tops (or left sides) aligned
        return 0;
    if (std::abs(offset + childLen - oldLen) <= align)  // bottoms (or right sides) aligned
        return newLen - childLen;
    if (std::abs(offset - (oldLen - childLen) / 2) <= align)  // centered
        return (newLen - childLen) / 2;
    // Free offset: keep it, but pull the child back if it would share less edge than before.
    const double shared = std::min(oldLen, offset + childLen) - std::max(0.0, offset);
    const double need = std::min({std::max(shared, 2.0), newLen, childLen});
    return std::min(std::max(offset, need - childLen), newLen - need);
}

// Where a screen that touched oldParent goes now that the parent is at newParent.
QPointF follow(const Rect &oldParent, const Rect &oldChild, const Rect &newParent)
{
    double x, y;
    if (std::abs(spans(oldParent, oldChild).first) <= EPS) {  // side by side
        x = oldChild.x > oldParent.x ? newParent.x + newParent.width : newParent.x - oldChild.width;
        y = newParent.y + slide(oldChild.y - oldParent.y, oldParent.height, oldChild.height, newParent.height);
    } else {  // one above the other
        y = oldChild.y > oldParent.y ? newParent.y + newParent.height : newParent.y - oldChild.height;
        x = newParent.x + slide(oldChild.x - oldParent.x, oldParent.width, oldChild.width, newParent.width);
    }
    return {roundHalfEven(x), roundHalfEven(y)};
}

// Candidate coordinates along one edge that still share at least a quarter of the shorter side.
QList<double> along(double start, double length, double size, double wanted,
                    const QList<std::pair<double, double>> &obstacles)
{
    const double need = std::min(length, size) / 4;
    const double low = start + need - size, high = start + length - need;
    QList<double> values{std::min(std::max(wanted, low), high), start, start + length - size,
                         start + (length - size) / 2};
    for (const auto &[s, l] : obstacles)
        values << s - size << s + l;
    QList<double> result;
    for (double v : values)
        if (low - EPS <= v && v <= high + EPS)
            result.append(roundHalfEven(v));
    return result;
}

// `wanted`, or the closest position next to a placed screen if `wanted` would create an overlap.
QPointF freeSpot(const QList<Monitor> &monitors, int index, QPointF wanted, const QList<int> &placed,
                 const Before &before)
{
    const Size s = monitors[index].size();
    auto clashes = [&](const QPointF &p) {
        // An overlap that already existed before the change is the user's, leave it alone.
        for (int o : placed)
            if (rectsOverlap({p.x(), p.y(), s.width, s.height}, monitors[o].rect())
                && !rectsOverlap(*before[index], *before[o]))
                return true;
        return false;
    };

    if (!clashes(wanted))
        return wanted;
    QList<QPointF> spots;
    for (int p : placed) {
        const Rect r = monitors[p].rect();
        QList<std::pair<double, double>> ys, xs;
        for (int o : placed) {
            const Rect other = monitors[o].rect();
            ys.append({other.y, other.height});
            xs.append({other.x, other.width});
        }
        for (double y : along(r.y, r.height, s.height, wanted.y(), ys))
            spots << QPointF(roundHalfEven(r.x + r.width), y) << QPointF(roundHalfEven(r.x - s.width), y);
        for (double x : along(r.x, r.width, s.width, wanted.x(), xs))
            spots << QPointF(x, roundHalfEven(r.y + r.height)) << QPointF(x, roundHalfEven(r.y - s.height));
    }
    // Like the 0.2.0 app's min(): the first of equal distances wins. The 0.2.0 app says this
    // list is never empty (the right side of the rightmost placed screen is
    // always free) and would raise if it were; here the screen stays at `wanted`.
    std::optional<QPointF> best;
    double bestDistance = 0;
    for (const QPointF &spot : spots) {
        if (clashes(spot))
            continue;
        const double dx = spot.x() - wanted.x(), dy = spot.y() - wanted.y();
        const double distance = dx * dx + dy * dy;
        if (!best || distance < bestDistance) {
            best = spot;
            bestDistance = distance;
        }
    }
    return best.value_or(wanted);
}

// Reposition the screens around `resized`.
void reflow(QList<Monitor> &monitors, int resized, const Before &before)
{
    QList<int> placed{resized};
    // Breadth first, so each screen follows the neighbour closest to the one that changed.
    for (int k = 0; k < placed.size(); ++k) {  // `placed` grows while we walk it
        const int parent = placed[k];
        for (int m = 0; m < monitors.size(); ++m) {
            if (!before[m] || placed.contains(m) || !rectsTouch(*before[parent], *before[m]))
                continue;
            const QPointF wanted = follow(*before[parent], *before[m], monitors[parent].rect());
            const QPointF spot = freeSpot(monitors, m, wanted, placed, before);
            monitors[m].x = spot.x();
            monitors[m].y = spot.y();
            placed.append(m);
        }
    }
    // Screens that were not connected stay where they are, unless the change put another one on top.
    for (int m = 0; m < monitors.size(); ++m) {
        if (!before[m] || placed.contains(m))
            continue;
        const QPointF spot = freeSpot(monitors, m, QPointF(monitors[m].x, monitors[m].y), placed, before);
        monitors[m].x = spot.x();
        monitors[m].y = spot.y();
        placed.append(m);
    }
}

}  // namespace

void resize(QList<Monitor> &monitors, int index, const Change &change)
{
    Before before;
    for (const auto &m : monitors)
        before.append(m.enabled ? std::optional<Rect>(m.rect()) : std::nullopt);
    Monitor &m = monitors[index];
    if (change.mode)
        m.mode = *change.mode;
    if (change.scale)
        m.scale = *change.scale;
    if (change.transform)
        m.transform = *change.transform;
    // Exact comparison, like the 0.2.0 app's tuples (QSizeF would compare fuzzily).
    if (before[index] && !(m.size() == Size{before[index]->width, before[index]->height})) {
        reflow(monitors, index, before);
        normalize(monitors);
    }
}

bool enable(QList<Monitor> &monitors, int index, bool on)
{
    Monitor &m = monitors[index];
    if (m.enabled == on)
        return true;
    if (!on) {
        int enabled = 0;
        for (const auto &o : monitors)
            enabled += o.enabled;
        if (enabled <= 1)
            return false;
    }
    m.enabled = on;
    if (on) {
        std::optional<double> right, top;
        for (int i = 0; i < monitors.size(); ++i) {
            const Monitor &o = monitors[i];
            if (i == index || !o.enabled)
                continue;
            right = std::max(right.value_or(o.x + o.size().width), o.x + o.size().width);
            top = std::min(top.value_or(o.y), o.y);
        }
        if (right) {
            m.x = *right;
            m.y = *top;
        }
    }
    normalize(monitors);
    return true;
}

// Hyprland 0.56 only uses a scale whose logical size is whole pixels, on a
// 1/120 grid (the fractional-scale protocol's unit): scale = k / 120 with k
// dividing both width * 120 and height * 120. Asked for another scale, it
// looks for the nearest valid k around round(scale * 120), one step up and
// then one step down, up to 89 steps, and logs "Invalid scale passed to
// monitor ..., using suggested scale". The divisor rule is Omarchy's
// clean_scale in omarchy-hyprland-monitor-scaling; the search order follows
// Hyprland's Monitor.cpp. Rotation swaps width and height, so it does not
// change which scales are valid.
double validScale(double requested, int width, int height)
{
    if (width <= 0 || height <= 0 || !(requested > 0))
        return requested;
    const long long grid = std::gcd(width * 120LL, height * 120LL);
    const long long k = std::max(1LL, std::llround(requested * 120));
    const auto valid = [grid](long long candidate) { return candidate > 0 && grid % candidate == 0; };
    if (valid(k))
        return k / 120.0;
    for (long long step = 1; step < 90; ++step) {
        if (valid(k + step))
            return (k + step) / 120.0;
        if (valid(k - step))
            return (k - step) / 120.0;
    }
    return k / 120.0;  // Hyprland keeps the rounded scale when nothing fits
}

QList<double> scaleChoices(double current, int width, int height)
{
    // The usual list, each moved to what Hyprland accepts for this mode
    // (1.5 is 1.6 on 2560x1600), and the current scale (B11).
    QList<double> choices;
    const long long grid = width > 0 && height > 0 ? std::gcd(width * 120LL, height * 120LL) : 0;
    for (double scale : {1.0, 1.25, 1.333333, 1.5, 1.6, 1.666667, 1.75, 2.0, 2.5, 3.0}) {
        const double valid = validScale(scale, width, height);
        // Left out when no valid scale is near enough (3 on 1366x768).
        if (grid && grid % std::llround(valid * 120) != 0)
            continue;
        if (!choices.contains(roundTo(valid, 6)))
            choices.append(roundTo(valid, 6));
    }
    const double rounded = roundTo(current, 6);
    if (!choices.contains(rounded))
        choices.append(rounded);
    std::sort(choices.begin(), choices.end());
    return choices;
}

View fitView(const QList<Monitor> &monitors, double width, double height)
{
    std::optional<Rect> box;
    for (const auto &m : monitors) {
        if (!m.enabled)
            continue;
        const Rect r = m.rect();
        if (!box) {
            box = Rect{r.x, r.y, r.x + r.width, r.y + r.height};  // x0, y0, x1, y1
            continue;
        }
        box->x = std::min(box->x, r.x);
        box->y = std::min(box->y, r.y);
        box->width = std::max(box->width, r.x + r.width);
        box->height = std::max(box->height, r.y + r.height);
    }
    if (!box)
        return {};
    const double bw = std::max(box->width - box->x, 1.0), bh = std::max(box->height - box->y, 1.0);
    const double pad = 40;
    const double f = std::min((width - 2 * pad) / bw, (height - 2 * pad) / bh) * 0.8;
    return {f, (width - bw * f) / 2 - box->x * f, (height - bh * f) / 2 - box->y * f};
}

QStringList differences(const QList<Monitor> &expected, const QList<Monitor> &actual)
{
    const auto tr = [](const char *text) { return QCoreApplication::translate("Layout", text); };
    const auto byName = [](const QList<Monitor> &mons, const QString &name) -> const Monitor * {
        for (const Monitor &m : mons)
            if (m.name == name)
                return &m;
        return nullptr;
    };
    QStringList found;
    for (const Monitor &e : expected) {
        const Monitor *a = byName(actual, e.name);
        if (!a) {
            found << tr("%1 is missing").arg(e.name);
            continue;
        }
        if (e.enabled != a->enabled) {
            found << (a->enabled ? tr("%1 is on instead of off") : tr("%1 is off instead of on")).arg(e.name);
            continue;
        }
        if (!e.enabled)
            continue;  // a monitor that is off has no mode, position or scale in use
        if (e.mode.width != a->mode.width || e.mode.height != a->mode.height
            || std::abs(e.mode.refresh - a->mode.refresh) >= 0.05)
            found << tr("%1 has mode %2 instead of %3").arg(e.name, modeLabel(a->mode), modeLabel(e.mode));
        // Hyprland keeps the scale as its own float (1.333333 comes back as 1.33333337).
        if (std::abs(e.scale - a->scale) >= 0.001)
            found << tr("%1 has scale %2 instead of %3")
                         .arg(e.name, formatNumber(roundTo(a->scale, 6)), formatNumber(roundTo(e.scale, 6)));
        if (roundHalfEven(e.x) != roundHalfEven(a->x) || roundHalfEven(e.y) != roundHalfEven(a->y))
            found << tr("%1 is at %2,%3 instead of %4,%5")
                         .arg(e.name, formatNumber(roundHalfEven(a->x)), formatNumber(roundHalfEven(a->y)),
                              formatNumber(roundHalfEven(e.x)), formatNumber(roundHalfEven(e.y)));
        if (e.transform != a->transform)
            found << tr("%1 has rotation %2° instead of %3°")
                         .arg(e.name, QString::number(a->transform * 90), QString::number(e.transform * 90));
    }
    for (const Monitor &a : actual)
        if (!byName(expected, a.name))
            found << tr("%1 is new").arg(a.name);
    return found;
}

QPoint snap(const QList<Monitor> &monitors, int index, double nx, double ny, double threshold)
{
    const Size s = monitors[index].size();
    std::optional<double> bestX, bestY;
    double distX = threshold, distY = threshold;
    for (int i = 0; i < monitors.size(); ++i) {
        const Monitor &o = monitors[i];
        if (i == index || !o.enabled)
            continue;
        const Rect r = o.rect();
        // Same candidates in the same order as the 0.2.0 app: the first of equal distances wins.
        for (double c : {r.x + r.width, r.x - s.width, r.x, r.x + r.width - s.width, r.x + (r.width - s.width) / 2}) {
            if (std::abs(c - nx) < distX) {
                bestX = c;
                distX = std::abs(c - nx);
            }
        }
        for (double c : {r.y + r.height, r.y - s.height, r.y, r.y + r.height - s.height, r.y + (r.height - s.height) / 2}) {
            if (std::abs(c - ny) < distY) {
                bestY = c;
                distY = std::abs(c - ny);
            }
        }
    }
    return QPoint(int(roundHalfEven(bestX.value_or(nx))), int(roundHalfEven(bestY.value_or(ny))));
}

}  // namespace layout
