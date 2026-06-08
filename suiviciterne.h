#ifndef SUIVICITERNE_H
#define SUIVICITERNE_H

#include <QString>
#include <QDate>
#include <QList>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

// ─────────────────────────────────────────────
//  Etats possibles d'une citerne
// ─────────────────────────────────────────────
enum class EtatCiterne {
    Disponible,
    Reservee,
    EnNettoyage,
    EnPanne,
    EnReparation,
    Archivee
};

// ─────────────────────────────────────────────
//  Modele de donnees : Citerne
// ─────────────────────────────────────────────
struct SuiviCiterne {
    int     id            = 0;
    QString nom;
    double  capacite      = 0;
    int     nbUtilisations = 0;
    EtatCiterne etat      = EtatCiterne::Disponible;
    QDate   reserveeDu;   // date de la prochaine/actuelle reservation
    QString motif;

    static QString etatVersTexte(EtatCiterne e) {
        switch (e) {
        case EtatCiterne::Disponible:   return "Disponible";
        case EtatCiterne::Reservee:     return "Reservee";
        case EtatCiterne::EnNettoyage:  return "En nettoyage";
        case EtatCiterne::EnPanne:      return "En panne";
        case EtatCiterne::EnReparation: return "En reparation";
        case EtatCiterne::Archivee:     return "Archivee";
        }
        return "Disponible";
    }

    static EtatCiterne texteVersEtat(const QString& t) {
        if (t.contains("nettoyage", Qt::CaseInsensitive)) return EtatCiterne::EnNettoyage;
        if (t.contains("panne",     Qt::CaseInsensitive)) return EtatCiterne::EnPanne;
        if (t.contains("paration",  Qt::CaseInsensitive)) return EtatCiterne::EnReparation;
        if (t.contains("Archiv",    Qt::CaseInsensitive)) return EtatCiterne::Archivee;
        if (t.contains("serv",      Qt::CaseInsensitive)) return EtatCiterne::Reservee;
        return EtatCiterne::Disponible;
    }

    static QString etatVersIcone(EtatCiterne e) {
        switch (e) {
        case EtatCiterne::Disponible:   return "✅";
        case EtatCiterne::Reservee:     return "📅";
        case EtatCiterne::EnNettoyage:  return "🧹";
        case EtatCiterne::EnPanne:      return "🔧";
        case EtatCiterne::EnReparation: return "⚙";
        case EtatCiterne::Archivee:     return "🗄";
        }
        return "";
    }

    // Jours de nettoyage : Mercredi=3, Dimanche=7
    static bool estJourNettoyage(const QDate& d) {
        return d.dayOfWeek() == 3 || d.dayOfWeek() == 7;
    }
};

// ─────────────────────────────────────────────
//  Resultat d'une tentative de reservation
// ─────────────────────────────────────────────
enum class ReservationResultat {
    OK,
    JourNettoyage,      // Mercredi ou Dimanche
    DatePassee,         // Date dans le passe
    DejaReserve,        // Ce jour est deja pris pour cette citerne
    CyclePlein          // 2 reservations deja dans ce cycle
};

// ─────────────────────────────────────────────
//  Gestionnaire Oracle
// ─────────────────────────────────────────────
class SuiviCiterneManager {
public:
    static void initialiserTables();

    // Lecture
    static QList<SuiviCiterne> listerToutesCiternes();

    // Filtre date : retourne toutes les citernes avec leur etat pour ce jour
    static QList<SuiviCiterne> etatToutesCiternesPourDate(const QDate& date);

    // Filtre date : retourne seulement les citernes disponibles ce jour
    static QList<SuiviCiterne> filtrerParDate(const QDate& date);

    // Calcule l'etat d'une citerne pour une date precisee
    static EtatCiterne etatPourDate(int idCiterne, const QDate& date);

    // Compte les reservations dans le cycle courant (max 2 entre deux nettoyages)
    static int  reservationsDansCycle(int idCiterne, const QDate& date);

    // Actions
    static ReservationResultat creerReservation(int idCiterne, const QDate& jour, const QString& motif);
    // Annuler une reservation precise par sa date (supprime uniquement cette ligne)
    static bool annulerReservationParDate(int idCiterne, const QDate& dateRes);
    static bool annulerReservation(int idCiterne);
    static bool changerEtat(int idCiterne, EtatCiterne etat);
    static bool archiverCiterne(int idCiterne);

private:
    static SuiviCiterne remplirDepuisQuery(const QSqlQuery& q);
};

#endif // SUIVICITERNE_H
