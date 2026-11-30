#include "configfile.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <algorithm>

#include "luaconfig.h"

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("ConfigFile", text);
}

const QString BACKUP_MARK = QStringLiteral(".hypr-displays.bak.");

// One of the app's own backups: <name>.hypr-displays.bak.<unix time>, with a
// ".<n>" when two saves happen in the same second.
struct Backup {
    QString path;
    qint64 time;
    int sequence;
};

QList<Backup> appBackups(const QString &folder, const QString &fileName)
{
    const QRegularExpression pattern("\\A" + QRegularExpression::escape(fileName + BACKUP_MARK)
                                     + R"((\d{1,18})(?:\.(\d{1,9}))?\z)");
    QList<Backup> backups;
    for (const QFileInfo &info : QDir(folder).entryInfoList(QDir::Files | QDir::Hidden | QDir::System)) {
        const auto match = pattern.match(info.fileName());
        if (match.hasMatch() && !info.isSymLink())
            backups.append({info.filePath(), match.captured(1).toLongLong(), match.captured(2).toInt()});
    }
    return backups;
}

}  // namespace

ConfigFile::ConfigFile(const QString &path) : m_path(path) {}

QString ConfigFile::defaultPath()
{
    // Like Python's os.path.expanduser for "~" and "~/...".
    const QString configured = qEnvironmentVariable("HYPR_DISPLAYS_CONFIG");
    if (configured.isEmpty())
        return QDir::homePath() + "/.config/hypr/monitors.lua";
    if (configured == "~" || configured.startsWith("~/"))
        return QDir::homePath() + configured.mid(1);
    return configured;
}

Answer<QString> ConfigFile::read() const
{
    if (!QFileInfo::exists(m_path))
        return {QString(), {}};
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly))
        return {std::nullopt, tr("Could not read %1: %2").arg(m_path, file.errorString())};
    return {QString::fromUtf8(file.readAll()), {}};
}

Answer<SaveReport> ConfigFile::save(const QString &block, qint64 now) const
{
    const Answer<QString> old = read();
    if (!old)
        return {std::nullopt, old.error};
    QString error;
    const auto text = luaconfig::replaceBlock(*old.value, block, &error);
    if (!text)
        return {std::nullopt, error};

    // Backups go beside the path the user knows, even when it is a symlink,
    // and hold a plain copy of the content (QFile::copy follows the link).
    const QFileInfo info(m_path);
    const QString folder = info.absolutePath(), fileName = info.fileName();
    SaveReport report;
    if (info.exists()) {
        const QString base = folder + "/" + fileName + BACKUP_MARK + QString::number(now);
        QString backup = base;
        for (int n = 1; QFileInfo::exists(backup) || QFileInfo(backup).isSymLink(); ++n)
            backup = base + "." + QString::number(n);  // QFile::copy never overwrites
        QFile source(m_path);
        if (!source.copy(backup))
            return {std::nullopt, tr("Could not make a backup of %1 (%2). Nothing was saved.")
                                      .arg(m_path, source.errorString())};
        report.backup = backup;
    }

    // QSaveFile writes a temporary file beside the real target and renames it
    // over the target, so a crash never leaves half a file. Through a symlink
    // it writes the link's target and the link stays a link (checked in
    // configfile_tests.cpp, since its documentation does not say).
    QSaveFile file(m_path);
    const QByteArray bytes = text->toUtf8();
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        const QString reason = file.errorString();
        file.cancelWriting();
        // The backup is a copy of a file that did not change; do not leave it behind.
        if (!report.backup.isEmpty())
            QFile::remove(report.backup);
        return {std::nullopt, tr("Could not write %1: %2").arg(m_path, reason)};
    }

    // Keep the newest backups of the app only; never anything else.
    QList<Backup> backups = appBackups(folder, fileName);
    std::sort(backups.begin(), backups.end(), [](const Backup &a, const Backup &b) {
        return a.time != b.time ? a.time > b.time : a.sequence > b.sequence;
    });
    for (qsizetype i = KEEP_BACKUPS; i < backups.size(); ++i) {
        if (QFile::remove(backups[i].path))
            report.removedBackups.append(backups[i].path);
        else
            report.warning = tr("Saved, but could not remove the old backup %1.").arg(backups[i].path);
    }
    return {report, {}};
}
