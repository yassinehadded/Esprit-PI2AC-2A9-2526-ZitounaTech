#ifndef STOCKANALYTICSDASHBOARD_H
#define STOCKANALYTICSDASHBOARD_H

#include <QWidget>
#include <QMap>
#include "stockaiengine.h"

#include <QLabel>
#include <QPushButton>
#include <QFrame>
#include <QTableWidget>
#include <QProgressBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>

// Qt Charts individual includes (like overtimewidget.h)
#include <QtCharts/QChartView>
#include <QtCharts/QChart>
#include <QtCharts/QLineSeries>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QPieSeries>

class QStackedWidget;
class QScrollArea;
class QComboBox;
class QCheckBox;
class QPlainTextEdit;
class FinanceAiClient;

// =============================================================================
// StockAnalyticsDashboard - Enterprise-grade AI Analytics Dashboard
// Modern UI with Qt Charts, KPI cards, and real-time updates
// =============================================================================
class StockAnalyticsDashboard : public QWidget
{
    Q_OBJECT

public:
    explicit StockAnalyticsDashboard(QWidget *parent = nullptr);
    ~StockAnalyticsDashboard();

    void refreshDashboard();
    void setStockId(int idStock);

private slots:
    void onRefreshClicked();
    void onPredictAllClicked();
    void onGenerateAlertsClicked();
    void onViewRecommendationsClicked();
    void onStockSelected(int idStock);
    void onAlertClicked(int idAlert);

private:
    void setupUI();
    void setupKPISection();
    void setupChartsSection();
    void setupAlertsSection();
    void setupRecommendationsSection();
    void setupControlPanel();

    /** Indices stables pour lier les QLabel KPI (évite les comparaisons tr() fragiles). */
    enum KpiSlot {
        KpiStockTotal = 0,
        KpiRotation,
        KpiUtilization,
        KpiPerformance,
        KpiDailyConsumption,
        KpiDaysToDepletion,
        KpiActiveAlerts,
        KpiConfidence
    };

    void createKPICard(KpiSlot slot, const QString &title, const QString &value,
                       const QString &subtitle, const QString &color,
                       QGridLayout *layout, int row, int col);
    void updateKPICards();

    // Charts
    void createStockEvolutionChart();
    void createPredictionChart();
    void createConsumptionChart();
    void createPerformanceChart();
    void updateCharts();

    // Alerts
    void createAlertCard(const StockAlert &alert, QVBoxLayout *layout);
    void updateAlertsSection();

    // Recommendations
    void createRecommendationCard(const StockRecommendation &reco, QVBoxLayout *layout);
    void updateRecommendationsSection();

    // Stock selection
    void populateStockCombo();
    void loadDashboardDataEmpty();
    void applyDarkTheme(bool dark);
    void onBriefingAiClicked();

    void requestStockAiSummary(const QString &userQuestion, const QString &contextData);
    QString formatRecommendationsContext(const QVector<StockRecommendation> &recs) const;
    QString formatAlertsContext(const QVector<StockAlert> &newAlerts, const QVector<StockAlert> &active) const;

    void updateStockTable();

    // Styling
    QString getCardStyle(const QString &borderColor);
    QString getKPICardStyle(const QString &bgColor, const QString &textColor);
    QString getButtonStyle(const QString &bgColor, const QString &hoverColor);
    QString getTableStyle();

    // Data loading
    void loadDashboardData();
    void loadAnalytics(int idStock);
    void loadPredictions(int idStock);

    // Members
    int m_currentStockId = -1;
    StockAIEngine *m_aiEngine = nullptr;

    // KPI Widgets
    QLabel *m_kpiTotalStock = nullptr;
    QLabel *m_kpiRotationRate = nullptr;
    QLabel *m_kpiUtilizationRate = nullptr;
    QLabel *m_kpiPerformanceScore = nullptr;
    QLabel *m_kpiDailyConsumption = nullptr;
    QLabel *m_kpiDaysUntilDepletion = nullptr;
    QLabel *m_kpiActiveAlerts = nullptr;
    QLabel *m_kpiConfidenceScore = nullptr;

    // Chart Widgets
    QChartView *m_stockEvolutionChartView = nullptr;
    QChartView *m_predictionChartView = nullptr;
    QChartView *m_consumptionChartView = nullptr;
    QChartView *m_performanceChartView = nullptr;

    QChart *m_stockEvolutionChart = nullptr;
    QChart *m_predictionChart = nullptr;
    QChart *m_consumptionChart = nullptr;
    QChart *m_performanceChart = nullptr;

    // Alert Widgets
    QFrame *m_alertsFrame = nullptr;
    QVBoxLayout *m_alertsLayout = nullptr;

    // Recommendation Widgets
    QFrame *m_recommendationsFrame = nullptr;
    QVBoxLayout *m_recommendationsLayout = nullptr;

    // Control Widgets
    QPushButton *m_refreshBtn = nullptr;
    QPushButton *m_predictAllBtn = nullptr;
    QPushButton *m_generateAlertsBtn = nullptr;
    QPushButton *m_viewRecommendationsBtn = nullptr;
    QComboBox *m_stockCombo = nullptr;
    QCheckBox *m_darkModeToggle = nullptr;
    QPushButton *m_aiBriefBtn = nullptr;
    QPlainTextEdit *m_aiBriefView = nullptr;
    FinanceAiClient *m_financeAi = nullptr;

    /** Vertical layout inside the scroll area (not the outer wrapper layout). */
    QVBoxLayout *m_bodyLayout = nullptr;

    // Stock Table (reserved / extension)
    QTableWidget *m_stockTable = nullptr;

    // Data
    StockAnalytics m_currentAnalytics;
    AdvancedPredictionResult m_currentPrediction;
    QVector<StockAlert> m_activeAlerts;
    QVector<StockRecommendation> m_recommendations;
};

#endif // STOCKANALYTICSDASHBOARD_H
