#pragma once

#include "Types.h"
#include <QList>
#include <QString>

namespace osprey {

/**
 * Audits Linux startup & persistence mechanisms:
 * - XDG autostart .desktop entries
 * - Systemd user units
 * - Shell rc/profile files (.bashrc, .zshrc, .profile, .bash_profile)
 * - User crontab
 * - /etc/ld.so.preload & LD_PRELOAD environment
 */
class PersistenceChecker {
public:
    PersistenceChecker() = default;

    QList<PersistenceItem> runAudit(const QString &homeDir = QString()) const;

private:
    static bool isCommandSuspicious(const QString &cmd, QString *reasonOut);
    void checkAutostart(const QString &dirPath, QList<PersistenceItem> &out) const;
    void checkSystemdUser(const QString &dirPath, QList<PersistenceItem> &out) const;
    void checkShellProfiles(const QString &homeDir, QList<PersistenceItem> &out) const;
    void checkCrontab(QList<PersistenceItem> &out) const;
    void checkLdPreload(QList<PersistenceItem> &out) const;
};

} // namespace osprey
