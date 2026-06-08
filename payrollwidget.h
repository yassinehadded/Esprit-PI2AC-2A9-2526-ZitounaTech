#ifndef PAYROLLWIDGET_H
#define PAYROLLWIDGET_H

#include "payrollaianalyzer.h"

#include <QShowEvent>
#include <QWidget>

class QVBoxLayout;

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QProgressBar;
class QPushButton;
class QTableWidget;
class QFrame;
class QChartView;
class QChart;
class QSpinBox;
class QTextEdit;
class FinanceAiClient;
class QTimer;

class PayrollWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PayrollWidget(QWidget *parent = nullptr);

signals:
    void payrollDataChanged();

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void onEmployeeChanged(int index);
    void onPeriodChanged();
    void onComponentChanged();
    void onSaveClicked();
    void onExportPdfClicked();
    void onExportCsvClicked();
    void onPrintClicked();
    void onRefreshHistoryClicked();
    void onAnalyzeHrFactorsClicked();
    void onAiResponseReady(const QString &answer);
    void onAiRequestFailed(const QString &errorMessage);

private:
    void buildUi();
    void buildAiPanel(QWidget *parent, QVBoxLayout *bodyLay);
    void detectDbTables();
    void loadEmployees();
    void loadEmployeeCard(int employeeId);
    double loadOvertimeAmountForPeriod(int employeeId, int year, int month) const;
    void loadOrCreatePayrollRow(int employeeId, int year, int month);
    void recalcFinalSalary();
    void updateHistoryTable();
    void rebuildEvolutionChart();
    void showToast(const QString &text, bool error = false);

    void refreshLocalRhAnalysis();
    void updateRhScoreUi(const PayrollHrSnapshot &snapshot);
    void runFullAiAnalysis();
    void dispatchNextAiPrompt();
    void finishAiPipeline();
    void refreshAiHistoryTable();
    void pushAiAlert(const QString &icon, const QString &text, const QString &colorHex);
    void applySuggestedBonusToForm(double amount);
    double parseBonusAmount(const QString &text) const;
    static QString firstLineSummary(const QString &text, int maxLen = 220);

    QComboBox *m_employeeCombo = nullptr;
    QComboBox *m_deptFilterCombo = nullptr;
    QSpinBox *m_yearSpin = nullptr;
    QSpinBox *m_monthSpin = nullptr;
    QLineEdit *m_searchEdit = nullptr;

    QLabel *m_avatarLabel = nullptr;
    QLabel *m_idLabel = nullptr;
    QLabel *m_nameLabel = nullptr;
    QLabel *m_posteLabel = nullptr;
    QLabel *m_deptLabel = nullptr;
    QLabel *m_contractLabel = nullptr;

    QComboBox *m_contractCombo = nullptr;
    QDoubleSpinBox *m_baseSpin = nullptr;
    QDoubleSpinBox *m_bonusSpin = nullptr;
    QDoubleSpinBox *m_overtimeSpin = nullptr;
    QDoubleSpinBox *m_deductionSpin = nullptr;
    QDoubleSpinBox *m_attendanceBonusSpin = nullptr;
    QDoubleSpinBox *m_performanceBonusSpin = nullptr;

    QLabel *m_finalSalaryLabel = nullptr;
    QLabel *m_costIndicatorLabel = nullptr;
    QLabel *m_otStatsLabel = nullptr;
    QChartView *m_chartView = nullptr;
    QChart *m_chart = nullptr;

    QTableWidget *m_historyTable = nullptr;
    QPushButton *m_saveBtn = nullptr;
    QLabel *m_dbBanner = nullptr;

    // --- Intelligence IA paie ---
    QPushButton *m_analyzeHrBtn = nullptr;
    QProgressBar *m_rhScoreBar = nullptr;
    QLabel *m_rhBadgeLabel = nullptr;
    QLabel *m_rhFactorsLabel = nullptr;
    QLabel *m_bonusCardLabel = nullptr;
    QLabel *m_rewardCardLabel = nullptr;
    QLabel *m_sanctionCardLabel = nullptr;
    QListWidget *m_aiAlertsList = nullptr;
    QTextEdit *m_aiAnalysisText = nullptr;
    QTableWidget *m_aiHistoryTable = nullptr;
    QLabel *m_aiApiBanner = nullptr;

    FinanceAiClient *m_payrollAiClient = nullptr;
    QTimer *m_autoAnalyzeTimer = nullptr;
    PayrollHrSnapshot m_lastSnapshot;
    QString m_aiContextJson;
    int m_aiPipelineStep = 0;
    bool m_aiBusy = false;
    bool m_autoAiScheduled = false;
    QString m_lastBonusAiText;
    QString m_lastSanctionAiText;
    QString m_lastRewardAiText;

    int m_currentPayrollId = -1;
    bool m_tablesOk = false;
    bool m_firstShowDone = false;
    bool m_manualAiRun = false;
};

#endif // PAYROLLWIDGET_H
