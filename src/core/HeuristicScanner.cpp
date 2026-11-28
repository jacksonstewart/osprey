#include "HeuristicScanner.h"

#include <QFile>
#include <QFileInfo>
#include <QUuid>

namespace osprey {

namespace {
constexpr qint64 kMaxHeuristicBytes = 8 * 1024 * 1024; // 8 MiB cap for fast in-memory scan
}

HeuristicScanner::HeuristicScanner() {
    rules_.append({
        "EICAR-Test-String",
        RiskLevel::Medium,
        "Contains the standard EICAR antivirus test string used to verify scanner operation.",
        QByteArray("X5O!P%@AP[4\\PZX54(P^)7CC)7}$EICAR-STANDARD-ANTIVIRUS-TEST-FILE!$H+H*"),
        {},
        false
    });

    rules_.append({
        "Linux.ReverseShell.DevTcp",
        RiskLevel::Critical,
        "Contains an interactive bash/shell redirection to /dev/tcp or /dev/udp, commonly used for reverse shells.",
        {},
        QRegularExpression(R"((/dev/tcp/|/dev/udp/|bash\s+-i\s+>&|sh\s+-i\s+>&))"),
        true
    });

    rules_.append({
        "Linux.ReverseShell.NetcatExec",
        RiskLevel::High,
        "Invokes netcat/ncat/socat with command execution flags (-e / -c / EXEC:), a common remote shell pattern.",
        {},
        QRegularExpression(R"(\b(nc|ncat|netcat)\s+.*(-e|-c)\s+(/bin/sh|/bin/bash|sh|bash)|socat\s+.*EXEC:)"),
        true
    });

    rules_.append({
        "Linux.Dropper.CurlPipeShell",
        RiskLevel::High,
        "Downloads remote content with curl or wget and pipes it directly into a shell interpreter.",
        {},
        QRegularExpression(R"((curl|wget)\s+[^\n|]+\|\s*(sudo\s+)?(sh|bash|zsh|python3?)\b)"),
        true
    });

    rules_.append({
        "Linux.Obfuscation.Base64Exec",
        RiskLevel::High,
        "Decodes a base64 payload and pipes it directly into a shell or python interpreter.",
        {},
        QRegularExpression(R"(base64\s+(-d|--decode)\s*\|\s*(sh|bash|python3?|perl)\b)"),
        true
    });

    rules_.append({
        "Linux.Persistence.LdPreloadInjection",
        RiskLevel::High,
        "References /etc/ld.so.preload or exports LD_PRELOAD, which can hijack shared library loading.",
        {},
        QRegularExpression(R"((/etc/ld\.so\.preload|export\s+LD_PRELOAD=))"),
        true
    });

    rules_.append({
        "Linux.CryptoMiner.Stratum",
        RiskLevel::Medium,
        "Contains stratum mining pool protocol references (stratum+tcp:// or xmrig), typical of unauthorized miners.",
        {},
        QRegularExpression(R"(stratum\+(tcp|ssl)://|xmrig\s+--donate-level)"),
        false
    });
}

void HeuristicScanner::addRule(const HeuristicRule &rule) {
    rules_.append(rule);
}

bool HeuristicScanner::isLikelyScriptOrText(const QString &filePath, const QByteArray &sample) {
    const QString ext = QFileInfo(filePath).suffix().toLower();
    static const QStringList scriptExts = {"sh", "bash", "zsh", "py", "pl", "rb", "js", "php", "desktop", "service"};
    if (scriptExts.contains(ext)) return true;
    if (sample.startsWith("#!")) return true;

    // Check first 512 bytes for NUL bytes (binary indicator)
    const int checkLen = qMin(sample.size(), 512);
    for (int i = 0; i < checkLen; ++i) {
        if (sample.at(i) == '\0') return false;
    }
    return checkLen > 0;
}

std::optional<Finding> HeuristicScanner::scanFile(const QString &filePath, const QString &sha256) const {
    QFileInfo info(filePath);
    if (!info.exists() || !info.isFile() || info.size() == 0) return std::nullopt;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return std::nullopt;

    const QByteArray data = file.read(kMaxHeuristicBytes);
    if (data.isEmpty()) return std::nullopt;

    const bool isText = isLikelyScriptOrText(filePath, data);
    QString textCache;

    for (const auto &rule : rules_) {
        if (rule.scriptsOnly && !isText) continue;

        bool matched = false;
        if (!rule.literalBytes.isEmpty()) {
            matched = data.contains(rule.literalBytes);
        } else if (rule.regex.isValid()) {
            if (textCache.isEmpty()) {
                textCache = QString::fromUtf8(data);
            }
            matched = rule.regex.match(textCache).hasMatch();
        }

        if (matched) {
            Finding f;
            f.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            f.filePath = filePath;
            f.threatName = rule.name;
            f.engine = "Heuristic";
            f.risk = rule.risk;
            f.explanation = rule.explanation;
            f.sha256 = sha256;
            f.timestamp = QDateTime::currentDateTime();
            return f;
        }
    }

    // Behavioral check: executable ELF binary placed inside /tmp or /dev/shm
    if ((filePath.startsWith("/tmp/") || filePath.startsWith("/dev/shm/")) &&
        data.size() >= 4 && data.startsWith("\x7f""ELF") && info.isExecutable()) {
        Finding f;
        f.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        f.filePath = filePath;
        f.threatName = "Linux.Suspicious.TempExecutable";
        f.engine = "Heuristic";
        f.risk = RiskLevel::Medium;
        f.explanation = "An executable ELF binary is located in a world-writable temporary directory (/tmp or /dev/shm).";
        f.sha256 = sha256;
        f.timestamp = QDateTime::currentDateTime();
        return f;
    }

    return std::nullopt;
}

} // namespace osprey
