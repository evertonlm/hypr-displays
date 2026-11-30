#include "hyprland.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>

#include "layout.h"
#include "luaconfig.h"

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("Hyprland", text);
}

}  // namespace

Hyprland::Hyprland(const QString &hyprctl, int timeoutMs) : m_hyprctl(hyprctl), m_timeoutMs(timeoutMs) {}

bool Hyprland::sessionRunning()
{
    return !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE");
}

Hyprland::Run Hyprland::run(const QStringList &arguments) const
{
    Run result;
    // Without the signature hyprctl cannot reach any Hyprland, so do not even start it.
    if (!sessionRunning()) {
        result.error = tr("hypr-displays is not running inside Hyprland (HYPRLAND_INSTANCE_SIGNATURE is not set).");
        return result;
    }
    // Looked up on every call, so installing Hyprland later works without a restart.
    const QString program = m_hyprctl.isEmpty() ? QStandardPaths::findExecutable("hyprctl") : m_hyprctl;
    if (program.isEmpty()) {
        result.error = tr("hyprctl was not found. Is Hyprland installed?");
        return result;
    }

    QProcess process;
    process.start(program, arguments);
    if (!process.waitForStarted(m_timeoutMs)) {
        result.error = tr("Could not run %1: %2").arg(program, process.errorString());
        return result;
    }
    if (!process.waitForFinished(m_timeoutMs)) {
        process.kill();
        process.waitForFinished(1000);
        result.error = tr("hyprctl %1 did not answer within %2 seconds.")
                           .arg(arguments.value(0), layout::formatNumber(m_timeoutMs / 1000.0));
        return result;
    }
    if (process.exitStatus() != QProcess::NormalExit) {
        result.error = tr("hyprctl %1 stopped unexpectedly.").arg(arguments.value(0));
        return result;
    }
    result.exitCode = process.exitCode();
    result.stdOut = process.readAllStandardOutput();
    result.output = QString::fromUtf8(result.stdOut + process.readAllStandardError());
    return result;
}

Answer<QString> Hyprland::text(const QStringList &arguments) const
{
    const Run result = run(arguments);
    if (!result.error.isEmpty())
        return {std::nullopt, result.error};
    if (result.exitCode != 0) {
        const QString details = result.output.trimmed();
        return {std::nullopt, details.isEmpty()
                                  ? tr("hyprctl %1 failed with exit code %2.").arg(arguments.value(0)).arg(result.exitCode)
                                  : tr("hyprctl %1 failed: %2").arg(arguments.value(0), details)};
    }
    return {QString::fromUtf8(result.stdOut), {}};
}

Answer<QJsonArray> Hyprland::json(const QStringList &arguments) const
{
    const Answer<QString> answer = text(arguments + QStringList{"-j"});
    if (!answer)
        return {std::nullopt, answer.error};
    const QJsonDocument document = QJsonDocument::fromJson(answer.value->toUtf8());
    if (!document.isArray())
        return {std::nullopt, tr("hyprctl %1 did not answer with a JSON list: %2")
                                  .arg(arguments.value(0), answer.value->trimmed().left(200))};
    return {document.array(), {}};
}

Answer<QJsonArray> Hyprland::monitors() const { return json({"monitors", "all"}); }
Answer<QJsonArray> Hyprland::workspaces() const { return json({"workspaces"}); }
Answer<QJsonArray> Hyprland::workspaceRules() const { return json({"workspacerules"}); }
Answer<QString> Hyprland::eval(const QString &code) const { return text({"eval", code}); }
Answer<QString> Hyprland::reload() const { return text({"reload"}); }

Answer<QString> Hyprland::configErrors() const
{
    Answer<QString> answer = text({"configerrors"});
    if (answer)
        answer.value = answer.value->trimmed();
    return answer;
}

Answer<bool> Hyprland::omarchyManagesWorkspaces() const
{
    // A failing assert is the "absent" answer, so the exit code alone is not an error here.
    const Run result = run({"eval", luaconfig::omarchyCheckCode()});
    if (!result.error.isEmpty())
        return {std::nullopt, result.error};
    QString error;
    const auto manages = luaconfig::parseOmarchyCheck(result.exitCode, result.output, &error);
    return {manages, error};
}
