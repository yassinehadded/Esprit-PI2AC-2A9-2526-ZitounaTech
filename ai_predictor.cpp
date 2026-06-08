#include "ai_predictor.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QDate>
#include <QMap>
#include <QtMath>
#include <QDebug>

AIPredictor::AIPredictor(QObject *parent)
    : QObject(parent)
{}

// ─────────────────────────────────────────────────────────────────────────────
//  Charge l'historique des achats depuis DERNIERS_ACHATS
//  (fallback : table FACTURE liée au type du stock)
// ─────────────────────────────────────────────────────────────────────────────
QVector<AchatRecord> AIPredictor::chargerHistoriqueDepuisDB(int idStock)
{
    QVector<AchatRecord> result;

    // Table principale DERNIERS_ACHATS
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "SELECT DATE_ACHAT, QUANTITE_ACHETEE "
        "FROM DERNIERS_ACHATS "
        "WHERE ID_STOCK = :id "
        "ORDER BY DATE_ACHAT ASC"));
    q.bindValue(QStringLiteral(":id"), idStock);

    if (q.exec()) {
        while (q.next()) {
            AchatRecord rec;
            rec.date     = q.value(0).toDate();
            rec.quantite = q.value(1).toDouble();
            if (rec.date.isValid() && rec.quantite > 0.0)
                result.append(rec);
        }
        q.finish();
        return result;
    }
    q.finish();

    // Fallback : table FACTURE
    QSqlQuery q2;
    q2.prepare(QStringLiteral(
        "SELECT f.DATE_FACTURATION, f.QUANTITE "
        "FROM FACTURE f "
        "JOIN STOCK s ON UPPER(TRIM(f.TYPE_FACTURE)) = UPPER(TRIM(s.TYPE_PRODUIT)) "
        "WHERE s.ID_STOCK = :id "
        "ORDER BY f.DATE_FACTURATION ASC"));
    q2.bindValue(QStringLiteral(":id"), idStock);

    if (q2.exec()) {
        while (q2.next()) {
            AchatRecord rec;
            rec.date     = q2.value(0).toDate();
            rec.quantite = q2.value(1).toDouble();
            if (rec.date.isValid() && rec.quantite > 0.0)
                result.append(rec);
        }
    }
    q2.finish();
    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Régression linéaire simple (moindres carrés)
// ─────────────────────────────────────────────────────────────────────────────
void AIPredictor::regressionLineaire(const QVector<double> &x,
                                     const QVector<double> &y,
                                     double &pente, double &intercept)
{
    pente     = 0.0;
    intercept = 0.0;
    const int n = x.size();
    if (n < 2) return;

    double sumX = 0, sumY = 0, sumXY = 0, sumX2 = 0;
    for (int i = 0; i < n; ++i) {
        sumX  += x[i];
        sumY  += y[i];
        sumXY += x[i] * y[i];
        sumX2 += x[i] * x[i];
    }
    const double denom = n * sumX2 - sumX * sumX;
    if (qFabs(denom) < 1e-12) return;

    pente     = (n * sumXY - sumX * sumY) / denom;
    intercept = (sumY - pente * sumX) / n;
}

double AIPredictor::calculerMoyenne(const QVector<double> &vals)
{
    if (vals.isEmpty()) return 0.0;
    double s = 0.0;
    for (double v : vals) s += v;
    return s / vals.size();
}

// ─────────────────────────────────────────────────────────────────────────────
//  ALGORITHME DE PRÉDICTION — Logique métier
//
//  Les enregistrements DERNIERS_ACHATS sont des ACHATS entrants (stock entrant).
//  La consommation réelle se calcule ainsi :
//
//    consoTotale      = totalAchats - stockActuel    (ce qui a été utilisé)
//    consoJournalière = consoTotale / nbJoursPériode
//
//  Exemple concret :
//    stock=100, 1 achat de 50 il y a 10 jours
//    → totalAchats=50, stockActuel=100
//    → consoTotale = max(0, 50-100) = 0  (on n'a rien consommé)
//    → on estime : le stock de 100 vient d'un approvisionnement de 50
//      → le stock actuel durera stockActuel/(totalAchats/30) = 100/(50/30) = 60j → FAIBLE ✓
//
//    stock=50, 1 achat de 100 il y a 10 jours
//    → consoTotale = 100-50 = 50 consommés en 10 jours
//    → consoJournalière = 50/10 = 5 u/j
//    → joursAvantRupture = 50/5 = 10 jours → ÉLEVÉ ✓
//
//  Seuils de risque (jours avant rupture) :
//    ≤  0  → RUPTURE
//    <  7  → CRITIQUE
//    < 15  → ÉLEVÉ
//    < 30  → MODÉRÉ
//    ≥ 30  → FAIBLE
// ─────────────────────────────────────────────────────────────────────────────
PredictionResult AIPredictor::predict(const QVector<AchatRecord> &historique,
                                      double stockActuel)
{
    PredictionResult res;
    res.valid = false;

    if (historique.isEmpty() || stockActuel < 0.0) {
        res.recommendation = QObject::tr(
            "Pas assez de données historiques. Ajoutez des achats pour activer la prédiction.");
        return res;
    }

    // ── 1. Totaux et période ──────────────────────────────────────────────
    double totalAchats = 0.0;
    for (const AchatRecord &r : historique)
        totalAchats += r.quantite;

    const QDate datePremier  = historique.first().date;
    Q_UNUSED(historique.last().date); // dateDernier - unused for now
    const QDate dateAujourdhui = QDate::currentDate();

    // Période = du premier achat à aujourd'hui (au moins 1 jour)
    const int nbJoursPeriode = qMax(1, datePremier.daysTo(dateAujourdhui));

    // ── 2. Consommation réelle déduite ────────────────────────────────────
    // Ce qui a été consommé = ce qui est entré - ce qui reste
    const double consoTotale = qMax(0.0, totalAchats - stockActuel);

    double consoJournaliere = 0.0;

    if (consoTotale > 1e-9) {
        // ── Cas normal : on a une consommation mesurable ──────────────────
        consoJournaliere = consoTotale / static_cast<double>(nbJoursPeriode);

        // Si on a plusieurs mois, affiner avec la régression sur les achats
        // pour tenir compte de la tendance (croissance ou baisse des commandes)
        QMap<QString, double> parMois;
        for (const AchatRecord &rec : historique)
            parMois[rec.date.toString(QStringLiteral("yyyy-MM"))] += rec.quantite;

        if (parMois.size() >= 3) {
            const QStringList keys = parMois.keys();
            QVector<double> xV, yV;
            for (int i = 0; i < keys.size(); ++i) {
                xV.append(i);
                yV.append(parMois.value(keys[i]));
            }
            double pente = 0.0, intercept = 0.0;
            regressionLineaire(xV, yV, pente, intercept);
            const double previsionMois = qMax(1.0, intercept + pente * keys.size());
            // Pondération : 60 % consommation réelle + 40 % tendance
            consoJournaliere = consoJournaliere * 0.60 + (previsionMois / 30.0) * 0.40;
        }

    } else {
        // ── Cas : stock actuel ≥ total des achats (rien n'a été consommé) ─
        // On estime la consommation à partir du rythme d'approvisionnement :
        // Si on achète X par mois, c'est qu'on consomme environ X par mois.
        // consoJournalière = totalAchats / (nbJoursPeriode si >30, sinon 30)
        const int horizon = qMax(30, nbJoursPeriode);
        consoJournaliere = totalAchats / static_cast<double>(horizon);
    }

    // Plancher de sécurité
    if (consoJournaliere < 1e-9)
        consoJournaliere = 1e-9;

    // ── 3. Résultats ──────────────────────────────────────────────────────
    res.consommationMoyenne = consoJournaliere;
    res.joursAvantRupture   = stockActuel / consoJournaliere;

    // Tendance (pente en unités/mois sur les achats groupés par mois)
    {
        QMap<QString, double> parMois;
        for (const AchatRecord &rec : historique)
            parMois[rec.date.toString(QStringLiteral("yyyy-MM"))] += rec.quantite;
        const QStringList keys = parMois.keys();
        if (keys.size() >= 2) {
            QVector<double> xV, yV;
            for (int i = 0; i < keys.size(); ++i) {
                xV.append(i);
                yV.append(parMois.value(keys[i]));
            }
            double pente = 0.0, intercept = 0.0;
            regressionLineaire(xV, yV, pente, intercept);
            res.tendance = pente;
        } else {
            res.tendance = 0.0;
        }
    }

    // Quantité optimale = couverture 30 jours + 20 % de sécurité
    res.quantiteOptimale = consoJournaliere * 30.0 * 1.20;

    // ── 4. Niveau de risque ───────────────────────────────────────────────
    if (res.joursAvantRupture <= 0.0) {
        res.niveauRisque = QObject::tr("RUPTURE");
    } else if (res.joursAvantRupture < 7.0) {
        res.niveauRisque = QObject::tr("CRITIQUE");
    } else if (res.joursAvantRupture < 15.0) {
        res.niveauRisque = QObject::tr("ÉLEVÉ");
    } else if (res.joursAvantRupture < 30.0) {
        res.niveauRisque = QObject::tr("MODÉRÉ");
    } else {
        res.niveauRisque = QObject::tr("FAIBLE");
    }

    // ── 5. Recommandation textuelle ───────────────────────────────────────
    const QString dateRupture =
        dateAujourdhui
            .addDays(static_cast<int>(res.joursAvantRupture))
            .toString(QStringLiteral("dd/MM/yyyy"));

    if (res.joursAvantRupture <= 0.0) {
        res.recommendation = QObject::tr(
                                 "⛔ Stock épuisé ! Commandez immédiatement %1 unités.")
                                 .arg(static_cast<int>(res.quantiteOptimale));

    } else if (res.joursAvantRupture < 7.0) {
        res.recommendation = QObject::tr(
                                 "🔴 CRITIQUE — Rupture estimée le %1 (dans %2 jours).\n"
                                 "Commandez au moins %3 unités dès aujourd'hui.")
                                 .arg(dateRupture)
                                 .arg(static_cast<int>(res.joursAvantRupture))
                                 .arg(static_cast<int>(res.quantiteOptimale));

    } else if (res.joursAvantRupture < 15.0) {
        res.recommendation = QObject::tr(
                                 "🟡 ÉLEVÉ — Rupture estimée le %1 (dans %2 jours).\n"
                                 "Planifiez une commande urgente de %3 unités.")
                                 .arg(dateRupture)
                                 .arg(static_cast<int>(res.joursAvantRupture))
                                 .arg(static_cast<int>(res.quantiteOptimale));

    } else if (res.joursAvantRupture < 30.0) {
        res.recommendation = QObject::tr(
                                 "🟠 MODÉRÉ — Rupture estimée le %1 (dans %2 jours).\n"
                                 "Planifiez une commande de %3 unités.")
                                 .arg(dateRupture)
                                 .arg(static_cast<int>(res.joursAvantRupture))
                                 .arg(static_cast<int>(res.quantiteOptimale));

    } else {
        res.recommendation = QObject::tr(
                                 "🟢 FAIBLE — Rupture estimée le %1 (dans %2 jours).\n"
                                 "Stock suffisant. Quantité optimale pour 30j : %3 unités.")
                                 .arg(dateRupture)
                                 .arg(static_cast<int>(res.joursAvantRupture))
                                 .arg(static_cast<int>(res.quantiteOptimale));
    }

    res.valid = true;
    return res;
}
