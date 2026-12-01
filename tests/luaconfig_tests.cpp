// Lua output tests, ported from tests/test_core.py (tag v0.2.0; MonitorTest.test_lua,
// WorkspacesTest, ConfigBlockTest) with the same expected values, plus
// isSafeName and a golden block made by the 0.2.0 app.

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>
#include <clocale>

#include "layout.h"
#include "luaconfig.h"

using namespace luaconfig;
using layout::Monitor;

namespace {

QList<Monitor> fixtureMonitors()
{
    QFile file(QFINDTESTDATA("fixtures/monitors.json"));
    if (!file.open(QIODevice::ReadOnly))
        qFatal("tests/fixtures/monitors.json not found");
    QList<Monitor> monitors;
    for (const auto &value : QJsonDocument::fromJson(file.readAll()).array())
        monitors.append(Monitor::fromJson(value.toObject()));
    return monitors;
}

WorkspaceMap everyWorkspaceOn(const QString &name)
{
    WorkspaceMap map;
    for (int n = FIRST_WORKSPACE; n <= LAST_WORKSPACE; ++n)
        map[n] = name;
    return map;
}

const QString BLOCK = makeBlock({"hl.monitor({ output = \"A\", disabled = true })"});

}  // namespace

class LuaConfigTests : public QObject {
    Q_OBJECT

private slots:
    // ---------- MonitorTest.test_lua ----------
    void lua()  // test_lua
    {
        auto mons = fixtureMonitors();
        Monitor &edp = mons[0], &hdmi = mons[1];
        QCOMPARE(monitorLua(hdmi),
                 QString("hl.monitor({ output = \"HDMI-A-1\", mode = \"1920x1080@60\", position = \"2048x100\", scale = 1 })"));
        edp.transform = 3;
        QVERIFY(monitorLua(edp).contains("transform = 3"));
        edp.enabled = false;
        QCOMPARE(monitorLua(edp), QString("hl.monitor({ output = \"eDP-2\", disabled = true })"));
    }

    // ---------- WorkspacesTest ----------
    void initialMapPrefersRulesThenOpenWorkspacesThenFirstMonitor()  // test_initial_map_prefers_rules_then_open_workspaces_then_first_monitor
    {
        const QJsonArray rules{
            QJsonObject{{"workspaceString", "1"}, {"monitor", "eDP-2"}},
            QJsonObject{{"workspaceString", "2"}, {"monitor", "HDMI-A-1"}},
            QJsonObject{{"workspaceString", "name:web"}, {"monitor", "HDMI-A-1"}},
            QJsonObject{{"workspaceString", "3"}, {"monitor", "DP-9"}},
        };
        const QJsonArray open{QJsonObject{{"id", 4}, {"monitor", "HDMI-A-1"}}, QJsonObject{{"id", 2}, {"monitor", "eDP-2"}}};
        const WorkspaceMap ws = initialWorkspaceMap(fixtureMonitors(), rules, open);
        QCOMPARE(ws.value(1), QString("eDP-2"));
        QCOMPARE(ws.value(2), QString("HDMI-A-1"));  // rule wins over where it is open now
        QCOMPARE(ws.value(3), QString("eDP-2"));     // rule for an unknown monitor is ignored
        QCOMPARE(ws.value(4), QString("HDMI-A-1"));
        QCOMPARE(ws.keys(), QList<int>({1, 2, 3, 4, 5, 6, 7, 8, 9, 10}));
    }

    // The 0.2.0 app's isdigit() and int() took any Unicode decimal digit; keep the
    // same rule so both versions read the same workspace rules.
    void workspaceRulesReadUnicodeDecimalDigits()
    {
        const QJsonArray rules{
            QJsonObject{{"workspaceString", QString::fromUtf8("\u0663")}, {"monitor", "HDMI-A-1"}},      // Arabic-Indic 3
            QJsonObject{{"workspaceString", QString::fromUtf8("\U0001D7D2")}, {"monitor", "HDMI-A-1"}},  // mathematical bold 4
            QJsonObject{{"workspaceString", QString::fromUtf8("\u00b2")}, {"monitor", "HDMI-A-1"}},      // superscript 2: not decimal
            QJsonObject{{"workspaceString", "05"}, {"monitor", "HDMI-A-1"}},
        };
        const WorkspaceMap ws = initialWorkspaceMap(fixtureMonitors(), rules, {});
        QCOMPARE(ws.value(3), QString("HDMI-A-1"));
        QCOMPARE(ws.value(4), QString("HDMI-A-1"));
        QCOMPARE(ws.value(2), QString("eDP-2"));
        QCOMPARE(ws.value(5), QString("HDMI-A-1"));
    }

    void luaLinesMarkFirstWorkspaceOfEachMonitorAsDefault()  // test_lua_lines_mark_first_workspace_of_each_monitor_as_default
    {
        const auto mons = fixtureMonitors();
        WorkspaceMap ws;
        for (int n = 1; n <= 10; ++n)
            ws[n] = n % 2 ? "eDP-2" : "HDMI-A-1";
        const QStringList lines = luaLines(mons, ws);
        QCOMPARE(lines.value(0), monitorLua(mons[0]));
        QVERIFY(lines.contains("hl.workspace_rule({ workspace = \"1\", monitor = \"eDP-2\", default = true })"));
        QVERIFY(lines.contains("hl.workspace_rule({ workspace = \"2\", monitor = \"HDMI-A-1\", default = true })"));
        QVERIFY(lines.contains("hl.workspace_rule({ workspace = \"3\", monitor = \"eDP-2\", default = false })"));
        QCOMPARE(lines.size(), 12);
    }

    void monitorOnlySaveRemovesOldWorkspaceRules()  // test_monitor_only_save_removes_old_workspace_rules
    {
        const auto mons = fixtureMonitors();
        const QString old = "-- user config\n" + makeBlock(luaLines(mons, everyWorkspaceOn("eDP-2"))) + "\n";
        const QStringList lines = luaLines(mons, std::nullopt);
        const auto updated = replaceBlock(old, makeBlock(lines));
        QCOMPARE(lines, QStringList({monitorLua(mons[0]), monitorLua(mons[1])}));
        QVERIFY(updated.has_value());
        QVERIFY(!updated->contains("hl.workspace_rule"));
        QVERIFY(updated->startsWith("-- user config\n"));
    }

    void workspaceMovesOnlyForOpenWorkspacesOnWrongMonitor()  // test_workspace_moves_only_for_open_workspaces_on_wrong_monitor
    {
        WorkspaceMap ws = everyWorkspaceOn("eDP-2");
        ws[2] = "HDMI-A-1";
        const QJsonArray open{QJsonObject{{"id", 1}, {"monitor", "eDP-2"}}, QJsonObject{{"id", 2}, {"monitor", "eDP-2"}},
                              QJsonObject{{"id", 4}, {"monitor", "HDMI-A-1"}}};
        QCOMPARE(workspaceMoves(open, ws), QStringList({
            "hl.dispatch(hl.dsp.workspace.move({ workspace = \"2\", monitor = \"HDMI-A-1\" }))",
            "hl.dispatch(hl.dsp.workspace.move({ workspace = \"4\", monitor = \"eDP-2\" }))",
        }));
    }

    // ---------- ConfigBlockTest ----------
    void blockHasMarkers()  // test_block_has_markers
    {
        QVERIFY(BLOCK.startsWith(BEGIN));
        QVERIFY(BLOCK.endsWith(END));
    }

    void replacesExistingBlockAndKeepsTheRest()  // test_replaces_existing_block_and_keeps_the_rest
    {
        const QString text = "-- top\n" + BEGIN + "\nold line\n" + END + "\n-- bottom\n";
        QCOMPARE(replaceBlock(text, BLOCK), std::optional<QString>("-- top\n" + BLOCK + "\n-- bottom\n"));
    }

    void appendsBlockWhenMissing()  // test_appends_block_when_missing
    {
        QCOMPARE(replaceBlock("-- user stuff\n\n", BLOCK), std::optional<QString>("-- user stuff\n\n" + BLOCK + "\n"));
    }

    void emptyFile()  // test_empty_file
    {
        QCOMPARE(replaceBlock("", BLOCK), std::optional<QString>(BLOCK + "\n"));
    }

    void beginWithoutEndIsAnError()  // test_begin_without_end_is_an_error
    {
        // Never guess: a broken block could eat the user's config below it.
        QString error;
        QVERIFY(!replaceBlock(BEGIN + "\nhalf a block\n-- user stuff\n", BLOCK, &error).has_value());
        QCOMPARE(error, "Found '" + BEGIN + "' without '" + END + "'. Fix the config file by hand first.");
    }

    void saveIsIdempotent()  // test_save_is_idempotent
    {
        const auto once = replaceBlock("-- x\n", BLOCK);
        QVERIFY(once.has_value());
        QCOMPARE(replaceBlock(*once, BLOCK), once);
    }

    // ---------- isSafeName (N5) ----------
    void isSafeName_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("safe");
        QTest::newRow("eDP-2") << "eDP-2" << true;
        QTest::newRow("HDMI-A-1") << "HDMI-A-1" << true;
        QTest::newRow("DP-1") << "DP-1" << true;
        QTest::newRow("dots and underscores") << "Virtual_1.2" << true;
        QTest::newRow("empty") << "" << false;
        QTest::newRow("quote") << "DP-1\"" << false;
        QTest::newRow("Lua injection") << "DP-1\" }) os.execute(\"rm -rf ~\") --" << false;
        QTest::newRow("space") << "DP 1" << false;
        QTest::newRow("trailing newline") << "DP-1\n" << false;
        QTest::newRow("leading newline") << "\nDP-1" << false;
        QTest::newRow("backslash") << "DP\\1" << false;
        QTest::newRow("non-ASCII letter") << QString::fromUtf8("DP-é") << false;
        QTest::newRow("non-ASCII digit") << QString::fromUtf8("DP-١") << false;
    }

    void isSafeName()
    {
        QFETCH(QString, name);
        QFETCH(bool, safe);
        QCOMPARE(luaconfig::isSafeName(name), safe);
    }

    // ---------- Omarchy check (hypr-displays:36-44) ----------
    void omarchyCheckCodeIsTheVersion020One()
    {
        QCOMPARE(omarchyCheckCode(),
                 QString("assert(o and o.workspaces and type(o.workspaces.workspace_id) == \"function\", "
                         "\"hypr-displays: Omarchy workspace manager absent\")"));
    }

    void parseOmarchyCheck_data()
    {
        QTest::addColumn<int>("exitCode");
        QTest::addColumn<QString>("output");
        QTest::addColumn<int>("expected");  // 1 manages, 0 does not, -1 error
        QTest::newRow("success") << 0 << "" << 1;
        QTest::newRow("success with output") << 0 << "ok\n" << 1;
        QTest::newRow("absent") << 1 << "eval error: [string]:1: hypr-displays: Omarchy workspace manager absent\n" << 0;
        QTest::newRow("absent, surrounded by spaces") << 1 << "  x: hypr-displays: Omarchy workspace manager absent  " << 0;
        QTest::newRow("unexpected answer") << 1 << "syntax error near 'assert'" << -1;
        QTest::newRow("message without the colon") << 1 << "hypr-displays: Omarchy workspace manager absent" << -1;
        QTest::newRow("no output") << 2 << "" << -1;
    }

    void parseOmarchyCheck()
    {
        QFETCH(int, exitCode);
        QFETCH(QString, output);
        QFETCH(int, expected);
        QString error;
        const auto answer = luaconfig::parseOmarchyCheck(exitCode, output, &error);
        if (expected < 0) {
            QVERIFY(!answer.has_value());
            QCOMPARE(error, "Could not detect the workspace manager: " + output.trimmed());
        } else {
            QCOMPARE(answer, std::optional<bool>(expected == 1));
            QVERIFY(error.isEmpty());
        }
    }

    // ---------- Golden block ----------
    // tests/fixtures/expected-block.lua was written once by the 0.2.0 app
    // (command in the commit that added it). The C++ block must be the same,
    // byte for byte, also where the locale writes numbers with a comma.
    void blockIsTheSameAsVersion020s_data()
    {
        QTest::addColumn<QByteArray>("numericLocale");
        QTest::newRow("C") << QByteArray("C");
        QTest::newRow("pt_BR") << QByteArray("pt_BR.UTF-8");
    }

    void blockIsTheSameAsVersion020s()
    {
        QFETCH(QByteArray, numericLocale);
        QFile file(QFINDTESTDATA("fixtures/expected-block.lua"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray expected = file.readAll();

        const QByteArray previous = std::setlocale(LC_NUMERIC, nullptr);
        if (!std::setlocale(LC_NUMERIC, numericLocale.constData()))
            QSKIP("locale not installed");
        const auto mons = fixtureMonitors();
        WorkspaceMap ws;
        for (int n = FIRST_WORKSPACE; n <= LAST_WORKSPACE; ++n)
            ws[n] = mons[(n - 1) % 2].name;
        const QByteArray actual = (makeBlock(luaLines(mons, ws)) + "\n").toUtf8();
        std::setlocale(LC_NUMERIC, previous.constData());
        QCOMPARE(actual, expected);
    }
};

int runLuaConfigTests(int argc, char *argv[])
{
    LuaConfigTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "luaconfig_tests.moc"
