#include "financeintelligencewidget.h"
#include "financeaidatabase.h"
#include "financeaiclient.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QListWidget>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QFont>
#include <QFrame>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QSplitter>
#include <QSqlDatabase>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTabWidget>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QLineSeries>
#include <QtCharts/QPieSeries>
#include <QtCharts/QValueAxis>
#include <QtCharts/QPieSlice>
#include <QPrinter>

namespace {

QChart *makeAccountantTrendChart(const AccountantReport &r)
{
    auto *chart = new QChart();
    chart->setTitle(QStringLiteral("Revenus vs depenses (6 mois)"));
    chart->setAnimationOptions(QChart::SeriesAnimations);

    auto *revSeries = new QLineSeries();
    revSeries->setName(QStringLiteral("Revenus"));
    auto *expSeries = new QLineSeries();
    expSeries->setName(QStringLiteral("Depenses"));

    QStringList categories;
    for (int i = 0; i < r.monthlyRevenue.size(); ++i) {
        categories << r.monthlyRevenue.at(i).first;
        revSeries->append(i, r.monthlyRevenue.at(i).second);
        const double exp = i < r.monthlyExpenses.size() ? r.monthlyExpenses.at(i).second : 0.0;
        expSeries->append(i, exp);
    }
    chart->addSeries(revSeries);
    chart->addSeries(expSeries);

    auto *axisX = new QBarCategoryAxis();
    axisX->append(categories);
    chart->addAxis(axisX, Qt::AlignBottom);
    revSeries->attachAxis(axisX);
    expSeries->attachAxis(axisX);

    double maxY = 1.0;
    for (const auto &p : r.monthlyRevenue) {
        maxY = qMax(maxY, p.second);
    }
    for (const auto &p : r.monthlyExpenses) {
        maxY = qMax(maxY, p.second);
    }
    auto *axisY = new QValueAxis();
    axisY->setRange(0, maxY * 1.15);
    chart->addAxis(axisY, Qt::AlignLeft);
    revSeries->attachAxis(axisY);
    expSeries->attachAxis(axisY);
    chart->legend()->setVisible(true);
    return chart;
}

} // namespace
#include <QTextDocument>
#include <QCryptographicHash>
#include <QDateTime>
#include <QColor>

FinanceIntelligenceWidget::FinanceIntelligenceWidget(const QString &connectionName,
                                                     QWidget *parent)
    : QWidget(parent)
    , m_fraudAiClient(new FinanceAiClient(this))
    , m_recoAiClient(new FinanceAiClient(this))
    , m_accountantAiClient(new FinanceAiClient(this))
    , m_connectionName(connectionName)
{
    setupUi();
    applyStyles();

    QSqlDatabase db = m_connectionName.isEmpty()
                          ? QSqlDatabase::database()
                          : QSqlDatabase::database(m_connectionName);
    FinanceAiDatabase::ensureTables(db, nullptr);
}

void FinanceIntelligenceWidget::setupUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    auto *header = new QLabel(
        tr("Centre d'intelligence financiere — Detection fraude & conseils IA (Hugging Face)"), this);
    header->setWordWrap(true);
    header->setObjectName(QStringLiteral("financeAiHeader"));
    root->addWidget(header);

    m_tabs = new QTabWidget(this);
    root->addWidget(m_tabs, 1);

    // ---- Onglet Fraude ----
    auto *fraudPage = new QWidget(m_tabs);
    auto *fraudLay = new QVBoxLayout(fraudPage);

    auto *fraudToolbar = new QHBoxLayout();
    auto *btnAnalyze = new QPushButton(tr("Analyser les transactions"), fraudPage);
    btnAnalyze->setObjectName(QStringLiteral("financeAiPrimaryBtn"));
    connect(btnAnalyze, &QPushButton::clicked, this, &FinanceIntelligenceWidget::onAnalyzeFraudClicked);
    auto *btnExport = new QPushButton(tr("Export PDF securise"), fraudPage);
    connect(btnExport, &QPushButton::clicked, this, &FinanceIntelligenceWidget::onExportFraudPdfClicked);
    fraudToolbar->addWidget(btnAnalyze);
    fraudToolbar->addWidget(btnExport);
    fraudToolbar->addStretch();
    fraudLay->addLayout(fraudToolbar);

    m_fraudAlertBanner = new QLabel(fraudPage);
    m_fraudAlertBanner->setVisible(false);
    m_fraudAlertBanner->setWordWrap(true);
    fraudLay->addWidget(m_fraudAlertBanner);

    auto *scoreRow = new QHBoxLayout();
    m_lblSecurityScore = new QLabel(tr("Indicateur securite financiere: —"), fraudPage);
    m_securityBar = new QProgressBar(fraudPage);
    m_securityBar->setRange(0, 100);
    m_securityBar->setTextVisible(false);
    m_securityBar->setFixedHeight(10);
    scoreRow->addWidget(m_lblSecurityScore, 1);
    scoreRow->addWidget(m_securityBar, 1);
    fraudLay->addLayout(scoreRow);

    m_fraudChart = new QChartView(fraudPage);
    m_fraudChart->setMinimumHeight(180);
    m_fraudChart->setRenderHint(QPainter::Antialiasing);
    fraudLay->addWidget(m_fraudChart);

    m_fraudTable = new QTableWidget(fraudPage);
    m_fraudTable->setColumnCount(6);
    m_fraudTable->setHorizontalHeaderLabels(
        {tr("ID"), tr("Montant"), tr("Date"), tr("Risque"), tr("Niveau"), tr("Anomalie")});
    m_fraudTable->horizontalHeader()->setStretchLastSection(true);
    m_fraudTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_fraudTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_fraudTable->setAlternatingRowColors(true);
    fraudLay->addWidget(m_fraudTable, 1);

    m_fraudAiText = new QTextEdit(fraudPage);
    m_fraudAiText->setReadOnly(true);
    m_fraudAiText->setPlaceholderText(tr("Analyse IA Hugging Face (resume fraude)..."));
    m_fraudAiText->setMaximumHeight(140);
    fraudLay->addWidget(m_fraudAiText);

    m_tabs->addTab(fraudPage, tr("Detection fraude IA"));

    auto *recoPage = new QWidget(m_tabs);
    setupRecoTab(recoPage);
    m_tabs->addTab(recoPage, tr("Conseils financiers IA"));

    auto *accountantPage = new QWidget(m_tabs);
    setupAccountantTab(accountantPage);
    m_tabs->addTab(accountantPage, tr("Comptable IA"));
}

void FinanceIntelligenceWidget::setupRecoTab(QWidget *parent)
{
    auto *outer = new QVBoxLayout(parent);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto *scroll = new QScrollArea(parent);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    auto *body = new QWidget(scroll);
    auto *lay = new QVBoxLayout(body);
    lay->setContentsMargins(16, 16, 16, 16);
    lay->setSpacing(16);

    auto *hero = new QFrame(body);
    hero->setObjectName(QStringLiteral("recoHero"));
    auto *heroLay = new QVBoxLayout(hero);
    heroLay->setContentsMargins(18, 16, 18, 16);
    heroLay->setSpacing(6);
    auto *heroTitle = new QLabel(
        tr("<span style='font-size:20px;font-weight:700;color:#14532d;'>Conseils financiers IA</span>"), hero);
    heroTitle->setTextFormat(Qt::RichText);
    auto *heroSub = new QLabel(
        tr("Analysez votre sante financiere et obtenez des recommandations strategiques personnalisees."),
        hero);
    heroSub->setWordWrap(true);
    heroSub->setObjectName(QStringLiteral("recoHeroSub"));
    heroLay->addWidget(heroTitle);
    heroLay->addWidget(heroSub);
    lay->addWidget(hero);

    m_recoApiBanner = new QLabel(body);
    m_recoApiBanner->setWordWrap(true);
    m_recoApiBanner->setObjectName(QStringLiteral("recoApiBanner"));
    m_recoApiBanner->setVisible(!m_recoAiClient || !m_recoAiClient->hasApiKey());
    m_recoApiBanner->setText(
        tr("Cle HUGGINGFACE_API_KEY non configuree — l'analyse locale reste disponible ; "
           "les conseils IA approfondis necessitent la cle API."));
    lay->addWidget(m_recoApiBanner);

    auto *toolRow = new QHBoxLayout();
    m_btnRecoGenerate = new QPushButton(tr("Generer des recommandations"), body);
    m_btnRecoGenerate->setObjectName(QStringLiteral("financeAiPrimaryBtn"));
    m_btnRecoGenerate->setMinimumHeight(42);
    m_btnRecoGenerate->setCursor(Qt::PointingHandCursor);
    connect(m_btnRecoGenerate, &QPushButton::clicked, this,
            &FinanceIntelligenceWidget::onGenerateRecommendationsClicked);
    toolRow->addWidget(m_btnRecoGenerate);
    toolRow->addStretch();
    lay->addLayout(toolRow);

    auto *kpiRow = new QHBoxLayout();
    kpiRow->setSpacing(12);
    auto makeKpi = [&](const QString &title, const QString &icon, QLabel **out) {
        auto *card = new QFrame(body);
        card->setObjectName(QStringLiteral("recoKpiCard"));
        auto *vl = new QVBoxLayout(card);
        vl->setContentsMargins(14, 12, 14, 12);
        vl->setSpacing(4);
        auto *t = new QLabel(QStringLiteral("%1  %2").arg(icon, title), card);
        t->setObjectName(QStringLiteral("recoKpiTitle"));
        *out = new QLabel(QStringLiteral("—"), card);
        (*out)->setObjectName(QStringLiteral("recoKpiValue"));
        (*out)->setWordWrap(true);
        vl->addWidget(t);
        vl->addWidget(*out);
        kpiRow->addWidget(card, 1);
    };
    makeKpi(tr("Chiffre du mois"), QStringLiteral("📈"), &m_recoKpiRevenue);
    makeKpi(tr("Evolution"), QStringLiteral("📊"), &m_recoKpiEvolution);
    makeKpi(tr("Flux clients / fournisseurs"), QStringLiteral("⚖"), &m_recoKpiBalance);
    lay->addLayout(kpiRow);

    auto *scoreCard = new QFrame(body);
    scoreCard->setObjectName(QStringLiteral("recoScoreCard"));
    auto *scoreLay = new QVBoxLayout(scoreCard);
    scoreLay->setContentsMargins(16, 14, 16, 14);
    scoreLay->setSpacing(10);
    m_lblFinancialScore = new QLabel(tr("Score financier global"), scoreCard);
    m_lblFinancialScore->setObjectName(QStringLiteral("recoScoreTitle"));
    m_financialScoreBar = new QProgressBar(scoreCard);
    m_financialScoreBar->setObjectName(QStringLiteral("recoScoreBar"));
    m_financialScoreBar->setRange(0, 100);
    m_financialScoreBar->setTextVisible(true);
    m_financialScoreBar->setFormat(tr("Score : %p%"));
    m_financialScoreBar->setMinimumHeight(28);
    m_recoScoreBadge = new QLabel(scoreCard);
    m_recoScoreBadge->setTextFormat(Qt::RichText);
    m_recoScoreBadge->setAlignment(Qt::AlignCenter);
    scoreLay->addWidget(m_lblFinancialScore);
    scoreLay->addWidget(m_financialScoreBar);
    scoreLay->addWidget(m_recoScoreBadge);
    lay->addWidget(scoreCard);

    auto *split = new QSplitter(Qt::Vertical, body);
    split->setChildrenCollapsible(false);

    auto *localCard = new QFrame(split);
    localCard->setObjectName(QStringLiteral("recoPanelCard"));
    auto *localLay = new QVBoxLayout(localCard);
    localLay->setContentsMargins(14, 12, 14, 12);
    localLay->setSpacing(8);
    auto *localTitle = new QLabel(tr("Analyse locale & indicateurs"), localCard);
    localTitle->setObjectName(QStringLiteral("recoPanelTitle"));
    localLay->addWidget(localTitle);
    m_recoInsightsList = new QListWidget(localCard);
    m_recoInsightsList->setObjectName(QStringLiteral("recoInsightsList"));
    m_recoInsightsList->setMinimumHeight(120);
    m_recoInsightsList->setSpacing(4);
    localLay->addWidget(m_recoInsightsList, 1);
    m_recoLocalText = new QTextEdit(localCard);
    m_recoLocalText->setObjectName(QStringLiteral("recoLocalText"));
    m_recoLocalText->setReadOnly(true);
    m_recoLocalText->setMinimumHeight(100);
    m_recoLocalText->setPlaceholderText(tr("Statistiques detaillees…"));
    localLay->addWidget(m_recoLocalText);

    auto *aiCard = new QFrame(split);
    aiCard->setObjectName(QStringLiteral("recoPanelCard"));
    auto *aiLay = new QVBoxLayout(aiCard);
    aiLay->setContentsMargins(14, 12, 14, 12);
    aiLay->setSpacing(8);
    auto *aiTitle = new QLabel(tr("Conseils IA — Hugging Face"), aiCard);
    aiTitle->setObjectName(QStringLiteral("recoPanelTitle"));
    aiLay->addWidget(aiTitle);
    m_recoAiText = new QTextEdit(aiCard);
    m_recoAiText->setObjectName(QStringLiteral("recoAiText"));
    m_recoAiText->setReadOnly(true);
    m_recoAiText->setMinimumHeight(220);
    m_recoAiText->setPlaceholderText(
        tr("Cliquez sur « Generer des recommandations » pour obtenir des conseils financiers "
           "personnalises par l'IA…"));
    aiLay->addWidget(m_recoAiText, 1);

    split->addWidget(localCard);
    split->addWidget(aiCard);
    split->setStretchFactor(0, 2);
    split->setStretchFactor(1, 3);
    lay->addWidget(split, 1);

    scroll->setWidget(body);
    outer->addWidget(scroll, 1);
}

void FinanceIntelligenceWidget::refreshRecoDashboard(const FinancialHealthReport &report)
{
    const QString scoreColor = FinanceRecommendationEngine::scoreColor(report.financialScore);

    if (m_recoKpiRevenue) {
        m_recoKpiRevenue->setTextFormat(Qt::RichText);
        m_recoKpiRevenue->setText(
            tr("<span style='font-size:22px;font-weight:700;color:#0f172a;'>%1</span> "
               "<span style='font-size:13px;color:#64748b;'>TND</span>")
                .arg(report.revenueMonth, 0, 'f', 0));
    }
    if (m_recoKpiEvolution) {
        m_recoKpiEvolution->setTextFormat(Qt::RichText);
        const QString arrow = report.monthEvolutionPct >= 0 ? QStringLiteral("▲") : QStringLiteral("▼");
        const QString evoColor = report.monthEvolutionPct >= 0 ? QStringLiteral("#16a34a")
                                                               : QStringLiteral("#dc2626");
        m_recoKpiEvolution->setText(
            tr("<span style='font-size:22px;font-weight:700;color:%1;'>%2 %3%</span>")
                .arg(evoColor, arrow, QString::number(report.monthEvolutionPct, 'f', 1)));
    }
    if (m_recoKpiBalance) {
        m_recoKpiBalance->setTextFormat(Qt::RichText);
        m_recoKpiBalance->setText(
            tr("<span style='font-size:15px;font-weight:600;color:#0f172a;'>Clients %1 TND</span><br>"
               "<span style='font-size:15px;font-weight:600;color:#475569;'>Fournisseurs %2 TND</span>")
                .arg(report.clientFlow, 0, 'f', 0)
                .arg(report.supplierFlow, 0, 'f', 0));
    }

    m_lblFinancialScore->setTextFormat(Qt::RichText);
    m_lblFinancialScore->setText(
        tr("Score financier : <b>%1/100</b> — %2").arg(report.financialScore).arg(report.stabilityLabel));
    m_financialScoreBar->setValue(report.financialScore);
    m_financialScoreBar->setStyleSheet(QStringLiteral(
        "QProgressBar#recoScoreBar { background: #e2e8f0; border-radius: 10px; text-align: center; "
        "font-weight: 600; color: #0f172a; }"
        "QProgressBar#recoScoreBar::chunk { background: %1; border-radius: 10px; }")
                                           .arg(scoreColor));

    QString badgeBg = QStringLiteral("#dcfce7");
    QString badgeFg = QStringLiteral("#166534");
    if (report.financialScore < 50) {
        badgeBg = QStringLiteral("#fee2e2");
        badgeFg = QStringLiteral("#991b1b");
    } else if (report.financialScore < 80) {
        badgeBg = QStringLiteral("#fef9c3");
        badgeFg = QStringLiteral("#a16207");
    }
    m_recoScoreBadge->setText(
        QStringLiteral("<span style='background:%1;color:%2;padding:8px 16px;border-radius:20px;"
                       "font-weight:700;font-size:13px;'>%3</span>")
            .arg(badgeBg, badgeFg, report.stabilityLabel));

    m_recoInsightsList->clear();
    for (const QString &line : report.localSummary.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        auto *item = new QListWidgetItem(QStringLiteral("💡  %1").arg(line.trimmed()));
        item->setToolTip(line);
        m_recoInsightsList->addItem(item);
    }
    for (const QString &line : report.statsContext.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        auto *item = new QListWidgetItem(QStringLiteral("📋  %1").arg(line.trimmed()));
        m_recoInsightsList->addItem(item);
    }
    if (m_recoInsightsList->count() == 0) {
        m_recoInsightsList->addItem(tr("Aucune donnee — lancez l'analyse pour charger les indicateurs."));
    }

    m_recoLocalText->setPlainText(report.statsContext);
}

void FinanceIntelligenceWidget::setRecoBusy(bool busy)
{
    if (m_btnRecoGenerate) {
        m_btnRecoGenerate->setEnabled(!busy);
        m_btnRecoGenerate->setText(busy ? tr("Generation en cours…") : tr("Generer des recommandations"));
    }
}

QString FinanceIntelligenceWidget::formatRecoAiHtml(const QString &plain) const
{
    QString body = plain.toHtmlEscaped();
    body.replace(QLatin1String("\n\n"), QLatin1String("</p><p>"));
    body.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
    return QStringLiteral(
               "<div style='font-family:Segoe UI,sans-serif;font-size:14px;line-height:1.55;"
               "color:#0f172a;'>"
               "<p style='margin:0 0 12px 0;padding:12px 14px;background:#ecfdf5;border-left:4px solid "
               "#16a34a;border-radius:0 8px 8px 0;'>"
               "<b style='color:#14532d;'>Recommandations du directeur financier IA</b></p>"
               "<p style='margin:0;'>%1</p></div>")
        .arg(body);
}

void FinanceIntelligenceWidget::setupAccountantTab(QWidget *parent)
{
    auto *lay = new QVBoxLayout(parent);
    lay->setSpacing(10);

    auto *desc = new QLabel(
        tr("<b>Comptable virtuel IA</b> — revenus, depenses, TVA, CNSS, risques, previsions et memoire des analyses."),
        parent);
    desc->setWordWrap(true);
    lay->addWidget(desc);

    auto *toolbar = new QHBoxLayout();
    m_btnAcctAnalyze = new QPushButton(tr("Lancer l'analyse comptable"), parent);
    m_btnAcctAnalyze->setObjectName(QStringLiteral("financeAiPrimaryBtn"));
    connect(m_btnAcctAnalyze, &QPushButton::clicked, this, &FinanceIntelligenceWidget::onAccountantAnalyzeClicked);
    auto *btnAi = new QPushButton(tr("Analyse IA approfondie"), parent);
    connect(btnAi, &QPushButton::clicked, this, &FinanceIntelligenceWidget::onAccountantAiClicked);
    toolbar->addWidget(m_btnAcctAnalyze);
    toolbar->addWidget(btnAi);
    toolbar->addStretch();
    lay->addLayout(toolbar);

    m_acctStatus = new QLabel(tr("Cliquez sur « Lancer l'analyse comptable »."), parent);
    m_acctStatus->setWordWrap(true);
    lay->addWidget(m_acctStatus);

    m_acctBanner = new QLabel(parent);
    m_acctBanner->setWordWrap(true);
    m_acctBanner->setVisible(false);
    lay->addWidget(m_acctBanner);

    auto *kpiRow = new QHBoxLayout();
    auto mkKpi = [&](QLabel **out) {
        auto *card = new QFrame(parent);
        card->setStyleSheet(QStringLiteral(
            "QFrame { background:#fff; border:1px solid #dbe4ea; border-radius:10px; padding:8px; }"));
        auto *vl = new QVBoxLayout(card);
        *out = new QLabel(QStringLiteral("—"), card);
        (*out)->setWordWrap(true);
        vl->addWidget(*out);
        kpiRow->addWidget(card, 1);
    };
    mkKpi(&m_lblAcctKpiRevenue);
    mkKpi(&m_lblAcctKpiExpenses);
    mkKpi(&m_lblAcctKpiCharges);
    mkKpi(&m_lblAcctKpiScore);
    lay->addLayout(kpiRow);

    m_acctHealthBar = new QProgressBar(parent);
    m_acctHealthBar->setRange(0, 100);
    m_acctHealthBar->setTextVisible(true);
    m_acctHealthBar->setFormat(tr("Score sante financiere : %p%"));
    m_acctHealthBar->setFixedHeight(26);
    lay->addWidget(m_acctHealthBar);

    m_acctTrendChart = new QChartView(parent);
    m_acctTrendChart->setMinimumHeight(200);
    m_acctTrendChart->setRenderHint(QPainter::Antialiasing);
    lay->addWidget(m_acctTrendChart);

    auto *alertsLbl = new QLabel(tr("Alertes comptables"), parent);
    alertsLbl->setStyleSheet(QStringLiteral("font-weight:600;"));
    lay->addWidget(alertsLbl);
    m_acctAlertsList = new QListWidget(parent);
    m_acctAlertsList->setMinimumHeight(100);
    lay->addWidget(m_acctAlertsList);

    auto *recoLbl = new QLabel(tr("Recommandations professionnelles"), parent);
    recoLbl->setStyleSheet(QStringLiteral("font-weight:600;"));
    lay->addWidget(recoLbl);
    m_acctRecoText = new QTextEdit(parent);
    m_acctRecoText->setReadOnly(true);
    m_acctRecoText->setMaximumHeight(90);
    lay->addWidget(m_acctRecoText);

    auto *forecastLbl = new QLabel(tr("Previsions"), parent);
    forecastLbl->setStyleSheet(QStringLiteral("font-weight:600;"));
    lay->addWidget(forecastLbl);
    m_acctForecastText = new QTextEdit(parent);
    m_acctForecastText->setReadOnly(true);
    m_acctForecastText->setMaximumHeight(70);
    lay->addWidget(m_acctForecastText);

    auto *memLbl = new QLabel(tr("Memoire IA (analyses precedentes)"), parent);
    memLbl->setStyleSheet(QStringLiteral("font-weight:600;"));
    lay->addWidget(memLbl);
    m_acctMemoryText = new QTextEdit(parent);
    m_acctMemoryText->setReadOnly(true);
    m_acctMemoryText->setMaximumHeight(80);
    lay->addWidget(m_acctMemoryText);

    auto *aiLbl = new QLabel(tr("Analyse comptable IA (Hugging Face)"), parent);
    aiLbl->setStyleSheet(QStringLiteral("font-weight:600;"));
    lay->addWidget(aiLbl);
    m_acctAiText = new QTextEdit(parent);
    m_acctAiText->setReadOnly(true);
    m_acctAiText->setMinimumHeight(120);
    m_acctAiText->setPlaceholderText(tr("Lancez l'analyse locale puis « Analyse IA approfondie »..."));
    lay->addWidget(m_acctAiText, 1);

    connect(m_accountantAiClient, &FinanceAiClient::responseReady, this, &FinanceIntelligenceWidget::onAccountantAiReady);
    connect(m_accountantAiClient, &FinanceAiClient::requestFailed, this, &FinanceIntelligenceWidget::onAccountantAiFailed);
}

void FinanceIntelligenceWidget::setAccountantBusy(bool busy)
{
    if (m_btnAcctAnalyze) {
        m_btnAcctAnalyze->setEnabled(!busy);
        m_btnAcctAnalyze->setText(busy ? tr("Analyse en cours...") : tr("Lancer l'analyse comptable"));
    }
    if (busy) {
        QApplication::setOverrideCursor(Qt::WaitCursor);
    } else {
        QApplication::restoreOverrideCursor();
    }
    QApplication::processEvents();
}

void FinanceIntelligenceWidget::onAccountantAnalyzeClicked()
{
    setAccountantBusy(true);
    m_acctStatus->setText(tr("Analyse comptable en cours..."));

    m_accountantReport = m_accountantEngine.analyze(m_connectionName);
    refreshAccountantUi();

    QSqlDatabase db = m_connectionName.isEmpty()
                          ? QSqlDatabase::database()
                          : QSqlDatabase::database(m_connectionName);
    QString histSummary = m_accountantReport.recommendations.join(QLatin1Char('\n'));
    if (histSummary.isEmpty()) {
        histSummary = m_accountantReport.statsContext.left(3500);
    }
    FinanceAiDatabase::saveHistory(db,
                                   QStringLiteral("ACCOUNTANT"),
                                   m_accountantReport.healthScore,
                                   histSummary,
                                   nullptr);

    setAccountantBusy(false);
}

void FinanceIntelligenceWidget::refreshAccountantUi()
{
    const AccountantReport &r = m_accountantReport;

    m_lblAcctKpiRevenue->setText(
        tr("<b>Revenus</b><br/>%1 TND<br/><small>Mois: %2 (%3%)</small>")
            .arg(r.totalRevenue, 0, 'f', 2)
            .arg(r.revenueMonth, 0, 'f', 2)
            .arg(r.revenueEvolutionPct, 0, 'f', 1));
    m_lblAcctKpiExpenses->setText(
        tr("<b>Depenses</b><br/>%1 TND<br/><small>Mois: %2 (%3%)</small>")
            .arg(r.totalExpenses, 0, 'f', 2)
            .arg(r.expensesMonth, 0, 'f', 2)
            .arg(r.expenseEvolutionPct, 0, 'f', 1));
    m_lblAcctKpiCharges->setText(
        tr("<b>Charges TVA/CNSS</b><br/>%1 TND<br/><small>%2% du budget</small>")
            .arg(r.taxes.totalChargesMonth, 0, 'f', 2)
            .arg(r.taxes.chargesPctOfBudget, 0, 'f', 1));
    m_lblAcctKpiScore->setText(
        tr("<b>Score</b><br/>%1/100<br/><small>%2</small>")
            .arg(r.healthScore)
            .arg(r.situationLabel));

    m_acctHealthBar->setValue(r.healthScore);
    m_acctHealthBar->setStyleSheet(QStringLiteral(
        "QProgressBar { background:#e2e8f0; border-radius:6px; }"
        "QProgressBar::chunk { background:%1; border-radius:6px; }")
                                       .arg(FinanceAccountantEngine::healthColor(r.healthScore)));

    m_acctAlertsList->clear();
    for (const QString &a : r.alerts) {
        auto *item = new QListWidgetItem(a.startsWith(QStringLiteral("Aucune")) ? a : QStringLiteral("⚠ %1").arg(a));
        if (!a.startsWith(QStringLiteral("Aucune"))) {
            item->setForeground(QColor(QStringLiteral("#b91c1c")));
        } else {
            item->setForeground(QColor(QStringLiteral("#16a34a")));
        }
        m_acctAlertsList->addItem(item);
    }

    QStringList recos;
    for (const QString &rec : r.recommendations) {
        recos << QStringLiteral("→ %1").arg(rec);
    }
    m_acctRecoText->setPlainText(recos.join(QLatin1Char('\n')));

    m_acctForecastText->setPlainText(r.forecasts.join(QLatin1Char('\n')));
    m_acctMemoryText->setPlainText(r.memoryContext);

    if (r.alerts.size() == 1 && r.alerts.first().startsWith(QStringLiteral("Aucune"))) {
        m_acctBanner->setText(tr("<b>Aucune alerte critique</b> — situation comptable saine."));
        m_acctBanner->setStyleSheet(
            QStringLiteral("QLabel { background:#ecfdf5; color:#166534; padding:10px; border-radius:8px; }"));
    } else if (r.alerts.size() > 0 && !r.alerts.first().startsWith(QStringLiteral("Aucune"))) {
        QString banner = tr("<b>%1 alerte(s) comptable(s)</b><br/>").arg(r.alerts.size());
        int n = 0;
        for (const QString &a : r.alerts) {
            if (n >= 3) {
                break;
            }
            banner += QStringLiteral("• %1<br/>").arg(a.toHtmlEscaped());
            ++n;
        }
        m_acctBanner->setText(banner);
        m_acctBanner->setStyleSheet(
            QStringLiteral("QLabel { background:#fef2f2; color:#7f1d1d; padding:10px; border-radius:8px; }"));
    }
    m_acctBanner->setVisible(true);

    m_acctStatus->setText(
        tr("Analyse terminee — Score %1/100 — %2 | TVA: %3 TND | CNSS: %4 TND")
            .arg(r.healthScore)
            .arg(r.situationLabel)
            .arg(r.taxes.tvaMonth, 0, 'f', 2)
            .arg(r.taxes.cnssMonth, 0, 'f', 2));

    updateAccountantChart();

    if (!m_accountantAiClient || !m_accountantAiClient->hasApiKey()) {
        m_acctAiText->setPlainText(
            tr("Analyse locale terminee. Ajoutez HUGGINGFACE_API_KEY pour l'analyse IA approfondie."));
    } else {
        m_acctAiText->setPlainText(
            tr("Analyse locale prete. Cliquez « Analyse IA approfondie » pour le rapport du comptable virtuel."));
    }
}

void FinanceIntelligenceWidget::updateAccountantChart()
{
    if (m_accountantReport.monthlyRevenue.isEmpty()) {
        auto *chart = new QChart();
        chart->setTitle(tr("Revenus vs depenses") + QStringLiteral("\n") + tr("Donnees insuffisantes"));
        m_acctTrendChart->setChart(chart);
    } else {
        m_acctTrendChart->setChart(makeAccountantTrendChart(m_accountantReport));
    }
}

void FinanceIntelligenceWidget::onAccountantAiClicked()
{
    if (!m_accountantAiClient || !m_accountantAiClient->hasApiKey()) {
        m_acctAiText->setPlainText(tr("Configurez HUGGINGFACE_API_KEY dans le fichier .env"));
        return;
    }
    if (m_accountantAiPending) {
        return;
    }
    m_accountantAiPending = true;
    m_acctAiText->setPlainText(tr("Le comptable IA analyse vos donnees..."));

    const QString system = QStringLiteral(
        "Tu es un expert-comptable certifie et conseiller financier pour une PME tunisienne. "
        "Reponds en francais de maniere structuree et professionnelle.");
    m_accountantAiClient->sendCustomPrompt(system, m_accountantEngine.buildAiPrompt(m_accountantReport), 550);
}

void FinanceIntelligenceWidget::onAccountantAiReady(const QString &text)
{
    if (!m_accountantAiPending) {
        return;
    }
    m_accountantAiPending = false;
    m_acctAiText->setPlainText(text.trimmed());

    QSqlDatabase db = m_connectionName.isEmpty()
                          ? QSqlDatabase::database()
                          : QSqlDatabase::database(m_connectionName);
    FinanceAiDatabase::saveRecommendation(db,
                                            m_accountantReport.recommendations.join(QLatin1Char('\n')),
                                            m_accountantReport.healthScore,
                                            QStringLiteral("ACCOUNTANT"),
                                            text,
                                            nullptr);
    FinanceAiDatabase::saveHistory(db,
                                   QStringLiteral("ACCOUNTANT_AI"),
                                   m_accountantReport.healthScore,
                                   text.left(3500),
                                   nullptr);
}

void FinanceIntelligenceWidget::onAccountantAiFailed(const QString &err)
{
    if (!m_accountantAiPending) {
        return;
    }
    m_accountantAiPending = false;
    m_acctAiText->setPlainText(tr("Erreur IA : %1").arg(err));
}

void FinanceIntelligenceWidget::applyStyles()
{
    setStyleSheet(QStringLiteral(
        "FinanceIntelligenceWidget { background: #f6f8fb; }"
        "QLabel#financeAiHeader { color: #14532d; font-size: 15px; font-weight: bold; }"
        "QPushButton#financeAiPrimaryBtn {"
        " background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #15803d, stop:1 #16a34a);"
        " color: white; border: none; border-radius: 10px;"
        " padding: 10px 20px; font-weight: 600; font-size: 14px; }"
        "QPushButton#financeAiPrimaryBtn:hover { background: #166534; }"
        "QPushButton#financeAiPrimaryBtn:disabled { background: #94a3b8; }"
        "QTabWidget::pane { border: 1px solid #dbe4ea; border-radius: 8px; background: white; }"
        "QTabBar::tab { padding: 10px 18px; font-weight: 600; }"
        "QTabBar::tab:selected { color: #15803d; border-bottom: 2px solid #16a34a; }"
        "QTableWidget { background: white; border: 1px solid #e2e8f0; border-radius: 8px; }"
        "QTextEdit { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 10px; padding: 10px; }"
        "QTextEdit#recoAiText { background: #f8fafc; border: 1px solid #cbd5e1; font-size: 14px; }"
        "QTextEdit#recoLocalText { background: #fafafa; font-size: 13px; color: #475569; }"
        "QProgressBar { background: #e2e8f0; border-radius: 6px; }"
        "QProgressBar::chunk { background: #2e7d32; border-radius: 6px; }"
        "QFrame#recoHero { background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        " stop:0 #ecfdf5, stop:1 #f0fdf4); border: 1px solid #bbf7d0; border-radius: 12px; }"
        "QLabel#recoHeroSub { color: #475569; font-size: 13px; }"
        "QLabel#recoApiBanner { background: #fffbeb; color: #92400e; border: 1px solid #fde68a;"
        " border-radius: 8px; padding: 10px; }"
        "QFrame#recoKpiCard { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 12px; }"
        "QLabel#recoKpiTitle { color: #64748b; font-size: 12px; font-weight: 600; }"
        "QLabel#recoKpiValue { color: #0f172a; }"
        "QFrame#recoScoreCard { background: #ffffff; border: 1px solid #d1fae5; border-radius: 12px; }"
        "QLabel#recoScoreTitle { font-size: 14px; font-weight: 600; color: #14532d; }"
        "QFrame#recoPanelCard { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 12px; }"
        "QLabel#recoPanelTitle { font-size: 14px; font-weight: 700; color: #0f172a; }"
        "QListWidget#recoInsightsList { background: #f8fafc; border: 1px solid #e2e8f0;"
        " border-radius: 8px; padding: 6px; font-size: 13px; }"
        "QListWidget#recoInsightsList::item { padding: 8px 6px; border-radius: 6px; }"
        "QListWidget#recoInsightsList::item:selected { background: #dcfce7; color: #14532d; }"
        "QScrollArea { background: transparent; border: none; }"));
}

void FinanceIntelligenceWidget::runInitialAnalysis()
{
    if (m_initialAnalysisDone) {
        return;
    }
    m_initialAnalysisDone = true;
    onAnalyzeFraudClicked();
}

void FinanceIntelligenceWidget::onAnalyzeFraudClicked()
{
    setEnabled(false);
    m_fraudRows = m_fraudEngine.analyzeLocal(m_connectionName);
    populateFraudTable();
    updateFraudChart();
    updateSecurityIndicator();

    int highRisk = 0;
    for (const FraudAnalysisRow &r : m_fraudRows) {
        if (r.riskScore >= 71) {
            ++highRisk;
        }
    }
    if (highRisk > 0) {
        showFraudAlert(tr("Transaction suspecte detectee — %1 alerte(s) a risque eleve.").arg(highRisk));
    } else {
        m_fraudAlertBanner->setVisible(false);
    }

    if (!m_fraudAiClient || !m_fraudAiClient->hasApiKey()) {
        m_fraudAiText->setPlainText(tr("Analyse locale terminee. Configurez HUGGINGFACE_API_KEY pour l'analyse IA."));
        setEnabled(true);
        persistFraudResults(QString());
        return;
    }

    m_fraudAiPending = true;
    m_fraudAiText->setPlainText(tr("Analyse IA en cours (Hugging Face)..."));
    connect(m_fraudAiClient, &FinanceAiClient::responseReady, this, &FinanceIntelligenceWidget::onFraudAiReady, Qt::UniqueConnection);
    connect(m_fraudAiClient, &FinanceAiClient::requestFailed, this, &FinanceIntelligenceWidget::onFraudAiFailed, Qt::UniqueConnection);

    const QString system = QStringLiteral(
        "Tu es un expert en audit financier et detection de fraude. Reponds en francais.");
    m_fraudAiClient->sendCustomPrompt(system, m_fraudEngine.buildAiPrompt(m_fraudRows), 450);
}

void FinanceIntelligenceWidget::onFraudAiReady(const QString &text)
{
    if (!m_fraudAiPending) {
        return;
    }
    m_fraudAiPending = false;
    m_fraudAiText->setPlainText(text);
    setEnabled(true);
    persistFraudResults(text);
}

void FinanceIntelligenceWidget::onFraudAiFailed(const QString &err)
{
    if (!m_fraudAiPending) {
        return;
    }
    m_fraudAiPending = false;
    m_fraudAiText->setPlainText(tr("Erreur IA: %1").arg(err));
    setEnabled(true);
}

void FinanceIntelligenceWidget::populateFraudTable()
{
    m_fraudTable->setRowCount(0);
    for (const FraudAnalysisRow &r : m_fraudRows) {
        const int row = m_fraudTable->rowCount();
        m_fraudTable->insertRow(row);

        auto setItem = [this, row](int col, const QString &txt, const QColor &fg = QColor()) {
            auto *it = new QTableWidgetItem(txt);
            if (fg.isValid()) {
                it->setForeground(fg);
            }
            m_fraudTable->setItem(row, col, it);
        };

        setItem(0, QString::number(r.transaction.idFacture));
        setItem(1, QString::number(r.transaction.montant, 'f', 2) + QStringLiteral(" TND"));
        setItem(2, r.transaction.date.toString(QStringLiteral("dd/MM/yyyy")));
        setItem(3, QString::number(r.riskScore));
        const QColor riskFg(FinanceFraudAnalyzer::riskColor(r.riskScore));
        setItem(4, r.riskLevel, riskFg);
        QString anomaly = r.anomalyType;
        if (!r.localExplanation.isEmpty()) {
            anomaly += QStringLiteral(" — ") + r.localExplanation.left(80);
        }
        setItem(5, anomaly, riskFg);
    }
}

void FinanceIntelligenceWidget::updateFraudChart()
{
    int low = 0, med = 0, high = 0;
    for (const FraudAnalysisRow &r : m_fraudRows) {
        if (r.riskScore >= 71) {
            ++high;
        } else if (r.riskScore >= 31) {
            ++med;
        } else {
            ++low;
        }
    }

    auto *series = new QPieSeries();
    if (low + med + high == 0) {
        series->append(tr("Aucune"), 1);
    } else {
        if (low > 0) {
            series->append(tr("Faible"), low);
        }
        if (med > 0) {
            series->append(tr("Moyen"), med);
        }
        if (high > 0) {
            series->append(tr("Eleve"), high);
        }
    }

    auto *chart = new QChart();
    chart->addSeries(series);
    chart->setTitle(tr("Repartition des risques"));
    chart->legend()->setAlignment(Qt::AlignBottom);
    m_fraudChart->setChart(chart);
}

void FinanceIntelligenceWidget::updateSecurityIndicator()
{
    const int sec = m_fraudEngine.globalSecurityScore(m_fraudRows);
    m_securityBar->setValue(sec);
    m_lblSecurityScore->setText(tr("Indicateur securite financiere: %1/100").arg(sec));
    const QString color = sec >= 80 ? QStringLiteral("#2e7d32")
                                    : (sec >= 50 ? QStringLiteral("#f57f17") : QStringLiteral("#b71c1c"));
    m_securityBar->setStyleSheet(QStringLiteral(
        "QProgressBar { background: #e2e8f0; border-radius: 6px; }"
        "QProgressBar::chunk { background: %1; border-radius: 6px; }").arg(color));
}

void FinanceIntelligenceWidget::showFraudAlert(const QString &message)
{
    m_fraudAlertBanner->setText(QStringLiteral("⚠ ") + message);
    m_fraudAlertBanner->setStyleSheet(QStringLiteral(
        "QLabel { background: #fff3e0; color: #e65100; border-radius: 8px; padding: 8px; font-weight: 600; }"));
    m_fraudAlertBanner->setVisible(true);
}

void FinanceIntelligenceWidget::persistFraudResults(const QString &aiSummary)
{
    QSqlDatabase db = m_connectionName.isEmpty()
                          ? QSqlDatabase::database()
                          : QSqlDatabase::database(m_connectionName);

    for (const FraudAnalysisRow &r : m_fraudRows) {
        if (r.riskScore < 31) {
            continue;
        }
        FinanceAiDatabase::saveFraudAnalysis(db,
                                           r.transaction.idFacture,
                                           r.riskScore,
                                           r.anomalyType,
                                           aiSummary.isEmpty() ? r.localExplanation : aiSummary,
                                           r.riskLevel,
                                           nullptr);
        if (r.riskScore >= 71) {
            FinanceAiDatabase::saveFraudAlert(db,
                                              r.transaction.idFacture,
                                              r.localExplanation.isEmpty() ? r.anomalyType : r.localExplanation,
                                              r.riskLevel,
                                              nullptr);
        }
    }
    FinanceAiDatabase::saveHistory(db,
                                   QStringLiteral("FRAUD"),
                                   m_fraudEngine.globalSecurityScore(m_fraudRows),
                                   aiSummary.isEmpty() ? tr("Analyse locale") : aiSummary,
                                   nullptr);
}

void FinanceIntelligenceWidget::onGenerateRecommendationsClicked()
{
    setRecoBusy(true);
    m_healthReport = m_recoEngine.analyzeLocal(m_connectionName);
    refreshRecoDashboard(m_healthReport);

    if (m_recoApiBanner) {
        m_recoApiBanner->setVisible(!m_recoAiClient || !m_recoAiClient->hasApiKey());
    }

    if (!m_recoAiClient || !m_recoAiClient->hasApiKey()) {
        m_recoAiText->setHtml(
            QStringLiteral("<p style='color:#92400e;font-size:14px;'>%1</p>")
                .arg(tr("Configurez <b>HUGGINGFACE_API_KEY</b> pour activer les conseils IA approfondis. "
                        "L'analyse locale ci-dessus reste disponible.").toHtmlEscaped()));
        setRecoBusy(false);
        persistRecommendationResults(QString());
        return;
    }

    m_recoAiPending = true;
    m_recoAiText->setHtml(
        QStringLiteral("<p style='color:#64748b;font-style:italic;font-size:14px;'>%1</p>")
            .arg(tr("Generation des conseils IA en cours (Hugging Face)…").toHtmlEscaped()));
    connect(m_recoAiClient, &FinanceAiClient::responseReady, this, &FinanceIntelligenceWidget::onRecoAiReady,
            Qt::UniqueConnection);
    connect(m_recoAiClient, &FinanceAiClient::requestFailed, this, &FinanceIntelligenceWidget::onRecoAiFailed,
            Qt::UniqueConnection);

    const QString system = QStringLiteral(
        "Tu es un directeur financier expert pour une PME tunisienne. Reponds en francais, de facon structuree "
        "avec des titres courts, des listes a puces et des actions concretes (tresorerie, budget, facturation).");
    m_recoAiClient->sendCustomPrompt(system, m_recoEngine.buildAiPrompt(m_healthReport), 500);
}

void FinanceIntelligenceWidget::onRecoAiReady(const QString &text)
{
    if (!m_recoAiPending) {
        return;
    }
    m_recoAiPending = false;
    m_recoAiText->setHtml(formatRecoAiHtml(text));
    setRecoBusy(false);
    persistRecommendationResults(text);

    if (m_tabs && m_tabs->currentIndex() != 1) {
        m_tabs->setCurrentIndex(1);
    }
}

void FinanceIntelligenceWidget::onRecoAiFailed(const QString &err)
{
    if (!m_recoAiPending) {
        return;
    }
    m_recoAiPending = false;
    m_recoAiText->setHtml(QStringLiteral(
        "<p style='color:#dc2626;font-size:14px;'><b>Erreur IA</b><br>%1</p>").arg(err.toHtmlEscaped()));
    setRecoBusy(false);
}

void FinanceIntelligenceWidget::persistRecommendationResults(const QString &aiText)
{
    QSqlDatabase db = m_connectionName.isEmpty()
                          ? QSqlDatabase::database()
                          : QSqlDatabase::database(m_connectionName);
    FinanceAiDatabase::saveRecommendation(db,
                                            m_healthReport.localSummary,
                                            m_healthReport.financialScore,
                                            QStringLiteral("GLOBAL"),
                                            aiText,
                                            nullptr);
    FinanceAiDatabase::saveHistory(db,
                                   QStringLiteral("RECOMMENDATION"),
                                   m_healthReport.financialScore,
                                   aiText.isEmpty() ? m_healthReport.localSummary : aiText,
                                   nullptr);
}

void FinanceIntelligenceWidget::onExportFraudPdfClicked()
{
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Exporter rapport fraude"), QStringLiteral("rapport_fraude_ia.pdf"), tr("PDF (*.pdf)"));
    if (path.isEmpty()) {
        return;
    }

    const QByteArray hash =
        QCryptographicHash::hash(path.toUtf8() + QDateTime::currentDateTimeUtc().toString().toUtf8(),
                                 QCryptographicHash::Sha256)
            .toHex();

    QString html = QStringLiteral(
        "<h2>Rapport fraude IA — ZitounaTech</h2>"
        "<p>Horodatage: %1</p>"
        "<p>Empreinte SHA-256: %2</p>"
        "<p>Score securite: %3/100</p>"
        "<h3>Analyse IA</h3><pre>%4</pre>"
        "<h3>Transactions a risque</h3><table border='1' cellpadding='4'>"
        "<tr><th>ID</th><th>Montant</th><th>Risque</th><th>Niveau</th></tr>")
                       .arg(QDateTime::currentDateTime().toString(Qt::ISODate),
                            QString::fromUtf8(hash),
                            QString::number(m_fraudEngine.globalSecurityScore(m_fraudRows)),
                            m_fraudAiText->toPlainText().toHtmlEscaped());

    for (const FraudAnalysisRow &r : m_fraudRows) {
        if (r.riskScore < 31) {
            continue;
        }
        html += QStringLiteral("<tr><td>%1</td><td>%2</td><td>%3</td><td>%4</td></tr>")
                    .arg(r.transaction.idFacture)
                    .arg(r.transaction.montant, 0, 'f', 2)
                    .arg(r.riskScore)
                    .arg(r.riskLevel);
    }
    html += QStringLiteral("</table><p>Signature electronique: ZITOUNATECH-AI-FRAUD</p>");

    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(path);
    QTextDocument doc;
    doc.setHtml(html);
    doc.print(&printer);

    QMessageBox::information(this, tr("Export PDF"), tr("Rapport exporte: %1").arg(path));
}
