#include "ClamAvScanner.h"

#include <QStandardPaths>
#include <QUuid>

namespace osprey {

ClamAvScanner::ClamAvScanner(QObject *parent) : QObject(parent) {}

bool ClamAvScanner::isClamScanAvailable() {
    return !QStandardPaths::findExecutable("clamscan").isEmpty();
}

bool ClamAvScanner::isClamdScanAvailable() {
    return !QStandardPaths::findExecutable("clamdscan").isEmpty();
}

bool ClamAvScanner::isFreshClamAvailable() {
    return !QStandardPaths::findExecutable("freshclam").isEmpty();
}

void ClamAvScanner::startScan(const QString &targetPath, bool recursive, bool scanArchives, bool useDaemon) {
    if (proc_) return;

    const QString program = useDaemon ? "clamdscan" : "clamscan";
    if (QStandardPaths::findExecutable(program).isEmpty()) {
        emit logMessage(program + " not found in PATH; skipping ClamAV engine.");
        emit scanFinished(0, false);
        return;
    }

    QStringList args;
    if (useDaemon) {
        args << "--fdpass" << "--multiscan";
    } else {
        if (recursive) args << "-r";
        args << QString("--scan-archive=%1").arg(scanArchives ? "yes" : "no");
    }
    args << targetPath;

    inSummary_ = false;
    buffer_.clear();

    proc_ = new QProcess(this);
    proc_->setProcessChannelMode(QProcess::MergedChannels);

    connect(proc_, &QProcess::readyReadStandardOutput, this, [this] {
        buffer_ += proc_->readAll();
        int nl = -1;
        while ((nl = buffer_.indexOf('\n')) >= 0) {
            handleLine(QString::fromLocal8Bit(buffer_.left(nl)).trimmed());
            buffer_.remove(0, nl + 1);
        }
    });

    connect(proc_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int code, QProcess::ExitStatus status) {
                if (!buffer_.trimmed().isEmpty()) {
                    handleLine(QString::fromLocal8Bit(buffer_).trimmed());
                }
                proc_->deleteLater();
                proc_ = nullptr;
                emit scanFinished(code, status == QProcess::CrashExit);
            });

    connect(proc_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError err) {
        if (err == QProcess::FailedToStart) {
            emit logMessage("Failed to start ClamAV process.");
        }
    });

    emit logMessage(QString("$ %1 %2").arg(program, args.join(' ')));
    proc_->start(program, args);
}

void ClamAvScanner::stopScan() {
    if (proc_) {
        emit logMessage("Stopping ClamAV scan...");
        proc_->terminate();
    }
}

void ClamAvScanner::handleLine(const QString &line) {
    if (line.isEmpty()) return;

    if (line.startsWith("----------- SCAN SUMMARY")) {
        inSummary_ = true;
    }
    if (inSummary_) {
        emit logMessage(line);
        return;
    }

    if (line.endsWith(": OK")) {
        emit fileScanned(line.left(line.size() - 4));
    } else if (line.endsWith(" FOUND")) {
        const int idx = line.lastIndexOf(": ");
        if (idx > 0) {
            const QString file = line.left(idx);
            const QString sig = line.mid(idx + 2, line.size() - idx - 2 - 6);
            Finding f;
            f.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            f.filePath = file;
            f.threatName = sig;
            f.engine = "ClamAV";
            f.risk = RiskLevel::High;
            f.explanation = QString("ClamAV signature engine matched '%1'.").arg(sig);
            f.timestamp = QDateTime::currentDateTime();
            emit findingDetected(f);
        }
    } else {
        emit logMessage(line);
    }
}

void ClamAvScanner::updateDefinitions() {
    if (!isFreshClamAvailable() || QStandardPaths::findExecutable("pkexec").isEmpty()) {
        emit updateFinished(false, "freshclam and pkexec are required to update ClamAV definitions.");
        return;
    }

    emit logMessage("$ pkexec freshclam");
    auto *p = new QProcess(this);
    p->setProcessChannelMode(QProcess::MergedChannels);
    connect(p, &QProcess::readyReadStandardOutput, this, [this, p] {
        const QString txt = QString::fromLocal8Bit(p->readAll()).trimmed();
        if (!txt.isEmpty()) emit logMessage(txt);
    });
    connect(p, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, p](int code, QProcess::ExitStatus) {
                p->deleteLater();
                if (code == 0) {
                    emit updateFinished(true, "ClamAV definitions updated.");
                } else {
                    emit logMessage("If freshclam reports a locked log file, clamav-freshclam may already be updating in the background.");
                    emit updateFinished(false, "ClamAV update failed (see log).");
                }
            });
    p->start("pkexec", {"freshclam"});
}

} // namespace osprey
