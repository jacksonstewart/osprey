#pragma once

#include "core/PersistenceChecker.h"
#include "core/QuarantineManager.h"
#include "core/RealtimeMonitor.h"
#include "core/ScanEngine.h"
#include "core/TrustStore.h"
#include "core/Types.h"

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QMainWindow>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QTabWidget>
#include <QTableWidget>

namespace osprey {

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void toggleRealtime(bool enabled);
    void onRealtimeFileChanged(const QString &filePath);

    void onScanModeChanged(int index);
    void browseFile();
    void browseFolder();
    void startScan();
    void stopScan();
    void updateDefinitions();

    void onScanProgress(int filesScanned, const QString &currentFile);
    void onFindingDetected(const osprey::Finding &finding);
    void onScanCompleted(const osprey::ScanStats &stats, bool cancelled);

    void quarantineSelectedFinding();
    void trustSelectedFinding();
    void inspectSelectedFinding();

    void runPersistenceAudit();
    void refreshQuarantineAndTrust();
    void restoreSelectedQuarantine();
    void deleteSelectedQuarantine();
    void removeSelectedTrust();

private:
    void setupUi();
    QWidget *buildDashboardTab();
    QWidget *buildScannerTab();
    QWidget *buildPersistenceTab();
    QWidget *buildQuarantineTab();
    QWidget *buildLogTab();

    void setScanningUi(bool scanning);
    void appendLog(const QString &text);
    void addFindingRow(const Finding &f);

    TrustStore trustStore_;
    QuarantineManager quarantineMgr_;
    ScanEngine scanEngine_;
    PersistenceChecker persistenceChecker_;
    RealtimeMonitor realtimeMonitor_;

    QList<Finding> findings_;
    QList<PersistenceItem> persistenceItems_;
    QList<QuarantineEntry> quarantineEntries_;
    QList<TrustEntry> trustEntries_;

    QTabWidget *tabs_ = nullptr;

    // Dashboard
    QLabel *rtStatusLbl_ = nullptr;
    QPushButton *rtToggleBtn_ = nullptr;
    QLabel *engineSummaryLbl_ = nullptr;
    QPlainTextEdit *rtAlertsBox_ = nullptr;

    // Scanner
    QComboBox *modeCombo_ = nullptr;
    QLineEdit *pathEdit_ = nullptr;
    QPushButton *fileBtn_ = nullptr;
    QPushButton *dirBtn_ = nullptr;
    QCheckBox *recursiveChk_ = nullptr;
    QCheckBox *archiveChk_ = nullptr;
    QCheckBox *useClamChk_ = nullptr;
    QCheckBox *daemonChk_ = nullptr;
    QPushButton *scanBtn_ = nullptr;
    QPushButton *stopBtn_ = nullptr;
    QPushButton *updateBtn_ = nullptr;
    QProgressBar *progress_ = nullptr;
    QLabel *statusLbl_ = nullptr;
    QTableWidget *threatsTable_ = nullptr;
    QLabel *explanationLbl_ = nullptr;

    // Persistence
    QTableWidget *persistenceTable_ = nullptr;
    QLabel *persistenceDetailLbl_ = nullptr;

    // Quarantine & Trust
    QTableWidget *quarantineTable_ = nullptr;
    QTableWidget *trustTable_ = nullptr;

    // Log
    QPlainTextEdit *logView_ = nullptr;
};

} // namespace osprey
