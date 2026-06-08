#include "equipementaichat.h"
#include <QHBoxLayout>
#include <QScrollBar>
#include <QTimer>
#include <QFrame>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QDate>
#include <QKeyEvent>
#include <QApplication>
#include <QSizePolicy>

// ─────────────────────────────────────────────
//  Questions rapides prédéfinies
// ─────────────────────────────────────────────
const QStringList EquipementAiChat::QUESTIONS_RAPIDES = {
    "Quels equipements sont en panne ?",
    "Combien de citernes sont disponibles ?",
    "Quel equipement coute le plus ?",
    "Quelles citernes ont besoin de nettoyage ?",
    "Quelles reservations sont en cours ?",
    "Donne-moi un resume de l'etat du parc",
    "Quel est le stock actuel ?"
};

// ─────────────────────────────────────────────
//  Constructeur
// ─────────────────────────────────────────────
EquipementAiChat::EquipementAiChat(QWidget* parent)
    : QWidget(parent)
{
    setupUI();
}

void EquipementAiChat::initialiser(const QString& apiKey)
{
    m_ai = new AIManager(this);
    m_ai->setApiKey(apiKey);

    connect(m_ai, &AIManager::reponseRecue,    this, &EquipementAiChat::onReponseRecue);
    connect(m_ai, &AIManager::erreurRecue,     this, &EquipementAiChat::onErreurRecue);
    connect(m_ai, &AIManager::chargementDebut, this, &EquipementAiChat::onChargementDebut);
    connect(m_ai, &AIManager::chargementFin,   this, &EquipementAiChat::onChargementFin);

    // Message de bienvenue
    ajouterBulleMessage(
        "Bonjour ! Je suis votre assistant IA pour la gestion des equipements ZitounaTech.\n\n"
        "Posez-moi des questions comme :\n"
        "- Quels equipements sont en panne ?\n"
        "- Combien de citernes sont disponibles ?\n"
        "- Quand nettoyer la Citerne Alpha ?\n"
        "- Quel equipement coute le plus ?",
        false
        );
}

// ─────────────────────────────────────────────
//  Construction de l'interface
// ─────────────────────────────────────────────
void EquipementAiChat::setupUI()
{
    QVBoxLayout* mainLay = new QVBoxLayout(this);
    mainLay->setSpacing(0);
    mainLay->setContentsMargins(0, 0, 0, 0);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    // ── En-tête ──────────────────────────────────────────
    QWidget* header = new QWidget;
    header->setStyleSheet("background: qlineargradient(x1:0,y1:0,x2:1,y2:0,"
                          "stop:0 #2E7D32, stop:1 #1565C0);"
                          "border-radius:10px 10px 0 0;");
    header->setFixedHeight(60);
    QHBoxLayout* headerLay = new QHBoxLayout(header);

    QLabel* titre = new QLabel("🤖  Assistant IA — Equipements ZitounaTech");
    titre->setStyleSheet("color:white;font-size:15px;font-weight:bold;");
    QLabel* sousTitre = new QLabel("Posez vos questions en francais");
    sousTitre->setStyleSheet("color:rgba(255,255,255,0.8);font-size:11px;");

    QVBoxLayout* titreLayout = new QVBoxLayout;
    titreLayout->setSpacing(2);
    titreLayout->addWidget(titre);
    titreLayout->addWidget(sousTitre);
    headerLay->addLayout(titreLayout);
    headerLay->addStretch();

    m_statusLabel = new QLabel;
    m_statusLabel->setStyleSheet("color:rgba(255,255,255,0.9);font-size:12px;");
    headerLay->addWidget(m_statusLabel);
    mainLay->addWidget(header);

    // ── Zone de questions rapides ─────────────────────────
    // Zone questions rapides avec scroll horizontal
    QWidget* quickWidget = new QWidget;
    quickWidget->setFixedHeight(46);
    quickWidget->setStyleSheet("background:#F8FFF8;border-bottom:1px solid #e0e0e0;");
    QHBoxLayout* quickOuterLay = new QHBoxLayout(quickWidget);
    quickOuterLay->setContentsMargins(10, 4, 10, 4);
    quickOuterLay->setSpacing(6);

    QLabel* quickLabel = new QLabel("Questions rapides :");
    quickLabel->setStyleSheet("font-size:11px;color:#555;font-weight:bold;white-space:nowrap;");
    quickLabel->setFixedWidth(130);
    quickOuterLay->addWidget(quickLabel);

    // Mettre les boutons dans un scroll horizontal
    QScrollArea* btnScroll = new QScrollArea;
    btnScroll->setFixedHeight(38);
    btnScroll->setFrameShape(QFrame::NoFrame);
    btnScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    btnScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    btnScroll->setStyleSheet("background:transparent;");

    QWidget* btnContainer = new QWidget;
    btnContainer->setStyleSheet("background:transparent;");
    QHBoxLayout* quickLay = new QHBoxLayout(btnContainer);
    quickLay->setContentsMargins(0, 2, 0, 2);
    quickLay->setSpacing(6);

    for (const QString& q : QUESTIONS_RAPIDES) {
        QPushButton* btn = new QPushButton(q);
        btn->setFixedHeight(28);
        btn->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        btn->setStyleSheet(
            "QPushButton{background:#E8F5E9;color:#2E7D32;border:1px solid #A5D6A7;"
            "border-radius:12px;padding:3px 10px;font-size:11px;white-space:nowrap;}"
            "QPushButton:hover{background:#C8E6C9;border-color:#66BB6A;}");
        btn->setCursor(Qt::PointingHandCursor);
        connect(btn, &QPushButton::clicked, [this, q]() { onQuestionRapide(q); });
        quickLay->addWidget(btn);
    }
    quickLay->addStretch();

    btnScroll->setWidget(btnContainer);
    btnScroll->setWidgetResizable(true);
    quickOuterLay->addWidget(btnScroll, 1);
    mainLay->addWidget(quickWidget);

    // ── Zone de chat ─────────────────────────────────────
    m_scroll = new QScrollArea;
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setStyleSheet("background:#F5F5F5;");
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_scroll->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_chatArea = new QWidget;
    m_chatArea->setStyleSheet("background:#F5F5F5;");
    m_chatArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_chatLayout = new QVBoxLayout(m_chatArea);
    m_chatLayout->setSpacing(10);
    m_chatLayout->setContentsMargins(12, 12, 12, 12);
    m_chatLayout->addStretch();

    m_scroll->setWidget(m_chatArea);
    mainLay->addWidget(m_scroll, 1);

    // ── Zone de saisie ────────────────────────────────────
    QWidget* inputWidget = new QWidget;
    inputWidget->setFixedHeight(62);
    inputWidget->setStyleSheet("background:white;border-top:1px solid #e0e0e0;"
                               "border-radius:0 0 10px 10px;");
    QHBoxLayout* inputLay = new QHBoxLayout(inputWidget);
    inputLay->setContentsMargins(12, 10, 12, 10);
    inputLay->setSpacing(8);

    m_input = new QLineEdit;
    m_input->setPlaceholderText("Posez votre question sur les equipements...");
    m_input->setFixedHeight(42);
    m_input->setStyleSheet(
        "QLineEdit{border:2px solid #e0e0e0;border-radius:20px;padding:8px 16px;"
        "font-size:13px;background:#FAFAFA;}"
        "QLineEdit:focus{border:2px solid #2E7D32;background:white;}");
    m_input->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_btnEnvoyer = new QPushButton("Envoyer");
    m_btnEnvoyer->setFixedSize(100, 42);
    m_btnEnvoyer->setStyleSheet(
        "QPushButton{background:#2E7D32;color:white;border-radius:20px;"
        "padding:6px 16px;font-weight:bold;font-size:13px;}"
        "QPushButton:hover{background:#1B5E20;}"
        "QPushButton:disabled{background:#ccc;color:#888;}");

    inputLay->addWidget(m_input);
    inputLay->addWidget(m_btnEnvoyer);
    mainLay->addWidget(inputWidget);

    // Connexions
    connect(m_btnEnvoyer, &QPushButton::clicked, this, &EquipementAiChat::onEnvoyer);
    connect(m_input, &QLineEdit::returnPressed,  this, &EquipementAiChat::onEnvoyer);
}

// ─────────────────────────────────────────────
//  Ajouter une bulle de message dans le chat
// ─────────────────────────────────────────────
void EquipementAiChat::ajouterBulleMessage(const QString& texte, bool estUtilisateur)
{
    QWidget* bulle = new QWidget;
    QHBoxLayout* bulleRow = new QHBoxLayout(bulle);
    bulleRow->setContentsMargins(0, 0, 0, 0);
    bulleRow->setSpacing(8);

    QLabel* msgLabel = new QLabel(texte);
    msgLabel->setWordWrap(true);
    msgLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    msgLabel->setMaximumWidth(500);
    msgLabel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);

    if (estUtilisateur) {
        // Bulle utilisateur - droite, vert
        msgLabel->setStyleSheet(
            "background:#2E7D32;color:white;border-radius:18px 18px 4px 18px;"
            "padding:12px 16px;font-size:13px;");
        bulleRow->addStretch();
        bulleRow->addWidget(msgLabel);

        // Avatar utilisateur
        QLabel* avatar = new QLabel("👤");
        avatar->setStyleSheet("font-size:20px;");
        avatar->setFixedSize(32, 32);
        avatar->setAlignment(Qt::AlignCenter);
        bulleRow->addWidget(avatar);
    } else {
        // Bulle IA - gauche, blanc
        QLabel* avatar = new QLabel("🤖");
        avatar->setStyleSheet("font-size:20px;");
        avatar->setFixedSize(32, 32);
        avatar->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
        bulleRow->addWidget(avatar);

        msgLabel->setStyleSheet(
            "background:white;color:#212529;border-radius:18px 18px 18px 4px;"
            "padding:12px 16px;font-size:13px;"
            "border:1px solid #e0e0e0;");
        bulleRow->addWidget(msgLabel);
        bulleRow->addStretch();
    }

    // Insérer avant le stretch final
    m_chatLayout->insertWidget(m_chatLayout->count() - 1, bulle);

    // Scroll vers le bas
    QTimer::singleShot(50, [this]() {
        m_scroll->verticalScrollBar()->setValue(
            m_scroll->verticalScrollBar()->maximum());
    });
}

// ─────────────────────────────────────────────
//  Construire le contexte Oracle pour l'IA
// ─────────────────────────────────────────────
QString EquipementAiChat::construireContexte() const
{
    QString ctx;
    ctx += "=== CITERNES ===\n" + lireCiternes() + "\n";
    ctx += "=== EQUIPEMENTS ===\n" + lireEquipements() + "\n";
    ctx += "=== STOCK ===\n" + lireStock() + "\n";
    ctx += QString("=== DATE ACTUELLE === %1\n").arg(QDate::currentDate().toString("dd/MM/yyyy"));
    return ctx;
}

QString EquipementAiChat::lireCiternes() const
{
    QString result;
    QSqlQuery q;
    q.exec(R"(
        SELECT id, nom, capacite, NVL(volume_actuel,0),
               nb_utilisations, NVL(etat,'Disponible'),
               reserve_du, reserve_au,
               date_nettoyage_prevu, date_disponible_prevu
        FROM citerne
        ORDER BY id
    )");
    while (q.next()) {
        result += QString("- Citerne ID:%1 | Nom:%2 | Capacite:%3L | Volume:%4L"
                          " | Utilisations:%5 | Etat:%6")
                      .arg(q.value(0).toInt())
                      .arg(q.value(1).toString())
                      .arg(q.value(2).toDouble(), 0, 'f', 0)
                      .arg(q.value(3).toDouble(), 0, 'f', 0)
                      .arg(q.value(4).toInt())
                      .arg(q.value(5).toString());
        if (!q.value(6).isNull())
            result += QString(" | Reservee:%1 au %2")
                          .arg(q.value(6).toDate().toString("dd/MM/yyyy"))
                          .arg(q.value(7).toDate().toString("dd/MM/yyyy"));
        if (!q.value(8).isNull())
            result += QString(" | Nettoyage:%1 | DispoApres:%2")
                          .arg(q.value(8).toDate().toString("dd/MM/yyyy"))
                          .arg(q.value(9).toDate().toString("dd/MM/yyyy"));
        result += "\n";
    }
    return result.isEmpty() ? "Aucune citerne.\n" : result;
}

QString EquipementAiChat::lireEquipements() const
{
    QString result;
    QSqlQuery q;
    q.exec(R"(
        SELECT ID_EQUIPEMENT, NOM_REFERENCE, MODELE, MARQUE,
               TYPE_EQUIPEMENT, ETAT, COUT, DATE_AJOUT
        FROM EQUIPEMENT
        ORDER BY ID_EQUIPEMENT
    )");
    while (q.next()) {
        result += QString("- Equipement ID:%1 | Ref:%2 | Modele:%3 | Marque:%4"
                          " | Type:%5 | Etat:%6 | Cout:%7 DT | Ajout:%8\n")
                      .arg(q.value(0).toInt())
                      .arg(q.value(1).toString())
                      .arg(q.value(2).toString())
                      .arg(q.value(3).toString())
                      .arg(q.value(4).toString())
                      .arg(q.value(5).toString())
                      .arg(q.value(6).toDouble(), 0, 'f', 2)
                      .arg(q.value(7).toDate().toString("dd/MM/yyyy"));
    }
    return result.isEmpty() ? "Aucun equipement.\n" : result;
}

QString EquipementAiChat::lireStock() const
{
    QString result;
    QSqlQuery q;
    q.exec("SELECT * FROM STOCK ORDER BY ID_STOCK");
    while (q.next()) {
        QStringList parts;
        for (int i = 0; i < q.record().count(); ++i)
            parts << q.value(i).toString();
        result += "- " + parts.join(" | ") + "\n";
    }
    return result.isEmpty() ? "Stock vide.\n" : result;
}

// ─────────────────────────────────────────────
//  Slots
// ─────────────────────────────────────────────
void EquipementAiChat::onEnvoyer()
{
    if (!m_ai) {
        ajouterBulleMessage("Erreur : assistant non initialise (cle API manquante).", false);
        return;
    }

    QString question = m_input->text().trimmed();
    if (question.isEmpty()) return;

    m_input->clear();
    ajouterBulleMessage(question, true);

    QString contexte = construireContexte();
    m_ai->analyserCiternes(question, contexte);
}

void EquipementAiChat::onQuestionRapide(const QString& question)
{
    m_input->setText(question);
    onEnvoyer();
}

void EquipementAiChat::onReponseRecue(const QString& reponse)
{
    ajouterBulleMessage(reponse, false);
}

void EquipementAiChat::onErreurRecue(const QString& erreur)
{
    ajouterBulleMessage("Erreur : " + erreur, false);
}

void EquipementAiChat::onChargementDebut()
{
    m_btnEnvoyer->setEnabled(false);
    m_input->setEnabled(false);
    m_statusLabel->setText("L'IA reflechit...");
    ajouterBulleMessage("...", false);
}

void EquipementAiChat::onChargementFin()
{
    m_btnEnvoyer->setEnabled(true);
    m_input->setEnabled(true);
    m_input->setFocus();
    m_statusLabel->clear();

    // Supprimer la bulle "..."
    if (m_chatLayout->count() > 1) {
        QLayoutItem* item = m_chatLayout->itemAt(m_chatLayout->count() - 2);
        if (item && item->widget()) {
            QWidget* w = item->widget();
            m_chatLayout->removeWidget(w);
            w->deleteLater();
        }
    }
}
