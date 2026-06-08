#include "stockpredictiondialog.h"
#include "ai_predictor.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QFrame>
#include <QProgressBar>
#include <QDateEdit>
#include <QMessageBox>
#include <QScrollArea>
#include <QSqlQuery>
#include <QSqlError>
#include <QDate>
#include <QLocale>
#include <QFont>
#include <QtMath>

// ─────────────────────────────────────────────────────────────────────────────
//  Helpers de style
// ─────────────────────────────────────────────────────────────────────────────
QString StockPredictionDialog::cardStyle(const QString &borderColor)
{
    return QStringLiteral(
               "QFrame {"
               "  background:#ffffff;"
               "  border:1px solid #e5e7eb;"
               "  border-left: 5px solid %1;"
               "  border-radius:10px;"
               "}").arg(borderColor);
}

QString StockPredictionDialog::btnStyle(const QString &bg, const QString &hover)
{
    return QStringLiteral(
               "QPushButton {"
               "  background:%1; color:#fff;"
               "  border:none; border-radius:8px;"
               "  padding:10px 20px;"
               "  font-weight:600; font-size:13px;"
               "  font-family:'Poppins','Segoe UI',Arial,sans-serif;"
               "}"
               "QPushButton:hover { background:%2; }"
               "QPushButton:pressed { background:%2; opacity:0.8; }"
               "QPushButton:disabled { background:#9ca3af; }").arg(bg, hover);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Constructeur
// ─────────────────────────────────────────────────────────────────────────────
StockPredictionDialog::StockPredictionDialog(int     idStock,
                                             const QString &typeStock,
                                             const QString &regionStock,
                                             double  stockActuel,
                                             QWidget *parent)
    : QDialog(parent)
    , m_idStock(idStock)
    , m_stockActuel(stockActuel)
    , m_typeStock(typeStock)
    , m_regionStock(regionStock)
{
    m_predictor = new AIPredictor(this);
    setWindowTitle(tr("📦 Stock %1 — Achats & Prédiction IA").arg(typeStock));
    setMinimumSize(900, 620);
    setStyleSheet(QStringLiteral(
        "QDialog { background:#f0fdf4; }"
        "QLabel  { color:#1f2937; font-family:'Poppins','Segoe UI',Arial,sans-serif; }"));
    buildUi();
    loadAchats();
}

// ─────────────────────────────────────────────────────────────────────────────
//  buildUi – construction de l'interface
// ─────────────────────────────────────────────────────────────────────────────
void StockPredictionDialog::buildUi()
{
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(16);

    // ═══════════════════════════════════════════════════════
    //  Panneau GAUCHE — informations stock + achats
    // ═══════════════════════════════════════════════════════
    auto *leftFrame = new QFrame(this);
    leftFrame->setStyleSheet(cardStyle(QStringLiteral("#2e7d32")));
    auto *leftLayout = new QVBoxLayout(leftFrame);
    leftLayout->setContentsMargins(16, 16, 16, 16);
    leftLayout->setSpacing(12);

    // Titre panneau gauche
    auto *titleLeft = new QLabel(tr("📋 Informations & Achats"), leftFrame);
    titleLeft->setStyleSheet(QStringLiteral(
        "QLabel { color:#166534; font-size:16px; font-weight:700; border:none; }"));

    // Infos stock (carte résumé)
    auto *infoCard = new QFrame(leftFrame);
    infoCard->setStyleSheet(QStringLiteral(
        "QFrame { background:#dcfce7; border:1px solid #bbf7d0;"
        "         border-radius:8px; }"));
    auto *infoGrid = new QGridLayout(infoCard);
    infoGrid->setContentsMargins(12, 10, 12, 10);
    infoGrid->setSpacing(8);

    auto makeInfoLabel = [](const QString &text, bool bold = false) {
        auto *l = new QLabel(text);
        l->setStyleSheet(QStringLiteral(
                             "QLabel { color:#15803d; font-size:13px; font-weight:%1; border:none; }")
                             .arg(bold ? 700 : 400));
        return l;
    };
    infoGrid->addWidget(makeInfoLabel(tr("Type :"), true),           0, 0);
    infoGrid->addWidget(makeInfoLabel(m_typeStock),                   0, 1);
    infoGrid->addWidget(makeInfoLabel(tr("Région :"), true),          1, 0);
    infoGrid->addWidget(makeInfoLabel(m_regionStock),                 1, 1);
    infoGrid->addWidget(makeInfoLabel(tr("Stock actuel :"), true),    2, 0);
    infoGrid->addWidget(makeInfoLabel(
                            QLocale::system().toString(m_stockActuel, 'f', 2) + tr(" unités")), 2, 1);

    // ── Saisie d'un nouvel achat ──────────────────────────
    auto *addCard = new QFrame(leftFrame);
    addCard->setStyleSheet(QStringLiteral(
        "QFrame { background:#ffffff; border:1px solid #d1fae5;"
        "         border-radius:8px; }"));
    auto *addLayout = new QVBoxLayout(addCard);
    addLayout->setContentsMargins(12, 12, 12, 12);
    addLayout->setSpacing(8);

    auto *addTitle = new QLabel(tr("➕ Ajouter un achat"), addCard);
    addTitle->setStyleSheet(QStringLiteral(
        "QLabel { color:#166534; font-size:14px; font-weight:700; border:none; }"));

    // Date achat
    m_dateEdit = new QDateEdit(QDate::currentDate(), addCard);
    m_dateEdit->setCalendarPopup(true);
    m_dateEdit->setDisplayFormat(QStringLiteral("dd/MM/yyyy"));
    m_dateEdit->setStyleSheet(QStringLiteral(
        "QDateEdit { background:#f9fafb; border:1px solid #d1d5db;"
        "            border-radius:6px; padding:6px 10px; font-size:13px; color:#374151; }"
        "QDateEdit:focus { border-color:#2e7d32; }"));

    // Quantité
    auto *qteRow = new QHBoxLayout();
    auto *qteLbl = new QLabel(tr("Quantité achetée :"), addCard);
    qteLbl->setStyleSheet(QStringLiteral("QLabel { font-size:13px; color:#374151; border:none; }"));
    m_qteSpinBox = new QDoubleSpinBox(addCard);
    m_qteSpinBox->setRange(0.01, 1e9);
    m_qteSpinBox->setDecimals(2);
    m_qteSpinBox->setSingleStep(10.0);
    m_qteSpinBox->setValue(100.0);
    m_qteSpinBox->setMinimumHeight(38);
    m_qteSpinBox->setStyleSheet(QStringLiteral(
        "QDoubleSpinBox { background:#f9fafb; border:1px solid #d1d5db;"
        "                 border-radius:6px; padding:6px 10px; font-size:13px; color:#374151; }"
        "QDoubleSpinBox:focus { border-color:#2e7d32; }"));
    qteRow->addWidget(qteLbl);
    qteRow->addWidget(m_qteSpinBox, 1);

    m_ajouterBtn = new QPushButton(tr("💾 Enregistrer l'achat"), addCard);
    m_ajouterBtn->setMinimumHeight(42);
    m_ajouterBtn->setStyleSheet(btnStyle(
        QStringLiteral("#16a34a"), QStringLiteral("#15803d")));

    addLayout->addWidget(addTitle);
    addLayout->addWidget(new QLabel(tr("Date de l'achat :"), addCard));
    addLayout->addWidget(m_dateEdit);
    addLayout->addLayout(qteRow);
    addLayout->addWidget(m_ajouterBtn);

    // ── Tableau des achats ────────────────────────────────
    auto *achatsTitle = new QLabel(tr("📊 Historique des achats"), leftFrame);
    achatsTitle->setStyleSheet(QStringLiteral(
        "QLabel { color:#166534; font-size:14px; font-weight:700; border:none; }"));

    m_achatsTable = new QTableWidget(0, 3, leftFrame);
    m_achatsTable->setHorizontalHeaderLabels({tr("Date"), tr("Quantité"), tr("Action")});
    m_achatsTable->horizontalHeader()->setStretchLastSection(true);
    m_achatsTable->verticalHeader()->setVisible(false);
    m_achatsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_achatsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_achatsTable->setShowGrid(false);
    m_achatsTable->setAlternatingRowColors(true);
    m_achatsTable->setStyleSheet(QStringLiteral(
        "QTableWidget { background:#ffffff; border:1px solid #d1fae5;"
        "               border-radius:8px; color:#1f2937; font-size:13px; }"
        "QHeaderView::section { background:#f0fdf4; color:#166534;"
        "  border:none; border-bottom:2px solid #86efac; padding:8px; font-weight:600; }"
        "QTableWidget::item { padding:8px; border-bottom:1px solid #f0fdf4; }"
        "QTableWidget::item:selected { background:#dcfce7; color:#166534; }"
        "QTableWidget::item:alternate { background:#f0fdf4; }"));

    // ── Bouton Prédiction ─────────────────────────────────
    m_predictBtn = new QPushButton(tr("🤖 Lancer la Prédiction IA"), leftFrame);
    m_predictBtn->setMinimumHeight(48);
    m_predictBtn->setStyleSheet(btnStyle(
        QStringLiteral("#1d4ed8"), QStringLiteral("#1e40af")));
    m_predictBtn->setFont([] {
        QFont f; f.setPointSize(13); f.setWeight(QFont::DemiBold); return f;
    }());

    leftLayout->addWidget(titleLeft);
    leftLayout->addWidget(infoCard);
    leftLayout->addWidget(addCard);
    leftLayout->addWidget(achatsTitle);
    leftLayout->addWidget(m_achatsTable, 1);
    leftLayout->addWidget(m_predictBtn);

    // ═══════════════════════════════════════════════════════
    //  Panneau DROIT — résultat de la prédiction
    // ═══════════════════════════════════════════════════════
    m_resultFrame = new QFrame(this);
    m_resultFrame->setStyleSheet(cardStyle(QStringLiteral("#1d4ed8")));
    auto *rightLayout = new QVBoxLayout(m_resultFrame);
    rightLayout->setContentsMargins(20, 20, 20, 20);
    rightLayout->setSpacing(16);

    auto *titleRight = new QLabel(tr("🔮 Résultat de la Prédiction IA"), m_resultFrame);
    titleRight->setStyleSheet(QStringLiteral(
        "QLabel { color:#1e3a8a; font-size:16px; font-weight:700; border:none; }"));

    // Placeholder avant prédiction
    auto *placeholder = new QLabel(
        tr("Cliquez sur « Lancer la Prédiction IA »\n"
           "pour obtenir une analyse de votre stock\n"
           "basée sur l'historique des achats."),
        m_resultFrame);
    placeholder->setObjectName(QStringLiteral("predPlaceholder"));
    placeholder->setAlignment(Qt::AlignCenter);
    placeholder->setStyleSheet(QStringLiteral(
        "QLabel { color:#6b7280; font-size:14px; font-style:italic; border:none; }"));
    placeholder->setWordWrap(true);

    // ── Barre de risque ───────────────────────────────────
    m_riskBar = new QProgressBar(m_resultFrame);
    m_riskBar->setRange(0, 100);
    m_riskBar->setValue(0);
    m_riskBar->setTextVisible(false);
    m_riskBar->setFixedHeight(14);
    m_riskBar->setVisible(false);
    m_riskBar->setStyleSheet(QStringLiteral(
        "QProgressBar { background:#e5e7eb; border-radius:7px; border:none; }"
        "QProgressBar::chunk { border-radius:7px; background:#22c55e; }"));

    // ── Cartes KPI ────────────────────────────────────────
    auto makeKpiCard = [this](const QString &title, QLabel **valueLabel,
                              const QString &border) -> QFrame * {
        auto *card = new QFrame(m_resultFrame);
        card->setStyleSheet(cardStyle(border));
        auto *lay = new QVBoxLayout(card);
        lay->setContentsMargins(14, 12, 14, 12);
        lay->setSpacing(4);
        auto *lTitle = new QLabel(title, card);
        lTitle->setStyleSheet(QStringLiteral(
            "QLabel { color:#6b7280; font-size:11px; font-weight:600;"
            "  text-transform:uppercase; letter-spacing:0.5px; border:none; }"));
        *valueLabel = new QLabel(QStringLiteral("—"), card);
        (*valueLabel)->setStyleSheet(QStringLiteral(
            "QLabel { color:#111827; font-size:20px; font-weight:700; border:none; }"));
        lay->addWidget(lTitle);
        lay->addWidget(*valueLabel);
        return card;
    };

    auto *kpiRow1 = new QHBoxLayout();
    kpiRow1->setSpacing(12);
    kpiRow1->addWidget(makeKpiCard(tr("Niveau de risque"),   &m_lblRisque,   QStringLiteral("#ef4444")));
    kpiRow1->addWidget(makeKpiCard(tr("Jours avant rupture"), &m_lblJours,   QStringLiteral("#f59e0b")));

    auto *kpiRow2 = new QHBoxLayout();
    kpiRow2->setSpacing(12);
    kpiRow2->addWidget(makeKpiCard(tr("Conso. / jour"),       &m_lblConso,    QStringLiteral("#3b82f6")));
    kpiRow2->addWidget(makeKpiCard(tr("Qté optimale 30j"),    &m_lblOptimale, QStringLiteral("#8b5cf6")));

    auto *kpiRow3 = new QHBoxLayout();
    kpiRow3->setSpacing(12);
    kpiRow3->addWidget(makeKpiCard(tr("Tendance mensuelle"),  &m_lblTendance, QStringLiteral("#14b8a6")));

    // ── Recommandation ────────────────────────────────────
    auto *recoCard = new QFrame(m_resultFrame);
    recoCard->setObjectName(QStringLiteral("recoCard"));
    recoCard->setStyleSheet(QStringLiteral(
        "QFrame#recoCard { background:#eff6ff; border:1px solid #bfdbfe;"
        "  border-left:5px solid #2563eb; border-radius:10px; }"));
    auto *recoLayout = new QVBoxLayout(recoCard);
    recoLayout->setContentsMargins(16, 14, 16, 14);
    auto *recoTitle = new QLabel(tr("💡 Recommandation"), recoCard);
    recoTitle->setStyleSheet(QStringLiteral(
        "QLabel { color:#1e40af; font-size:13px; font-weight:700; border:none; }"));
    m_lblReco = new QLabel(QStringLiteral("—"), recoCard);
    m_lblReco->setWordWrap(true);
    m_lblReco->setStyleSheet(QStringLiteral(
        "QLabel { color:#1e3a8a; font-size:13px; line-height:1.6; border:none; }"));
    recoLayout->addWidget(recoTitle);
    recoLayout->addWidget(m_lblReco);

    // ── Bouton fermer ─────────────────────────────────────
    auto *closeBtn = new QPushButton(tr("✕ Fermer"), m_resultFrame);
    closeBtn->setMinimumHeight(40);
    closeBtn->setStyleSheet(btnStyle(
        QStringLiteral("#6b7280"), QStringLiteral("#4b5563")));
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);

    rightLayout->addWidget(titleRight);
    rightLayout->addWidget(m_riskBar);
    rightLayout->addWidget(placeholder);
    rightLayout->addLayout(kpiRow1);
    rightLayout->addLayout(kpiRow2);
    rightLayout->addLayout(kpiRow3);
    rightLayout->addWidget(recoCard);
    rightLayout->addStretch();
    rightLayout->addWidget(closeBtn);

    // ── Masquer les KPI tant qu'il n'y a pas de résultat ─
    // (on les rend visibles lors de l'affichage du résultat)
    for (QLabel *l : {m_lblRisque, m_lblJours, m_lblConso,
                      m_lblOptimale, m_lblTendance, m_lblReco}) {
        if (l && l->parentWidget())
            l->parentWidget()->setVisible(false);
    }
    recoCard->setVisible(false);

    root->addWidget(leftFrame, 45);
    root->addWidget(m_resultFrame, 55);

    // ── Connexions ────────────────────────────────────────
    connect(m_ajouterBtn, &QPushButton::clicked, this, &StockPredictionDialog::onAjouterAchat);
    connect(m_predictBtn, &QPushButton::clicked, this, &StockPredictionDialog::onLancerPrediction);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Charge les achats existants depuis la base
// ─────────────────────────────────────────────────────────────────────────────
void StockPredictionDialog::loadAchats()
{
    if (!m_achatsTable) return;
    m_achatsTable->setRowCount(0);

    QSqlQuery q;
    q.prepare(QStringLiteral(
        "SELECT ID_ACHAT, DATE_ACHAT, QUANTITE_ACHETEE "
        "FROM DERNIERS_ACHATS "
        "WHERE ID_STOCK = :id "
        "ORDER BY DATE_ACHAT DESC"));
    q.bindValue(QStringLiteral(":id"), m_idStock);

    if (!q.exec()) {
        q.finish();
        return;
    }

    int row = 0;
    while (q.next()) {
        m_achatsTable->insertRow(row);
        const int    idAchat = q.value(0).toInt();
        const QDate  d       = q.value(1).toDate();
        const double qty     = q.value(2).toDouble();

        m_achatsTable->setItem(row, 0,
                               new QTableWidgetItem(d.toString(QStringLiteral("dd/MM/yyyy"))));
        m_achatsTable->setItem(row, 1,
                               new QTableWidgetItem(QLocale::system().toString(qty, 'f', 2)));

        // Bouton supprimer
        auto *delBtn = new QPushButton(tr("🗑"), m_achatsTable);
        delBtn->setFixedSize(32, 28);
        delBtn->setStyleSheet(QStringLiteral(
            "QPushButton { background:#fee2e2; color:#dc2626; border:none;"
            "  border-radius:4px; font-size:14px; }"
            "QPushButton:hover { background:#fecaca; }"));
        const int capturedId = idAchat;
        connect(delBtn, &QPushButton::clicked, this, [this, capturedId]() {
            QSqlQuery dq;
            dq.prepare(QStringLiteral("DELETE FROM DERNIERS_ACHATS WHERE ID_ACHAT = :id"));
            dq.bindValue(QStringLiteral(":id"), capturedId);
            if (dq.exec()) { dq.finish(); loadAchats(); }
            else            { dq.finish(); }
        });
        m_achatsTable->setCellWidget(row, 2, delBtn);
        row++;
    }
    q.finish();
    m_achatsTable->resizeColumnsToContents();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Ajouter un achat dans DERNIERS_ACHATS
//  – Contrôle : quantité achetée ne peut pas dépasser le stock actuel
//  – ID_ACHAT auto via trigger TRG_DERNIERS_ACHATS_BI + SEQ_DERNIERS_ACHATS
// ─────────────────────────────────────────────────────────────────────────────
void StockPredictionDialog::onAjouterAchat()
{
    const double qty  = m_qteSpinBox->value();
    const QDate  date = m_dateEdit->date();

    // ── Contrôle 1 : quantité > 0 ────────────────────────────────────────
    if (qty <= 0.0) {
        QMessageBox::warning(this, tr("Saisie invalide"),
                             tr("La quantité achetée doit être supérieure à 0."));
        return;
    }

    // ── Contrôle 2 : quantité achetée ≤ stock actuel ─────────────────────
    // Un achat enregistré représente une quantité prélevée/utilisée depuis
    // le stock ; elle ne peut donc pas dépasser ce qui est disponible.
    if (qty > m_stockActuel) {
        QMessageBox::warning(this, tr("Quantité invalide"),
                             tr("La quantité achetée (%1) ne peut pas dépasser\n"
                                "le stock actuel disponible (%2 unités).")
                                 .arg(QLocale::system().toString(qty, 'f', 2))
                                 .arg(QLocale::system().toString(m_stockActuel, 'f', 2)));
        return;
    }

    // ── INSERT dans DERNIERS_ACHATS ───────────────────────────────────────
    // La table et son trigger existent déjà en base Oracle.
    // On n'insère PAS ID_ACHAT : il est généré automatiquement par le trigger.
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "INSERT INTO DERNIERS_ACHATS (ID_STOCK, DATE_ACHAT, QUANTITE_ACHETEE) "
        "VALUES (:id, :d, :qty)"));
    q.bindValue(QStringLiteral(":id"),  m_idStock);
    q.bindValue(QStringLiteral(":d"),   date);
    q.bindValue(QStringLiteral(":qty"), qty);

    const bool ok = q.exec();
    q.finish();   // libère le statement ODBC AVANT tout autre appel SQL

    if (ok) {
        loadAchats();
        m_qteSpinBox->setValue(100.0);
        m_dateEdit->setDate(QDate::currentDate());
    } else {
        QMessageBox::critical(this, tr("Erreur BD"),
                              tr("Impossible d'enregistrer l'achat :\n%1")
                                  .arg(q.lastError().text()));
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Lancer la prédiction
// ─────────────────────────────────────────────────────────────────────────────
void StockPredictionDialog::onLancerPrediction()
{
    m_predictBtn->setEnabled(false);
    m_predictBtn->setText(tr("⏳ Calcul en cours…"));

    QVector<AchatRecord> historique = m_predictor->chargerHistoriqueDepuisDB(m_idStock);

    if (historique.isEmpty()) {
        QMessageBox::information(this, tr("Données insuffisantes"),
                                 tr("Aucun historique d'achats trouvé pour ce stock.\n"
                                    "Ajoutez au moins un achat pour activer la prédiction."));
        m_predictBtn->setEnabled(true);
        m_predictBtn->setText(tr("🤖 Lancer la Prédiction IA"));
        return;
    }

    const PredictionResult res = m_predictor->predict(historique, m_stockActuel);
    afficherResultat(res);

    m_predictBtn->setEnabled(true);
    m_predictBtn->setText(tr("🤖 Relancer la Prédiction IA"));
}

// ─────────────────────────────────────────────────────────────────────────────
//  Afficher le résultat dans le panneau droit
// ─────────────────────────────────────────────────────────────────────────────
void StockPredictionDialog::afficherResultat(const PredictionResult &res)
{
    // Masquer le placeholder
    if (auto *ph = m_resultFrame->findChild<QLabel *>(QStringLiteral("predPlaceholder")))
        ph->setVisible(false);

    // Rendre les cartes KPI visibles
    for (QLabel *l : {m_lblRisque, m_lblJours, m_lblConso,
                      m_lblOptimale, m_lblTendance}) {
        if (l && l->parentWidget())
            l->parentWidget()->setVisible(true);
    }
    if (auto *recoCard = m_resultFrame->findChild<QFrame *>(QStringLiteral("recoCard")))
        recoCard->setVisible(true);

    if (!res.valid) {
        m_lblReco->setText(res.recommendation);
        return;
    }

    // ── Niveau de risque ──────────────────────────────────
    m_lblRisque->setText(res.niveauRisque);
    QString risqueColor = QStringLiteral("#22c55e");
    if (res.niveauRisque == tr("RUPTURE") || res.niveauRisque == tr("CRITIQUE"))
        risqueColor = QStringLiteral("#ef4444");
    else if (res.niveauRisque == tr("MODÉRÉ"))
        risqueColor = QStringLiteral("#f59e0b");
    m_lblRisque->setStyleSheet(QStringLiteral(
                                   "QLabel { color:%1; font-size:20px; font-weight:700; border:none; }").arg(risqueColor));

    // ── Jours avant rupture ───────────────────────────────
    if (res.joursAvantRupture >= 9998.0)
        m_lblJours->setText(tr("∞ (stock permanent)"));
    else
        m_lblJours->setText(tr("%1 jours")
                                .arg(QLocale::system().toString(res.joursAvantRupture, 'f', 0)));

    // ── Consommation journalière ──────────────────────────
    m_lblConso->setText(tr("%1 u/j")
                            .arg(QLocale::system().toString(res.consommationMoyenne, 'f', 2)));

    // ── Quantité optimale ─────────────────────────────────
    m_lblOptimale->setText(tr("%1 u")
                               .arg(QLocale::system().toString(res.quantiteOptimale, 'f', 0)));

    // ── Tendance mensuelle ────────────────────────────────
    const QString tendSigne = (res.tendance >= 0) ? QStringLiteral("+") : QString();
    m_lblTendance->setText(tendSigne
                           + QLocale::system().toString(res.tendance, 'f', 1)
                           + tr(" u/mois"));

    // ── Barre de risque ───────────────────────────────────
    updateRiskBar(res.joursAvantRupture);

    // ── Recommandation ────────────────────────────────────
    m_lblReco->setText(res.recommendation);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Mise à jour de la barre de risque (colorée selon le niveau)
// ─────────────────────────────────────────────────────────────────────────────
void StockPredictionDialog::updateRiskBar(double jours)
{
    m_riskBar->setVisible(true);

    // Convertir les jours en % (0–100) : 0j = 0 %, 60j+ = 100 %
    const int pct = qBound(0, static_cast<int>(jours / 60.0 * 100.0), 100);
    m_riskBar->setValue(pct);

    QString chunkColor = QStringLiteral("#22c55e");
    if (jours <= 0.0)
        chunkColor = QStringLiteral("#1f2937");
    else if (jours < 7.0)
        chunkColor = QStringLiteral("#ef4444");
    else if (jours < 30.0)
        chunkColor = QStringLiteral("#f59e0b");

    m_riskBar->setStyleSheet(QStringLiteral(
                                 "QProgressBar { background:#e5e7eb; border-radius:7px; border:none; }"
                                 "QProgressBar::chunk { border-radius:7px; background:%1; }").arg(chunkColor));
}
