#pragma once

#include "Types.h"
#include <QList>
#include <QMutex>
#include <QString>
#include <sqlite3.h>

namespace osprey {

/**
 * Persistent SQLite store for user-trusted hashes/paths and quarantine metadata.
 */
class TrustStore {
public:
    explicit TrustStore(const QString &dbPath = QString());
    ~TrustStore();

    TrustStore(const TrustStore &) = delete;
    TrustStore &operator=(const TrustStore &) = delete;

    bool isOpen() const;

    bool addTrust(const QString &sha256, const QString &path, const QString &reason = QString());
    bool removeTrust(const QString &sha256, const QString &path);
    bool isTrusted(const QString &sha256, const QString &path) const;
    QList<TrustEntry> listTrusted() const;

    bool addQuarantine(const QuarantineEntry &entry);
    bool removeQuarantine(const QString &id);
    QList<QuarantineEntry> listQuarantine() const;

    static QString defaultDbPath();

private:
    bool initSchema();

    sqlite3 *db_ = nullptr;
    mutable QMutex mutex_;
};

} // namespace osprey
