#include "QuarantineManager.h"
#include "HashScanner.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUuid>

namespace osprey {

QString QuarantineManager::defaultQuarantineDir() {
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty()) {
        dir = QDir::homePath() + "/.local/share/osprey";
    }
    return dir + "/quarantine";
}

QuarantineManager::QuarantineManager(TrustStore &store, const QString &quarantineDir)
    : store_(store),
      quarantineDir_(quarantineDir.isEmpty() ? defaultQuarantineDir() : quarantineDir) {}

bool QuarantineManager::quarantineFile(const Finding &finding, QuarantineEntry *outEntry, QString *errorOut) {
    QFileInfo srcInfo(finding.filePath);
    if (!srcInfo.exists() || !srcInfo.isFile()) {
        if (errorOut) *errorOut = "Source file no longer exists.";
        return false;
    }

    QDir qdir(quarantineDir_);
    if (!qdir.exists() && !qdir.mkpath(".")) {
        if (errorOut) *errorOut = "Failed to create quarantine directory.";
        return false;
    }
    QFile::setPermissions(quarantineDir_, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString destPath = qdir.filePath(id + "_" + srcInfo.fileName() + ".quar");

    QFile src(finding.filePath);
    if (!src.rename(destPath)) {
        // Fallback for cross-filesystem moves: copy then remove
        if (!src.copy(destPath)) {
            if (errorOut) *errorOut = "Failed to move file into quarantine: " + src.errorString();
            return false;
        }
        if (!src.remove()) {
            QFile::remove(destPath);
            if (errorOut) *errorOut = "Copied to quarantine but could not remove original file.";
            return false;
        }
    }

    // Strip execute permissions and restrict to owner read/write only
    QFile::setPermissions(destPath, QFile::ReadOwner | QFile::WriteOwner);

    QuarantineEntry entry;
    entry.id = id;
    entry.originalPath = srcInfo.absoluteFilePath();
    entry.quarantinePath = destPath;
    entry.threatName = finding.threatName;
    entry.sha256 = finding.sha256.isEmpty() ? HashScanner::computeSha256(destPath) : finding.sha256;
    entry.quarantinedAt = QDateTime::currentDateTimeUtc();

    if (!store_.addQuarantine(entry)) {
        if (errorOut) *errorOut = "File quarantined, but failed to record metadata.";
        return false;
    }

    if (outEntry) *outEntry = entry;
    return true;
}

bool QuarantineManager::restoreFile(const QuarantineEntry &entry, QString *errorOut) {
    if (!QFileInfo::exists(entry.quarantinePath)) {
        store_.removeQuarantine(entry.id);
        if (errorOut) *errorOut = "Quarantined file missing from disk; metadata cleaned up.";
        return false;
    }

    QDir().mkpath(QFileInfo(entry.originalPath).absolutePath());
    if (QFileInfo::exists(entry.originalPath)) {
        if (errorOut) *errorOut = "A file already exists at the original path.";
        return false;
    }

    QFile qfile(entry.quarantinePath);
    if (!qfile.rename(entry.originalPath)) {
        if (!qfile.copy(entry.originalPath)) {
            if (errorOut) *errorOut = "Failed to restore file: " + qfile.errorString();
            return false;
        }
        qfile.remove();
    }

    store_.removeQuarantine(entry.id);
    return true;
}

bool QuarantineManager::deleteQuarantined(const QuarantineEntry &entry, QString *errorOut) {
    if (QFileInfo::exists(entry.quarantinePath)) {
        if (!QFile::remove(entry.quarantinePath)) {
            if (errorOut) *errorOut = "Failed to delete quarantined file.";
            return false;
        }
    }
    store_.removeQuarantine(entry.id);
    return true;
}

} // namespace osprey
