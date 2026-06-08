// ═══════════════════════════════════════════════════════════════════════════════
//
//  PATCH D'INTÉGRATION — Équipement + Citerne
//
//  Ce fichier contient UNIQUEMENT les parties à ajouter/modifier dans
//  le mainwindow.cpp de l'équipe (version A).
//
//  INSTRUCTIONS D'INTÉGRATION :
//  ─────────────────────────────────────────────────────────────────────────────
//
//  1. MAINWINDOW.H  →  Remplacer par mainwindow_merged.h (déjà fourni).
//
//  2. MAINWINDOW.CPP — Ajouter les includes suivants en haut du fichier,
//     après les includes existants :
//
//       #include "connection.h"
//       #include "suiviciternewidget.h"
//       #include "suiviciterne.h"
//       #include "dialogajoutciterne.h"
//       #include "equipementaichat.h"
//       #include "envloader.h"
//       #include "recruitmentwidget.h"
//       #include "planningwidget.h"
//
//  3. MAINWINDOW.CPP — Dans setupEquipmentModule(), ajouter à la FIN
//     de la fonction (juste avant la fermeture `}`) les blocs suivants :
//
//       A) Le bouton "Ajouter Citerne" (voir section BOUTON_CITERNE ci-dessous)
//       B) Les appels setupSuiviCiterneTab() et setupEquipementAiTab()
//       C) La connexion signal currentChanged pour rechargement citerne
//
//  4. MAINWINDOW.CPP — Ajouter à la FIN du fichier les deux nouvelles
//     fonctions : setupSuiviCiterneTab() et setupEquipementAiTab()
//     (voir sections NOUVELLES_FONCTIONS ci-dessous).
//
// ═══════════════════════════════════════════════════════════════════════════════


// ─────────────────────────────────────────────────────────────────────────────
// SECTION A : FIN DE setupEquipmentModule()
//
// Localiser dans ton mainwindow.cpp (version A) la fin de setupEquipmentModule().
// Elle se termine probablement par :
//
//     setupEquipmentExportMenu();
//     initialiserStatistiquesEquipement();
//     connect(ui->ProductsTab, &QTabWidget::currentChanged, ...);
// }
//
// Remplacer la partie finale (à partir de initialiserStatistiquesEquipement)
// par le bloc suivant :
// ─────────────────────────────────────────────────────────────────────────────

/*
    setupEquipmentExportMenu();

    // ── Bouton "Ajouter Citerne" : injecté à gauche de cancelBtn_3 ────
    {
        auto *btnCiterne = new QPushButton(QStringLiteral("Ajouter Citerne"));
        btnCiterne->setStyleSheet(
            QStringLiteral("QPushButton{background:#1565C0;color:white;border-radius:6px;"
                           "padding:8px 18px;font-weight:bold;font-size:13px;}"
                           "QPushButton:hover{background:#0D47A1;}"));
        btnCiterne->setToolTip(tr("Ajouter une nouvelle citerne d'huile d'olive"));

        if (ui->cancelBtn_3 && ui->cancelBtn_3->parentWidget()) {
            QHBoxLayout *btnLay = qobject_cast<QHBoxLayout*>(
                ui->cancelBtn_3->parentWidget()->layout());
            if (btnLay) {
                int pos = btnLay->indexOf(ui->cancelBtn_3);
                if (pos >= 0)
                    btnLay->insertWidget(pos, btnCiterne);
                else
                    btnLay->insertWidget(0, btnCiterne);
            }
        }

        connect(btnCiterne, &QPushButton::clicked, this, [this]() {
            DialogAjoutCiterne dlg(this);
            if (dlg.exec() != QDialog::Accepted) return;

            // Générer le prochain numéro automatiquement
            QSqlQuery seqQ;
            int nextNum = 1;
            if (seqQ.exec("SELECT NVL(MAX(id), 0) + 1 FROM citerne") && seqQ.next())
                nextNum = seqQ.value(0).toInt();

            // Nom auto : Citerne-N (Marque Modele)
            QString marque = dlg.marque();
            QString modele = dlg.modele();
            QString nomAuto = QString("Citerne-%1").arg(nextNum);
            if (!marque.isEmpty() || !modele.isEmpty()) {
                QString details = QStringList({marque, modele})
                .join(" ").simplified();
                if (!details.isEmpty())
                    nomAuto += QString(" (%1)").arg(details);
            }

            // Insérer dans Oracle avec SYSDATE
            QSqlQuery q;
            q.prepare(
                "INSERT INTO citerne "
                "(id, nom, capacite, volume_actuel, nb_utilisations, etat, dernier_nettoyage) "
                "VALUES "
                "(:id, :nom, :cap, 0, 0, 'Disponible', SYSDATE)");
            q.bindValue(":id", nextNum);
            q.bindValue(":nom", nomAuto);
            q.bindValue(":cap", dlg.capacite());

            if (q.exec()) {
                if (m_suiviCiterneWidget) m_suiviCiterneWidget->charger();
                refreshEquipmentTable();
                QMessageBox::information(this, tr("Succès"),
                                         QString("Citerne ajoutée : %1\nCapacité : %2 L")
                                             .arg(nomAuto)
                                             .arg(dlg.capacite(), 0, 'f', 0));
            } else {
                QMessageBox::critical(this, tr("Erreur Oracle"), q.lastError().text());
            }
        });
    }

    initialiserStatistiquesEquipement();
    connect(ui->ProductsTab, &QTabWidget::currentChanged, this, [this](int index) {
        if (!ui->ProductsTab) return;
        QWidget *tab = ui->ProductsTab->widget(index);
        if (tab && tab->objectName() == QStringLiteral("equipmentStatsTabDynamic")) {
            mettreAJourStatistiquesEquipement();
        }
        // Recharger suivi citernes quand on change d'onglet
        if (tab && tab->objectName() == QStringLiteral("suiviEquipementsTab")) {
            if (m_suiviCiterneWidget) m_suiviCiterneWidget->charger();
        }
    });

    // Métier avancé : Suivi Citernes
    setupSuiviCiterneTab();

    // Métier avancé : Assistant IA Équipements
    setupEquipementAiTab();
}
*/


// ─────────────────────────────────────────────────────────────────────────────
// SECTION B : NOUVELLES FONCTIONS à ajouter à la fin du fichier mainwindow.cpp
//
// Copier-coller ces deux fonctions complètes à la toute fin de mainwindow.cpp
// ─────────────────────────────────────────────────────────────────────────────

// ═══════════════════════════════════════════════════════
//  SUIVI CITERNE — Métier avancé
// ═══════════════════════════════════════════════════════
void MainWindow::setupSuiviCiterneTab()
{
    if (!ui->ProductsTab) return;

    // Créer l'onglet "Suivi Équipements" s'il n'existe pas
    QWidget *existing = ui->ProductsTab->findChild<QWidget*>(QStringLiteral("suiviEquipementsTab"));
    if (!existing) {
        existing = new QWidget(ui->ProductsTab);
        existing->setObjectName(QStringLiteral("suiviEquipementsTab"));
        ui->ProductsTab->addTab(existing, QStringLiteral("🔍 Suivi Équipements"));
    }

    if (m_suiviCiterneWidget) return; // déjà initialisé

    m_suiviCiterneWidget = new SuiviCiterneWidget(existing);

    QVBoxLayout *lay = qobject_cast<QVBoxLayout*>(existing->layout());
    if (!lay) {
        lay = new QVBoxLayout(existing);
        lay->setContentsMargins(0, 0, 0, 0);
    }
    lay->addWidget(m_suiviCiterneWidget);
    // charger() est appelé automatiquement dans le constructeur
}

// ═══════════════════════════════════════════════════════
//  ASSISTANT IA ÉQUIPEMENTS
// ═══════════════════════════════════════════════════════
void MainWindow::setupEquipementAiTab()
{
    if (!ui->ProductsTab) return;

    // Créer l'onglet IA
    auto* aiWidget = new QWidget(ui->ProductsTab);
    aiWidget->setObjectName("equipementAiTab");
    ui->ProductsTab->addTab(aiWidget, "🤖 Assistant IA");

    QVBoxLayout* lay = new QVBoxLayout(aiWidget);
    lay->setContentsMargins(6, 6, 6, 6);
    lay->setSpacing(0);

    // Créer le widget chat - prend tout l'espace disponible
    m_equipementAiChat = new EquipementAiChat(aiWidget);
    m_equipementAiChat->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_equipementAiChat->setStyleSheet(
        "EquipementAiChat{border:1px solid #ddd;border-radius:10px;background:white;}");
    lay->addWidget(m_equipementAiChat, 1);

    // Mode local : pas de clé API nécessaire
    QString apiKey = "local";
    m_equipementAiChat->initialiser(apiKey);
}
