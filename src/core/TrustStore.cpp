#include "TrustStore.h"

#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>
#include <QStandardPaths>

namespace osprey {

QString TrustStore::defaultDbPath() {
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty()) {
        dir = QDir::homePath() + "/.local/share/osprey";
    }
    return dir + "/osprey.db";
}

TrustStore::TrustStore(const QString &dbPath) {
    const QString path = dbPath.isEmpty() ? defaultDbPath() : dbPath;
    QDir().mkpath(QFileInfo(path).absolutePath());

    if (sqlite3_open(path.toUtf8().constData(), &db_) != SQLITE_OK) {
        if (db_) {
            sqlite3_close(db_);
            db_ = nullptr;
        }
        return;
    }
    initSchema();
}

TrustStore::~TrustStore() {
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

bool TrustStore::isOpen() const {
    return db_ != nullptr;
}

bool TrustStore::initSchema() {
    const char *sql =
        "CREATE TABLE IF NOT EXISTS trusted ("
        "  sha256 TEXT NOT NULL,"
        "  path TEXT NOT NULL,"
        "  reason TEXT,"
        "  added_at TEXT NOT NULL,"
        "  PRIMARY KEY (sha256, path)"
        ");"
        "CREATE TABLE IF NOT EXISTS quarantine ("
        "  id TEXT PRIMARY KEY,"
        "  original_path TEXT NOT NULL,"
        "  quarantine_path TEXT NOT NULL,"
        "  threat_name TEXT NOT NULL,"
        "  sha256 TEXT,"
        "  quarantined_at TEXT NOT NULL"
        ");";
    char *err = nullptr;
    const int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &err);
    if (err) sqlite3_free(err);
    return rc == SQLITE_OK;
}

bool TrustStore::addTrust(const QString &sha256, const QString &path, const QString &reason) {
    QMutexLocker lock(&mutex_);
    if (!db_) return false;

    const char *sql =
        "INSERT OR REPLACE INTO trusted (sha256, path, reason, added_at) VALUES (?, ?, ?, ?);";
    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;

    const QByteArray h = sha256.toUtf8();
    const QByteArray p = path.toUtf8();
    const QByteArray r = reason.toUtf8();
    const QByteArray ts = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toUtf8();

    sqlite3_bind_text(stmt, 1, h.constData(), h.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, p.constData(), p.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, r.constData(), r.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, ts.constData(), ts.size(), SQLITE_TRANSIENT);

    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

bool TrustStore::removeTrust(const QString &sha256, const QString &path) {
    QMutexLocker lock(&mutex_);
    if (!db_) return false;

    const char *sql = "DELETE FROM trusted WHERE sha256 = ? AND path = ?;";
    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;

    const QByteArray h = sha256.toUtf8();
    const QByteArray p = path.toUtf8();
    sqlite3_bind_text(stmt, 1, h.constData(), h.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, p.constData(), p.size(), SQLITE_TRANSIENT);

    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

bool TrustStore::isTrusted(const QString &sha256, const QString &path) const {
    QMutexLocker lock(&mutex_);
    if (!db_) return false;

    const char *sql =
        "SELECT 1 FROM trusted WHERE (sha256 != '' AND sha256 = ?) OR (path != '' AND path = ?) LIMIT 1;";
    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;

    const QByteArray h = sha256.toUtf8();
    const QByteArray p = path.toUtf8();
    sqlite3_bind_text(stmt, 1, h.constData(), h.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, p.constData(), p.size(), SQLITE_TRANSIENT);

    const bool found = sqlite3_step(stmt) == SQLITE_ROW;
    sqlite3_finalize(stmt);
    return found;
}

QList<TrustEntry> TrustStore::listTrusted() const {
    QMutexLocker lock(&mutex_);
    QList<TrustEntry> result;
    if (!db_) return result;

    const char *sql = "SELECT sha256, path, reason, added_at FROM trusted ORDER BY added_at DESC;";
    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return result;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        TrustEntry e;
        e.sha256 = QString::fromUtf8(reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0)));
        e.path = QString::fromUtf8(reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1)));
        e.reason = QString::fromUtf8(reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2)));
        e.addedAt = QDateTime::fromString(
            QString::fromUtf8(reinterpret_cast<const char *>(sqlite3_column_text(stmt, 3))),
            Qt::ISODate);
        result.append(e);
    }
    sqlite3_finalize(stmt);
    return result;
}

bool TrustStore::addQuarantine(const QuarantineEntry &entry) {
    QMutexLocker lock(&mutex_);
    if (!db_) return false;

    const char *sql =
        "INSERT OR REPLACE INTO quarantine "
        "(id, original_path, quarantine_path, threat_name, sha256, quarantined_at) "
        "VALUES (?, ?, ?, ?, ?, ?);";
    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;

    const QByteArray id = entry.id.toUtf8();
    const QByteArray orig = entry.originalPath.toUtf8();
    const QByteArray qpath = entry.quarantinePath.toUtf8();
    const QByteArray threat = entry.threatName.toUtf8();
    const QByteArray sha = entry.sha256.toUtf8();
    const QByteArray ts = entry.quarantinedAt.toUTC().toString(Qt::ISODate).toUtf8();

    sqlite3_bind_text(stmt, 1, id.constData(), id.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, orig.constData(), orig.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, qpath.constData(), qpath.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, threat.constData(), threat.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, sha.constData(), sha.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, ts.constData(), ts.size(), SQLITE_TRANSIENT);

    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

bool TrustStore::removeQuarantine(const QString &id) {
    QMutexLocker lock(&mutex_);
    if (!db_) return false;

    const char *sql = "DELETE FROM quarantine WHERE id = ?;";
    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;

    const QByteArray idBytes = id.toUtf8();
    sqlite3_bind_text(stmt, 1, idBytes.constData(), idBytes.size(), SQLITE_TRANSIENT);

    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

QList<QuarantineEntry> TrustStore::listQuarantine() const {
    QMutexLocker lock(&mutex_);
    QList<QuarantineEntry> result;
    if (!db_) return result;

    const char *sql =
        "SELECT id, original_path, quarantine_path, threat_name, sha256, quarantined_at "
        "FROM quarantine ORDER BY quarantined_at DESC;";
    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return result;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        QuarantineEntry e;
        e.id = QString::fromUtf8(reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0)));
        e.originalPath = QString::fromUtf8(reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1)));
        e.quarantinePath = QString::fromUtf8(reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2)));
        e.threatName = QString::fromUtf8(reinterpret_cast<const char *>(sqlite3_column_text(stmt, 3)));
        e.sha256 = QString::fromUtf8(reinterpret_cast<const char *>(sqlite3_column_text(stmt, 4)));
        e.quarantinedAt = QDateTime::fromString(
            QString::fromUtf8(reinterpret_cast<const char *>(sqlite3_column_text(stmt, 5))),
            Qt::ISODate);
        result.append(e);
    }
    sqlite3_finalize(stmt);
    return result;
}

} // namespace osprey
