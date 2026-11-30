// ConfigFile reads and writes monitors.lua. Every test works in a QTemporaryDir;
// the real ~/.config/hypr is never touched.

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>
#include <unistd.h>

#include "configfile.h"
#include "luaconfig.h"

namespace {

const QString BLOCK = luaconfig::makeBlock({"hl.monitor({ output = \"DP-1\", mode = \"1920x1080@60\", position = \"0x0\", scale = 1 })"});
const QString USER_TEXT = "-- my monitors\nhl.env(\"GDK_SCALE\", \"1\")\n";

void write(const QString &path, const QByteArray &contents)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(contents), contents.size());
}

QByteArray contents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("<missing>");
}

QStringList entries(const QString &dir)
{
    return QDir(dir).entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDir::Name);
}

// Root ignores file permissions (the CI container runs as root).
bool permissionsAreEnforced() { return geteuid() != 0; }

}  // namespace

class ConfigFileTests : public QObject {
    Q_OBJECT

private slots:
    void defaultPathFollowsHyprDisplaysConfig()  // B17
    {
        const QByteArray saved = qgetenv("HYPR_DISPLAYS_CONFIG");
        const bool wasSet = qEnvironmentVariableIsSet("HYPR_DISPLAYS_CONFIG");
        qunsetenv("HYPR_DISPLAYS_CONFIG");
        const QString standard = ConfigFile::defaultPath();
        qputenv("HYPR_DISPLAYS_CONFIG", "/tmp/somewhere/displays.lua");
        const QString absolute = ConfigFile::defaultPath();
        qputenv("HYPR_DISPLAYS_CONFIG", "~/.config/hypr/displays.lua");
        const QString tilde = ConfigFile::defaultPath();
        if (wasSet)
            qputenv("HYPR_DISPLAYS_CONFIG", saved);
        else
            qunsetenv("HYPR_DISPLAYS_CONFIG");
        QCOMPARE(standard, QDir::homePath() + "/.config/hypr/monitors.lua");
        QCOMPARE(absolute, QString("/tmp/somewhere/displays.lua"));
        QCOMPARE(tilde, QDir::homePath() + "/.config/hypr/displays.lua");
    }

    void readsTheFile()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("monitors.lua");
        write(path, USER_TEXT.toUtf8());
        const auto text = ConfigFile(path).read();
        QVERIFY2(text, qPrintable(text.error));
        QCOMPARE(*text.value, USER_TEXT);
    }

    void readsAMissingFileAsEmpty()
    {
        QTemporaryDir dir;
        const auto text = ConfigFile(dir.filePath("monitors.lua")).read();
        QVERIFY2(text, qPrintable(text.error));
        QCOMPARE(*text.value, QString());
    }

    void unreadableFileIsAnError()
    {
        if (!permissionsAreEnforced())
            QSKIP("running as root: permissions are not enforced");
        QTemporaryDir dir;
        const QString path = dir.filePath("monitors.lua");
        write(path, "x");
        QFile::setPermissions(path, QFile::WriteOwner);
        const auto text = ConfigFile(path).read();
        QVERIFY(!text);
        QVERIFY2(text.error.startsWith("Could not read " + path + ":"), qPrintable(text.error));
    }

    void backupHasTheOldContent()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("monitors.lua");
        write(path, USER_TEXT.toUtf8());

        const auto report = ConfigFile(path).save(BLOCK, 1700000000);
        QVERIFY2(report, qPrintable(report.error));
        const QString backup = dir.filePath("monitors.lua.hypr-displays.bak.1700000000");
        QCOMPARE(report.value->backup, backup);
        QCOMPARE(contents(backup), USER_TEXT.toUtf8());
        QCOMPARE(contents(path), (*luaconfig::replaceBlock(USER_TEXT, BLOCK)).toUtf8());
        // Atomic write: no temporary file is left beside it.
        QCOMPARE(entries(dir.path()), QStringList({"monitors.lua", "monitors.lua.hypr-displays.bak.1700000000"}));
    }

    void noBackupWhenTheFileDoesNotExistYet()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("monitors.lua");
        const auto report = ConfigFile(path).save(BLOCK, 1700000000);
        QVERIFY2(report, qPrintable(report.error));
        QVERIFY(report.value->backup.isEmpty());
        QCOMPARE(contents(path), (BLOCK + "\n").toUtf8());
        QCOMPARE(entries(dir.path()), QStringList({"monitors.lua"}));
    }

    void beginWithoutEndWritesNothing()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("monitors.lua");
        const QByteArray broken = (luaconfig::BEGIN + "\nhalf a block\n-- my monitors\n").toUtf8();
        write(path, broken);

        const auto report = ConfigFile(path).save(BLOCK, 1700000000);
        QVERIFY(!report);
        QCOMPARE(report.error, QString("Found '%1' without '%2'. Fix the config file by hand first.")
                                   .arg(luaconfig::BEGIN, luaconfig::END));
        QCOMPARE(contents(path), broken);
        QCOMPARE(entries(dir.path()), QStringList({"monitors.lua"}));  // no backup either
    }

    void readOnlyFolderIsAClearErrorAndChangesNothing()
    {
        if (!permissionsAreEnforced())
            QSKIP("running as root: permissions are not enforced");
        QTemporaryDir dir;
        const QString folder = dir.filePath("hypr"), path = folder + "/monitors.lua";
        QDir().mkpath(folder);
        write(path, USER_TEXT.toUtf8());
        QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner);

        const auto report = ConfigFile(path).save(BLOCK, 1700000000);
        const QStringList after = entries(folder);
        QFile::setPermissions(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QVERIFY(!report);
        QVERIFY2(report.error.startsWith("Could not make a backup of " + path), qPrintable(report.error));
        QVERIFY2(report.error.endsWith("Nothing was saved."), qPrintable(report.error));
        QCOMPARE(contents(path), USER_TEXT.toUtf8());
        QCOMPARE(after, QStringList({"monitors.lua"}));
    }

    void readOnlyFolderWithoutTheFileIsAClearError()
    {
        if (!permissionsAreEnforced())
            QSKIP("running as root: permissions are not enforced");
        QTemporaryDir dir;
        const QString folder = dir.filePath("hypr"), path = folder + "/monitors.lua";
        QDir().mkpath(folder);
        QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner);

        const auto report = ConfigFile(path).save(BLOCK, 1700000000);
        const QStringList after = entries(folder);
        QFile::setPermissions(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QVERIFY(!report);
        QVERIFY2(report.error.startsWith("Could not write " + path + ":"), qPrintable(report.error));
        QVERIFY(after.isEmpty());
    }

    void symlinkStaysALinkAndItsTargetGetsTheText()
    {
        QTemporaryDir dir;
        QDir().mkpath(dir.filePath("dotfiles"));
        const QString real = dir.filePath("dotfiles/monitors.lua"), link = dir.filePath("monitors.lua");
        write(real, USER_TEXT.toUtf8());
        QVERIFY(QFile::link(real, link));

        const auto report = ConfigFile(link).save(BLOCK, 1700000000);
        QVERIFY2(report, qPrintable(report.error));
        QVERIFY(QFileInfo(link).isSymLink());
        QCOMPARE(QFileInfo(link).symLinkTarget(), real);
        QCOMPARE(contents(real), (*luaconfig::replaceBlock(USER_TEXT, BLOCK)).toUtf8());
        // The backup sits beside the link, where the user looks, and is a plain copy.
        const QString backup = dir.filePath("monitors.lua.hypr-displays.bak.1700000000");
        QVERIFY(!QFileInfo(backup).isSymLink());
        QCOMPARE(contents(backup), USER_TEXT.toUtf8());
        QCOMPARE(entries(dir.filePath("dotfiles")), QStringList({"monitors.lua"}));
    }

    void keepsOnlyTheFiveNewestBackupsOfTheApp()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("monitors.lua");
        write(path, USER_TEXT.toUtf8());
        // Backups made by hand, by agents or by another program: never touched.
        const QStringList others{"monitors.lua.bak", "monitors.lua.bak.1600000000", "monitors.lua.hypr-displays.bak.old",
                                 "other.lua.hypr-displays.bak.1", "monitors.lua.hypr-displays.bak.1.txt"};
        for (const auto &name : others)
            write(dir.filePath(name), "someone else's\n");

        const ConfigFile file(path);
        QStringList removed;
        for (qint64 now = 1; now <= 6; ++now) {
            const auto report = file.save(BLOCK, now);
            QVERIFY2(report, qPrintable(report.error));
            QVERIFY(report.value->warning.isEmpty());
            removed += report.value->removedBackups;
        }
        QCOMPARE(removed, QStringList({dir.filePath("monitors.lua.hypr-displays.bak.1")}));
        QStringList expected = others;
        expected << "monitors.lua";
        for (int now = 2; now <= 6; ++now)
            expected << QString("monitors.lua.hypr-displays.bak.%1").arg(now);
        expected.sort();
        QCOMPARE(entries(dir.path()), expected);
        for (const auto &name : others)
            QCOMPARE(contents(dir.filePath(name)), QByteArray("someone else's\n"));
    }

    void newestIsByTimeNotByName()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("monitors.lua");
        write(path, USER_TEXT.toUtf8());
        // "9" sorts after "10" as text; the oldest must still be 9.
        for (int now : {9, 10, 11, 12, 13})
            write(dir.filePath(QString("monitors.lua.hypr-displays.bak.%1").arg(now)), "old\n");
        const auto report = ConfigFile(path).save(BLOCK, 14);
        QVERIFY2(report, qPrintable(report.error));
        QCOMPARE(report.value->removedBackups, QStringList({dir.filePath("monitors.lua.hypr-displays.bak.9")}));
    }

    void twoSavesInTheSameSecondKeepBothBackups()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("monitors.lua");
        write(path, USER_TEXT.toUtf8());
        const ConfigFile file(path);
        const auto first = file.save(BLOCK, 1700000000);
        QVERIFY2(first, qPrintable(first.error));
        const QByteArray afterFirst = contents(path);
        const auto second = file.save(BLOCK + "\n-- again", 1700000000);
        QVERIFY2(second, qPrintable(second.error));
        QVERIFY(second.value->backup != first.value->backup);
        QCOMPARE(contents(first.value->backup), USER_TEXT.toUtf8());
        QCOMPARE(contents(second.value->backup), afterFirst);
    }
};

int runConfigFileTests(int argc, char *argv[])
{
    ConfigFileTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "configfile_tests.moc"
