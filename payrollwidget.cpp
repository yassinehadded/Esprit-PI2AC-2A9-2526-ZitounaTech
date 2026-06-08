#include "payrollwidget.h"

#include "financeaiclient.h"
#include "payrollaidatabase.h"

#include <QAbstractItemView>
#include <QBrush>
#include <QChart>
#include <QChartView>
#include <QColor>
#include <QComboBox>
#include <QDate>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QProgressBar>
#include <QRegularExpression>
#include <QShowEvent>
#include <QTextEdit>
#include <QTimer>
#include <QLocale>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPrinter>
#include <QPushButton>
#include <QSpinBox>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QScrollArea>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextDocument>
#include <QTextStream>
#include <QVBoxLayout>
#include <QWidget>
#include <QBrush>
#include <QSizePolicy>
#include <QtCharts/QAbstractAxis>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QStringConverter>
#endif

#include <QIODevice>

#include <algorithm>

namespace {
constexpr double kDefaultOvertimeHourRate = 15.0;

QString money(double v)
{
    return QLocale::system().toString(v, 'f', 2) + QStringLiteral(" TND");
}

QPixmap makeAvatar(const QString &name, int size = 72)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(QStringLiteral("#e2e8f0")));
    p.setPen(QPen(QColor(QStringLiteral("#cbd5e1")), 1));
    p.drawEllipse(0, 0, size - 1, size - 1);
    p.setPen(QColor(QStringLiteral("#0f172a")));
    QFont f = p.font();
    f.setPixelSize(size / 2);
    f.setBold(true);
    p.setFont(f);
    const QString ch = name.trimmed().isEmpty() ? QStringLiteral("?") : name.trimmed().left(1).toUpper();
    p.drawText(pm.rect(), Qt::AlignCenter, ch);
    return pm;
}
} // namespace

PayrollWidget::PayrollWidget(QWidget *parent)
    : QWidget(parent)
    , m_payrollAiClient(new FinanceAiClient(this))
    , m_autoAnalyzeTimer(new QTimer(this))
{
    m_autoAnalyzeTimer->setSingleShot(true);
    m_autoAnalyzeTimer->setInterval(700);
    connect(m_autoAnalyzeTimer, &QTimer::timeout, this, &PayrollWidget::runFullAiAnalysis);

    connect(m_payrollAiClient, &FinanceAiClient::responseReady, this, &PayrollWidget::onAiResponseReady);
    connect(m_payrollAiClient, &FinanceAiClient::requestFailed, this, &PayrollWidget::onAiRequestFailed);

    buildUi();
    detectDbTables();
    loadEmployees();

    QSqlDatabase db = QSqlDatabase::database();
    PayrollAiDatabase::ensureTables(db, nullptr);
}

void PayrollWidget::detectDbTables()
{
    m_tablesOk = false;
    QSqlQuery q;
    if (!q.exec(QStringLiteral("SELECT 1 FROM HR_PAYROLL WHERE 1=0"))) {
        if (m_dbBanner) {
            m_dbBanner->setText(tr("⚠ Tables HR_PAYROLL introuvables. Exécutez sql/hr_payroll_sanctions_oracle.sql "
                                   "(ou _mysql.sql) sur la base."));
            m_dbBanner->setVisible(true);
        }
        if (m_saveBtn)
            m_saveBtn->setEnabled(false);
        return;
    }
    m_tablesOk = true;
    if (m_dbBanner)
        m_dbBanner->setVisible(false);
    if (m_saveBtn)
        m_saveBtn->setEnabled(true);
}

void PayrollWidget::buildUi()
{
    setObjectName(QStringLiteral("PayrollWidget"));
    setAttribute(Qt::WA_StyledBackground, true);
    setAutoFillBackground(true);
    // Thème clair aligné sur QTabWidget::pane (#ffffff) du module RH — lisibilité maximale.
    setStyleSheet(QStringLiteral(
        "#PayrollWidget { background: #f8fafc; }"
        "QFrame#glassCard { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 12px; }"
        "#PayrollWidget > QLabel { color: #334155; font-size: 13px; }"
        "#PayrollWidget QFrame#glassCard QLabel { color: #1e293b; font-size: 13px; }"
        "#PayrollWidget QLineEdit, #PayrollWidget QComboBox, #PayrollWidget QSpinBox, #PayrollWidget QDoubleSpinBox { "
        "background: #ffffff; color: #0f172a; border: 1px solid #cbd5e1; border-radius: 8px; "
        "padding: 6px 8px; min-height: 32px; selection-background-color: #2563eb; }"
        "#PayrollWidget QPushButton { background: #2563eb; color: #ffffff; border-radius: 8px; "
        "padding: 8px 14px; font-weight: 600; border: none; }"
        "#PayrollWidget QPushButton:hover { background: #1d4ed8; }"
        "#PayrollWidget QPushButton#secondaryPayBtn { background: #ffffff; color: #334155; "
        "border: 1px solid #cbd5e1; }"
        "#PayrollWidget QPushButton#secondaryPayBtn:hover { background: #f1f5f9; }"
        "#PayrollWidget QScrollArea { background: transparent; border: none; }"
        "#PayrollWidget QTableWidget { background: #ffffff; alternate-background-color: #f8fafc; color: #0f172a; "
        "gridline-color: #e2e8f0; border: 1px solid #e2e8f0; border-radius: 8px; font-size: 13px; }"
        "#PayrollWidget QTableWidget QHeaderView::section { background: #e2e8f0; color: #0f172a; padding: 10px 8px; "
        "font-weight: 700; font-size: 13px; border: none; border-right: 1px solid #cbd5e1; border-bottom: 2px solid #94a3b8; }"));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(14);

    m_dbBanner = new QLabel(this);
    m_dbBanner->setWordWrap(true);
    m_dbBanner->setStyleSheet(QStringLiteral(
        "QLabel { background: #fef2f2; border: 1px solid #fecaca; border-radius: 10px; "
        "padding: 10px; color: #991b1b; }"));
    m_dbBanner->setVisible(false);
    root->addWidget(m_dbBanner);

    auto *scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("payrollScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    auto *scrollBody = new QWidget(scroll);
    auto *bodyLay = new QVBoxLayout(scrollBody);
    bodyLay->setContentsMargins(0, 0, 0, 0);
    bodyLay->setSpacing(14);

    auto *title = new QLabel(
        tr("<span style='font-size:20px;font-weight:700;color:#0f172a;'>Paie & salaires</span> "
           "<span style='color:#64748b;font-size:13px;'> — calcul en temps réel</span>"),
        scrollBody);
    title->setTextFormat(Qt::RichText);
    bodyLay->addWidget(title);

    auto *toolbar = new QGridLayout();
    toolbar->setHorizontalSpacing(10);
    toolbar->setVerticalSpacing(10);
    m_searchEdit = new QLineEdit(scrollBody);
    m_searchEdit->setPlaceholderText(tr("Rechercher employé…"));
    m_deptFilterCombo = new QComboBox(scrollBody);
    m_deptFilterCombo->addItem(tr("Tous les départements"), QString());
    m_yearSpin = new QSpinBox(scrollBody);
    m_yearSpin->setRange(2000, 2100);
    m_yearSpin->setValue(QDate::currentDate().year());
    m_yearSpin->setMinimumWidth(96);
    m_yearSpin->setAlignment(Qt::AlignCenter);
    m_monthSpin = new QSpinBox(scrollBody);
    m_monthSpin->setRange(1, 12);
    m_monthSpin->setValue(QDate::currentDate().month());
    m_monthSpin->setMinimumWidth(56);
    m_monthSpin->setAlignment(Qt::AlignCenter);
    m_employeeCombo = new QComboBox(scrollBody);
    m_employeeCombo->setMinimumWidth(220);
    int gridRow = 0;
    toolbar->addWidget(new QLabel(tr("Département:"), scrollBody), gridRow, 0);
    toolbar->addWidget(m_deptFilterCombo, gridRow, 1, 1, 2);
    toolbar->addWidget(new QLabel(tr("Période (année / mois):"), scrollBody), gridRow, 3);
    toolbar->addWidget(m_yearSpin, gridRow, 4);
    toolbar->addWidget(new QLabel(tr("/"), scrollBody), gridRow, 5);
    toolbar->addWidget(m_monthSpin, gridRow, 6);
    ++gridRow;
    toolbar->addWidget(new QLabel(tr("Employé:"), scrollBody), gridRow, 0);
    toolbar->addWidget(m_employeeCombo, gridRow, 1, 1, 4);
    toolbar->addWidget(m_searchEdit, gridRow, 5, 1, 2);
    toolbar->setColumnStretch(2, 1);
    toolbar->setColumnStretch(6, 1);
    bodyLay->addLayout(toolbar);

    auto *cardsRow = new QWidget(scrollBody);
    auto *cardsLay = new QHBoxLayout(cardsRow);
    cardsLay->setContentsMargins(0, 0, 0, 0);
    cardsLay->setSpacing(12);

    // --- Left card (profil) ---
    auto *left = new QFrame(scrollBody);
    left->setObjectName(QStringLiteral("glassCard"));
    left->setMinimumWidth(232);
    left->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    auto *leftLay = new QVBoxLayout(left);
    leftLay->setContentsMargins(16, 16, 16, 16);
    leftLay->setSpacing(10);
    m_avatarLabel = new QLabel(left);
    m_avatarLabel->setFixedSize(88, 88);
    m_avatarLabel->setMinimumSize(88, 88);
    m_avatarLabel->setMaximumSize(88, 88);
    m_avatarLabel->setAlignment(Qt::AlignCenter);
    m_avatarLabel->setScaledContents(false);
    m_avatarLabel->setStyleSheet(QStringLiteral("background: transparent;"));
    leftLay->addWidget(m_avatarLabel, 0, Qt::AlignHCenter);
    m_nameLabel = new QLabel(tr("—"), left);
    m_nameLabel->setStyleSheet(QStringLiteral("font-size:17px;font-weight:700;color:#0f172a;"));
    m_nameLabel->setAlignment(Qt::AlignCenter);
    m_nameLabel->setWordWrap(true);
    leftLay->addWidget(m_nameLabel);
    m_idLabel = new QLabel(left);
    m_posteLabel = new QLabel(left);
    m_deptLabel = new QLabel(left);
    m_contractLabel = new QLabel(left);
    for (auto *l : {m_idLabel, m_posteLabel, m_deptLabel, m_contractLabel}) {
        l->setWordWrap(true);
        l->setTextFormat(Qt::RichText);
        l->setAlignment(Qt::AlignTop | Qt::AlignLeft);
        l->setMinimumHeight(24);
        l->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        leftLay->addWidget(l);
    }
    leftLay->addStretch(1);
    cardsLay->addWidget(left, 1);

    // --- Center : grille libellé / champ ---
    auto *center = new QFrame(scrollBody);
    center->setObjectName(QStringLiteral("glassCard"));
    center->setMinimumWidth(320);
    center->setMinimumHeight(280);
    center->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Preferred);
    auto *centerLay = new QVBoxLayout(center);
    centerLay->setContentsMargins(16, 16, 16, 16);
    centerLay->setSpacing(12);
    auto *centerTitle = new QLabel(tr("<b style='color:#0f172a;'>Composantes de paie</b>"), center);
    centerTitle->setTextFormat(Qt::RichText);
    centerLay->addWidget(centerTitle);

    auto *formGrid = new QGridLayout();
    formGrid->setHorizontalSpacing(14);
    formGrid->setVerticalSpacing(10);
    formGrid->setColumnStretch(1, 1);

    auto makeMoneySpin = [&](double max) {
        auto *s = new QDoubleSpinBox(center);
        s->setRange(0, max);
        s->setDecimals(2);
        s->setSingleStep(50);
        s->setLocale(QLocale::system());
        s->setMinimumHeight(36);
        s->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        return s;
    };
    auto addFormRow = [&](int row, const QString &text, QWidget *field) {
        auto *lab = new QLabel(text, center);
        lab->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        lab->setWordWrap(true);
        lab->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        formGrid->addWidget(lab, row, 0);
        formGrid->addWidget(field, row, 1);
    };

    m_contractCombo = new QComboBox(center);
    m_contractCombo->addItems({tr("CDI"), tr("CDD"), tr("Stage"), tr("Freelance / consultant")});
    int r = 0;
    addFormRow(r++, tr("Type de contrat"), m_contractCombo);

    m_baseSpin = makeMoneySpin(1e7);
    m_bonusSpin = makeMoneySpin(1e7);
    m_overtimeSpin = makeMoneySpin(1e7);
    m_overtimeSpin->setReadOnly(true);
    m_overtimeSpin->setToolTip(tr("Montant calculé depuis HR_OVERTIME (TOTAL_PAYMENT) pour le mois, "
                                  "ou équivalent heures × %1 TND.").arg(kDefaultOvertimeHourRate));
    m_deductionSpin = makeMoneySpin(1e7);
    m_attendanceBonusSpin = makeMoneySpin(1e7);
    m_performanceBonusSpin = makeMoneySpin(1e7);

    addFormRow(r++, tr("Salaire de base"), m_baseSpin);
    addFormRow(r++, tr("Primes / bonus manuels"), m_bonusSpin);
    addFormRow(r++, tr("Heures supplémentaires (montant)"), m_overtimeSpin);
    addFormRow(r++, tr("Retenues / déductions"), m_deductionSpin);
    addFormRow(r++, tr("Prime assiduité"), m_attendanceBonusSpin);
    addFormRow(r++, tr("Prime performance"), m_performanceBonusSpin);

    centerLay->addLayout(formGrid);

    auto *btnRow = new QHBoxLayout();
    btnRow->setSpacing(10);
    m_saveBtn = new QPushButton(tr("Enregistrer la paie"), center);
    auto *pdfBtn = new QPushButton(tr("PDF bulletin"), center);
    auto *csvBtn = new QPushButton(tr("Excel (CSV)"), center);
    auto *printBtn = new QPushButton(tr("Imprimer"), center);
    pdfBtn->setObjectName(QStringLiteral("secondaryPayBtn"));
    csvBtn->setObjectName(QStringLiteral("secondaryPayBtn"));
    printBtn->setObjectName(QStringLiteral("secondaryPayBtn"));
    btnRow->addWidget(m_saveBtn);
    btnRow->addWidget(pdfBtn);
    btnRow->addWidget(csvBtn);
    btnRow->addWidget(printBtn);
    centerLay->addLayout(btnRow);
    centerLay->addStretch(1);

    cardsLay->addWidget(center, 2);

    // --- Right (synthèse + courbe) ---
    auto *right = new QFrame(scrollBody);
    right->setObjectName(QStringLiteral("glassCard"));
    right->setMinimumWidth(280);
    right->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    auto *rightLay = new QVBoxLayout(right);
    rightLay->setContentsMargins(16, 16, 16, 16);
    rightLay->setSpacing(12);
    auto *rightTitle = new QLabel(tr("<b style='color:#0f172a;font-size:14px;'>Analyse & indicateurs</b>"), right);
    rightTitle->setTextFormat(Qt::RichText);
    rightLay->addWidget(rightTitle);
    m_finalSalaryLabel = new QLabel(tr("—"), right);
    m_finalSalaryLabel->setAlignment(Qt::AlignCenter);
    m_finalSalaryLabel->setWordWrap(true);
    m_finalSalaryLabel->setStyleSheet(QStringLiteral(
        "QLabel { font-size: 22px; font-weight: 800; color: #166534; padding: 14px 12px; "
        "background: #dcfce7; border-radius: 12px; border: 1px solid #86efac; }"));
    rightLay->addWidget(m_finalSalaryLabel);
    m_costIndicatorLabel = new QLabel(right);
    m_costIndicatorLabel->setWordWrap(true);
    m_costIndicatorLabel->setTextFormat(Qt::RichText);
    m_otStatsLabel = new QLabel(right);
    m_otStatsLabel->setWordWrap(true);
    m_otStatsLabel->setTextFormat(Qt::RichText);
    rightLay->addWidget(m_costIndicatorLabel);
    rightLay->addWidget(m_otStatsLabel);

    m_chart = new QChart();
    m_chart->setTitle(tr("Évolution du net enregistré"));
    m_chart->setTitleBrush(QBrush(QColor(QStringLiteral("#0f172a"))));
    m_chart->setBackgroundRoundness(8);
    m_chart->setBackgroundBrush(QBrush(QColor(QStringLiteral("#ffffff"))));
    m_chart->setPlotAreaBackgroundVisible(true);
    m_chart->setPlotAreaBackgroundBrush(QBrush(QColor(QStringLiteral("#f8fafc"))));
    m_chart->legend()->setVisible(false);
    m_chartView = new QChartView(m_chart, right);
    m_chartView->setRenderHint(QPainter::Antialiasing);
    m_chartView->setMinimumHeight(160);
    m_chartView->setMaximumHeight(240);
    m_chartView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    m_chartView->setFrameShape(QFrame::StyledPanel);
    m_chartView->setFrameShadow(QFrame::Plain);
    m_chartView->setLineWidth(1);
    m_chartView->setAttribute(Qt::WA_StyledBackground, true);
    m_chartView->setAutoFillBackground(true);
    m_chartView->setBackgroundBrush(QBrush(QColor(QStringLiteral("#ffffff"))));
    rightLay->addWidget(m_chartView, 0, Qt::AlignTop);

    cardsLay->addWidget(right, 1);

    cardsRow->setMinimumHeight(320);
    bodyLay->addWidget(cardsRow);

    buildAiPanel(scrollBody, bodyLay);

    m_historyTable = new QTableWidget(0, 8, scrollBody);
    m_historyTable->setHorizontalHeaderLabels({
        tr("Année"), tr("Mois"), tr("Base"), tr("Bonus"), tr("HS"), tr("Retenues"),
        tr("Primes A+P"), tr("Net"),
    });
    m_historyTable->horizontalHeader()->setStretchLastSection(true);
    m_historyTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_historyTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_historyTable->setAlternatingRowColors(true);
    m_historyTable->setMinimumHeight(200);
    m_historyTable->setShowGrid(true);
    m_historyTable->verticalHeader()->setVisible(false);
    m_historyTable->verticalHeader()->setDefaultSectionSize(36);
    auto *histBtn = new QPushButton(tr("Actualiser historique"), scrollBody);
    histBtn->setObjectName(QStringLiteral("secondaryPayBtn"));
    auto *histHeader = new QFrame(scrollBody);
    histHeader->setObjectName(QStringLiteral("glassCard"));
    auto *histRow = new QHBoxLayout(histHeader);
    histRow->setContentsMargins(12, 8, 12, 8);
    histRow->addWidget(new QLabel(tr("<b style='color:#0f172a;'>Historique mensuel</b>"), histHeader));
    histRow->addStretch();
    histRow->addWidget(histBtn);
    bodyLay->addWidget(histHeader);
    bodyLay->addWidget(m_historyTable);

    scroll->setWidget(scrollBody);
    root->addWidget(scroll, 1);

    connect(m_employeeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &PayrollWidget::onEmployeeChanged);
    connect(m_yearSpin, qOverload<int>(&QSpinBox::valueChanged), this, &PayrollWidget::onPeriodChanged);
    connect(m_monthSpin, qOverload<int>(&QSpinBox::valueChanged), this, &PayrollWidget::onPeriodChanged);
    connect(m_contractCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &PayrollWidget::onComponentChanged);
    for (auto *w : std::initializer_list<QDoubleSpinBox *>{m_baseSpin, m_bonusSpin, m_deductionSpin, m_attendanceBonusSpin,
                                                            m_performanceBonusSpin}) {
        connect(w, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &PayrollWidget::onComponentChanged);
    }
    connect(m_saveBtn, &QPushButton::clicked, this, &PayrollWidget::onSaveClicked);
    connect(pdfBtn, &QPushButton::clicked, this, &PayrollWidget::onExportPdfClicked);
    connect(csvBtn, &QPushButton::clicked, this, &PayrollWidget::onExportCsvClicked);
    connect(printBtn, &QPushButton::clicked, this, &PayrollWidget::onPrintClicked);
    connect(histBtn, &QPushButton::clicked, this, &PayrollWidget::onRefreshHistoryClicked);
    connect(m_deptFilterCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &PayrollWidget::loadEmployees);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString &) { loadEmployees(); });
}

void PayrollWidget::buildAiPanel(QWidget *scrollBody, QVBoxLayout *bodyLay)
{
    auto *aiFrame = new QFrame(scrollBody);
    aiFrame->setObjectName(QStringLiteral("glassCard"));
    auto *aiLay = new QVBoxLayout(aiFrame);
    aiLay->setContentsMargins(16, 16, 16, 16);
    aiLay->setSpacing(12);

    auto *aiTitle = new QLabel(
        tr("<span style='font-size:18px;font-weight:700;color:#0f172a;'>Intelligence IA — Paie & RH</span> "
           "<span style='color:#64748b;font-size:13px;'> — primes, sanctions, recompenses (Hugging Face)</span>"),
        aiFrame);
    aiTitle->setTextFormat(Qt::RichText);
    aiLay->addWidget(aiTitle);

    m_aiApiBanner = new QLabel(aiFrame);
    m_aiApiBanner->setWordWrap(true);
    m_aiApiBanner->setStyleSheet(QStringLiteral(
        "QLabel { background: #fffbeb; border: 1px solid #fde68a; border-radius: 8px; "
        "padding: 8px; color: #92400e; }"));
    m_aiApiBanner->setVisible(!m_payrollAiClient->hasApiKey());
    m_aiApiBanner->setText(tr("Cle HUGGINGFACE_API_KEY absente — score RH local actif ; suggestions IA desactivees."));
    aiLay->addWidget(m_aiApiBanner);

    auto *toolRow = new QHBoxLayout();
    m_analyzeHrBtn = new QPushButton(tr("Analyser les facteurs RH"), aiFrame);
    m_analyzeHrBtn->setMinimumHeight(40);
    toolRow->addWidget(m_analyzeHrBtn);
    toolRow->addStretch();
    aiLay->addLayout(toolRow);

    auto *scoreRow = new QHBoxLayout();
    m_rhScoreBar = new QProgressBar(aiFrame);
    m_rhScoreBar->setRange(0, 100);
    m_rhScoreBar->setValue(0);
    m_rhScoreBar->setTextVisible(true);
    m_rhScoreBar->setFormat(tr("Score RH : %p%"));
    m_rhScoreBar->setMinimumHeight(28);
    scoreRow->addWidget(m_rhScoreBar, 1);
    m_rhBadgeLabel = new QLabel(aiFrame);
    m_rhBadgeLabel->setTextFormat(Qt::RichText);
    scoreRow->addWidget(m_rhBadgeLabel);
    aiLay->addLayout(scoreRow);

    m_rhFactorsLabel = new QLabel(tr("Facteurs RH : en attente d'analyse…"), aiFrame);
    m_rhFactorsLabel->setWordWrap(true);
    m_rhFactorsLabel->setTextFormat(Qt::RichText);
    m_rhFactorsLabel->setStyleSheet(QStringLiteral("color:#475569;font-size:13px;"));
    aiLay->addWidget(m_rhFactorsLabel);

    auto *cardsAi = new QHBoxLayout();
    cardsAi->setSpacing(10);
    auto makeCard = [&](const QString &title, const QString &borderColor) -> QLabel * {
        auto *card = new QFrame(aiFrame);
        card->setObjectName(QStringLiteral("glassCard"));
        card->setStyleSheet(QStringLiteral(
                                "QFrame { background:#f8fafc; border:1px solid %1; border-radius:10px; }")
                                .arg(borderColor));
        auto *vl = new QVBoxLayout(card);
        vl->setContentsMargins(12, 10, 12, 10);
        auto *t = new QLabel(QStringLiteral("<b>%1</b>").arg(title), card);
        t->setTextFormat(Qt::RichText);
        vl->addWidget(t);
        auto *body = new QLabel(tr("—"), card);
        body->setWordWrap(true);
        body->setTextFormat(Qt::RichText);
        body->setStyleSheet(QStringLiteral("color:#0f172a;font-size:14px;line-height:1.4;"));
        body->setMinimumHeight(72);
        vl->addWidget(body, 1);
        cardsAi->addWidget(card, 1);
        return body;
    };
    m_bonusCardLabel = makeCard(tr("Prime recommandee"), QStringLiteral("#86efac"));
    m_rewardCardLabel = makeCard(tr("Recompense"), QStringLiteral("#93c5fd"));
    m_sanctionCardLabel = makeCard(tr("Sanction"), QStringLiteral("#fca5a5"));
    aiLay->addLayout(cardsAi);

    m_aiAlertsList = new QListWidget(aiFrame);
    m_aiAlertsList->setMaximumHeight(110);
    m_aiAlertsList->setStyleSheet(QStringLiteral(
        "QListWidget { background:#ffffff; border:1px solid #e2e8f0; border-radius:8px; }"
        "QListWidget::item { padding:6px; }"));
    aiLay->addWidget(m_aiAlertsList);

    m_aiAnalysisText = new QTextEdit(aiFrame);
    m_aiAnalysisText->setReadOnly(true);
    m_aiAnalysisText->setPlaceholderText(tr("Analyse IA detaillee…"));
    m_aiAnalysisText->setMinimumHeight(200);
    m_aiAnalysisText->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::MinimumExpanding);
    m_aiAnalysisText->setStyleSheet(QStringLiteral(
        "QTextEdit { background:#ffffff; border:1px solid #e2e8f0; border-radius:8px; "
        "padding:12px 14px; color:#0f172a; font-size:14px; }"));
    aiLay->addWidget(m_aiAnalysisText);

    m_aiHistoryTable = new QTableWidget(0, 3, aiFrame);
    m_aiHistoryTable->setHorizontalHeaderLabels({tr("Date"), tr("Score"), tr("Resume analyse")});
    m_aiHistoryTable->horizontalHeader()->setStretchLastSection(true);
    m_aiHistoryTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_aiHistoryTable->setAlternatingRowColors(true);
    m_aiHistoryTable->setMinimumHeight(120);
    aiLay->addWidget(m_aiHistoryTable);

    bodyLay->addWidget(aiFrame);

    connect(m_analyzeHrBtn, &QPushButton::clicked, this, &PayrollWidget::onAnalyzeHrFactorsClicked);
}

void PayrollWidget::loadEmployees()
{
    m_employeeCombo->blockSignals(true);
    m_employeeCombo->clear();
    m_deptFilterCombo->blockSignals(true);
    const QString keepDept = m_deptFilterCombo->currentData().toString();
    m_deptFilterCombo->clear();
    m_deptFilterCombo->addItem(tr("Tous les départements"), QString());
    QSqlQuery q;
    if (!q.exec(QStringLiteral("SELECT DISTINCT NVL(NULLIF(TRIM(DEPART),''), '(Non défini)') FROM EMPLOYEE ORDER BY 1"))) {
        m_employeeCombo->blockSignals(false);
        m_deptFilterCombo->blockSignals(false);
        return;
    }
    while (q.next())
        m_deptFilterCombo->addItem(q.value(0).toString(), q.value(0).toString());
    for (int i = 0; i < m_deptFilterCombo->count(); ++i) {
        if (m_deptFilterCombo->itemData(i).toString() == keepDept) {
            m_deptFilterCombo->setCurrentIndex(i);
            break;
        }
    }
    m_deptFilterCombo->blockSignals(false);

    const QString dept = m_deptFilterCombo->currentData().toString();
    const QString term = m_searchEdit->text().trimmed();
    QString sql = QStringLiteral(
        "SELECT ID, NOM, NVL(DEPART,'') FROM EMPLOYEE WHERE 1=1");
    if (!dept.isEmpty())
        sql += QStringLiteral(" AND NVL(NULLIF(TRIM(DEPART),''), '(Non défini)') = :dep");
    if (!term.isEmpty())
        sql += QStringLiteral(" AND UPPER(NOM) LIKE UPPER(:like)");
    sql += QStringLiteral(" ORDER BY NOM");
    QSqlQuery q2;
    q2.prepare(sql);
    if (!dept.isEmpty())
        q2.bindValue(QStringLiteral(":dep"), dept);
    if (!term.isEmpty())
        q2.bindValue(QStringLiteral(":like"), QStringLiteral("%") + term + QStringLiteral("%"));
    if (q2.exec()) {
        while (q2.next())
            m_employeeCombo->addItem(q2.value(1).toString(), q2.value(0).toInt());
    }
    m_employeeCombo->blockSignals(false);
    if (m_employeeCombo->count() > 0)
        onEmployeeChanged(m_employeeCombo->currentIndex());
}

void PayrollWidget::onEmployeeChanged(int index)
{
    if (index < 0)
        return;
    const int id = m_employeeCombo->currentData().toInt();
    loadEmployeeCard(id);
    onPeriodChanged();
}

void PayrollWidget::loadEmployeeCard(int employeeId)
{
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "SELECT NOM, NVL(POSTE,''), NVL(DEPART,''), NVL(SALAIRE,0) FROM EMPLOYEE WHERE ID = :id"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    if (!q.exec() || !q.next()) {
        m_nameLabel->setText(tr("—"));
        return;
    }
    const QString nom = q.value(0).toString();
    m_avatarLabel->setPixmap(makeAvatar(nom, 88));
    m_nameLabel->setText(nom);
    m_idLabel->setTextFormat(Qt::RichText);
    m_posteLabel->setTextFormat(Qt::RichText);
    m_deptLabel->setTextFormat(Qt::RichText);
    m_contractLabel->setTextFormat(Qt::RichText);
    m_idLabel->setText(tr("<span style='color:#334155;'><b>ID</b> : %1</span>").arg(employeeId));
    m_posteLabel->setText(tr("<span style='color:#334155;'><b>Poste</b> : %1</span>").arg(q.value(1).toString().toHtmlEscaped()));
    m_deptLabel->setText(tr("<span style='color:#334155;'><b>Département</b> : %1</span>").arg(q.value(2).toString().toHtmlEscaped()));
    m_contractLabel->setText(tr("<span style='color:#334155;'><b>Réf. salaire contrat (base)</b> : %1 TND</span>")
                                   .arg(q.value(3).toDouble(), 0, 'f', 2));
}

double PayrollWidget::loadOvertimeAmountForPeriod(int employeeId, int year, int month) const
{
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "SELECT NVL(SUM(TOTAL_PAYMENT), 0), NVL(SUM(EXTRA_HOURS), 0) "
        "FROM HR_OVERTIME WHERE ID_EMPLOYEE = :e "
        "AND EXTRACT(YEAR FROM WORK_DATE) = :y AND EXTRACT(MONTH FROM WORK_DATE) = :m"));
    q.bindValue(QStringLiteral(":e"), employeeId);
    q.bindValue(QStringLiteral(":y"), year);
    q.bindValue(QStringLiteral(":m"), month);
    if (!q.exec() || !q.next())
        return 0.0;
    double totalPay = q.value(0).toDouble();
    double hours = q.value(1).toDouble();
    if (totalPay <= 0.0 && hours > 0.0)
        totalPay = hours * kDefaultOvertimeHourRate;
    return totalPay;
}

void PayrollWidget::onPeriodChanged()
{
    if (m_employeeCombo->currentIndex() < 0 || !m_tablesOk)
        return;
    const int empId = m_employeeCombo->currentData().toInt();
    const int y = m_yearSpin->value();
    const int m = m_monthSpin->value();
    const double ot = loadOvertimeAmountForPeriod(empId, y, m);
    m_overtimeSpin->blockSignals(true);
    m_overtimeSpin->setValue(ot);
    m_overtimeSpin->blockSignals(false);

    double hours = 0;
    QSqlQuery qh;
    qh.prepare(QStringLiteral(
        "SELECT NVL(SUM(EXTRA_HOURS),0) FROM HR_OVERTIME WHERE ID_EMPLOYEE=:e "
        "AND EXTRACT(YEAR FROM WORK_DATE)=:y AND EXTRACT(MONTH FROM WORK_DATE)=:m"));
    qh.bindValue(QStringLiteral(":e"), empId);
    qh.bindValue(QStringLiteral(":y"), y);
    qh.bindValue(QStringLiteral(":m"), m);
    if (qh.exec() && qh.next())
        hours = qh.value(0).toDouble();
    m_otStatsLabel->setText(tr("<span style='color:#334155;'>HS mois : <b>%1</b> h — Montant chargé : <b>%2</b></span>")
                                .arg(hours, 0, 'f', 1)
                                .arg(money(ot)));

    loadOrCreatePayrollRow(empId, y, m);
    recalcFinalSalary();
    updateHistoryTable();
    rebuildEvolutionChart();
    refreshLocalRhAnalysis();
    m_autoAnalyzeTimer->start();
}

void PayrollWidget::loadOrCreatePayrollRow(int employeeId, int year, int month)
{
    if (!m_tablesOk)
        return;
    m_currentPayrollId = -1;
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "SELECT ID_PAYROLL, BASE_SALARY, BONUS_MANUAL, OVERTIME_AMOUNT, DEDUCTIONS, "
        "ATTENDANCE_BONUS, PERFORMANCE_BONUS, CONTRACT_TYPE, STATUS "
        "FROM HR_PAYROLL WHERE ID_EMPLOYEE = :e AND PERIOD_YEAR = :y AND PERIOD_MONTH = :m"));
    q.bindValue(QStringLiteral(":e"), employeeId);
    q.bindValue(QStringLiteral(":y"), year);
    q.bindValue(QStringLiteral(":m"), month);
    if (!q.exec()) {
        QMessageBox::warning(this, tr("Paie"), q.lastError().text());
        return;
    }
    if (q.next()) {
        m_currentPayrollId = q.value(0).toInt();
        m_baseSpin->setValue(q.value(1).toDouble());
        m_bonusSpin->setValue(q.value(2).toDouble());
        m_overtimeSpin->setValue(q.value(3).toDouble());
        m_deductionSpin->setValue(q.value(4).toDouble());
        m_attendanceBonusSpin->setValue(q.value(5).toDouble());
        m_performanceBonusSpin->setValue(q.value(6).toDouble());
        const QString ct = q.value(7).toString();
        int idx = m_contractCombo->findText(ct);
        if (idx >= 0)
            m_contractCombo->setCurrentIndex(idx);
        return;
    }

    double base = 0;
    QSqlQuery e;
    e.prepare(QStringLiteral("SELECT NVL(SALAIRE,0) FROM EMPLOYEE WHERE ID=:id"));
    e.bindValue(QStringLiteral(":id"), employeeId);
    if (e.exec() && e.next())
        base = e.value(0).toDouble();
    m_baseSpin->setValue(base);
    m_bonusSpin->setValue(0);
    m_deductionSpin->setValue(0);
    m_attendanceBonusSpin->setValue(0);
    m_performanceBonusSpin->setValue(0);
    m_contractCombo->setCurrentIndex(0);
    const double ot = loadOvertimeAmountForPeriod(employeeId, year, month);
    m_overtimeSpin->setValue(ot);
}

void PayrollWidget::onComponentChanged()
{
    recalcFinalSalary();
}

void PayrollWidget::recalcFinalSalary()
{
    const double net = m_baseSpin->value() + m_bonusSpin->value() + m_overtimeSpin->value()
        + m_attendanceBonusSpin->value() + m_performanceBonusSpin->value() - m_deductionSpin->value();
    m_finalSalaryLabel->setText(money(net));
    m_costIndicatorLabel->setText(
        tr("<span style='color:#334155;'>Masse salariale indicative (mois courant, employé) : <b>%1</b><br>"
           "Formule : Base + Bonus + HS + Primes assiduité & performance − Retenues</span>")
            .arg(money(net)));
}

void PayrollWidget::updateHistoryTable()
{
    m_historyTable->setRowCount(0);
    if (!m_tablesOk || m_employeeCombo->currentIndex() < 0)
        return;
    const int empId = m_employeeCombo->currentData().toInt();
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "SELECT PERIOD_YEAR, PERIOD_MONTH, BASE_SALARY, BONUS_MANUAL, OVERTIME_AMOUNT, DEDUCTIONS, "
        "ATTENDANCE_BONUS + PERFORMANCE_BONUS, FINAL_SALARY "
        "FROM HR_PAYROLL WHERE ID_EMPLOYEE = :e ORDER BY PERIOD_YEAR DESC, PERIOD_MONTH DESC"));
    q.bindValue(QStringLiteral(":e"), empId);
    if (!q.exec())
        return;
    int row = 0;
    const QColor cellFg(QStringLiteral("#0f172a"));
    while (q.next()) {
        m_historyTable->insertRow(row);
        auto *yIt = new QTableWidgetItem(QString::number(q.value(0).toInt()));
        yIt->setForeground(QBrush(cellFg));
        m_historyTable->setItem(row, 0, yIt);
        auto *mIt = new QTableWidgetItem(QString::number(q.value(1).toInt()));
        mIt->setForeground(QBrush(cellFg));
        m_historyTable->setItem(row, 1, mIt);
        for (int c = 2; c < 8; ++c) {
            auto *it = new QTableWidgetItem(QLocale::system().toString(q.value(c).toDouble(), 'f', 2));
            it->setForeground(QBrush(cellFg));
            m_historyTable->setItem(row, c, it);
        }
        ++row;
        if (row >= 36)
            break;
    }
    if (row == 0) {
        m_historyTable->insertRow(0);
        auto *msg = new QTableWidgetItem(
            tr("Aucune ligne enregistrée pour cet employé — utilisez « Enregistrer la paie » pour créer l'historique."));
        msg->setForeground(QBrush(QColor(QStringLiteral("#64748b"))));
        msg->setFlags(Qt::ItemIsEnabled);
        m_historyTable->setItem(0, 0, msg);
        m_historyTable->setSpan(0, 0, 1, 8);
    }
}

void PayrollWidget::rebuildEvolutionChart()
{
    m_chart->removeAllSeries();
    QList<QAbstractAxis *> axes = m_chart->axes();
    for (QAbstractAxis *a : axes)
        m_chart->removeAxis(a);

    if (!m_tablesOk || m_employeeCombo->currentIndex() < 0)
        return;
    const int empId = m_employeeCombo->currentData().toInt();
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "SELECT PERIOD_YEAR, PERIOD_MONTH, NVL(FINAL_SALARY,0) "
        "FROM HR_PAYROLL WHERE ID_EMPLOYEE = :e ORDER BY PERIOD_YEAR ASC, PERIOD_MONTH ASC"));
    q.bindValue(QStringLiteral(":e"), empId);
    auto *series = new QLineSeries();
    series->setColor(QColor(QStringLiteral("#2563eb")));
    series->setPointsVisible(true);
    double minX = 0;
    double maxX = 0;
    double minY = 0;
    double maxY = 0;
    bool any = false;
    if (q.exec()) {
        while (q.next()) {
            const int y = q.value(0).toInt();
            const int mo = q.value(1).toInt();
            const double v = q.value(2).toDouble();
            const double x = y * 12.0 + mo;
            series->append(x, v);
            if (!any) {
                minX = maxX = x;
                minY = maxY = v;
                any = true;
            } else {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
                minY = std::min(minY, v);
                maxY = std::max(maxY, v);
            }
        }
    }
    m_chart->addSeries(series);
    auto *axX = new QValueAxis();
    axX->setTitleText(tr("Mois (échelle interne année×12 + mois)"));
    axX->setLabelFormat("%.0f");
    axX->setTitleBrush(QBrush(QColor(QStringLiteral("#64748b"))));
    axX->setLabelsBrush(QBrush(QColor(QStringLiteral("#64748b"))));
    auto *axY = new QValueAxis();
    axY->setLabelFormat("%.0f");
    axY->setTitleText(tr("Net (TND)"));
    axY->setTitleBrush(QBrush(QColor(QStringLiteral("#64748b"))));
    axY->setLabelsBrush(QBrush(QColor(QStringLiteral("#64748b"))));
    m_chart->addAxis(axX, Qt::AlignBottom);
    m_chart->addAxis(axY, Qt::AlignLeft);
    series->attachAxis(axX);
    series->attachAxis(axY);
    if (!any) {
        const QDate d = QDate::currentDate();
        const double cx = d.year() * 12.0 + d.month();
        axX->setRange(cx - 2, cx + 2);
        axY->setRange(0, qMax(500.0, m_baseSpin->value() * 1.2));
        m_chart->setTitle(tr("Évolution du net enregistré — %1").arg(tr("aucune donnée en base")));
    } else {
        m_chart->setTitle(tr("Évolution du net enregistré"));
        const double padX = (maxX - minX < 1e-6) ? 2.0 : (maxX - minX) * 0.15 + 0.5;
        axX->setRange(minX - padX, maxX + padX);
        const double spanY = maxY - minY;
        if (spanY < 1e-6)
            axY->setRange(0, qMax(100.0, maxY * 1.15));
        else
            axY->setRange(qMax(0.0, minY - spanY * 0.1), maxY + spanY * 0.15);
    }
    m_chart->setMargins({12, 8, 12, 8});
    QFont tf = m_chart->titleFont();
    if (tf.pointSizeF() <= 0.0)
        tf.setPointSize(11);
    else
        tf.setPointSizeF(qMax(10.0, tf.pointSizeF() - 1.0));
    tf.setBold(true);
    m_chart->setTitleFont(tf);
}

void PayrollWidget::onSaveClicked()
{
    if (!m_tablesOk || m_employeeCombo->currentIndex() < 0)
        return;
    const int empId = m_employeeCombo->currentData().toInt();
    const int y = m_yearSpin->value();
    const int m = m_monthSpin->value();
    const double net = m_baseSpin->value() + m_bonusSpin->value() + m_overtimeSpin->value()
        + m_attendanceBonusSpin->value() + m_performanceBonusSpin->value() - m_deductionSpin->value();

    QSqlQuery chk;
    chk.prepare(QStringLiteral(
        "SELECT ID_PAYROLL FROM HR_PAYROLL WHERE ID_EMPLOYEE=:e AND PERIOD_YEAR=:y AND PERIOD_MONTH=:m"));
    chk.bindValue(QStringLiteral(":e"), empId);
    chk.bindValue(QStringLiteral(":y"), y);
    chk.bindValue(QStringLiteral(":m"), m);
    int pid = -1;
    if (chk.exec() && chk.next())
        pid = chk.value(0).toInt();

    QSqlQuery q;
    if (pid > 0) {
        q.prepare(QStringLiteral(
            "UPDATE HR_PAYROLL SET CONTRACT_TYPE=:ct, BASE_SALARY=:b, BONUS_MANUAL=:bo, OVERTIME_AMOUNT=:ot, "
            "DEDUCTIONS=:de, ATTENDANCE_BONUS=:ab, PERFORMANCE_BONUS=:pb, FINAL_SALARY=:fn, STATUS='FINAL', "
            "UPDATED_AT=:u, NOTES=:n WHERE ID_PAYROLL=:id"));
        q.bindValue(QStringLiteral(":id"), pid);
        q.bindValue(QStringLiteral(":u"), QDateTime::currentDateTime());
    } else {
        q.prepare(QStringLiteral(
            "INSERT INTO HR_PAYROLL (ID_EMPLOYEE, PERIOD_YEAR, PERIOD_MONTH, CONTRACT_TYPE, BASE_SALARY, "
            "BONUS_MANUAL, OVERTIME_AMOUNT, DEDUCTIONS, ATTENDANCE_BONUS, PERFORMANCE_BONUS, FINAL_SALARY, STATUS, NOTES) "
            "VALUES (:e,:y,:m,:ct,:b,:bo,:ot,:de,:ab,:pb,:fn,'FINAL',:n)"));
        q.bindValue(QStringLiteral(":e"), empId);
        q.bindValue(QStringLiteral(":y"), y);
        q.bindValue(QStringLiteral(":m"), m);
    }
    q.bindValue(QStringLiteral(":ct"), m_contractCombo->currentText());
    q.bindValue(QStringLiteral(":b"), m_baseSpin->value());
    q.bindValue(QStringLiteral(":bo"), m_bonusSpin->value());
    q.bindValue(QStringLiteral(":ot"), m_overtimeSpin->value());
    q.bindValue(QStringLiteral(":de"), m_deductionSpin->value());
    q.bindValue(QStringLiteral(":ab"), m_attendanceBonusSpin->value());
    q.bindValue(QStringLiteral(":pb"), m_performanceBonusSpin->value());
    q.bindValue(QStringLiteral(":fn"), net);
    q.bindValue(QStringLiteral(":n"), QString());
    if (!q.exec()) {
        QMessageBox::warning(this, tr("Paie"), q.lastError().text());
        return;
    }
    showToast(tr("Paie enregistrée pour %1/%2.").arg(m).arg(y), false);
    emit payrollDataChanged();
    loadOrCreatePayrollRow(empId, y, m);
    updateHistoryTable();
    rebuildEvolutionChart();
}

void PayrollWidget::showToast(const QString &text, bool error)
{
    QMessageBox::information(this, error ? tr("Attention") : tr("Paie"), text);
}

void PayrollWidget::onExportPdfClicked()
{
    if (m_employeeCombo->currentIndex() < 0)
        return;
    const QString path = QFileDialog::getSaveFileName(this, tr("Bulletin PDF"), QStringLiteral("bulletin_paie.pdf"),
                                                      tr("PDF (*.pdf)"));
    if (path.isEmpty())
        return;
    QTextDocument doc;
    const QString html = QStringLiteral(
                            "<h2>Bulletin de paie</h2><p><b>%1</b><br>ID %2 — %3/%4</p>"
                            "<table width='100%' border='1' cellspacing='0' cellpadding='6'>"
                            "<tr><td>Base</td><td align='right'>%5</td></tr>"
                            "<tr><td>Bonus</td><td align='right'>%6</td></tr>"
                            "<tr><td>Heures sup.</td><td align='right'>%7</td></tr>"
                            "<tr><td>Retenues</td><td align='right'>%8</td></tr>"
                            "<tr><td>Prime assiduité</td><td align='right'>%9</td></tr>"
                            "<tr><td>Prime performance</td><td align='right'>%10</td></tr>"
                            "<tr><td><b>Net</b></td><td align='right'><b>%11</b></td></tr></table>")
                            .arg(m_employeeCombo->currentText())
                            .arg(m_employeeCombo->currentData().toInt())
                            .arg(m_monthSpin->value())
                            .arg(m_yearSpin->value())
                            .arg(m_baseSpin->value())
                            .arg(m_bonusSpin->value())
                            .arg(m_overtimeSpin->value())
                            .arg(m_deductionSpin->value())
                            .arg(m_attendanceBonusSpin->value())
                            .arg(m_performanceBonusSpin->value())
                            .arg(m_baseSpin->value() + m_bonusSpin->value() + m_overtimeSpin->value()
                                 + m_attendanceBonusSpin->value() + m_performanceBonusSpin->value()
                                 - m_deductionSpin->value());
    doc.setHtml(html);
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(path);
    doc.print(&printer);
    showToast(tr("PDF exporté : %1").arg(path), false);
}

void PayrollWidget::onExportCsvClicked()
{
    if (m_employeeCombo->currentIndex() < 0)
        return;
    const QString path = QFileDialog::getSaveFileName(this, tr("Export Excel (CSV)"), QStringLiteral("paie.csv"),
                                                      tr("CSV (*.csv)"));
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
    ts << "year;month;base;bonus;overtime;deductions;attendance;performance;net\n";
    const int empId = m_employeeCombo->currentData().toInt();
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "SELECT PERIOD_YEAR, PERIOD_MONTH, BASE_SALARY, BONUS_MANUAL, OVERTIME_AMOUNT, DEDUCTIONS, "
        "ATTENDANCE_BONUS, PERFORMANCE_BONUS, FINAL_SALARY FROM HR_PAYROLL WHERE ID_EMPLOYEE=:e ORDER BY 1 DESC,2 DESC"));
    q.bindValue(QStringLiteral(":e"), empId);
    if (q.exec()) {
        while (q.next()) {
            ts << q.value(0).toInt() << ';' << q.value(1).toInt() << ';' << q.value(2).toDouble() << ';'
               << q.value(3).toDouble() << ';' << q.value(4).toDouble() << ';' << q.value(5).toDouble() << ';'
               << q.value(6).toDouble() << ';' << q.value(7).toDouble() << ';' << q.value(8).toDouble() << '\n';
        }
    }
    showToast(tr("CSV exporté : %1").arg(path), false);
}

void PayrollWidget::onPrintClicked()
{
    onExportPdfClicked(); // reuse: user can print from PDF viewer — or QPrintDialog
    QMessageBox::information(this, tr("Impression"),
                             tr("Utilisez « PDF bulletin » puis imprimez depuis votre lecteur PDF, "
                                "ou ouvrez l'aperçu système."));
}

void PayrollWidget::onRefreshHistoryClicked()
{
    updateHistoryTable();
    refreshAiHistoryTable();
}

void PayrollWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (!m_firstShowDone) {
        m_firstShowDone = true;
        refreshLocalRhAnalysis();
        if (m_payrollAiClient->hasApiKey() && m_employeeCombo->currentIndex() >= 0)
            m_autoAnalyzeTimer->start();
    }
}

void PayrollWidget::onAnalyzeHrFactorsClicked()
{
    m_manualAiRun = true;
    refreshLocalRhAnalysis();
    runFullAiAnalysis();
}

void PayrollWidget::refreshLocalRhAnalysis()
{
    if (m_employeeCombo->currentIndex() < 0)
        return;

    const int empId = m_employeeCombo->currentData().toInt();
    const int y = m_yearSpin->value();
    const int m = m_monthSpin->value();
    QSqlDatabase db = QSqlDatabase::database();
    m_lastSnapshot = PayrollAiAnalyzer::buildSnapshot(db, empId, y, m);
    m_aiContextJson = PayrollAiAnalyzer::buildContextJson(m_lastSnapshot);
    updateRhScoreUi(m_lastSnapshot);
    refreshAiHistoryTable();

    m_aiAlertsList->clear();
    if (m_lastSnapshot.rhScore >= 71) {
        pushAiAlert(QStringLiteral("🏆"),
                    tr("Profil performant — prime ou recompense envisageable."),
                    QStringLiteral("#166534"));
    }
    if (m_lastSnapshot.rhScore <= 40) {
        pushAiAlert(QStringLiteral("⚠"),
                    tr("Employe a faible performance detecte (score <= 40)."),
                    QStringLiteral("#991b1b"));
    }
    if (m_lastSnapshot.absentDays >= 2 || m_lastSnapshot.lateEvents >= 3
        || m_lastSnapshot.sanctionsInPeriod > 0) {
        pushAiAlert(QStringLiteral("⚠"),
                    tr("Risque disciplinaire : absences, retards ou sanctions sur la periode."),
                    QStringLiteral("#b45309"));
    }
}

void PayrollWidget::updateRhScoreUi(const PayrollHrSnapshot &snapshot)
{
    m_rhScoreBar->setValue(snapshot.rhScore);
    QString chunk = QStringLiteral("#16a34a");
    if (snapshot.rhScore <= 40)
        chunk = QStringLiteral("#dc2626");
    else if (snapshot.rhScore <= 70)
        chunk = QStringLiteral("#ca8a04");
    m_rhScoreBar->setStyleSheet(QStringLiteral(
        "QProgressBar { border: 1px solid #e2e8f0; border-radius: 8px; text-align: center; "
        "font-weight: 700; color: #0f172a; background: #f1f5f9; }"
        "QProgressBar::chunk { background: %1; border-radius: 7px; }")
                                    .arg(chunk));
    m_rhBadgeLabel->setText(PayrollAiAnalyzer::scoreBadgeHtml(snapshot.rhScore));
    m_rhFactorsLabel->setText(
        tr("<b>Facteurs RH</b> — Ponctualite %1% · Productivite %2% · Discipline %3% · Performance %4%<br>%5")
            .arg(snapshot.punctualityScore, 0, 'f', 0)
            .arg(snapshot.productivityScore, 0, 'f', 0)
            .arg(snapshot.disciplineScore, 0, 'f', 0)
            .arg(snapshot.performanceScore, 0, 'f', 0)
            .arg(snapshot.factorsSummary.toHtmlEscaped()));
}

void PayrollWidget::runFullAiAnalysis()
{
    if (m_aiBusy || m_employeeCombo->currentIndex() < 0)
        return;
    if (!m_payrollAiClient->hasApiKey()) {
        if (m_aiApiBanner)
            m_aiApiBanner->setVisible(true);
        return;
    }

    refreshLocalRhAnalysis();
    m_aiBusy = true;
    m_aiPipelineStep = 0;
    m_lastBonusAiText.clear();
    m_lastSanctionAiText.clear();
    m_lastRewardAiText.clear();
    m_analyzeHrBtn->setEnabled(false);
    m_analyzeHrBtn->setText(tr("Analyse IA en cours…"));
    m_bonusCardLabel->setText(tr("<i>Analyse en cours…</i>"));
    m_rewardCardLabel->setText(tr("<i>Analyse en cours…</i>"));
    m_sanctionCardLabel->setText(tr("<i>Analyse en cours…</i>"));
    dispatchNextAiPrompt();
}

void PayrollWidget::dispatchNextAiPrompt()
{
    const QString ctx = m_aiContextJson;
    if (m_aiPipelineStep == 0) {
        m_payrollAiClient->sendCustomPrompt(
            QStringLiteral("You are an expert HR payroll analyst. Reply in French, concise and professional."),
            QStringLiteral(
                "Analyze this employee payroll and HR performance data and suggest professional bonuses "
                "and salary rewards. Include: suggested amount in TND, merit level, reason, HR comment.\n\n")
                + ctx,
            480);
    } else if (m_aiPipelineStep == 1) {
        m_payrollAiClient->sendCustomPrompt(
            QStringLiteral("You are an expert HR disciplinary officer. Reply in French, concise."),
            QStringLiteral(
                "Analyze this employee behavior and payroll data and suggest appropriate HR sanctions. "
                "Include sanction type, reason, severity.\n\n")
                + ctx,
            420);
    } else if (m_aiPipelineStep == 2) {
        m_payrollAiClient->sendCustomPrompt(
            QStringLiteral("You are an expert HR rewards manager. Reply in French, concise."),
            QStringLiteral(
                "Suggest non-monetary or special rewards (employee of the month, certificate, promotion) "
                "based on performance data.\n\n")
                + ctx,
            420);
    } else {
        finishAiPipeline();
    }
}

void PayrollWidget::onAiResponseReady(const QString &answer)
{
    QSqlDatabase db = QSqlDatabase::database();
    const int empId = m_employeeCombo->currentData().toInt();

    if (m_aiPipelineStep == 0) {
        m_lastBonusAiText = answer;
        const double bonus = parseBonusAmount(answer);
        const QString summary = firstLineSummary(answer);
        m_bonusCardLabel->setText(
            tr("<b>%1 DT</b><br>%2").arg(bonus > 0 ? QString::number(bonus, 'f', 0) : QStringLiteral("—")).arg(summary.toHtmlEscaped()));
        PayrollAiDatabase::saveBonusSuggestion(db, empId, bonus, summary, answer, nullptr);
        if (bonus > 0) {
            pushAiAlert(QStringLiteral("🏆"),
                        tr("Prime recommandee : %1 DT — %2").arg(bonus, 0, 'f', 0).arg(summary),
                        QStringLiteral("#166534"));
            applySuggestedBonusToForm(bonus);
        }
        ++m_aiPipelineStep;
        dispatchNextAiPrompt();
        return;
    }
    if (m_aiPipelineStep == 1) {
        m_lastSanctionAiText = answer;
        const QString summary = firstLineSummary(answer);
        m_sanctionCardLabel->setText(
            QStringLiteral("<span style='font-size:14px;'>%1</span>").arg(answer.toHtmlEscaped()));
        PayrollAiDatabase::saveSanctionSuggestion(db, empId, tr("Sanction IA"), summary, answer, nullptr);
        if (m_lastSnapshot.rhScore <= 70 || m_lastSnapshot.absentDays > 0 || m_lastSnapshot.lateEvents > 2) {
            pushAiAlert(QStringLiteral("⚠"),
                        tr("Sanction recommandee : %1").arg(summary),
                        QStringLiteral("#b45309"));
        }
        ++m_aiPipelineStep;
        dispatchNextAiPrompt();
        return;
    }
    if (m_aiPipelineStep == 2) {
        m_lastRewardAiText = answer;
        const QString summary = firstLineSummary(answer);
        m_rewardCardLabel->setText(
            QStringLiteral("<span style='font-size:14px;'>%1</span>").arg(answer.toHtmlEscaped()));
        PayrollAiDatabase::saveRewardSuggestion(db, empId, tr("Recompense IA"), summary, 0.0, answer, nullptr);
        if (m_lastSnapshot.rhScore >= 65) {
            pushAiAlert(QStringLiteral("🏆"),
                        tr("Recompense recommandee : %1").arg(summary),
                        QStringLiteral("#1d4ed8"));
        }
        ++m_aiPipelineStep;
        dispatchNextAiPrompt();
        return;
    }
    finishAiPipeline();
}

void PayrollWidget::onAiRequestFailed(const QString &errorMessage)
{
    m_aiAnalysisText->append(tr("<span style='color:#dc2626;'>Erreur IA : %1</span>").arg(errorMessage.toHtmlEscaped()));
    finishAiPipeline();
}

void PayrollWidget::finishAiPipeline()
{
    m_aiBusy = false;
    m_aiPipelineStep = 0;
    m_analyzeHrBtn->setEnabled(true);
    m_analyzeHrBtn->setText(tr("Analyser les facteurs RH"));

    const QString combined = QStringLiteral("<b>Analyse IA paie</b><br><br>"
                                            "<b>Primes :</b><br>%1<br><br>"
                                            "<b>Sanctions :</b><br>%2<br><br>"
                                            "<b>Recompenses :</b><br>%3")
                                 .arg(m_lastBonusAiText.toHtmlEscaped(),
                                      m_lastSanctionAiText.toHtmlEscaped(),
                                      m_lastRewardAiText.toHtmlEscaped());
    m_aiAnalysisText->setHtml(combined);

    QSqlDatabase db = QSqlDatabase::database();
    PayrollAiDatabase::saveAnalysis(db,
                                    m_employeeCombo->currentData().toInt(),
                                    m_lastSnapshot.rhScore,
                                    m_aiAnalysisText->toPlainText(),
                                    nullptr);
    refreshAiHistoryTable();

    if (m_manualAiRun) {
        m_manualAiRun = false;
        const double bonus = parseBonusAmount(m_lastBonusAiText);
        if (m_lastSnapshot.rhScore <= 40) {
            QMessageBox::warning(this,
                                 tr("Alerte RH"),
                                 tr("Employe a faible performance detecte (score %1/100).")
                                     .arg(m_lastSnapshot.rhScore));
        } else if (bonus > 0) {
            QMessageBox::information(this,
                                   tr("Prime recommandee"),
                                   tr("Prime recommandee : %1 DT pour performance mensuelle.")
                                       .arg(bonus, 0, 'f', 0));
        }
    }
}

void PayrollWidget::refreshAiHistoryTable()
{
    m_aiHistoryTable->setRowCount(0);
    if (m_employeeCombo->currentIndex() < 0)
        return;

    const QList<PayrollAiHistoryRow> rows =
        PayrollAiDatabase::loadAnalysisHistory(QSqlDatabase::database(),
                                               m_employeeCombo->currentData().toInt(),
                                               8);
    int r = 0;
    for (const PayrollAiHistoryRow &row : rows) {
        m_aiHistoryTable->insertRow(r);
        m_aiHistoryTable->setItem(r, 0, new QTableWidgetItem(row.createdAt.toString(QStringLiteral("dd/MM/yyyy hh:mm"))));
        m_aiHistoryTable->setItem(r, 1, new QTableWidgetItem(QString::number(row.performanceScore)));
        const QString brief = row.aiAnalysis.left(120) + (row.aiAnalysis.size() > 120 ? QStringLiteral("…") : QString());
        m_aiHistoryTable->setItem(r, 2, new QTableWidgetItem(brief));
        ++r;
    }
}

void PayrollWidget::pushAiAlert(const QString &icon, const QString &text, const QString &colorHex)
{
    auto *item = new QListWidgetItem(QStringLiteral("%1  %2").arg(icon, text));
    item->setForeground(QBrush(QColor(colorHex)));
    m_aiAlertsList->addItem(item);
}

void PayrollWidget::applySuggestedBonusToForm(double amount)
{
    if (amount <= 0)
        return;
    const double cur = m_performanceBonusSpin->value();
    if (cur < amount * 0.5) {
        m_performanceBonusSpin->setValue(amount);
        recalcFinalSalary();
    }
}

double PayrollWidget::parseBonusAmount(const QString &text) const
{
    static const QRegularExpression re(QStringLiteral("(\\d{2,5})(?:[\\.,]\\d{1,2})?\\s*(?:DT|TND)"),
                                     QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = re.match(text);
    if (m.hasMatch())
        return m.captured(1).toDouble();
    static const QRegularExpression re2(QStringLiteral("bonus[^\\d]*(\\d{2,5})"),
                                       QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m2 = re2.match(text);
    if (m2.hasMatch())
        return m2.captured(1).toDouble();
    if (m_lastSnapshot.rhScore >= 85)
        return 950.0;
    if (m_lastSnapshot.rhScore >= 71)
        return 450.0;
    return 0.0;
}

QString PayrollWidget::firstLineSummary(const QString &text, int maxLen)
{
    QString line = text.split(QLatin1Char('\n')).value(0).trimmed();
    if (line.size() > maxLen)
        line = line.left(maxLen) + QStringLiteral("…");
    return line;
}
