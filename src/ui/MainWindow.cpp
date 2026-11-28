#include "MainWindow.h"

#include <QAbstractItemView>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

namespace osprey {

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      trustStore_(),
      quarantineMgr_(trustStore_),
      scanEngine_(trustStore_, this),
      realtimeMonitor_(this) {
    setWindowTitle("Osprey - Linux Security & Threat Guard");
    resize(1020, 700);

    // Load optional user hash list if present
    const QString userHashes = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/hashes.txt";
    if (QFileInfo::exists(userHashes)) {
        const int n = scanEngine_.hashScanner().loadHashFile(userHashes);
        appendLog(QString("Loaded %1 custom SHA-256 signatures from %2").arg(n).arg(userHashes));
    }

    setupUi();

    connect(&scanEngine_, &ScanEngine::progressUpdated, this, &MainWindow::onScanProgress);
    connect(&scanEngine_, &ScanEngine::findingDetected, this, &MainWindow::onFindingDetected);
    connect(&scanEngine_, &ScanEngine::logMessage, this, &MainWindow::appendLog);
    connect(&scanEngine_, &ScanEngine::scanCompleted, this, &MainWindow::onScanCompleted);

    connect(&scanEngine_.clamAvScanner(), &ClamAvScanner::updateFinished,
            this, [this](bool ok, const QString &status) {
                progress_->setRange(0, 1);
                updateBtn_->setEnabled(true);
                statusLbl_->setText(status);
                appendLog(status);
                if (!ok) {
                    QMessageBox::information(this, "Osprey", status);
                }
            });

    connect(&realtimeMonitor_, &RealtimeMonitor::fileChanged, this, &MainWindow::onRealtimeFileChanged);
    connect(&realtimeMonitor_, &RealtimeMonitor::statusChanged,
            this, [this](bool active, const QString &backend, const QString &msg) {
                rtStatusLbl_->setText(QString("Status: %1 (%2)").arg(msg, backend));
                rtToggleBtn_->setText(active ? "Pause Real-Time Protection" : "Enable Real-Time Protection");
                appendLog(msg);
            });

    refreshQuarantineAndTrust();
    runPersistenceAudit();
}

MainWindow::~MainWindow() {
    realtimeMonitor_.stop();
    scanEngine_.stopScan();
}

void MainWindow::setupUi() {
    tabs_ = new QTabWidget(this);
    tabs_->addTab(buildDashboardTab(), "Protection");
    tabs_->addTab(buildScannerTab(), "Scanner");
    tabs_->addTab(buildPersistenceTab(), "Persistence Audit");
    tabs_->addTab(buildQuarantineTab(), "Quarantine && Trust");
    tabs_->addTab(buildLogTab(), "Activity Log");
    setCentralWidget(tabs_);
}

QWidget *MainWindow::buildDashboardTab() {
    auto *w = new QWidget;
    auto *root = new QVBoxLayout(w);

    auto *rtBox = new QGroupBox("Real-Time Protection (Warn, Don't Force)");
    auto *rtLay = new QVBoxLayout(rtBox);
    rtStatusLbl_ = new QLabel("Status: Inactive — click below to monitor Downloads, Desktop, /tmp, and /dev/shm.");
    rtStatusLbl_->setWordWrap(true);
    rtToggleBtn_ = new QPushButton("Enable Real-Time Protection");
    connect(rtToggleBtn_, &QPushButton::clicked, this, [this] {
        toggleRealtime(!realtimeMonitor_.isRunning());
    });
    rtLay->addWidget(rtStatusLbl_);
    rtLay->addWidget(rtToggleBtn_, 0, Qt::AlignLeft);
    root->addWidget(rtBox);

    auto *engBox = new QGroupBox("Detection Engines");
    auto *engLay = new QVBoxLayout(engBox);
    const QString clamStatus = ClamAvScanner::isClamScanAvailable()
                                   ? "Available"
                                   : "Not installed (optional — built-in SHA-256 & Heuristic engines active)";
    engineSummaryLbl_ = new QLabel(
        QString("• SHA-256 Hash Engine: %1 signature(s)\n"
                "• Heuristic / Pattern Engine: %2 built-in Linux rules\n"
                "• ClamAV Engine: %3\n"
                "• Policy: Findings are explained in plain language; files are never deleted automatically.")
            .arg(scanEngine_.hashScanner().signatureCount())
            .arg(scanEngine_.heuristicScanner().ruleCount())
            .arg(clamStatus));
    engineSummaryLbl_->setWordWrap(true);
    engLay->addWidget(engineSummaryLbl_);
    root->addWidget(engBox);

    auto *actionsRow = new QHBoxLayout;
    auto *quickBtn = new QPushButton("Run Quick Scan");
    auto *homeBtn = new QPushButton("Run Home Scan");
    auto *persBtn = new QPushButton("Audit Persistence");
    connect(quickBtn, &QPushButton::clicked, this, [this] {
        tabs_->setCurrentIndex(1);
        modeCombo_->setCurrentIndex(0);
        startScan();
    });
    connect(homeBtn, &QPushButton::clicked, this, [this] {
        tabs_->setCurrentIndex(1);
        modeCombo_->setCurrentIndex(1);
        startScan();
    });
    connect(persBtn, &QPushButton::clicked, this, [this] {
        runPersistenceAudit();
        tabs_->setCurrentIndex(2);
    });
    actionsRow->addWidget(quickBtn);
    actionsRow->addWidget(homeBtn);
    actionsRow->addWidget(persBtn);
    actionsRow->addStretch();
    root->addLayout(actionsRow);

    auto *alertsBox = new QGroupBox("Recent Real-Time Alerts");
    auto *alertsLay = new QVBoxLayout(alertsBox);
    rtAlertsBox_ = new QPlainTextEdit;
    rtAlertsBox_->setReadOnly(true);
    rtAlertsBox_->setPlaceholderText("No real-time alerts yet.");
    alertsLay->addWidget(rtAlertsBox_);
    root->addWidget(alertsBox, 1);

    return w;
}

QWidget *MainWindow::buildScannerTab() {
    auto *w = new QWidget;
    auto *root = new QVBoxLayout(w);

    auto *targetRow = new QHBoxLayout;
    modeCombo_ = new QComboBox;
    modeCombo_->addItems({"Quick Scan (Downloads, Desktop, /tmp, Autostart)",
                          "Home Scan (~/ recursively)",
                          "Custom Path"});
    pathEdit_ = new QLineEdit(QDir::homePath());
    fileBtn_ = new QPushButton("File...");
    dirBtn_ = new QPushButton("Folder...");
    targetRow->addWidget(new QLabel("Mode:"));
    targetRow->addWidget(modeCombo_);
    targetRow->addWidget(pathEdit_, 1);
    targetRow->addWidget(fileBtn_);
    targetRow->addWidget(dirBtn_);
    root->addLayout(targetRow);

    auto *optRow = new QHBoxLayout;
    recursiveChk_ = new QCheckBox("Recursive");
    recursiveChk_->setChecked(true);
    archiveChk_ = new QCheckBox("Scan archives (ClamAV)");
    archiveChk_->setChecked(true);
    useClamChk_ = new QCheckBox("Include ClamAV");
    useClamChk_->setChecked(ClamAvScanner::isClamScanAvailable());
    useClamChk_->setEnabled(ClamAvScanner::isClamScanAvailable());
    daemonChk_ = new QCheckBox("Use clamd (clamdscan)");
    daemonChk_->setEnabled(ClamAvScanner::isClamdScanAvailable());
    for (auto *c : {recursiveChk_, archiveChk_, useClamChk_, daemonChk_}) {
        optRow->addWidget(c);
    }
    optRow->addStretch();
    root->addLayout(optRow);

    auto *btnRow = new QHBoxLayout;
    scanBtn_ = new QPushButton("Start Scan");
    stopBtn_ = new QPushButton("Stop");
    stopBtn_->setEnabled(false);
    updateBtn_ = new QPushButton("Update ClamAV Definitions");
    updateBtn_->setEnabled(ClamAvScanner::isFreshClamAvailable());
    btnRow->addWidget(scanBtn_);
    btnRow->addWidget(stopBtn_);
    btnRow->addStretch();
    btnRow->addWidget(updateBtn_);
    root->addLayout(btnRow);

    progress_ = new QProgressBar;
    progress_->setRange(0, 1);
    progress_->setTextVisible(false);
    statusLbl_ = new QLabel("Idle");
    statusLbl_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    root->addWidget(progress_);
    root->addWidget(statusLbl_);

    threatsTable_ = new QTableWidget(0, 5);
    threatsTable_->setHorizontalHeaderLabels({"File", "Threat", "Engine", "Risk", "Action"});
    threatsTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    threatsTable_->horizontalHeader()->setStretchLastSection(true);
    threatsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    threatsTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    threatsTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    root->addWidget(threatsTable_, 1);

    explanationLbl_ = new QLabel("Select a finding above to read its plain-language explanation and choose an action.");
    explanationLbl_->setWordWrap(true);
    root->addWidget(explanationLbl_);

    auto *actionRow = new QHBoxLayout;
    auto *inspectBtn = new QPushButton("Inspect Details");
    auto *quarBtn = new QPushButton("Quarantine Selected");
    auto *trustBtn = new QPushButton("Trust / Allowlist Selected");
    actionRow->addWidget(inspectBtn);
    actionRow->addWidget(quarBtn);
    actionRow->addWidget(trustBtn);
    actionRow->addStretch();
    root->addLayout(actionRow);

    connect(modeCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onScanModeChanged);
    connect(fileBtn_, &QPushButton::clicked, this, &MainWindow::browseFile);
    connect(dirBtn_, &QPushButton::clicked, this, &MainWindow::browseFolder);
    connect(scanBtn_, &QPushButton::clicked, this, &MainWindow::startScan);
    connect(stopBtn_, &QPushButton::clicked, this, &MainWindow::stopScan);
    connect(updateBtn_, &QPushButton::clicked, this, &MainWindow::updateDefinitions);
    connect(threatsTable_, &QTableWidget::itemSelectionChanged, this, [this] {
        const int row = threatsTable_->currentRow();
        if (row >= 0 && row < findings_.size()) {
            const auto &f = findings_.at(row);
            explanationLbl_->setText(
                QString("[%1 | %2] %3").arg(riskToString(f.risk), f.engine, f.explanation));
        }
    });
    connect(inspectBtn, &QPushButton::clicked, this, &MainWindow::inspectSelectedFinding);
    connect(quarBtn, &QPushButton::clicked, this, &MainWindow::quarantineSelectedFinding);
    connect(trustBtn, &QPushButton::clicked, this, &MainWindow::trustSelectedFinding);

    onScanModeChanged(0);
    return w;
}

QWidget *MainWindow::buildPersistenceTab() {
    auto *w = new QWidget;
    auto *root = new QVBoxLayout(w);

    auto *topRow = new QHBoxLayout;
    auto *refreshBtn = new QPushButton("Run Persistence Audit");
    connect(refreshBtn, &QPushButton::clicked, this, &MainWindow::runPersistenceAudit);
    topRow->addWidget(new QLabel("Checks XDG autostart, systemd user units, shell profiles, crontab, and LD_PRELOAD."));
    topRow->addStretch();
    topRow->addWidget(refreshBtn);
    root->addLayout(topRow);

    persistenceTable_ = new QTableWidget(0, 5);
    persistenceTable_->setHorizontalHeaderLabels({"Category", "Name", "Risk", "Location", "Command / Detail"});
    persistenceTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    persistenceTable_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    persistenceTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    persistenceTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    persistenceTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    root->addWidget(persistenceTable_, 1);

    persistenceDetailLbl_ = new QLabel("Select an entry to see why it was flagged or classified.");
    persistenceDetailLbl_->setWordWrap(true);
    root->addWidget(persistenceDetailLbl_);

    connect(persistenceTable_, &QTableWidget::itemSelectionChanged, this, [this] {
        const int row = persistenceTable_->currentRow();
        if (row >= 0 && row < persistenceItems_.size()) {
            const auto &item = persistenceItems_.at(row);
            persistenceDetailLbl_->setText(
                QString("[%1] %2 — %3").arg(riskToString(item.risk), item.name, item.explanation));
        }
    });

    return w;
}

QWidget *MainWindow::buildQuarantineTab() {
    auto *w = new QWidget;
    auto *root = new QVBoxLayout(w);

    auto *split = new QSplitter(Qt::Vertical);

    auto *qBox = new QGroupBox("Quarantined Files");
    auto *qLay = new QVBoxLayout(qBox);
    quarantineTable_ = new QTableWidget(0, 4);
    quarantineTable_->setHorizontalHeaderLabels({"Original Path", "Threat", "Quarantined At", "SHA-256"});
    quarantineTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    quarantineTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    quarantineTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    quarantineTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    qLay->addWidget(quarantineTable_);

    auto *qBtns = new QHBoxLayout;
    auto *restoreBtn = new QPushButton("Restore Selected");
    auto *delBtn = new QPushButton("Delete Permanently");
    auto *openDirBtn = new QPushButton("Open Quarantine Folder");
    connect(restoreBtn, &QPushButton::clicked, this, &MainWindow::restoreSelectedQuarantine);
    connect(delBtn, &QPushButton::clicked, this, &MainWindow::deleteSelectedQuarantine);
    connect(openDirBtn, &QPushButton::clicked, this, [this] {
        QDir().mkpath(quarantineMgr_.quarantineDir());
        QDesktopServices::openUrl(QUrl::fromLocalFile(quarantineMgr_.quarantineDir()));
    });
    qBtns->addWidget(restoreBtn);
    qBtns->addWidget(delBtn);
    qBtns->addStretch();
    qBtns->addWidget(openDirBtn);
    qLay->addLayout(qBtns);
    split->addWidget(qBox);

    auto *tBox = new QGroupBox("Trusted / Allowlisted Items");
    auto *tLay = new QVBoxLayout(tBox);
    trustTable_ = new QTableWidget(0, 4);
    trustTable_->setHorizontalHeaderLabels({"Path", "SHA-256", "Reason", "Added At"});
    trustTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    trustTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    trustTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    trustTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    tLay->addWidget(trustTable_);

    auto *tBtns = new QHBoxLayout;
    auto *untrustBtn = new QPushButton("Remove Selected Trust");
    connect(untrustBtn, &QPushButton::clicked, this, &MainWindow::removeSelectedTrust);
    tBtns->addWidget(untrustBtn);
    tBtns->addStretch();
    tLay->addLayout(tBtns);
    split->addWidget(tBox);

    root->addWidget(split);
    return w;
}

QWidget *MainWindow::buildLogTab() {
    auto *w = new QWidget;
    auto *root = new QVBoxLayout(w);
    logView_ = new QPlainTextEdit;
    logView_->setReadOnly(true);
    logView_->setMaximumBlockCount(5000);
    root->addWidget(logView_);
    return w;
}

void MainWindow::toggleRealtime(bool enabled) {
    if (enabled) {
        if (!realtimeMonitor_.start()) {
            QMessageBox::warning(this, "Osprey", "Could not start real-time protection.");
        }
    } else {
        realtimeMonitor_.stop();
    }
}

void MainWindow::onRealtimeFileChanged(const QString &filePath) {
    if (auto finding = scanEngine_.scanSingleFile(filePath)) {
        rtAlertsBox_->appendPlainText(
            QString("[%1] %2 -> %3 (%4)\n  %5")
                .arg(QDateTime::currentDateTime().toString("HH:mm:ss"),
                     finding->filePath,
                     finding->threatName,
                     riskToString(finding->risk),
                     finding->explanation));
        addFindingRow(*finding);
        appendLog(QString("REALTIME ALERT: %1 -> %2").arg(finding->filePath, finding->threatName));
    }
}

void MainWindow::onScanModeChanged(int index) {
    const bool custom = (index == 2);
    pathEdit_->setEnabled(custom);
    fileBtn_->setEnabled(custom);
    dirBtn_->setEnabled(custom);
    if (index == 0) {
        pathEdit_->setText(ScanEngine::quickScanTargets().join("; "));
    } else if (index == 1) {
        pathEdit_->setText(QDir::homePath());
    }
}

void MainWindow::browseFile() {
    const QString f = QFileDialog::getOpenFileName(this, "Choose file to scan", pathEdit_->text());
    if (!f.isEmpty()) pathEdit_->setText(f);
}

void MainWindow::browseFolder() {
    const QString d = QFileDialog::getExistingDirectory(this, "Choose folder to scan", pathEdit_->text());
    if (!d.isEmpty()) pathEdit_->setText(d);
}

void MainWindow::startScan() {
    QStringList targets;
    const int mode = modeCombo_->currentIndex();
    if (mode == 0) {
        targets = ScanEngine::quickScanTargets();
    } else if (mode == 1) {
        targets << QDir::homePath();
    } else {
        const QString target = pathEdit_->text().trimmed();
        if (!QFileInfo::exists(target)) {
            QMessageBox::warning(this, "Osprey", "The selected path does not exist.");
            return;
        }
        targets << target;
    }

    findings_.clear();
    threatsTable_->setRowCount(0);
    explanationLbl_->setText("Scanning...");
    setScanningUi(true);
    appendLog("Starting scan on: " + targets.join(", "));

    scanEngine_.startScan(targets,
                          recursiveChk_->isChecked(),
                          archiveChk_->isChecked(),
                          useClamChk_->isChecked(),
                          daemonChk_->isChecked());
}

void MainWindow::stopScan() {
    scanEngine_.stopScan();
    appendLog("Stopping scan...");
}

void MainWindow::updateDefinitions() {
    updateBtn_->setEnabled(false);
    progress_->setRange(0, 0);
    statusLbl_->setText("Updating ClamAV definitions...");
    scanEngine_.clamAvScanner().updateDefinitions();
}

void MainWindow::onScanProgress(int filesScanned, const QString &currentFile) {
    statusLbl_->setText(QString("Scanning (%1 files)... %2").arg(filesScanned).arg(currentFile));
}

void MainWindow::onFindingDetected(const Finding &finding) {
    addFindingRow(finding);
    appendLog(QString("THREAT [%1/%2]: %3 -> %4")
                  .arg(finding.engine, riskToString(finding.risk), finding.filePath, finding.threatName));
}

void MainWindow::onScanCompleted(const ScanStats &stats, bool cancelled) {
    setScanningUi(false);
    const QString msg = cancelled
                            ? QString("Scan stopped. Files scanned: %1, Threats: %2")
                                  .arg(stats.filesScanned)
                                  .arg(stats.threatsFound)
                            : QString("Scan complete in %1 ms — Files: %2, Threats: %3, Trusted skipped: %4")
                                  .arg(stats.elapsedMs)
                                  .arg(stats.filesScanned)
                                  .arg(stats.threatsFound)
                                  .arg(stats.skippedTrusted);
    statusLbl_->setText(msg);
    appendLog(msg);
    if (findings_.isEmpty()) {
        explanationLbl_->setText("No threats detected.");
    }
}

void MainWindow::addFindingRow(const Finding &f) {
    findings_.append(f);
    const int row = threatsTable_->rowCount();
    threatsTable_->insertRow(row);
    threatsTable_->setItem(row, 0, new QTableWidgetItem(f.filePath));
    threatsTable_->setItem(row, 1, new QTableWidgetItem(f.threatName));
    threatsTable_->setItem(row, 2, new QTableWidgetItem(f.engine));
    threatsTable_->setItem(row, 3, new QTableWidgetItem(riskToString(f.risk)));
    threatsTable_->setItem(row, 4, new QTableWidgetItem(actionToString(f.action)));
}

void MainWindow::inspectSelectedFinding() {
    const int row = threatsTable_->currentRow();
    if (row < 0 || row >= findings_.size()) return;
    const auto &f = findings_.at(row);
    QMessageBox::information(
        this,
        "Threat Details",
        QString("File: %1\nThreat: %2\nEngine: %3\nRisk: %4\nSHA-256: %5\n\nExplanation:\n%6")
            .arg(f.filePath, f.threatName, f.engine, riskToString(f.risk),
                 f.sha256.isEmpty() ? "(not computed)" : f.sha256, f.explanation));
}

void MainWindow::quarantineSelectedFinding() {
    const int row = threatsTable_->currentRow();
    if (row < 0 || row >= findings_.size()) return;

    Finding &f = findings_[row];
    QString err;
    if (!quarantineMgr_.quarantineFile(f, nullptr, &err)) {
        QMessageBox::warning(this, "Quarantine Failed", err);
        return;
    }
    f.action = FindingAction::Quarantined;
    threatsTable_->item(row, 4)->setText(actionToString(f.action));
    appendLog("Quarantined: " + f.filePath);
    refreshQuarantineAndTrust();
}

void MainWindow::trustSelectedFinding() {
    const int row = threatsTable_->currentRow();
    if (row < 0 || row >= findings_.size()) return;

    Finding &f = findings_[row];
    const QString sha = f.sha256.isEmpty() ? HashScanner::computeSha256(f.filePath) : f.sha256;
    if (!trustStore_.addTrust(sha, f.filePath, "User allowlisted (" + f.threatName + ")")) {
        QMessageBox::warning(this, "Trust Failed", "Could not save trust entry.");
        return;
    }
    f.action = FindingAction::Trusted;
    threatsTable_->item(row, 4)->setText(actionToString(f.action));
    appendLog("Trusted: " + f.filePath);
    refreshQuarantineAndTrust();
}

void MainWindow::runPersistenceAudit() {
    persistenceItems_ = persistenceChecker_.runAudit();
    persistenceTable_->setRowCount(0);
    int suspiciousCount = 0;

    for (const auto &item : persistenceItems_) {
        if (item.suspicious) ++suspiciousCount;
        const int row = persistenceTable_->rowCount();
        persistenceTable_->insertRow(row);
        persistenceTable_->setItem(row, 0, new QTableWidgetItem(item.category));
        persistenceTable_->setItem(row, 1, new QTableWidgetItem(item.name));
        persistenceTable_->setItem(row, 2, new QTableWidgetItem(riskToString(item.risk)));
        persistenceTable_->setItem(row, 3, new QTableWidgetItem(item.location));
        persistenceTable_->setItem(row, 4, new QTableWidgetItem(item.commandOrDetail));
    }

    persistenceDetailLbl_->setText(
        QString("Audited %1 persistence entries (%2 suspicious).")
            .arg(persistenceItems_.size())
            .arg(suspiciousCount));
    appendLog(persistenceDetailLbl_->text());
}

void MainWindow::refreshQuarantineAndTrust() {
    quarantineEntries_ = trustStore_.listQuarantine();
    quarantineTable_->setRowCount(0);
    for (const auto &e : quarantineEntries_) {
        const int row = quarantineTable_->rowCount();
        quarantineTable_->insertRow(row);
        quarantineTable_->setItem(row, 0, new QTableWidgetItem(e.originalPath));
        quarantineTable_->setItem(row, 1, new QTableWidgetItem(e.threatName));
        quarantineTable_->setItem(row, 2, new QTableWidgetItem(e.quarantinedAt.toLocalTime().toString("yyyy-MM-dd HH:mm")));
        quarantineTable_->setItem(row, 3, new QTableWidgetItem(e.sha256));
    }

    trustEntries_ = trustStore_.listTrusted();
    trustTable_->setRowCount(0);
    for (const auto &t : trustEntries_) {
        const int row = trustTable_->rowCount();
        trustTable_->insertRow(row);
        trustTable_->setItem(row, 0, new QTableWidgetItem(t.path));
        trustTable_->setItem(row, 1, new QTableWidgetItem(t.sha256));
        trustTable_->setItem(row, 2, new QTableWidgetItem(t.reason));
        trustTable_->setItem(row, 3, new QTableWidgetItem(t.addedAt.toLocalTime().toString("yyyy-MM-dd HH:mm")));
    }
}

void MainWindow::restoreSelectedQuarantine() {
    const int row = quarantineTable_->currentRow();
    if (row < 0 || row >= quarantineEntries_.size()) return;
    QString err;
    if (!quarantineMgr_.restoreFile(quarantineEntries_.at(row), &err)) {
        QMessageBox::warning(this, "Restore Failed", err);
    } else {
        appendLog("Restored from quarantine: " + quarantineEntries_.at(row).originalPath);
    }
    refreshQuarantineAndTrust();
}

void MainWindow::deleteSelectedQuarantine() {
    const int row = quarantineTable_->currentRow();
    if (row < 0 || row >= quarantineEntries_.size()) return;
    const auto &entry = quarantineEntries_.at(row);
    if (QMessageBox::question(this, "Delete Permanently",
                              "Permanently delete quarantined file?\n" + entry.originalPath) != QMessageBox::Yes) {
        return;
    }
    QString err;
    if (!quarantineMgr_.deleteQuarantined(entry, &err)) {
        QMessageBox::warning(this, "Delete Failed", err);
    } else {
        appendLog("Permanently deleted: " + entry.originalPath);
    }
    refreshQuarantineAndTrust();
}

void MainWindow::removeSelectedTrust() {
    const int row = trustTable_->currentRow();
    if (row < 0 || row >= trustEntries_.size()) return;
    const auto &t = trustEntries_.at(row);
    trustStore_.removeTrust(t.sha256, t.path);
    appendLog("Removed trust entry: " + t.path);
    refreshQuarantineAndTrust();
}

void MainWindow::setScanningUi(bool scanning) {
    scanBtn_->setEnabled(!scanning);
    stopBtn_->setEnabled(scanning);
    updateBtn_->setEnabled(!scanning && ClamAvScanner::isFreshClamAvailable());
    progress_->setRange(0, scanning ? 0 : 1);
}

void MainWindow::appendLog(const QString &text) {
    if (!logView_) return;
    logView_->appendPlainText(
        QString("[%1] %2").arg(QDateTime::currentDateTime().toString("HH:mm:ss"), text));
}

} // namespace osprey
