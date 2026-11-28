#include "ScanEngine.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QMetaObject>

namespace osprey {

ScanEngine::ScanEngine(TrustStore &trustStore, QObject *parent)
    : QObject(parent), trustStore_(trustStore), clamAv_(this) {
    connect(&clamAv_, &ClamAvScanner::logMessage, this, &ScanEngine::logMessage);
    connect(&clamAv_, &ClamAvScanner::fileScanned, this, [this](const QString &path) {
        ++currentStats_.filesScanned;
        if (currentStats_.filesScanned % 25 == 0) {
            emit progressUpdated(currentStats_.filesScanned, path);
        }
    });
    connect(&clamAv_, &ClamAvScanner::findingDetected, this, [this](const Finding &f) {
        const QString sha = HashScanner::computeSha256(f.filePath);
        if (trustStore_.isTrusted(sha, f.filePath)) {
            ++currentStats_.skippedTrusted;
            return;
        }
        Finding enriched = f;
        enriched.sha256 = sha;
        ++currentStats_.threatsFound;
        emit findingDetected(enriched);
    });
    connect(&clamAv_, &ClamAvScanner::scanFinished, this, [this](int, bool crashed) {
        currentStats_.elapsedMs = timer_.elapsed();
        scanning_.store(false);
        emit scanCompleted(currentStats_, crashed || cancelRequested_.load());
    });
}

ScanEngine::~ScanEngine() {
    stopScan();
    if (worker_.joinable()) worker_.join();
}

QStringList ScanEngine::quickScanTargets() {
    QStringList list;
    const QString home = QDir::homePath();
    for (const QString &p : {
             home + "/Downloads",
             home + "/Desktop",
             home + "/.config/autostart",
             QString("/tmp"),
             QString("/dev/shm")}) {
        if (QFileInfo::exists(p)) list << p;
    }
    return list;
}

std::optional<Finding> ScanEngine::scanSingleFile(const QString &filePath) const {
    QFileInfo info(filePath);
    if (!info.exists() || !info.isFile() || info.isSymLink()) return std::nullopt;

    const QString sha = HashScanner::computeSha256(filePath);
    if (trustStore_.isTrusted(sha, filePath)) return std::nullopt;

    if (auto f = hashScanner_.scanFile(filePath, sha)) return f;
    if (auto f = heuristicScanner_.scanFile(filePath, sha)) return f;
    return std::nullopt;
}

void ScanEngine::startScan(const QStringList &targets, bool recursive, bool scanArchives,
                           bool useClamAv, bool useClamd) {
    if (scanning_.load()) return;
    if (worker_.joinable()) worker_.join();

    scanning_.store(true);
    cancelRequested_.store(false);
    currentStats_ = ScanStats{};
    timer_.restart();

    const bool runClam = useClamAv &&
                         (useClamd ? ClamAvScanner::isClamdScanAvailable()
                                   : ClamAvScanner::isClamScanAvailable());

    worker_ = std::thread(&ScanEngine::runLocalEngines, this,
                          targets, recursive, runClam, scanArchives, useClamd);
}

void ScanEngine::stopScan() {
    cancelRequested_.store(true);
    if (clamAv_.isRunning()) {
        clamAv_.stopScan();
    }
}

void ScanEngine::runLocalEngines(const QStringList &targets, bool recursive,
                                 bool runClamAfter, bool scanArchives, bool useClamd) {
    auto processFile = [this](const QString &filePath) {
        if (cancelRequested_.load()) return;

        ++currentStats_.filesScanned;
        if (currentStats_.filesScanned % 20 == 0) {
            QMetaObject::invokeMethod(this, [this, filePath] {
                emit progressUpdated(currentStats_.filesScanned, filePath);
            }, Qt::QueuedConnection);
        }

        const QString sha = HashScanner::computeSha256(filePath);
        if (trustStore_.isTrusted(sha, filePath)) {
            ++currentStats_.skippedTrusted;
            return;
        }

        if (auto f = hashScanner_.scanFile(filePath, sha)) {
            ++currentStats_.threatsFound;
            QMetaObject::invokeMethod(this, [this, finding = *f] {
                emit findingDetected(finding);
            }, Qt::QueuedConnection);
            return;
        }

        if (auto f = heuristicScanner_.scanFile(filePath, sha)) {
            ++currentStats_.threatsFound;
            QMetaObject::invokeMethod(this, [this, finding = *f] {
                emit findingDetected(finding);
            }, Qt::QueuedConnection);
        }
    };

    for (const QString &target : targets) {
        if (cancelRequested_.load()) break;
        QFileInfo info(target);
        if (!info.exists()) continue;

        if (info.isFile()) {
            processFile(info.absoluteFilePath());
        } else if (info.isDir()) {
            const QDirIterator::IteratorFlags flags =
                recursive ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags;
            QDirIterator it(info.absoluteFilePath(),
                            QDir::Files | QDir::Hidden | QDir::NoSymLinks, flags);
            while (it.hasNext() && !cancelRequested_.load()) {
                processFile(it.next());
            }
        }
    }

    if (runClamAfter && !cancelRequested_.load() && !targets.isEmpty()) {
        QMetaObject::invokeMethod(this, [this, targets, recursive, scanArchives, useClamd] {
            emit logMessage("Running ClamAV secondary scan on " + targets.first() + "...");
            clamAv_.startScan(targets.first(), recursive, scanArchives, useClamd);
        }, Qt::QueuedConnection);
        return;
    }

    QMetaObject::invokeMethod(this, [this] {
        currentStats_.elapsedMs = timer_.elapsed();
        scanning_.store(false);
        emit scanCompleted(currentStats_, cancelRequested_.load());
    }, Qt::QueuedConnection);
}

} // namespace osprey
