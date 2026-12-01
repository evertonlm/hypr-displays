#pragma once

// The Lua that hypr-displays writes: hl.monitor() and hl.workspace_rule()
// lines, the workspace moves for Apply and Save, and the managed block inside
// monitors.lua. Text in, text out: no QObject, no QML, no processes and no
// files. Ported from hypr_displays_core.py (tag v0.2.0), so the block stays byte for byte
// the same as the 0.2.0 app's.

#include <QJsonArray>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>
#include <optional>

#include "layout.h"

namespace luaconfig {

inline const QString BEGIN = QStringLiteral("-- BEGIN hypr-displays");
inline const QString END = QStringLiteral("-- END hypr-displays");
constexpr int FIRST_WORKSPACE = 1;
constexpr int LAST_WORKSPACE = 10;

// Workspace number (1..10) -> monitor name. No map means Omarchy's
// per-monitor workspace manager owns the workspaces.
using WorkspaceMap = QMap<int, QString>;

// True for a plain connector name (DP-1, eDP-2, HDMI-A-1). Names go into Lua
// code, so anything else is refused before Apply and Save.
bool isSafeName(const QString &name);

QString monitorLua(const layout::Monitor &monitor);
// From workspace rules, then where the workspace is open now, then the first
// enabled monitor. `rules` and `openWorkspaces` are hyprctl's JSON arrays.
WorkspaceMap initialWorkspaceMap(const QList<layout::Monitor> &monitors, const QJsonArray &rules,
                                 const QJsonArray &openWorkspaces);
QStringList luaLines(const QList<layout::Monitor> &monitors, const std::optional<WorkspaceMap> &workspaces);
// Lua dispatches that move open workspaces to their assigned monitor.
QStringList workspaceMoves(const QJsonArray &openWorkspaces, const WorkspaceMap &workspaces);
QString makeBlock(const QStringList &lines);
// `text` with `block` in place of the managed block, or with the block
// appended. A BEGIN without an END gives no text and sets `error`: a broken
// block could eat the user's config below it, so never guess.
std::optional<QString> replaceBlock(const QString &text, const QString &block, QString *error = nullptr);

// The Lua that asks Hyprland whether Omarchy's per-monitor workspace manager
// is loaded; hyprctl eval exits with 0 when it is.
QString omarchyCheckCode();
// Reads the answer of `hyprctl eval omarchyCheckCode()`: true or false, or no
// value and `error` set when the answer is neither (Lua broken, no Hyprland).
std::optional<bool> parseOmarchyCheck(int exitCode, const QString &output, QString *error = nullptr);

}  // namespace luaconfig
