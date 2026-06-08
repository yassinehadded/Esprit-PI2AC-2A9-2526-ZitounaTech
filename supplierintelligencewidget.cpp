#include "supplierintelligencewidget.h"
#include "financeaiclient.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QColor>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QSqlDatabase>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

namespace {

QChart *makePlaceholderChart(const QString &title, const QString &message)
{
    auto *chart = new QChart();
    chart->setTitle(title + QStringLiteral("\n") + message);
    chart->legend()->hide();
    chart->setAnimationOptions(QChart::SeriesAnimations);
    return chart;
}

} // namespace

SupplierIntelligenceWidget::SupplierIntelligenceWidget(const QString &connectionName, QWidget *parent)
    : QWidget(parent)
    , m_connectionName(connectionName)
    , m_aiClient(new FinanceAiClient(this))
{
    setupUi();
    applyStyles();
    connect(m_aiClient, &FinanceAiClient::responseReady, this, &SupplierIntelligenceWidget::onAiReady);
    connect(m_aiClient, &FinanceAiClient::requestFailed, this, &SupplierIntelligenceWidget::onAiFailed);

    m_lblStatus->setText(tr("Cliquez sur « Analyser » pour charger les fournisseurs presents dans vos factures."));
}

void SupplierIntelligenceWidget::setupUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    auto *content = new QWidget(scroll);
    auto *root = new QVBoxLayout(content);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(12);

    auto *title = new QLabel(
        tr("<b>Intelligence factures ↔ fournisseurs</b><br/>"
           "<span style='color:#64748b'>Analyse basee uniquement sur les factures enregistrees (type fournisseur).</span>"),
        content);
    title->setWordWrap(true);
    root->addWidget(title);

    auto *toolbar = new QHBoxLayout();
    m_btnAnalyze = new QPushButton(tr("Analyser les factures"), content);
    m_btnAnalyze->setObjectName(QStringLiteral("supplierAiPrimaryBtn"));
    m_btnAnalyze->setCursor(Qt::PointingHandCursor);
    connect(m_btnAnalyze, &QPushButton::clicked, this, &SupplierIntelligenceWidget::onAnalyzeClicked);

    m_btnAi = new QPushButton(tr("Resume IA (Hugging Face)"), content);
    m_btnAi->setCursor(Qt::PointingHandCursor);
    connect(m_btnAi, &QPushButton::clicked, this, &SupplierIntelligenceWidget::onAiSummaryClicked);

    toolbar->addWidget(m_btnAnalyze);
    toolbar->addWidget(m_btnAi);
    toolbar->addStretch();
    root->addLayout(toolbar);

    m_lblStatus = new QLabel(content);
    m_lblStatus->setWordWrap(true);
    m_lblStatus->setObjectName(QStringLiteral("supplierAiStatus"));
    root->addWidget(m_lblStatus);

    m_alertBanner = new QLabel(content);
    m_alertBanner->setWordWrap(true);
    m_alertBanner->setVisible(false);
    root->addWidget(m_alertBanner);

    auto *kpiRow = new QHBoxLayout();
    auto mkKpi = [&](const QString &obj, QLabel **out) {
        auto *card = new QFrame(content);
        card->setObjectName(obj);
        auto *lay = new QVBoxLayout(card);
        lay->setContentsMargins(12, 10, 12, 10);
        *out = new QLabel(QStringLiteral("—"), card);
        (*out)->setWordWrap(true);
        lay->addWidget(*out);
        kpiRow->addWidget(card, 1);
    };
    mkKpi(QStringLiteral("supplierKpiCardFactures"), &m_lblKpiFactures);
    mkKpi(QStringLiteral("supplierKpiCardDepenses"), &m_lblKpiDepenses);
    mkKpi(QStringLiteral("supplierKpiCardScore"), &m_lblKpiScore);
    mkKpi(QStringLiteral("supplierKpiCardAlertes"), &m_lblKpiAlertes);
    root->addLayout(kpiRow);

    m_lblForecast = new QLabel(tr("Previsions : —"), content);
    m_lblForecast->setWordWrap(true);
    root->addWidget(m_lblForecast);

    auto *alertsPanel = new QFrame(content);
    alertsPanel->setObjectName(QStringLiteral("supplierAlertsPanel"));
    auto *alertsLay = new QVBoxLayout(alertsPanel);
    alertsLay->setContentsMargins(12, 12, 12, 12);
    auto *alertsTitle = new QLabel(tr("Alertes detectees (detail)"), alertsPanel);
    alertsTitle->setStyleSheet(QStringLiteral("font-weight:600; color:#0f172a;"));
    alertsLay->addWidget(alertsTitle);
    m_globalAlertsList = new QListWidget(alertsPanel);
    m_globalAlertsList->setMinimumHeight(100);
    m_globalAlertsList->setSpacing(4);
    alertsLay->addWidget(m_globalAlertsList);
    root->addWidget(alertsPanel);

    auto *recoPanel = new QFrame(content);
    recoPanel->setObjectName(QStringLiteral("supplierRecoPanel"));
    auto *recoLay = new QVBoxLayout(recoPanel);
    recoLay->setContentsMargins(12, 12, 12, 12);
    auto *recoTitle = new QLabel(tr("Recommandations automatiques"), recoPanel);
    recoTitle->setStyleSheet(QStringLiteral("font-weight:600; color:#0f172a;"));
    recoLay->addWidget(recoTitle);
    m_recommendationsText = new QTextEdit(recoPanel);
    m_recommendationsText->setReadOnly(true);
    m_recommendationsText->setMinimumHeight(90);
    m_recommendationsText->setPlaceholderText(tr("Les recommandations s'affichent apres l'analyse..."));
    recoLay->addWidget(m_recommendationsText);
    root->addWidget(recoPanel);

    auto *chartsRow = new QHBoxLayout();
    m_barChart = new QChartView(content);
    m_barChart->setMinimumHeight(220);
    m_barChart->setRenderHint(QPainter::Antialiasing);
    m_lineChart = new QChartView(content);
    m_lineChart->setMinimumHeight(220);
    m_lineChart->setRenderHint(QPainter::Antialiasing);
    m_heatChart = new QChartView(content);
    m_heatChart->setMinimumHeight(220);
    m_heatChart->setRenderHint(QPainter::Antialiasing);
    chartsRow->addWidget(m_barChart, 1);
    chartsRow->addWidget(m_lineChart, 1);
    chartsRow->addWidget(m_heatChart, 1);
    root->addLayout(chartsRow);

    auto *split = new QSplitter(Qt::Horizontal, content);

    m_supplierTable = new QTableWidget(split);
    m_supplierTable->setColumnCount(6);
    m_supplierTable->setHorizontalHeaderLabels(
        {tr("Fournisseur"), tr("Total TND"), tr("Nb fact."), tr("Score"), tr("Statut"), tr("Tendance")});
    m_supplierTable->horizontalHeader()->setStretchLastSection(true);
    m_supplierTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_supplierTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_supplierTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_supplierTable->setAlternatingRowColors(true);
    m_supplierTable->setMinimumHeight(200);
    connect(m_supplierTable,
            &QTableWidget::itemSelectionChanged,
            this,
            &SupplierIntelligenceWidget::onSupplierSelected);

    auto *right = new QWidget(split);
    auto *rightLay = new QVBoxLayout(right);
    rightLay->setContentsMargins(0, 0, 0, 0);
    rightLay->setSpacing(8);

    m_lblSupplierTitle = new QLabel(tr("Selectionnez un fournisseur dans le tableau"), right);
    m_lblSupplierTitle->setWordWrap(true);
    rightLay->addWidget(m_lblSupplierTitle);

    m_scoreBar = new QProgressBar(right);
    m_scoreBar->setRange(0, 100);
    m_scoreBar->setTextVisible(true);
    m_scoreBar->setFormat(tr("Score fournisseur : %p%"));
    m_scoreBar->setFixedHeight(24);
    rightLay->addWidget(m_scoreBar);

    m_detailText = new QTextEdit(right);
    m_detailText->setReadOnly(true);
    m_detailText->setMaximumHeight(110);
    m_detailText->setPlaceholderText(tr("Resume du fournisseur selectionne..."));
    rightLay->addWidget(m_detailText);

    auto *supAlertsLbl = new QLabel(tr("Alertes de ce fournisseur"), right);
    supAlertsLbl->setStyleSheet(QStringLiteral("font-weight:600; color:#334155;"));
    rightLay->addWidget(supAlertsLbl);

    m_supplierAlertsList = new QListWidget(right);
    m_supplierAlertsList->setMinimumHeight(72);
    rightLay->addWidget(m_supplierAlertsList);

    auto *invLbl = new QLabel(tr("Factures liees"), right);
    invLbl->setStyleSheet(QStringLiteral("font-weight:600; color:#334155;"));
    rightLay->addWidget(invLbl);

    m_invoiceTable = new QTableWidget(right);
    m_invoiceTable->setColumnCount(5);
    m_invoiceTable->setHorizontalHeaderLabels(
        {tr("ID"), tr("Montant"), tr("Date"), tr("Categorie"), tr("Statut")});
    m_invoiceTable->horizontalHeader()->setStretchLastSection(true);
    m_invoiceTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_invoiceTable->setMinimumHeight(140);
    rightLay->addWidget(m_invoiceTable, 1);

    auto *aiLbl = new QLabel(tr("Analyse IA approfondie"), right);
    aiLbl->setStyleSheet(QStringLiteral("font-weight:600; color:#334155;"));
    rightLay->addWidget(aiLbl);

    m_aiText = new QTextEdit(right);
    m_aiText->setReadOnly(true);
    m_aiText->setMinimumHeight(100);
    m_aiText->setPlaceholderText(tr("Cliquez « Resume IA » pour une synthese Hugging Face du fournisseur selectionne."));
    rightLay->addWidget(m_aiText);

    split->addWidget(m_supplierTable);
    split->addWidget(right);
    split->setStretchFactor(0, 4);
    split->setStretchFactor(1, 5);
    root->addWidget(split, 1);

    scroll->setWidget(content);
    outer->addWidget(scroll);
}

void SupplierIntelligenceWidget::applyStyles()
{
    setStyleSheet(QStringLiteral(
        "SupplierIntelligenceWidget { background: #f6f8fb; }"
        "QLabel#supplierAiStatus { color: #475569; padding: 6px 10px; background: #f1f5f9; "
        "  border-radius: 8px; border: 1px solid #e2e8f0; }"
        "QFrame#supplierKpiCardFactures, QFrame#supplierKpiCardDepenses, "
        "QFrame#supplierKpiCardScore, QFrame#supplierKpiCardAlertes {"
        "  background: #ffffff; border: 1px solid #dbe4ea; border-radius: 10px; }"
        "QFrame#supplierAlertsPanel, QFrame#supplierRecoPanel {"
        "  background: #ffffff; border: 1px solid #dbe4ea; border-radius: 10px; }"
        "QPushButton#supplierAiPrimaryBtn {"
        "  background: #0f766e; color: white; border: none; border-radius: 8px; "
        "  padding: 10px 18px; font-weight: 600; min-width: 160px; }"
        "QPushButton#supplierAiPrimaryBtn:hover { background: #0d9488; }"
        "QPushButton#supplierAiPrimaryBtn:disabled { background: #94a3b8; }"
        "QListWidget { background: #fafafa; border: 1px solid #e2e8f0; border-radius: 8px; padding: 4px; }"
        "QListWidget::item { padding: 6px 8px; border-radius: 4px; }"
        "QListWidget::item:selected { background: #ccfbf1; color: #0f172a; }"
        "QTableWidget { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 8px; }"
        "QTextEdit { background: #fafafa; border: 1px solid #e2e8f0; border-radius: 8px; padding: 8px; }"));
}

void SupplierIntelligenceWidget::setAnalysisBusy(bool busy)
{
    if (m_btnAnalyze) {
        m_btnAnalyze->setEnabled(!busy);
        m_btnAnalyze->setText(busy ? tr("Analyse en cours...") : tr("Analyser les factures"));
    }
    if (m_btnAi) {
        m_btnAi->setEnabled(!busy);
    }
    if (busy) {
        QApplication::setOverrideCursor(Qt::WaitCursor);
    } else {
        QApplication::restoreOverrideCursor();
    }
    QApplication::processEvents();
}

void SupplierIntelligenceWidget::refreshAnalysis()
{
    onAnalyzeClicked();
}

void SupplierIntelligenceWidget::onAnalyzeClicked()
{
    if (!QSqlDatabase::database(m_connectionName.isEmpty() ? QString() : m_connectionName).isOpen()
        && !QSqlDatabase::database().isOpen()) {
        QMessageBox::warning(this,
                             tr("Base de donnees"),
                             tr("Connexion Oracle indisponible. Verifiez la connexion avant d'analyser."));
        return;
    }

    setAnalysisBusy(true);
    m_lblStatus->setText(tr("Analyse des factures fournisseurs en cours..."));
    m_lblStatus->setStyleSheet(QStringLiteral(
        "QLabel#supplierAiStatus { color:#0f766e; padding:8px; background:#ecfdf5; "
        "border-radius:8px; border:1px solid #99f6e4; }"));

    m_report = m_analyzer.analyze(m_connectionName);
    m_analysisDone = true;

    m_lblKpiFactures->setText(
        tr("<b>Factures liees</b><br/><span style='font-size:18px'>%1</span>").arg(m_report.totalFacturesLiees));
    m_lblKpiDepenses->setText(
        tr("<b>Depenses totales</b><br/><span style='font-size:18px'>%1 TND</span>")
            .arg(QString::number(m_report.depensesTotales, 'f', 2)));
    m_lblKpiScore->setText(
        tr("<b>Score moyen</b><br/><span style='font-size:18px'>%1/100</span>").arg(m_report.scoreMoyen));
    m_lblKpiAlertes->setText(
        tr("<b>Alertes</b><br/><span style='font-size:18px'>%1</span>").arg(m_report.alertesCount));

    updateAlertBanner();
    updateGlobalAlertsAndRecommendations();
    updateCharts();
    populateSupplierTable();

    if (m_report.fournisseurs.isEmpty()) {
        m_lblForecast->setText(
            tr("Aucun fournisseur trouve dans les factures. Enregistrez des factures avec le type "
               "« fournisseur » et selectionnez un fournisseur dans la liste deroulante."));
        m_lblStatus->setText(tr("Analyse terminee — aucune donnee fournisseur dans les factures."));
        m_lblStatus->setStyleSheet(QStringLiteral(
            "QLabel#supplierAiStatus { color:#b45309; padding:8px; background:#fffbeb; "
            "border-radius:8px; border:1px solid #fde68a; }"));
        m_supplierTable->setRowCount(0);
        m_supplierAlertsList->clear();
        m_detailText->clear();
        QMessageBox::information(
            this,
            tr("Analyse terminee"),
            tr("Aucune facture liee a un fournisseur n'a ete trouvee.\n\n"
               "Pour alimenter ce module :\n"
               "1. Allez dans Gestion financiere → Ajouter une facture\n"
               "2. Type : fournisseur\n"
               "3. Choisissez le fournisseur dans la liste\n"
               "4. Enregistrez la facture"));
    } else {
        const SupplierInvoiceKpi &top = m_report.fournisseurs.first();
        m_lblForecast->setText(
            tr("<b>Prevision mois prochain</b> — %1 : depenses estimees <b>%2 TND</b> "
               "(tendance %3%)")
                .arg(top.nom)
                .arg(QString::number(top.previsionMoisProchain, 'f', 2))
                .arg(QString::number(top.tendancePct, 'f', 1)));
        m_lblStatus->setText(
            tr("Analyse terminee — %1 fournisseur(s) detecte(s) dans %2 facture(s).")
                .arg(m_report.fournisseurs.size())
                .arg(m_report.totalFacturesLiees));
        m_lblStatus->setStyleSheet(QStringLiteral(
            "QLabel#supplierAiStatus { color:#166534; padding:8px; background:#ecfdf5; "
            "border-radius:8px; border:1px solid #bbf7d0; }"));

        m_supplierTable->blockSignals(true);
        m_supplierTable->selectRow(0);
        m_supplierTable->blockSignals(false);
        showSupplierDetail(&m_report.fournisseurs.first());
    }

    setAnalysisBusy(false);
}

void SupplierIntelligenceWidget::updateAlertBanner()
{
    if (m_report.alertesCount > 0) {
        QStringList lines;
        lines << tr("<b>%1 alerte(s) detectee(s)</b>").arg(m_report.alertesCount);
        int shown = 0;
        for (const SupplierInvoiceKpi &k : m_report.fournisseurs) {
            for (const QString &a : k.alertes) {
                if (shown >= 4) {
                    break;
                }
                lines << QStringLiteral("• <b>%1</b> : %2").arg(k.nom.toHtmlEscaped(), a.toHtmlEscaped());
                ++shown;
            }
            if (shown >= 4) {
                break;
            }
        }
        const int remaining = m_report.alertesCount - shown;
        if (remaining > 0) {
            lines << tr("… et %1 autre(s) alerte(s) ci-dessous.").arg(remaining);
        }
        m_alertBanner->setText(lines.join(QStringLiteral("<br/>")));
        m_alertBanner->setStyleSheet(
            QStringLiteral("QLabel { background:#fef2f2; color:#7f1d1d; padding:12px; border-radius:8px; "
                           "border:1px solid #fecaca; }"));
        m_alertBanner->setVisible(true);
    } else if (!m_report.fournisseurs.isEmpty()) {
        m_alertBanner->setText(tr("<b>Aucune alerte critique</b> — portefeuille fournisseurs stable."));
        m_alertBanner->setStyleSheet(
            QStringLiteral("QLabel { background:#ecfdf5; color:#166534; padding:12px; border-radius:8px; "
                           "border:1px solid #bbf7d0; }"));
        m_alertBanner->setVisible(true);
    } else {
        m_alertBanner->setVisible(false);
    }
}

void SupplierIntelligenceWidget::updateGlobalAlertsAndRecommendations()
{
    m_globalAlertsList->clear();
    if (m_report.alertesCount == 0) {
        auto *item = new QListWidgetItem(tr("Aucune alerte — tous les indicateurs sont dans les normes."));
        item->setForeground(QColor(QStringLiteral("#16a34a")));
        m_globalAlertsList->addItem(item);
    } else {
        for (const SupplierInvoiceKpi &k : m_report.fournisseurs) {
            for (const QString &a : k.alertes) {
                auto *item = new QListWidgetItem(
                    QStringLiteral("[%1]  %2").arg(k.nom, a));
                item->setForeground(QColor(QStringLiteral("#b91c1c")));
                item->setToolTip(tr("Fournisseur : %1\n%2").arg(k.nom, a));
                m_globalAlertsList->addItem(item);
            }
        }
    }

    QStringList recoLines;
    for (const SupplierInvoiceKpi &k : m_report.fournisseurs) {
        for (const QString &r : k.recommandations) {
            recoLines << QStringLiteral("• [%1] %2").arg(k.nom, r);
        }
    }
    if (recoLines.isEmpty() && !m_report.fournisseurs.isEmpty()) {
        recoLines << tr("• Maintenir le suivi mensuel des depenses par fournisseur.");
    }
    if (m_report.fournisseurs.isEmpty()) {
        recoLines << tr("• Creer des factures de type « fournisseur » avec un fournisseur selectionne.");
    }
    m_recommendationsText->setPlainText(recoLines.join(QLatin1Char('\n')));
}

void SupplierIntelligenceWidget::populateSupplierTable()
{
    m_supplierTable->setRowCount(0);
    for (const SupplierInvoiceKpi &k : m_report.fournisseurs) {
        const int row = m_supplierTable->rowCount();
        m_supplierTable->insertRow(row);

        auto *nameItem = new QTableWidgetItem(k.nom);
        nameItem->setData(Qt::UserRole, k.idFournisseur);
        if (!k.alertes.isEmpty()) {
            nameItem->setToolTip(tr("%1 alerte(s) — cliquez pour le detail").arg(k.alertes.size()));
            nameItem->setForeground(QColor(QStringLiteral("#b91c1c")));
        }
        m_supplierTable->setItem(row, 0, nameItem);
        m_supplierTable->setItem(row, 1, new QTableWidgetItem(QString::number(k.totalFacture, 'f', 2)));
        m_supplierTable->setItem(row, 2, new QTableWidgetItem(QString::number(k.nombreFactures)));

        auto *scoreItem = new QTableWidgetItem(QString::number(k.score));
        scoreItem->setForeground(QColor(SupplierInvoiceAnalyzer::scoreColor(k.score)));
        scoreItem->setTextAlignment(Qt::AlignCenter);
        m_supplierTable->setItem(row, 3, scoreItem);

        m_supplierTable->setItem(row, 4, new QTableWidgetItem(k.statutLabel));

        const QString trend = (k.tendancePct >= 0 ? QStringLiteral("+") : QString())
                              + QString::number(k.tendancePct, 'f', 1) + QStringLiteral("%");
        auto *trendItem = new QTableWidgetItem(trend);
        if (k.tendancePct >= 35.0) {
            trendItem->setForeground(QColor(QStringLiteral("#dc2626")));
        } else if (k.tendancePct <= -20.0) {
            trendItem->setForeground(QColor(QStringLiteral("#2563eb")));
        }
        m_supplierTable->setItem(row, 5, trendItem);
    }
    m_supplierTable->resizeColumnsToContents();
}

void SupplierIntelligenceWidget::populateInvoiceTable(int idFournisseur)
{
    m_invoiceTable->setRowCount(0);
    const QList<SupplierInvoiceLine> lines = m_analyzer.invoicesForSupplier(idFournisseur, m_connectionName);
    for (const SupplierInvoiceLine &l : lines) {
        const int row = m_invoiceTable->rowCount();
        m_invoiceTable->insertRow(row);
        m_invoiceTable->setItem(row, 0, new QTableWidgetItem(QString::number(l.idFacture)));
        m_invoiceTable->setItem(row, 1, new QTableWidgetItem(QString::number(l.montant, 'f', 2)));
        m_invoiceTable->setItem(row, 2, new QTableWidgetItem(l.date.toString(QStringLiteral("dd/MM/yyyy"))));
        m_invoiceTable->setItem(row, 3, new QTableWidgetItem(l.categorie));
        auto *st = new QTableWidgetItem(l.statut);
        if (l.statut == QStringLiteral("En attente")) {
            st->setForeground(QColor(QStringLiteral("#b45309")));
        } else {
            st->setForeground(QColor(QStringLiteral("#16a34a")));
        }
        m_invoiceTable->setItem(row, 4, st);
    }
}

void SupplierIntelligenceWidget::updateCharts()
{
    if (m_report.topDepenses.isEmpty()) {
        m_barChart->setChart(makePlaceholderChart(tr("Depenses par fournisseur"),
                                                 tr("Aucune donnee — lancez l'analyse")));
    } else {
        auto *chart = new QChart();
        chart->setTitle(tr("Depenses par fournisseur (Top)"));
        chart->setAnimationOptions(QChart::SeriesAnimations);
        auto *set = new QBarSet(tr("TND"));
        set->setColor(QColor(QStringLiteral("#0f766e")));
        QStringList categories;
        for (const auto &p : m_report.topDepenses) {
            QString label = p.first;
            if (label.size() > 14) {
                label = label.left(12) + QStringLiteral("…");
            }
            categories << label;
            *set << p.second;
        }
        auto *series = new QBarSeries();
        series->append(set);
        chart->addSeries(series);
        auto *axisX = new QBarCategoryAxis();
        axisX->append(categories);
        chart->addAxis(axisX, Qt::AlignBottom);
        series->attachAxis(axisX);
        auto *axisY = new QValueAxis();
        chart->addAxis(axisY, Qt::AlignLeft);
        series->attachAxis(axisY);
        chart->legend()->setVisible(false);
        m_barChart->setChart(chart);
    }

    if (m_report.depensesMensuelles.isEmpty()) {
        m_lineChart->setChart(makePlaceholderChart(tr("Evolution mensuelle"), tr("Pas de donnees")));
    } else {
        auto *chart = new QChart();
        chart->setTitle(tr("Evolution mensuelle (achats)"));
        chart->setAnimationOptions(QChart::SeriesAnimations);
        auto *series = new QLineSeries();
        series->setName(tr("TND"));
        QStringList categories;
        double maxY = 1.0;
        int idx = 0;
        for (const auto &p : m_report.depensesMensuelles) {
            categories << p.first;
            series->append(idx++, p.second);
            maxY = qMax(maxY, p.second);
        }
        chart->addSeries(series);
        auto *axisX = new QBarCategoryAxis();
        axisX->append(categories);
        chart->addAxis(axisX, Qt::AlignBottom);
        series->attachAxis(axisX);
        auto *axisY = new QValueAxis();
        axisY->setRange(0, maxY * 1.15);
        chart->addAxis(axisY, Qt::AlignLeft);
        series->attachAxis(axisY);
        chart->legend()->setVisible(false);
        m_lineChart->setChart(chart);
    }

    if (m_report.heatmapScores.isEmpty()) {
        m_heatChart->setChart(makePlaceholderChart(tr("Scores fournisseurs"), tr("Pas de donnees")));
    } else {
        auto *chart = new QChart();
        chart->setTitle(tr("Score fiabilite (0-100)"));
        chart->setAnimationOptions(QChart::SeriesAnimations);
        auto *set = new QBarSet(tr("Score"));
        set->setColor(QColor(QStringLiteral("#2563eb")));
        QStringList categories;
        for (const auto &p : m_report.heatmapScores) {
            QString label = p.first;
            if (label.size() > 12) {
                label = label.left(10) + QStringLiteral("…");
            }
            categories << label;
            *set << p.second;
        }
        auto *series = new QBarSeries();
        series->append(set);
        chart->addSeries(series);
        auto *axisX = new QBarCategoryAxis();
        axisX->append(categories);
        chart->addAxis(axisX, Qt::AlignBottom);
        series->attachAxis(axisX);
        auto *axisY = new QValueAxis();
        axisY->setRange(0, 100);
        chart->addAxis(axisY, Qt::AlignLeft);
        series->attachAxis(axisY);
        chart->legend()->setVisible(false);
        m_heatChart->setChart(chart);
    }
}

const SupplierInvoiceKpi *SupplierIntelligenceWidget::selectedKpi() const
{
    const QList<QTableWidgetItem *> sel = m_supplierTable->selectedItems();
    if (sel.isEmpty()) {
        return nullptr;
    }
    const int row = sel.first()->row();
    QTableWidgetItem *idItem = m_supplierTable->item(row, 0);
    if (!idItem) {
        return nullptr;
    }
    const int id = idItem->data(Qt::UserRole).toInt();
    for (const SupplierInvoiceKpi &k : m_report.fournisseurs) {
        if (k.idFournisseur == id) {
            return &k;
        }
    }
    return nullptr;
}

void SupplierIntelligenceWidget::showSupplierDetail(const SupplierInvoiceKpi *kpi)
{
    if (!kpi) {
        return;
    }
    m_selectedSupplierId = kpi->idFournisseur;
    m_lblSupplierTitle->setText(
        tr("<b>%1</b> — Score %2/100 — <span style='color:%3'>%4</span>")
            .arg(kpi->nom)
            .arg(kpi->score)
            .arg(SupplierInvoiceAnalyzer::scoreColor(kpi->score), kpi->statutLabel));

    m_scoreBar->setValue(kpi->score);
    m_scoreBar->setStyleSheet(QStringLiteral(
        "QProgressBar { background: #e2e8f0; border-radius: 6px; text-align: center; }"
        "QProgressBar::chunk { background: %1; border-radius: 6px; }")
                                  .arg(SupplierInvoiceAnalyzer::scoreColor(kpi->score)));

    QString detail = kpi->resumeLocal;
    detail += QStringLiteral("\n\n") + tr("Frequence : %1 fact./mois | Regularite : %2%")
                                         .arg(QString::number(kpi->frequenceMois, 'f', 1))
                                         .arg(QString::number(kpi->regularitePct, 'f', 0));
    detail += QStringLiteral("\n") + tr("Prevision M+1 : %1 TND | Tendance : %2%")
                                         .arg(QString::number(kpi->previsionMoisProchain, 'f', 2))
                                         .arg(QString::number(kpi->tendancePct, 'f', 1));
    detail += QStringLiteral("\n") + tr("Profil : %1 | Risque : %2")
                                         .arg(kpi->profilLabel, kpi->risqueLabel);
    m_detailText->setPlainText(detail);

    m_supplierAlertsList->clear();
    if (kpi->alertes.isEmpty()) {
        auto *item = new QListWidgetItem(tr("Aucune alerte pour ce fournisseur."));
        item->setForeground(QColor(QStringLiteral("#16a34a")));
        m_supplierAlertsList->addItem(item);
    } else {
        for (const QString &a : kpi->alertes) {
            auto *item = new QListWidgetItem(QStringLiteral("⚠  %1").arg(a));
            item->setForeground(QColor(QStringLiteral("#b91c1c")));
            m_supplierAlertsList->addItem(item);
        }
    }

    QStringList supplierReco;
    for (const QString &r : kpi->recommandations) {
        supplierReco << QStringLiteral("→ %1").arg(r);
    }
    if (!supplierReco.isEmpty()) {
        detail += QStringLiteral("\n\n") + tr("Recommandations :") + QLatin1Char('\n')
                  + supplierReco.join(QLatin1Char('\n'));
        m_detailText->setPlainText(detail);
    }

    populateInvoiceTable(kpi->idFournisseur);
}

void SupplierIntelligenceWidget::onSupplierSelected()
{
    showSupplierDetail(selectedKpi());
}

void SupplierIntelligenceWidget::onAiSummaryClicked()
{
    const SupplierInvoiceKpi *kpi = selectedKpi();
    if (!kpi) {
        QMessageBox::information(this,
                                 tr("IA"),
                                 tr("Lancez d'abord l'analyse, puis selectionnez un fournisseur."));
        return;
    }
    if (!m_analysisDone) {
        QMessageBox::information(this, tr("IA"), tr("Cliquez d'abord sur « Analyser les factures »."));
        return;
    }
    if (!m_aiClient || !m_aiClient->hasApiKey()) {
        m_aiText->setPlainText(
            tr("Cle HUGGINGFACE_API_KEY manquante.\n"
               "Ajoutez-la dans le fichier .env a la racine du projet, puis redemarrez l'application."));
        return;
    }
    if (m_aiPending) {
        return;
    }
    m_aiPending = true;
    m_btnAi->setEnabled(false);
    m_aiText->setPlainText(tr("Generation du resume IA en cours..."));

    const QString context = m_analyzer.buildAiPrompt(m_report, kpi);
    const QString system = QStringLiteral(
        "Tu es un expert financier ERP. Reponds en francais, de facon structuree avec :\n"
        "1) Synthese du fournisseur\n"
        "2) Alertes et risques\n"
        "3) Recommandations concretes (negociation, volumes, diversification)\n"
        "Sois precis et actionnable.");
    const QString user = QStringLiteral(
                             "Analyse ce fournisseur a partir des factures et statistiques :\n\n")
                         + context;
    m_aiClient->sendCustomPrompt(system, user, 450);
}

void SupplierIntelligenceWidget::onAiReady(const QString &text)
{
    m_aiPending = false;
    if (m_btnAi) {
        m_btnAi->setEnabled(true);
    }
    m_aiText->setPlainText(text.trimmed());
}

void SupplierIntelligenceWidget::onAiFailed(const QString &err)
{
    m_aiPending = false;
    if (m_btnAi) {
        m_btnAi->setEnabled(true);
    }
    m_aiText->setPlainText(tr("Erreur IA : %1").arg(err));
}
