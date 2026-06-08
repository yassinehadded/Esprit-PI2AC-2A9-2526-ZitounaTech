#include "suiviciterne.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDate>
#include <QDebug>
#include <QRegularExpression>

SuiviCiterne SuiviCiterneManager::remplirDepuisQuery(const QSqlQuery& q)
{
    SuiviCiterne c;
    c.id             = q.value(0).toInt();
    c.nom            = q.value(1).toString();
    c.capacite       = q.value(2).toDouble();
    c.nbUtilisations = q.value(3).toInt();
    c.etat           = SuiviCiterne::texteVersEtat(q.value(4).toString());
    c.reserveeDu     = q.value(5).toDate();
    c.motif          = q.value(6).toString();
    return c;
}

void SuiviCiterneManager::initialiserTables()
{
    QSqlQuery q1;
    q1.exec("CREATE TABLE citerne_historique ("
            "id NUMBER PRIMARY KEY,"
            "id_citerne NUMBER,"
            "action VARCHAR2(50),"
            "detail VARCHAR2(300),"
            "date_action DATE DEFAULT SYSDATE)");
    QSqlQuery q2;
    q2.exec("CREATE SEQUENCE seq_hist_citerne START WITH 1 INCREMENT BY 1 NOCACHE");
    QSqlQuery q3;
    q3.exec("CREATE TABLE citerne_rapport_panne ("
            "id NUMBER PRIMARY KEY,"
            "id_citerne NUMBER,"
            "contenu CLOB,"
            "date_rapport DATE DEFAULT SYSDATE)");
    QSqlQuery q4;
    q4.exec("CREATE SEQUENCE seq_rapport_panne START WITH 1 INCREMENT BY 1 NOCACHE");
    QSqlQuery q5; q5.exec("ALTER TABLE citerne ADD (reserve_du DATE)");
    QSqlQuery q6; q6.exec("ALTER TABLE citerne ADD (reserve_au DATE)");
    QSqlQuery q7; q7.exec("ALTER TABLE citerne ADD (motif_reservation VARCHAR2(200))");
    QSqlQuery q8; q8.exec("ALTER TABLE citerne ADD (date_nettoyage_prevu DATE)");
    QSqlQuery q9; q9.exec("ALTER TABLE citerne ADD (date_disponible_prevu DATE)");
    QSqlQuery q10; q10.exec("ALTER TABLE citerne ADD (nb_utilisations NUMBER DEFAULT 0)");
    QSqlQuery q11; q11.exec("ALTER TABLE citerne ADD (dernier_nettoyage DATE)");
}

// ─────────────────────────────────────────────
//  Debut du cycle : lendemain du dernier jour de nettoyage avant date
//  Les jours de nettoyage sont Mercredi(3) et Dimanche(7)
// ─────────────────────────────────────────────
static QDate debutCyclePour(const QDate& date)
{
    QDate d = date;
    // Remonter jusqu'a trouver un jour de nettoyage (max 7 jours)
    for (int i = 0; i < 7; ++i) {
        if (d.dayOfWeek() == 3 || d.dayOfWeek() == 7)
            return d.addDays(1); // Le cycle commence le lendemain
        d = d.addDays(-1);
    }
    return date.addDays(-6);
}

// ─────────────────────────────────────────────
//  Fin du cycle : veille du prochain jour de nettoyage apres date
// ─────────────────────────────────────────────
static QDate finCyclePour(const QDate& date)
{
    QDate d = date.addDays(1);
    for (int i = 0; i < 7; ++i) {
        if (d.dayOfWeek() == 3 || d.dayOfWeek() == 7)
            return d.addDays(-1); // Le cycle finit la veille
        d = d.addDays(1);
    }
    return date.addDays(6);
}

// ─────────────────────────────────────────────
//  Compter le nombre de reservations dans le meme cycle
//  Cycle = suite de jours entre deux nettoyages
//  Ex: Jeudi, Vendredi, Samedi = 1 cycle (max 2 reservations)
//      Lundi, Mardi = 1 cycle (max 2 reservations)
// ─────────────────────────────────────────────
int SuiviCiterneManager::reservationsDansCycle(int idCiterne, const QDate& date)
{
    // Jour de nettoyage : bloquer totalement
    if (date.dayOfWeek() == 3 || date.dayOfWeek() == 7)
        return 999;

    QDate debut = debutCyclePour(date);
    QDate fin   = finCyclePour(date);

    qDebug() << "Cycle pour" << date.toString("dd/MM/yyyy")
             << ": debut=" << debut.toString("dd/MM/yyyy")
             << " fin=" << fin.toString("dd/MM/yyyy");

    QSqlQuery q;
    q.prepare("SELECT detail FROM citerne_historique "
              "WHERE id_citerne=:id AND LOWER(action) LIKE '%reserv%'");
    q.bindValue(":id", idCiterne);
    if (!q.exec()) {
        qDebug() << "Erreur lecture cycle:" << q.lastError().text();
        return 0;
    }

    QRegularExpression re("(\\d{2})/(\\d{2})/(\\d{4})");
    int count = 0;
    while (q.next()) {
        auto match = re.match(q.value(0).toString());
        if (match.hasMatch()) {
            QDate dateRes = QDate(match.captured(3).toInt(),
                                  match.captured(2).toInt(),
                                  match.captured(1).toInt());
            // Compter si la date reservee est dans le meme cycle
            if (dateRes >= debut && dateRes <= fin) {
                count++;
                qDebug() << "  Reservation trouvee dans cycle:" << dateRes.toString("dd/MM/yyyy");
            }
        }
    }
    qDebug() << "  Total reservations dans cycle:" << count << "/2";
    return count;
}

// ─────────────────────────────────────────────
//  Lister toutes les citernes (etat temps reel)
// ─────────────────────────────────────────────
QList<SuiviCiterne> SuiviCiterneManager::listerToutesCiternes()
{
    QList<SuiviCiterne> liste;
    QSqlQuery q;
    q.exec("SELECT id, nom, capacite, NVL(nb_utilisations,0), "
           "NVL(etat,'Disponible'), reserve_du, motif_reservation "
           "FROM citerne ORDER BY "
           "CASE UPPER(NVL(etat,'DISPONIBLE')) "
           "  WHEN 'ARCHIVEE' THEN 2 ELSE 1 END, nom");
    while (q.next()) {
        SuiviCiterne c = remplirDepuisQuery(q);

        // Si Disponible en base : verifier reservations futures dans historique
        if (c.etat == EtatCiterne::Disponible) {
            QSqlQuery qRes;
            qRes.prepare("SELECT detail FROM citerne_historique "
                         "WHERE id_citerne=:id AND LOWER(action) LIKE '%reserv%' "
                         "ORDER BY date_action DESC");
            qRes.bindValue(":id", c.id);
            if (qRes.exec()) {
                QRegularExpression re("(\\d{2})/(\\d{2})/(\\d{4})");
                QDate today = QDate::currentDate();
                while (qRes.next()) {
                    auto match = re.match(qRes.value(0).toString());
                    if (match.hasMatch()) {
                        QDate dateRes = QDate(match.captured(3).toInt(),
                                              match.captured(2).toInt(),
                                              match.captured(1).toInt());
                        if (dateRes >= today) {
                            c.etat       = EtatCiterne::Reservee;
                            c.reserveeDu = dateRes;
                            break;
                        }
                    }
                }
            }
        }

        liste.append(c);
    }
    return liste;
}

// ─────────────────────────────────────────────
//  Calculer l'etat d'une citerne pour une date precise
// ─────────────────────────────────────────────
EtatCiterne SuiviCiterneManager::etatPourDate(int idCiterne, const QDate& date)
{
    // Jours de nettoyage = toujours En nettoyage
    if (date.dayOfWeek() == 3 || date.dayOfWeek() == 7)
        return EtatCiterne::EnNettoyage;

    // Lire l'etat actuel en base
    QSqlQuery qEtat;
    qEtat.prepare("SELECT NVL(etat,'Disponible') FROM citerne WHERE id=:id");
    qEtat.bindValue(":id", idCiterne);
    if (!qEtat.exec() || !qEtat.next())
        return EtatCiterne::Disponible;

    EtatCiterne etat = SuiviCiterne::texteVersEtat(qEtat.value(0).toString());

    // Etats permanents : pas de changement selon la date
    if (etat == EtatCiterne::EnPanne ||
        etat == EtatCiterne::EnReparation ||
        etat == EtatCiterne::Archivee)
        return etat;

    // Verifier si cette date est reservee dans l'historique
    QSqlQuery qRes;
    qRes.prepare("SELECT detail FROM citerne_historique "
                 "WHERE id_citerne=:id AND LOWER(action) LIKE '%reserv%'");
    qRes.bindValue(":id", idCiterne);
    if (qRes.exec()) {
        QRegularExpression re("(\\d{2})/(\\d{2})/(\\d{4})");
        while (qRes.next()) {
            auto match = re.match(qRes.value(0).toString());
            if (match.hasMatch()) {
                QDate dateRes = QDate(match.captured(3).toInt(),
                                      match.captured(2).toInt(),
                                      match.captured(1).toInt());
                if (dateRes == date)
                    return EtatCiterne::Reservee;
            }
        }
    }

    // Verifier si le cycle est plein (2 reservations deja dans ce cycle)
    if (reservationsDansCycle(idCiterne, date) >= 2)
        return EtatCiterne::Reservee; // Plus de place dans ce cycle

    return EtatCiterne::Disponible;
}

// ─────────────────────────────────────────────
//  Retourner TOUTES les citernes avec leur etat pour une date
//  (utilisee par le filtre date dans le widget)
// ─────────────────────────────────────────────
QList<SuiviCiterne> SuiviCiterneManager::etatToutesCiternesPourDate(const QDate& date)
{
    QList<SuiviCiterne> liste;
    QSqlQuery q;
    q.exec("SELECT id, nom, capacite, NVL(nb_utilisations,0), "
           "NVL(etat,'Disponible'), reserve_du, motif_reservation "
           "FROM citerne ORDER BY "
           "CASE UPPER(NVL(etat,'DISPONIBLE')) "
           "  WHEN 'ARCHIVEE' THEN 2 ELSE 1 END, nom");

    while (q.next()) {
        SuiviCiterne c = remplirDepuisQuery(q);
        c.etat = etatPourDate(c.id, date);
        if (c.etat == EtatCiterne::Reservee)
            c.reserveeDu = date;
        liste.append(c);
    }
    return liste;
}

// ─────────────────────────────────────────────
//  Filtrer uniquement les citernes disponibles a une date
// ─────────────────────────────────────────────
QList<SuiviCiterne> SuiviCiterneManager::filtrerParDate(const QDate& date)
{
    if (date.dayOfWeek() == 3 || date.dayOfWeek() == 7)
        return {};

    QList<SuiviCiterne> disponibles;
    for (const SuiviCiterne& c : etatToutesCiternesPourDate(date))
        if (c.etat == EtatCiterne::Disponible)
            disponibles.append(c);
    return disponibles;
}

// ─────────────────────────────────────────────
//  Creer une reservation
//  Regles :
//   1) Pas un jour de nettoyage (Mer=3, Dim=7)
//   2) Pas dans le passe
//   3) Pas deux fois le meme jour pour la meme citerne
//   4) Maximum 2 reservations dans le meme cycle
// ─────────────────────────────────────────────
ReservationResultat SuiviCiterneManager::creerReservation(int idCiterne, const QDate& jour,
                                                          const QString& motif)
{
    if (!jour.isValid()) return ReservationResultat::JourNettoyage;

    // Regle 1 : Pas un jour de nettoyage
    if (jour.dayOfWeek() == 3 || jour.dayOfWeek() == 7) {
        qDebug() << "Reservation refusee : jour de nettoyage";
        return ReservationResultat::JourNettoyage;
    }

    // Regle 2 : Pas dans le passe
    if (jour < QDate::currentDate()) {
        qDebug() << "Reservation refusee : date dans le passe";
        return ReservationResultat::DatePassee;
    }

    // Regle 3 : Verifier doublon ce jour exact
    QSqlQuery chk;
    chk.prepare("SELECT detail FROM citerne_historique "
                "WHERE id_citerne=:id AND LOWER(action) LIKE '%reserv%'");
    chk.bindValue(":id", idCiterne);
    if (chk.exec()) {
        QRegularExpression re("(\\d{2})/(\\d{2})/(\\d{4})");
        while (chk.next()) {
            auto match = re.match(chk.value(0).toString());
            if (match.hasMatch()) {
                QDate dateRes = QDate(match.captured(3).toInt(),
                                      match.captured(2).toInt(),
                                      match.captured(1).toInt());
                if (dateRes == jour) {
                    qDebug() << "Reservation refusee : deja reserve ce jour";
                    return ReservationResultat::DejaReserve;
                }
            }
        }
    }

    // Regle 4 : Maximum 2 reservations dans le meme cycle
    int nbCycle = reservationsDansCycle(idCiterne, jour);
    if (nbCycle >= 2) {
        qDebug() << "Reservation refusee : cycle complet" << nbCycle << "/2";
        return ReservationResultat::CyclePlein;
    }

    // Enregistrer dans l'historique
    QSqlQuery h;
    h.prepare("INSERT INTO citerne_historique(id,id_citerne,action,detail,date_action) "
              "SELECT NVL(MAX(id), 0) + 1, :cit, 'Reservation', :det, SYSDATE FROM citerne_historique");
    h.bindValue(":cit", idCiterne);
    h.bindValue(":det", QString("Reserve le %1%2")
                            .arg(jour.toString("dd/MM/yyyy"))
                            .arg(motif.isEmpty() ? "" : " - " + motif));
    if (!h.exec()) {
        qDebug() << "Erreur insertion reservation:" << h.lastError().text();
        return ReservationResultat::DejaReserve; // Erreur DB generique
    }

    // Mettre a jour la citerne en base
    bool estAujourdhui = (jour == QDate::currentDate());
    QString nouvelEtat = estAujourdhui ? "Reservee" : "Disponible";
    int incrUtil       = estAujourdhui ? 1 : 0;

    QSqlQuery upd;
    upd.prepare("UPDATE citerne SET "
                "reserve_du=:du, "
                "motif_reservation=:motif, "
                "etat=:etat, "
                "nb_utilisations=nb_utilisations+:util "
                "WHERE id=:id");
    upd.bindValue(":du",    jour);
    upd.bindValue(":motif", motif);
    upd.bindValue(":etat",  nouvelEtat);
    upd.bindValue(":util",  incrUtil);
    upd.bindValue(":id",    idCiterne);
    upd.exec();

    return ReservationResultat::OK;
}

// ─────────────────────────────────────────────
//  Annuler une reservation specifique par date
//  Supprime uniquement la ligne de cette date
//  dans citerne_historique, et recalcule l'etat
// ─────────────────────────────────────────────
bool SuiviCiterneManager::annulerReservationParDate(int idCiterne, const QDate& dateRes)
{
    // 1) Supprimer UNIQUEMENT la ligne de reservation pour cette date
    //    Le detail contient "Reserve le dd/MM/yyyy"
    QString dateStr = dateRes.toString("dd/MM/yyyy");
    QSqlQuery del;
    del.prepare("DELETE FROM citerne_historique "
                "WHERE id_citerne=:id "
                "AND LOWER(action) LIKE '%reserv%' "
                "AND detail LIKE :det "
                "AND ROWNUM = 1");
    del.bindValue(":id",  idCiterne);
    del.bindValue(":det", QString("%%1%").arg(dateStr));
    if (!del.exec()) {
        qDebug() << "Erreur suppression reservation:" << del.lastError().text();
        return false;
    }
    if (del.numRowsAffected() == 0) {
        qDebug() << "Aucune reservation trouvee pour cette date:" << dateStr;
        return false;
    }

    // 2) Verifier s'il reste d'autres reservations futures pour cette citerne
    QDate today = QDate::currentDate();
    QDate prochaineRes;
    QSqlQuery qRes;
    qRes.prepare("SELECT detail FROM citerne_historique "
                 "WHERE id_citerne=:id AND LOWER(action) LIKE '%reserv%'");
    qRes.bindValue(":id", idCiterne);
    if (qRes.exec()) {
        QRegularExpression re("(\\d{2})/(\\d{2})/(\\d{4})");
        while (qRes.next()) {
            auto match = re.match(qRes.value(0).toString());
            if (match.hasMatch()) {
                QDate d = QDate(match.captured(3).toInt(),
                                match.captured(2).toInt(),
                                match.captured(1).toInt());
                if (d >= today) {
                    if (!prochaineRes.isValid() || d < prochaineRes)
                        prochaineRes = d;
                }
            }
        }
    }

    // 3) Mettre a jour l'etat de la citerne en consequence
    if (prochaineRes.isValid()) {
        // Il reste des reservations futures : garder reserve_du sur la prochaine
        QString etat = (prochaineRes == today) ? "Reservee" : "Disponible";
        QSqlQuery upd;
        upd.prepare("UPDATE citerne SET etat=:etat, reserve_du=:du "
                    "WHERE id=:id");
        upd.bindValue(":etat", etat);
        upd.bindValue(":du",   prochaineRes);
        upd.bindValue(":id",   idCiterne);
        upd.exec();
    } else {
        // Plus aucune reservation : remettre completement disponible
        QSqlQuery upd;
        upd.prepare("UPDATE citerne SET etat='Disponible', "
                    "reserve_du=NULL, reserve_au=NULL, motif_reservation=NULL "
                    "WHERE id=:id");
        upd.bindValue(":id", idCiterne);
        upd.exec();
    }

    // 4) Enregistrer l'annulation dans l'historique
    QSqlQuery h;
    h.prepare("INSERT INTO citerne_historique(id,id_citerne,action,detail) "
              "SELECT NVL(MAX(id), 0) + 1, :cit, 'Annulation', :det FROM citerne_historique");
    h.bindValue(":cit", idCiterne);
    h.bindValue(":det", QString("Reservation du %1 annulee").arg(dateStr));
    h.exec();
    return true;
}

// ─────────────────────────────────────────────
//  Annuler la reservation la plus recente
//  (compatibilite avec l'ancienne API)
// ─────────────────────────────────────────────
bool SuiviCiterneManager::annulerReservation(int idCiterne)
{
    // Trouver la prochaine reservation future
    QDate today = QDate::currentDate();
    QDate prochaineRes;
    QSqlQuery qRes;
    qRes.prepare("SELECT detail FROM citerne_historique "
                 "WHERE id_citerne=:id AND LOWER(action) LIKE '%reserv%' "
                 "ORDER BY date_action DESC");
    qRes.bindValue(":id", idCiterne);
    if (qRes.exec()) {
        QRegularExpression re("(\\d{2})/(\\d{2})/(\\d{4})");
        while (qRes.next()) {
            auto match = re.match(qRes.value(0).toString());
            if (match.hasMatch()) {
                QDate d = QDate(match.captured(3).toInt(),
                                match.captured(2).toInt(),
                                match.captured(1).toInt());
                if (d >= today) {
                    prochaineRes = d;
                    break;
                }
            }
        }
    }
    if (prochaineRes.isValid())
        return annulerReservationParDate(idCiterne, prochaineRes);

    // Fallback : pas de date trouvee, remettre disponible directement
    QSqlQuery q;
    q.prepare("UPDATE citerne SET etat='Disponible', "
              "reserve_du=NULL, reserve_au=NULL, motif_reservation=NULL "
              "WHERE id=:id");
    q.bindValue(":id", idCiterne);
    q.exec();
    QSqlQuery h;
    h.prepare("INSERT INTO citerne_historique(id,id_citerne,action,detail) "
              "SELECT NVL(MAX(id), 0) + 1, :cit, 'Annulation', 'Reservation annulee' FROM citerne_historique");
    h.bindValue(":cit", idCiterne);
    h.exec();
    return true;
}

// ─────────────────────────────────────────────
//  Changer l'etat
// ─────────────────────────────────────────────
bool SuiviCiterneManager::changerEtat(int idCiterne, EtatCiterne etat)
{
    QSqlQuery q;
    q.prepare("UPDATE citerne SET etat=:etat WHERE id=:id");
    q.bindValue(":etat", SuiviCiterne::etatVersTexte(etat));
    q.bindValue(":id",   idCiterne);
    if (!q.exec()) return false;

    QSqlQuery h;
    h.prepare("INSERT INTO citerne_historique(id,id_citerne,action,detail) "
              "SELECT NVL(MAX(id), 0) + 1, :cit, 'Changement etat', :det FROM citerne_historique");
    h.bindValue(":cit", idCiterne);
    h.bindValue(":det", "-> " + SuiviCiterne::etatVersTexte(etat));
    h.exec();
    return true;
}

// ─────────────────────────────────────────────
//  Archiver une citerne
// ─────────────────────────────────────────────
bool SuiviCiterneManager::archiverCiterne(int idCiterne)
{
    return changerEtat(idCiterne, EtatCiterne::Archivee);
}
