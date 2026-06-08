#include "dialograpportpanne.h"
#include <QFileDialog>
#include <QTextStream>
#include <QFile>
#include <QPrinter>
#include <QTextDocument>
#include <QDesktopServices>
#include <QUrl>
#include <QRegularExpression>
#include <QTimer>
#include <QSqlQuery>
#include <QDate>
#include <QScrollBar>
#include <QGroupBox>
#include <QFormLayout>
#include <QMessageBox>
#include <QFrame>
#include <QSizePolicy>

// ─────────────────────────────────────────────
//  Questions guidées du chatbot
// ─────────────────────────────────────────────
const QStringList DialogRapportPanne::QUESTIONS = {
    "Bonjour ! Je vais vous aider à rédiger un rapport de panne complet.\n\nQuel type de problème avez-vous observé sur cette citerne ?",
    "Quels symptômes avez-vous remarqué ? (bruit anormal, fuite, odeur, corrosion...)",
    "À quel moment la panne a-t-elle été découverte ? (lors d'une inspection, pendant utilisation, lors du nettoyage...)",
    "Quelle est la gravité selon vous ?\n• Légère : citerne utilisable avec précaution\n• Moyenne : nécessite réparation rapide\n• Critique : hors service immédiat",
    "Des actions ont-elles déjà été prises ? (arrêt d'urgence, vidange, nettoyage...)",
    "Avez-vous besoin de pièces de remplacement ou d'un technicien spécialisé ?",
    "Informations supplémentaires à ajouter au rapport ? (sinon tapez 'Non')"
};

// ─────────────────────────────────────────────
//  Constructeur
// ─────────────────────────────────────────────
DialogRapportPanne::DialogRapportPanne(int idCiterne,
                                       const QString& nomCiterne,
                                       QWidget* parent)
    : QDialog(parent)
    , m_idCiterne(idCiterne)
    , m_nomCiterne(nomCiterne)
{
    setWindowTitle(QString("Rapport de Panne — %1").arg(nomCiterne));
    setMinimumSize(1000, 650);
    setModal(true);
    setupUI();
    setupChatbot();
}

// ─────────────────────────────────────────────
//  Construction de l'interface
// ─────────────────────────────────────────────
void DialogRapportPanne::setupUI()
{
    // Force thème clair — neutralise le dark theme global du projet
    setStyleSheet(
        "QDialog    { background:#f5f5f5; color:#212529; }"
        "QLabel     { color:#212529; background:transparent; }"
        "QLineEdit  { color:#212529; background:#ffffff; border:2px solid #e0e0e0; border-radius:18px; padding:6px 14px; font-size:13px; }"
        "QTextEdit  { color:#212529; background:#ffffff; border:1px solid #ddd; border-radius:5px; padding:5px; font-size:12px; }"
        "QComboBox  { color:#212529; background:#ffffff; border:1px solid #ddd; border-radius:5px; padding:5px; }"
        "QDateEdit  { color:#212529; background:#ffffff; border:1px solid #ddd; border-radius:5px; padding:5px; }"
        "QGroupBox  { color:#212529; }"
        "QScrollArea { background:#f5f5f5; }"
        "QPushButton { color:#212529; }"
        );
    QHBoxLayout* mainLay = new QHBoxLayout(this);
    mainLay->setSpacing(12);
    mainLay->setContentsMargins(12, 12, 12, 12);

    // ══════════════════════════════════════════
    //  PANNEAU GAUCHE : Formulaire
    // ══════════════════════════════════════════
    QWidget* leftPanel = new QWidget;
    leftPanel->setFixedWidth(420);
    leftPanel->setStyleSheet("background:white;border-radius:8px;");
    QVBoxLayout* leftLay = new QVBoxLayout(leftPanel);
    leftLay->setSpacing(10);
    leftLay->setContentsMargins(12, 12, 12, 12);

    // Titre formulaire
    QLabel* formTitre = new QLabel("📋 Formulaire de Rapport de Panne");
    formTitre->setStyleSheet(
        "font-size:14px;font-weight:bold;color:#C62828;"
        "background:#FFEBEE;border-radius:6px;padding:8px 12px;");
    leftLay->addWidget(formTitre);

    // Info citerne
    QLabel* infoLbl = new QLabel(QString("🛢 Citerne : %1  |  📅 Date : %2")
                                     .arg(m_nomCiterne)
                                     .arg(QDate::currentDate().toString("dd/MM/yyyy")));
    infoLbl->setStyleSheet("color:#555;font-size:12px;padding:4px 0;");
    leftLay->addWidget(infoLbl);

    // Formulaire
    QGroupBox* formBox = new QGroupBox("Informations de la panne");
    formBox->setStyleSheet(
        "QGroupBox{font-weight:bold;border:1px solid #FFCDD2;border-radius:6px;"
        "margin-top:6px;padding-top:10px;}"
        "QGroupBox::title{subcontrol-origin:margin;left:10px;color:#C62828;}");
    QFormLayout* form = new QFormLayout(formBox);
    form->setSpacing(10);
    form->setLabelAlignment(Qt::AlignRight);

    // Date panne
    m_datePanne = new QDateEdit(QDate::currentDate());
    m_datePanne->setDisplayFormat("dd/MM/yyyy");
    m_datePanne->setCalendarPopup(true);
    m_datePanne->setStyleSheet(
        "border:1px solid #ddd;border-radius:5px;padding:5px;");
    form->addRow("Date panne :", m_datePanne);

    // Type de panne
    m_comboPanne = new QComboBox;
    m_comboPanne->setStyleSheet(
        "border:1px solid #ddd;border-radius:5px;padding:5px;");
    m_comboPanne->addItems({
        "Fuite / Écoulement",
        "Corrosion / Rouille",
        "Problème d'étanchéité",
        "Dommage structurel",
        "Problème de valve / Robinet",
        "Contamination",
        "Problème électrique",
        "Autre"
    });
    form->addRow("Type de panne :", m_comboPanne);

    // Gravité
    m_comboGravite = new QComboBox;
    m_comboGravite->setStyleSheet(
        "border:1px solid #ddd;border-radius:5px;padding:5px;");
    m_comboGravite->addItems({"🟡 Légère", "🟠 Moyenne", "🔴 Critique"});
    form->addRow("Gravité :", m_comboGravite);

    // Description
    m_descEdit = new QTextEdit;
    m_descEdit->setPlaceholderText("Décrivez la panne en détail...");
    m_descEdit->setMaximumHeight(80);
    m_descEdit->setStyleSheet(
        "border:1px solid #ddd;border-radius:5px;padding:5px;font-size:12px;");
    form->addRow("Description :", m_descEdit);

    leftLay->addWidget(formBox);

    // Rapport final généré
    QLabel* rapportLbl = new QLabel("📄 Rapport final généré :");
    rapportLbl->setStyleSheet("font-weight:bold;color:#333;font-size:12px;");
    leftLay->addWidget(rapportLbl);

    m_rapportFinal = new QTextEdit;
    m_rapportFinal->setReadOnly(true);
    m_rapportFinal->setPlaceholderText(
        "Le rapport sera généré automatiquement après le chatbot...");
    m_rapportFinal->setStyleSheet(
        "border:1px solid #ddd;border-radius:5px;padding:8px;"
        "font-size:12px;background:#FAFAFA;font-family:monospace;");
    leftLay->addWidget(m_rapportFinal, 1);

    // Boutons
    QHBoxLayout* btnLay = new QHBoxLayout;
    m_btnGenerer = new QPushButton("⚙ Générer rapport");
    m_btnGenerer->setStyleSheet(
        "QPushButton{background:#1565C0;color:white;border-radius:6px;"
        "padding:8px 16px;font-weight:bold;}"
        "QPushButton:hover{background:#0D47A1;}");

    m_btnSauvegarder = new QPushButton("💾 Confirmer panne");
    m_btnSauvegarder->setStyleSheet(
        "QPushButton{background:#C62828;color:white;border-radius:6px;"
        "padding:8px 16px;font-weight:bold;}"
        "QPushButton:hover{background:#B71C1C;}");

    QPushButton* btnAnnuler = new QPushButton("Annuler");
    btnAnnuler->setStyleSheet(
        "QPushButton{border:1px solid #ccc;border-radius:6px;padding:8px 16px;}"
        "QPushButton:hover{background:#f5f5f5;}");

    m_btnExportPDF = new QPushButton("📄 Export PDF");
    m_btnExportPDF->setStyleSheet(
        "QPushButton{background:#E65100;color:white;border-radius:6px;"
        "padding:8px 14px;font-weight:bold;}"
        "QPushButton:hover{background:#BF360C;}");
    m_btnExportPDF->setEnabled(false);

    btnLay->addWidget(m_btnGenerer);
    btnLay->addWidget(m_btnSauvegarder);
    leftLay->addLayout(btnLay);

    QHBoxLayout* exportLay = new QHBoxLayout;
    exportLay->addWidget(m_btnExportPDF);
    exportLay->addWidget(btnAnnuler);
    leftLay->addLayout(exportLay);

    connect(m_btnGenerer,    &QPushButton::clicked, this, &DialogRapportPanne::onGenererRapport);
    connect(m_btnSauvegarder,&QPushButton::clicked, this, &DialogRapportPanne::onSauvegarder);
    connect(m_btnExportPDF,  &QPushButton::clicked, this, &DialogRapportPanne::exporterPDF);
    connect(btnAnnuler,      &QPushButton::clicked, this, &QDialog::reject);

    mainLay->addWidget(leftPanel);

    // ══════════════════════════════════════════
    //  PANNEAU DROIT : Chatbot
    // ══════════════════════════════════════════
    QWidget* rightPanel = new QWidget;
    rightPanel->setStyleSheet(
        "background:white;border-radius:8px;border:1px solid #e0e0e0;");
    QVBoxLayout* rightLay = new QVBoxLayout(rightPanel);
    rightLay->setSpacing(0);
    rightLay->setContentsMargins(0, 0, 0, 0);

    // Header chatbot
    QWidget* chatHeader = new QWidget;
    chatHeader->setFixedHeight(50);
    chatHeader->setStyleSheet(
        "background:qlineargradient(x1:0,y1:0,x2:1,y2:0,"
        "stop:0 #C62828,stop:1 #E53935);border-radius:8px 8px 0 0;");
    QHBoxLayout* chatHeaderLay = new QHBoxLayout(chatHeader);
    QLabel* chatTitre = new QLabel("🤖  Assistant Rapport de Panne");
    chatTitre->setStyleSheet("color:white;font-size:13px;font-weight:bold;");
    QLabel* chatSub = new QLabel("Je vous guide pour un rapport complet");
    chatSub->setStyleSheet("color:rgba(255,255,255,0.8);font-size:11px;");
    QVBoxLayout* chatTitreLay = new QVBoxLayout;
    chatTitreLay->setSpacing(1);
    chatTitreLay->addWidget(chatTitre);
    chatTitreLay->addWidget(chatSub);
    chatHeaderLay->addLayout(chatTitreLay);
    rightLay->addWidget(chatHeader);

    // Zone chat
    m_chatScroll = new QScrollArea;
    m_chatScroll->setWidgetResizable(true);
    m_chatScroll->setFrameShape(QFrame::NoFrame);
    m_chatScroll->setStyleSheet("background:#F5F5F5;");
    m_chatScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    m_chatArea = new QWidget;
    m_chatArea->setStyleSheet("background:#F5F5F5;");
    m_chatLayout = new QVBoxLayout(m_chatArea);
    m_chatLayout->setSpacing(10);
    m_chatLayout->setContentsMargins(12, 12, 12, 12);
    m_chatLayout->addStretch();

    m_chatScroll->setWidget(m_chatArea);
    rightLay->addWidget(m_chatScroll, 1);

    // Boutons réponses rapides
    m_quickBtns = new QWidget;
    m_quickBtns->setStyleSheet("background:#FAFAFA;border-top:1px solid #eee;");
    m_quickBtns->setVisible(false);
    QHBoxLayout* quickLay = new QHBoxLayout(m_quickBtns);
    quickLay->setContentsMargins(8, 6, 8, 6);
    quickLay->setSpacing(6);
    rightLay->addWidget(m_quickBtns);

    // Zone saisie
    QWidget* inputWidget = new QWidget;
    inputWidget->setFixedHeight(58);
    inputWidget->setStyleSheet(
        "background:white;border-top:1px solid #e0e0e0;border-radius:0 0 8px 8px;");
    QHBoxLayout* inputLay = new QHBoxLayout(inputWidget);
    inputLay->setContentsMargins(10, 8, 10, 8);
    inputLay->setSpacing(8);

    m_chatInput = new QLineEdit;
    m_chatInput->setPlaceholderText("Tapez votre réponse ici...");
    m_chatInput->setFixedHeight(38);
    m_chatInput->setStyleSheet(
        "QLineEdit{border:2px solid #e0e0e0;border-radius:18px;padding:6px 14px;font-size:13px;}"
        "QLineEdit:focus{border-color:#C62828;}");

    m_btnEnvoyer = new QPushButton("Envoyer");
    m_btnEnvoyer->setFixedSize(90, 38);
    m_btnEnvoyer->setStyleSheet(
        "QPushButton{background:#C62828;color:white;border-radius:18px;"
        "font-weight:bold;font-size:13px;}"
        "QPushButton:hover{background:#B71C1C;}");

    inputLay->addWidget(m_chatInput);
    inputLay->addWidget(m_btnEnvoyer);
    rightLay->addWidget(inputWidget);

    connect(m_btnEnvoyer, &QPushButton::clicked, this, &DialogRapportPanne::onEnvoyerReponse);
    connect(m_chatInput,  &QLineEdit::returnPressed, this, &DialogRapportPanne::onEnvoyerReponse);

    mainLay->addWidget(rightPanel, 1);
}

// ─────────────────────────────────────────────
//  Démarrer le chatbot
// ─────────────────────────────────────────────
void DialogRapportPanne::setupChatbot()
{
    QTimer::singleShot(400, this, [this]() {
        poserProchainQuestion();
    });
}

// ─────────────────────────────────────────────
//  Ajouter une bulle dans le chat
// ─────────────────────────────────────────────
void DialogRapportPanne::ajouterBulleChat(const QString& texte, bool estBot)
{
    QWidget* row = new QWidget;
    QHBoxLayout* rowLay = new QHBoxLayout(row);
    rowLay->setContentsMargins(0,0,0,0);
    rowLay->setSpacing(8);

    QLabel* msg = new QLabel(texte);
    msg->setWordWrap(true);
    msg->setMaximumWidth(340);
    msg->setTextInteractionFlags(Qt::TextSelectableByMouse);

    if (estBot) {
        QLabel* avatar = new QLabel("🤖");
        avatar->setFixedSize(28, 28);
        avatar->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
        msg->setStyleSheet(
            "background:white;border-radius:12px 12px 12px 3px;"
            "padding:10px 14px;font-size:12px;color:#212529;"
            "border:1px solid #e0e0e0;");
        rowLay->addWidget(avatar);
        rowLay->addWidget(msg);
        rowLay->addStretch();
    } else {
        msg->setStyleSheet(
            "background:#C62828;color:white;border-radius:12px 12px 3px 12px;"
            "padding:10px 14px;font-size:12px;");
        rowLay->addStretch();
        rowLay->addWidget(msg);
        QLabel* avatar = new QLabel("👤");
        avatar->setFixedSize(28, 28);
        avatar->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
        rowLay->addWidget(avatar);
    }

    m_chatLayout->insertWidget(m_chatLayout->count() - 1, row);

    QTimer::singleShot(50, [this]() {
        m_chatScroll->verticalScrollBar()->setValue(
            m_chatScroll->verticalScrollBar()->maximum());
    });
}

// ─────────────────────────────────────────────
//  Poser la prochaine question
// ─────────────────────────────────────────────
void DialogRapportPanne::poserProchainQuestion()
{
    // Vider les boutons rapides
    QLayoutItem* child;
    while ((child = m_quickBtns->layout()->takeAt(0)) != nullptr) {
        if (child->widget()) child->widget()->deleteLater();
        delete child;
    }
    m_quickBtns->setVisible(false);

    if (m_etapeChat >= QUESTIONS.size()) {
        // Toutes les questions répondues
        ajouterBulleChat(
            "✅ Merci ! J'ai toutes les informations nécessaires.\n\n"
            "Cliquez sur '⚙ Générer rapport' pour créer votre rapport de panne complet.", true);
        m_chatInput->setEnabled(false);
        m_btnEnvoyer->setEnabled(false);
        return;
    }

    ajouterBulleChat(QUESTIONS[m_etapeChat], true);

    // Proposer des réponses rapides selon l'étape
    QStringList suggestions;
    if (m_etapeChat == 0)
        suggestions = {"Fuite", "Corrosion", "Fissure", "Problème valve"};
    else if (m_etapeChat == 3)
        suggestions = {"🟡 Légère", "🟠 Moyenne", "🔴 Critique"};
    else if (m_etapeChat == 4)
        suggestions = {"Arrêt immédiat", "Vidange effectuée", "Aucune action"};
    else if (m_etapeChat == 5)
        suggestions = {"Oui technicien", "Oui pièces", "Non, déjà disponible"};
    else if (m_etapeChat == 6)
        suggestions = {"Non", "RAS"};

    if (!suggestions.isEmpty()) {
        m_quickBtns->setVisible(true);
        for (const QString& s : suggestions) {
            QPushButton* btn = new QPushButton(s);
            btn->setStyleSheet(
                "QPushButton{background:#FFEBEE;color:#C62828;border:1px solid #FFCDD2;"
                "border-radius:10px;padding:4px 10px;font-size:11px;}"
                "QPushButton:hover{background:#FFCDD2;}");
            btn->setCursor(Qt::PointingHandCursor);
            connect(btn, &QPushButton::clicked, [this, s]() { onQuestionRapide(s); });
            m_quickBtns->layout()->addWidget(btn);
        }
    }

    m_chatInput->setFocus();
}

// ─────────────────────────────────────────────
//  Envoyer une réponse
// ─────────────────────────────────────────────
void DialogRapportPanne::onEnvoyerReponse()
{
    QString reponse = m_chatInput->text().trimmed();
    if (reponse.isEmpty()) return;
    m_chatInput->clear();
    onQuestionRapide(reponse);
}

void DialogRapportPanne::onQuestionRapide(const QString& reponse)
{
    ajouterBulleChat(reponse, false);

    // Sauvegarder la réponse selon l'étape
    switch (m_etapeChat) {
    case 0: m_typePanne      = reponse; m_comboPanne->setCurrentText(reponse); break;
    case 1: m_symptomes      = reponse; break;
    case 2: /* moment */               break;
    case 3:
        m_gravite = reponse;
        if (reponse.contains("gère") || reponse.contains("ère") || reponse.contains("Légère"))
            m_comboGravite->setCurrentIndex(0);
        else if (reponse.contains("Moyenne") || reponse.contains("moyenne"))
            m_comboGravite->setCurrentIndex(1);
        else
            m_comboGravite->setCurrentIndex(2);
        break;
    case 4: m_actionsPrises  = reponse; break;
    case 5: m_pieceNecessaire= reponse; break;
    case 6:
        if (reponse.toLower() != "non" && reponse.toLower() != "ras")
            m_description += "\n" + reponse;
        break;
    }

    m_etapeChat++;

    // Réponse intermédiaire du bot
    QStringList acks = {
        "Je note. ",
        "Compris. ",
        "D'accord. ",
        "Enregistré. ",
        "Noté. "
    };
    QString ack = acks[m_etapeChat % acks.size()];

    // Construire description progressive
    if (!m_typePanne.isEmpty() && !m_symptomes.isEmpty())
        m_description = QString("Type : %1. Symptômes : %2.").arg(m_typePanne).arg(m_symptomes);

    QTimer::singleShot(400, this, [this]() {
        poserProchainQuestion();
    });
}

// ─────────────────────────────────────────────
//  Générer le rapport final
// ─────────────────────────────────────────────
void DialogRapportPanne::onGenererRapport()
{
    construireRapport();
}

void DialogRapportPanne::construireRapport()
{
    QString graviteStr = m_comboGravite->currentText().remove(QRegularExpression("^[^ ]+ "));
    QString typeStr    = m_comboPanne->currentText();
    QString dateStr    = m_datePanne->date().toString("dd/MM/yyyy");

    // Collecter toutes les infos du formulaire ET du chatbot
    QString descFinal = m_descEdit->toPlainText().trimmed();
    if (descFinal.isEmpty()) descFinal = m_description.trimmed();
    if (descFinal.isEmpty()) descFinal = "Non renseigne";

    QString sympFinal   = m_symptomes.trimmed().isEmpty()       ? "Non renseigne"            : m_symptomes;
    QString actFinal    = m_actionsPrises.trimmed().isEmpty()   ? "Aucune action mentionnee" : m_actionsPrises;
    QString pieceFinal  = m_pieceNecessaire.trimmed().isEmpty() ? "A evaluer"                : m_pieceNecessaire;

    QString rapport;
    rapport += "=======================================\n";
    rapport += "   RAPPORT DE PANNE - ZITOUNA TECH\n";
    rapport += "=======================================\n\n";
    rapport += QString("Citerne    : %1\n").arg(m_nomCiterne);
    rapport += QString("Date panne : %1\n").arg(dateStr);
    rapport += QString("Type       : %1\n").arg(typeStr);
    rapport += QString("Gravite    : %1\n").arg(graviteStr);
    rapport += "\n-- DESCRIPTION -----------------------\n";
    rapport += descFinal + "\n";
    if (sympFinal != "Non renseigne")
        rapport += "Symptomes : " + sympFinal + "\n";
    rapport += "\n-- ACTIONS PRISES --------------------\n";
    rapport += actFinal + "\n";
    rapport += "\n-- INTERVENTION REQUISE --------------\n";
    rapport += pieceFinal + "\n";
    rapport += "\n-- RECOMMANDATION --------------------\n";
    if (graviteStr.contains("Critique"))
        rapport += "URGENT : Mise hors service immediate.\n"
                   "Contacter un technicien dans les 24h.\n";
    else if (graviteStr.contains("Moyenne"))
        rapport += "Reparation recommandee sous 48-72h.\n";
    else
        rapport += "Planifier la reparation lors du prochain nettoyage.\n";
    rapport += "\n-- STATUT ----------------------------\n";
    rapport += "Etat : EN PANNE (hors service)\n";
    rapport += QString("Date rapport : %1\n").arg(
        QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm"));
    rapport += "\n=======================================\n";

    m_rapportFinal->setPlainText(rapport);

    // Activer les boutons d'export
    m_btnExportPDF->setEnabled(true);

    // Mettre a jour la description dans le formulaire
    if (m_descEdit->toPlainText().isEmpty() && !m_description.isEmpty())
        m_descEdit->setPlainText(m_description);
}

QString DialogRapportPanne::getRapportFinal() const
{
    return m_rapportFinal->toPlainText();
}

// ─────────────────────────────────────────────
//  Sauvegarder et confirmer la panne
// ─────────────────────────────────────────────
void DialogRapportPanne::onSauvegarder()
{
    if (m_rapportFinal->toPlainText().isEmpty())
        construireRapport();

    // Essayer de creer la table de rapports si elle n'existe pas
    QSqlQuery createTbl;
    createTbl.exec("CREATE TABLE citerne_rapport_panne ("
                   "id NUMBER PRIMARY KEY, "
                   "id_citerne NUMBER, "
                   "contenu CLOB, "
                   "date_rapport DATE DEFAULT SYSDATE)");
    createTbl.exec("CREATE SEQUENCE seq_rapport_panne "
                   "START WITH 1 INCREMENT BY 1 NOCACHE NOCYCLE");

    // Sauvegarder le rapport complet dans la table dediee
    QString rapportComplet = m_rapportFinal->toPlainText();
    QSqlQuery qRap;
    qRap.prepare("INSERT INTO citerne_rapport_panne(id, id_citerne, contenu) "
                 "SELECT NVL(MAX(id), 0) + 1, :cit, :contenu FROM citerne_rapport_panne");
    qRap.bindValue(":cit",     m_idCiterne);
    qRap.bindValue(":contenu", rapportComplet);
    Q_UNUSED(qRap.exec()); // rapportSave - unused for now

    // Aussi dans historique (resume court)
    QSqlQuery q;
    q.prepare("INSERT INTO citerne_historique(id, id_citerne, action, detail) "
              "SELECT NVL(MAX(id), 0) + 1, :cit, 'Rapport panne', :det FROM citerne_historique");
    q.bindValue(":cit", m_idCiterne);
    q.bindValue(":det", rapportComplet.left(290));
    q.exec();

    m_sauvegarder = true;
    accept();
}

// ─────────────────────────────────────────────
//  Export PDF
// ─────────────────────────────────────────────
void DialogRapportPanne::exporterPDF()
{
    construireRapport();
    QString rapportTexte = m_rapportFinal->toPlainText();
    if (rapportTexte.isEmpty()) {
        QMessageBox::warning(this, "Export PDF", "Generez d'abord le rapport.");
        return;
    }

    QString defaultName = QString("rapport_panne_%1_%2.pdf")
                              .arg(m_nomCiterne).replace(" ", "_")
                              .arg(QDate::currentDate().toString("yyyyMMdd"));

    QString path = QFileDialog::getSaveFileName(
        this, "Exporter en PDF",
        QDir::homePath() + "/" + defaultName, "PDF (*.pdf)");
    if (path.isEmpty()) return;

    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(path);
    printer.setPageSize(QPageSize::A4);
    printer.setPageMargins(QMarginsF(15,15,15,15), QPageLayout::Millimeter);
    printer.setResolution(150);

    // Parser le rapport texte en sections
    QStringList lignes = rapportTexte.split("\n");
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
        "body{font-family:Arial,sans-serif;font-size:13pt;margin:0;padding:0;color:#212529;}"
        ".header{text-align:center;background:#556B2F;color:white;padding:28px 20px;}"
        ".header h1{font-size:24pt;margin:0;letter-spacing:2px;}"
        ".header p{font-size:12pt;margin:8px 0 0;opacity:0.85;}"
        ".body{padding:24px 28px;}"
        ".info{width:100%;border-collapse:collapse;margin:14px 0;font-size:13pt;}"
        ".info td{padding:8px 12px;border-bottom:1px solid #e8f0e0;}"
        ".info td:first-child{font-weight:bold;color:#556B2F;width:160px;}"
        ".sec-title{font-size:13pt;font-weight:bold;color:#556B2F;"
        "border-bottom:2px solid #556B2F;padding-bottom:5px;margin:18px 0 8px;}"
        ".sec-content{font-size:12pt;line-height:1.8;padding:10px 14px;"
        "background:#F1F8F4;border-left:4px solid #556B2F;white-space:pre-wrap;}"
        ".footer{text-align:center;margin-top:28px;border-top:2px solid #556B2F;"
        "padding-top:10px;color:#556B2F;font-size:10pt;}"
        "</style></head><body>"
        "<div class='header'><h1>RAPPORT DE PANNE</h1>"
        "<p>ZitounaTech — Gestion des Equipements</p></div>"
        "<div class='body'>"
        "<table class='info'>"
        "<tr><td>Citerne</td><td>" + citerne.toHtmlEscaped() + "</td></tr>"
                                    "<tr><td>Date panne</td><td>" + datePanne.toHtmlEscaped() + "</td></tr>"
                                      "<tr><td>Type</td><td>" + type.toHtmlEscaped() + "</td></tr>"
                                 "<tr><td>Gravite</td><td>" + gravite.toHtmlEscaped() + "</td></tr>"
                                    "</table>"
                                    "<div class='sec-title'>Description</div>"
                                    "<div class='sec-content'>" + desc.trimmed().toHtmlEscaped() + "</div>"
                                           "<div class='sec-title'>Actions prises</div>"
                                           "<div class='sec-content'>" + actions.trimmed().toHtmlEscaped() + "</div>"
                                              "<div class='sec-title'>Intervention requise</div>"
                                              "<div class='sec-content'>" + interv.trimmed().toHtmlEscaped() + "</div>"
                                             "<div class='sec-title'>Recommandation</div>"
                                             "<div class='sec-content'>" + reco.trimmed().toHtmlEscaped() + "</div>"
                                           "<div class='footer'>ZitounaTech — " +
        QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm") +
        "</div></div></body></html>";

    QTextDocument doc;
    doc.setHtml(html);
    doc.print(&printer);

    if (QMessageBox::question(this, "Export PDF",
                              QString("PDF cree :\n%1\n\nOuvrir ?").arg(path)) == QMessageBox::Yes)
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}
