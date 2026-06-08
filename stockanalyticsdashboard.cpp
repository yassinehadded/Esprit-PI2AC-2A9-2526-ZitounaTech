#include "stockanalyticsdashboard.h"

// Qt Charts individual includes (like overtimewidget.h)
#include <QtCharts/QChartView>
#include <QtCharts/QChart>
#include <QtCharts/QLineSeries>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QPieSeries>

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QFrame>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QProgressBar>
#include <QScrollArea>
#include <QSplitter>
#include <QTimer>
#include <QMessageBox>
#include <QLocale>
#include <QFont>
#include <QDateTime>
#include <QSqlQuery>
#include <QSqlError>
#include <QComboBox>
#include <QCheckBox>
#include <QPlainTextEdit>
#include <QApplication>
#include <QSizePolicy>
#include <QtCharts/QAbstractAxis>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QValueAxis>
#include "financeaiclient.h"

namespace {
void chartRemoveAllAxes(QChart *chart)
{
    if (!chart)
        return;
    const QList<QAbstractAxis *> axes = chart->axes();
    for (QAbstractAxis *ax : axes)
        chart->removeAxis(ax);
}
} // namespace

StockAnalyticsDashboard::StockAnalyticsDashboard(QWidget *parent)
    : QWidget(parent)
{
    m_aiEngine = new StockAIEngine(this);
    m_financeAi = new FinanceAiClient(this);
    connect(m_financeAi, &FinanceAiClient::responseReady, this, [this](const QString &answer) {
        if (m_aiBriefView)
            m_aiBriefView->setPlainText(answer);
    });
    connect(m_financeAi, &FinanceAiClient::requestFailed, this, [this](const QString &err) {
        if (m_aiBriefView)
            m_aiBriefView->setPlainText(tr("Erreur IA : %1").arg(err));
    });
    setupUI();
    populateStockCombo();
    if (m_stockCombo && m_stockCombo->count() > 0) {
        m_currentStockId = m_stockCombo->currentData().toInt();
        refreshDashboard();
    } else {
        loadDashboardDataEmpty();
        updateKPICards();
        updateCharts();
    }
}

StockAnalyticsDashboard::~StockAnalyticsDashboard()
{
}

void StockAnalyticsDashboard::setupUI()
{
    setObjectName(QStringLiteral("StockAnalyticsDashboard"));
    // Outer widget follows tab size; real minimums live on scroll content (avoids fighting the tab layout).
    setMinimumSize(480, 360);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto *outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(0, 0, 0, 0);
    outerLayout->setSpacing(0);

    auto *scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("stockAiDashScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    auto *scrollInner = new QWidget();
    scrollInner->setObjectName(QStringLiteral("stockAiDashScrollInner"));
    scrollInner->setMinimumWidth(920);
    scroll->setWidget(scrollInner);

    outerLayout->addWidget(scroll, 1);

    auto *mainLayout = new QVBoxLayout(scrollInner);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(20);
    m_bodyLayout = mainLayout;

    // Header
    auto *headerFrame = new QFrame(scrollInner);
    headerFrame->setStyleSheet(QStringLiteral(
        "QFrame { background:#ffffff; border-radius:12px; border:1px solid #e2e8f0; }"));
    auto *headerLayout = new QHBoxLayout(headerFrame);
    headerLayout->setContentsMargins(20, 15, 20, 15);

    auto *title = new QLabel(tr("📊 Tableau de Bord Analytics IA - Gestion de Stock"), headerFrame);
    title->setStyleSheet(QStringLiteral(
        "QLabel { font-size:24px; font-weight:700; color:#0f172a; border:none; }"));

    auto *subtitle = new QLabel(tr("Prédictions intelligentes • Alertes automatiques • Recommandations optimisées"), headerFrame);
    subtitle->setStyleSheet(QStringLiteral(
        "QLabel { font-size:14px; color:#64748b; border:none; }"));

    headerLayout->addWidget(title);
    headerLayout->addStretch();
    headerLayout->addWidget(subtitle);

    mainLayout->addWidget(headerFrame);

    // Control Panel
    setupControlPanel();

    // KPI Section
    setupKPISection();

    // Charts Section
    setupChartsSection();

    // Alerts and Recommendations Section
    auto *bottomSplitter = new QSplitter(Qt::Horizontal, scrollInner);
    bottomSplitter->setHandleWidth(1);
    
    // Alerts Section
    setupAlertsSection();
    bottomSplitter->addWidget(m_alertsFrame);

    // Recommendations Section
    setupRecommendationsSection();
    bottomSplitter->addWidget(m_recommendationsFrame);

    bottomSplitter->setStretchFactor(0, 1);
    bottomSplitter->setStretchFactor(1, 1);
    bottomSplitter->setMinimumHeight(220);
    bottomSplitter->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::MinimumExpanding);

    // No vertical stretch between sections: prevents charts/splitter from starving KPI rows when height is tight.
    mainLayout->addWidget(bottomSplitter, 0);

    applyDarkTheme(false);
}

void StockAnalyticsDashboard::setupControlPanel()
{
    QWidget *host = findChild<QWidget *>(QStringLiteral("stockAiDashScrollInner"));
    if (!host)
        host = this;
    auto *controlFrame = new QFrame(host);
    controlFrame->setObjectName(QStringLiteral("stockAiControlFrame"));
    controlFrame->setStyleSheet(QStringLiteral(
        "QFrame { background:#ffffff; border-radius:10px; border:1px solid #e2e8f0; }"));
    auto *controlOuter = new QVBoxLayout(controlFrame);
    controlOuter->setContentsMargins(15, 10, 15, 10);
    controlOuter->setSpacing(8);

    auto *controlLayout = new QHBoxLayout();
    controlLayout->setSpacing(10);

    auto *stockLabel = new QLabel(tr("Article :"), controlFrame);
    stockLabel->setStyleSheet(QStringLiteral("QLabel { border:none; color:#475569; font-weight:600; }"));

    m_stockCombo = new QComboBox(controlFrame);
    m_stockCombo->setMinimumWidth(300);
    m_stockCombo->setToolTip(tr("Sélectionnez une ligne de stock Oracle pour analyser prévisions et alertes."));

    m_refreshBtn = new QPushButton(tr("🔄 Actualiser"), controlFrame);
    m_refreshBtn->setStyleSheet(getButtonStyle(QStringLiteral("#3b82f6"), QStringLiteral("#2563eb")));
    m_refreshBtn->setMinimumHeight(40);

    m_predictAllBtn = new QPushButton(tr("🤖 Prédire Tout"), controlFrame);
    m_predictAllBtn->setStyleSheet(getButtonStyle(QStringLiteral("#8b5cf6"), QStringLiteral("#7c3aed")));
    m_predictAllBtn->setMinimumHeight(40);

    m_generateAlertsBtn = new QPushButton(tr("🔔 Générer Alertes"), controlFrame);
    m_generateAlertsBtn->setStyleSheet(getButtonStyle(QStringLiteral("#f59e0b"), QStringLiteral("#d97706")));
    m_generateAlertsBtn->setMinimumHeight(40);

    m_viewRecommendationsBtn = new QPushButton(tr("💡 Recommandations"), controlFrame);
    m_viewRecommendationsBtn->setStyleSheet(getButtonStyle(QStringLiteral("#10b981"), QStringLiteral("#059669")));
    m_viewRecommendationsBtn->setMinimumHeight(40);

    m_aiBriefBtn = new QPushButton(tr("🧠 Briefing IA"), controlFrame);
    m_aiBriefBtn->setStyleSheet(getButtonStyle(QStringLiteral("#0ea5e9"), QStringLiteral("#0284c7")));
    m_aiBriefBtn->setMinimumHeight(40);
    m_aiBriefBtn->setToolTip(tr("Résumé exécutif via le même pipeline Hugging Face que la finance (HUGGINGFACE_API_KEY)."));

    m_darkModeToggle = new QCheckBox(tr("Mode sombre"), controlFrame);
    m_darkModeToggle->setStyleSheet(QStringLiteral("QCheckBox { color:#475569; font-weight:600; }"));

    controlLayout->addWidget(stockLabel);
    controlLayout->addWidget(m_stockCombo);
    controlLayout->addWidget(m_refreshBtn);
    controlLayout->addWidget(m_predictAllBtn);
    controlLayout->addWidget(m_generateAlertsBtn);
    controlLayout->addWidget(m_viewRecommendationsBtn);
    controlLayout->addWidget(m_aiBriefBtn);
    controlLayout->addStretch();
    controlLayout->addWidget(m_darkModeToggle);

    m_aiBriefView = new QPlainTextEdit(controlFrame);
    m_aiBriefView->setReadOnly(true);
    m_aiBriefView->setPlaceholderText(tr("Briefing IA : synthèse fournie par le LLM (réponses JSON/Hugging Face)."));
    m_aiBriefView->setMaximumHeight(110);
    m_aiBriefView->setStyleSheet(QStringLiteral(
        "QPlainTextEdit { background:#f8fafc; border:1px solid #e2e8f0; border-radius:8px; padding:8px; "
        "font-size:12px; color:#0f172a; }"));

    controlOuter->addLayout(controlLayout);
    controlOuter->addWidget(m_aiBriefView);

    if (m_bodyLayout)
        m_bodyLayout->addWidget(controlFrame);

    connect(m_stockCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        if (!m_stockCombo || m_stockCombo->currentIndex() < 0)
            return;
        m_currentStockId = m_stockCombo->currentData().toInt();
        refreshDashboard();
    });
    connect(m_refreshBtn, &QPushButton::clicked, this, &StockAnalyticsDashboard::onRefreshClicked);
    connect(m_predictAllBtn, &QPushButton::clicked, this, &StockAnalyticsDashboard::onPredictAllClicked);
    connect(m_generateAlertsBtn, &QPushButton::clicked, this, &StockAnalyticsDashboard::onGenerateAlertsClicked);
    connect(m_viewRecommendationsBtn, &QPushButton::clicked, this, &StockAnalyticsDashboard::onViewRecommendationsClicked);
    connect(m_aiBriefBtn, &QPushButton::clicked, this, &StockAnalyticsDashboard::onBriefingAiClicked);
    connect(m_darkModeToggle, &QCheckBox::toggled, this, &StockAnalyticsDashboard::applyDarkTheme);
}

void StockAnalyticsDashboard::setupKPISection()
{
    QWidget *host = findChild<QWidget *>(QStringLiteral("stockAiDashScrollInner"));
    if (!host)
        host = this;
    auto *kpiFrame = new QFrame(host);
    kpiFrame->setMinimumHeight(210);
    kpiFrame->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    kpiFrame->setStyleSheet(QStringLiteral(
        "QFrame { background:#ffffff; border-radius:10px; border:1px solid #e2e8f0; }"));
    auto *kpiLayout = new QGridLayout(kpiFrame);
    kpiLayout->setContentsMargins(20, 20, 20, 20);
    kpiLayout->setSpacing(15);
    kpiLayout->setRowMinimumHeight(0, 104);
    kpiLayout->setRowMinimumHeight(1, 104);

    const QString dash = QStringLiteral("—");
    createKPICard(KpiStockTotal, tr("Stock Total"), dash, tr("Unités en stock"), QStringLiteral("#3b82f6"), kpiLayout, 0, 0);
    createKPICard(KpiRotation, tr("Taux de Rotation"), dash, tr("Rotations/an"), QStringLiteral("#8b5cf6"), kpiLayout, 0, 1);
    createKPICard(KpiUtilization, tr("Taux d'Utilisation"), dash, tr("%"), QStringLiteral("#10b981"), kpiLayout, 0, 2);
    createKPICard(KpiPerformance, tr("Score Performance"), dash, tr("/100"), QStringLiteral("#f59e0b"), kpiLayout, 0, 3);
    createKPICard(KpiDailyConsumption, tr("Conso. Journalière"), dash, tr("Unités/jour"), QStringLiteral("#ef4444"), kpiLayout, 1, 0);
    createKPICard(KpiDaysToDepletion, tr("Jours avant Rupture"), dash, tr("Jours"), QStringLiteral("#06b6d4"), kpiLayout, 1, 1);
    createKPICard(KpiActiveAlerts, tr("Alertes Actives"), dash, tr("Non résolues"), QStringLiteral("#ec4899"), kpiLayout, 1, 2);
    createKPICard(KpiConfidence, tr("Score de Confiance"), dash, tr("%"), QStringLiteral("#6366f1"), kpiLayout, 1, 3);

    if (m_bodyLayout)
        m_bodyLayout->addWidget(kpiFrame);
}

void StockAnalyticsDashboard::createKPICard(KpiSlot slot, const QString &title, const QString &value,
                                            const QString &subtitle, const QString &color,
                                            QGridLayout *layout, int row, int col)
{
    auto *card = new QFrame(layout->parentWidget());
    card->setMinimumHeight(100);
    card->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Minimum);
    card->setStyleSheet(getCardStyle(color));
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(15, 12, 15, 12);
    cardLayout->setSpacing(6);

    auto *titleLabel = new QLabel(title, card);
    titleLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size:11px; font-weight:600; color:#64748b; text-transform:uppercase; border:none; }"));

    auto *valueLabel = new QLabel(value.isEmpty() ? QStringLiteral("—") : value, card);
    valueLabel->setObjectName(QStringLiteral("kpiValue_%1").arg(int(slot)));
    valueLabel->setMinimumHeight(44);
    valueLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    valueLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size:26px; font-weight:700; color:#0f172a; border:none; background:transparent; }"));

    auto *subtitleLabel = new QLabel(subtitle, card);
    subtitleLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size:12px; color:#64748b; border:none; }"));

    cardLayout->addWidget(titleLabel);
    cardLayout->addWidget(valueLabel);
    cardLayout->addWidget(subtitleLabel);

    layout->addWidget(card, row, col);

    switch (slot) {
    case KpiStockTotal:
        m_kpiTotalStock = valueLabel;
        break;
    case KpiRotation:
        m_kpiRotationRate = valueLabel;
        break;
    case KpiUtilization:
        m_kpiUtilizationRate = valueLabel;
        break;
    case KpiPerformance:
        m_kpiPerformanceScore = valueLabel;
        break;
    case KpiDailyConsumption:
        m_kpiDailyConsumption = valueLabel;
        break;
    case KpiDaysToDepletion:
        m_kpiDaysUntilDepletion = valueLabel;
        break;
    case KpiActiveAlerts:
        m_kpiActiveAlerts = valueLabel;
        break;
    case KpiConfidence:
        m_kpiConfidenceScore = valueLabel;
        break;
    default:
        break;
    }
}

void StockAnalyticsDashboard::setupChartsSection()
{
    QWidget *host = findChild<QWidget *>(QStringLiteral("stockAiDashScrollInner"));
    if (!host)
        host = this;
    auto *chartsFrame = new QFrame(host);
    chartsFrame->setMinimumHeight(640);
    chartsFrame->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    chartsFrame->setStyleSheet(QStringLiteral(
        "QFrame { background:#ffffff; border-radius:10px; border:1px solid #e2e8f0; }"));
    auto *chartsLayout = new QGridLayout(chartsFrame);
    chartsLayout->setContentsMargins(20, 20, 20, 20);
    chartsLayout->setSpacing(15);
    chartsLayout->setRowMinimumHeight(0, 300);
    chartsLayout->setRowMinimumHeight(1, 300);

    // Stock Evolution Chart
    createStockEvolutionChart();
    chartsLayout->addWidget(m_stockEvolutionChartView, 0, 0);

    // Prediction Chart
    createPredictionChart();
    chartsLayout->addWidget(m_predictionChartView, 0, 1);

    // Consumption Chart
    createConsumptionChart();
    chartsLayout->addWidget(m_consumptionChartView, 1, 0);

    // Performance Chart
    createPerformanceChart();
    chartsLayout->addWidget(m_performanceChartView, 1, 1);

    chartsLayout->setRowStretch(0, 0);
    chartsLayout->setRowStretch(1, 0);

    if (m_bodyLayout)
        m_bodyLayout->addWidget(chartsFrame, 0);
}

void StockAnalyticsDashboard::createStockEvolutionChart()
{
    m_stockEvolutionChart = new QChart();
    m_stockEvolutionChart->setTitle(tr("📈 Évolution du Stock (30 derniers jours)"));
    m_stockEvolutionChart->setAnimationOptions(QChart::SeriesAnimations);
    m_stockEvolutionChart->legend()->setVisible(true);
    m_stockEvolutionChart->legend()->setAlignment(Qt::AlignBottom);

    m_stockEvolutionChartView = new QChartView(m_stockEvolutionChart);
    m_stockEvolutionChartView->setRenderHint(QPainter::Antialiasing);
    m_stockEvolutionChartView->setMinimumHeight(280);
    m_stockEvolutionChartView->setMinimumWidth(280);
    m_stockEvolutionChartView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::MinimumExpanding);
}

void StockAnalyticsDashboard::createPredictionChart()
{
    m_predictionChart = new QChart();
    m_predictionChart->setTitle(tr("🔮 Prédiction IA - Stock Futur (90 jours)"));
    m_predictionChart->setAnimationOptions(QChart::SeriesAnimations);
    m_predictionChart->legend()->setVisible(true);
    m_predictionChart->legend()->setAlignment(Qt::AlignBottom);

    m_predictionChartView = new QChartView(m_predictionChart);
    m_predictionChartView->setRenderHint(QPainter::Antialiasing);
    m_predictionChartView->setMinimumHeight(280);
    m_predictionChartView->setMinimumWidth(280);
    m_predictionChartView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::MinimumExpanding);
}

void StockAnalyticsDashboard::createConsumptionChart()
{
    m_consumptionChart = new QChart();
    m_consumptionChart->setTitle(tr("📊 Consommation par Mois"));
    m_consumptionChart->setAnimationOptions(QChart::SeriesAnimations);
    m_consumptionChart->legend()->setVisible(true);
    m_consumptionChart->legend()->setAlignment(Qt::AlignBottom);

    m_consumptionChartView = new QChartView(m_consumptionChart);
    m_consumptionChartView->setRenderHint(QPainter::Antialiasing);
    m_consumptionChartView->setMinimumHeight(280);
    m_consumptionChartView->setMinimumWidth(280);
    m_consumptionChartView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::MinimumExpanding);
}

void StockAnalyticsDashboard::createPerformanceChart()
{
    m_performanceChart = new QChart();
    m_performanceChart->setTitle(tr("🎯 Indicateurs de Performance"));
    m_performanceChart->setAnimationOptions(QChart::SeriesAnimations);
    m_performanceChart->legend()->setVisible(true);
    m_performanceChart->legend()->setAlignment(Qt::AlignBottom);

    m_performanceChartView = new QChartView(m_performanceChart);
    m_performanceChartView->setRenderHint(QPainter::Antialiasing);
    m_performanceChartView->setMinimumHeight(280);
    m_performanceChartView->setMinimumWidth(280);
    m_performanceChartView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::MinimumExpanding);
}

void StockAnalyticsDashboard::setupAlertsSection()
{
    m_alertsFrame = new QFrame(this);
    m_alertsFrame->setStyleSheet(QStringLiteral(
        "QFrame { background:#ffffff; border-radius:10px; border:1px solid #e2e8f0; }"));
    
    auto *alertsLayout = new QVBoxLayout(m_alertsFrame);
    alertsLayout->setContentsMargins(20, 20, 20, 20);
    alertsLayout->setSpacing(15);

    auto *alertsTitle = new QLabel(tr("🔔 Alertes Intelligentes"), m_alertsFrame);
    alertsTitle->setStyleSheet(QStringLiteral(
        "QLabel { font-size:18px; font-weight:700; color:#0f172a; border:none; }"));

    auto *alertsScroll = new QScrollArea(m_alertsFrame);
    alertsScroll->setWidgetResizable(true);
    alertsScroll->setStyleSheet(QStringLiteral(
        "QScrollArea { border:none; background:transparent; }"));

    auto *alertsContent = new QFrame();
    m_alertsLayout = new QVBoxLayout(alertsContent);
    m_alertsLayout->setSpacing(10);
    m_alertsLayout->addStretch();

    alertsScroll->setWidget(alertsContent);

    alertsLayout->addWidget(alertsTitle);
    alertsLayout->addWidget(alertsScroll, 1);
}

void StockAnalyticsDashboard::setupRecommendationsSection()
{
    m_recommendationsFrame = new QFrame(this);
    m_recommendationsFrame->setStyleSheet(QStringLiteral(
        "QFrame { background:#ffffff; border-radius:10px; border:1px solid #e2e8f0; }"));
    
    auto *recosLayout = new QVBoxLayout(m_recommendationsFrame);
    recosLayout->setContentsMargins(20, 20, 20, 20);
    recosLayout->setSpacing(15);

    auto *recosTitle = new QLabel(tr("💡 Recommandations IA"), m_recommendationsFrame);
    recosTitle->setStyleSheet(QStringLiteral(
        "QLabel { font-size:18px; font-weight:700; color:#0f172a; border:none; }"));

    auto *recosScroll = new QScrollArea(m_recommendationsFrame);
    recosScroll->setWidgetResizable(true);
    recosScroll->setStyleSheet(QStringLiteral(
        "QScrollArea { border:none; background:transparent; }"));

    auto *recosContent = new QFrame();
    m_recommendationsLayout = new QVBoxLayout(recosContent);
    m_recommendationsLayout->setSpacing(10);
    m_recommendationsLayout->addStretch();

    recosScroll->setWidget(recosContent);

    recosLayout->addWidget(recosTitle);
    recosLayout->addWidget(recosScroll, 1);
}

void StockAnalyticsDashboard::populateStockCombo()
{
    if (!m_stockCombo)
        return;
    const int prevId = m_stockCombo->currentData().toInt();
    m_stockCombo->blockSignals(true);
    m_stockCombo->clear();

    QSqlQuery q;
    q.setForwardOnly(true);
    const QString sql = QStringLiteral(
        "SELECT ID_STOCK, TYPE_PRODUIT, REGION FROM STOCK ORDER BY TYPE_PRODUIT, ID_STOCK");
    if (q.exec(sql)) {
        while (q.next()) {
            const int id = q.value(0).toInt();
            const QString tp = q.value(1).toString().trimmed();
            const QString reg = q.value(2).toString().trimmed();
            const QString label = QStringLiteral("%1 — %2 (#%3)")
                                      .arg(tp.isEmpty() ? tr("(Sans nom)") : tp,
                                           reg.isEmpty() ? tr("(sans région)") : reg)
                                      .arg(id);
            m_stockCombo->addItem(label, id);
        }
    }

    int restoreIdx = 0;
    if (prevId > 0) {
        for (int i = 0; i < m_stockCombo->count(); ++i) {
            if (m_stockCombo->itemData(i).toInt() == prevId) {
                restoreIdx = i;
                break;
            }
        }
    }
    if (m_stockCombo->count() > 0)
        m_stockCombo->setCurrentIndex(restoreIdx);
    m_stockCombo->blockSignals(false);

    if (m_stockCombo->count() > 0)
        m_currentStockId = m_stockCombo->currentData().toInt();
    else
        m_currentStockId = -1;
}

void StockAnalyticsDashboard::loadDashboardDataEmpty()
{
    m_currentAnalytics = StockAnalytics();
    m_currentPrediction = AdvancedPredictionResult();
    m_activeAlerts.clear();
    m_recommendations.clear();
}

void StockAnalyticsDashboard::refreshDashboard()
{
    if (m_currentStockId < 0) {
        loadDashboardDataEmpty();
        updateKPICards();
        updateCharts();
        updateAlertsSection();
        updateRecommendationsSection();
        return;
    }

    loadDashboardData();
    updateKPICards();
    updateCharts();
    updateAlertsSection();
    updateRecommendationsSection();
}

void StockAnalyticsDashboard::loadDashboardData()
{
    // Load analytics
    m_currentAnalytics = m_aiEngine->calculerAnalytics(m_currentStockId);

    // Load prediction
    QSqlQuery q;
    q.prepare(QStringLiteral("SELECT QUANTITE FROM STOCK WHERE ID_STOCK = :id"));
    q.bindValue(QStringLiteral(":id"), m_currentStockId);
    
    double quantite = 0.0;
    if (q.exec() && q.next()) {
        quantite = q.value(0).toDouble();
    }
    q.finish();

    m_currentPrediction = m_aiEngine->predict(m_currentStockId, quantite);

    // Load alerts
    m_activeAlerts = m_aiEngine->chargerAlertesActives();

    // Load recommendations
    m_recommendations = m_aiEngine->genererRecommandationsGlobales();
}

void StockAnalyticsDashboard::updateKPICards()
{
    QLocale locale;

    if (m_currentStockId < 0) {
        const QString dash = QStringLiteral("—");
        if (m_kpiTotalStock)
            m_kpiTotalStock->setText(dash);
        if (m_kpiRotationRate)
            m_kpiRotationRate->setText(dash);
        if (m_kpiUtilizationRate)
            m_kpiUtilizationRate->setText(dash);
        if (m_kpiPerformanceScore)
            m_kpiPerformanceScore->setText(dash);
        if (m_kpiDailyConsumption)
            m_kpiDailyConsumption->setText(dash);
        if (m_kpiDaysUntilDepletion)
            m_kpiDaysUntilDepletion->setText(dash);
        if (m_kpiActiveAlerts)
            m_kpiActiveAlerts->setText(dash);
        if (m_kpiConfidenceScore)
            m_kpiConfidenceScore->setText(dash);
        return;
    }

    if (m_kpiTotalStock) {
        m_kpiTotalStock->setText(locale.toString(m_currentAnalytics.quantiteActuelle, 'f', 0));
    }
    
    if (m_kpiRotationRate) {
        m_kpiRotationRate->setText(locale.toString(m_currentAnalytics.rotationStock, 'f', 2));
    }
    
    if (m_kpiUtilizationRate) {
        m_kpiUtilizationRate->setText(locale.toString(m_currentAnalytics.tauxUtilisation, 'f', 1) + tr("%"));
    }
    
    if (m_kpiPerformanceScore) {
        m_kpiPerformanceScore->setText(locale.toString(m_currentAnalytics.scorePerformance, 'f', 1));
    }
    
    if (m_kpiDailyConsumption) {
        m_kpiDailyConsumption->setText(locale.toString(m_currentAnalytics.ventesMoyennes, 'f', 2));
    }
    
    if (m_kpiDaysUntilDepletion) {
        if (!m_currentPrediction.valid) {
            m_kpiDaysUntilDepletion->setText(tr("N/A"));
        } else if (m_currentPrediction.joursAvantRupture >= 9998.0) {
            m_kpiDaysUntilDepletion->setText(tr("∞"));
        } else {
            m_kpiDaysUntilDepletion->setText(locale.toString(m_currentPrediction.joursAvantRupture, 'f', 1));
        }
    }
    
    if (m_kpiActiveAlerts) {
        int activeCount = 0;
        for (const StockAlert &alert : m_activeAlerts) {
            if (alert.statut == QStringLiteral("NON_LU")) {
                activeCount++;
            }
        }
        m_kpiActiveAlerts->setText(QString::number(activeCount));
    }
    
    if (m_kpiConfidenceScore) {
        if (!m_currentPrediction.valid)
            m_kpiConfidenceScore->setText(tr("N/A"));
        else
            m_kpiConfidenceScore->setText(locale.toString(m_currentPrediction.confidenceScore, 'f', 1) + tr("%"));
    }
}

void StockAnalyticsDashboard::updateCharts()
{
    if (m_currentStockId < 0) {
        m_stockEvolutionChart->removeAllSeries();
        m_predictionChart->removeAllSeries();
        m_consumptionChart->removeAllSeries();
        m_performanceChart->removeAllSeries();
        m_stockEvolutionChart->setTitle(tr("📈 Évolution — sélectionnez un article"));
        return;
    }

    const double qtyNow = qMax(0.0, m_currentAnalytics.quantiteActuelle);
    QVector<StockMovement> history = m_aiEngine->chargerHistorique(m_currentStockId, 30);

    // --- Évolution stock : sans historique, courbe plate au niveau actuel (lisible) ---
    m_stockEvolutionChart->removeAllSeries();
    chartRemoveAllAxes(m_stockEvolutionChart);
    auto *stockSeries = new QLineSeries();
    stockSeries->setName(tr("Niveau"));
    stockSeries->setColor(QColor(QStringLiteral("#2e7d32")));
    if (history.isEmpty()) {
        for (int d = 0; d < 8; ++d)
            stockSeries->append(d, qtyNow);
        m_stockEvolutionChart->setTitle(
            tr("📈 Stock — pas d'historique mouvements ; niveau actuel répliqué"));
    } else {
        for (int i = 0; i < history.size(); ++i)
            stockSeries->append(i, history[i].quantite);
        m_stockEvolutionChart->setTitle(tr("📈 Évolution du Stock (30 derniers jours)"));
    }
    m_stockEvolutionChart->addSeries(stockSeries);
    m_stockEvolutionChart->createDefaultAxes();

    // --- Prédiction : série 90j ou projection indicative ---
    m_predictionChart->removeAllSeries();
    chartRemoveAllAxes(m_predictionChart);
    if (m_currentPrediction.valid && !m_currentPrediction.forecast90Days.isEmpty()) {
        auto *predictionSeries = new QLineSeries();
        predictionSeries->setName(tr("Prédiction IA"));
        predictionSeries->setColor(QColor(QStringLiteral("#8b5cf6")));
        for (int i = 0; i < m_currentPrediction.forecast90Days.size(); ++i)
            predictionSeries->append(i, m_currentPrediction.forecast90Days.at(i));
        m_predictionChart->addSeries(predictionSeries);
        m_predictionChart->createDefaultAxes();
        m_predictionChart->setTitle(tr("🔮 Prédiction IA — stock futur (90 jours)"));
    } else {
        auto *indic = new QLineSeries();
        indic->setName(tr("Projection indicative"));
        indic->setColor(QColor(QStringLiteral("#a855f7")));
        double daily = m_currentPrediction.consommationMoyenne;
        if (daily <= 1e-9)
            daily = qtyNow > 0 ? qMax(qtyNow / 30.0, 1e-6) : 1e-6;
        for (int i = 0; i <= 30; ++i)
            indic->append(i, qMax(0.0, qtyNow - daily * i));
        m_predictionChart->addSeries(indic);
        m_predictionChart->createDefaultAxes();
        m_predictionChart->setTitle(tr("🔮 Projection indicative (données limitées)"));
    }

    // --- Consommation mensuelle : au moins une barre sinon graphique vide ---
    m_consumptionChart->removeAllSeries();
    chartRemoveAllAxes(m_consumptionChart);
    QMap<QString, double> monthlyConsumption;
    for (const StockMovement &m : history) {
        const QString t = m.typeMouvement.toUpper();
        if (t == QStringLiteral("SORTIE") || t == QStringLiteral("VENTE")
            || t == QStringLiteral("CONSOMMATION")) {
            const QString month = m.date.toString(QStringLiteral("MMM yyyy"));
            monthlyConsumption[month] += m.quantite;
        }
    }

    auto *consumptionSet = new QBarSet(tr("Volume"));
    consumptionSet->setColor(QColor(QStringLiteral("#3b82f6")));
    QStringList categories;
    if (monthlyConsumption.isEmpty()) {
        categories << tr("Pas de sorties");
        consumptionSet->append(qMax(0.01, qtyNow > 0 ? qtyNow * 0.05 : 1.0));
    } else {
        for (auto it = monthlyConsumption.constBegin(); it != monthlyConsumption.constEnd(); ++it) {
            categories << it.key();
            consumptionSet->append(it.value());
        }
    }

    auto *consumptionSeries = new QBarSeries();
    consumptionSeries->append(consumptionSet);
    m_consumptionChart->addSeries(consumptionSeries);

    auto *axisX = new QBarCategoryAxis();
    axisX->append(categories);
    auto *axisY = new QValueAxis();
    axisY->setLabelFormat(QStringLiteral("%.0f"));
    axisY->setTitleText(tr("Quantité"));
    m_consumptionChart->addAxis(axisX, Qt::AlignBottom);
    m_consumptionChart->addAxis(axisY, Qt::AlignLeft);
    consumptionSeries->attachAxis(axisX);
    consumptionSeries->attachAxis(axisY);
    m_consumptionChart->setTitle(tr("📊 Consommation par mois (sorties / ventes)"));

    // --- Performance : éviter camembert 100 % vide (toutes valeurs à 0) ---
    m_performanceChart->removeAllSeries();
    chartRemoveAllAxes(m_performanceChart);
    auto *performanceSeries = new QPieSeries();
    const double sliceR = qMax(0.01, m_currentAnalytics.rotationStock * 10.0);
    const double sliceU = qMax(0.01, m_currentAnalytics.tauxUtilisation);
    const double sliceP = qMax(0.01, m_currentAnalytics.scorePerformance);
    performanceSeries->append(tr("Rotation ×10"), sliceR);
    performanceSeries->append(tr("Utilisation %"), sliceU);
    performanceSeries->append(tr("Score perf."), sliceP);

    for (QPieSlice *slice : performanceSeries->slices()) {
        slice->setLabelVisible(true);
        slice->setLabel(QStringLiteral("%1\n%2%")
                            .arg(slice->label())
                            .arg(slice->percentage() * 100.0, 0, 'f', 1));
    }

    m_performanceChart->addSeries(performanceSeries);
    m_performanceChart->setTitle(tr("🎯 Indicateurs normalisés (aperçu)"));
}

void StockAnalyticsDashboard::updateAlertsSection()
{
    // Clear existing alerts
    while (m_alertsLayout->count() > 1) {
        QLayoutItem *item = m_alertsLayout->takeAt(0);
        if (item->widget()) {
            item->widget()->deleteLater();
        }
        delete item;
    }

    int shown = 0;
    for (const StockAlert &alert : m_activeAlerts) {
        if (alert.statut == QStringLiteral("NON_LU")) {
            createAlertCard(alert, m_alertsLayout);
            ++shown;
        }
    }
    if (shown == 0) {
        auto *empty = new QLabel(tr("Aucune alerte non lue. Utilisez « Générer alertes » ou vérifiez la table "
                                      "STOCK_ALERTS en base."));
        empty->setWordWrap(true);
        empty->setStyleSheet(QStringLiteral("QLabel { color:#64748b; font-size:13px; padding:8px; }"));
        m_alertsLayout->insertWidget(m_alertsLayout->count() - 1, empty);
    }
}

void StockAnalyticsDashboard::createAlertCard(const StockAlert &alert, QVBoxLayout *layout)
{
    QString borderColor;
    if (alert.niveauAlerte == QStringLiteral("ROUGE")) {
        borderColor = QStringLiteral("#ef4444");
    } else if (alert.niveauAlerte == QStringLiteral("ORANGE")) {
        borderColor = QStringLiteral("#f59e0b");
    } else {
        borderColor = QStringLiteral("#10b981");
    }

    auto *card = new QFrame();
    card->setStyleSheet(getCardStyle(borderColor));
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(15, 12, 15, 12);
    cardLayout->setSpacing(8);

    auto *typeLabel = new QLabel(alert.typeAlerte);
    typeLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size:12px; font-weight:700; color:%1; border:none; }").arg(borderColor));

    auto *messageLabel = new QLabel(alert.message);
    messageLabel->setWordWrap(true);
    messageLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size:13px; color:#334155; border:none; }"));

    auto *actionLabel = new QLabel(tr("💡 ") + alert.actionRecommandee);
    actionLabel->setWordWrap(true);
    actionLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size:12px; color:#64748b; border:none; font-style:italic; }"));

    cardLayout->addWidget(typeLabel);
    cardLayout->addWidget(messageLabel);
    cardLayout->addWidget(actionLabel);

    layout->insertWidget(layout->count() - 1, card);
}

void StockAnalyticsDashboard::updateRecommendationsSection()
{
    // Clear existing recommendations
    while (m_recommendationsLayout->count() > 1) {
        QLayoutItem *item = m_recommendationsLayout->takeAt(0);
        if (item->widget()) {
            item->widget()->deleteLater();
        }
        delete item;
    }

    int count = 0;
    for (const StockRecommendation &reco : m_recommendations) {
        if (count >= 5)
            break;
        createRecommendationCard(reco, m_recommendationsLayout);
        ++count;
    }
    if (count == 0) {
        auto *empty = new QLabel(tr("Aucune recommandation pour l’instant. Lancez « Prédire tout » ou ajoutez "
                                      "des mouvements STOCK_MOVEMENTS pour enrichir l’analyse."));
        empty->setWordWrap(true);
        empty->setStyleSheet(QStringLiteral("QLabel { color:#64748b; font-size:13px; padding:8px; }"));
        m_recommendationsLayout->insertWidget(m_recommendationsLayout->count() - 1, empty);
    }
}

void StockAnalyticsDashboard::createRecommendationCard(const StockRecommendation &reco, QVBoxLayout *layout)
{
    auto *card = new QFrame();
    card->setStyleSheet(getCardStyle(QStringLiteral("#8b5cf6")));
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(15, 12, 15, 12);
    cardLayout->setSpacing(8);

    QString priorityColor;
    if (reco.priorite == QStringLiteral("URGENT")) {
        priorityColor = QStringLiteral("#ef4444");
    } else if (reco.priorite == QStringLiteral("HAUT")) {
        priorityColor = QStringLiteral("#f59e0b");
    } else if (reco.priorite == QStringLiteral("MOYEN")) {
        priorityColor = QStringLiteral("#3b82f6");
    } else {
        priorityColor = QStringLiteral("#10b981");
    }

    auto *productLabel = new QLabel(reco.typeProduit);
    productLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size:14px; font-weight:700; color:#0f172a; border:none; }"));

    auto *priorityLabel = new QLabel(tr("Priorité: ") + reco.priorite);
    priorityLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size:11px; font-weight:600; color:%1; border:none; }").arg(priorityColor));

    auto *quantityLabel = new QLabel(tr("Quantité à commander: ") + 
                                     QLocale::system().toString(reco.quantiteCommander, 'f', 0) + tr(" unités"));
    quantityLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size:12px; color:#334155; border:none; }"));

    auto *dateLabel = new QLabel(tr("Date optimale: ") + reco.dateCommandeOptimale.toString("dd/MM/yyyy"));
    dateLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size:12px; color:#334155; border:none; }"));

    cardLayout->addWidget(productLabel);
    cardLayout->addWidget(priorityLabel);
    cardLayout->addWidget(quantityLabel);
    cardLayout->addWidget(dateLabel);

    layout->insertWidget(layout->count() - 1, card);
}

void StockAnalyticsDashboard::onRefreshClicked()
{
    populateStockCombo();
    refreshDashboard();
}

void StockAnalyticsDashboard::applyDarkTheme(bool dark)
{
    if (m_darkModeToggle) {
        m_darkModeToggle->blockSignals(true);
        m_darkModeToggle->setChecked(dark);
        m_darkModeToggle->blockSignals(false);
    }

    // Ne pas appliquer QLabel { color } globalement : ça écrase les cartes KPI (texte illisible).
    if (dark) {
        setStyleSheet(QStringLiteral(
            "#StockAnalyticsDashboard { background:#0f172a; font-family:'Segoe UI',Arial,sans-serif; }"
            "QFrame#stockAiControlFrame { background:#1e293b; border:1px solid #334155; border-radius:10px; }"
            "QPlainTextEdit { background:#111827; color:#e5e7eb; border:1px solid #334155; border-radius:8px; "
            "padding:8px; font-size:12px; }"
            "QComboBox { background:#1e293b; color:#e2e8f0; border:1px solid #334155; border-radius:8px; padding:6px; }"
            "QCheckBox { color:#cbd5e1; }"
            "QScrollArea#stockAiDashScroll { background:transparent; border:none; }"
            "QWidget#stockAiDashScrollInner { background:transparent; }"
            "QChartView { background:#1e293b; border:1px solid #334155; border-radius:10px; }"));
    } else {
        setStyleSheet(QStringLiteral(
            "#StockAnalyticsDashboard { background:#f8fafc; font-family:'Segoe UI',Arial,sans-serif; }"
            "QFrame#stockAiControlFrame { background:#ffffff; border:1px solid #e2e8f0; border-radius:10px; }"
            "QPlainTextEdit { background:#f8fafc; color:#0f172a; border:1px solid #e2e8f0; border-radius:8px; "
            "padding:8px; font-size:12px; }"
            "QComboBox { background:#ffffff; color:#0f172a; border:1px solid #dbe4ea; border-radius:8px; padding:6px; }"
            "QCheckBox { color:#475569; }"
            "QScrollArea#stockAiDashScroll { background:transparent; border:none; }"
            "QWidget#stockAiDashScrollInner { background:transparent; }"
            "QChartView { background:#ffffff; border:1px solid #e2e8f0; border-radius:10px; }"));
    }
}

void StockAnalyticsDashboard::requestStockAiSummary(const QString &userQuestion, const QString &contextData)
{
    if (!m_aiBriefView)
        return;
    const QString trimmedCtx = contextData.trimmed();
    if (trimmedCtx.isEmpty()) {
        m_aiBriefView->setPlainText(tr("Aucune donnée exploitable pour la synthèse."));
        return;
    }
    if (!m_financeAi) {
        m_aiBriefView->setPlainText(trimmedCtx);
        return;
    }
    if (!m_financeAi->hasApiKey()) {
        m_aiBriefView->setPlainText(tr("Résumé local (ajoutez HUGGINGFACE_API_KEY pour une synthèse LLM) :\n\n%1")
                                     .arg(trimmedCtx));
        return;
    }
    m_aiBriefView->setPlainText(tr("Synthèse IA en cours…"));
    m_financeAi->sendQuestion(userQuestion, trimmedCtx);
}

QString StockAnalyticsDashboard::formatRecommendationsContext(const QVector<StockRecommendation> &recs) const
{
    QStringList lines;
    lines << tr("Recommandations (%1) :").arg(recs.size());
    if (recs.isEmpty()) {
        lines << tr("(Aucune recommandation — prédictions invalides ou aucune ligne STOCK.)");
        return lines.join(QLatin1Char('\n'));
    }
    int n = 0;
    for (const StockRecommendation &r : recs) {
        if (++n > 35)
            break;
        QString line = tr("- ID stock %1 | %2 | priorité %3 | quantité à commander %4 | catégorie %5 | commande optimale %6")
                           .arg(r.idStock)
                           .arg(r.typeProduit)
                           .arg(r.priorite)
                           .arg(r.quantiteCommander, 0, 'f', 1)
                           .arg(r.categorieProduit)
                           .arg(r.dateCommandeOptimale.toString(Qt::ISODate));
        if (!r.justification.isEmpty())
            line += tr(" | Justification : ") + r.justification;
        lines << line;
    }
    return lines.join(QLatin1Char('\n'));
}

QString StockAnalyticsDashboard::formatAlertsContext(const QVector<StockAlert> &newAlerts,
                                                     const QVector<StockAlert> &active) const
{
    QStringList lines;
    lines << tr("Nouvelles alertes (%1) :").arg(newAlerts.size());
    if (newAlerts.isEmpty()) {
        lines << tr("(Aucune nouvelle alerte — seuils non franchis ou règles déjà couvertes.)");
    } else {
        for (const StockAlert &a : newAlerts) {
            lines << tr("- [%1] %2 | stock id %3 | %4 | action : %5")
                         .arg(a.niveauAlerte)
                         .arg(a.typeAlerte)
                         .arg(a.idStock)
                         .arg(a.message)
                         .arg(a.actionRecommandee);
        }
    }
    lines << QString();
    lines << tr("Alertes actives en base (%1) :").arg(active.size());
    int n = 0;
    for (const StockAlert &a : active) {
        if (++n > 35)
            break;
        lines << tr("- [%1] %2 | stock id %3 | %4")
                     .arg(a.niveauAlerte).arg(a.typeAlerte).arg(a.idStock).arg(a.message);
    }
    return lines.join(QLatin1Char('\n'));
}

void StockAnalyticsDashboard::onBriefingAiClicked()
{
    if (!m_financeAi || !m_aiBriefView)
        return;
    if (!m_financeAi->hasApiKey()) {
        m_aiBriefView->setPlainText(
            tr("Variable d'environnement HUGGINGFACE_API_KEY absente. "
               "Utilisez la même clé que pour le module finance / employé."));
        return;
    }
    if (m_currentStockId < 0) {
        m_aiBriefView->setPlainText(tr("Sélectionnez un article dans la liste."));
        return;
    }

    QString ctx = QStringLiteral(
                      "{\n"
                      "  \"produit\": \"%1\",\n"
                      "  \"region\": \"%2\",\n"
                      "  \"quantite_actuelle\": %3,\n"
                      "  \"rotation_annuelle\": %4,\n"
                      "  \"conso_journaliere_moy\": %5,\n"
                      "  \"jours_avant_rupture_estimes\": %6,\n"
                      "  \"quantite_recommandee\": %7,\n"
                      "  \"score_confiance_pct\": %8,\n"
                      "  \"niveau_risque\": \"%9\"\n"
                      "}\n")
                      .arg(m_currentAnalytics.typeProduit,
                           m_currentAnalytics.region,
                           QString::number(m_currentAnalytics.quantiteActuelle, 'f', 2),
                           QString::number(m_currentAnalytics.rotationStock, 'f', 2),
                           QString::number(m_currentAnalytics.ventesMoyennes, 'f', 4),
                           m_currentPrediction.valid
                               ? QString::number(m_currentPrediction.joursAvantRupture, 'f', 1)
                               : QStringLiteral("null"),
                           QString::number(m_currentPrediction.quantiteOptimale, 'f', 1),
                           QString::number(m_currentPrediction.confidenceScore, 'f', 1),
                           m_currentPrediction.niveauRisqueStr);

    m_aiBriefView->setPlainText(tr("Analyse en cours…"));
    m_financeAi->sendQuestion(
        tr("Tu es un directeur supply chain. À partir du JSON ci-dessous, rédige un briefing "
           "exécutif en français : risques, commande suggérée, fenêtre de réappro, "
           "et une action prioritaire. Sois concis (10 lignes max)."),
        ctx);
}

void StockAnalyticsDashboard::onPredictAllClicked()
{
    if (m_aiBriefView)
        m_aiBriefView->setPlainText(tr("Calcul des recommandations pour tous les stocks…"));

    m_recommendations = m_aiEngine->genererRecommandationsGlobales();
    updateRecommendationsSection();

    const QString ctx = formatRecommendationsContext(m_recommendations);
    requestStockAiSummary(
        tr("Tu es un directeur supply chain. À partir de la liste de recommandations ci-dessous, rédige un résumé "
           "exécutif en français : priorités (URGENT en premier), volumes à commander, et 3 actions concrètes. "
           "Maximum 12 lignes."),
        ctx);
}

void StockAnalyticsDashboard::onGenerateAlertsClicked()
{
    if (m_currentStockId < 0) {
        if (m_aiBriefView)
            m_aiBriefView->setPlainText(tr("Sélectionnez un article dans la liste pour générer des alertes."));
        return;
    }

    if (m_aiBriefView)
        m_aiBriefView->setPlainText(tr("Génération des alertes pour l’article sélectionné…"));

    QVector<StockAlert> newAlerts = m_aiEngine->genererAlertes(m_currentStockId);
    m_activeAlerts = m_aiEngine->chargerAlertesActives();
    updateAlertsSection();

    const QString ctx = formatAlertsContext(newAlerts, m_activeAlerts);
    requestStockAiSummary(
        tr("Tu es un responsable supply chain. À partir des alertes ci-dessous (nouvelles puis actives), rédige en "
           "français : gravité, actions immédiates, et ce qu’il faut surveiller cette semaine. Maximum 12 lignes."),
        ctx);
}

void StockAnalyticsDashboard::onViewRecommendationsClicked()
{
    m_recommendations = m_aiEngine->genererRecommandationsGlobales();
    updateRecommendationsSection();
    if (m_recommendationsFrame) {
        if (auto *scroll = findChild<QScrollArea *>(QStringLiteral("stockAiDashScroll"))) {
            QTimer::singleShot(0, this, [this, scroll]() {
                if (m_recommendationsFrame)
                    scroll->ensureWidgetVisible(m_recommendationsFrame);
            });
        }
    }
}

void StockAnalyticsDashboard::onStockSelected(int idStock)
{
    setStockId(idStock);
}

void StockAnalyticsDashboard::onAlertClicked(int idAlert)
{
    Q_UNUSED(idAlert);
    // Mark alert as read and refresh
    m_aiEngine->marquerAlerteLue(idAlert);
    updateAlertsSection();
}

void StockAnalyticsDashboard::setStockId(int idStock)
{
    m_currentStockId = idStock;
    refreshDashboard();
}

QString StockAnalyticsDashboard::getCardStyle(const QString &borderColor)
{
    return QStringLiteral(
        "QFrame {"
        "  background:#ffffff;"
        "  border:1px solid #e2e8f0;"
        "  border-left:4px solid %1;"
        "  border-radius:8px;"
        "}").arg(borderColor);
}

QString StockAnalyticsDashboard::getButtonStyle(const QString &bgColor, const QString &hoverColor)
{
    return QStringLiteral(
        "QPushButton {"
        "  background:%1; color:#ffffff;"
        "  border:none; border-radius:8px;"
        "  padding:10px 20px; font-weight:600; font-size:13px;"
        "}"
        "QPushButton:hover { background:%2; }"
        "QPushButton:pressed { background:%2; }").arg(bgColor, hoverColor);
}

QString StockAnalyticsDashboard::getKPICardStyle(const QString &bgColor, const QString &textColor)
{
    Q_UNUSED(bgColor);
    Q_UNUSED(textColor);
    return QString();
}

QString StockAnalyticsDashboard::getTableStyle()
{
    return QString();
}

void StockAnalyticsDashboard::updateStockTable()
{
}
