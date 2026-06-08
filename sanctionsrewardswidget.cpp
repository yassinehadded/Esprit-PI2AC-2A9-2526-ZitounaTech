#include "sanctionsrewardswidget.h"

#include <QAbstractAxis>
#include <QAbstractItemView>
#include <QBarCategoryAxis>
#include <QBarSeries>
#include <QBarSet>
#include <QChart>
#include <QChartView>
#include <QColor>
#include <QComboBox>
#include <QScrollArea>
#include <QDate>
#include <QDateEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFont>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPrinter>
#include <QPushButton>
#include <QSizePolicy>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextDocument>
#include <QTextStream>
#include <QValueAxis>
#include <QVBoxLayout>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QStringConverter>
#endif

#include <QGridLayout>
#include <QIODevice>
#include <QCoreApplication>
#include <QTabWidget>
#include <QWidget>

namespace {

/** Oracle via Qt ODBC is reported as QODBC, not QOCI — probe DUAL so we do not send MySQL LIMIT/DATE_FORMAT. */
static bool probeOracleSqlDialect()
{
    const QString n = QSqlDatabase::database().driverName().toUpper();
    if (n.contains(QStringLiteral("OCI")) || n.contains(QStringLiteral("QOCI"))
        || n.contains(QStringLiteral("ORACLE")))
        return true;
    if (n.contains(QStringLiteral("QMYSQL")) || n.contains(QStringLiteral("QMARIADB"))
        || n.contains(QStringLiteral("QPSQL")) || n.contains(QStringLiteral("QSQLITE")))
        return false;
    QSqlQuery p;
    return p.exec(QStringLiteral("SELECT TO_CHAR(SYSDATE,'YYYY') FROM DUAL")) && p.next();
}

QString lightHrStyle()
{
    return QStringLiteral(
        "#SanctionsRewardsWidget { background: #f8fafc; }"
        "QFrame#srGlass { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 12px; }"
        "#SanctionsRewardsWidget QLabel { color: #334155; font-size: 13px; }"
        "#SanctionsRewardsWidget QLineEdit, #SanctionsRewardsWidget QComboBox, #SanctionsRewardsWidget QPlainTextEdit { "
        "background: #ffffff; color: #1e293b; border: 1px solid #cbd5e1; border-radius: 8px; "
        "padding: 8px 10px; min-height: 30px; font-size: 13px; }"
        "#SanctionsRewardsWidget QTableWidget { background: #ffffff; alternate-background-color: #f8fafc; color: #0f172a; "
        "gridline-color: #e2e8f0; border: 1px solid #e2e8f0; border-radius: 8px; font-size: 13px; }"
        "#SanctionsRewardsWidget QTableWidget QHeaderView::section { background: #e2e8f0; color: #0f172a; padding: 10px 8px; "
        "font-weight: 700; font-size: 13px; border: none; border-right: 1px solid #cbd5e1; border-bottom: 2px solid #94a3b8; }"
        "#SanctionsRewardsWidget QPushButton { background: #2563eb; color: #ffffff; border-radius: 8px; "
        "padding: 8px 14px; font-weight: 600; border: none; }"
        "#SanctionsRewardsWidget QPushButton:hover { background: #1d4ed8; }"
        "#SanctionsRewardsWidget QPushButton#secondaryBtn { background: #ffffff; color: #334155; "
        "border: 1px solid #cbd5e1; }"
        "#SanctionsRewardsWidget QPushButton#secondaryBtn:hover { background: #f1f5f9; }"
        "#SanctionsRewardsWidget QTabWidget::pane { border: 1px solid #e2e8f0; border-radius: 10px; "
        "background: #ffffff; top: -1px; }"
        "#SanctionsRewardsWidget QTabBar::tab { background: #f1f5f9; color: #64748b; padding: 10px 20px; "
        "border-top-left-radius: 8px; border-top-right-radius: 8px; margin-right: 2px; font-weight: 600; }"
        "#SanctionsRewardsWidget QTabBar::tab:selected { background: #ffffff; color: #2563eb; }"
        "#SanctionsRewardsWidget QScrollArea#kpiScroll { background: transparent; border: none; }"
        "#SanctionsRewardsWidget QScrollArea#mainScroll { background: transparent; border: none; }");
}

bool pickEmployee(QWidget *parent, int *outId, QString *outName)
{
    QMap<QString, int> map;
    QSqlQuery q;
    if (!q.exec(QStringLiteral("SELECT ID, NOM FROM EMPLOYEE ORDER BY NOM")))
        return false;
    while (q.next())
        map.insert(q.value(1).toString(), q.value(0).toInt());
    if (map.isEmpty())
        return false;
    QDialog dlg(parent);
    dlg.setWindowTitle(QCoreApplication::translate("SanctionsRewardsWidget", "Employé"));
    auto *lay = new QVBoxLayout(&dlg);
    auto *cb = new QComboBox(&dlg);
    for (auto it = map.constBegin(); it != map.constEnd(); ++it)
        cb->addItem(it.key(), it.value());
    lay->addWidget(cb);
    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    QObject::connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(box);
    if (dlg.exec() != QDialog::Accepted)
        return false;
    *outId = cb->currentData().toInt();
    *outName = cb->currentText();
    return true;
}
} // namespace

SanctionsRewardsWidget::SanctionsRewardsWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("SanctionsRewardsWidget"));
    setAttribute(Qt::WA_StyledBackground, true);
    setAutoFillBackground(true);
    setStyleSheet(lightHrStyle());
    buildUi();
    detectDb();
    reloadAll();
}

void SanctionsRewardsWidget::detectDb()
{
    m_dbOk = false;
    m_oracleDialect = probeOracleSqlDialect();
    QSqlQuery q1;
    if (!q1.exec(QStringLiteral("SELECT 1 FROM HR_SANCTION WHERE 1=0"))) {
        if (m_banner) {
            m_banner->setText(tr("Tables HR_SANCTION / HR_REWARD absentes — exécutez sql/hr_payroll_sanctions_oracle.sql"));
            m_banner->setVisible(true);
        }
        return;
    }
    QSqlQuery q2;
    if (!q2.exec(QStringLiteral("SELECT 1 FROM HR_REWARD WHERE 1=0"))) {
        if (m_banner) {
            m_banner->setText(tr("Tables HR_SANCTION / HR_REWARD absentes — exécutez sql/hr_payroll_sanctions_oracle.sql"));
            m_banner->setVisible(true);
        }
        return;
    }
    m_dbOk = true;
    if (m_banner)
        m_banner->setVisible(false);
}

QFrame *SanctionsRewardsWidget::makeKpiCard(const QString &title, QLabel **valueOut)
{
    auto *f = new QFrame(this);
    f->setObjectName(QStringLiteral("srGlass"));
    auto *lay = new QVBoxLayout(f);
    lay->setContentsMargins(14, 12, 14, 12);
    f->setMinimumWidth(150);
    auto *t = new QLabel(title, f);
    t->setStyleSheet(QStringLiteral("color:#64748b;font-size:11px;font-weight:600;"));
    auto *v = new QLabel(QStringLiteral("—"), f);
    v->setStyleSheet(QStringLiteral("color:#0f172a;font-size:22px;font-weight:700;"));
    lay->addWidget(t);
    lay->addWidget(v);
    *valueOut = v;
    return f;
}

void SanctionsRewardsWidget::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);

    m_banner = new QLabel(this);
    m_banner->setWordWrap(true);
    m_banner->setStyleSheet(QStringLiteral(
        "background: #fef2f2; border: 1px solid #fecaca; border-radius: 10px; "
        "padding: 10px; color: #991b1b;"));
    m_banner->setVisible(false);
    root->addWidget(m_banner);

    auto *title = new QLabel(
        tr("<span style='font-size:20px;font-weight:700;color:#0f172a;'>Sanctions & récompenses</span> "
           "<span style='color:#64748b;font-size:13px;'> — pilotage disciplinaire</span>"),
        this);
    title->setTextFormat(Qt::RichText);
    root->addWidget(title);

    auto *kpiScroll = new QScrollArea(this);
    kpiScroll->setObjectName(QStringLiteral("kpiScroll"));
    kpiScroll->setFrameShape(QFrame::NoFrame);
    kpiScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    kpiScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    kpiScroll->setWidgetResizable(true);
    kpiScroll->setMaximumHeight(118);
    kpiScroll->setMinimumHeight(96);
    auto *kpiWrap = new QWidget();
    auto *kpiRow = new QHBoxLayout(kpiWrap);
    kpiRow->setSpacing(12);
    kpiRow->setContentsMargins(4, 0, 4, 0);
    kpiRow->addWidget(makeKpiCard(tr("Sanctions (total)"), &m_kpiSanctions));
    kpiRow->addWidget(makeKpiCard(tr("Récompenses (lignes)"), &m_kpiRewards));
    kpiRow->addWidget(makeKpiCard(tr("Profil exemplaire"), &m_kpiDisciplined));
    kpiRow->addWidget(makeKpiCard(tr("Profils à risque"), &m_kpiRisk));
    kpiRow->addWidget(makeKpiCard(tr("Sanctions ce mois"), &m_kpiMonthly));
    kpiWrap->setMinimumWidth(820);
    kpiScroll->setWidget(kpiWrap);
    root->addWidget(kpiScroll);

    auto *filterGrid = new QGridLayout();
    filterGrid->setHorizontalSpacing(10);
    filterGrid->setVerticalSpacing(8);
    m_filterEdit = new QLineEdit(this);
    m_filterEdit->setPlaceholderText(tr("Recherche employé / motif…"));
    m_severityFilter = new QComboBox(this);
    m_severityFilter->addItem(tr("Toutes gravités"), QString());
    m_severityFilter->addItems({QStringLiteral("LEGER"), QStringLiteral("MODERE"), QStringLiteral("GRAVE"),
                                QStringLiteral("CRITIQUE")});
    auto *addS = new QPushButton(tr("+ Sanction"), this);
    auto *addR = new QPushButton(tr("+ Récompense"), this);
    auto *pdf = new QPushButton(tr("Rapport PDF"), this);
    auto *csv = new QPushButton(tr("Export CSV"), this);
    pdf->setObjectName(QStringLiteral("secondaryBtn"));
    csv->setObjectName(QStringLiteral("secondaryBtn"));
    filterGrid->addWidget(m_filterEdit, 0, 0, 1, 3);
    filterGrid->addWidget(m_severityFilter, 0, 3);
    filterGrid->addWidget(addS, 1, 0);
    filterGrid->addWidget(addR, 1, 1);
    filterGrid->addWidget(pdf, 1, 2);
    filterGrid->addWidget(csv, 1, 3);
    root->addLayout(filterGrid);

    m_loadError = new QLabel(this);
    m_loadError->setWordWrap(true);
    m_loadError->setVisible(false);
    m_loadError->setStyleSheet(QStringLiteral(
        "QLabel { background: #fffbeb; border: 1px solid #fcd34d; border-radius: 8px; "
        "padding: 10px; color: #92400e; font-weight: 600; }"));
    root->addWidget(m_loadError);

    auto *mainScroll = new QScrollArea(this);
    mainScroll->setObjectName(QStringLiteral("mainScroll"));
    mainScroll->setWidgetResizable(true);
    mainScroll->setFrameShape(QFrame::NoFrame);
    mainScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    mainScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    auto *scrollBody = new QWidget(mainScroll);
    auto *bodyLay = new QVBoxLayout(scrollBody);
    bodyLay->setContentsMargins(0, 0, 0, 0);
    bodyLay->setSpacing(14);

    auto *tablesTabs = new QTabWidget(scrollBody);
    tablesTabs->setDocumentMode(true);
    tablesTabs->setMinimumHeight(280);
    tablesTabs->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    m_sanctionTable = new QTableWidget(0, 6, tablesTabs);
    m_sanctionTable->setHorizontalHeaderLabels(
        {tr("Employé"), tr("Type"), tr("Motif"), tr("Date"), tr("Gravité"), tr("Statut")});
    m_rewardTable = new QTableWidget(0, 5, tablesTabs);
    m_rewardTable->setHorizontalHeaderLabels(
        {tr("Type"), tr("Employé"), tr("Valeur"), tr("Niveau"), tr("Date")});
    for (auto *t : {m_sanctionTable, m_rewardTable}) {
        t->horizontalHeader()->setStretchLastSection(true);
        t->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
        t->horizontalHeader()->setMinimumSectionSize(88);
        t->setSelectionBehavior(QAbstractItemView::SelectRows);
        t->setEditTriggers(QAbstractItemView::NoEditTriggers);
        t->setAlternatingRowColors(true);
        t->verticalHeader()->setVisible(false);
        t->verticalHeader()->setDefaultSectionSize(36);
        t->setShowGrid(true);
        t->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::MinimumExpanding);
    }
    auto *wL = new QWidget(tablesTabs);
    auto *lL = new QVBoxLayout(wL);
    lL->setContentsMargins(8, 8, 8, 8);
    lL->setSpacing(0);
    lL->addWidget(m_sanctionTable, 1);
    auto *wR = new QWidget(tablesTabs);
    auto *lR = new QVBoxLayout(wR);
    lR->setContentsMargins(8, 8, 8, 8);
    lR->setSpacing(0);
    lR->addWidget(m_rewardTable, 1);
    tablesTabs->addTab(wL, tr("Sanctions"));
    tablesTabs->addTab(wR, tr("Récompenses"));

    auto *bottomPanel = new QWidget(scrollBody);
    bottomPanel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    auto *bottomLay = new QVBoxLayout(bottomPanel);
    bottomLay->setContentsMargins(0, 6, 0, 0);
    bottomLay->setSpacing(14);

    auto *aiFrame = new QFrame(bottomPanel);
    aiFrame->setObjectName(QStringLiteral("srGlass"));
    aiFrame->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    auto *aiFrameLay = new QVBoxLayout(aiFrame);
    aiFrameLay->setContentsMargins(14, 12, 14, 14);
    aiFrameLay->setSpacing(10);
    auto *aiLabel = new QLabel(
        tr("<b style='color:#0f172a;font-size:16px;'>IA RH — recommandations</b>"), aiFrame);
    aiLabel->setTextFormat(Qt::RichText);
    aiFrameLay->addWidget(aiLabel);
    m_aiText = new QPlainTextEdit(aiFrame);
    m_aiText->setObjectName(QStringLiteral("aiRecommendations"));
    m_aiText->setReadOnly(true);
    m_aiText->setMinimumHeight(280);
    m_aiText->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::MinimumExpanding);
    m_aiText->setPlaceholderText(tr("Analyses & recommandations RH (règles intelligentes locales)…"));
    m_aiText->setStyleSheet(QStringLiteral(
        "QPlainTextEdit#aiRecommendations {"
        "  background: #ffffff; color: #0f172a; border: 1px solid #cbd5e1; border-radius: 10px;"
        "  padding: 14px 16px; font-size: 15px; line-height: 1.45;"
        "  selection-background-color: #2563eb;"
        "}"));
    {
        QFont f = m_aiText->font();
        f.setPointSize(11);
        f.setStyleHint(QFont::SansSerif);
        m_aiText->setFont(f);
    }
    aiFrameLay->addWidget(m_aiText, 1);
    bottomLay->addWidget(aiFrame, 2);

    m_chart = new QChart();
    m_chart->setTitle(tr("Volume mensuel (sanctions vs récompenses)"));
    m_chart->setTitleBrush(QBrush(QColor(QStringLiteral("#0f172a"))));
    m_chart->setBackgroundBrush(QBrush(QColor(QStringLiteral("#ffffff"))));
    m_chart->setPlotAreaBackgroundVisible(true);
    m_chart->setPlotAreaBackgroundBrush(QBrush(QColor(QStringLiteral("#f8fafc"))));
    m_chart->legend()->setVisible(true);
    m_chart->legend()->setAlignment(Qt::AlignBottom);
    m_chart->legend()->setLabelColor(QColor(QStringLiteral("#334155")));
    m_chartView = new QChartView(m_chart, bottomPanel);
    m_chartView->setRenderHint(QPainter::Antialiasing);
    m_chartView->setMinimumHeight(168);
    m_chartView->setMaximumHeight(236);
    m_chartView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    m_chartView->setFrameShape(QFrame::StyledPanel);
    m_chartView->setFrameShadow(QFrame::Plain);
    m_chartView->setLineWidth(1);
    m_chartView->setStyleSheet(QStringLiteral("QChartView { border: 1px solid #e2e8f0; border-radius: 8px; background: #ffffff; }"));
    m_chartView->setAttribute(Qt::WA_StyledBackground, true);
    m_chartView->setAutoFillBackground(true);
    m_chartView->setBackgroundBrush(QBrush(QColor(QStringLiteral("#ffffff"))));
    bottomLay->addWidget(m_chartView, 0, Qt::AlignTop);

    bodyLay->addWidget(tablesTabs);
    bodyLay->addWidget(bottomPanel);

    mainScroll->setWidget(scrollBody);
    root->addWidget(mainScroll, 1);

    connect(addS, &QPushButton::clicked, this, &SanctionsRewardsWidget::onAddSanction);
    connect(addR, &QPushButton::clicked, this, &SanctionsRewardsWidget::onAddReward);
    connect(pdf, &QPushButton::clicked, this, &SanctionsRewardsWidget::onExportPdf);
    connect(csv, &QPushButton::clicked, this, &SanctionsRewardsWidget::onExportCsv);
    connect(m_filterEdit, &QLineEdit::textChanged, this, &SanctionsRewardsWidget::reloadAll);
    connect(m_severityFilter, qOverload<int>(&QComboBox::currentIndexChanged), this, &SanctionsRewardsWidget::reloadAll);
}

void SanctionsRewardsWidget::reloadAll()
{
    if (m_loadError) {
        m_loadError->clear();
        m_loadError->setVisible(false);
    }
    detectDb();
    if (m_dbOk) {
        updateKpiCards();
        loadSanctionsTable();
        loadRewardsTable();
        refreshAiPanel();
    } else {
        m_sanctionTable->setRowCount(0);
        m_rewardTable->setRowCount(0);
        m_aiText->setPlainText(
            tr("Les tables HR_SANCTION / HR_REWARD ne sont pas disponibles. "
               "Exécutez sql/hr_payroll_sanctions_oracle.sql (ou _mysql.sql) sur la base."));
        if (m_kpiSanctions)
            m_kpiSanctions->setText(QStringLiteral("—"));
        if (m_kpiRewards)
            m_kpiRewards->setText(QStringLiteral("—"));
        if (m_kpiDisciplined)
            m_kpiDisciplined->setText(QStringLiteral("—"));
        if (m_kpiRisk)
            m_kpiRisk->setText(QStringLiteral("—"));
        if (m_kpiMonthly)
            m_kpiMonthly->setText(QStringLiteral("—"));
    }
    rebuildMiniChart();
}

void SanctionsRewardsWidget::updateKpiCards()
{
    QSqlQuery q1;
    int sTotal = 0;
    if (q1.exec(QStringLiteral("SELECT COUNT(*) FROM HR_SANCTION")))
        q1.next(), sTotal = q1.value(0).toInt();
    m_kpiSanctions->setText(QString::number(sTotal));

    QSqlQuery q2;
    int rTotal = 0;
    if (q2.exec(QStringLiteral("SELECT COUNT(*) FROM HR_REWARD")))
        q2.next(), rTotal = q2.value(0).toInt();
    m_kpiRewards->setText(QString::number(rTotal));

    QString best;
    QSqlQuery q3;
    if (q3.exec(QStringLiteral(
            "SELECT nom FROM ( "
            "SELECT e.NOM AS nom FROM EMPLOYEE e WHERE e.ID NOT IN (SELECT ID_EMPLOYEE FROM HR_SANCTION "
            "WHERE TRUNC(SANCTION_DATE) >= ADD_MONTHS(TRUNC(SYSDATE),-6)) ) best WHERE ROWNUM <= 1"))) {
        if (q3.next())
            best = q3.value(0).toString();
    }
    m_kpiDisciplined->setText(best.isEmpty() ? QStringLiteral("—") : best);

    QSqlQuery q4;
    int risk = 0;
    if (q4.exec(QStringLiteral(
            "SELECT COUNT(*) FROM (SELECT ID_EMPLOYEE FROM HR_SANCTION "
            "WHERE TRUNC(SANCTION_DATE) >= ADD_MONTHS(TRUNC(SYSDATE),-2) "
            "GROUP BY ID_EMPLOYEE HAVING COUNT(*) >= 2)"))) {
        if (q4.next())
            risk = q4.value(0).toInt();
    }
    m_kpiRisk->setText(QString::number(risk));

    QSqlQuery q5;
    int sm = 0;
    if (q5.exec(QStringLiteral(
            "SELECT COUNT(*) FROM HR_SANCTION WHERE EXTRACT(YEAR FROM SANCTION_DATE)=EXTRACT(YEAR FROM SYSDATE) "
            "AND EXTRACT(MONTH FROM SANCTION_DATE)=EXTRACT(MONTH FROM SYSDATE)")))
        q5.next(), sm = q5.value(0).toInt();
    m_kpiMonthly->setText(QString::number(sm));
}

void SanctionsRewardsWidget::loadSanctionsTable()
{
    m_sanctionTable->setRowCount(0);
    const QString term = m_filterEdit->text().trimmed();
    const QString sev = m_severityFilter->currentIndex() <= 0 ? QString()
                                                              : m_severityFilter->currentText();
    const bool ora = m_oracleDialect;
    QString sql;
    if (ora) {
        QString inner = QStringLiteral(
            "SELECT NVL(e.NOM, '(Employé inconnu)') col0, s.SANCTION_TYPE col1, s.REASON col2, "
            "TO_CHAR(s.SANCTION_DATE,'DD/MM/YYYY') col3, s.SEVERITY col4, s.STATUS col5 "
            "FROM HR_SANCTION s LEFT JOIN EMPLOYEE e ON e.ID = s.ID_EMPLOYEE WHERE 1=1");
        if (!sev.isEmpty())
            inner += QStringLiteral(" AND s.SEVERITY = :sev");
        if (!term.isEmpty())
            inner += QStringLiteral(
                " AND (UPPER(NVL(e.NOM,'')) LIKE UPPER(:t) OR UPPER(s.REASON) LIKE UPPER(:t) "
                "OR UPPER(s.SANCTION_TYPE) LIKE UPPER(:t))");
        inner += QStringLiteral(" ORDER BY s.SANCTION_DATE DESC");
        sql = QStringLiteral("SELECT col0, col1, col2, col3, col4, col5 FROM ( %1 ) sbq WHERE ROWNUM <= 200")
                  .arg(inner);
    } else {
        sql = QStringLiteral(
            "SELECT IFNULL(e.NOM, '(Employé inconnu)'), s.SANCTION_TYPE, s.REASON, "
            "DATE_FORMAT(s.SANCTION_DATE,'%d/%m/%Y'), s.SEVERITY, s.STATUS "
            "FROM HR_SANCTION s LEFT JOIN EMPLOYEE e ON e.ID = s.ID_EMPLOYEE WHERE 1=1");
        if (!sev.isEmpty())
            sql += QStringLiteral(" AND s.SEVERITY = :sev");
        if (!term.isEmpty())
            sql += QStringLiteral(
                " AND (UPPER(IFNULL(e.NOM,'')) LIKE UPPER(:t) OR UPPER(s.REASON) LIKE UPPER(:t) "
                "OR UPPER(s.SANCTION_TYPE) LIKE UPPER(:t))");
        sql += QStringLiteral(" ORDER BY s.SANCTION_DATE DESC LIMIT 200");
    }

    QSqlQuery q;
    q.prepare(sql);
    if (!sev.isEmpty())
        q.bindValue(QStringLiteral(":sev"), sev);
    if (!term.isEmpty())
        q.bindValue(QStringLiteral(":t"), QStringLiteral("%") + term + QStringLiteral("%"));
    if (!q.exec()) {
        if (m_loadError) {
            m_loadError->setText(tr("Impossible de charger les sanctions : %1").arg(q.lastError().text()));
            m_loadError->setVisible(true);
        }
        return;
    }
    int r = 0;
    const QColor cellFg(QStringLiteral("#0f172a"));
    while (q.next()) {
        m_sanctionTable->insertRow(r);
        for (int c = 0; c < 6; ++c) {
            auto *it = new QTableWidgetItem(q.value(c).toString());
            it->setForeground(QBrush(cellFg));
            m_sanctionTable->setItem(r, c, it);
        }
        ++r;
    }
    m_sanctionTable->resizeColumnsToContents();
}

void SanctionsRewardsWidget::loadRewardsTable()
{
    m_rewardTable->setRowCount(0);
    const QString term = m_filterEdit->text().trimmed();
    const bool ora = m_oracleDialect;
    QString sql;
    if (ora) {
        QString inner = QStringLiteral(
            "SELECT r.REWARD_TYPE col0, NVL(e.NOM, '(Employé inconnu)') col1, r.REWARD_VALUE col2, "
            "r.ACHIEVEMENT_LEVEL col3, TO_CHAR(r.REWARD_DATE,'DD/MM/YYYY') col4 "
            "FROM HR_REWARD r LEFT JOIN EMPLOYEE e ON e.ID = r.ID_EMPLOYEE WHERE 1=1");
        if (!term.isEmpty())
            inner += QStringLiteral(
                " AND (UPPER(NVL(e.NOM,'')) LIKE UPPER(:t) OR UPPER(r.REWARD_TYPE) LIKE UPPER(:t))");
        inner += QStringLiteral(" ORDER BY r.REWARD_DATE DESC");
        sql = QStringLiteral("SELECT col0, col1, col2, col3, col4 FROM ( %1 ) sbq WHERE ROWNUM <= 200").arg(inner);
    } else {
        sql = QStringLiteral(
            "SELECT r.REWARD_TYPE, IFNULL(e.NOM, '(Employé inconnu)'), r.REWARD_VALUE, r.ACHIEVEMENT_LEVEL, "
            "DATE_FORMAT(r.REWARD_DATE,'%d/%m/%Y') "
            "FROM HR_REWARD r LEFT JOIN EMPLOYEE e ON e.ID = r.ID_EMPLOYEE WHERE 1=1");
        if (!term.isEmpty())
            sql += QStringLiteral(
                " AND (UPPER(IFNULL(e.NOM,'')) LIKE UPPER(:t) OR UPPER(r.REWARD_TYPE) LIKE UPPER(:t))");
        sql += QStringLiteral(" ORDER BY r.REWARD_DATE DESC LIMIT 200");
    }

    QSqlQuery q;
    q.prepare(sql);
    if (!term.isEmpty())
        q.bindValue(QStringLiteral(":t"), QStringLiteral("%") + term + QStringLiteral("%"));
    if (!q.exec()) {
        if (m_loadError) {
            const QString prev = m_loadError->text();
            const QString msg = tr("Impossible de charger les récompenses : %1").arg(q.lastError().text());
            m_loadError->setText(prev.isEmpty() ? msg : prev + QStringLiteral("\n") + msg);
            m_loadError->setVisible(true);
        }
        return;
    }
    int r = 0;
    const QColor cellFg(QStringLiteral("#0f172a"));
    while (q.next()) {
        m_rewardTable->insertRow(r);
        for (int col = 0; col < 5; ++col) {
            QString txt;
            if (col == 2)
                txt = QLocale::system().toString(q.value(2).toDouble(), 'f', 2) + QStringLiteral(" TND");
            else
                txt = q.value(col).toString();
            auto *it = new QTableWidgetItem(txt);
            it->setForeground(QBrush(cellFg));
            m_rewardTable->setItem(r, col, it);
        }
        ++r;
    }
    m_rewardTable->resizeColumnsToContents();
}

void SanctionsRewardsWidget::rebuildMiniChart()
{
    m_chart->removeAllSeries();
    for (QAbstractAxis *a : m_chart->axes())
        m_chart->removeAxis(a);

    auto *san = new QBarSet(tr("Sanctions"));
    auto *rew = new QBarSet(tr("Récompenses"));
    QStringList cats;
    for (int i = 5; i >= 0; --i) {
        const QDate d = QDate::currentDate().addMonths(-i);
        cats << d.toString(QStringLiteral("MMM yy"));
        QSqlQuery q1;
        q1.prepare(QStringLiteral(
            "SELECT COUNT(*) FROM HR_SANCTION WHERE EXTRACT(YEAR FROM SANCTION_DATE)=:y AND EXTRACT(MONTH FROM SANCTION_DATE)=:m"));
        q1.bindValue(QStringLiteral(":y"), d.year());
        q1.bindValue(QStringLiteral(":m"), d.month());
        int s = 0;
        if (q1.exec() && q1.next())
            s = q1.value(0).toInt();
        QSqlQuery q2;
        q2.prepare(QStringLiteral(
            "SELECT COUNT(*) FROM HR_REWARD WHERE EXTRACT(YEAR FROM REWARD_DATE)=:y AND EXTRACT(MONTH FROM REWARD_DATE)=:m"));
        q2.bindValue(QStringLiteral(":y"), d.year());
        q2.bindValue(QStringLiteral(":m"), d.month());
        int rr = 0;
        if (q2.exec() && q2.next())
            rr = q2.value(0).toInt();
        *san << s;
        *rew << rr;
    }
    san->setBrush(QColor(QStringLiteral("#ef4444")));
    rew->setBrush(QColor(QStringLiteral("#10b981")));
    auto *series = new QBarSeries();
    series->setBarWidth(0.72);
    series->append(san);
    series->append(rew);
    m_chart->addSeries(series);
    m_chart->setBackgroundBrush(QBrush(QColor(QStringLiteral("#ffffff"))));
    m_chart->setPlotAreaBackgroundVisible(true);
    m_chart->setPlotAreaBackgroundBrush(QBrush(QColor(QStringLiteral("#f8fafc"))));
    auto *axisX = new QBarCategoryAxis();
    axisX->append(cats);
    axisX->setLabelsBrush(QBrush(QColor(QStringLiteral("#475569"))));
    auto *axisY = new QValueAxis();
    axisY->setLabelsBrush(QBrush(QColor(QStringLiteral("#475569"))));
    axisY->setLabelFormat(QStringLiteral("%d"));
    int peak = 0;
    for (int i = 0; i < san->count(); ++i) {
        peak = qMax(peak, static_cast<int>(san->at(i)));
        peak = qMax(peak, static_cast<int>(rew->at(i)));
    }
    axisY->setRange(0, qMax(5, peak + 1));
    m_chart->addAxis(axisX, Qt::AlignBottom);
    m_chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisX);
    series->attachAxis(axisY);
    m_chart->setMargins({10, 8, 10, 8});
}

void SanctionsRewardsWidget::refreshAiPanel()
{
    QStringList lines;
    lines << tr("=== Synthèse automatique ===");

    QSqlQuery q;
    if (q.exec(QStringLiteral(
            "SELECT col0, col1 FROM ( "
            "SELECT e.NOM col0, COUNT(*) col1 FROM HR_SANCTION s JOIN EMPLOYEE e ON e.ID=s.ID_EMPLOYEE "
            "WHERE UPPER(s.SANCTION_TYPE) LIKE '%RETARD%' AND s.SANCTION_DATE >= ADD_MONTHS(TRUNC(SYSDATE),-2) "
            "GROUP BY e.NOM HAVING COUNT(*)>=3 ORDER BY col1 DESC ) retards WHERE ROWNUM <= 5"))) {
        lines << tr("\n• Retards répétés (3+ en 2 mois) :");
        while (q.next())
            lines << QStringLiteral("  - %1 (%2)").arg(q.value(0).toString()).arg(q.value(1).toInt());
    }

    if (q.exec(QStringLiteral(
            "SELECT col0 FROM ( "
            "SELECT e.NOM col0, SUM(r.REWARD_VALUE) sm FROM EMPLOYEE e JOIN HR_REWARD r ON r.ID_EMPLOYEE=e.ID "
            "GROUP BY e.NOM HAVING SUM(r.REWARD_VALUE) > 500 ORDER BY sm DESC ) stars WHERE ROWNUM <= 3"))) {
        lines << tr("\n• Candidats « Employé du mois » (volume de récompenses) :");
        while (q.next())
            lines << QStringLiteral("  - %1").arg(q.value(0).toString());
    }

    if (q.exec(QStringLiteral(
            "SELECT col0 FROM ( "
            "SELECT e.NOM col0 FROM EMPLOYEE e WHERE e.ID IN ("
            "SELECT ID_EMPLOYEE FROM HR_SANCTION WHERE SEVERITY IN ('GRAVE','CRITIQUE') "
            "AND SANCTION_DATE >= ADD_MONTHS(TRUNC(SYSDATE),-6) "
            "GROUP BY ID_EMPLOYEE HAVING COUNT(*)>=2) ) risk WHERE ROWNUM <= 8"))) {
        lines << tr("\n• Risque disciplinaire élevé (gravité forte, récidive) :");
        while (q.next())
            lines << QStringLiteral("  - %1").arg(q.value(0).toString());
    }

    lines << tr("\n• Actions suggérées : entretien individuel, plan d'amélioration, valorisation publique des récompenses.");
    m_aiText->setPlainText(lines.join(QStringLiteral("\n")));
}

void SanctionsRewardsWidget::onAddSanction()
{
    if (!m_dbOk)
        return;
    int empId = 0;
    QString empName;
    if (!pickEmployee(this, &empId, &empName))
        return;

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Nouvelle sanction"));
    auto *form = new QFormLayout(&dlg);
    auto *type = new QComboBox(&dlg);
    type->addItems({tr("Retard fréquent"), tr("Absence injustifiée"), tr("Avertissement"), tr("Suspension temporaire"),
                    tr("Problème de performance")});
    auto *reason = new QLineEdit(&dlg);
    auto *sev = new QComboBox(&dlg);
    sev->addItems({QStringLiteral("LEGER"), QStringLiteral("MODERE"), QStringLiteral("GRAVE"), QStringLiteral("CRITIQUE")});
    auto *dt = new QDateEdit(QDate::currentDate(), &dlg);
    dt->setCalendarPopup(true);
    form->addRow(tr("Type"), type);
    form->addRow(tr("Motif"), reason);
    form->addRow(tr("Gravité"), sev);
    form->addRow(tr("Date"), dt);
    auto *box = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dlg);
    QObject::connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(box);
    if (dlg.exec() != QDialog::Accepted || reason->text().trimmed().isEmpty())
        return;

    QSqlQuery ins;
    ins.prepare(QStringLiteral(
        "INSERT INTO HR_SANCTION (ID_EMPLOYEE, SANCTION_TYPE, REASON, SEVERITY, ADMIN_RESP, STATUS, SANCTION_DATE) "
        "VALUES (:e,:t,:r,:s,:a,'ACTIVE',:d)"));
    ins.bindValue(QStringLiteral(":e"), empId);
    ins.bindValue(QStringLiteral(":t"), type->currentText());
    ins.bindValue(QStringLiteral(":r"), reason->text().trimmed());
    ins.bindValue(QStringLiteral(":s"), sev->currentText());
    ins.bindValue(QStringLiteral(":a"), QStringLiteral("RH"));
    ins.bindValue(QStringLiteral(":d"), dt->date());
    if (!ins.exec()) {
        QMessageBox::warning(this, tr("Sanction"), ins.lastError().text());
        return;
    }
    reloadAll();
}

void SanctionsRewardsWidget::onAddReward()
{
    if (!m_dbOk)
        return;
    int empId = 0;
    QString empName;
    if (!pickEmployee(this, &empId, &empName))
        return;

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Nouvelle récompense"));
    auto *form = new QFormLayout(&dlg);
    auto *type = new QComboBox(&dlg);
    type->addItems({tr("Employé du mois"), tr("Prime performance"), tr("Assiduité parfaite"), tr("Productivité"),
                    tr("Badge / achievement")});
    auto *val = new QDoubleSpinBox(&dlg);
    val->setRange(0, 1e7);
    val->setDecimals(2);
    auto *lvl = new QComboBox(&dlg);
    lvl->addItems({QStringLiteral("BRONZE"), QStringLiteral("ARGENT"), QStringLiteral("OR"), QStringLiteral("PLATINE")});
    auto *dt = new QDateEdit(QDate::currentDate(), &dlg);
    dt->setCalendarPopup(true);
    form->addRow(tr("Type"), type);
    form->addRow(tr("Valeur (TND)"), val);
    form->addRow(tr("Niveau"), lvl);
    form->addRow(tr("Date"), dt);
    auto *box = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dlg);
    QObject::connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(box);
    if (dlg.exec() != QDialog::Accepted)
        return;

    QSqlQuery ins;
    ins.prepare(QStringLiteral(
        "INSERT INTO HR_REWARD (ID_EMPLOYEE, REWARD_TYPE, REWARD_VALUE, ACHIEVEMENT_LEVEL, REWARD_DATE, NOTES) "
        "VALUES (:e,:t,:v,:l,:d,NULL)"));
    ins.bindValue(QStringLiteral(":e"), empId);
    ins.bindValue(QStringLiteral(":t"), type->currentText());
    ins.bindValue(QStringLiteral(":v"), val->value());
    ins.bindValue(QStringLiteral(":l"), lvl->currentText());
    ins.bindValue(QStringLiteral(":d"), dt->date());
    if (!ins.exec()) {
        QMessageBox::warning(this, tr("Récompense"), ins.lastError().text());
        return;
    }
    reloadAll();
}

void SanctionsRewardsWidget::onExportPdf()
{
    QTextDocument doc;
    const QString body = m_aiText->toPlainText().toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br/>"));
    doc.setHtml(QStringLiteral("<h1>Rapport discipline & récompenses</h1><p>%1</p>").arg(body));
    const QString path = QFileDialog::getSaveFileName(this, tr("PDF"), QStringLiteral("rh_sanctions_rewards.pdf"),
                                                      tr("PDF (*.pdf)"));
    if (path.isEmpty())
        return;
    QPrinter pr(QPrinter::HighResolution);
    pr.setOutputFormat(QPrinter::PdfFormat);
    pr.setOutputFileName(path);
    doc.print(&pr);
    QMessageBox::information(this, tr("Export"), tr("PDF enregistré : %1").arg(path));
}

void SanctionsRewardsWidget::onExportCsv()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("CSV"), QStringLiteral("sanctions.csv"), tr("CSV (*.csv)"));
    if (path.isEmpty())
        return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
        return;
    QTextStream ts(&f);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    ts.setEncoding(QStringConverter::Utf8);
#else
    ts.setCodec("UTF-8");
#endif
    ts << "employee;type;reason;date;severity;status\n";
    for (int r = 0; r < m_sanctionTable->rowCount(); ++r) {
        QStringList row;
        for (int c = 0; c < 6; ++c) {
            auto *it = m_sanctionTable->item(r, c);
            row << (it ? it->text() : QString());
        }
        ts << row.join(';') << '\n';
    }
    QMessageBox::information(this, tr("Export"), tr("CSV enregistré : %1").arg(path));
}
