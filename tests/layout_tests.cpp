// Geometry tests, ported from tests/test_core.py (ParsingTest, MonitorTest
// except test_lua, GeometryTest, SnapTest) with the same expected values, plus
// the rounding rules the port depends on.

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QtTest>
#include <clocale>
#include <cmath>

#include "layout.h"

using namespace layout;

// Readable values in failure messages (found by QTest through the namespace).
namespace layout {
char *toString(const Mode &m)
{
    return QTest::toString(QString("(%1, %2, %3)").arg(m.width).arg(m.height).arg(m.refresh, 0, 'g', 17));
}
char *toString(const Size &s)
{
    return QTest::toString(QString("(%1, %2)").arg(s.width, 0, 'g', 17).arg(s.height, 0, 'g', 17));
}
char *toString(const Problems &p)
{
    return QTest::toString("errors: " + p.errors.join("; ") + " | warnings: " + p.warnings.join("; "));
}
}  // namespace layout

namespace {

QList<QJsonObject> fixture()
{
    QFile file(QFINDTESTDATA("fixtures/monitors.json"));
    if (!file.open(QIODevice::ReadOnly))
        qFatal("tests/fixtures/monitors.json not found");
    QList<QJsonObject> entries;
    for (const auto &value : QJsonDocument::fromJson(file.readAll()).array())
        entries.append(value.toObject());
    return entries;
}

// A monitor built from hyprctl-like data, like mon() in test_core.py.
Monitor mon(const QString &name, double x, double y, int w = 1920, int h = 1080, double scale = 1.0,
            int transform = 0, bool enabled = true)
{
    return Monitor::fromJson(QJsonObject{
        {"name", name}, {"make", "Make"}, {"model", name}, {"width", w}, {"height", h}, {"refreshRate", 60.0},
        {"x", x}, {"y", y}, {"scale", scale}, {"transform", transform}, {"disabled", !enabled},
        {"availableModes", QJsonArray{QString("%1x%2@60.00Hz").arg(w).arg(h)}},
    });
}

QPoint position(const Monitor &m) { return QPoint(int(m.x), int(m.y)); }

}  // namespace

class LayoutTests : public QObject {
    Q_OBJECT

private slots:
    // ---------- ParsingTest ----------
    void parseModeReadsHyprctlModes()  // test_parse_mode
    {
        QCOMPARE(parseMode("2560x1600@240.00Hz"), std::optional<Mode>(Mode{2560, 1600, 240.0}));
        QCOMPARE(parseMode("1920x1080@59.94Hz"), std::optional<Mode>(Mode{1920, 1080, 59.94}));
        QVERIFY(!parseMode("garbage").has_value());
    }

    void formatNumberDropsTrailingZeros()  // test_fmt_num_drops_trailing_zeros
    {
        QCOMPARE(formatNumber(1.0), QString("1"));
        QCOMPARE(formatNumber(1.25), QString("1.25"));
        QCOMPARE(formatNumber(60.00), QString("60"));
        QCOMPARE(formatNumber(59.94), QString("59.94"));
    }

    void modeLabelShowsSizeAndRate()  // test_mode_label
    {
        QCOMPARE(modeLabel(Mode{1920, 1080, 59.94}), QString("1920x1080 @ 59.94 Hz"));
    }

    // ---------- MonitorTest ----------
    void readsCurrentModeAndPosition()  // test_reads_current_mode_and_position
    {
        const auto data = fixture();
        const Monitor edp = Monitor::fromJson(data[0]), hdmi = Monitor::fromJson(data[1]);
        QCOMPARE(edp.mode, (Mode{2560, 1600, 240.0}));
        QCOMPARE(position(hdmi), QPoint(2048, 100));
        QVERIFY(edp.enabled);
    }

    void descHidesSerialNumber()  // test_desc_hides_serial_number
    {
        const Monitor hdmi = Monitor::fromJson(fixture()[1]);
        QCOMPARE(hdmi.desc, QString("Dell Inc. DELL P2319H"));
        QVERIFY(!hdmi.desc.contains("SERIAL"));
    }

    void logicalSizeUsesScale()  // test_logical_size_uses_scale
    {
        QCOMPARE(Monitor::fromJson(fixture()[0]).size(), (Size{2048, 1280}));
    }

    void rotationSwapsWidthAndHeight()  // test_rotation_swaps_width_and_height
    {
        Monitor hdmi = Monitor::fromJson(fixture()[1]);
        hdmi.transform = 1;
        QCOMPARE(hdmi.size(), (Size{1080, 1920}));
    }

    void disabledMonitorWithoutSizeUsesFirstMode()  // test_disabled_monitor_without_size_uses_first_mode
    {
        QJsonObject data = fixture()[1];
        data["width"] = 0;
        data["height"] = 0;
        data["disabled"] = true;
        const Monitor m = Monitor::fromJson(data);
        QVERIFY(!m.enabled);
        QCOMPARE(m.mode, (Mode{1920, 1080, 60.0}));
    }

    void unknownCurrentModeIsAddedToList()  // test_unknown_current_mode_is_added_to_list
    {
        QJsonObject data = fixture()[1];
        data["width"] = 1280;
        data["height"] = 720;
        data["refreshRate"] = 75.0;
        const Monitor m = Monitor::fromJson(data);
        QCOMPARE(m.mode, (Mode{1280, 720, 75.0}));
        QVERIFY(m.modes.contains(Mode{1280, 720, 75.0}));
    }

    // ---------- GeometryTest ----------
    void overlap()  // test_overlap
    {
        QVERIFY(overlaps(mon("A", 0, 0), mon("B", 1000, 500)));
        QVERIFY(!overlaps(mon("A", 0, 0), mon("B", 1920, 0)));
    }

    void touchingSideBySideAndStacked()  // test_touching_side_by_side_and_stacked
    {
        QVERIFY(touches(mon("A", 0, 0), mon("B", 1920, 300)));
        QVERIFY(touches(mon("A", 0, 0), mon("B", 500, 1080)));
    }

    void gapDoesNotTouch()  // test_gap_does_not_touch
    {
        QVERIFY(!touches(mon("A", 0, 0), mon("B", 1950, 0)));
    }

    void cornerOnlyDoesNotTouch()  // test_corner_only_does_not_touch
    {
        // The mouse can't cross a single corner point.
        QVERIFY(!touches(mon("A", 0, 0), mon("B", 1920, 1080)));
    }

    void problems()  // test_problems
    {
        QCOMPARE(layoutProblems({mon("A", 0, 0), mon("B", 1920, 0)}), Problems{});
        QCOMPARE(layoutProblems({mon("A", 0, 0), mon("B", 100, 100)}).errors, QStringList{"A overlaps B"});
        QCOMPARE(layoutProblems({mon("A", 0, 0), mon("B", 3000, 0)}).warnings.size(), 2);
    }

    void problemsIgnoreDisabledMonitors()  // test_problems_ignore_disabled_monitors
    {
        QCOMPARE(layoutProblems({mon("A", 0, 0), mon("B", 10, 10, 1920, 1080, 1.0, 0, false)}), Problems{});
    }

    void normalizeMovesLayoutToOrigin()  // test_normalize_moves_layout_to_origin
    {
        QList<Monitor> mons{mon("A", -500, 200), mon("B", 1420, 300)};
        normalize(mons);
        QCOMPARE(QList<QPoint>({position(mons[0]), position(mons[1])}), QList<QPoint>({{0, 0}, {1920, 100}}));
    }

    // ---------- SnapTest (fixed = A at 0,0; moving = B at 0,0) ----------
    void snapsToRightEdge()  // test_snaps_to_right_edge
    {
        QCOMPARE(snap({mon("A", 0, 0), mon("B", 0, 0)}, 1, 1930, 5, 20), QPoint(1920, 0));
    }

    void snapsBelowAndCentered()  // test_snaps_below_and_centered
    {
        QCOMPARE(snap({mon("A", 0, 0), mon("C", 0, 0, 1280, 720)}, 1, 315, 1070, 20), QPoint(320, 1080));
    }

    void farAwayDoesNotSnap()  // test_far_away_does_not_snap
    {
        QCOMPARE(snap({mon("A", 0, 0), mon("B", 0, 0)}, 1, 2500.4, 600.6, 20), QPoint(2500, 601));
    }

    void ignoresItself()  // test_ignores_itself
    {
        QCOMPARE(snap({mon("B", 0, 0)}, 0, 7, 7, 20), QPoint(7, 7));
    }

    // ---------- Rounding: the values Python gives, where C++ defaults differ ----------
    void roundHalfEvenMatchesPython_data()
    {
        QTest::addColumn<double>("value");
        QTest::addColumn<double>("python");   // round(value) in Python
        QTest::addColumn<double>("stdRound"); // std::round, which rounds halves away from zero
        QTest::newRow("0.5") << 0.5 << 0.0 << 1.0;
        QTest::newRow("1.5") << 1.5 << 2.0 << 2.0;
        QTest::newRow("2.5") << 2.5 << 2.0 << 3.0;
        QTest::newRow("-0.5") << -0.5 << 0.0 << -1.0;
        QTest::newRow("-1.5") << -1.5 << -2.0 << -2.0;
        QTest::newRow("-2.5") << -2.5 << -2.0 << -3.0;
        QTest::newRow("1919.5") << 1919.5 << 1920.0 << 1920.0;
        QTest::newRow("2560.5") << 2560.5 << 2560.0 << 2561.0;
        QTest::newRow("just below a half") << 0.49999999999999994 << 0.0 << 0.0;
    }

    void roundHalfEvenMatchesPython()
    {
        QFETCH(double, value);
        QFETCH(double, python);
        QFETCH(double, stdRound);
        QCOMPARE(roundHalfEven(value), python);
        QCOMPARE(std::round(value), stdRound);  // documents why the helper exists
    }

    void roundToTwoDigitsMatchesPython_data()
    {
        QTest::addColumn<double>("value");
        QTest::addColumn<QString>("label");  // mode_label((1, 1, value)) in Python
        QTest::newRow("59.945 is just above the half") << 59.945 << "1x1 @ 59.95 Hz";
        QTest::newRow("59.935") << 59.935 << "1x1 @ 59.94 Hz";
        QTest::newRow("60.005") << 60.005 << "1x1 @ 60.01 Hz";
        QTest::newRow("exact half 0.125 goes to even") << 0.125 << "1x1 @ 0.12 Hz";
        QTest::newRow("exact half 0.375 goes to even") << 0.375 << "1x1 @ 0.38 Hz";
        QTest::newRow("74.985") << 74.985 << "1x1 @ 74.98 Hz";
        QTest::newRow("143.995 becomes a whole number") << 143.995 << "1x1 @ 144 Hz";
    }

    void roundToTwoDigitsMatchesPython()
    {
        QFETCH(double, value);
        QFETCH(QString, label);
        QCOMPARE(modeLabel(Mode{1, 1, value}), label);
    }

    void formatNumberMatchesPython_data()
    {
        QTest::addColumn<double>("value");
        QTest::addColumn<QString>("python");  // fmt_num(value) in Python
        QTest::newRow("0") << 0.0 << "0";
        QTest::newRow("-0") << -0.0 << "-0";
        QTest::newRow("4/3 scale") << 1.3333333 << "1.333333";
        QTest::newRow("5/3 scale") << 1.6666666666 << "1.666667";
        QTest::newRow("5e-07") << 5e-07 << "0";
        QTest::newRow("1.5e-06") << 1.5e-06 << "0.000002";
        QTest::newRow("2.5e-06") << 2.5e-06 << "0.000003";
        QTest::newRow("2.0000005") << 2.0000005 << "2.000001";
        QTest::newRow("1e-07") << 1e-07 << "0";
        QTest::newRow("large") << 123456789.5 << "123456789.5";
    }

    void formatNumberMatchesPython()
    {
        QFETCH(double, value);
        QFETCH(QString, python);
        QCOMPARE(formatNumber(value), python);
    }

    // The window runs in the user's locale; the Lua config needs a decimal
    // point even where the locale writes a comma (pt-BR, de).
    void numbersIgnoreTheLocale()
    {
        const QByteArray previous = std::setlocale(LC_NUMERIC, nullptr);
        if (!std::setlocale(LC_NUMERIC, "pt_BR.UTF-8") && !std::setlocale(LC_NUMERIC, "de_DE.UTF-8"))
            QSKIP("no locale with a decimal comma is installed");
        const QString scale = formatNumber(1.25), label = modeLabel(Mode{1920, 1080, 59.94});
        const auto mode = parseMode("1920x1080@59.94Hz");
        std::setlocale(LC_NUMERIC, previous.constData());
        QCOMPARE(scale, QString("1.25"));
        QCOMPARE(label, QString("1920x1080 @ 59.94 Hz"));
        QCOMPARE(mode, std::optional<Mode>(Mode{1920, 1080, 59.94}));
    }
};

int runLayoutTests(int argc, char *argv[])
{
    LayoutTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "layout_tests.moc"
