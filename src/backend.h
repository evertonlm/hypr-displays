#pragma once

// The app's state and actions, handed to QML as `backend`. It keeps the
// monitors and the workspace map, runs the layout rules from layout.*, talks to
// Hyprland only through Hyprland and to monitors.lua only through ConfigFile,
// and reports every result in `status`, at the level in `statusLevel` (info,
// warning or error). Ported from the handlers in hypr-displays:58-345.

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <optional>

#include "layout.h"
#include "luaconfig.h"

class ConfigFile;
class Hyprland;

class Backend : public QObject {
    Q_OBJECT
    // One map per monitor, in the order of `monitors`: name, desc, x, y, width
    // and height (logical), enabled, modes (width, height, refresh), mode (index), scales,
    // scale (index), rotation (0..3), workspaces (numbers on it).
    Q_PROPERTY(QVariantList monitors READ monitors NOTIFY changed)
    Q_PROPERTY(int selected READ selected NOTIFY changed)
    // One map per workspace 1..10: number, monitor. Empty when Omarchy manages them.
    Q_PROPERTY(QVariantList workspaces READ workspaces NOTIFY changed)
    Q_PROPERTY(bool workspacesManagedByOmarchy READ workspacesManagedByOmarchy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString statusLevel READ statusLevel NOTIFY changed)
    // True once the monitors were read; false while loading or after a failed load.
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    // What the window shows: loading, ready, noHyprland, noMonitors or error.
    Q_PROPERTY(QString loadState READ loadState NOTIFY changed)

public:
    // Snapping distance on the canvas, in screen pixels (hypr-displays:24).
    static constexpr double SNAP_PIXELS = 14;

    Backend(Hyprland &hyprland, ConfigFile &config, QObject *parent = nullptr);

    QVariantList monitors() const;
    int selected() const { return m_selected; }
    QVariantList workspaces() const;
    bool workspacesManagedByOmarchy() const { return m_ready && !m_workspaces.has_value(); }
    QString status() const { return m_status; }
    QString statusLevel() const { return m_statusLevel; }
    bool ready() const { return m_ready; }
    QString loadState() const { return m_loadState; }

    // The plain state, for tests and for the canvas code.
    const QList<layout::Monitor> &layoutMonitors() const { return m_monitors; }
    const std::optional<luaconfig::WorkspaceMap> &workspaceMap() const { return m_workspaces; }

    Q_INVOKABLE void reload();
    Q_INVOKABLE void select(int index);
    Q_INVOKABLE void setEnabled(bool on);
    Q_INVOKABLE void setMode(int modeIndex);
    Q_INVOKABLE void setScale(double scale);
    Q_INVOKABLE void setRotation(int rotation);
    Q_INVOKABLE void setWorkspaceMonitor(int workspace, const QString &monitor);
    // A drag of monitors[index]: dragTo takes the pointer movement since
    // beginDrag in screen pixels and the canvas scale, frozen for the drag.
    Q_INVOKABLE void beginDrag(int index);
    Q_INVOKABLE void dragTo(double dx, double dy, double viewScale);
    Q_INVOKABLE void endDrag();
    Q_INVOKABLE QVariantMap fitView(double width, double height) const;
    Q_INVOKABLE void apply();
    Q_INVOKABLE void save();

signals:
    void changed();

private:
    bool check();
    bool namesAreSafe();
    void setStatus(const QString &text, const QString &level);
    void keepWorkspacesOnEnabledMonitors();
    QString moveWorkspaces();

    Hyprland &m_hyprland;
    ConfigFile &m_config;
    QList<layout::Monitor> m_monitors;
    std::optional<luaconfig::WorkspaceMap> m_workspaces;
    int m_selected = -1;
    QString m_status;
    QString m_statusLevel = "info";
    bool m_ready = false;
    QString m_loadState = "loading";
    int m_dragIndex = -1;
    double m_dragX = 0, m_dragY = 0;
};
