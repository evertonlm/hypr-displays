// Ported from hypr_displays_core.py. Keep the same rounding, number format and
// order of candidates, so both versions place screens on the same points.

#include "layout.h"

#include <QJsonArray>
#include <QJsonValue>
#include <QRegularExpression>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>

namespace layout {

namespace {

// Python's f"{value:.{digits}f}": the exact binary value rounded to the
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
    // nearbyint uses the current rounding mode, which is to-nearest-even by default.
    return std::nearbyint(value);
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
    // Anchored at the start only, like Python's re.match.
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
    // Python's % is never negative.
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
                problems.errors.append(QString("%1 overlaps %2").arg(mons[i].name, mons[j].name));
    if (mons.size() > 1) {
        for (int i = 0; i < mons.size(); ++i) {
            bool touchesAny = false;
            for (int j = 0; j < mons.size() && !touchesAny; ++j)
                touchesAny = j != i && touches(mons[i], mons[j]);
            if (!touchesAny)
                problems.warnings.append(
                    QString("%1 does not touch any other display (mouse can't cross)").arg(mons[i].name));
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
        // Same candidates in the same order as Python: the first of equal distances wins.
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
