#pragma once

// Monitor geometry for hypr-displays: parsing, logical sizes, overlap and
// touch checks, and snapping. Plain values only: no QObject, no QML, no
// processes and no files, so it is tested on its own. Ported line by line from
// the 0.2.0 app's layout code, with its rounding and number format.

#include <QJsonObject>
#include <QList>
#include <QPoint>
#include <QString>
#include <QStringList>
#include <optional>

namespace layout {

// Positions are whole numbers, but sizes can be fractional with odd scales.
constexpr double EPS = 0.5;

struct Mode {
    int width = 0;
    int height = 0;
    double refresh = 0;
    bool operator==(const Mode &o) const { return width == o.width && height == o.height && refresh == o.refresh; }
};

struct Size {
    double width = 0;
    double height = 0;
    bool operator==(const Size &o) const { return width == o.width && height == o.height; }
};

struct Rect {
    double x = 0, y = 0, width = 0, height = 0;
    bool operator==(const Rect &o) const { return x == o.x && y == o.y && width == o.width && height == o.height; }
};

struct Monitor {
    QString name;
    QString desc;  // make + model, never the serial number
    QList<Mode> modes;
    Mode mode;
    double x = 0, y = 0;
    double scale = 1.0;
    int transform = 0;  // 0..3, quarter turns
    bool enabled = true;

    // One entry of `hyprctl monitors all -j`.
    static Monitor fromJson(const QJsonObject &data);
    bool operator==(const Monitor &o) const
    {
        return name == o.name && desc == o.desc && modes == o.modes && mode == o.mode && x == o.x && y == o.y
            && scale == o.scale && transform == o.transform && enabled == o.enabled;
    }
    Size size() const;
    Rect rect() const;
};

struct Problems {
    QStringList errors;    // block Apply and Save
    QStringList warnings;
    bool operator==(const Problems &o) const { return errors == o.errors && warnings == o.warnings; }
};

// Round half to even, like the 0.2.0 app's round(): halves go to the even neighbour (2.5 -> 2), unlike std::round.
double roundHalfEven(double value);
// The 0.2.0 app's round(value, digits), decimal-correct (round(59.945, 2) == 59.95).
double roundTo(double value, int digits);
// The 0.2.0 app's "%.6f" without trailing zeros: 1.25 -> "1.25", 60.0 -> "60".
QString formatNumber(double value);
QString modeLabel(const Mode &mode);
std::optional<Mode> parseMode(const QString &text);

bool rectsOverlap(const Rect &a, const Rect &b);
bool rectsTouch(const Rect &a, const Rect &b);
bool overlaps(const Monitor &a, const Monitor &b);
// True when the two screens share a piece of edge, so the mouse can cross.
bool touches(const Monitor &a, const Monitor &b);
Problems layoutProblems(const QList<Monitor> &monitors);
// Shifts the enabled monitors so the layout starts at 0,0.
void normalize(QList<Monitor> &monitors);
// What resize() changes on a monitor; unset fields stay as they are.
struct Change {
    std::optional<Mode> mode;
    std::optional<double> scale;
    std::optional<int> transform;
};

// Applies `change` to monitors[index] and, if its logical size changed, keeps
// the layout joined. Positions are absolute, so the other screens have to
// follow: the resized one keeps its top-left corner, every screen that touched
// it (directly or through other screens) is placed again on the same side with
// the same alignment, and the layout is shifted back to start at 0,0.
void resize(QList<Monitor> &monitors, int index, const Change &change);

// Turns monitors[index] on or off. The last enabled monitor cannot be turned
// off: returns false and changes nothing. A monitor turned on again goes to the
// right of the others, aligned to their top. The layout then starts at 0,0.
bool enable(QList<Monitor> &monitors, int index, bool on);

// The scale Hyprland uses when asked for `requested` on a width x height
// mode: one whose logical size is whole pixels, on a 1/120 grid (see
// layout.cpp for the rule and where it comes from).
double validScale(double requested, int width, int height);

// The scales offered for a monitor: the usual list moved to what Hyprland
// accepts for its mode, plus its current scale (B11).
QList<double> scaleChoices(double current, int width, int height);

// How the canvas shows the enabled monitors in a width x height area: layout
// point p is drawn at p * scale + (x, y).
struct View {
    double scale = 1, x = 0, y = 0;
};
View fitView(const QList<Monitor> &monitors, double width, double height);

// What differs between the layout the app expects and the one Hyprland shows,
// one readable line per difference ("eDP-2 has scale 1 instead of 1.25"),
// matched by name. Empty when they are the same, within what Hyprland rounds
// (scale to 0.001, refresh rate to 0.05 Hz).
QStringList differences(const QList<Monitor> &expected, const QList<Monitor> &actual);

// Position for monitors[index] dragged to (nx, ny), snapped to the closest
// edge of the other enabled monitors within threshold.
QPoint snap(const QList<Monitor> &monitors, int index, double nx, double ny, double threshold);

}  // namespace layout
