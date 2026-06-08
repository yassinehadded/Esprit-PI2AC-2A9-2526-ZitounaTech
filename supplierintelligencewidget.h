#ifndef SUPPLIERINTELLIGENCEWIDGET_H
#define SUPPLIERINTELLIGENCEWIDGET_H

#include "supplierinvoiceanalyzer.h"

#include <QWidget>

class FinanceAiClient;
class QChartView;
class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;
class QTableWidget;
class QTextEdit;

class SupplierIntelligenceWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SupplierIntelligenceWidget(const QString &connectionName, QWidget *parent = nullptr);

    void refreshAnalysis();

private slots:
    void onAnalyzeClicked();
    void onSupplierSelected();
    void onAiSummaryClicked();
    void onAiReady(const QString &text);
    void onAiFailed(const QString &err);

private:
    QString                    m_connectionName;
    SupplierInvoiceAnalyzer    m_analyzer;
    SupplierPortfolioReport    m_report;
    FinanceAiClient           *m_aiClient = nullptr;
    int                        m_selectedSupplierId = -1;
    bool                       m_aiPending = false;
    bool                       m_analysisDone = false;

    QPushButton   *m_btnAnalyze = nullptr;
    QPushButton   *m_btnAi = nullptr;
    QLabel        *m_lblStatus = nullptr;
    QLabel        *m_lblKpiFactures = nullptr;
    QLabel        *m_lblKpiDepenses = nullptr;
    QLabel        *m_lblKpiScore = nullptr;
    QLabel        *m_lblKpiAlertes = nullptr;
    QLabel        *m_alertBanner = nullptr;
    QLabel        *m_lblForecast = nullptr;
    QProgressBar  *m_scoreBar = nullptr;
    QLabel        *m_lblSupplierTitle = nullptr;
    QTableWidget  *m_supplierTable = nullptr;
    QTableWidget  *m_invoiceTable = nullptr;
    QListWidget   *m_globalAlertsList = nullptr;
    QListWidget   *m_supplierAlertsList = nullptr;
    QTextEdit     *m_recommendationsText = nullptr;
    QTextEdit     *m_detailText = nullptr;
    QTextEdit     *m_aiText = nullptr;
    QChartView    *m_barChart = nullptr;
    QChartView    *m_lineChart = nullptr;
    QChartView    *m_heatChart = nullptr;

    void setupUi();
    void applyStyles();
    void setAnalysisBusy(bool busy);
    void populateSupplierTable();
    void populateInvoiceTable(int idFournisseur);
    void updateGlobalAlertsAndRecommendations();
    void updateAlertBanner();
    void updateCharts();
    void showSupplierDetail(const SupplierInvoiceKpi *kpi);
    const SupplierInvoiceKpi *selectedKpi() const;
};

#endif // SUPPLIERINTELLIGENCEWIDGET_H
