// Ported from hypr_displays_core.py (tag v0.2.0). The text must stay byte for byte the
// same as the 0.2.0 app's: tests/fixtures/expected-block.lua checks it.

#include "luaconfig.h"

#include <QCoreApplication>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>

using layout::Monitor;

namespace luaconfig {

namespace {

// Whitespace as the 0.2.0 app's str.isspace() saw it: Unicode spaces plus the ASCII separators \x1c-\x1f,
// which QChar::isSpace() leaves out.
bool isUnicodeSpace(QChar c)
{
    const auto direction = c.direction();
    return c.category() == QChar::Separator_Space || direction == QChar::DirWS || direction == QChar::DirB
        || direction == QChar::DirS;
}

bool isBlank(const QString &text)
{
    for (QChar c : text)
        if (!isUnicodeSpace(c))
            return false;
    return true;
}

// int(text) when text.isdigit() in the 0.2.0 app: any Unicode decimal digits (an
// Arabic-Indic "٣" is 3). Other digits, like "²", are not decimal and are
// refused (the 0.2.0 app would fail on them).
std::optional<int> workspaceNumber(const QString &text)
{
    const QList<uint> chars = text.toUcs4();
    if (chars.isEmpty())
        return std::nullopt;
    long long n = 0;
    for (uint c : chars) {
        if (QChar::category(char32_t(c)) != QChar::Number_DecimalDigit)
            return std::nullopt;
        n = std::min<long long>(n * 10 + QChar::digitValue(char32_t(c)), LAST_WORKSPACE + 1);
    }
    if (n < FIRST_WORKSPACE || n > LAST_WORKSPACE)
        return std::nullopt;
    return int(n);
}

// A whole JSON number in 1..10, like `ws["id"] in WORKSPACES`.
std::optional<int> workspaceId(const QJsonValue &value)
{
    if (!value.isDouble())
        return std::nullopt;
    const double id = value.toDouble();
    if (id != int(id) || id < FIRST_WORKSPACE || id > LAST_WORKSPACE)
        return std::nullopt;
    return int(id);
}

}  // namespace

bool isSafeName(const QString &name)
{
    // \z, not $: in PCRE $ also matches before a final newline.
    static const QRegularExpression safe(R"(\A[A-Za-z0-9._-]+\z)");
    return safe.match(name).hasMatch();
}

QString monitorLua(const Monitor &m)
{
    if (!m.enabled)
        return QString("hl.monitor({ output = \"%1\", disabled = true })").arg(m.name);
    // int() in the 0.2.0 app truncated toward zero; so does the cast.
    QStringList parts{
        QString("output = \"%1\"").arg(m.name),
        QString("mode = \"%1x%2@%3\"").arg(m.mode.width).arg(m.mode.height)
            .arg(layout::formatNumber(layout::roundTo(m.mode.refresh, 2))),
        QString("position = \"%1x%2\"").arg(qint64(m.x)).arg(qint64(m.y)),
        QString("scale = %1").arg(layout::formatNumber(m.scale)),
    };
    if (m.transform)
        parts.append(QString("transform = %1").arg(m.transform));
    return "hl.monitor({ " + parts.join(", ") + " })";
}

WorkspaceMap initialWorkspaceMap(const QList<Monitor> &monitors, const QJsonArray &rules,
                                 const QJsonArray &openWorkspaces)
{
    QStringList names, enabled;
    for (const auto &m : monitors) {
        names.append(m.name);
        if (m.enabled)
            enabled.append(m.name);
    }
    WorkspaceMap map;
    for (const auto &value : rules) {
        const QJsonObject rule = value.toObject();
        const auto n = workspaceNumber(rule.value("workspaceString").toString());
        const QJsonValue monitor = rule.value("monitor");
        if (n && monitor.isString() && names.contains(monitor.toString()))
            map[*n] = monitor.toString();
    }
    for (const auto &value : openWorkspaces) {
        const QJsonObject ws = value.toObject();
        const auto n = workspaceId(ws.value("id"));
        const QJsonValue monitor = ws.value("monitor");
        if (n && monitor.isString() && names.contains(monitor.toString()) && !map.contains(*n))
            map[*n] = monitor.toString();
    }
    if (enabled.isEmpty())
        enabled = names;
    // The 0.2.0 app failed here without any monitor; the map then stays partial.
    if (!enabled.isEmpty())
        for (int n = FIRST_WORKSPACE; n <= LAST_WORKSPACE; ++n)
            if (!map.contains(n))
                map[n] = enabled.first();
    return map;
}

QStringList luaLines(const QList<Monitor> &monitors, const std::optional<WorkspaceMap> &workspaces)
{
    QStringList lines;
    for (const auto &m : monitors)
        lines.append(monitorLua(m));
    if (!workspaces)
        return lines;
    QSet<QString> seen;
    for (int n = FIRST_WORKSPACE; n <= LAST_WORKSPACE; ++n) {
        const QString monitor = workspaces->value(n);
        const bool isDefault = !seen.contains(monitor);
        seen.insert(monitor);
        lines.append(QString("hl.workspace_rule({ workspace = \"%1\", monitor = \"%2\", default = %3 })")
                         .arg(n).arg(monitor, isDefault ? "true" : "false"));
    }
    return lines;
}

QStringList workspaceMoves(const QJsonArray &openWorkspaces, const WorkspaceMap &workspaces)
{
    // Like the 0.2.0 app's dict, a later entry for the same id wins.
    QMap<int, QString> current;
    for (const auto &value : openWorkspaces) {
        const QJsonObject ws = value.toObject();
        if (const auto n = workspaceId(ws.value("id")))
            current[*n] = ws.value("monitor").toString();
    }
    QStringList moves;
    for (int n = FIRST_WORKSPACE; n <= LAST_WORKSPACE; ++n)
        if (current.contains(n) && current[n] != workspaces.value(n))
            moves.append(QString("hl.dispatch(hl.dsp.workspace.move({ workspace = \"%1\", monitor = \"%2\" }))")
                             .arg(n).arg(workspaces.value(n)));
    return moves;
}

QString makeBlock(const QStringList &lines)
{
    return (QStringList{BEGIN + " (generated by hypr-displays; edits inside this block are overwritten)"} + lines
            + QStringList{END})
        .join("\n");
}

std::optional<QString> replaceBlock(const QString &text, const QString &block, QString *error)
{
    // Every BEGIN ... END pair, shortest first, like re.sub with ".*?" and re.S.
    static const QRegularExpression pattern(QRegularExpression::escape(BEGIN) + ".*?" + QRegularExpression::escape(END),
                                            QRegularExpression::DotMatchesEverythingOption);
    auto matches = pattern.globalMatch(text);
    if (matches.hasNext()) {
        // Built by hand: QString::replace() would read "\1" in the block as a backreference.
        QString result;
        qsizetype last = 0;
        while (matches.hasNext()) {
            const auto match = matches.next();
            result += text.mid(last, match.capturedStart() - last) + block;
            last = match.capturedEnd();
        }
        return result + text.mid(last);
    }
    if (text.contains(BEGIN)) {
        if (error)
            *error = QCoreApplication::translate("LuaConfig", "Found '%1' without '%2'. Fix the config file by hand first.")
                         .arg(BEGIN, END);
        return std::nullopt;
    }
    if (isBlank(text))
        return block + "\n";
    QString kept = text;
    while (kept.endsWith('\n'))
        kept.chop(1);
    return kept + "\n\n" + block + "\n";
}

namespace {
const QString OMARCHY_ABSENT = QStringLiteral("hypr-displays: Omarchy workspace manager absent");

// Strip whitespace at both ends, like the 0.2.0 app's str.strip().
QString stripSpace(const QString &text)
{
    qsizetype start = 0, end = text.size();
    while (start < end && isUnicodeSpace(text[start]))
        ++start;
    while (end > start && isUnicodeSpace(text[end - 1]))
        --end;
    return text.mid(start, end - start);
}
}  // namespace

QString omarchyCheckCode()
{
    return QString("assert(o and o.workspaces and type(o.workspaces.workspace_id) == \"function\", \"%1\")")
        .arg(OMARCHY_ABSENT);
}

std::optional<bool> parseOmarchyCheck(int exitCode, const QString &output, QString *error)
{
    if (exitCode == 0)
        return true;
    // Hyprland prefixes the assert message with where it failed ("...:1: ").
    const QString details = stripSpace(output);
    if (details.endsWith(": " + OMARCHY_ABSENT))
        return false;
    if (error)
        *error = QCoreApplication::translate("LuaConfig", "Could not detect the workspace manager: %1").arg(details);
    return std::nullopt;
}

}  // namespace luaconfig
