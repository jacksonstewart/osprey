#include "RealtimeMonitor.h"

#include <QDir>
#include <QFileInfo>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <sys/fanotify.h>
#include <sys/inotify.h>
#include <unistd.h>

namespace osprey {

RealtimeMonitor::RealtimeMonitor(QObject *parent) : QObject(parent) {}

RealtimeMonitor::~RealtimeMonitor() {
    stop();
}

QStringList RealtimeMonitor::defaultWatchPaths() {
    QStringList paths;
    const QString home = QDir::homePath();
    for (const QString &candidate : {home + "/Downloads", home + "/Desktop", QString("/tmp"), QString("/dev/shm")}) {
        if (QFileInfo::exists(candidate)) {
            paths << candidate;
        }
    }
    return paths;
}

bool RealtimeMonitor::start(const QStringList &paths) {
    if (running_.load()) return true;

    if (pipe2(stopPipe_, O_NONBLOCK | O_CLOEXEC) != 0) {
        emit statusChanged(false, "Error", "Failed to create control pipe.");
        return false;
    }

    // 1. Try fanotify first (requires CAP_SYS_ADMIN / root)
    const int fanFd = fanotify_init(FAN_CLOEXEC | FAN_CLASS_NOTIF | FAN_NONBLOCK, O_RDONLY | O_LARGEFILE);
    if (fanFd >= 0) {
        int marked = 0;
        for (const QString &p : paths) {
            if (fanotify_mark(fanFd, FAN_MARK_ADD,
                              FAN_CLOSE_WRITE | FAN_EVENT_ON_CHILD,
                              AT_FDCWD, p.toUtf8().constData()) == 0) {
                ++marked;
            }
        }
        if (marked > 0) {
            running_.store(true);
            backendName_ = "fanotify";
            emit statusChanged(true, backendName_,
                               QString("Real-time protection active (fanotify, %1 paths).").arg(marked));
            worker_ = std::thread(&RealtimeMonitor::runFanotify, this, fanFd);
            return true;
        }
        close(fanFd);
    }

    // 2. Fallback to unprivileged inotify
    const int inoFd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (inoFd < 0) {
        close(stopPipe_[0]);
        close(stopPipe_[1]);
        stopPipe_[0] = stopPipe_[1] = -1;
        emit statusChanged(false, "Unavailable", "Neither fanotify nor inotify could be initialized.");
        return false;
    }

    QHash<int, QString> watchMap;
    for (const QString &p : paths) {
        const int wd = inotify_add_watch(inoFd, p.toUtf8().constData(),
                                         IN_CLOSE_WRITE | IN_MOVED_TO | IN_CREATE);
        if (wd >= 0) {
            watchMap.insert(wd, p);
        }
    }

    if (watchMap.isEmpty()) {
        close(inoFd);
        close(stopPipe_[0]);
        close(stopPipe_[1]);
        stopPipe_[0] = stopPipe_[1] = -1;
        emit statusChanged(false, "Unavailable", "No valid watch paths available for inotify.");
        return false;
    }

    running_.store(true);
    backendName_ = "inotify";
    emit statusChanged(true, backendName_,
                       QString("Real-time protection active (inotify, %1 paths).").arg(watchMap.size()));
    worker_ = std::thread(&RealtimeMonitor::runInotify, this, inoFd, watchMap);
    return true;
}

void RealtimeMonitor::stop() {
    if (!running_.exchange(false)) return;

    if (stopPipe_[1] >= 0) {
        const char byte = 'q';
        [[maybe_unused]] const ssize_t ignored = write(stopPipe_[1], &byte, 1);
    }
    if (worker_.joinable()) {
        worker_.join();
    }
    if (stopPipe_[0] >= 0) close(stopPipe_[0]);
    if (stopPipe_[1] >= 0) close(stopPipe_[1]);
    stopPipe_[0] = stopPipe_[1] = -1;

    backendName_ = "Inactive";
    emit statusChanged(false, backendName_, "Real-time protection paused.");
}

void RealtimeMonitor::runFanotify(int fanFd) {
    struct pollfd fds[2] = {
        {fanFd, POLLIN, 0},
        {stopPipe_[0], POLLIN, 0}
    };

    char buf[4096];
    while (running_.load()) {
        const int ret = poll(fds, 2, 500);
        if (ret <= 0) continue;
        if (fds[1].revents & POLLIN) break;

        if (fds[0].revents & POLLIN) {
            ssize_t len = read(fanFd, buf, sizeof(buf));
            if (len <= 0) continue;

            const auto *meta = reinterpret_cast<const struct fanotify_event_metadata *>(buf);
            while (FAN_EVENT_OK(meta, len)) {
                if (meta->vers == FANOTIFY_METADATA_VERSION && meta->fd >= 0) {
                    char linkPath[64];
                    snprintf(linkPath, sizeof(linkPath), "/proc/self/fd/%d", meta->fd);
                    char target[PATH_MAX];
                    const ssize_t r = readlink(linkPath, target, sizeof(target) - 1);
                    if (r > 0) {
                        target[r] = '\0';
                        emit fileChanged(QString::fromUtf8(target));
                    }
                    close(meta->fd);
                }
                meta = FAN_EVENT_NEXT(meta, len);
            }
        }
    }
    close(fanFd);
}

void RealtimeMonitor::runInotify(int inoFd, QHash<int, QString> watchMap) {
    struct pollfd fds[2] = {
        {inoFd, POLLIN, 0},
        {stopPipe_[0], POLLIN, 0}
    };

    alignas(struct inotify_event) char buf[8192];
    while (running_.load()) {
        const int ret = poll(fds, 2, 500);
        if (ret <= 0) continue;
        if (fds[1].revents & POLLIN) break;

        if (fds[0].revents & POLLIN) {
            const ssize_t len = read(inoFd, buf, sizeof(buf));
            if (len <= 0) continue;

            ssize_t i = 0;
            while (i < len) {
                const auto *ev = reinterpret_cast<const struct inotify_event *>(buf + i);
                if (ev->len > 0 && !(ev->mask & IN_ISDIR)) {
                    const QString dir = watchMap.value(ev->wd);
                    if (!dir.isEmpty()) {
                        const QString fullPath = dir + "/" + QString::fromUtf8(ev->name);
                        emit fileChanged(fullPath);
                    }
                }
                i += static_cast<ssize_t>(sizeof(struct inotify_event) + ev->len);
            }
        }
    }
    close(inoFd);
}

} // namespace osprey
