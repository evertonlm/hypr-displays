#include "backend.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QThread>
#include <algorithm>

#include "configfile.h"
#include "hyprland.h"

using layout::Monitor;

Backend::Backend(Hyprland &hyprland, ConfigFile &config, QObject *parent)
    : QObject(parent), m_hyprland(hyprland), m_config(config) {}

QVariantList Backend::monitors() const
{
    QVariantList list;
    for (const Monitor &m : m_monitors) {
        QVariantList modes;
        for (const auto &mode : m.modes)
            modes << QVariantMap{{"width", mode.width}, {"height", mode.height}, {"refresh", mode.refresh}};
        QVariantList scales;
        const QList<double> choices = layout::scaleChoices(m.scale, m.mode.width, m.mode.height);
        for (double s : choices)
            scales << s;
        QVariantList workspaces;
        if (m_workspaces)
            for (auto it = m_workspaces->cbegin(); it != m_workspaces->cend(); ++it)
                if (it.value() == m.name)
                    workspaces << it.key();
        const layout::Size size = m.size();
        list << QVariantMap{
            {"name", m.name}, {"desc", m.desc}, {"x", m.x}, {"y", m.y}, {"width", size.width}, {"height", size.height},
            {"enabled", m.enabled}, {"modes", modes}, {"mode", std::max<qsizetype>(0, m.modes.indexOf(m.mode))},
            {"scales", scales}, {"scale", choices.indexOf(layout::roundTo(m.scale, 6))}, {"rotation", m.transform},
            {"workspaces", workspaces},
        };
    }
    return list;
}

QVariantList Backend::workspaces() const
{
    QVariantList list;
    if (m_workspaces)
        for (auto it = m_workspaces->cbegin(); it != m_workspaces->cend(); ++it)
            list << QVariantMap{{"number", it.key()}, {"monitor", it.value()}};
    return list;
}

void Backend::setStatus(const QString &text, const QString &level)
{
    m_status = text;
    m_statusLevel = level;
    emit changed();
}

// Overlaps are errors (they block Apply and Save), screens that touch no
// other are warnings (hypr-displays:151-157).
bool Backend::check()
{
    const layout::Problems problems = layout::layoutProblems(m_monitors);
    if (problems.errors.isEmpty() && problems.warnings.isEmpty())
        setStatus(tr("Drag the displays to match your desk. Edges snap together."), "info");
    else
        setStatus((problems.errors + problems.warnings).join("; "), problems.errors.isEmpty() ? "warning" : "error");
    return problems.errors.isEmpty();
}

// Names go into Lua code, so only plain connector names may be written (N5).
bool Backend::namesAreSafe()
{
    for (const Monitor &m : m_monitors) {
        if (!luaconfig::isSafeName(m.name)) {
            setStatus(tr("\"%1\" is not a plain monitor name, so it is not written into the Lua config.").arg(m.name),
                      "error");
            return false;
        }
    }
    return true;
}

// A workspace on a monitor that is off goes to the first enabled one (hypr-displays:175-189).
void Backend::keepWorkspacesOnEnabledMonitors()
{
    if (!m_workspaces)
        return;
    QStringList names;
    for (const Monitor &m : m_monitors)
        if (m.enabled)
            names << m.name;
    if (names.isEmpty())
        return;
    for (auto it = m_workspaces->begin(); it != m_workspaces->end(); ++it)
        if (!names.contains(it.value()))
            it.value() = names.first();
}

void Backend::reload()
{
    m_ready = false;
    m_monitors.clear();
    m_workspaces.reset();
    m_selected = -1;
    m_dragIndex = -1;
    m_dragStart.reset();
    m_undo.clear();
    m_redo.clear();
    m_applied.reset();
    m_saved.reset();

    const auto monitors = m_hyprland.monitors();
    if (!monitors) {
        m_loadState = Hyprland::sessionRunning() ? "error" : "noHyprland";
        setStatus(monitors.error, "error");
        return;
    }
    for (const auto &value : *monitors.value)
        m_monitors.append(Monitor::fromJson(value.toObject()));
    std::stable_sort(m_monitors.begin(), m_monitors.end(), [](const Monitor &a, const Monitor &b) {
        return a.y != b.y ? a.y < b.y : a.x < b.x;
    });
    if (m_monitors.isEmpty()) {
        m_loadState = "noMonitors";
        setStatus(tr("Hyprland reports no monitors."), "error");
        return;
    }

    const auto omarchy = m_hyprland.omarchyManagesWorkspaces();
    if (!omarchy) {
        m_loadState = "error";
        m_monitors.clear();
        setStatus(omarchy.error, "error");
        return;
    }
    if (!*omarchy.value) {
        // Like the Python app, missing workspace rules are not an error.
        const auto rules = m_hyprland.workspaceRules();
        const auto open = m_hyprland.workspaces();
        if (!open) {
            m_loadState = "error";
            m_monitors.clear();
            setStatus(open.error, "error");
            return;
        }
        m_workspaces = luaconfig::initialWorkspaceMap(m_monitors, rules ? *rules.value : QJsonArray(), *open.value);
        keepWorkspacesOnEnabledMonitors();
    }

    m_selected = 0;
    for (int i = 0; i < m_monitors.size(); ++i) {
        if (m_monitors[i].enabled) {
            m_selected = i;
            break;
        }
    }
    m_ready = true;
    m_loadState = "ready";
    // What Hyprland runs now is both the applied and, as far as the app knows, the saved layout.
    m_applied = m_saved = snapshot();
    check();
}

void Backend::select(int index)
{
    if (!m_ready || index < 0 || index >= m_monitors.size())
        return;
    m_selected = index;
    emit changed();
}

void Backend::setEnabled(bool on)
{
    if (!m_ready)
        return;
    const Snapshot before = snapshot();
    if (!layout::enable(m_monitors, m_selected, on)) {
        setStatus(tr("At least one display must stay enabled."), "error");
        return;
    }
    keepWorkspacesOnEnabledMonitors();
    record(before);
    check();
}

void Backend::setMode(int modeIndex)
{
    if (!m_ready || modeIndex < 0 || modeIndex >= m_monitors[m_selected].modes.size())
        return;
    const Snapshot before = snapshot();
    // A scale that fit the old resolution may not fit the new one: use the
    // one Hyprland will pick, so the screens around are placed for it.
    const layout::Mode mode = m_monitors[m_selected].modes[modeIndex];
    const double scale = layout::roundTo(layout::validScale(m_monitors[m_selected].scale, mode.width, mode.height), 6);
    layout::resize(m_monitors, m_selected,
                   layout::Change{mode, scale != m_monitors[m_selected].scale ? std::optional<double>(scale) : std::nullopt,
                                  std::nullopt});
    record(before);
    check();
}

void Backend::setScale(double scale)
{
    if (!m_ready || !(scale > 0))
        return;
    const Snapshot before = snapshot();
    // The scale Hyprland will use for this mode (1.5 becomes 1.6 on 2560x1600).
    const layout::Mode &mode = m_monitors[m_selected].mode;
    const double valid = layout::roundTo(layout::validScale(scale, mode.width, mode.height), 6);
    layout::resize(m_monitors, m_selected, layout::Change{std::nullopt, valid, std::nullopt});
    record(before);
    check();
}

void Backend::setRotation(int rotation)
{
    if (!m_ready || rotation < 0 || rotation > 3)
        return;
    const Snapshot before = snapshot();
    layout::resize(m_monitors, m_selected, layout::Change{std::nullopt, std::nullopt, rotation});
    record(before);
    check();
}

void Backend::setWorkspaceMonitor(int workspace, const QString &monitor)
{
    if (!m_ready || !m_workspaces || workspace < luaconfig::FIRST_WORKSPACE || workspace > luaconfig::LAST_WORKSPACE)
        return;
    const bool enabled = std::any_of(m_monitors.cbegin(), m_monitors.cend(),
                                     [&](const Monitor &m) { return m.enabled && m.name == monitor; });
    if (!enabled)
        return;
    const Snapshot before = snapshot();
    (*m_workspaces)[workspace] = monitor;
    record(before);
    emit changed();
}

void Backend::beginDrag(int index)
{
    if (!m_ready || index < 0 || index >= m_monitors.size() || !m_monitors[index].enabled)
        return;
    m_dragStart = snapshot();  // the whole drag is one step
    m_selected = m_dragIndex = index;
    m_dragX = m_monitors[index].x;
    m_dragY = m_monitors[index].y;
    emit changed();
}

void Backend::dragTo(double dx, double dy, double viewScale)
{
    if (m_dragIndex < 0 || !(viewScale > 0))
        return;
    const QPoint p = layout::snap(m_monitors, m_dragIndex, m_dragX + dx / viewScale, m_dragY + dy / viewScale,
                                  SNAP_PIXELS / viewScale);
    m_monitors[m_dragIndex].x = p.x();
    m_monitors[m_dragIndex].y = p.y();
    emit changed();
}

void Backend::endDrag()
{
    if (m_dragIndex < 0)
        return;
    m_dragIndex = -1;
    layout::normalize(m_monitors);
    if (m_dragStart)
        record(*m_dragStart);
    m_dragStart.reset();
    check();
}

QVariantMap Backend::fitView(double width, double height) const
{
    const layout::View view = layout::fitView(m_monitors, width, height);
    return {{"scale", view.scale}, {"x", view.x}, {"y", view.y}};
}

// Empty when there is nothing to move or the moves worked; the error otherwise.
QString Backend::moveWorkspaces()
{
    if (!m_workspaces)
        return {};
    const auto open = m_hyprland.workspaces();
    if (!open)
        return open.error;
    const QStringList moves = luaconfig::workspaceMoves(*open.value, *m_workspaces);
    if (moves.isEmpty())
        return {};
    const auto result = m_hyprland.eval(moves.join('\n'));
    return result ? QString() : result.error;
}

Answer<QList<Monitor>> Backend::liveMonitors() const
{
    const auto answer = m_hyprland.monitors();
    if (!answer)
        return {std::nullopt, answer.error};
    QList<Monitor> monitors;
    for (const auto &value : *answer.value)
        monitors.append(Monitor::fromJson(value.toObject()));
    return {monitors, {}};
}

bool Backend::waitForLayout(const QList<Monitor> &expected, QList<Monitor> *shown, QString *error) const
{
    // Hyprland may answer the eval before every monitor has its new mode and
    // scale, so read a few times before calling it a mismatch.
    QElapsedTimer timer;
    timer.start();
    for (;;) {
        const auto live = liveMonitors();
        if (!live) {
            *error = live.error;
            return false;
        }
        *shown = *live.value;
        if (layout::differences(expected, *shown).isEmpty())
            return true;
        if (timer.elapsed() >= m_settleMs)
            return false;
        QThread::msleep(50);
    }
}

void Backend::apply()
{
    if (!m_ready) {
        setStatus(tr("The monitors could not be read, so there is nothing to apply. Try Reload."), "error");
        return;
    }
    if (!check()) {
        setStatus(tr("Fix the overlap before applying."), "error");
        return;
    }
    if (!namesAreSafe())
        return;
    // Positions only fit together: worked out against a scale Hyprland no
    // longer has, they would overlap (Omarchy's own scale control changes
    // monitors.lua and the session while the app is open).
    const auto before = liveMonitors();
    if (!before) {
        setStatus(tr("Could not read the monitors from Hyprland: %1").arg(before.error), "error");
        return;
    }
    const QStringList outside = layout::differences(m_applied->monitors, *before.value);
    if (!outside.isEmpty()) {
        setStatus(tr("The monitors changed outside hypr-displays (%1). Nothing was applied: reload to start from the current layout.").arg(outside.join("; ")), "error");
        return;
    }
    const auto result = m_hyprland.eval(luaconfig::luaLines(m_monitors, m_workspaces).join('\n'));
    if (!result) {
        setStatus(tr("Could not apply: %1").arg(result.error), "error");
        return;
    }
    // Hyprland may take some rules and not others; half a layout can overlap.
    QList<Monitor> shown;
    QString readError;
    if (!waitForLayout(m_monitors, &shown, &readError)) {
        if (!readError.isEmpty()) {
            setStatus(tr("Applied, but could not read the monitors back from Hyprland: %1").arg(readError), "error");
            return;
        }
        const QString what = layout::differences(m_monitors, shown).join("; ");
        const auto back = m_hyprland.eval(luaconfig::luaLines(*before.value, std::nullopt).join('\n'));
        if (back)
            setStatus(tr("Hyprland did not take the whole layout (%1), so the previous layout was put back.").arg(what),
                      "error");
        else
            setStatus(tr("Hyprland did not take the whole layout (%1), and putting the previous layout back failed: %2")
                          .arg(what, back.error), "error");
        return;
    }
    const QString moveError = moveWorkspaces();
    if (!moveError.isEmpty()) {
        setStatus(tr("Could not move the open workspaces: %1").arg(moveError), "error");
        return;
    }
    m_applied = snapshot();
    setStatus(tr("Applied to this session (not saved)."), "info");
}

void Backend::save()
{
    if (!m_ready) {
        setStatus(tr("The monitors could not be read, so there is nothing to save. Try Reload."), "error");
        return;
    }
    if (!check()) {
        setStatus(tr("Fix the overlap before saving."), "error");
        return;
    }
    if (!namesAreSafe())
        return;
    const auto before = liveMonitors();
    if (!before) {
        setStatus(tr("Could not read the monitors from Hyprland: %1").arg(before.error), "error");
        return;
    }
    const QStringList outside = layout::differences(m_applied->monitors, *before.value);
    if (!outside.isEmpty()) {
        setStatus(tr("The monitors changed outside hypr-displays (%1). Nothing was saved: reload to start from the current layout.").arg(outside.join("; ")), "error");
        return;
    }
    const QString path = m_config.path();
    const auto saved = m_config.save(luaconfig::makeBlock(luaconfig::luaLines(m_monitors, m_workspaces)),
                                     QDateTime::currentSecsSinceEpoch());
    if (!saved) {
        setStatus(saved.error, "error");
        return;
    }
    m_saved = snapshot();  // the file now holds this layout
    const auto reloaded = m_hyprland.reload();
    if (!reloaded) {
        setStatus(tr("Saved to %1, but Hyprland could not reload it: %2").arg(path, reloaded.error), "error");
        return;
    }
    QList<Monitor> shown;
    QString readError;
    if (!waitForLayout(m_monitors, &shown, &readError)) {
        if (!readError.isEmpty())
            setStatus(tr("Saved to %1, but could not read the monitors back from Hyprland: %2").arg(path, readError),
                      "error");
        else
            setStatus(tr("Saved to %1, but Hyprland shows a different layout (%2).")
                          .arg(path, layout::differences(m_monitors, shown).join("; ")), "error");
        return;
    }
    m_applied = snapshot();  // Hyprland reloaded the file and shows it
    const auto errors = m_hyprland.configErrors();
    const QString moveError = moveWorkspaces();
    if (!errors) {
        setStatus(tr("Saved to %1, but could not read Hyprland's config errors: %2").arg(path, errors.error), "error");
    } else if (!moveError.isEmpty()) {
        setStatus(tr("Saved to %1, but could not move the open workspaces: %2").arg(path, moveError), "error");
    } else if (!errors.value->isEmpty()) {
        setStatus(tr("Saved, but Hyprland reports: %1").arg(*errors.value), "warning");
    } else if (!saved.value->warning.isEmpty()) {
        setStatus(tr("Saved to %1 and applied. %2").arg(path, saved.value->warning), "warning");
    } else if (!saved.value->backup.isEmpty()) {
        setStatus(tr("Saved to %1 and applied. The old file is kept as %2.").arg(path, saved.value->backup), "info");
    } else {
        setStatus(tr("Saved to %1 and applied.").arg(path), "info");
    }
}

// ---------- undo, redo and the unsaved flags ----------

bool Backend::Snapshot::sameLayout(const Snapshot &other) const
{
    return monitors == other.monitors && workspaces == other.workspaces;
}

Backend::Snapshot Backend::snapshot() const
{
    return {m_monitors, m_workspaces, m_selected};
}

void Backend::restore(const Snapshot &snapshot)
{
    m_monitors = snapshot.monitors;
    m_workspaces = snapshot.workspaces;
    m_selected = snapshot.selected;
    m_dragIndex = -1;
    m_dragStart.reset();
    check();
}

void Backend::record(const Snapshot &before)
{
    if (before.sameLayout(snapshot()))
        return;  // nothing changed: a click, a refused action, the same value again
    m_undo.append(before);
    m_redo.clear();
    // A long session should not keep every step in memory.
    if (m_undo.size() > MAX_UNDO)
        m_undo.removeFirst();
}

bool Backend::unapplied() const
{
    return m_ready && m_applied && !m_applied->sameLayout(snapshot());
}

bool Backend::unsaved() const
{
    return m_ready && m_saved && !m_saved->sameLayout(snapshot());
}

void Backend::undo()
{
    if (!m_ready || m_undo.isEmpty() || m_dragIndex >= 0)
        return;
    m_redo.append(snapshot());
    restore(m_undo.takeLast());
}

void Backend::redo()
{
    if (!m_ready || m_redo.isEmpty() || m_dragIndex >= 0)
        return;
    m_undo.append(snapshot());
    restore(m_redo.takeLast());
}
