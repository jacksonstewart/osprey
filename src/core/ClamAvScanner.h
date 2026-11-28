#pragma once

#include "Types.h"
#include <QObject>
#include <QProcess>
#include <QString>

namespace osprey {

/**
 * Optional ClamAV CLI wrapper (clamscan / clamdscan / freshclam),
 * continuing the original Osprey / ClamGui integration.
 */
class ClamAvScanner : public QObject {
    Q_OBJECT

public:
    explicit ClamAvScanner(QObject *parent = nullptr);

    static bool isClamScanAvailable();
    static bool isClamdScanAvailable();
    static bool isFreshClamAvailable();

    void startScan(const QString &targetPath, bool recursive, bool scanArchives, bool useDaemon);
    void stopScan();
    bool isRunning() const { return proc_ != nullptr; }

    void updateDefinitions();

signals:
    void logMessage(const QString &msg);
    void fileScanned(const QString &filePath);
    void findingDetected(const osprey::Finding &finding);
    void scanFinished(int exitCode, bool crashed);
    void updateFinished(bool success, const QString &status);

private:
    void handleLine(const QString &line);

    QProcess *proc_ = nullptr;
    QByteArray buffer_;
    bool inSummary_ = false;
};

} // namespace osprey
