#pragma once

// The only code that reads and writes monitors.lua. Save first copies the file
// to `<name>.hypr-displays.bak.<unix time>` (nothing is written if that copy
// fails), replaces only the managed block, writes atomically beside the real
// file (a symlinked monitors.lua stays a link), and keeps only the newest
// backups. The app's own name in the backups means it never deletes a backup
// made by hand or by another program.

#include <QString>
#include <QStringList>

#include "answer.h"

struct SaveReport {
    QString backup;               // empty when there was no file to back up
    QStringList removedBackups;   // older backups of the app, pruned
    QString warning;              // a backup that could not be pruned; the save itself worked
};

class ConfigFile {
public:
    static constexpr int KEEP_BACKUPS = 5;

    explicit ConfigFile(const QString &path);

    // $HYPR_DISPLAYS_CONFIG (a leading ~ is the home folder), or
    // ~/.config/hypr/monitors.lua.
    static QString defaultPath();

    QString path() const { return m_path; }
    // The text of the file; empty when it does not exist yet.
    Answer<QString> read() const;
    // Puts `block` in the file. `now` is the unix time used in the backup name.
    Answer<SaveReport> save(const QString &block, qint64 now) const;

private:
    QString m_path;
};
