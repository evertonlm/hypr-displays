// Backend tests. Each one drives a Backend with a fake hyprctl (a shell script
// in a QTemporaryDir that serves JSON files and records every eval) and a
// temporary monitors.lua. The real hyprctl and ~/.config/hypr are never used.

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>
#include <QtTest>
#include <memory>
#include <unistd.h>

#include "backend.h"
#include "configfile.h"
#include "hyprland.h"
#include "luaconfig.h"
#include "translator.h"

namespace {

const QString READY = "Drag the displays to match your desk. Edges snap together.";

QByteArray fileContents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("<missing>");
}

QJsonObject monitor(const QString &name, int x, int y, int w = 1920, int h = 1080, double scale = 1.0, bool disabled = false)
{
    return QJsonObject{{"name", name}, {"make", "Make"}, {"model", "Model " + name}, {"serial", "SERIAL-" + name},
                       {"description", "Make Model SERIAL-" + name}, {"width", w}, {"height", h}, {"refreshRate", 60.0},
                       {"x", x}, {"y", y}, {"scale", scale}, {"transform", 0}, {"disabled", disabled},
                       {"availableModes", QJsonArray{QString("%1x%2@60.00Hz").arg(w).arg(h), QString("%1x%2@50.00Hz").arg(w).arg(h),
                                                     "1280x720@60.00Hz"}}};
}

// A fake Hyprland: hyprctl answers from files in its folder.
//   <command>.out   what `hyprctl <command> -j` prints (monitors, workspaces, ...)
//   <command>.fail  makes the command fail with this text
//   omarchy         "present", "absent" (default) or "broken"
// Every eval other than the Omarchy check is saved as eval-<n>.lua.
class FakeSession {
public:
    FakeSession()
    {
        hyprctl = dir.filePath("hyprctl");
        config = dir.filePath("hypr/monitors.lua");
        QDir().mkpath(dir.filePath("hypr"));
        write(hyprctl, "#!/bin/sh\n"
                       "D='" + dir.path().toUtf8() + "'\n"
                       "printf '%s\\n' \"$1\" >> \"$D/calls.log\"\n"
                       "case \"$1\" in\n"
                       "  eval)\n"
                       "    case \"$2\" in\n"
                       "      'assert(o and'*)\n"
                       "        case \"$(cat \"$D/omarchy\" 2>/dev/null)\" in\n"
                       "          present) exit 0 ;;\n"
                       "          broken) echo 'unknown request' >&2; exit 1 ;;\n"
                       "          *) echo 'eval error: [string]:1: hypr-displays: Omarchy workspace manager absent'; exit 1 ;;\n"
                       "        esac ;;\n"
                       "    esac\n"
                       "    n=$(ls \"$D\"/eval-*.lua 2>/dev/null | wc -l)\n"
                       "    printf '%s' \"$2\" > \"$D/eval-$n.lua\"\n"
                       "    if [ -f \"$D/eval.fail\" ]; then cat \"$D/eval.fail\" >&2; exit 1; fi\n"
                       "    exit 0 ;;\n"
                       "  *)\n"
                       "    if [ -f \"$D/$1.fail\" ]; then cat \"$D/$1.fail\" >&2; exit 1; fi\n"
                       "    if [ -f \"$D/$1.out\" ]; then cat \"$D/$1.out\"; fi\n"
                       "    exit 0 ;;\n"
                       "esac\n");
        QFile::setPermissions(hyprctl, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        setMonitors({monitor("eDP-2", 0, 0, 2560, 1600, 1.25), monitor("HDMI-A-1", 2048, 100)});
        set("workspaces.out", "[]");
        set("workspacerules.out", "[]");
        set("configerrors.out", "");
        set("reload.out", "ok");
        hyprland = std::make_unique<Hyprland>(hyprctl);
        file = std::make_unique<ConfigFile>(config);
        backend = std::make_unique<Backend>(*hyprland, *file);
    }

    static void write(const QString &path, const QByteArray &data)
    {
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size())
            qFatal("cannot write %s", qPrintable(path));
    }
    void set(const QString &name, const QByteArray &data) { write(dir.filePath(name), data); }
    void unset(const QString &name) { QFile::remove(dir.filePath(name)); }
    void setMonitors(const QJsonArray &monitors) { set("monitors.out", QJsonDocument(monitors).toJson()); }
    QStringList calls() const { return QString::fromUtf8(fileContents(dir.filePath("calls.log"))).split('\n', Qt::SkipEmptyParts); }
    QStringList evals() const
    {
        QStringList codes;
        for (int n = 0; QFileInfo::exists(dir.filePath(QString("eval-%1.lua").arg(n))); ++n)
            codes << QString::fromUtf8(fileContents(dir.filePath(QString("eval-%1.lua").arg(n))));
        return codes;
    }
    QStringList backups() const
    {
        return QDir(dir.filePath("hypr")).entryList({"monitors.lua.hypr-displays.bak.*"}, QDir::Files);
    }

    QTemporaryDir dir;
    QString hyprctl, config;
    std::unique_ptr<Hyprland> hyprland;
    std::unique_ptr<ConfigFile> file;
    std::unique_ptr<Backend> backend;
};

QList<QPoint> positions(const Backend &backend)
{
    QList<QPoint> result;
    for (const auto &m : backend.layoutMonitors())
        result << QPoint(int(m.x), int(m.y));
    return result;
}

int indexOf(const Backend &backend, const QString &name)
{
    const auto &mons = backend.layoutMonitors();
    for (int i = 0; i < mons.size(); ++i)
        if (mons[i].name == name)
            return i;
    return -1;
}

// The lines of tests/fixtures/expected-block.lua without the BEGIN and END markers.
QString goldenLua()
{
    QFile file(QFINDTESTDATA("fixtures/expected-block.lua"));
    if (!file.open(QIODevice::ReadOnly))
        qFatal("expected-block.lua not found");
    QStringList lines = QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts);
    return lines.mid(1, lines.size() - 2).join('\n');
}

QByteArray fixtureMonitors()
{
    QFile file(QFINDTESTDATA("fixtures/monitors.json"));
    if (!file.open(QIODevice::ReadOnly))
        qFatal("monitors.json not found");
    return file.readAll();
}

bool permissionsAreEnforced() { return geteuid() != 0; }

// A compositor in memory: it applies the hl.monitor lines it gets through
// eval and through reload (from the config file), like Hyprland, and can be
// told to ignore the rules for some outputs or to show the old layout for a
// few reads after a change.
class SimulatedHyprland : public Hyprland {
public:
    explicit SimulatedHyprland(QJsonArray monitors, QString config) : live(std::move(monitors)), configPath(std::move(config)) {}

    Answer<QJsonArray> monitors() const override
    {
        ++monitorReads;
        if (staleReads > 0) {
            --staleReads;
            return {before, {}};
        }
        return {live, {}};
    }
    Answer<QJsonArray> workspaces() const override { return {QJsonArray(), {}}; }
    Answer<QJsonArray> workspaceRules() const override { return {QJsonArray(), {}}; }
    Answer<bool> omarchyManagesWorkspaces() const override { return {true, {}}; }
    Answer<QString> configErrors() const override { return {QString(), {}}; }
    Answer<QString> eval(const QString &code) const override
    {
        evals << code;
        applyRules(code);
        return {QString(), {}};
    }
    Answer<QString> reload() const override
    {
        QFile file(configPath);
        if (file.open(QIODevice::ReadOnly))
            applyRules(QString::fromUtf8(file.readAll()));
        return {QString("ok"), {}};
    }

    // Omarchy's scale control, or anything else that changes the session outside the app.
    void changeOutside(const QString &name, const QString &key, const QJsonValue &value)
    {
        for (int i = 0; i < live.size(); ++i) {
            QJsonObject m = live[i].toObject();
            if (m.value("name").toString() == name) {
                m[key] = value;
                live[i] = m;
            }
        }
    }

    QList<layout::Monitor> layout() const
    {
        QList<layout::Monitor> mons;
        for (const auto &value : live)
            mons << layout::Monitor::fromJson(value.toObject());
        return mons;
    }

    mutable QJsonArray live, before;
    QString configPath;
    QSet<QString> ignored;          // outputs whose rules Hyprland does not take
    int staleAfterChange = 0;       // reads that still show the old layout after a change
    mutable int staleReads = 0;
    mutable int monitorReads = 0;
    mutable QStringList evals;

private:
    void applyRules(const QString &code) const
    {
        // hl.monitor({ output = "X", mode = "WxH@R", position = "AxB", scale = S[, transform = T] })
        static const QRegularExpression rule(
            "hl\\.monitor\\(\\{ output = \"([^\"]+)\", (?:(disabled) = true|mode = \"(\\d+)x(\\d+)@([\\d.]+)\", "
            "position = \"(-?\\d+)x(-?\\d+)\", scale = ([\\d.]+)(?:, transform = (\\d))?) \\}\\)");
        before = live;
        bool changed = false;
        for (auto it = rule.globalMatch(code); it.hasNext();) {
            const auto m = it.next();
            if (ignored.contains(m.captured(1)))
                continue;
            for (int i = 0; i < live.size(); ++i) {
                QJsonObject mon = live[i].toObject();
                if (mon.value("name").toString() != m.captured(1))
                    continue;
                mon["disabled"] = !m.captured(2).isEmpty();
                if (m.captured(2).isEmpty()) {
                    mon["width"] = m.captured(3).toInt();
                    mon["height"] = m.captured(4).toInt();
                    mon["refreshRate"] = m.captured(5).toDouble();
                    mon["x"] = m.captured(6).toInt();
                    mon["y"] = m.captured(7).toInt();
                    // Like Hyprland: an invalid scale becomes the nearest valid one.
                    mon["scale"] = layout::validScale(m.captured(8).toDouble(), m.captured(3).toInt(), m.captured(4).toInt());
                    mon["transform"] = m.captured(9).isEmpty() ? 0 : m.captured(9).toInt();
                }
                live[i] = mon;
                changed = true;
            }
        }
        staleReads = changed ? staleAfterChange : 0;
    }
};

// The Maker's monitors, as hyprctl shows them (fixture names and modes).
QJsonObject edp(int x, int y, double scale) { return monitor("eDP-2", x, y, 2560, 1600, scale); }
QJsonObject hdmi(int x, int y, double scale) { return monitor("HDMI-A-1", x, y, 1920, 1080, scale); }

struct SimulatedSession {
    explicit SimulatedSession(const QJsonArray &live)
        : config(dir.filePath("monitors.lua")), hyprland(live, config), file(config), backend(hyprland, file)
    {
        backend.setSettleTime(300);
    }
    QTemporaryDir dir;
    QString config;
    SimulatedHyprland hyprland;
    ConfigFile file;
    Backend backend;
};

QList<QPoint> livePositions(const SimulatedHyprland &h)
{
    QList<QPoint> result;
    for (const auto &m : h.layout())
        result << QPoint(int(m.x), int(m.y));
    return result;
}

#define VERIFY_ERROR(s, fragment) do { \
    QCOMPARE((s).backend->statusLevel(), QString("error")); \
    QVERIFY2((s).backend->status().contains(fragment), qPrintable((s).backend->status())); } while (0)

}  // namespace

class BackendTests : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        m_signature = qgetenv("HYPRLAND_INSTANCE_SIGNATURE");
        m_hadSignature = qEnvironmentVariableIsSet("HYPRLAND_INSTANCE_SIGNATURE");
        qputenv("HYPRLAND_INSTANCE_SIGNATURE", "fake-instance");
    }

    void cleanup()
    {
        if (m_hadSignature)
            qputenv("HYPRLAND_INSTANCE_SIGNATURE", m_signature);
        else
            qunsetenv("HYPRLAND_INSTANCE_SIGNATURE");
    }

    // ---------- loading (B1, B2, B19) ----------
    void loadsTheMonitorsSortedByPosition()  // B1
    {
        FakeSession s;
        s.setMonitors({monitor("DP-1", 1920, 0), monitor("DP-2", 0, 1080), monitor("DP-3", 0, 0)});
        QSignalSpy changed(s.backend.get(), &Backend::changed);
        s.backend->reload();
        QVERIFY(s.backend->ready());
        QVERIFY(changed.count() > 0);
        QStringList names;
        for (const auto &value : s.backend->monitors())
            names << value.toMap().value("name").toString();
        QCOMPARE(names, QStringList({"DP-3", "DP-1", "DP-2"}));  // by (y, x), like hypr-displays:134
        QCOMPARE(s.backend->statusLevel(), QString("info"));
        QCOMPARE(s.backend->status(), READY);
    }

    void showsMakeAndModelNeverTheSerial()  // B1
    {
        FakeSession s;
        s.backend->reload();
        for (const auto &value : s.backend->monitors()) {
            const QVariantMap m = value.toMap();
            QVERIFY(m.value("desc").toString().startsWith("Make Model "));
            QVERIFY(!m.value("desc").toString().contains("SERIAL"));
        }
    }

    void monitorMapsCarryWhatTheWindowShows()  // B2, B3, B11
    {
        FakeSession s;
        s.backend->reload();
        const QVariantMap edp = s.backend->monitors().value(0).toMap();
        QCOMPARE(edp.value("name").toString(), QString("eDP-2"));
        QCOMPARE(edp.value("width").toDouble(), 2048.0);  // 2560 / 1.25
        QCOMPARE(edp.value("height").toDouble(), 1280.0);
        // Numbers, not labels: the window formats them in the user's locale.
        const QVariantList modes = edp.value("modes").toList();
        QCOMPARE(modes.size(), 3);
        QCOMPARE(modes[1].toMap(), (QVariantMap{{"width", 2560}, {"height", 1600}, {"refresh", 50.0}}));
        QCOMPARE(modes[2].toMap().value("width").toInt(), 1280);
        QCOMPARE(edp.value("mode").toInt(), 0);
        QCOMPARE(edp.value("scale").toInt(), 1);  // index of 1.25 in the choices
        QCOMPARE(edp.value("scales").toList().value(1).toDouble(), 1.25);
        QCOMPARE(edp.value("rotation").toInt(), 0);
        QCOMPARE(edp.value("enabled").toBool(), true);
    }

    void selectsTheFirstEnabledMonitor()
    {
        FakeSession s;
        s.setMonitors({monitor("DP-1", 0, 0, 1920, 1080, 1.0, true), monitor("DP-2", 1920, 0)});
        s.backend->reload();
        QCOMPARE(s.backend->selected(), 1);
        s.backend->select(0);
        QCOMPARE(s.backend->selected(), 0);
        s.backend->select(7);  // out of range: ignored
        QCOMPARE(s.backend->selected(), 0);
    }

    void reloadReadsEverythingAgain()  // B19
    {
        FakeSession s;
        s.backend->reload();
        s.backend->setScale(2.0);
        s.setMonitors({monitor("DP-5", 0, 0)});
        s.backend->reload();
        QCOMPARE(s.backend->layoutMonitors().size(), 1);
        QCOMPARE(s.backend->layoutMonitors()[0].name, QString("DP-5"));
        QCOMPARE(s.backend->selected(), 0);
    }

    // ---------- what the window shows while loading or after a failure ----------
    void loadStates()
    {
        FakeSession s;
        QCOMPARE(s.backend->loadState(), QString("loading"));  // before the first reload
        s.backend->reload();
        QCOMPARE(s.backend->loadState(), QString("ready"));
        s.set("monitors.out", "[]");
        s.backend->reload();
        QCOMPARE(s.backend->loadState(), QString("noMonitors"));
        s.set("monitors.fail", "socket closed");
        s.backend->reload();
        QCOMPARE(s.backend->loadState(), QString("error"));
        qunsetenv("HYPRLAND_INSTANCE_SIGNATURE");
        s.backend->reload();
        QCOMPARE(s.backend->loadState(), QString("noHyprland"));
    }

    void messagesFollowTheOmarchyLanguage()
    {
        QTemporaryDir dir;
        QFile language(dir.filePath("language"));
        QVERIFY(language.open(QIODevice::WriteOnly));
        language.write("pt-BR\n");
        language.close();
        Translator translator(dir.filePath("language"));  // the shipped catalogs
        QCoreApplication::installTranslator(&translator);

        FakeSession s;
        s.setMonitors({monitor("DP-1", 0, 0)});
        s.backend->reload();
        const QString ready = s.backend->status();
        s.backend->setEnabled(false);
        const QString refused = s.backend->status();
        QCoreApplication::removeTranslator(&translator);
        QCOMPARE(ready, QString("Arraste as telas para ficarem como na sua mesa. As bordas se encaixam."));
        QCOMPARE(refused, QString("Pelo menos uma tela precisa ficar ligada."));
    }

    // ---------- editing (B4-B11) ----------
    void lastEnabledMonitorIsRefused()  // B9
    {
        FakeSession s;
        s.setMonitors({monitor("DP-1", 0, 0), monitor("DP-2", 1920, 0, 1920, 1080, 1.0, true)});
        s.backend->reload();
        s.backend->setEnabled(false);
        QVERIFY(s.backend->layoutMonitors()[0].enabled);
        VERIFY_ERROR(s, "At least one display must stay enabled.");
    }

    void monitorEnabledAgainGoesToTheRight()  // B10
    {
        FakeSession s;
        s.backend->reload();
        const int hdmi = indexOf(*s.backend, "HDMI-A-1");
        s.backend->select(hdmi);
        s.backend->setEnabled(false);
        QVERIFY(!s.backend->layoutMonitors()[hdmi].enabled);
        s.backend->setEnabled(true);
        QCOMPARE(positions(*s.backend), QList<QPoint>({{0, 0}, {2048, 0}}));  // right of eDP-2, top aligned
        QCOMPARE(s.backend->statusLevel(), QString("info"));
    }

    void disablingMovesItsWorkspacesToAnEnabledMonitor()
    {
        FakeSession s;
        s.set("workspacerules.out", R"([{"workspaceString": "2", "monitor": "HDMI-A-1"}])");
        s.backend->reload();
        QCOMPARE(s.backend->workspaceMap()->value(2), QString("HDMI-A-1"));
        s.backend->select(indexOf(*s.backend, "HDMI-A-1"));
        s.backend->setEnabled(false);
        QCOMPARE(s.backend->workspaceMap()->value(2), QString("eDP-2"));
    }

    void resizeKeepsTheScreensJoined()  // B7
    {
        FakeSession s;
        s.setMonitors({monitor("eDP-2", 0, 0, 2560, 1600), monitor("HDMI-A-1", 2560, 260)});
        s.backend->reload();
        s.backend->select(0);
        s.backend->setScale(1.25);
        QCOMPARE(positions(*s.backend), QList<QPoint>({{0, 0}, {2048, 100}}));
        QCOMPARE(s.backend->status(), READY);
        s.backend->setRotation(1);
        QCOMPARE(s.backend->layoutMonitors()[0].transform, 1);
        QCOMPARE(s.backend->statusLevel(), QString("info"));
        s.backend->setMode(2);  // 1280x720
        QCOMPARE(s.backend->layoutMonitors()[0].mode, (layout::Mode{1280, 720, 60.0}));
        QCOMPARE(s.backend->status(), READY);
    }

    void refreshRateOnlyMovesNothing()  // B8
    {
        FakeSession s;
        s.setMonitors({monitor("eDP-2", 0, 0, 2560, 1600), monitor("HDMI-A-1", 3000, 260)});
        s.backend->reload();
        s.backend->select(0);
        s.backend->setMode(1);  // same size at 50 Hz
        QCOMPARE(s.backend->layoutMonitors()[0].mode, (layout::Mode{2560, 1600, 50.0}));
        QCOMPARE(positions(*s.backend), QList<QPoint>({{0, 0}, {3000, 260}}));
        QCOMPARE(s.backend->statusLevel(), QString("warning"));  // the gap the user made is reported
    }

    void scaleChoicesIncludeTheCurrentScale()  // B11
    {
        FakeSession s;
        s.setMonitors({monitor("DP-1", 0, 0, 1920, 1080, 1.2)});
        s.backend->reload();
        const QVariantMap m = s.backend->monitors().value(0).toMap();
        QCOMPARE(m.value("scales").toList().value(1).toDouble(), 1.2);
        QCOMPARE(m.value("scale").toInt(), 1);
    }

    void dragSnapsAndShiftsTheLayout()  // B4, B5
    {
        FakeSession s;
        s.setMonitors({monitor("DP-1", 0, 0), monitor("DP-2", 1920, 0)});
        s.backend->reload();
        s.backend->beginDrag(1);
        QCOMPARE(s.backend->selected(), 1);
        // At a view scale of 0.1, 2 screen pixels are 20 points: within the 14-pixel snap, so it lands under DP-1.
        s.backend->dragTo(-192.0 + 1.0, 108.0 + 1.0, 0.1);
        QCOMPARE(positions(*s.backend), QList<QPoint>({{0, 0}, {0, 1080}}));
        // Far from every edge: no snap.
        s.backend->dragTo(-500, -500, 0.1);
        QCOMPARE(positions(*s.backend), QList<QPoint>({{0, 0}, {-3080, -5000}}));
        s.backend->endDrag();
        QCOMPARE(positions(*s.backend), QList<QPoint>({{3080, 5000}, {0, 0}}));
        QCOMPARE(s.backend->statusLevel(), QString("warning"));  // they no longer touch
    }

    void overlapIsAnErrorAndBlocksApplyAndSave()  // B6
    {
        FakeSession s;
        s.setMonitors({monitor("DP-1", 0, 0), monitor("DP-2", 100, 100)});
        s.backend->reload();
        VERIFY_ERROR(s, "DP-1 overlaps DP-2");
        s.backend->apply();
        VERIFY_ERROR(s, "Fix the overlap before applying.");
        s.backend->save();
        VERIFY_ERROR(s, "Fix the overlap before saving.");
        QVERIFY(s.evals().isEmpty());
        QVERIFY(!QFileInfo::exists(s.config));
    }

    void gapIsAWarning()  // B6
    {
        FakeSession s;
        s.setMonitors({monitor("DP-1", 0, 0), monitor("DP-2", 3000, 0)});
        s.backend->reload();
        QCOMPARE(s.backend->statusLevel(), QString("warning"));
        QVERIFY(s.backend->status().contains("DP-1 does not touch any other display"));
    }

    void fitViewIsHandedToTheCanvas()
    {
        FakeSession s;
        s.set("monitors.out", fixtureMonitors());
        s.backend->reload();
        const QVariantMap view = s.backend->fitView(1000, 640);
        QCOMPARE(view.value("scale").toDouble(), 0.18548387096774194);
        QCOMPARE(view.value("x").toDouble(), 132.0);
        QCOMPARE(view.value("y").toDouble(), 201.29032258064515);
    }

    // ---------- workspaces (B12, B13) ----------
    void omarchyManagesTheWorkspaces()  // B12
    {
        FakeSession s;
        s.set("omarchy", "present");
        s.backend->reload();
        QVERIFY(s.backend->workspacesManagedByOmarchy());
        QVERIFY(s.backend->workspaces().isEmpty());
        QVERIFY(!s.backend->workspaceMap().has_value());
        QVERIFY(!s.calls().contains("workspacerules"));
        s.backend->setWorkspaceMonitor(1, "HDMI-A-1");  // ignored
        s.backend->apply();
        const QStringList evals = s.evals();
        QCOMPARE(evals.size(), 1);  // the layout only: no workspace moves
        QVERIFY(!evals[0].contains("workspace"));
        QVERIFY(!s.calls().contains("workspaces"));
    }

    void workspacesFromRulesThenOpenThenFirstMonitor()  // B13
    {
        FakeSession s;
        s.set("workspacerules.out", R"([{"workspaceString": "2", "monitor": "HDMI-A-1"}, {"workspaceString": "9", "monitor": "DP-9"}])");
        s.set("workspaces.out", R"([{"id": 3, "monitor": "HDMI-A-1"}, {"id": 2, "monitor": "eDP-2"}])");
        s.backend->reload();
        QVERIFY(!s.backend->workspacesManagedByOmarchy());
        const auto map = *s.backend->workspaceMap();
        QCOMPARE(map.value(1), QString("eDP-2"));
        QCOMPARE(map.value(2), QString("HDMI-A-1"));
        QCOMPARE(map.value(3), QString("HDMI-A-1"));
        QCOMPARE(map.value(9), QString("eDP-2"));
        QCOMPARE(s.backend->workspaces().size(), 10);
        QCOMPARE(s.backend->workspaces().value(1).toMap().value("monitor").toString(), QString("HDMI-A-1"));
        QCOMPARE(s.backend->monitors().value(1).toMap().value("workspaces").toList(), QVariantList({2, 3}));
    }

    void setWorkspaceMonitorAcceptsOnlyEnabledMonitors()
    {
        FakeSession s;
        s.backend->reload();
        s.backend->setWorkspaceMonitor(4, "HDMI-A-1");
        QCOMPARE(s.backend->workspaceMap()->value(4), QString("HDMI-A-1"));
        s.backend->setWorkspaceMonitor(4, "DP-9");
        s.backend->setWorkspaceMonitor(11, "HDMI-A-1");
        QCOMPARE(s.backend->workspaceMap()->value(4), QString("HDMI-A-1"));
        QVERIFY(!s.backend->workspaceMap()->contains(11));
    }

    // ---------- Apply (B14) ----------
    void applySendsTheGoldenLuaAndMovesOpenWorkspaces()  // B14, B20
    {
        FakeSession s;
        s.set("monitors.out", fixtureMonitors());
        s.set("workspaces.out", R"([{"id": 2, "monitor": "eDP-2"}, {"id": 3, "monitor": "eDP-2"}])");
        s.backend->reload();
        for (int n = 1; n <= 10; ++n)
            s.backend->setWorkspaceMonitor(n, n % 2 ? "eDP-2" : "HDMI-A-1");
        s.backend->apply();
        const QStringList evals = s.evals();
        QCOMPARE(evals.size(), 2);
        QCOMPARE(evals[0], goldenLua());
        QCOMPARE(evals[1], QString("hl.dispatch(hl.dsp.workspace.move({ workspace = \"2\", monitor = \"HDMI-A-1\" }))"));
        QCOMPARE(s.backend->statusLevel(), QString("info"));
        QCOMPARE(s.backend->status(), QString("Applied to this session (not saved)."));
        QVERIFY(!QFileInfo::exists(s.config));  // Apply never writes the file
        QVERIFY(!s.calls().contains("reload"));
    }

    // ---------- Save (B15, B16, N1) ----------
    void saveBacksUpWritesTheBlockReloadsAndMovesWorkspaces()  // B15, N1
    {
        FakeSession s;
        s.set("monitors.out", fixtureMonitors());
        s.set("workspaces.out", R"([{"id": 2, "monitor": "eDP-2"}])");
        FakeSession::write(s.config, "-- mine\nhl.env(\"GDK_SCALE\", \"1\")\n");
        s.backend->reload();
        for (int n = 1; n <= 10; ++n)
            s.backend->setWorkspaceMonitor(n, n % 2 ? "eDP-2" : "HDMI-A-1");
        s.backend->save();

        QCOMPARE(s.backend->statusLevel(), QString("info"));
        QVERIFY2(s.backend->status().startsWith("Saved to " + s.config + " and applied."), qPrintable(s.backend->status()));
        QCOMPARE(s.backups().size(), 1);
        QCOMPARE(fileContents(s.dir.filePath("hypr/" + s.backups()[0])), QByteArray("-- mine\nhl.env(\"GDK_SCALE\", \"1\")\n"));
        QFile golden(QFINDTESTDATA("fixtures/expected-block.lua"));
        QVERIFY(golden.open(QIODevice::ReadOnly));
        QCOMPARE(fileContents(s.config), "-- mine\nhl.env(\"GDK_SCALE\", \"1\")\n\n" + golden.readAll());
        const QStringList calls = s.calls();
        QVERIFY(calls.indexOf("reload") >= 0 && calls.indexOf("configerrors") > calls.indexOf("reload"));
        QCOMPARE(s.evals(), QStringList({"hl.dispatch(hl.dsp.workspace.move({ workspace = \"2\", monitor = \"HDMI-A-1\" }))"}));
    }

    void saveShowsHyprlandConfigErrors()  // B15
    {
        FakeSession s;
        s.set("configerrors.out", "Config error in file monitors.lua at line 3: bad mode\n");
        s.backend->reload();
        s.backend->save();
        QCOMPARE(s.backend->statusLevel(), QString("warning"));
        QCOMPARE(s.backend->status(), QString("Saved, but Hyprland reports: Config error in file monitors.lua at line 3: bad mode"));
    }

    void saveStopsAtBeginWithoutEnd()  // B15
    {
        FakeSession s;
        const QByteArray broken = (luaconfig::BEGIN + "\nhalf\n").toUtf8();
        FakeSession::write(s.config, broken);
        s.backend->reload();
        s.backend->save();
        VERIFY_ERROR(s, "without '" + luaconfig::END + "'");
        QCOMPARE(fileContents(s.config), broken);
        QVERIFY(s.backups().isEmpty());
        QVERIFY(!s.calls().contains("reload"));
    }

    void monitorOnlySaveRemovesOldWorkspaceRules()  // B16
    {
        FakeSession s;
        s.set("omarchy", "present");
        luaconfig::WorkspaceMap old;
        for (int n = 1; n <= 10; ++n)
            old[n] = "eDP-2";
        FakeSession::write(s.config, (luaconfig::makeBlock({"hl.workspace_rule({ workspace = \"1\", monitor = \"eDP-2\", default = true })"}) + "\n").toUtf8());
        s.backend->reload();
        s.backend->save();
        QCOMPARE(s.backend->statusLevel(), QString("info"));
        QVERIFY(!fileContents(s.config).contains("workspace_rule"));
        QVERIFY(fileContents(s.config).contains("hl.monitor({ output = \"eDP-2\""));
        QVERIFY(s.evals().isEmpty());  // no workspace moves either
    }

    // ---------- undo, redo and the unsaved flags (step 11) ----------
    void undoRestoresTheLayoutAndRedoRepeatsIt()
    {
        FakeSession s;
        s.setMonitors({monitor("eDP-2", 0, 0, 2560, 1600), monitor("HDMI-A-1", 2560, 260)});
        s.backend->reload();
        QVERIFY(!s.backend->canUndo() && !s.backend->canRedo());
        s.backend->select(0);
        s.backend->setScale(1.25);
        QCOMPARE(positions(*s.backend), QList<QPoint>({{0, 0}, {2048, 100}}));
        QVERIFY(s.backend->canUndo());

        s.backend->undo();
        QCOMPARE(positions(*s.backend), QList<QPoint>({{0, 0}, {2560, 260}}));
        QCOMPARE(s.backend->layoutMonitors()[0].scale, 1.0);
        QVERIFY(!s.backend->canUndo() && s.backend->canRedo());
        QCOMPARE(s.backend->status(), READY);

        s.backend->redo();
        QCOMPARE(positions(*s.backend), QList<QPoint>({{0, 0}, {2048, 100}}));
        QCOMPARE(s.backend->layoutMonitors()[0].scale, 1.25);
        QVERIFY(s.backend->canUndo() && !s.backend->canRedo());
    }

    void undoGoesBackOneStepAtATime()
    {
        FakeSession s;
        s.backend->reload();
        s.backend->select(0);
        s.backend->setRotation(1);
        s.backend->setRotation(2);
        s.backend->setWorkspaceMonitor(3, "HDMI-A-1");
        s.backend->undo();
        QCOMPARE(s.backend->workspaceMap()->value(3), QString("eDP-2"));
        QCOMPARE(s.backend->layoutMonitors()[0].transform, 2);
        s.backend->undo();
        QCOMPARE(s.backend->layoutMonitors()[0].transform, 1);
        s.backend->undo();
        QCOMPARE(s.backend->layoutMonitors()[0].transform, 0);
        QVERIFY(!s.backend->canUndo());
        s.backend->undo();  // nothing left: no change
        QCOMPARE(s.backend->layoutMonitors()[0].transform, 0);
    }

    void undoBringsBackTheSelectionOfThatMoment()
    {
        FakeSession s;
        s.backend->reload();
        const int hdmi = indexOf(*s.backend, "HDMI-A-1");
        s.backend->select(hdmi);
        s.backend->setEnabled(false);
        s.backend->select(0);
        s.backend->undo();
        QVERIFY(s.backend->layoutMonitors()[hdmi].enabled);
        QCOMPARE(s.backend->selected(), hdmi);
    }

    void aWholeDragIsOneStep()
    {
        FakeSession s;
        s.setMonitors({monitor("DP-1", 0, 0), monitor("DP-2", 1920, 0)});
        s.backend->reload();
        s.backend->beginDrag(1);
        s.backend->dragTo(-50, 30, 0.1);
        s.backend->dragTo(-120, 108, 0.1);
        s.backend->dragTo(-191, 109, 0.1);
        s.backend->endDrag();
        QCOMPARE(positions(*s.backend), QList<QPoint>({{0, 0}, {0, 1080}}));
        s.backend->undo();
        QCOMPARE(positions(*s.backend), QList<QPoint>({{0, 0}, {1920, 0}}));
        QVERIFY(!s.backend->canUndo());
    }

    void clicksAndRefusedActionsAreNotSteps()
    {
        FakeSession s;
        s.setMonitors({monitor("DP-1", 0, 0), monitor("DP-2", 1920, 0, 1920, 1080, 1.0, true)});
        s.backend->reload();
        s.backend->beginDrag(0);  // a click: no movement
        s.backend->endDrag();
        s.backend->setEnabled(false);  // refused: the last enabled display
        s.backend->setScale(1.0);      // the scale it already has
        s.backend->select(1);          // selecting alone
        QVERIFY(!s.backend->canUndo());
        QVERIFY(!s.backend->unapplied());
    }

    void aNewChangeClearsRedo()
    {
        FakeSession s;
        s.backend->reload();
        s.backend->select(0);
        s.backend->setRotation(1);
        s.backend->undo();
        QVERIFY(s.backend->canRedo());
        s.backend->setRotation(2);
        QVERIFY(!s.backend->canRedo());
    }

    void reloadClearsUndoAndRedo()
    {
        FakeSession s;
        s.backend->reload();
        s.backend->select(0);
        s.backend->setRotation(1);
        s.backend->setRotation(2);
        s.backend->undo();
        QVERIFY(s.backend->canUndo() && s.backend->canRedo());
        s.backend->reload();
        QVERIFY(!s.backend->canUndo() && !s.backend->canRedo());
        QVERIFY(!s.backend->unapplied() && !s.backend->unsaved());
    }

    void unsavedFlagsFollowApplySaveAndUndo()
    {
        SimulatedSession s({edp(0, 0, 1.25), hdmi(2048, 100, 1.0)});
        s.backend.reload();
        QVERIFY(!s.backend.unapplied() && !s.backend.unsaved());

        s.backend.select(0);
        s.backend.setRotation(1);
        QVERIFY(s.backend.unapplied() && s.backend.unsaved());

        s.backend.apply();
        QCOMPARE(s.backend.statusLevel(), QString("info"));
        QVERIFY(!s.backend.unapplied() && s.backend.unsaved());  // applied, not saved

        s.backend.save();
        QCOMPARE(s.backend.statusLevel(), QString("info"));
        QVERIFY(!s.backend.unapplied() && !s.backend.unsaved());

        s.backend.undo();  // back to the layout before the save
        QVERIFY(s.backend.unapplied() && s.backend.unsaved());
        s.backend.redo();  // the saved layout again
        QVERIFY(!s.backend.unapplied() && !s.backend.unsaved());
    }

    void failedApplyAndSaveKeepTheFlags()
    {
        FakeSession s;
        s.backend->reload();
        s.backend->select(0);
        s.backend->setRotation(1);
        s.set("eval.fail", "broken");
        s.backend->apply();
        QVERIFY(s.backend->unapplied() && s.backend->unsaved());
        s.unset("eval.fail");
        s.set("reload.fail", "socket closed");
        s.backend->save();  // the file is written, but Hyprland did not reload it
        QCOMPARE(s.backend->statusLevel(), QString("error"));
        QVERIFY(!s.backend->unsaved());
        QVERIFY(s.backend->unapplied());
    }

    // ---------- the Maker's morning, 2026-12-01 (mission 25) ----------
    // The app's resize is right: from the layout saved at 07:40:51, setting
    // eDP-2 to 1 and HDMI-A-1 to 1.25 gives the block saved at 08:01:11, and
    // from there, setting them back gives HDMI-A-1 at 2048,100 with eDP-2 at
    // 1.25, a layout where the two only touch.
    void resizeReplaysTheMakersLayouts()
    {
        SimulatedSession s({edp(0, 0, 1.25), hdmi(2048, 100, 1.0)});
        s.backend.reload();
        s.backend.select(0);
        s.backend.setScale(1.0);
        s.backend.select(1);
        s.backend.setScale(1.25);
        QCOMPARE(positions(s.backend), QList<QPoint>({{0, 0}, {2560, 368}}));  // the 08:01:11 block
        s.backend.select(0);
        s.backend.setScale(1.25);
        s.backend.select(1);
        s.backend.setScale(1.0);
        QCOMPARE(positions(s.backend), QList<QPoint>({{0, 0}, {2048, 100}}));
        QCOMPARE(s.backend.layoutMonitors()[0].scale, 1.25);
        QVERIFY(layout::layoutProblems(s.backend.layoutMonitors()).errors.isEmpty());
    }

    // 08:06: from the 08:01:11 layout, the scales go back and Apply sends
    // eDP-2 at 1.25 and HDMI-A-1 at 2048,100. Hyprland took the HDMI-A-1 rule
    // but left eDP-2 at scale 1, so the session overlapped. Now the app checks
    // what Hyprland shows, puts the previous layout back and says why.
    void applyThatHyprlandDoesNotFollowIsPutBack()
    {
        SimulatedSession s({edp(0, 0, 1.0), hdmi(2560, 368, 1.25)});
        s.backend.reload();
        s.backend.select(0);
        s.backend.setScale(1.25);
        s.backend.select(1);
        s.backend.setScale(1.0);
        s.hyprland.ignored << "eDP-2";
        s.backend.apply();

        QVERIFY2(layout::layoutProblems(s.hyprland.layout()).errors.isEmpty(),
                 qPrintable(layout::layoutProblems(s.hyprland.layout()).errors.join("; ")));
        QCOMPARE(livePositions(s.hyprland), QList<QPoint>({{0, 0}, {2560, 368}}));  // the previous layout
        QCOMPARE(s.backend.statusLevel(), QString("error"));
        QVERIFY2(s.backend.status().contains("eDP-2 has scale 1 instead of 1.25"), qPrintable(s.backend.status()));
        QVERIFY(s.backend.unapplied());
    }

    // 08:01:05: Omarchy's scale control set eDP-2 from 1.25 to 1 while the
    // app was open with the layout it read before. Apply and Save would send
    // positions worked out for the old scale; now they stop and ask for Reload.
    void changeOutsideTheAppBlocksApplyAndSave()
    {
        SimulatedSession s({edp(0, 0, 1.25), hdmi(2048, 100, 1.0)});
        s.backend.reload();
        s.hyprland.changeOutside("eDP-2", "scale", 1.0);
        s.backend.select(1);
        s.backend.setRotation(0);
        s.backend.setScale(1.25);
        s.backend.apply();
        QCOMPARE(s.backend.statusLevel(), QString("error"));
        QVERIFY2(s.backend.status().contains("changed outside hypr-displays (eDP-2 has scale 1 instead of 1.25)"),
                 qPrintable(s.backend.status()));
        QVERIFY(s.hyprland.evals.isEmpty());
        s.backend.save();
        QCOMPARE(s.backend.statusLevel(), QString("error"));
        QVERIFY(!QFileInfo::exists(s.config));
        s.backend.reload();  // starting again from what Hyprland shows works
        QCOMPARE(s.backend.layoutMonitors()[0].scale, 1.0);
        QVERIFY(s.backend.canUndo() == false);
    }

    void applyWaitsForHyprlandToSettle()
    {
        SimulatedSession s({edp(0, 0, 1.0), hdmi(2560, 260, 1.0)});
        s.backend.reload();
        s.backend.select(0);
        s.backend.setScale(1.25);
        s.hyprland.staleAfterChange = 2;  // the first reads after the change still show the old layout
        s.backend.apply();
        QCOMPARE(s.backend.statusLevel(), QString("info"));
        QCOMPARE(s.backend.status(), QString("Applied to this session (not saved)."));
        QVERIFY(!s.backend.unapplied());
        QCOMPARE(livePositions(s.hyprland), QList<QPoint>({{0, 0}, {2048, 100}}));
        QCOMPARE(s.hyprland.evals.size(), 1);  // nothing put back
    }

    void saveReportsALayoutHyprlandDidNotLoad()
    {
        SimulatedSession s({edp(0, 0, 1.0), hdmi(2560, 368, 1.25)});
        s.backend.reload();
        s.backend.select(0);
        s.backend.setScale(1.25);
        s.hyprland.ignored << "eDP-2";
        s.backend.save();
        QCOMPARE(s.backend.statusLevel(), QString("error"));
        QVERIFY2(s.backend.status().contains("Hyprland shows a different layout (eDP-2 has scale 1 instead of 1.25)"),
                 qPrintable(s.backend.status()));
        QVERIFY(!s.backend.unsaved());   // the file holds the layout
        QVERIFY(s.backend.unapplied());  // the session does not
    }

    void applyAndSaveThatWorkUpdateTheFlags()
    {
        SimulatedSession s({edp(0, 0, 1.0), hdmi(2560, 260, 1.0)});
        s.backend.reload();
        s.backend.select(0);
        s.backend.setScale(1.25);
        s.backend.apply();
        QCOMPARE(s.backend.statusLevel(), QString("info"));
        QVERIFY(!s.backend.unapplied() && s.backend.unsaved());
        s.backend.save();
        QCOMPARE(s.backend.statusLevel(), QString("info"));
        QVERIFY(!s.backend.unapplied() && !s.backend.unsaved());
        // The next Apply starts from what the app applied: no false "changed outside".
        s.backend.setRotation(1);
        s.backend.apply();
        QCOMPARE(s.backend.statusLevel(), QString("info"));
    }

    // ---------- scales Hyprland accepts (mission 26) ----------
    void scaleListOffersOnlyWhatHyprlandAccepts()
    {
        SimulatedSession s({edp(0, 0, 1.25), hdmi(2048, 100, 1.0)});
        s.backend.reload();
        QVariantList scales = s.backend.monitors().value(0).toMap().value("scales").toList();
        QVERIFY(!scales.contains(1.5));
        QVERIFY(scales.contains(1.6));
        scales = s.backend.monitors().value(1).toMap().value("scales").toList();
        QVERIFY(scales.contains(1.5));  // fine on 1920x1080
    }

    // The Maker asked for 1.5 on eDP-2 (2560x1600); Hyprland used 1.6 and the
    // check from mission 25 put the old layout back. Now the app uses the
    // scale Hyprland will use, and places the other screen for it.
    void scaleHyprlandWouldRoundIsUsedAndApplies()
    {
        SimulatedSession s({edp(0, 0, 1.0), hdmi(2560, 260, 1.0)});
        s.backend.reload();
        s.backend.select(0);
        s.backend.setScale(1.5);
        QCOMPARE(s.backend.layoutMonitors()[0].scale, 1.6);
        // 2560x1600 / 1.6 = 1600x1000; HDMI-A-1 (1080 high) stays centered on it,
        // the same positions the 0.2.0 app gives for scale 1.6.
        QCOMPARE(positions(s.backend), QList<QPoint>({{0, 40}, {1600, 0}}));
        s.backend.apply();
        QCOMPARE(s.backend.statusLevel(), QString("info"));
        QCOMPARE(s.backend.status(), QString("Applied to this session (not saved)."));
        QVERIFY(layout::layoutProblems(s.hyprland.layout()).errors.isEmpty());
    }

    void newResolutionRecalculatesTheScaleAndItsChoices()
    {
        SimulatedSession s({edp(0, 0, 1.0), hdmi(2560, 0, 1.5)});
        s.backend.reload();
        s.backend.select(1);
        s.backend.setMode(2);  // 1280x720, where 1.5 gives 853.33 pixels
        const auto &hdmiNow = s.backend.layoutMonitors()[1];
        QCOMPARE(hdmiNow.mode, (layout::Mode{1280, 720, 60.0}));
        QCOMPARE(hdmiNow.scale, 1.6);  // the nearest scale Hyprland takes: 800x450
        QCOMPARE(hdmiNow.size(), (layout::Size{800, 450}));
        const QVariantList scales = s.backend.monitors().value(1).toMap().value("scales").toList();
        QVERIFY(!scales.contains(1.5));
        QCOMPARE(scales.value(s.backend.monitors().value(1).toMap().value("scale").toInt()).toDouble(), 1.6);
        QVERIFY(layout::touches(s.backend.layoutMonitors()[0], hdmiNow));
        s.backend.apply();
        QCOMPARE(s.backend.statusLevel(), QString("info"));
    }

    // ---------- turning off a monitor in the middle (plan, step 15) ----------
    void disablingTheMiddleMonitorAndUndo()
    {
        FakeSession s;
        s.setMonitors({monitor("DP-1", 0, 0), monitor("DP-2", 1920, 0), monitor("DP-3", 3840, 0)});
        s.backend->reload();
        s.backend->select(1);
        s.backend->setEnabled(false);
        QCOMPARE(positions(*s.backend), QList<QPoint>({{0, 0}, {1920, 0}, {1920, 0}}));
        QVERIFY(!s.backend->layoutMonitors()[1].enabled);
        QCOMPARE(s.backend->statusLevel(), QString("info"));  // nothing left alone
        s.backend->undo();
        QVERIFY(s.backend->layoutMonitors()[1].enabled);
        QCOMPARE(positions(*s.backend), QList<QPoint>({{0, 0}, {1920, 0}, {3840, 0}}));
    }

    // ---------- N5 ----------
    void unsafeMonitorNamesAreRefused()  // N5
    {
        FakeSession s;
        s.setMonitors({monitor("DP-1", 0, 0), monitor("DP-2\" }) os.execute(\"x\") --", 1920, 0)});
        s.backend->reload();
        s.backend->apply();
        VERIFY_ERROR(s, "is not a plain monitor name");
        s.backend->save();
        VERIFY_ERROR(s, "is not a plain monitor name");
        QVERIFY(s.evals().isEmpty());
        QVERIFY(!QFileInfo::exists(s.config));
    }

    // ---------- N4: every failure is an error with a message ----------
    void notInsideHyprland()  // N4
    {
        FakeSession s;
        qunsetenv("HYPRLAND_INSTANCE_SIGNATURE");
        s.backend->reload();
        QVERIFY(!s.backend->ready());
        VERIFY_ERROR(s, "not running inside Hyprland");
    }

    void hyprctlMissing()  // N4
    {
        FakeSession s;
        QFile::remove(s.hyprctl);
        s.backend->reload();
        QVERIFY(!s.backend->ready());
        VERIFY_ERROR(s, "Could not run " + s.hyprctl);
    }

    void hyprctlFails()  // N4
    {
        FakeSession s;
        s.set("monitors.fail", "Couldn't connect to the Hyprland socket");
        s.backend->reload();
        QVERIFY(!s.backend->ready());
        VERIFY_ERROR(s, "Couldn't connect to the Hyprland socket");
    }

    void noMonitors()  // N4
    {
        FakeSession s;
        s.set("monitors.out", "[]");
        s.backend->reload();
        QVERIFY(!s.backend->ready());
        VERIFY_ERROR(s, "Hyprland reports no monitors.");
    }

    void workspaceManagerCannotBeDetected()  // N4
    {
        FakeSession s;
        s.set("omarchy", "broken");
        s.backend->reload();
        QVERIFY(!s.backend->ready());
        VERIFY_ERROR(s, "Could not detect the workspace manager: unknown request");
    }

    void failedLoadLeavesNothingToApply()  // N4
    {
        FakeSession s;
        s.set("monitors.out", "[]");
        s.backend->reload();
        s.backend->apply();
        s.backend->save();
        QVERIFY(s.evals().isEmpty());
        QVERIFY(!QFileInfo::exists(s.config));
        QCOMPARE(s.backend->statusLevel(), QString("error"));
    }

    void applyFails()  // N4
    {
        FakeSession s;
        s.backend->reload();
        s.set("eval.fail", "eval error: attempt to call a nil value");
        s.backend->apply();
        VERIFY_ERROR(s, "Could not apply: hyprctl eval failed: eval error: attempt to call a nil value");
    }

    void workspaceMovesFail()  // N4
    {
        FakeSession s;
        s.backend->reload();
        s.set("workspaces.fail", "socket closed");
        s.backend->apply();
        VERIFY_ERROR(s, "Could not move the open workspaces: hyprctl workspaces failed: socket closed");
    }

    void configNotReadable()  // N4
    {
        if (!permissionsAreEnforced())
            QSKIP("running as root: permissions are not enforced");
        FakeSession s;
        FakeSession::write(s.config, "-- mine\n");
        QFile::setPermissions(s.config, QFile::WriteOwner);
        s.backend->reload();
        s.backend->save();
        VERIFY_ERROR(s, "Could not read " + s.config);
        QVERIFY(!s.calls().contains("reload"));
    }

    void backupFails()  // N4, N1
    {
        if (!permissionsAreEnforced())
            QSKIP("running as root: permissions are not enforced");
        FakeSession s;
        FakeSession::write(s.config, "-- mine\n");
        const QString folder = s.dir.filePath("hypr");
        QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner);
        s.backend->reload();
        s.backend->save();
        QFile::setPermissions(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        VERIFY_ERROR(s, "Could not make a backup of " + s.config);
        QCOMPARE(fileContents(s.config), QByteArray("-- mine\n"));
        QVERIFY(!s.calls().contains("reload"));
    }

    void reloadFails()  // N4
    {
        FakeSession s;
        s.set("reload.fail", "Couldn't connect to the Hyprland socket");
        s.backend->reload();
        s.backend->save();
        VERIFY_ERROR(s, "Saved to " + s.config + ", but Hyprland could not reload it: hyprctl reload failed: "
                        "Couldn't connect to the Hyprland socket");
        QVERIFY(QFileInfo::exists(s.config));
    }

private:
    QByteArray m_signature;
    bool m_hadSignature = false;
};

int runBackendTests(int argc, char *argv[])
{
    BackendTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "backend_tests.moc"
