#ifndef FINANCEINTELLIGENCEWIDGET_H
#define FINANCEINTELLIGENCEWIDGET_H

#include "financeaccountantengine.h"
#include "financefraudanalyzer.h"
#include "financerecommendationengine.h"

#include <QWidget>

class FinanceAiClient;
class QChartView;
class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;
class QTableWidget;
class QTextEdit;
class QTabWidget;

class FinanceIntelligenceWidget : public QWidget
{
    Q_OBJECT

public:
    explicit FinanceIntelligenceWidget(const QString &connectionName,
                                       QWidget *parent = nullptr);

    void runInitialAnalysis();

private slots:
    void onAnalyzeFraudClicked();
    void onFraudAiReady(const QString &text);
    void onFraudAiFailed(const QString &err);
    void onGenerateRecommendationsClicked();
    void onRecoAiReady(const QString &text);
    void onRecoAiFailed(const QString &err);
    void onExportFraudPdfClicked();
    void onAccountantAnalyzeClicked();
    void onAccountantAiClicked();
    void onAccountantAiReady(const QString &text);
    void onAccountantAiFailed(const QString &err);

private:
    FinanceAiClient           *m_fraudAiClient = nullptr;
    FinanceAiClient           *m_recoAiClient = nullptr;
    FinanceAiClient           *m_accountantAiClient = nullptr;
    QString                    m_connectionName;
    FinanceFraudAnalyzer        m_fraudEngine;
    FinanceRecommendationEngine m_recoEngine;
    FinanceAccountantEngine     m_accountantEngine;
    AccountantReport            m_accountantReport;
    QList<FraudAnalysisRow>    m_fraudRows;
    FinancialHealthReport      m_healthReport;
    bool                       m_fraudAiPending = false;
    bool                       m_recoAiPending = false;
    bool                       m_accountantAiPending = false;
    bool                       m_initialAnalysisDone = false;

    QTabWidget    *m_tabs = nullptr;
    QLabel        *m_lblSecurityScore = nullptr;
    QProgressBar  *m_securityBar = nullptr;
    QTableWidget  *m_fraudTable = nullptr;
    QTextEdit     *m_fraudAiText = nullptr;
    QLabel        *m_fraudAlertBanner = nullptr;
    QChartView    *m_fraudChart = nullptr;
    QPushButton   *m_btnRecoGenerate = nullptr;
    QLabel        *m_recoApiBanner = nullptr;
    QLabel        *m_recoScoreBadge = nullptr;
    QLabel        *m_recoKpiRevenue = nullptr;
    QLabel        *m_recoKpiEvolution = nullptr;
    QLabel        *m_recoKpiBalance = nullptr;
    QProgressBar  *m_financialScoreBar = nullptr;
    QLabel        *m_lblFinancialScore = nullptr;
    QListWidget   *m_recoInsightsList = nullptr;
    QTextEdit     *m_recoLocalText = nullptr;
    QTextEdit     *m_recoAiText = nullptr;

    QLabel        *m_acctStatus = nullptr;
    QLabel        *m_acctBanner = nullptr;
    QLabel        *m_lblAcctKpiRevenue = nullptr;
    QLabel        *m_lblAcctKpiExpenses = nullptr;
    QLabel        *m_lblAcctKpiCharges = nullptr;
    QLabel        *m_lblAcctKpiScore = nullptr;
    QProgressBar  *m_acctHealthBar = nullptr;
    QListWidget   *m_acctAlertsList = nullptr;
    QTextEdit     *m_acctRecoText = nullptr;
    QTextEdit     *m_acctForecastText = nullptr;
    QTextEdit     *m_acctMemoryText = nullptr;
    QTextEdit     *m_acctAiText = nullptr;
    QChartView    *m_acctTrendChart = nullptr;
    QPushButton   *m_btnAcctAnalyze = nullptr;

    void setupUi();
    void setupRecoTab(QWidget *parent);
    void setupAccountantTab(QWidget *parent);
    void refreshRecoDashboard(const FinancialHealthReport &report);
    void setRecoBusy(bool busy);
    QString formatRecoAiHtml(const QString &plain) const;
    void refreshAccountantUi();
    void updateAccountantChart();
    void setAccountantBusy(bool busy);
    void applyStyles();
    void populateFraudTable();
    void updateFraudChart();
    void showFraudAlert(const QString &message);
    void updateSecurityIndicator();
    void persistFraudResults(const QString &aiSummary);
    void persistRecommendationResults(const QString &aiText);
};

#endif // FINANCEINTELLIGENCEWIDGET_H
