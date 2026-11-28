#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <atomic>
#include <thread>

namespace osprey {

/**
 * Real-time file system monitor for Linux.
 * Attempts fanotify (on-access / close-write across mount/dirs) when CAP_SYS_ADMIN is present,
 * and falls back automatically to inotify for unprivileged monitoring of user-writable paths.
 */
class RealtimeMonitor : public QObject {
    Q_OBJECT

public:
    explicit RealtimeMonitor(QObject *parent = nullptr);
    ~RealtimeMonitor() override;

    static QStringList defaultWatchPaths();

    bool start(const QStringList &paths = defaultWatchPaths());
    void stop();
    bool isRunning() const { return running_.load(); }
    QString backendName() const { return backendName_; }

signals:
    void fileChanged(const QString &filePath);
    void statusChanged(bool active, const QString &backend, const QString &message);
    void logMessage(const QString &msg);

private:
    void runFanotify(int fanFd);
    void runInotify(int inoFd, QHash<int, QString> watchMap);

    std::atomic<bool> running_{false};
    int stopPipe_[2] = {-1, -1};
    std::thread worker_;
    QString backendName_ = "Inactive";
};

} // namespace osprey
