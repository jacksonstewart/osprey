#pragma once

#include "Types.h"
#include <QHash>
#include <QString>
#include <optional>

namespace osprey {

/**
 * Computes SHA-256 hashes via OpenSSL EVP and matches against known threat hashes
 * (built-in test signatures + optional user hash list file).
 */
class HashScanner {
public:
    HashScanner();

    int loadHashFile(const QString &filePath);
    void addSignature(const QString &sha256Lower, const QString &threatName);
    int signatureCount() const { return signatures_.size(); }

    static QString computeSha256(const QString &filePath);
    std::optional<Finding> scanFile(const QString &filePath, const QString &knownSha256 = QString()) const;

private:
    QHash<QString, QString> signatures_;
};

} // namespace osprey
