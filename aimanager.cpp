#include "aimanager.h"
#include <QSqlQuery>
#include <QDate>
#include <QTimer>
#include <QRegularExpression>

// ─────────────────────────────────────────────
//  Assistant IA Local — pas besoin de cle API
//  Analyse les donnees Oracle directement
// ─────────────────────────────────────────────

AIManager::AIManager(QObject* parent)
    : QObject(parent),
    m_networkManager(new QNetworkAccessManager(this))
{
}

void AIManager::setApiKey(const QString& key)
{
    m_apiKey = key; // Non utilise en mode local
}

void AIManager::analyserCiternes(const QString& question,
                                 const QString& /*contexteCiternes*/)
{
    emit chargementDebut();

    // Simuler un leger delai pour l'effet "IA reflechit"
    QTimer::singleShot(600, this, [this, question]() {
        QString reponse = genererReponseLocale(question);
        emit chargementFin();
        emit reponseRecue(reponse);
    });
}

// ─────────────────────────────────────────────
//  Moteur de reponse locale intelligent
// ─────────────────────────────────────────────
QString AIManager::genererReponseLocale(const QString& question) const
{
    QString q = question.toLower();

    // ── Citernes NON disponibles ──────────────
    if ((q.contains("n est pas") || q.contains("non") || q.contains("pas"))
        && q.contains("disponible")) {
        QSqlQuery noms;
        noms.exec("SELECT nom, NVL(etat,'Disponible') FROM citerne "
                  "WHERE NVL(etat,'Disponible') NOT IN ('Disponible','Archivee') "
                  "ORDER BY nom");
        QStringList liste;
        while (noms.next())
            liste << "• " + noms.value(0).toString() + " (" + noms.value(1).toString() + ")";
        if (liste.isEmpty()) return "✅ Toutes les citernes sont disponibles !";
        return QString("Citernes NON disponibles (%1) :\n%2")
            .arg(liste.size()).arg(liste.join("\n"));
    }

    // ── Citernes disponibles par date ─────────
    if (q.contains("disponible") && (q.contains("date") || q.contains("/") || q.contains("04") || q.contains("05"))) {
        // Extraire la date de la question (format dd/MM ou dd/MM/yyyy)
        QRegularExpression re("(\\d{1,2})/(\\d{1,2})(?:/(\\d{4}))?");
        auto match = re.match(question);
        QDate dateRecherche;
        if (match.hasMatch()) {
            int jour = match.captured(1).toInt();
            int mois = match.captured(2).toInt();
            int annee = match.captured(3).isEmpty() ? QDate::currentDate().year() : match.captured(3).toInt();
            dateRecherche = QDate(annee, mois, jour);
        }
        if (dateRecherche.isValid()) {
            QSqlQuery q2;
            q2.exec("SELECT nom, NVL(etat,'Disponible'), reserve_du, reserve_au, "
                    "date_disponible_prevu FROM citerne ORDER BY nom");
            QStringList dispo, nonDispo;
            while (q2.next()) {
                QString nom   = q2.value(0).toString();
                QString etat  = q2.value(1).toString();
                QDate   du    = q2.value(2).toDate();
                QDate   au    = q2.value(3).toDate();
                QDate   ddp   = q2.value(4).toDate();
                if (etat == "Archivee") continue;
                if (etat == "En panne" || etat == "En reparation") { nonDispo << "• " + nom + " (" + etat + ")"; continue; }
                if (etat == "En nettoyage") {
                    if (ddp.isValid() && dateRecherche >= ddp) dispo << "• " + nom + " (nettoyage termine)";
                    else nonDispo << "• " + nom + " (nettoyage jusqu'au " + (ddp.isValid() ? ddp.addDays(-1).toString("dd/MM") : "?") + ")";
                    continue;
                }
                if (etat == "Reservee" && du.isValid() && au.isValid()) {
                    if (dateRecherche >= du && dateRecherche <= au) { nonDispo << "• " + nom + " (reservee jusqu'au " + au.toString("dd/MM") + ")"; continue; }
                }
                dispo << "• " + nom;
            }
            QString rep = QString("Pour le %1 :\n").arg(dateRecherche.toString("dd/MM/yyyy"));
            if (!dispo.isEmpty()) rep += QString("✅ Disponibles (%1) :\n%2\n").arg(dispo.size()).arg(dispo.join("\n"));
            if (!nonDispo.isEmpty()) rep += QString("❌ Non disponibles (%1) :\n%2").arg(nonDispo.size()).arg(nonDispo.join("\n"));
            return rep;
        }
    }

    // ── Citernes disponibles (general) ────────
    if (q.contains("disponible") || (q.contains("combien") && q.contains("citerne"))) {
        QSqlQuery query;
        query.exec("SELECT COUNT(*) FROM citerne WHERE NVL(etat,'Disponible')='Disponible'");
        int nb = query.next() ? query.value(0).toInt() : 0;
        QSqlQuery noms;
        noms.exec("SELECT nom FROM citerne WHERE NVL(etat,'Disponible')='Disponible'");
        QStringList liste;
        while (noms.next()) liste << "• " + noms.value(0).toString();
        if (nb == 0) return "Aucune citerne n'est disponible actuellement.";
        return QString("%1 citerne(s) disponible(s) :\n%2").arg(nb).arg(liste.join("\n"));
    }

    // ── Equipements en panne ─────────────────
    if (q.contains("panne") || q.contains("broken")) {
        QStringList resultats;

        // Citernes en panne
        QSqlQuery c;
        c.exec("SELECT nom FROM citerne WHERE etat='En panne'");
        while (c.next()) resultats << "• Citerne : " + c.value(0).toString();

        // Equipements en panne
        QSqlQuery e;
        e.exec("SELECT NOM_REFERENCE, MARQUE FROM EQUIPEMENT WHERE ETAT='en panne' OR ETAT='En panne'");
        while (e.next())
            resultats << "• Equipement : " + e.value(0).toString() + " (" + e.value(1).toString() + ")";

        if (resultats.isEmpty()) return "✅ Aucun equipement en panne actuellement.";
        return "Equipements en panne :\n" + resultats.join("\n");
    }

    // ── Nettoyage ────────────────────────────
    if (q.contains("nettoy") || q.contains("cleaning")) {
        QSqlQuery query;
        query.exec("SELECT nom, nb_utilisations, date_nettoyage_prevu, date_disponible_prevu "
                   "FROM citerne WHERE etat='En nettoyage' OR nb_utilisations >= 2");
        QStringList liste;
        while (query.next()) {
            QString nom  = query.value(0).toString();
            int util     = query.value(1).toInt();
            QDate dNett  = query.value(2).toDate();
            QDate dDispo = query.value(3).toDate();
            QString info = QString("• %1 (%2 utilisations)").arg(nom).arg(util);
            if (dNett.isValid())
                info += QString(" → Nettoyage: %1, Dispo: %2")
                            .arg(dNett.toString("dd/MM/yyyy"))
                            .arg(dDispo.toString("dd/MM/yyyy"));
            liste << info;
        }
        if (liste.isEmpty()) return "✅ Toutes les citernes sont propres.";
        return "Citernes a nettoyer :\n" + liste.join("\n");
    }

    // ── Reservations en cours ────────────────
    if (q.contains("reserv")) {
        QSqlQuery query;
        query.exec("SELECT nom, reserve_du, reserve_au, motif_reservation "
                   "FROM citerne WHERE etat='Reservee' OR etat LIKE '%serv%'");
        QStringList liste;
        while (query.next()) {
            QString nom   = query.value(0).toString();
            QDate du      = query.value(1).toDate();
            QDate au      = query.value(2).toDate();
            QString motif = query.value(3).toString();
            liste << QString("• %1 : du %2 au %3%4")
                         .arg(nom)
                         .arg(du.toString("dd/MM"))
                         .arg(au.toString("dd/MM"))
                         .arg(motif.isEmpty() ? "" : " (" + motif + ")");
        }
        if (liste.isEmpty()) return "Aucune reservation en cours.";
        return "Reservations en cours :\n" + liste.join("\n");
    }

    // ── Equipement le plus cher ──────────────
    if (q.contains("cout") || q.contains("cher") || q.contains("prix")) {
        QSqlQuery query;
        query.exec("SELECT NOM_REFERENCE, MARQUE, COUT FROM EQUIPEMENT "
                   "ORDER BY COUT DESC FETCH FIRST 3 ROWS ONLY");
        QStringList liste;
        int rank = 1;
        while (query.next()) {
            liste << QString("%1. %2 (%3) — %4 DT")
                         .arg(rank++)
                         .arg(query.value(0).toString())
                         .arg(query.value(1).toString())
                         .arg(query.value(2).toDouble(), 0, 'f', 2);
        }
        if (liste.isEmpty()) return "Aucun equipement enregistre.";
        return "Equipements les plus couteux :\n" + liste.join("\n");
    }

    // ── Resume general ───────────────────────
    if (q.contains("resume") || q.contains("etat") || q.contains("bilan")) {
        QSqlQuery c;
        int total=0, dispos=0, reservees=0, nettoyage=0, pannes=0, archives=0;
        c.exec("SELECT NVL(etat,'Disponible'), COUNT(*) FROM citerne GROUP BY NVL(etat,'Disponible')");
        while (c.next()) {
            QString etat = c.value(0).toString();
            int cnt      = c.value(1).toInt();
            total += cnt;
            if (etat == "Disponible")   dispos    = cnt;
            if (etat == "Reservee")     reservees = cnt;
            if (etat == "En nettoyage") nettoyage = cnt;
            if (etat == "En panne")     pannes    = cnt;
            if (etat == "Archivee")     archives  = cnt;
        }
        QSqlQuery e;
        int nbEquip = 0, nbEquipPanne = 0;
        e.exec("SELECT COUNT(*) FROM EQUIPEMENT");
        if (e.next()) nbEquip = e.value(0).toInt();
        QSqlQuery ep;
        ep.exec("SELECT COUNT(*) FROM EQUIPEMENT WHERE UPPER(ETAT) LIKE '%PANNE%'");
        if (ep.next()) nbEquipPanne = ep.value(0).toInt();

        return QString("=== Bilan ZitounaTech ===\n"
                       "Citernes (%1 total) :\n"
                       "  ✅ Disponibles : %2\n"
                       "  📅 Reservees   : %3\n"
                       "  🧹 Nettoyage   : %4\n"
                       "  🔧 En panne    : %5\n"
                       "  🗄 Archivees   : %6\n"
                       "Equipements : %7 (%8 en panne)")
            .arg(total).arg(dispos).arg(reservees)
            .arg(nettoyage).arg(pannes).arg(archives).arg(nbEquip).arg(nbEquipPanne);
    }

    // ── Stock ────────────────────────────────
    if (q.contains("stock")) {
        QSqlQuery query;
        query.exec("SELECT COUNT(*) FROM STOCK");
        int nb = query.next() ? query.value(0).toInt() : 0;
        return QString("Le stock contient %1 article(s) enregistre(s).").arg(nb);
    }

    // ── Date nettoyage specifique ────────────
    if (q.contains("quand") && q.contains("nettoy")) {
        // Chercher le nom de la citerne dans la question
        QSqlQuery query;
        query.exec("SELECT nom, nb_utilisations, date_nettoyage_prevu, date_disponible_prevu, etat "
                   "FROM citerne ORDER BY nb_utilisations DESC");
        while (query.next()) {
            QString nom = query.value(0).toString();
            if (q.contains(nom.toLower())) {
                int util     = query.value(1).toInt();
                QDate dNett  = query.value(2).toDate();
                QDate dDispo = query.value(3).toDate();
                QString etat = query.value(4).toString();
                if (etat == "En nettoyage" && dNett.isValid())
                    return QString("La citerne '%1' est en nettoyage.\n"
                                   "Nettoyage prevu : %2\nDisponible le : %3")
                        .arg(nom).arg(dNett.toString("dd/MM/yyyy"))
                        .arg(dDispo.toString("dd/MM/yyyy"));
                if (util >= 2)
                    return QString("La citerne '%1' a %2 utilisations. "
                                   "Un nettoyage est necessaire.").arg(nom).arg(util);
                return QString("La citerne '%1' a %2 utilisation(s). "
                               "Pas encore besoin de nettoyage (seuil: 2).").arg(nom).arg(util);
            }
        }
    }

    // ── Reponse par defaut ───────────────────
    return QString("Je peux vous renseigner sur :\n"
                   "• Les citernes disponibles\n"
                   "• Les equipements en panne\n"
                   "• Les citernes a nettoyer\n"
                   "• Les reservations en cours\n"
                   "• Les couts des equipements\n"
                   "• Le bilan general du parc\n\n"
                   "Votre question : \"%1\"\n"
                   "Essayez de reformuler avec un mot-cle ci-dessus.").arg(question);
}

void AIManager::onReplyFinished(QNetworkReply* reply)
{
    reply->deleteLater(); // Non utilise en mode local
}
