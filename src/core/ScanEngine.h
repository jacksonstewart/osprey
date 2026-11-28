#pragma once

#include "ClamAvScanner.h"
#include "HashScanner.h"
#include "HeuristicScanner.h"
#include "TrustStore.h"
#include "Types.h"
#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <atomic>
#include <thread>

namespace osprey {

/**
 * Multi-engine scan orchestrator combining:
 * 1. TrustStore allowlist check
 * 2. SHA-256 hash signature engine
 * 3. Built-in C++ heuristic/pattern engine
 * 4. Optional ClamAV (clamscan / clamdscan) engine
 */
class ScanEngine : public QObject {
    Q_OBJECT

public:
    explicit ScanEngine(TrustStore &trustStore, QObject *parent = nullptr);
    ~ScanEngine() override;

    HashScanner &hashScanner() { return hashScanner_; }
    HeuristicScanner &heuristicScanner() { return heuristicScanner_; }
    ClamAvScanner &clamAvScanner() { return clamAv_; }

    void startScan(const QStringList &targets, bool recursive, bool scanArchives,
                   bool useClamAv, bool useClamd);
    void stopScan();
    bool isScanning() const { return scanning_.load(); }

    /** Synchronously scan a single file (used by real-time monitor & tests). */
    std::optional<Finding> scanSingleFile(const QString &filePath) const;

    static QStringList quickScanTargets();

signals:
    void progressUpdated(int filesScanned, const QString &currentFile);
    void findingDetected(const osprey::Finding &finding);
    void logMessage(const QString &msg);
    void scanCompleted(const osprey::ScanStats &stats, bool cancelled);

private:
    void runLocalEngines(const QStringList &targets, bool recursive,
                         bool runClamAfter, bool scanArchives, bool useClamd);

    TrustStore &trustStore_;
    HashScanner hashScanner_;
    HeuristicScanner heuristicScanner_;
    ClamAvScanner clamAv_;

    std::atomic<bool> scanning_{false};
    std::atomic<bool> cancelRequested_{false};
    std::thread worker_;
    QElapsedTimer timer_;
    ScanStats currentStats_;
};

} // namespace osprey
