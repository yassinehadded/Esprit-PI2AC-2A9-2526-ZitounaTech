#include "FideliteCalculator.h"

#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QtGlobal>
#include <algorithm>

namespace {

constexpr int kJamaisCommandeJours = 99999;

} // namespace

FideliteCalculator::FideliteCalculator(const QString &connectionName, QObject *parent)
    : QObject(parent)
    , m_connectionName(connectionName)
{
}

QSqlDatabase FideliteCalculator::database() const
{
    if (m_connectionName.isEmpty()) {
        return QSqlDatabase::database();
    }
    return QSqlDatabase::database(m_connectionName);
}

bool FideliteCalculator::isSqliteDriver() const
{
    return database().driverName().compare(QStringLiteral("QSQLITE"), Qt::CaseInsensitive) == 0;
}

QString FideliteCalculator::sqlLoadAll() const
{
    if (isSqliteDriver()) {
        return QStringLiteral(
            "SELECT "
            "  c.id, "
            "  c.nom, "
            "  c.prenom, "
            "  c.date_inscription, "
            "  COUNT(cmd.id)                         AS total_commandes, "
            "  COALESCE(SUM(cmd.quantite_kg), 0)     AS total_kg, "
            "  COALESCE(AVG(cmd.quantite_kg), 0)     AS moyenne_kg, "
            "  CAST(julianday('now') - julianday(c.date_inscription) AS INTEGER) AS jours_inscription, "
            "  CAST(julianday('now') - julianday(MAX(cmd.date_commande)) AS INTEGER) AS jours_derniere_cmd, "
            "  COUNT(CASE WHEN cmd.date_commande >= date('now', '-30 days') THEN 1 END) AS commandes_ce_mois, "
            "  COUNT(CASE WHEN cmd.date_commande >= date('now', '-365 days') THEN 1 END) AS commandes_annee "
            "FROM clients c "
            "LEFT JOIN commandes cmd ON cmd.client_id = c.id "
            "GROUP BY c.id "
            "ORDER BY total_commandes DESC");
    }

    return QStringLiteral(
        "SELECT "
        "  c.ID_CLIENT, "
        "  c.NOM, "
        "  c.PRENOM, "
        "  c.DATE_ENREGISTREMENT, "
        "  COUNT(f.ID_FACTURE) AS total_commandes, "
        "  NVL(SUM(f.QUANTITE), 0) AS total_kg, "
        "  NVL(AVG(f.QUANTITE), 0) AS moyenne_kg, "
        "  TRUNC(SYSDATE) - TRUNC(c.DATE_ENREGISTREMENT) AS jours_inscription, "
        "  CASE WHEN MAX(f.DATE_FACTURATION) IS NULL THEN NULL "
        "       ELSE TRUNC(SYSDATE) - TRUNC(MAX(f.DATE_FACTURATION)) END AS jours_derniere_cmd, "
        "  SUM(CASE WHEN f.DATE_FACTURATION >= TRUNC(SYSDATE) - 30 THEN 1 ELSE 0 END) AS commandes_ce_mois, "
        "  SUM(CASE WHEN f.DATE_FACTURATION >= TRUNC(SYSDATE) - 365 THEN 1 ELSE 0 END) AS commandes_annee "
        "FROM CLIENT c "
        "LEFT JOIN FACTURE f ON f.ID_CLIENT = c.ID_CLIENT "
        "GROUP BY c.ID_CLIENT, c.NOM, c.PRENOM, c.DATE_ENREGISTREMENT "
        "ORDER BY COUNT(f.ID_FACTURE) DESC");
}

QString FideliteCalculator::sqlLoadOne() const
{
    if (isSqliteDriver()) {
        return QStringLiteral(
            "SELECT "
            "  c.id, c.nom, c.prenom, c.date_inscription, "
            "  COUNT(cmd.id) AS total_commandes, "
            "  COALESCE(SUM(cmd.quantite_kg), 0) AS total_kg, "
            "  COALESCE(AVG(cmd.quantite_kg), 0) AS moyenne_kg, "
            "  CAST(julianday('now') - julianday(c.date_inscription) AS INTEGER) AS jours_inscription, "
            "  CAST(julianday('now') - julianday(MAX(cmd.date_commande)) AS INTEGER) AS jours_derniere_cmd, "
            "  COUNT(CASE WHEN cmd.date_commande >= date('now', '-30 days') THEN 1 END) AS commandes_ce_mois, "
            "  COUNT(CASE WHEN cmd.date_commande >= date('now', '-365 days') THEN 1 END) AS commandes_annee "
            "FROM clients c "
            "LEFT JOIN commandes cmd ON cmd.client_id = c.id "
            "WHERE c.id = :client_id "
            "GROUP BY c.id");
    }

    return QStringLiteral(
        "SELECT "
        "  c.ID_CLIENT, c.NOM, c.PRENOM, c.DATE_ENREGISTREMENT, "
        "  COUNT(f.ID_FACTURE) AS total_commandes, "
        "  NVL(SUM(f.QUANTITE), 0) AS total_kg, "
        "  NVL(AVG(f.QUANTITE), 0) AS moyenne_kg, "
        "  TRUNC(SYSDATE) - TRUNC(c.DATE_ENREGISTREMENT) AS jours_inscription, "
        "  CASE WHEN MAX(f.DATE_FACTURATION) IS NULL THEN NULL "
        "       ELSE TRUNC(SYSDATE) - TRUNC(MAX(f.DATE_FACTURATION)) END AS jours_derniere_cmd, "
        "  SUM(CASE WHEN f.DATE_FACTURATION >= TRUNC(SYSDATE) - 30 THEN 1 ELSE 0 END) AS commandes_ce_mois, "
        "  SUM(CASE WHEN f.DATE_FACTURATION >= TRUNC(SYSDATE) - 365 THEN 1 ELSE 0 END) AS commandes_annee "
        "FROM CLIENT c "
        "LEFT JOIN FACTURE f ON f.ID_CLIENT = c.ID_CLIENT "
        "WHERE c.ID_CLIENT = :client_id "
        "GROUP BY c.ID_CLIENT, c.NOM, c.PRENOM, c.DATE_ENREGISTREMENT");
}

FideliteScore FideliteCalculator::buildFromQueryRow(QSqlQuery &query)
{
    FideliteScore s;
    s.clientId = query.value(0).toInt();
    s.nom = query.value(1).toString().trimmed();
    s.prenom = query.value(2).toString().trimmed();
    s.totalCommandes = query.value(4).toInt();
    s.totalKg = query.value(5).toDouble();
    s.moyenneKgParCommande = query.value(6).toDouble();
    s.joursDepuisInscription = qMax(0, query.value(7).toInt());

    if (query.value(8).isNull()) {
        s.joursDepuisDerniereCommande = kJamaisCommandeJours;
    } else {
        s.joursDepuisDerniereCommande = qMax(0, query.value(8).toInt());
    }

    s.commandesCeMois = query.value(9).toInt();
    s.commandesCetteAnnee = query.value(10).toInt();

    applyScoring(&s);
    return s;
}

void FideliteCalculator::applyScoring(FideliteScore *score) const
{
    if (!score) {
        return;
    }

    const bool jamaisCommande = (score->totalCommandes == 0)
                                || (score->joursDepuisDerniereCommande >= kJamaisCommandeJours);

    score->scoreFrequence = scoreFrequence(score->totalCommandes);
    score->scoreQuantite = scoreQuantite(score->totalKg);
    score->scoreAnciennete = scoreAnciennete(score->joursDepuisInscription);
    score->scoreRecence = scoreRecence(
        jamaisCommande ? 0 : score->joursDepuisDerniereCommande,
        jamaisCommande);

    score->scoreTotal = score->scoreFrequence + score->scoreQuantite
                        + score->scoreAnciennete + score->scoreRecence;

    score->badge = determineBadge(score->scoreTotal);
    score->couleurBadge = couleurBadgeFor(score->badge);

    score->alerteInactivite = false;
    if (!jamaisCommande
        && score->joursDepuisDerniereCommande > 60
        && score->badge != QStringLiteral("Nouveau")) {
        score->alerteInactivite = true;
    }
}

int FideliteCalculator::scoreFrequence(int nbCommandes) const
{
    if (nbCommandes <= 0) return 0;
    if (nbCommandes <= 2) return 8;
    if (nbCommandes <= 5) return 15;
    if (nbCommandes <= 10) return 22;
    if (nbCommandes <= 20) return 27;
    return 30;
}

int FideliteCalculator::scoreQuantite(double totalKg) const
{
    if (totalKg <= 0.0) return 0;
    if (totalKg <= 100.0) return 8;
    if (totalKg <= 500.0) return 15;
    if (totalKg <= 1000.0) return 22;
    if (totalKg <= 2000.0) return 27;
    return 30;
}

int FideliteCalculator::scoreAnciennete(int jours) const
{
    if (jours <= 30) return 5;
    if (jours <= 90) return 10;
    if (jours <= 180) return 14;
    if (jours <= 365) return 17;
    return 20;
}

int FideliteCalculator::scoreRecence(int jours, bool jamaisCommande) const
{
    if (jamaisCommande) return 0;
    if (jours <= 15) return 20;
    if (jours <= 30) return 16;
    if (jours <= 60) return 12;
    if (jours <= 90) return 8;
    if (jours <= 180) return 4;
    return 1;
}

QString FideliteCalculator::determineBadge(int scoreTotal) const
{
    if (scoreTotal >= 85) return QStringLiteral("VIP");
    if (scoreTotal >= 65) return QStringLiteral("Régulier");
    if (scoreTotal >= 40) return QStringLiteral("Occasionnel");
    if (scoreTotal >= 1) return QStringLiteral("Nouveau");
    return QStringLiteral("Inactif");
}

QString FideliteCalculator::couleurBadgeFor(const QString &badge) const
{
    if (badge == QStringLiteral("VIP")) return QStringLiteral("#1565C0");
    if (badge == QStringLiteral("Régulier")) return QStringLiteral("#2E7D32");
    if (badge == QStringLiteral("Occasionnel")) return QStringLiteral("#F57F17");
    if (badge == QStringLiteral("Nouveau")) return QStringLiteral("#6A1B9A");
    return QStringLiteral("#B71C1C");
}

QList<FideliteScore> FideliteCalculator::calculerTous()
{
    QList<FideliteScore> result;
    const QSqlDatabase db = database();
    if (!db.isOpen()) {
        return result;
    }

    QSqlQuery query(db);
    if (!query.exec(sqlLoadAll())) {
        qWarning() << "FideliteCalculator::calculerTous:" << query.lastError().text();
        return result;
    }

    while (query.next()) {
        result.append(buildFromQueryRow(query));
    }

    std::sort(result.begin(), result.end(), [](const FideliteScore &a, const FideliteScore &b) {
        return a.scoreTotal > b.scoreTotal;
    });

    return result;
}

FideliteScore FideliteCalculator::calculerPourClient(int clientId)
{
    FideliteScore empty;
    const QSqlDatabase db = database();
    if (!db.isOpen() || clientId <= 0) {
        return empty;
    }

    QSqlQuery query(db);
    query.prepare(sqlLoadOne());
    query.bindValue(QStringLiteral(":client_id"), clientId);

    if (!query.exec() || !query.next()) {
        qWarning() << "FideliteCalculator::calculerPourClient:" << query.lastError().text();
        return empty;
    }

    return buildFromQueryRow(query);
}
