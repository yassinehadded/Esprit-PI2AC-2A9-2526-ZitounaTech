#include "suiviciternewidget.h"
#include "dialograpportpanne.h"
#include <QFileDialog>
#include <QPrinter>
#include <QTextDocument>
#include <QDesktopServices>
#include <QUrl>
#include <QDir>
#include <QDateTime>
#include <QScrollArea>
#include <QFrame>
#include <QScrollBar>
#include <QRegularExpression>

// ─────────────────────────────────────────────
//  Constructeur
// ─────────────────────────────────────────────
SuiviCiterneWidget::SuiviCiterneWidget(QWidget* parent) : QWidget(parent)
{
    setupUI();
    connecterSignaux();

    // Timer toutes les heures
    QTimer* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &SuiviCiterneWidget::verifierDisponibiliteAutomatique);
    timer->start(3600000);

    verifierDisponibiliteAutomatique();
    charger();
}

// ─────────────────────────────────────────────
//  Construction UI
// ─────────────────────────────────────────────
void SuiviCiterneWidget::setupUI()
{
    // Force thème clair — neutralise le dark theme global du projet
    setStyleSheet(
        "QWidget    { background:#ffffff; color:#212529; }"
        "QLabel     { color:#212529; background:transparent; }"
        "QLineEdit  { color:#212529; background:#ffffff; border:1px solid #ccc; border-radius:5px; padding:3px 8px; font-size:12px; }"
        "QComboBox  { color:#212529; background:#ffffff; border:1px solid #ccc; border-radius:5px; padding:2px 6px; font-size:12px; }"
        "QComboBox QAbstractItemView { color:#212529; background:#ffffff; selection-background-color:#e8f5e9; }"
        "QDateEdit  { color:#212529; background:#ffffff; border:1px solid #ccc; border-radius:5px; padding:2px 6px; font-size:12px; }"
        "QGroupBox  { color:#212529; background:#EEF6FF; }"
        "QTableWidget { color:#212529; background:#ffffff; }"
        "QHeaderView::section { color:#ffffff; background:#556B2F; font-weight:bold; padding:5px 8px; border:none; font-size:12px; }"
        "QScrollArea { background:#ffffff; }"
        "QDialog    { background:#ffffff; color:#212529; }"
        );
    QVBoxLayout* lay = new QVBoxLayout(this);
    lay->setSpacing(6);
    lay->setContentsMargins(8,8,8,8);

    // ── Titre ─────────────────────────────────
    QLabel* titre = new QLabel("🛢  Suivi des Citernes – Huile d'Olive");
    titre->setStyleSheet("font-size:14px;font-weight:bold;color:#556B2F;");
    lay->addWidget(titre);

    // ── Barre de filtres ──────────────────────
    QHBoxLayout* filterRow = new QHBoxLayout;
    filterRow->setSpacing(6);

    m_searchEdit = new QLineEdit;
    m_searchEdit->setPlaceholderText("🔍 Rechercher citerne...");
    m_searchEdit->setFixedHeight(28);
    m_searchEdit->setStyleSheet("border:1px solid #ccc;border-radius:5px;padding:3px 8px;font-size:12px;");
    m_searchEdit->setMaximumWidth(180);
    filterRow->addWidget(m_searchEdit);

    m_comboEtat = new QComboBox;
    m_comboEtat->setFixedHeight(28);
    m_comboEtat->setStyleSheet("border:1px solid #ccc;border-radius:5px;padding:2px 6px;font-size:12px;");
    m_comboEtat->addItem("Tous les états", "");
    m_comboEtat->addItem("✅ Disponible",  "Disponible");
    m_comboEtat->addItem("🔧 En panne",    "En panne");
    m_comboEtat->addItem("🗄 Archivée",    "Archivee");
    filterRow->addWidget(m_comboEtat);

    m_filterDate = new QDateEdit(QDate::currentDate());
    m_filterDate->setDisplayFormat("dd/MM/yyyy");
    m_filterDate->setCalendarPopup(true);
    m_filterDate->setFixedHeight(28);
    m_filterDate->setStyleSheet("border:1px solid #ccc;border-radius:5px;padding:2px 6px;font-size:12px;");
    filterRow->addWidget(m_filterDate);

    m_btnDispoDate = new QPushButton("📆 Disponible ce jour");
    m_btnDispoDate->setFixedHeight(28);
    m_btnDispoDate->setStyleSheet(
        "QPushButton{background:#1976D2;color:white;border-radius:5px;padding:3px 10px;font-size:12px;font-weight:bold;}"
        "QPushButton:hover{background:#1565C0;}");
    filterRow->addWidget(m_btnDispoDate);

    m_btnTout = new QPushButton("Tout afficher");
    m_btnTout->setFixedHeight(28);
    m_btnTout->setStyleSheet(
        "QPushButton{background:#888;color:white;border-radius:5px;padding:3px 10px;font-size:12px;}"
        "QPushButton:hover{background:#666;}");
    filterRow->addWidget(m_btnTout);
    filterRow->addStretch();
    lay->addLayout(filterRow);

    // ── Tableau ───────────────────────────────
    m_table = new QTableWidget(0, COL_COUNT, this);
    m_table->setHorizontalHeaderLabels({
        "ID", "Nom Citerne", "Capacité (L)", "Utilisations", "État", "Nettoyage"
    });
    m_table->horizontalHeader()->setSectionResizeMode(COL_NOM, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(COL_ETAT, QHeaderView::ResizeToContents);
    m_table->setColumnHidden(COL_ID, true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(28);
    m_table->setStyleSheet(
        "QTableWidget{background:#fff;border:1px solid #C5D5A0;border-radius:6px;"
        "gridline-color:#EEF4E6;font-size:12px;color:#212529;}"
        "QHeaderView::section{background:#556B2F;color:white;font-weight:bold;"
        "padding:5px 8px;border:none;font-size:12px;}"
        "QTableWidget::item{padding:3px 6px;color:#212529;}"
        "QTableWidget::item:selected{background:#A8C078;color:#1A2A00;}");
    lay->addWidget(m_table, 1);

    // ── Formulaire réservation (caché par défaut) ─
    m_reservGroup = new QGroupBox("📅 Nouvelle Réservation");
    m_reservGroup->setStyleSheet(
        "QGroupBox{border:2px solid #1976D2;border-radius:8px;margin-top:6px;padding:8px;background:#EEF6FF;}"
        "QGroupBox::title{color:#1976D2;font-weight:bold;subcontrol-origin:margin;left:10px;}");
    m_reservGroup->setVisible(false);

    QHBoxLayout* rLay = new QHBoxLayout(m_reservGroup);
    rLay->setSpacing(10);

    QLabel* lDate = new QLabel("Date :");
    lDate->setStyleSheet("font-weight:bold;");
    rLay->addWidget(lDate);

    m_reservDate = new QDateEdit;
    m_reservDate->setCalendarPopup(true);
    m_reservDate->setDisplayFormat("dd/MM/yyyy");
    m_reservDate->setFixedHeight(32);
    m_reservDate->setStyleSheet("border:1px solid #90CAF9;border-radius:6px;padding:4px;");
    rLay->addWidget(m_reservDate);

    m_reservMotif = new QLineEdit;
    m_reservMotif->setPlaceholderText("Motif / client (optionnel)");
    m_reservMotif->setFixedHeight(32);
    m_reservMotif->setStyleSheet("border:1px solid #90CAF9;border-radius:6px;padding:4px;min-width:180px;");
    rLay->addWidget(m_reservMotif);

    m_btnConfirmer = new QPushButton("✔ Confirmer");
    m_btnConfirmer->setFixedHeight(32);
    m_btnConfirmer->setStyleSheet(
        "QPushButton{background:#1976D2;color:white;border-radius:6px;padding:4px 20px;font-weight:bold;}"
        "QPushButton:hover{background:#1565C0;}");
    rLay->addWidget(m_btnConfirmer);

    m_btnAnnulerRes = new QPushButton("✖ Annuler");
    m_btnAnnulerRes->setFixedHeight(32);
    m_btnAnnulerRes->setStyleSheet(
        "QPushButton{background:#E53935;color:white;border-radius:6px;padding:4px 20px;font-weight:bold;}"
        "QPushButton:hover{background:#C62828;}");
    rLay->addWidget(m_btnAnnulerRes);
    rLay->addStretch();
    lay->addWidget(m_reservGroup);

    // ── Barre de boutons actions ───────────────
    QHBoxLayout* actRow = new QHBoxLayout;
    actRow->setSpacing(5);

    auto mkBtn = [](const QString& txt, const QString& bg, const QString& hov) {
        QPushButton* b = new QPushButton(txt);
        b->setFixedHeight(32);
        b->setEnabled(false);
        b->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        b->setStyleSheet(QString(
                             "QPushButton{background:%1;color:white;border-radius:6px;padding:4px 12px;"
                             "font-weight:bold;font-size:12px;}"
                             "QPushButton:hover{background:%2;}"
                             "QPushButton:disabled{background:#ccc;color:#888;}").arg(bg).arg(hov));
        return b;
    };

    m_btnReserver   = mkBtn("📅 Réserver",    "#1976D2","#1565C0");
    // m_btnAnnuler removed
    m_btnHistorique = mkBtn("📋 Historique",  "#37474F","#263238");
    m_btnArchiver   = mkBtn("🗄 Archiver",    "#546E7A","#37474F");
    m_btnPanne      = mkBtn("🔧 En panne",      "#C62828","#B71C1C");
    m_btnDisponible = mkBtn("✅ Remettre Dispo", "#2E7D32","#1B5E20");

    actRow->addWidget(m_btnReserver);
    actRow->addWidget(m_btnHistorique);
    actRow->addWidget(m_btnArchiver);
    actRow->addWidget(m_btnDisponible);
    actRow->addWidget(m_btnPanne);
    actRow->addStretch();

    m_statusLabel = new QLabel;
    m_statusLabel->setStyleSheet("font-size:12px;font-weight:bold;color:#556B2F;");
    actRow->addWidget(m_statusLabel);

    lay->addLayout(actRow);
}

// ─────────────────────────────────────────────
//  Connexions
// ─────────────────────────────────────────────
void SuiviCiterneWidget::connecterSignaux()
{
    connect(m_searchEdit,  &QLineEdit::textChanged,    this, &SuiviCiterneWidget::onSearchChanged);
    connect(m_comboEtat,   QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SuiviCiterneWidget::onFiltreEtat);
    connect(m_btnDispoDate,&QPushButton::clicked,      this, &SuiviCiterneWidget::onFiltreDate);
    connect(m_btnTout,     &QPushButton::clicked,      this, &SuiviCiterneWidget::onToutAfficher);
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &SuiviCiterneWidget::onSelectionChanged);
    connect(m_btnReserver,   &QPushButton::clicked, this, &SuiviCiterneWidget::onReserver);
    // connect m_btnAnnuler removed
    connect(m_btnHistorique, &QPushButton::clicked, this, &SuiviCiterneWidget::onHistorique);
    connect(m_btnArchiver,   &QPushButton::clicked, this, &SuiviCiterneWidget::onArchiver);
    connect(m_btnPanne,      &QPushButton::clicked, this, &SuiviCiterneWidget::onMettreEnPanne);
    connect(m_btnDisponible, &QPushButton::clicked, this, &SuiviCiterneWidget::onRemettreDisponible);
    connect(m_btnConfirmer,  &QPushButton::clicked, this, &SuiviCiterneWidget::onConfirmerReservation);
    connect(m_btnAnnulerRes, &QPushButton::clicked, this, [this]{ m_reservGroup->setVisible(false); });
}

// ─────────────────────────────────────────────
//  Charger depuis Oracle
// ─────────────────────────────────────────────
void SuiviCiterneWidget::charger()
{
    m_citernes = SuiviCiterneManager::listerToutesCiternes();
    afficherCiternes(m_citernes);
}

// ─────────────────────────────────────────────
//  Afficher dans le tableau
// ─────────────────────────────────────────────
void SuiviCiterneWidget::afficherCiternes(const QList<SuiviCiterne>& liste)
{
    m_table->setRowCount(0);

    for (const SuiviCiterne& c : liste) {
        int row = m_table->rowCount();
        m_table->insertRow(row);

        auto item = [](const QString& t) {
            auto* it = new QTableWidgetItem(t);
            it->setTextAlignment(Qt::AlignCenter);
            return it;
        };

        m_table->setItem(row, COL_ID,   item(QString::number(c.id)));
        m_table->setItem(row, COL_NOM,  new QTableWidgetItem(c.nom));
        m_table->setItem(row, COL_CAP,  item(QString::number(c.capacite,'f',0) + " L"));
        m_table->setItem(row, COL_UTIL, item(QString::number(c.nbUtilisations)));

        // État avec icône
        QString etatTxt = SuiviCiterne::etatVersIcone(c.etat) + " "
                          + SuiviCiterne::etatVersTexte(c.etat);
        if (c.etat == EtatCiterne::Reservee && c.reserveeDu.isValid())
            etatTxt += " (" + c.reserveeDu.toString("dd/MM") + ")";
        m_table->setItem(row, COL_ETAT, item(etatTxt));

        // Nettoyage
        QString nett = "✅ OK";
        if (c.etat == EtatCiterne::EnNettoyage) nett = "🧹 En cours";
        else if (c.nbUtilisations >= 2) nett = "⚠ REQUIS";
        m_table->setItem(row, COL_NETT, item(nett));

        // Couleur de ligne : seulement 3 états
        QColor bg;
        if      (c.etat == EtatCiterne::EnPanne)  bg = QColor(220, 53, 69);   // Rouge
        else if (c.etat == EtatCiterne::Archivee)  bg = QColor(180, 180, 180); // Gris
        else                                        bg = QColor(232, 245, 233); // Vert clair (Disponible)
        // Appliquer couleur a toute la ligne
        bool isPanne = (c.etat == EtatCiterne::EnPanne);
        QColor bgRow = bg.isValid() ? bg : QColor(255,255,255);
        QColor fgRow = isPanne ? Qt::white : QColor(33,37,41);
        for (int col = 0; col < COL_COUNT; ++col) {
            if (m_table->item(row, col)) {
                m_table->item(row, col)->setBackground(QBrush(bgRow));
                m_table->item(row, col)->setForeground(QBrush(fgRow));
            }
        }
    }
}

// ─────────────────────────────────────────────
//  Status
// ─────────────────────────────────────────────
void SuiviCiterneWidget::setStatus(const QString& msg, bool erreur)
{
    m_statusLabel->setText(msg);
    m_statusLabel->setStyleSheet(erreur
                                     ? "font-size:12px;font-weight:bold;color:#C62828;"
                                     : "font-size:12px;font-weight:bold;color:#2E7D32;");
}

// ─────────────────────────────────────────────
//  Sélection
// ─────────────────────────────────────────────
int SuiviCiterneWidget::getIdSelectionne() const
{
    auto rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty()) return -1;
    auto* it = m_table->item(rows.first().row(), COL_ID);
    return it ? it->text().toInt() : -1;
}

SuiviCiterne SuiviCiterneWidget::getCiterneSelectionnee() const
{
    int id = getIdSelectionne();
    for (const SuiviCiterne& c : m_citernes)
        if (c.id == id) return c;
    return {};
}

// ─────────────────────────────────────────────
//  Slots sélection
// ─────────────────────────────────────────────
void SuiviCiterneWidget::onSelectionChanged()
{
    bool sel = getIdSelectionne() >= 0;
    if (!sel) {
        m_btnReserver->setEnabled(false);
        // m_btnAnnuler removed
        m_btnHistorique->setEnabled(false);
        m_btnArchiver->setEnabled(false);
        m_btnPanne->setEnabled(false);
        return;
    }
    SuiviCiterne c = getCiterneSelectionnee();
    bool archive = (c.etat == EtatCiterne::Archivee);
    m_btnReserver->setEnabled(!archive && c.etat != EtatCiterne::EnPanne
                              && c.etat != EtatCiterne::EnNettoyage);
    m_btnHistorique->setEnabled(true);
    m_btnArchiver->setEnabled(!archive && c.etat != EtatCiterne::EnPanne);
    m_btnDisponible->setEnabled(c.etat == EtatCiterne::EnPanne
                                || c.etat == EtatCiterne::Archivee);
    m_btnPanne->setEnabled(!archive);
}

// ─────────────────────────────────────────────
//  Réserver
// ─────────────────────────────────────────────
void SuiviCiterneWidget::onReserver()
{
    int id = getIdSelectionne();
    if (id < 0) return;

    // Proposer le prochain jour non-nettoyage
    QDate prochainJour = QDate::currentDate();
    while (prochainJour.dayOfWeek() == 3 || prochainJour.dayOfWeek() == 7)
        prochainJour = prochainJour.addDays(1);

    m_reservDate->setDate(prochainJour);
    m_reservMotif->clear();
    m_reservGroup->setVisible(true);
}

void SuiviCiterneWidget::onConfirmerReservation()
{
    int id = getIdSelectionne();
    if (id < 0) return;

    QDate jour = m_reservDate->date();
    SuiviCiterne c = getCiterneSelectionnee();

    // Validations
    if (jour.dayOfWeek() == 3 || jour.dayOfWeek() == 7) {
        QMessageBox::warning(this, "Impossible",
                             "Mercredi et Dimanche sont des jours de nettoyage.\nChoisissez un autre jour.");
        return;
    }
    if (jour < QDate::currentDate()) {
        setStatus("La date ne peut pas être dans le passé.", true);
        return;
    }

    QString motif = m_reservMotif->text().trimmed();

    ReservationResultat resultat = SuiviCiterneManager::creerReservation(id, jour, motif);
    if (resultat == ReservationResultat::OK) {
        charger();
        m_reservGroup->setVisible(false);
        m_reservMotif->clear();

        // ── Notification succès stylée ─────────────────────────────────
        QDialog* toast = new QDialog(this, Qt::FramelessWindowHint | Qt::Tool);
        toast->setAttribute(Qt::WA_TranslucentBackground);
        toast->setModal(false);

        QHBoxLayout* tl = new QHBoxLayout(toast);
        tl->setContentsMargins(0,0,0,0);

        QLabel* box = new QLabel(
            QString("✅  Réservation enregistrée !\n%1  →  %2")
                .arg(c.nom, jour.toString("dddd dd/MM/yyyy")));
        box->setAlignment(Qt::AlignCenter);
        box->setStyleSheet(
            "background:#2E7D32;color:white;border-radius:12px;"
            "padding:18px 32px;font-size:14px;font-weight:bold;"
            "border:2px solid #1B5E20;");
        box->setMinimumWidth(380);
        tl->addWidget(box);

        toast->adjustSize();
        QPoint center = mapToGlobal(rect().center());
        toast->move(center.x() - toast->width()/2,
                    center.y() - toast->height()/2);
        toast->show();
        QTimer::singleShot(2500, toast, &QDialog::accept);
        // ──────────────────────────────────────────────────────────────

        setStatus(QString("✅ Réservation de '%1' enregistrée pour le %2.")
                      .arg(c.nom).arg(jour.toString("dd/MM/yyyy")));
    } else {
        QString msgErreur;
        switch (resultat) {
        case ReservationResultat::JourNettoyage:
            msgErreur = "Le mercredi et le dimanche sont des jours de nettoyage.\n"
                        "Aucune réservation n'est possible ces jours-là.";
            break;
        case ReservationResultat::DatePassee:
            msgErreur = "Impossible de réserver une date dans le passé.";
            break;
        case ReservationResultat::DejaReserve:
            msgErreur = QString("La citerne '%1' est déjà réservée le %2.\n"
                                "Choisissez un autre jour.").arg(c.nom).arg(jour.toString("dd/MM/yyyy"));
            break;
        case ReservationResultat::CyclePlein:
            msgErreur = QString("Maximum atteint : 2 réservations entre deux nettoyages.\n\n"
                                "La citerne '%1' a déjà 2 utilisations dans ce cycle.\n"
                                "Elle doit être nettoyée avant de pouvoir être réservée à nouveau.").arg(c.nom);
            break;
        default:
            msgErreur = "Impossible d'ajouter cette réservation.";
            break;
        }
        QMessageBox::warning(this, "Réservation impossible", msgErreur);
    }
}

// ─────────────────────────────────────────────
//  Annuler réservation
// ─────────────────────────────────────────────
void SuiviCiterneWidget::onAnnulerReservation()
{
    int id = getIdSelectionne();
    if (id < 0) return;
    SuiviCiterne c = getCiterneSelectionnee();
    if (QMessageBox::question(this, "Annuler réservation",
                              QString("Annuler la réservation de '%1' ?").arg(c.nom)) == QMessageBox::Yes) {
        if (SuiviCiterneManager::annulerReservation(id)) {
            charger();
            setStatus(QString("Réservation de '%1' annulée.").arg(c.nom));
        }
    }
}

// ─────────────────────────────────────────────
//  Historique
// ─────────────────────────────────────────────
void SuiviCiterneWidget::onHistorique()
{
    int id = getIdSelectionne();
    if (id < 0) return;
    SuiviCiterne c = getCiterneSelectionnee();

    QDialog* dlg = new QDialog(this);
    dlg->setWindowTitle(QString("Historique - %1").arg(c.nom));
    dlg->setMinimumSize(700, 420);
    dlg->setModal(true);

    QVBoxLayout* lay = new QVBoxLayout(dlg);
    lay->setContentsMargins(12,12,12,12);
    lay->setSpacing(8);

    QLabel* titre = new QLabel(QString("Historique de : %1 (Capacité: %2 L)")
                                   .arg(c.nom).arg(c.capacite,0,'f',0));
    titre->setStyleSheet("font-size:13px;font-weight:bold;color:#2E7D32;");
    lay->addWidget(titre);

    QTableWidget* table = new QTableWidget(0, 5, dlg);
    table->setHorizontalHeaderLabels({"Action","Détail","Date action","Date réservation","Annuler"});
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->verticalHeader()->setVisible(false);
    table->setAlternatingRowColors(true);
    table->setStyleSheet(
        "QTableWidget{font-size:12px;}"
        "QHeaderView::section{background:#37474F;color:white;padding:5px;border:none;font-weight:bold;}"
        "QTableWidget::item:selected{background:#E8F5E9;color:#1B5E20;}");

    // Essayer avec id_citerne, puis avec citerne_id si echec
    QSqlQuery q;
    q.prepare("SELECT action, detail, date_action "
              "FROM citerne_historique "
              "WHERE id_citerne=:id ORDER BY date_action DESC");
    q.bindValue(":id", id);
    if (q.exec()) {
        while (q.next()) {
            int row = table->rowCount();
            table->insertRow(row);
            auto mkIt = [](const QString& t) {
                auto* it = new QTableWidgetItem(t);
                it->setTextAlignment(Qt::AlignCenter);
                return it;
            };

            QString action  = q.value(0).toString();
            QString detail  = q.value(1).toString();
            QDateTime dateAction = q.value(2).toDateTime();

            // Extraire la date de reservation depuis le detail
            // Format: "Reserve le 30/04/2026 - motif"
            QString dateResStr = "-";
            QRegularExpression re("(\\d{2}/\\d{2}/\\d{4})");
            auto match = re.match(detail);
            if (match.hasMatch())
                dateResStr = match.captured(1);

            // Nettoyer le detail : afficher seulement le motif si present
            QString detailAffiche = detail;
            if (detail.contains(" - "))
                detailAffiche = detail.mid(detail.indexOf(" - ") + 3);
            else if (detail.startsWith("Reserve le "))
                detailAffiche = "(aucun motif)";

            table->setItem(row, 0, mkIt(action));
            table->setItem(row, 1, new QTableWidgetItem(detailAffiche));
            table->setItem(row, 2, mkIt(dateAction.toString("dd/MM/yyyy HH:mm")));
            table->setItem(row, 3, mkIt(dateResStr));

            // Bouton Annuler pour chaque reservation
            if (action.toLower().contains("reserv")) {
                QString detailRow = detail; // capture for lambda
                QPushButton* btnAnn = new QPushButton("✖ Annuler");
                btnAnn->setStyleSheet(
                    "QPushButton{background:#E53935;color:white;border-radius:5px;"
                    "padding:3px 10px;font-size:11px;font-weight:bold;}"
                    "QPushButton:hover{background:#C62828;}");
                // Extraire la date de reservation du detail
                QRegularExpression re2("(\\d{2}/\\d{2}/\\d{4})");
                auto m2 = re2.match(detailRow);
                QString jourStr = m2.hasMatch() ? m2.captured(1) : "";
                connect(btnAnn, &QPushButton::clicked, dlg, [this, id, jourStr, dlg, &c]() {
                    QString msg = jourStr.isEmpty()
                    ? QString("Annuler une réservation de '%1' ?").arg(c.nom)
                    : QString("Annuler la réservation du %1 pour '%2' ?").arg(jourStr).arg(c.nom);
                    if (QMessageBox::question(dlg, "Annuler réservation", msg) == QMessageBox::Yes) {
                        bool ok = false;
                        if (!jourStr.isEmpty()) {
                            // Annuler uniquement cette reservation precise
                            QDate dateAnnuler = QDate::fromString(jourStr, "dd/MM/yyyy");
                            if (dateAnnuler.isValid())
                                ok = SuiviCiterneManager::annulerReservationParDate(id, dateAnnuler);
                        }
                        if (!ok)
                            ok = SuiviCiterneManager::annulerReservation(id);
                        if (ok) {
                            charger();
                            setStatus(QString("Réservation du %1 annulée.").arg(jourStr));
                            dlg->accept();
                        } else {
                            QMessageBox::warning(dlg, "Erreur", "Impossible d'annuler cette réservation.");
                        }
                    }
                });
                table->setCellWidget(row, 4, btnAnn);
            } else {
                table->setItem(row, 4, new QTableWidgetItem("-"));
            }

            // Coloriser
            QString actionLow = action.toLower();
            QColor bg;
            if (actionLow.contains("reserv")) bg = QColor(227,242,253);
            else if (actionLow.contains("annul")) bg = QColor(255,235,238);
            else if (actionLow.contains("nettoy")) bg = QColor(255,243,224);
            else if (actionLow.contains("archiv")) bg = QColor(220,220,220);
            else if (actionLow.contains("panne")) bg = QColor(255,205,210);
            if (bg.isValid())
                for (int col = 0; col < 4; ++col)
                    if (table->item(row, col))
                        table->item(row, col)->setBackground(QBrush(bg));
        }
    }
    if (table->rowCount() == 0) {
        // Verifier si la table existe et contient des donnees
        QSqlQuery qCount;
        qCount.prepare("SELECT COUNT(*) FROM citerne_historique WHERE id_citerne=:id");
        qCount.bindValue(":id", id);
        qCount.exec();
        int total = qCount.next() ? qCount.value(0).toInt() : -1;

        table->insertRow(0);
        QString msg = (total == 0)
                          ? "Aucune action enregistree pour cette citerne."
                          : QString("Erreur lecture historique (total=%1). Verifiez la table Oracle.").arg(total);
        auto* it = new QTableWidgetItem(msg);
        it->setTextAlignment(Qt::AlignCenter);
        table->setItem(0, 0, it);
        table->setSpan(0, 0, 1, 4);
    }
    table->resizeColumnsToContents();
    lay->addWidget(table);

    QHBoxLayout* blay = new QHBoxLayout;

    // Bouton Export PDF rapport de panne (si citerne en panne)
    if (c.etat == EtatCiterne::EnPanne) {
        QPushButton* btnPdf = new QPushButton("📄 Export PDF Rapport Panne");
        btnPdf->setStyleSheet(
            "QPushButton{background:#E65100;color:white;border-radius:6px;padding:8px 16px;font-weight:bold;}"
            "QPushButton:hover{background:#BF360C;}");
        connect(btnPdf, &QPushButton::clicked, dlg, [this, id, &c, dlg]() {
            // Lire le rapport depuis citerne_rapport_panne
            QString rapportDetail;
            QSqlQuery qRap;
            qRap.prepare("SELECT contenu FROM "
                         "(SELECT contenu FROM citerne_rapport_panne "
                         " WHERE id_citerne=:id ORDER BY date_rapport DESC) "
                         "WHERE ROWNUM=1");
            qRap.bindValue(":id", id);
            if (qRap.exec() && qRap.next())
                rapportDetail = qRap.value(0).toString();

            if (rapportDetail.isEmpty()) {
                QMessageBox::information(dlg, "Rapport",
                                         "Aucun rapport de panne enregistre pour cette citerne.");
                return;
            }

            QString path = QFileDialog::getSaveFileName(dlg, "Exporter PDF",
                                                        QDir::homePath() + "/rapport_panne_" + c.nom + ".pdf", "PDF (*.pdf)");
            if (path.isEmpty()) return;

            QPrinter pr(QPrinter::HighResolution);
            pr.setOutputFormat(QPrinter::PdfFormat);
            pr.setOutputFileName(path);
            pr.setPageSize(QPageSize::A4);
            pr.setPageMargins(QMarginsF(15,15,15,15), QPageLayout::Millimeter);

            // Parser sections du rapport
            QStringList lignes = rapportDetail.split("\n");
            QString citerne,datePanne,type,gravite,desc,actions,interv,reco;
            QString sec;
            for (const QString& l : lignes) {
                QString t = l.trimmed();
                if (t.startsWith("Citerne"))         citerne   = t.mid(t.indexOf(":")+1).trimmed();
                else if (t.startsWith("Date panne")) datePanne = t.mid(t.indexOf(":")+1).trimmed();
                else if (t.startsWith("Type"))       type      = t.mid(t.indexOf(":")+1).trimmed();
                else if (t.startsWith("Gravite"))    gravite   = t.mid(t.indexOf(":")+1).trimmed();
                else if (t.contains("DESCRIPTION"))  sec = "desc";
                else if (t.contains("ACTIONS"))      sec = "act";
                else if (t.contains("INTERVENTION")) sec = "int";
                else if (t.contains("RECOMMAND"))    sec = "reco";
                else if (!t.startsWith("===") && !t.startsWith("--") && !t.isEmpty()) {
                    if (sec=="desc") desc    += t + "\n";
                    else if (sec=="act")  actions += t + "\n";
                    else if (sec=="int")  interv  += t + "\n";
                    else if (sec=="reco") reco    += t + "\n";
                }
            }

            QString html =
                "<html><head><meta charset='utf-8'>"
                "<style>"
                "body{font-family:Arial,sans-serif;font-size:13pt;margin:0;padding:0;}"
                ".hdr{background:#556B2F;color:#fff;text-align:center;padding:24px;}"
                ".hdr h1{font-size:22pt;margin:0;}"
                ".hdr p{font-size:11pt;margin:6px 0 0;opacity:0.85;}"
                ".body{padding:20px 24px;}"
                "table{width:100%;border-collapse:collapse;margin:14px 0;font-size:11pt;}"
                "th{background:#556B2F;color:#fff;padding:8px;text-align:left;}"
                "td{padding:7px 10px;border:1px solid #C5D5A0;color:#212529;}"
                "tr:nth-child(even) td{background:#F1F8EE;}"
                ".st{font-size:12pt;font-weight:bold;color:#556B2F;border-bottom:2px solid #556B2F;padding-bottom:4px;margin:16px 0 6px;}"
                ".sc{font-size:12pt;padding:10px;background:#F1F8F4;border-left:4px solid #556B2F;white-space:pre-wrap;}"
                ".ft{text-align:center;margin-top:24px;border-top:2px solid #556B2F;padding-top:8px;color:#556B2F;font-size:10pt;}"
                "</style></head><body>"
                "<div class='hdr'><h1>RAPPORT DE PANNE</h1><p>ZitounaTech - Gestion Equipements</p></div>"
                "<div class='body'><table>"
                "<tr><th>Citerne</th><td>" + citerne.toHtmlEscaped() + "</td>"
                                            "<th>Date panne</th><td>" + datePanne.toHtmlEscaped() + "</td></tr>"
                                              "<tr><th>Type</th><td>" + type.toHtmlEscaped() + "</td>"
                                         "<th>Gravite</th><td>" + gravite.toHtmlEscaped() + "</td></tr>"
                                            "</table>"
                                            "<div class='st'>Description</div><div class='sc'>" + desc.trimmed().toHtmlEscaped() + "</div>"
                                                   "<div class='st'>Actions prises</div><div class='sc'>" + actions.trimmed().toHtmlEscaped() + "</div>"
                                                      "<div class='st'>Intervention requise</div><div class='sc'>" + interv.trimmed().toHtmlEscaped() + "</div>"
                                                     "<div class='st'>Recommandation</div><div class='sc'>" + reco.trimmed().toHtmlEscaped() + "</div>"
                                                   "<div class='ft'>ZitounaTech - " + QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm") + "</div>"
                                                                              "</div></body></html>";

            QTextDocument doc;
            doc.setHtml(html);
            doc.print(&pr);
            QDesktopServices::openUrl(QUrl::fromLocalFile(path));
        });
        blay->addWidget(btnPdf);
    }

    blay->addStretch();
    QPushButton* btnF = new QPushButton("Fermer");
    btnF->setStyleSheet(
        "QPushButton{background:#546E7A;color:white;border-radius:6px;padding:8px 24px;font-weight:bold;}"
        "QPushButton:hover{background:#37474F;}");
    connect(btnF, &QPushButton::clicked, dlg, &QDialog::accept);
    blay->addWidget(btnF);
    lay->addLayout(blay);

    dlg->exec();
    dlg->deleteLater();
}

// ─────────────────────────────────────────────
//  Archiver
// ─────────────────────────────────────────────
void SuiviCiterneWidget::onArchiver()
{
    int id = getIdSelectionne();
    if (id < 0) return;
    SuiviCiterne c = getCiterneSelectionnee();
    if (QMessageBox::question(this, "Archiver",
                              QString("Archiver '%1' ?").arg(c.nom)) == QMessageBox::Yes) {
        if (SuiviCiterneManager::archiverCiterne(id)) {
            charger();
            setStatus(QString("'%1' archivée.").arg(c.nom));
        }
    }
}

// ─────────────────────────────────────────────
//  En panne (liaison avec DialogRapportPanne)
// ─────────────────────────────────────────────
void SuiviCiterneWidget::onMettreEnPanne()
{
    int id = getIdSelectionne();
    if (id < 0) return;
    SuiviCiterne c = getCiterneSelectionnee();

    DialogRapportPanne dlg(id, c.nom, this);
    if (dlg.exec() == QDialog::Accepted && dlg.doitSauvegarder()) {
        if (SuiviCiterneManager::changerEtat(id, EtatCiterne::EnPanne)) {
            charger();
            setStatus(QString("'%1' marquée En panne. Rapport enregistré.").arg(c.nom));
        }
    }
}

// ─────────────────────────────────────────────
//  Filtres
// ─────────────────────────────────────────────
void SuiviCiterneWidget::onFiltreEtat(int idx)
{
    QString filtre = m_comboEtat->itemData(idx).toString();
    if (filtre.isEmpty()) { charger(); return; }
    QList<SuiviCiterne> res;
    for (const SuiviCiterne& c : m_citernes)
        if (SuiviCiterne::etatVersTexte(c.etat).contains(filtre, Qt::CaseInsensitive))
            res.append(c);
    afficherCiternes(res);
}

void SuiviCiterneWidget::onFiltreDate()
{
    QDate d = m_filterDate->date();

    // Jour de nettoyage : afficher toutes les citernes avec etat nettoyage
    if (d.dayOfWeek() == 3 || d.dayOfWeek() == 7) {
        QList<SuiviCiterne> liste = SuiviCiterneManager::listerToutesCiternes();
        for (SuiviCiterne& c : liste) {
            if (c.etat != EtatCiterne::EnPanne &&
                c.etat != EtatCiterne::EnReparation &&
                c.etat != EtatCiterne::Archivee)
                c.etat = EtatCiterne::EnNettoyage;
        }
        afficherCiternes(liste);
        setStatus(QString("Le %1 est un jour de nettoyage — aucune reservation possible.")
                      .arg(d.toString("dddd dd/MM/yyyy")), true);
        return;
    }

    // Autre jour : afficher TOUTES les citernes avec leur etat ce jour-la
    QList<SuiviCiterne> toutesAvecEtat = SuiviCiterneManager::etatToutesCiternesPourDate(d);
    afficherCiternes(toutesAvecEtat);

    int nbDispo = 0;
    for (const SuiviCiterne& c : toutesAvecEtat)
        if (c.etat == EtatCiterne::Disponible) nbDispo++;

    if (nbDispo == 0)
        setStatus(QString("Le %1 : aucune citerne disponible.")
                      .arg(d.toString("dddd dd/MM/yyyy")), true);
    else
        setStatus(QString("Le %1 : %2 citerne(s) disponible(s) sur %3.")
                      .arg(d.toString("dddd dd/MM/yyyy"))
                      .arg(nbDispo)
                      .arg(toutesAvecEtat.size()));
}

void SuiviCiterneWidget::onToutAfficher()
{
    m_comboEtat->setCurrentIndex(0);
    m_searchEdit->clear();
    charger();
    setStatus(QString("%1 citerne(s).").arg(m_citernes.size()));
}

void SuiviCiterneWidget::onSearchChanged(const QString& text)
{
    QString t = text.trimmed();
    if (t.isEmpty()) { charger(); return; }
    bool isNum = false;
    double cap = t.toDouble(&isNum);
    for (int row = 0; row < m_table->rowCount(); ++row) {
        bool match = false;
        if (auto* it = m_table->item(row, COL_NOM))
            if (it->text().contains(t, Qt::CaseInsensitive)) match = true;
        if (auto* it = m_table->item(row, COL_ETAT))
            if (it->text().contains(t, Qt::CaseInsensitive)) match = true;
        if (isNum) {
            if (auto* it = m_table->item(row, COL_CAP)) {
                double v = it->text().remove(" L").toDouble();
                if (qAbs(v - cap) <= cap * 0.1 + 1) match = true;
            }
        }
        m_table->setRowHidden(row, !match);
    }
}

// ─────────────────────────────────────────────
//  Vérification automatique quotidienne
// ─────────────────────────────────────────────
void SuiviCiterneWidget::verifierDisponibiliteAutomatique()
{
    QDate today = QDate::currentDate();
    int dow = today.dayOfWeek(); // 1=Lun..7=Dim
    bool changed = false;

    // Cas A : Mercredi(3) ou Dimanche(7) → nettoyage de TOUTES les citernes
    if (dow == 3 || dow == 7) {
        QSqlQuery q;
        q.exec("SELECT id FROM citerne WHERE UPPER(NVL(etat,'DISPONIBLE')) "
               "NOT IN ('ARCHIVEE','EN PANNE','EN REPARATION')");
        while (q.next()) {
            QSqlQuery upd;
            upd.prepare("UPDATE citerne SET etat='En nettoyage', nb_utilisations=0, "
                        "date_nettoyage_prevu=:dn, date_disponible_prevu=:dd, "
                        "reserve_du=NULL, reserve_au=NULL WHERE id=:id");
            upd.bindValue(":dn", today);
            upd.bindValue(":dd", today.addDays(1));
            upd.bindValue(":id", q.value(0).toInt());
            if (upd.exec()) changed = true;
        }
    }
    // Cas B : Jeudi(4) ou Lundi(1) → disponible après nettoyage
    else if (dow == 4 || dow == 1) {
        QSqlQuery q;
        q.exec("SELECT id FROM citerne WHERE UPPER(NVL(etat,'DISPONIBLE'))='EN NETTOYAGE'");
        while (q.next()) {
            QSqlQuery upd;
            upd.prepare("UPDATE citerne SET etat='Disponible', "
                        "date_nettoyage_prevu=NULL, date_disponible_prevu=NULL, "
                        "dernier_nettoyage=SYSDATE WHERE id=:id");
            upd.bindValue(":id", q.value(0).toInt());
            if (upd.exec()) changed = true;
        }
    }
    // Cas C : Autre jour → gérer reservations du jour
    else {
        // C1 : Citerne avec reserve_du = aujourd'hui → Réservée + incrément
        QSqlQuery q1;
        q1.prepare("SELECT id FROM citerne WHERE TRUNC(reserve_du)=:today "
                   "AND UPPER(NVL(etat,'DISPONIBLE'))='DISPONIBLE'");
        q1.bindValue(":today", today);
        q1.exec();
        while (q1.next()) {
            QSqlQuery upd;
            upd.prepare("UPDATE citerne SET etat='Reservee', nb_utilisations=nb_utilisations+1 "
                        "WHERE id=:id");
            upd.bindValue(":id", q1.value(0).toInt());
            if (upd.exec()) changed = true;
        }
        // C2 : Citerne Réservée dont reserve_au < aujourd'hui → Disponible
        QSqlQuery q2;
        q2.prepare("SELECT id FROM citerne WHERE UPPER(NVL(etat,'DISPONIBLE'))='RESERVEE' "
                   "AND reserve_au IS NOT NULL AND TRUNC(reserve_au) < :today");
        q2.bindValue(":today", today);
        q2.exec();
        while (q2.next()) {
            QSqlQuery upd;
            upd.prepare("UPDATE citerne SET etat='Disponible', "
                        "reserve_du=NULL, reserve_au=NULL WHERE id=:id");
            upd.bindValue(":id", q2.value(0).toInt());
            if (upd.exec()) changed = true;
        }
    }
    if (changed) charger();
}

void SuiviCiterneWidget::onRemettreDisponible()
{
    int id = getIdSelectionne();
    if (id < 0) return;
    SuiviCiterne c = getCiterneSelectionnee();

    QString msg = (c.etat == EtatCiterne::Archivee)
                      ? QString("Désarchiver '%1' et la remettre Disponible ?").arg(c.nom)
                      : QString("La reparation de '%1' est terminee ? Elle repassera a Disponible.").arg(c.nom);

    if (QMessageBox::question(this, "Remettre Disponible", msg) != QMessageBox::Yes)
        return;

    QSqlQuery q;
    q.prepare("UPDATE citerne SET etat='Disponible', nb_utilisations=0, "
              "reserve_du=NULL, reserve_au=NULL WHERE id=:id");
    q.bindValue(":id", id);
    if (q.exec() && q.numRowsAffected() > 0) {
        QSqlQuery h;
        h.prepare("INSERT INTO citerne_historique(id,id_citerne,action,detail) "
                  "SELECT NVL(MAX(id), 0) + 1, :cit, 'Remise en service', 'Remise Disponible' FROM citerne_historique");
        h.bindValue(":cit", id);
        h.exec();
        charger();
        setStatus(QString("'%1' remise Disponible.").arg(c.nom));
    } else {
        setStatus("Erreur lors de la remise en service.", true);
    }
}
