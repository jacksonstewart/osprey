#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>

namespace osprey {

enum class RiskLevel {
    Info,
    Low,
    Medium,
    High,
    Critical
};

enum class ScanMode {
    Quick,
    Home,
    Custom
};

enum class FindingAction {
    Detected,
    Quarantined,
    Trusted,
    Restored,
    Deleted
};

struct Finding {
    QString id;
    QString filePath;
    QString threatName;
    QString engine;       // "SHA256", "Heuristic", "ClamAV", "Persistence", "Realtime"
    RiskLevel risk = RiskLevel::Medium;
    QString explanation;  // Plain-language explanation ("Warn, Don't Force")
    QString sha256;
    FindingAction action = FindingAction::Detected;
    QDateTime timestamp;
};

struct PersistenceItem {
    QString category;     // "XDG Autostart", "Systemd User", "Shell Profile", "Crontab", "LD_PRELOAD"
    QString name;
    QString location;
    QString commandOrDetail;
    RiskLevel risk = RiskLevel::Info;
    QString explanation;
    bool suspicious = false;
};

struct QuarantineEntry {
    QString id;
    QString originalPath;
    QString quarantinePath;
    QString threatName;
    QString sha256;
    QDateTime quarantinedAt;
};

struct TrustEntry {
    QString sha256;
    QString path;
    QString reason;
    QDateTime addedAt;
};

struct ScanStats {
    int filesScanned = 0;
    int threatsFound = 0;
    int skippedTrusted = 0;
    qint64 elapsedMs = 0;
};

inline QString riskToString(RiskLevel r) {
    switch (r) {
        case RiskLevel::Info:     return "Info";
        case RiskLevel::Low:      return "Low";
        case RiskLevel::Medium:   return "Medium";
        case RiskLevel::High:     return "High";
        case RiskLevel::Critical: return "Critical";
    }
    return "Unknown";
}

inline QString actionToString(FindingAction a) {
    switch (a) {
        case FindingAction::Detected:    return "Detected (Review)";
        case FindingAction::Quarantined: return "Quarantined";
        case FindingAction::Trusted:     return "Trusted";
        case FindingAction::Restored:    return "Restored";
        case FindingAction::Deleted:     return "Deleted";
    }
    return "Unknown";
}

} // namespace osprey
