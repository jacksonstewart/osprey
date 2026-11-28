#include "PersistenceChecker.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QTextStream>

namespace osprey {

bool PersistenceChecker::isCommandSuspicious(const QString &cmd, QString *reasonOut) {
    static const struct {
        const char *pattern;
        const char *reason;
    } kChecks[] = {
        {R"(/tmp/|/dev/shm/|/var/tmp/)", "Executes or references a binary/script in a temporary directory."},
        {R"((curl|wget)\s+[^\n|]+\|\s*(sh|bash|zsh|python3?))", "Downloads and pipes remote code directly to a shell."},
        {R"(/dev/tcp/|/dev/udp/|nc\s+.*-e\s+|ncat\s+.*-e\s+)", "Contains reverse-shell network redirection."},
        {R"(base64\s+(-d|--decode)\s*\|\s*(sh|bash|python3?))", "Executes base64-obfuscated commands."},
        {R"(LD_PRELOAD=)", "Sets LD_PRELOAD to inject a shared library."},
        {R"(/\.[a-zA-Z0-9_-]+/)", "Launches from a hidden dot-directory (verify if expected)."}
    };

    for (const auto &c : kChecks) {
        if (QRegularExpression(c.pattern).match(cmd).hasMatch()) {
            if (reasonOut) *reasonOut = QString::fromUtf8(c.reason);
            return true;
        }
    }
    return false;
}

QList<PersistenceItem> PersistenceChecker::runAudit(const QString &homeDir) const {
    const QString home = homeDir.isEmpty() ? QDir::homePath() : homeDir;
    QList<PersistenceItem> items;

    checkAutostart(home + "/.config/autostart", items);
    checkAutostart("/etc/xdg/autostart", items);
    checkSystemdUser(home + "/.config/systemd/user", items);
    checkShellProfiles(home, items);
    checkCrontab(items);
    checkLdPreload(items);

    return items;
}

void PersistenceChecker::checkAutostart(const QString &dirPath, QList<PersistenceItem> &out) const {
    QDir dir(dirPath);
    if (!dir.exists()) return;

    const QFileInfoList entries = dir.entryInfoList({"*.desktop"}, QDir::Files);
    for (const auto &fi : entries) {
        QFile f(fi.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) continue;

        QString name = fi.fileName();
        QString execCmd;
        QTextStream in(&f);
        while (!in.atEnd()) {
            const QString line = in.readLine().trimmed();
            if (line.startsWith("Name=")) name = line.mid(5);
            else if (line.startsWith("Exec=")) execCmd = line.mid(5);
        }

        PersistenceItem item;
        item.category = "XDG Autostart";
        item.name = name;
        item.location = fi.absoluteFilePath();
        item.commandOrDetail = execCmd;

        QString reason;
        if (isCommandSuspicious(execCmd, &reason)) {
            item.suspicious = true;
            item.risk = RiskLevel::High;
            item.explanation = reason;
        } else {
            item.risk = RiskLevel::Info;
            item.explanation = "Standard desktop autostart entry.";
        }
        out.append(item);
    }
}

void PersistenceChecker::checkSystemdUser(const QString &dirPath, QList<PersistenceItem> &out) const {
    QDir dir(dirPath);
    if (!dir.exists()) return;

    const QFileInfoList entries = dir.entryInfoList({"*.service"}, QDir::Files);
    for (const auto &fi : entries) {
        QFile f(fi.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) continue;

        QString execStart;
        QTextStream in(&f);
        while (!in.atEnd()) {
            const QString line = in.readLine().trimmed();
            if (line.startsWith("ExecStart=")) execStart = line.mid(10);
        }

        PersistenceItem item;
        item.category = "Systemd User";
        item.name = fi.fileName();
        item.location = fi.absoluteFilePath();
        item.commandOrDetail = execStart;

        QString reason;
        if (isCommandSuspicious(execStart, &reason)) {
            item.suspicious = true;
            item.risk = RiskLevel::High;
            item.explanation = reason;
        } else {
            item.risk = RiskLevel::Info;
            item.explanation = "User systemd service unit.";
        }
        out.append(item);
    }
}

void PersistenceChecker::checkShellProfiles(const QString &homeDir, QList<PersistenceItem> &out) const {
    static const QStringList files = {".bashrc", ".zshrc", ".profile", ".bash_profile"};
    for (const auto &rel : files) {
        const QString fullPath = homeDir + "/" + rel;
        QFile f(fullPath);
        if (!f.exists() || !f.open(QIODevice::ReadOnly | QIODevice::Text)) continue;

        QTextStream in(&f);
        int lineNum = 0;
        while (!in.atEnd()) {
            ++lineNum;
            const QString line = in.readLine().trimmed();
            if (line.isEmpty() || line.startsWith('#')) continue;

            QString reason;
            if (isCommandSuspicious(line, &reason)) {
                PersistenceItem item;
                item.category = "Shell Profile";
                item.name = QString("%1:%2").arg(rel).arg(lineNum);
                item.location = fullPath;
                item.commandOrDetail = line.left(160);
                item.suspicious = true;
                item.risk = RiskLevel::High;
                item.explanation = reason;
                out.append(item);
            }
        }
    }
}

void PersistenceChecker::checkCrontab(QList<PersistenceItem> &out) const {
    QProcess p;
    p.start("crontab", {"-l"});
    if (!p.waitForFinished(2000) || p.exitCode() != 0) return;

    const QString output = QString::fromLocal8Bit(p.readAllStandardOutput());
    const QStringList lines = output.split('\n', Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith('#')) continue;

        PersistenceItem item;
        item.category = "Crontab";
        item.name = "User Cron Job";
        item.location = "crontab -l";
        item.commandOrDetail = line;

        QString reason;
        if (isCommandSuspicious(line, &reason)) {
            item.suspicious = true;
            item.risk = RiskLevel::High;
            item.explanation = reason;
        } else {
            item.risk = RiskLevel::Low;
            item.explanation = "Scheduled user cron entry.";
        }
        out.append(item);
    }
}

void PersistenceChecker::checkLdPreload(QList<PersistenceItem> &out) const {
    QFile preload("/etc/ld.so.preload");
    if (preload.exists() && preload.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QString content = QString::fromUtf8(preload.readAll()).trimmed();
        if (!content.isEmpty()) {
            PersistenceItem item;
            item.category = "LD_PRELOAD";
            item.name = "/etc/ld.so.preload";
            item.location = "/etc/ld.so.preload";
            item.commandOrDetail = content.left(160);
            item.suspicious = true;
            item.risk = RiskLevel::Critical;
            item.explanation = "System-wide /etc/ld.so.preload is non-empty; can intercept calls across all dynamically linked programs.";
            out.append(item);
        }
    }

    const QByteArray envPreload = qgetenv("LD_PRELOAD");
    if (!envPreload.isEmpty()) {
        PersistenceItem item;
        item.category = "LD_PRELOAD";
        item.name = "Env LD_PRELOAD";
        item.location = "Environment";
        item.commandOrDetail = QString::fromLocal8Bit(envPreload);
        item.suspicious = true;
        item.risk = RiskLevel::High;
        item.explanation = "LD_PRELOAD environment variable is set in the current session.";
        out.append(item);
    }
}

} // namespace osprey
