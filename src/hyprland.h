#pragma once

// The only code that runs hyprctl. Every call is synchronous, gives up after a
// timeout (2 s by default) so a stuck Hyprland cannot freeze the window, and
// returns either a value or a clear error text: nothing is thrown and no
// failure is hidden. Tests pass the path of a fake hyprctl.

#include <QByteArray>
#include <QJsonArray>
#include <QString>
#include <QStringList>
#include <optional>

#include "answer.h"

class Hyprland {
public:
    // An empty `hyprctl` means the one in PATH.
    explicit Hyprland(const QString &hyprctl = {}, int timeoutMs = 2000);
    // Virtual so the Backend tests can use a simulated compositor.
    virtual ~Hyprland() = default;

    // False outside a Hyprland session (HYPRLAND_INSTANCE_SIGNATURE not set).
    static bool sessionRunning();

    virtual Answer<QJsonArray> monitors() const;        // hyprctl monitors all -j
    virtual Answer<QJsonArray> workspaces() const;      // hyprctl workspaces -j
    virtual Answer<QJsonArray> workspaceRules() const;  // hyprctl workspacerules -j
    virtual Answer<QString> eval(const QString &code) const;  // hyprctl eval <code>; the value is its output
    virtual Answer<QString> reload() const;                   // hyprctl reload
    // hyprctl configerrors, trimmed; an empty value means no errors.
    virtual Answer<QString> configErrors() const;
    // True when Omarchy's per-monitor workspace manager is active.
    virtual Answer<bool> omarchyManagesWorkspaces() const;

private:
    struct Run {
        QString error;  // set when hyprctl could not run or did not finish
        int exitCode = 0;
        QString output;  // stdout + stderr, like Python's result.stdout + result.stderr
        QByteArray stdOut;
    };
    Run run(const QStringList &arguments) const;
    Answer<QJsonArray> json(const QStringList &arguments) const;
    Answer<QString> text(const QStringList &arguments) const;

    QString m_hyprctl;
    int m_timeoutMs;
};
