// Hyprland runs hyprctl. These tests only ever run a fake hyprctl, a shell
// script in a temporary folder: the real one is never called and the session
// is never changed.

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include "hyprland.h"

namespace {

// A shell script that logs its arguments, one call per line, then runs `body`.
class FakeHyprctl {
public:
    explicit FakeHyprctl(const QByteArray &body)
    {
        path = dir.filePath("hyprctl");
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            qFatal("cannot write the fake hyprctl");
        file.write("#!/bin/sh\nprintf '%s\\n' \"$*\" >> '" + calls().toUtf8() + "'\n" + body + "\n");
        file.close();
        QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }

    QString calls() const { return dir.filePath("calls.log"); }
    QStringList loggedCalls() const
    {
        QFile file(calls());
        if (!file.open(QIODevice::ReadOnly))
            return {};
        return QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts);
    }

    QTemporaryDir dir;
    QString path;
};

const QByteArray MONITORS = R"([{"name": "eDP-2", "width": 2560}, {"name": "HDMI-A-1", "width": 1920}])";

}  // namespace

class HyprlandTests : public QObject {
    Q_OBJECT

private slots:
    // Every test runs "inside Hyprland" unless it says otherwise.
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

    void readsJsonAnswers()
    {
        FakeHyprctl fake("case \"$1\" in\n"
                         "  monitors) echo '" + MONITORS + "' ;;\n"
                         "  workspaces) echo '[{\"id\": 1, \"monitor\": \"eDP-2\"}]' ;;\n"
                         "  workspacerules) echo '[{\"workspaceString\": \"1\", \"monitor\": \"eDP-2\"}]' ;;\n"
                         "esac");
        const Hyprland hyprland(fake.path);

        const auto monitors = hyprland.monitors();
        QVERIFY2(monitors, qPrintable(monitors.error));
        QCOMPARE(monitors.value->size(), 2);
        QCOMPARE(monitors.value->at(1).toObject().value("name").toString(), QString("HDMI-A-1"));

        const auto workspaces = hyprland.workspaces();
        QVERIFY2(workspaces, qPrintable(workspaces.error));
        QCOMPARE(workspaces.value->at(0).toObject().value("monitor").toString(), QString("eDP-2"));

        const auto rules = hyprland.workspaceRules();
        QVERIFY2(rules, qPrintable(rules.error));
        QCOMPARE(rules.value->at(0).toObject().value("workspaceString").toString(), QString("1"));

        // The same arguments as the Python app.
        QCOMPARE(fake.loggedCalls(), QStringList({"monitors all -j", "workspaces -j", "workspacerules -j"}));
    }

    void evalSendsTheCodeAsOneArgument()
    {
        FakeHyprctl fake("printf 'ok'");
        const Hyprland hyprland(fake.path);
        const QString code = "hl.monitor({ output = \"DP-1\", disabled = true })\nhl.dispatch(x)";
        const auto answer = hyprland.eval(code);
        QVERIFY2(answer, qPrintable(answer.error));
        QCOMPARE(*answer.value, QString("ok"));
        QCOMPARE(fake.loggedCalls(), QStringList({"eval hl.monitor({ output = \"DP-1\", disabled = true })", "hl.dispatch(x)"}));
    }

    void evalFailureGivesHyprctlsMessage()
    {
        FakeHyprctl fake("echo 'eval error: [string]:1: attempt to call a nil value' >&2\nexit 1");
        const auto answer = Hyprland(fake.path).eval("broken(");
        QVERIFY(!answer);
        QCOMPARE(answer.error, QString("hyprctl eval failed: eval error: [string]:1: attempt to call a nil value"));
    }

    void reloadAndConfigErrors()
    {
        FakeHyprctl fake("case \"$1\" in\n"
                         "  reload) echo ok ;;\n"
                         "  configerrors) printf '\\n  Config error in file monitors.lua at line 3  \\n\\n' ;;\n"
                         "esac");
        const Hyprland hyprland(fake.path);
        const auto reload = hyprland.reload();
        QVERIFY2(reload, qPrintable(reload.error));
        const auto errors = hyprland.configErrors();
        QVERIFY2(errors, qPrintable(errors.error));
        QCOMPARE(*errors.value, QString("Config error in file monitors.lua at line 3"));
        QCOMPARE(fake.loggedCalls(), QStringList({"reload", "configerrors"}));
    }

    void reloadFailureIsReported()
    {
        FakeHyprctl fake("echo 'Couldn'\\''t connect to /run/hypr/socket' >&2\nexit 3");
        const auto reload = Hyprland(fake.path).reload();
        QVERIFY(!reload);
        QCOMPARE(reload.error, QString("hyprctl reload failed: Couldn't connect to /run/hypr/socket"));
    }

    void failureWithoutOutputGivesTheExitCode()
    {
        FakeHyprctl fake("exit 7");
        const auto monitors = Hyprland(fake.path).monitors();
        QVERIFY(!monitors);
        QCOMPARE(monitors.error, QString("hyprctl monitors failed with exit code 7."));
    }

    void omarchyManagesWorkspaces()
    {
        FakeHyprctl fake("exit 0");
        const auto answer = Hyprland(fake.path).omarchyManagesWorkspaces();
        QVERIFY2(answer, qPrintable(answer.error));
        QCOMPARE(*answer.value, true);
        QCOMPARE(fake.loggedCalls().value(0).left(5), QString("eval "));
    }

    void omarchyAbsent()
    {
        FakeHyprctl fake("echo 'eval error: [string]:1: hypr-displays: Omarchy workspace manager absent'\nexit 1");
        const auto answer = Hyprland(fake.path).omarchyManagesWorkspaces();
        QVERIFY2(answer, qPrintable(answer.error));
        QCOMPARE(*answer.value, false);
    }

    void unexpectedAnswer()
    {
        FakeHyprctl fake("echo 'unknown request' >&2\nexit 1");
        const auto answer = Hyprland(fake.path).omarchyManagesWorkspaces();
        QVERIFY(!answer);
        QCOMPARE(answer.error, QString("Could not detect the workspace manager: unknown request"));
    }

    void answerThatIsNotJson()
    {
        FakeHyprctl fake("echo 'ok'");
        const auto monitors = Hyprland(fake.path).monitors();
        QVERIFY(!monitors);
        QVERIFY2(monitors.error.startsWith("hyprctl monitors did not answer with a JSON list:"), qPrintable(monitors.error));
    }

    void jsonThatIsNotAList()
    {
        FakeHyprctl fake("echo '{\"name\": \"eDP-2\"}'");
        const auto monitors = Hyprland(fake.path).monitors();
        QVERIFY(!monitors);
        QVERIFY2(monitors.error.startsWith("hyprctl monitors did not answer with a JSON list:"), qPrintable(monitors.error));
    }

    void missingTool()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("no-such-hyprctl");
        const auto monitors = Hyprland(path).monitors();
        QVERIFY(!monitors);
        QVERIFY2(monitors.error.startsWith("Could not run " + path + ":"), qPrintable(monitors.error));
    }

    void missingFromPath()
    {
        QTemporaryDir dir;  // an empty PATH: no hyprctl to find
        const QByteArray path = qgetenv("PATH");
        qputenv("PATH", dir.path().toUtf8());
        const auto monitors = Hyprland().monitors();
        qputenv("PATH", path);
        QVERIFY(!monitors);
        QCOMPARE(monitors.error, QString("hyprctl was not found. Is Hyprland installed?"));
    }

    void timeout()
    {
        // exec, so the kill reaches the sleep itself and no child is left behind.
        FakeHyprctl fake("exec sleep 30");
        QElapsedTimer timer;
        timer.start();
        const auto monitors = Hyprland(fake.path, 300).monitors();
        QVERIFY(!monitors);
        QCOMPARE(monitors.error, QString("hyprctl monitors did not answer within 0.3 seconds."));
        QVERIFY2(timer.elapsed() < 5000, qPrintable(QString::number(timer.elapsed())));
    }

    void defaultTimeoutIsTwoSeconds()
    {
        FakeHyprctl fake("exec sleep 30");
        const auto monitors = Hyprland(fake.path).monitors();
        QCOMPARE(monitors.error, QString("hyprctl monitors did not answer within 2 seconds."));
    }

    void notInsideHyprland()
    {
        qunsetenv("HYPRLAND_INSTANCE_SIGNATURE");
        FakeHyprctl fake("echo '[]'");
        const Hyprland hyprland(fake.path);
        for (const auto &error : {hyprland.monitors().error, hyprland.eval("x").error, hyprland.reload().error,
                                  hyprland.omarchyManagesWorkspaces().error}) {
            QCOMPARE(error, QString("hypr-displays is not running inside Hyprland "
                                    "(HYPRLAND_INSTANCE_SIGNATURE is not set)."));
        }
        QVERIFY(fake.loggedCalls().isEmpty());  // hyprctl was never started
    }

private:
    QByteArray m_signature;
    bool m_hadSignature = false;
};

int runHyprlandTests(int argc, char *argv[])
{
    HyprlandTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "hyprland_tests.moc"
