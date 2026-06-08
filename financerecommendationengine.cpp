#include "financerecommendationengine.h"

#include <QSqlDatabase>
#include <QSqlQuery>

QString FinanceRecommendationEngine::scoreLabel(int score)
{
    if (score >= 80) {
        return QStringLiteral("Excellente stabilite");
    }
    if (score >= 50) {
        return QStringLiteral("Situation moyenne");
    }
    return QStringLiteral("Risque financier");
}

QString FinanceRecommendationEngine::scoreColor(int score)
{
    if (score >= 80) {
        return QStringLiteral("#2e7d32");
    }
    if (score >= 50) {
        return QStringLiteral("#f57f17");
    }
    return QStringLiteral("#b71c1c");
}

FinanceRecommendationEngine::FinanceRecommendationEngine(QObject *parent)
    : QObject(parent)
{
}

FinancialHealthReport FinanceRecommendationEngine::analyzeLocal(const QString &connectionName)
{
    FinancialHealthReport report;
    QSqlDatabase db = connectionName.isEmpty()
                          ? QSqlDatabase::database()
                          : QSqlDatabase::database(connectionName);
    if (!db.isOpen()) {
        report.localSummary = tr("Connexion base indisponible.");
        return report;
    }

    QStringList lines;
    int totalInvoices = 0;
    double totalAmount = 0.0;

    QSqlQuery g(db);
    if (g.exec(QStringLiteral(
            "SELECT COUNT(*), NVL(SUM(PRIX_UNITAIRE*QUANTITE),0), NVL(AVG(PRIX_UNITAIRE*QUANTITE),0) "
            "FROM FACTURE"))
        && g.next()) {
        totalInvoices = g.value(0).toInt();
        totalAmount = g.value(1).toDouble();
        lines << tr("- Factures: %1 | Montant cumule: %2 TND | Ticket moyen: %3 TND")
                     .arg(totalInvoices)
                     .arg(totalAmount, 0, 'f', 2)
                     .arg(g.value(2).toDouble(), 0, 'f', 2);
    }

    QSqlQuery m(db);
    if (m.exec(QStringLiteral(
            "SELECT "
            "NVL(SUM(CASE WHEN TRUNC(DATE_FACTURATION,'MM')=TRUNC(SYSDATE,'MM') "
            "THEN PRIX_UNITAIRE*QUANTITE END),0), "
            "NVL(SUM(CASE WHEN TRUNC(DATE_FACTURATION,'MM')=ADD_MONTHS(TRUNC(SYSDATE,'MM'),-1) "
            "THEN PRIX_UNITAIRE*QUANTITE END),0) "
            "FROM FACTURE"))
        && m.next()) {
        report.revenueMonth = m.value(0).toDouble();
        report.revenuePrevMonth = m.value(1).toDouble();
        lines << tr("- Mois actuel: %1 TND | Mois precedent: %2 TND")
                     .arg(report.revenueMonth, 0, 'f', 2)
                     .arg(report.revenuePrevMonth, 0, 'f', 2);
        if (report.revenuePrevMonth > 0.01) {
            report.monthEvolutionPct =
                ((report.revenueMonth - report.revenuePrevMonth) / report.revenuePrevMonth) * 100.0;
        }
    }

    QSqlQuery split(db);
    if (split.exec(QStringLiteral(
            "SELECT "
            "NVL(SUM(CASE WHEN ID_CLIENT IS NOT NULL THEN PRIX_UNITAIRE*QUANTITE ELSE 0 END),0), "
            "NVL(SUM(CASE WHEN ID_FOURNISSEUR IS NOT NULL THEN PRIX_UNITAIRE*QUANTITE ELSE 0 END),0) "
            "FROM FACTURE"))
        && split.next()) {
        report.clientFlow = split.value(0).toDouble();
        report.supplierFlow = split.value(1).toDouble();
        lines << tr("- Flux clients: %1 TND | Flux fournisseurs: %2 TND")
                     .arg(report.clientFlow, 0, 'f', 2)
                     .arg(report.supplierFlow, 0, 'f', 2);
    }

    QSqlQuery top(db);
    if (top.exec(QStringLiteral(
            "SELECT TYPE_FACTURE, COUNT(*) CNT FROM FACTURE "
            "GROUP BY TYPE_FACTURE ORDER BY CNT DESC FETCH FIRST 3 ROWS ONLY"))) {
        while (top.next()) {
            lines << tr("- Categorie dominante: %1 (%2 factures)")
                         .arg(top.value(0).toString(), top.value(1).toString());
        }
    }

    report.statsContext = lines.join(QLatin1Char('\n'));

    int score = 70;
    if (report.monthEvolutionPct >= 5.0) {
        score += 10;
    } else if (report.monthEvolutionPct <= -15.0) {
        score -= 15;
    }
    if (report.clientFlow > report.supplierFlow) {
        score += 8;
    } else if (report.supplierFlow > report.clientFlow * 1.2) {
        score -= 10;
    }
    if (totalInvoices < 3) {
        score -= 10;
    }
    report.financialScore = qBound(0, score, 100);
    report.stabilityLabel = scoreLabel(report.financialScore);

    QStringList local;
    if (report.monthEvolutionPct > 0) {
        local << tr("Les benefices sont en tendance de croissance (%1%).").arg(report.monthEvolutionPct, 0, 'f', 1);
    } else if (report.monthEvolutionPct < 0) {
        local << tr("Attention: baisse d'activite de %1% vs mois precedent.").arg(-report.monthEvolutionPct, 0, 'f', 1);
    }
    if (report.supplierFlow > report.clientFlow && report.clientFlow > 0) {
        local << tr("Les depenses fournisseurs depassent les flux clients — surveiller le budget.");
    }
    if (local.isEmpty()) {
        local << tr("Stabilite financiere correcte sur la periode analysee.");
    }
    report.localSummary = local.join(QLatin1Char('\n'));

    return report;
}

QString FinanceRecommendationEngine::buildAiPrompt(const FinancialHealthReport &report) const
{
    return QStringLiteral(
               "Analyze these financial statistics and generate professional financial recommendations "
               "for the company. Reponds en francais, structure, avec conseils, alertes budgetaires et "
               "recommandations strategiques (maximum 8 points).\n\n%1\n\nResume local:\n%2")
        .arg(report.statsContext, report.localSummary);
}

void FinanceRecommendationEngine::appendStatsLine(QStringList *lines, const QString &line) const
{
    if (lines) {
        lines->append(line);
    }
}
