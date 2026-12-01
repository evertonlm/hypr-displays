// Geometry tests, ported from tests/test_core.py (tag v0.2.0; ParsingTest, MonitorTest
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

QList<QPoint> positions(const QList<Monitor> &mons)
{
    QList<QPoint> result;
    for (const auto &m : mons)
        result.append(position(m));
    return result;
}

Change scaleTo(double scale) { return Change{std::nullopt, scale, std::nullopt}; }
Change rotateTo(int transform) { return Change{std::nullopt, std::nullopt, transform}; }
Change modeTo(const Mode &mode) { return Change{mode, std::nullopt, std::nullopt}; }

// setUp() of ResizeTest: eDP-2 2560x1600 at 0,0 and HDMI-A-1 1920x1080 at 2560,260.
QList<Monitor> laptopAndHdmi()
{
    return {mon("eDP-2", 0, 0, 2560, 1600), mon("HDMI-A-1", 2560, 260)};
}

// assert_joined(): no errors, no warnings, and the mouse can reach every
// enabled screen (one connected group).
bool joined(const QList<Monitor> &mons, QString *why)
{
    const Problems problems = layoutProblems(mons);
    if (!(problems == Problems{})) {
        *why = "problems: " + (problems.errors + problems.warnings).join("; ");
        return false;
    }
    QList<int> on;
    for (int i = 0; i < mons.size(); ++i)
        if (mons[i].enabled)
            on.append(i);
    QList<int> reached{on.first()};
    for (int k = 0; k < reached.size(); ++k)
        for (int b : on)
            if (!reached.contains(b) && touches(mons[reached[k]], mons[b]))
                reached.append(b);
    if (reached.size() != on.size()) {
        for (int i : on) {
            const Rect r = mons[i].rect();
            *why += QString("%1 (%2, %3, %4, %5) ").arg(mons[i].name).arg(r.x).arg(r.y).arg(r.width).arg(r.height);
        }
        return false;
    }
    return true;
}

// Layouts for the turn-off tests: rows, columns, grids, mixed sizes and
// offsets, all joined to start with.
QList<QList<Monitor>> testLayouts()
{
    return {
        {mon("A", 0, 0), mon("B", 1920, 0), mon("C", 3840, 0)},
        {mon("A", 0, 0), mon("B", 1920, 0), mon("C", 3840, 0), mon("D", 5760, 0)},
        {mon("A", 0, 0), mon("B", 0, 1080), mon("C", 0, 2160)},
        {mon("A", 0, 0), mon("B", 1920, 0), mon("C", 0, 1080), mon("D", 1920, 1080)},
        {mon("A", 0, 0), mon("B", 1920, 0), mon("C", 3840, 0), mon("D", 0, 1080), mon("E", 1920, 1080), mon("F", 3840, 1080),
         mon("G", 0, 2160), mon("H", 1920, 2160), mon("I", 3840, 2160)},
        {mon("A", 0, 260, 1920, 1080), mon("B", 1920, 0, 2560, 1600), mon("C", 4480, 520, 1280, 1024)},
        {mon("A", 0, 0, 2560, 1600, 1.25), mon("B", 2048, 100), mon("C", 3968, 100, 1080, 1920, 1.0, 1)},
        {mon("A", 0, 0), mon("B", 1920, 0), mon("C", 1920, 1080)},  // an L
        {mon("T", 320, 0, 1280, 720), mon("M", 0, 720), mon("L", -1920, 720), mon("R", 1920, 720), mon("D", 320, 1800, 1280, 720)},
        // Branches with offsets: the middle one has neighbours on three sides, not lined up.
        {mon("M", 0, 0, 2560, 1440), mon("L", -1920, 900), mon("R", 2560, -500), mon("D", 1800, 1440, 1280, 1024),
         mon("U", -300, -1080)},
        {mon("A", 0, 0, 1280, 1024), mon("B", 1280, 300, 3840, 2160, 2.0), mon("C", 3200, 0, 1366, 768), mon("D", 1500, 1380)},
        // Found by a random check: branches where shrinking the monitor on one axis is not enough.
        {mon("M0", 0, 1024, 1920, 1080, 1.25, 0), mon("M1", 128, 0, 1280, 1024, 1, 0), mon("M2", 1536, 1024, 2560, 1600, 1.25, 0),
         mon("M3", 2080, 2304, 1920, 1080, 2, 0), mon("M4", 1737, 512, 1366, 768, 1.5, 0)},
        {mon("M0", 0, 720, 2560, 1600, 1.25, 0), mon("M1", 2048, 780, 1280, 1024, 2, 0), mon("M2", 64, 2000, 3840, 2160, 2, 0),
         mon("M3", 2688, 604, 1920, 1080, 1.25, 0), mon("M4", 0, 0, 1920, 1080, 1.5, 0)},
        {mon("M0", 3051, 0, 1366, 768, 2, 1), mon("M1", 1707, 683, 3840, 2160, 1.25, 0), mon("M2", 0, 825, 2560, 1600, 1.5, 0),
         mon("M3", 3435, 0, 1366, 768, 1.5, 0)},
    };
}

#define VERIFY_JOINED(mons) do { QString why; QVERIFY2(joined(mons, &why), qPrintable(why)); } while (0)

// test_every_scale_and_rotation_on_either_screen, step by step: the 0.2.0
// loop keeps changing the same two monitors, so each row replays every step
// before it and checks the layout after its own step.
struct EveryStep {
    int target;
    double scale;
    int transform;
};

QList<EveryStep> everyScaleAndRotationSteps()
{
    QList<EveryStep> steps;
    for (int target : {0, 1})
        for (double scale : {1.25, 1.333333, 1.5, 1.6, 1.666667, 1.75, 2.0, 2.5, 3.0, 1.0})
            for (int transform : {1, 2, 3, 0})
                steps.append({target, scale, transform});
    return steps;
}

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

    // ---------- ResizeTest ----------
    void scaleKeepsScreensTouching()  // test_scale_keeps_screens_touching
    {
        auto mons = laptopAndHdmi();
        resize(mons, 0, scaleTo(1.25));
        QVERIFY(touches(mons[0], mons[1]));
        VERIFY_JOINED(mons);
        QCOMPARE(positions(mons), QList<QPoint>({{0, 0}, {2048, 100}}));  // was centered, stays centered
    }

    void resolutionKeepsScreensTouching()  // test_resolution_keeps_screens_touching
    {
        auto mons = laptopAndHdmi();
        resize(mons, 0, modeTo(Mode{1920, 1200, 60.0}));
        VERIFY_JOINED(mons);
        QCOMPARE(positions(mons), QList<QPoint>({{0, 0}, {1920, 60}}));
    }

    void rotationKeepsScreensTouching()  // test_rotation_keeps_screens_touching
    {
        auto mons = laptopAndHdmi();
        resize(mons, 0, rotateTo(1));
        VERIFY_JOINED(mons);
        QCOMPARE(positions(mons), QList<QPoint>({{0, 0}, {1600, 740}}));
    }

    void goingBackRestoresTheLayout_data()  // test_going_back_restores_the_layout
    {
        QTest::addColumn<int>("pairs");  // the 0.2.0 loop runs both pairs on the same monitors
        QTest::newRow("scale 1.25 then 1") << 1;
        QTest::newRow("then rotate 90 and back") << 2;
    }

    void goingBackRestoresTheLayout()
    {
        QFETCH(int, pairs);
        const QList<std::pair<Change, Change>> steps{{scaleTo(1.25), scaleTo(1.0)}, {rotateTo(1), rotateTo(0)}};
        auto mons = laptopAndHdmi();
        for (int i = 0; i < pairs; ++i) {
            resize(mons, 0, steps[i].first);
            resize(mons, 0, steps[i].second);
        }
        QCOMPARE(positions(mons), QList<QPoint>({{0, 0}, {2560, 260}}));
    }

    void everyScaleAndRotationOnEitherScreen_data()  // test_every_scale_and_rotation_on_either_screen
    {
        QTest::addColumn<int>("step");
        const auto steps = everyScaleAndRotationSteps();
        for (int i = 0; i < steps.size(); ++i)
            QTest::addRow("%d: %s scale %s rotation %d", i, steps[i].target ? "HDMI-A-1" : "eDP-2",
                          qPrintable(formatNumber(steps[i].scale)), steps[i].transform * 90)
                << i;
    }

    void everyScaleAndRotationOnEitherScreen()
    {
        QFETCH(int, step);
        const auto steps = everyScaleAndRotationSteps();
        auto mons = laptopAndHdmi();
        for (int i = 0; i <= step; ++i) {
            const Change change{std::nullopt, steps[i].scale, steps[i].transform};
            resize(mons, steps[i].target, change);
        }
        VERIFY_JOINED(mons);
    }

    void sameSizeLeavesPositionsAlone()  // test_same_size_leaves_positions_alone
    {
        auto mons = laptopAndHdmi();
        mons[1].x = 3000;  // a gap the user made on purpose: a new refresh rate must not touch it
        resize(mons, 0, modeTo(Mode{2560, 1600, 240.0}));
        QCOMPARE(mons[0].mode, (Mode{2560, 1600, 240.0}));
        QCOMPARE(positions(mons), QList<QPoint>({{0, 0}, {3000, 260}}));
    }

    void keepsTopAndBottomAlignment_data()  // test_keeps_top_and_bottom_alignment
    {
        QTest::addColumn<int>("y");
        QTest::addColumn<int>("expected");
        QTest::newRow("tops aligned") << 0 << 0;
        QTest::newRow("bottoms aligned") << 520 << 200;
    }

    void keepsTopAndBottomAlignment()
    {
        QFETCH(int, y);
        QFETCH(int, expected);
        QList<Monitor> mons{mon("A", 0, 0, 2560, 1600), mon("B", 2560, y)};
        resize(mons, 0, scaleTo(1.25));
        QCOMPARE(positions(mons), QList<QPoint>({{0, 0}, {2048, expected}}));
    }

    void resizingTheRightScreenKeepsTheLeftOneAttached()  // test_resizing_the_right_screen_keeps_the_left_one_attached
    {
        auto mons = laptopAndHdmi();
        resize(mons, 1, scaleTo(2.0));  // was centered on the laptop panel
        VERIFY_JOINED(mons);
        QCOMPARE(QPoint(int(mons[1].x - mons[0].x), int(mons[1].y - mons[0].y)), QPoint(2560, 530));
    }

    void stackedScreensStayCentered()  // test_stacked_screens_stay_centered
    {
        QList<Monitor> mons{mon("A", 320, 0), mon("B", 0, 1080, 2560, 1600)};
        resize(mons, 1, scaleTo(1.25));
        QCOMPARE(positions(mons), QList<QPoint>({{64, 0}, {0, 1080}}));
        resize(mons, 0, scaleTo(1.5));
        VERIFY_JOINED(mons);
        QCOMPARE(mons[1].y, 720.0);
    }

    void freeOffsetIsKeptWhileTheScreensStillShareAnEdge()  // test_free_offset_is_kept_while_the_screens_still_share_an_edge
    {
        QList<Monitor> mons{mon("A", 0, 0, 2560, 1600), mon("B", 2560, 100)};
        resize(mons, 0, scaleTo(1.25));
        QCOMPARE(positions(mons), QList<QPoint>({{0, 0}, {2048, 100}}));
    }

    void offsetPastTheNewEdgeIsPulledBack()  // test_offset_past_the_new_edge_is_pulled_back
    {
        QList<Monitor> mons{mon("A", 0, 0, 2560, 1600), mon("B", 2560, 1400)};  // shares 200 points
        resize(mons, 0, scaleTo(1.25));
        VERIFY_JOINED(mons);
        QCOMPARE(positions(mons), QList<QPoint>({{0, 0}, {2048, 1080}}));  // still shares 200 points
    }

    void chainMovesTogether()  // test_chain_moves_together
    {
        QList<Monitor> mons{mon("A", 0, 0), mon("B", 1920, 0), mon("C", 3840, 0)};
        resize(mons, 0, scaleTo(1.5));
        QCOMPARE(positions(mons), QList<QPoint>({{0, 0}, {1280, 0}, {3200, 0}}));
        resize(mons, 1, scaleTo(2.0));
        QCOMPARE(positions(mons), QList<QPoint>({{0, 0}, {1280, 0}, {2240, 0}}));
    }

    void gridDoesNotEndUpOverlapping_data()  // test_grid_does_not_end_up_overlapping
    {
        QTest::addColumn<int>("index");
        QTest::addColumn<int>("change");
        const char *names[] = {"scale 1.25", "scale 0.8", "rotate 90"};
        for (int index = 0; index < 4; ++index)
            for (int change = 0; change < 3; ++change)
                QTest::addRow("%c %s", 'A' + index, names[change]) << index << change;
    }

    void gridDoesNotEndUpOverlapping()
    {
        QFETCH(int, index);
        QFETCH(int, change);
        const Change changes[] = {scaleTo(1.25), scaleTo(0.8), rotateTo(1)};
        QList<Monitor> grid{mon("A", 0, 0), mon("B", 1920, 0), mon("C", 0, 1080), mon("D", 1920, 1080)};
        resize(grid, index, changes[change]);
        VERIFY_JOINED(grid);
    }

    void unconnectedScreenStaysUnlessItWouldBeCovered()  // test_unconnected_screen_stays_unless_it_would_be_covered
    {
        QList<Monitor> far{mon("A", 0, 0), mon("B", 5000, 0)};
        resize(far, 0, scaleTo(1.25));
        QCOMPARE(positions(far), QList<QPoint>({{0, 0}, {5000, 0}}));
        // The 0.2.0 test reuses the same A, now at scale 1.25, with a new C.
        QList<Monitor> near{far[0], mon("C", 2000, 0)};
        resize(near, 0, scaleTo(0.8));  // grows to 2400 wide, over C
        QCOMPARE(layoutProblems(near), Problems{});
    }

    void disabledScreenIsIgnored()  // test_disabled_screen_is_ignored
    {
        auto mons = laptopAndHdmi();
        mons.append(mon("C", 7, 7, 1920, 1080, 1.0, 0, false));
        resize(mons, 0, scaleTo(1.25));
        VERIFY_JOINED(mons);
        QCOMPARE(position(mons[2]), QPoint(7, 7));
    }

    // ---------- enable (B9, B10), from hypr-displays:195-212 ----------
    void lastEnabledMonitorCannotBeDisabled()  // B9
    {
        QList<Monitor> mons{mon("A", 0, 0), mon("B", 1920, 0, 1920, 1080, 1.0, 0, false)};
        QVERIFY(!enable(mons, 0, false));
        QVERIFY(mons[0].enabled);
        QCOMPARE(positions(mons), QList<QPoint>({{0, 0}, {1920, 0}}));
    }

    void disablingShiftsTheLayoutToTheOrigin()
    {
        QList<Monitor> mons{mon("A", 0, 0), mon("B", 1920, 300)};
        QVERIFY(enable(mons, 0, false));
        QVERIFY(!mons[0].enabled);
        QCOMPARE(position(mons[1]), QPoint(0, 0));
    }

    void monitorEnabledAgainGoesRightOfTheOthersAlignedToTheTop()  // B10
    {
        QList<Monitor> mons{mon("A", 0, 200), mon("B", 1920, 0, 2560, 1600, 1.25), mon("C", -5000, 7, 1280, 720, 1.0, 0, false)};
        QVERIFY(enable(mons, 2, true));
        QVERIFY(mons[2].enabled);
        // Right of B (1920 + 2048), at the top of the highest (y 0); then shifted to 0,0 (it already is).
        QCOMPARE(positions(mons), QList<QPoint>({{0, 200}, {1920, 0}, {3968, 0}}));
    }

    void enablingTheOnlyMonitorKeepsItWhereItIs()
    {
        QList<Monitor> mons{mon("A", 300, 400, 1920, 1080, 1.0, 0, false)};
        QVERIFY(enable(mons, 0, true));
        QCOMPARE(position(mons[0]), QPoint(0, 0));  // only the shift to the origin
    }

    void sameStateChangesNothing()
    {
        QList<Monitor> mons{mon("A", 10, 10), mon("B", 1930, 10)};
        QVERIFY(enable(mons, 1, true));
        QCOMPARE(positions(mons), QList<QPoint>({{10, 10}, {1930, 10}}));
    }

    // ---------- turning off a monitor in the middle (plan, step 15) ----------
    void disablingTheMiddleOfARowPullsTheNextOneIn()
    {
        QList<Monitor> mons{mon("A", 0, 0), mon("B", 1920, 0), mon("C", 3840, 0)};
        QVERIFY(enable(mons, 1, false));
        QCOMPARE(position(mons[0]), QPoint(0, 0));
        QCOMPARE(position(mons[2]), QPoint(1920, 0));  // against A, where B began
        VERIFY_JOINED(mons);
    }

    void disablingKeepsTheSideAndAlignment()
    {
        // C was bottom-aligned with a taller B; it keeps that height against A.
        QList<Monitor> mons{mon("A", 0, 0), mon("B", 1920, 0, 2560, 1440), mon("C", 4480, 360)};
        QVERIFY(enable(mons, 1, false));
        QCOMPARE(position(mons[2]), QPoint(1920, 360));
        VERIFY_JOINED(mons);
        // Mirrored: A on the right of B, C on its left. C stays, A comes to it.
        QList<Monitor> left{mon("C", 0, 0), mon("B", 1920, 0), mon("A", 3840, 0)};
        QVERIFY(enable(left, 1, false));
        QCOMPARE(position(left[0]), QPoint(0, 0));
        QCOMPARE(position(left[2]), QPoint(1920, 0));
        VERIFY_JOINED(left);
    }

    void disablingTheMiddleOfAColumnPullsTheOneBelowUp()
    {
        QList<Monitor> mons{mon("A", 0, 0), mon("B", 0, 1080), mon("C", 320, 2160, 1280, 720)};
        QVERIFY(enable(mons, 1, false));
        QCOMPARE(position(mons[0]), QPoint(0, 0));
        QCOMPARE(position(mons[2]), QPoint(320, 1080));  // up against A, still centered
        VERIFY_JOINED(mons);
    }

    void disablingAnEndOrARingMemberMovesNothing()
    {
        QList<Monitor> row{mon("A", 0, 0), mon("B", 1920, 0), mon("C", 3840, 0)};
        QVERIFY(enable(row, 2, false));
        QCOMPARE(positions(row), QList<QPoint>({{0, 0}, {1920, 0}, {3840, 0}}));
        // The centre of a 3x3 grid: the eight around it still form a ring.
        QList<Monitor> grid;
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c)
                grid << mon(QString("M%1%2").arg(r).arg(c), 1920 * c, 1080 * r);
        const QList<QPoint> before = positions(grid);
        QVERIFY(enable(grid, 4, false));
        QCOMPARE(positions(grid), before);
    }

    void monitorEnabledAgainStillGoesToTheRight()  // B10
    {
        QList<Monitor> mons{mon("A", 0, 0), mon("B", 1920, 0), mon("C", 3840, 0)};
        QVERIFY(enable(mons, 1, false));
        QVERIFY(enable(mons, 1, true));
        QCOMPARE(positions(mons), QList<QPoint>({{0, 0}, {3840, 0}, {1920, 0}}));
        VERIFY_JOINED(mons);
    }

    // Any monitor of any of these layouts can be turned off without an
    // overlap or a screen left alone.
    void disablingAnyMonitorKeepsTheLayoutJoined_data()
    {
        QTest::addColumn<int>("layoutIndex");
        QTest::addColumn<int>("index");
        for (int l = 0; l < testLayouts().size(); ++l)
            for (int i = 0; i < testLayouts()[l].size(); ++i)
                QTest::addRow("layout %d, monitor %d", l, i) << l << i;
    }

    void disablingAnyMonitorKeepsTheLayoutJoined()
    {
        QFETCH(int, layoutIndex);
        QFETCH(int, index);
        QList<Monitor> mons = testLayouts()[layoutIndex];
        QVERIFY(enable(mons, index, false));
        VERIFY_JOINED(mons);
    }

    // ---------- scales Hyprland accepts (mission 26) ----------
    // Hyprland only takes a scale whose logical size is whole pixels, on a
    // 1/120 grid; asked for another, it uses the nearest valid one.
    void validScaleMatchesHyprland_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<int>("height");
        QTest::addColumn<double>("requested");
        QTest::addColumn<double>("used");
        QTest::newRow("2560x1600 at 1.5 becomes 1.6 (the Maker's case)") << 2560 << 1600 << 1.5 << 1.6;
        QTest::newRow("2560x1600 at 1.25 stays") << 2560 << 1600 << 1.25 << 1.25;
        QTest::newRow("2560x1600 at 1.333333 stays") << 2560 << 1600 << 1.333333 << 1.333333;
        QTest::newRow("2560x1600 at 1.75 becomes 1.666667") << 2560 << 1600 << 1.75 << 1.666667;
        QTest::newRow("2560x1600 at 3 becomes 3.2") << 2560 << 1600 << 3.0 << 3.2;
        QTest::newRow("1920x1080 at 1.5 stays") << 1920 << 1080 << 1.5 << 1.5;
        QTest::newRow("1920x1080 at 1.75 becomes 1.666667") << 1920 << 1080 << 1.75 << 1.666667;
        QTest::newRow("1280x720 at 1.5 becomes 1.6") << 1280 << 720 << 1.5 << 1.6;
        QTest::newRow("1366x768 at 1.25 becomes 1") << 1366 << 768 << 1.25 << 1.0;
    }

    void validScaleMatchesHyprland()
    {
        QFETCH(int, width);
        QFETCH(int, height);
        QFETCH(double, requested);
        QFETCH(double, used);
        QCOMPARE(roundTo(validScale(requested, width, height), 6), used);
    }

    // Every choice gives whole logical pixels: k = scale * 120 divides both
    // width * 120 and height * 120.
    static bool acceptedByHyprland(double scale, int width, int height)
    {
        const long long k = std::llround(scale * 120);
        return k > 0 && (width * 120LL) % k == 0 && (height * 120LL) % k == 0;
    }

    void scaleChoicesFor2560x1600()
    {
        const QList<double> choices = scaleChoices(1.25, 2560, 1600);
        QVERIFY(!choices.contains(1.5));
        QVERIFY(choices.contains(1.6));
        for (double s : choices)
            QVERIFY2(acceptedByHyprland(s, 2560, 1600), qPrintable(QString::number(s)));
        QCOMPARE(choices, QList<double>({1.0, 1.25, 1.333333, 1.6, 1.666667, 2.0, 2.5, 3.2}));
    }

    void scaleChoicesFor1920x1080()
    {
        const QList<double> choices = scaleChoices(1.0, 1920, 1080);
        for (double s : choices)
            QVERIFY2(acceptedByHyprland(s, 1920, 1080), qPrintable(QString::number(s)));
        QCOMPARE(choices, QList<double>({1.0, 1.25, 1.333333, 1.5, 1.6, 1.666667, 2.0, 2.5, 3.0}));
    }

    // On 1366x768 few scales fit (gcd 2): 3 has no valid scale within reach,
    // so it is not offered at all.
    void scaleChoicesLeaveOutScalesWithNoValidNeighbour()
    {
        const QList<double> choices = scaleChoices(1.0, 1366, 768);
        for (double s : choices)
            QVERIFY2(acceptedByHyprland(s, 1366, 768), qPrintable(QString::number(s)));
        QVERIFY(!choices.contains(3.0));
        QVERIFY(choices.contains(2.0));
    }

    void scaleChoicesKeepTheCurrentScale_data()  // B11
    {
        QTest::addColumn<double>("current");
        QTest::addColumn<QList<double>>("choices");
        const QList<double> base{1.0, 1.25, 1.333333, 1.5, 1.6, 1.666667, 2.0, 2.5, 3.0};
        QTest::newRow("in the list") << 1.25 << base;
        QTest::newRow("between") << 1.2 << QList<double>{1.0, 1.2, 1.25, 1.333333, 1.5, 1.6, 1.666667, 2.0, 2.5, 3.0};
        QTest::newRow("rounded to 6 digits") << 1.3333333333 << base;
        QTest::newRow("below") << 0.8 << QList<double>{0.8, 1.0, 1.25, 1.333333, 1.5, 1.6, 1.666667, 2.0, 2.5, 3.0};
    }

    void scaleChoicesKeepTheCurrentScale()
    {
        QFETCH(double, current);
        QFETCH(QList<double>, choices);
        QCOMPARE(scaleChoices(current, 1920, 1080), choices);
    }

    // ---------- fitView (hypr-displays:233-240), values from the 0.2.0 app ----------
    void fitViewMatchesVersion020()
    {
        const auto data = fixture();
        QList<Monitor> mons{Monitor::fromJson(data[0]), Monitor::fromJson(data[1])};
        View view = fitView(mons, 1000, 640);
        QCOMPARE(view.scale, 0.18548387096774194);
        QCOMPARE(view.x, 132.0);
        QCOMPARE(view.y, 201.29032258064515);
        mons[1].transform = 1;
        view = fitView(mons, 800, 900);
        QCOMPARE(view.scale, 0.18414322250639387);
        QCOMPARE(view.x, 112.0);
        QCOMPARE(view.y, 264.0153452685422);
    }

    void fitViewIgnoresDisabledMonitors()
    {
        QList<Monitor> mons{mon("A", 0, 0), mon("B", 100000, 0, 1920, 1080, 1.0, 0, false)};
        const View view = fitView(mons, 1000, 640);
        QCOMPARE(view.scale, std::min(920.0 / 1920, 560.0 / 1080) * 0.8);
    }

    void fitViewWithoutMonitorsIsTheIdentity()
    {
        const View view = fitView({mon("A", 0, 0, 1920, 1080, 1.0, 0, false)}, 1000, 640);
        QCOMPARE(view.scale, 1.0);
        QCOMPARE(view.x, 0.0);
        QCOMPARE(view.y, 0.0);
    }

    // ---------- differences (what Hyprland shows against what was sent) ----------
    void sameLayoutHasNoDifferences()
    {
        const QList<Monitor> mons{mon("A", 0, 0), mon("B", 1920, 0, 2560, 1600, 1.333333)};
        QList<Monitor> shown = mons;
        shown[1].scale = 1.33333337;  // Hyprland keeps its own float
        shown[0].mode.refresh = 60.0001;
        QVERIFY(differences(mons, shown).isEmpty());
    }

    void differencesNameTheMonitorAndTheValues()
    {
        const QList<Monitor> sent{mon("eDP-2", 0, 0, 2560, 1600, 1.25), mon("HDMI-A-1", 2048, 100)};
        QList<Monitor> shown = sent;
        shown[0].scale = 1.0;
        shown[1].x = 2560;
        shown[1].transform = 1;
        QCOMPARE(differences(sent, shown), QStringList({"eDP-2 has scale 1 instead of 1.25",
                                                        "HDMI-A-1 is at 2560,100 instead of 2048,100",
                                                        "HDMI-A-1 has rotation 90° instead of 0°"}));
    }

    void differencesInModeAndPower()
    {
        const QList<Monitor> sent{mon("A", 0, 0), mon("B", 1920, 0), mon("C", 0, 1080)};
        QList<Monitor> shown{mon("A", 0, 0, 1280, 720), mon("B", 1920, 0, 1920, 1080, 1.0, 0, false), mon("D", 0, 0)};
        QCOMPARE(differences(sent, shown), QStringList({"A has mode 1280x720 @ 60 Hz instead of 1920x1080 @ 60 Hz",
                                                        "B is off instead of on", "C is missing", "D is new"}));
        // A monitor that is off has no position or scale to compare.
        QList<Monitor> off{mon("A", 0, 0, 1920, 1080, 1.0, 0, false)};
        QList<Monitor> offElsewhere{mon("A", 500, 500, 1920, 1080, 2.0, 0, false)};
        QVERIFY(differences(off, offElsewhere).isEmpty());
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

    // ---------- Rounding: the values the 0.2.0 app gives, where C++ defaults differ ----------
    void roundHalfEvenMatchesVersion020_data()
    {
        QTest::addColumn<double>("value");
        QTest::addColumn<double>("expected");  // round(value) in the 0.2.0 app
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

    void roundHalfEvenMatchesVersion020()
    {
        QFETCH(double, value);
        QFETCH(double, expected);
        QFETCH(double, stdRound);
        QCOMPARE(roundHalfEven(value), expected);
        QCOMPARE(std::round(value), stdRound);  // documents why the helper exists
    }

    // The 0.2.0 app's round() returned an int, which has no negative zero; a -0 would
    // show up as "-0" when a position is written out.
    void roundHalfEvenNeverGivesNegativeZero()
    {
        for (double value : {-0.5, -0.3, -0.0, -1e-9}) {
            QCOMPARE(roundHalfEven(value), 0.0);
            QVERIFY2(!std::signbit(roundHalfEven(value)), qPrintable(QString::number(value)));
        }
        QCOMPARE(formatNumber(roundHalfEven(-0.3)), QString("0"));
    }

    void roundToTwoDigitsMatchesVersion020_data()
    {
        QTest::addColumn<double>("value");
        QTest::addColumn<QString>("label");  // mode_label((1, 1, value)) in the 0.2.0 app
        QTest::newRow("59.945 is just above the half") << 59.945 << "1x1 @ 59.95 Hz";
        QTest::newRow("59.935") << 59.935 << "1x1 @ 59.94 Hz";
        QTest::newRow("60.005") << 60.005 << "1x1 @ 60.01 Hz";
        QTest::newRow("exact half 0.125 goes to even") << 0.125 << "1x1 @ 0.12 Hz";
        QTest::newRow("exact half 0.375 goes to even") << 0.375 << "1x1 @ 0.38 Hz";
        QTest::newRow("74.985") << 74.985 << "1x1 @ 74.98 Hz";
        QTest::newRow("143.995 becomes a whole number") << 143.995 << "1x1 @ 144 Hz";
    }

    void roundToTwoDigitsMatchesVersion020()
    {
        QFETCH(double, value);
        QFETCH(QString, label);
        QCOMPARE(modeLabel(Mode{1, 1, value}), label);
    }

    void formatNumberMatchesVersion020_data()
    {
        QTest::addColumn<double>("value");
        QTest::addColumn<QString>("expected");  // fmt_num(value) in the 0.2.0 app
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

    void formatNumberMatchesVersion020()
    {
        QFETCH(double, value);
        QFETCH(QString, expected);
        QCOMPARE(formatNumber(value), expected);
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
