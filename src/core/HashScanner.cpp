#include "HashScanner.h"

#include <QFile>
#include <QTextStream>
#include <QUuid>
#include <openssl/evp.h>

namespace osprey {

HashScanner::HashScanner() {
    // Standard EICAR antivirus test file SHA-256
    signatures_.insert(
        "275a021bbfb6489e54d471899f7db9d1663fc695ec2fe2a2c4538aabf651fd0f",
        "EICAR-Test-File");
}

void HashScanner::addSignature(const QString &sha256Lower, const QString &threatName) {
    const QString key = sha256Lower.trimmed().toLower();
    if (key.size() == 64 && !threatName.trimmed().isEmpty()) {
        signatures_.insert(key, threatName.trimmed());
    }
}

int HashScanner::loadHashFile(const QString &filePath) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return 0;

    int loaded = 0;
    QTextStream in(&f);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#')) continue;
        // Format: <sha256> [threat_name] or <sha256>:<threat_name>
        const int colon = line.indexOf(':');
        if (colon == 64) {
            addSignature(line.left(64), line.mid(65));
            ++loaded;
            continue;
        }
        const QStringList parts = line.split(' ', Qt::SkipEmptyParts);
        if (!parts.isEmpty() && parts[0].size() == 64) {
            const QString name = parts.size() > 1 ? parts.mid(1).join(' ') : "Known-Malware-Hash";
            addSignature(parts[0], name);
            ++loaded;
        }
    }
    return loaded;
}

QString HashScanner::computeSha256(const QString &filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return {};

    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    if (!ctx) return {};

    if (EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr) != 1) {
        EVP_MD_CTX_free(ctx);
        return {};
    }

    char buf[65536];
    while (!file.atEnd()) {
        const qint64 n = file.read(buf, sizeof(buf));
        if (n < 0) {
            EVP_MD_CTX_free(ctx);
            return {};
        }
        if (n > 0 && EVP_DigestUpdate(ctx, buf, static_cast<size_t>(n)) != 1) {
            EVP_MD_CTX_free(ctx);
            return {};
        }
    }

    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digestLen = 0;
    if (EVP_DigestFinal_ex(ctx, digest, &digestLen) != 1) {
        EVP_MD_CTX_free(ctx);
        return {};
    }
    EVP_MD_CTX_free(ctx);

    return QString::fromLatin1(
        QByteArray(reinterpret_cast<const char *>(digest), static_cast<int>(digestLen)).toHex());
}

std::optional<Finding> HashScanner::scanFile(const QString &filePath, const QString &knownSha256) const {
    const QString sha = knownSha256.isEmpty() ? computeSha256(filePath) : knownSha256;
    if (sha.isEmpty()) return std::nullopt;

    const auto it = signatures_.constFind(sha);
    if (it == signatures_.constEnd()) return std::nullopt;

    Finding f;
    f.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    f.filePath = filePath;
    f.threatName = it.value();
    f.engine = "SHA256";
    f.risk = (it.value() == "EICAR-Test-File") ? RiskLevel::Medium : RiskLevel::Critical;
    f.explanation = QString("File SHA-256 (%1...) matches known threat signature '%2'.")
                        .arg(sha.left(12), it.value());
    f.sha256 = sha;
    f.timestamp = QDateTime::currentDateTime();
    return f;
}

} // namespace osprey
