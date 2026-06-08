#include "financeaccountantengine.h"
#include "financeaidatabase.h"

#include <QDate>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QtMath>

namespace {

double pctChange(double current, double previous)
{
    if (previous <= 1e-6) {
        return current > 0.0 ? 100.0 : 0.0;
    }
    return ((current - previous) / previous) * 100.0;
}

} // namespace

QString FinanceAccountantEngine::healthLabel(int score)
{
    if (score >= 80) {
        return QStringLiteral("Excellente sante financiere");
    }
    if (score >= 60) {
        return QStringLiteral("Situation stable");
    }
    if (score >= 40) {
        return QStringLiteral("Stable mais sous surveillance");
    }
    return QStringLiteral("Risque financier eleve");
}

QString FinanceAccountantEngine::healthColor(int score)
{
    if (score >= 80) {
        return QStringLiteral("#16a34a");
    }
    if (score >= 60) {
        return QStringLiteral("#0f766e");
    }
    if (score >= 40) {
        return QStringLiteral("#ca8a04");
    }
    return QStringLiteral("#dc2626");
}

bool FinanceAccountantEngine::tableExists(QSqlDatabase db, const QString &table) const
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT 1 FROM USER_TABLES WHERE TABLE_NAME = :t"));
    q.bindValue(QStringLiteral(":t"), table.toUpper());
    return q.exec() && q.next();
}

FinanceTaxCharges FinanceAccountantEngine::computeTaxCharges(QSqlDatabase db,
                                                             double revenueMonth,
                                                             double expensesMonth) const
{
    FinanceTaxCharges t;
    const double base = qMax(revenueMonth, expensesMonth);

    t.tvaMonth = revenueMonth * kTvaRate;
    t.tvaPrevMonth = 0.0;

    QSqlQuery prevRev(db);
    if (prevRev.exec(QStringLiteral(
            "SELECT NVL(SUM(CASE WHEN ID_CLIENT IS NOT NULL THEN PRIX_UNITAIRE*QUANTITE ELSE 0 END),0) "
            "FROM FACTURE WHERE TRUNC(DATE_FACTURATION,'MM')=ADD_MONTHS(TRUNC(SYSDATE,'MM'),-1)"))
        && prevRev.next()) {
        t.tvaPrevMonth = prevRev.value(0).toDouble() * kTvaRate;
    }

    if (tableExists(db, QStringLiteral("HR_PAYROLL"))) {
        t.payrollDataAvailable = true;
        QSqlQuery pay(db);
        if (pay.exec(QStringLiteral(
                "SELECT "
                "NVL(SUM(CASE WHEN PERIOD_YEAR=EXTRACT(YEAR FROM SYSDATE) "
                "AND PERIOD_MONTH=EXTRACT(MONTH FROM SYSDATE) THEN DEDUCTIONS ELSE 0 END),0), "
                "NVL(SUM(CASE WHEN PERIOD_YEAR=EXTRACT(YEAR FROM ADD_MONTHS(SYSDATE,-1)) "
                "AND PERIOD_MONTH=EXTRACT(MONTH FROM ADD_MONTHS(SYSDATE,-1)) THEN DEDUCTIONS ELSE 0 END),0), "
                "NVL(SUM(CASE WHEN PERIOD_YEAR=EXTRACT(YEAR FROM SYSDATE) "
                "AND PERIOD_MONTH=EXTRACT(MONTH FROM SYSDATE) THEN NVL(FINAL_SALARY,BASE_SALARY) ELSE 0 END),0) "
                "FROM HR_PAYROLL"))
            && pay.next()) {
            t.cnssMonth = pay.value(0).toDouble() + pay.value(2).toDouble() * kCnssEmployerRate;
            t.cnssPrevMonth = pay.value(1).toDouble();
        }
    } else {
        t.cnssMonth = expensesMonth * 0.12;
        t.cnssPrevMonth = t.cnssMonth * 0.95;
    }

    t.otherTaxesMonth = base * 0.03;
    t.totalChargesMonth = t.tvaMonth + t.cnssMonth + t.otherTaxesMonth;
    if (base > 1e-6) {
        t.chargesPctOfBudget = (t.totalChargesMonth / base) * 100.0;
    }
    return t;
}

QString FinanceAccountantEngine::loadMemoryContext(QSqlDatabase db) const
{
    const QList<HistoryEntry> entries = FinanceAiDatabase::loadRecentHistory(db, QString(), 6);
    if (entries.isEmpty()) {
        return QStringLiteral("Aucune analyse historique enregistree (premiere execution).");
    }

    QStringList lines;
    lines << QStringLiteral("Historique des analyses IA (memoire) :");
    for (const HistoryEntry &e : entries) {
        lines << QStringLiteral("- [%1] %2 | Score %3 | %4")
                     .arg(e.createdAt.toString(QStringLiteral("dd/MM/yyyy HH:mm")),
                          e.analysisType,
                          QString::number(e.globalScore),
                          e.summary.left(120));
    }
    return lines.join(QLatin1Char('\n'));
}

void FinanceAccountantEngine::computeMonthlySeries(QSqlDatabase db, AccountantReport *report) const
{
    if (!report) {
        return;
    }
    QDate cursor = QDate::currentDate().addMonths(-5);
    for (int i = 0; i < 6; ++i) {
        const int y = cursor.year();
        const int m = cursor.month();
        QSqlQuery q(db);
        q.prepare(QStringLiteral(
            "SELECT "
            "NVL(SUM(CASE WHEN ID_CLIENT IS NOT NULL THEN PRIX_UNITAIRE*QUANTITE ELSE 0 END),0), "
            "NVL(SUM(CASE WHEN ID_FOURNISSEUR IS NOT NULL THEN PRIX_UNITAIRE*QUANTITE ELSE 0 END),0) "
            "FROM FACTURE "
            "WHERE EXTRACT(YEAR FROM DATE_FACTURATION)=:y AND EXTRACT(MONTH FROM DATE_FACTURATION)=:mo"));
        q.bindValue(QStringLiteral(":y"), y);
        q.bindValue(QStringLiteral(":mo"), m);
        double rev = 0.0;
        double exp = 0.0;
        if (q.exec() && q.next()) {
            rev = q.value(0).toDouble();
            exp = q.value(1).toDouble();
        }
        const QString label = cursor.toString(QStringLiteral("MMM yyyy"));
        report->monthlyRevenue.append({label, rev});
        report->monthlyExpenses.append({label, exp});
        cursor = cursor.addMonths(1);
    }
}

AccountantReport FinanceAccountantEngine::analyze(const QString &connectionName) const
{
    AccountantReport report;
    QSqlDatabase db = connectionName.isEmpty()
                          ? QSqlDatabase::database()
                          : QSqlDatabase::database(connectionName);
    if (!db.isOpen()) {
        report.alerts << QStringLiteral("Connexion base de donnees indisponible.");
        return report;
    }

    FinanceAiDatabase::ensureTables(db, nullptr);
    report.memoryContext = loadMemoryContext(db);
    computeMonthlySeries(db, &report);

    QSqlQuery split(db);
    if (split.exec(QStringLiteral(
            "SELECT "
            "NVL(SUM(CASE WHEN ID_CLIENT IS NOT NULL THEN PRIX_UNITAIRE*QUANTITE ELSE 0 END),0), "
            "NVL(SUM(CASE WHEN ID_FOURNISSEUR IS NOT NULL THEN PRIX_UNITAIRE*QUANTITE ELSE 0 END),0) "
            "FROM FACTURE"))
        && split.next()) {
        report.totalRevenue = split.value(0).toDouble();
        report.totalExpenses = split.value(1).toDouble();
    }

    QSqlQuery month(db);
    if (month.exec(QStringLiteral(
            "SELECT "
            "NVL(SUM(CASE WHEN TRUNC(DATE_FACTURATION,'MM')=TRUNC(SYSDATE,'MM') "
            "AND ID_CLIENT IS NOT NULL THEN PRIX_UNITAIRE*QUANTITE END),0), "
            "NVL(SUM(CASE WHEN TRUNC(DATE_FACTURATION,'MM')=ADD_MONTHS(TRUNC(SYSDATE,'MM'),-1) "
            "AND ID_CLIENT IS NOT NULL THEN PRIX_UNITAIRE*QUANTITE END),0), "
            "NVL(SUM(CASE WHEN TRUNC(DATE_FACTURATION,'MM')=TRUNC(SYSDATE,'MM') "
            "AND ID_FOURNISSEUR IS NOT NULL THEN PRIX_UNITAIRE*QUANTITE END),0), "
            "NVL(SUM(CASE WHEN TRUNC(DATE_FACTURATION,'MM')=ADD_MONTHS(TRUNC(SYSDATE,'MM'),-1) "
            "AND ID_FOURNISSEUR IS NOT NULL THEN PRIX_UNITAIRE*QUANTITE END),0) "
            "FROM FACTURE"))
        && month.next()) {
        report.revenueMonth = month.value(0).toDouble();
        report.revenuePrevMonth = month.value(1).toDouble();
        report.expensesMonth = month.value(2).toDouble();
        report.expensesPrevMonth = month.value(3).toDouble();
    }

    report.revenueEvolutionPct = pctChange(report.revenueMonth, report.revenuePrevMonth);
    report.expenseEvolutionPct = pctChange(report.expensesMonth, report.expensesPrevMonth);

    report.taxes = computeTaxCharges(db, report.revenueMonth, report.expensesMonth);
    report.netBalance =
        report.totalRevenue - report.totalExpenses - report.taxes.totalChargesMonth;

    QStringList ctx;
    ctx << QStringLiteral("=== REVENUS ===");
    ctx << QStringLiteral("Total revenus (clients): %1 TND").arg(report.totalRevenue, 0, 'f', 2);
    ctx << QStringLiteral("Mois actuel: %1 TND | Mois precedent: %2 TND | Evolution: %3%")
               .arg(report.revenueMonth, 0, 'f', 2)
               .arg(report.revenuePrevMonth, 0, 'f', 2)
               .arg(report.revenueEvolutionPct, 0, 'f', 1);
    ctx << QStringLiteral("=== DEPENSES ===");
    ctx << QStringLiteral("Total depenses (fournisseurs): %1 TND").arg(report.totalExpenses, 0, 'f', 2);
    ctx << QStringLiteral("Mois actuel: %1 TND | Mois precedent: %2 TND | Evolution: %3%")
               .arg(report.expensesMonth, 0, 'f', 2)
               .arg(report.expensesPrevMonth, 0, 'f', 2)
               .arg(report.expenseEvolutionPct, 0, 'f', 1);
    ctx << QStringLiteral("=== CHARGES (TVA / CNSS / taxes) ===");
    ctx << QStringLiteral("TVA estimee (%1%): %2 TND (mois)").arg(kTvaRate * 100.0, 0, 'f', 0).arg(report.taxes.tvaMonth, 0, 'f', 2);
    ctx << QStringLiteral("CNSS / paie: %1 TND (mois) | Source paie: %2")
               .arg(report.taxes.cnssMonth, 0, 'f', 2)
               .arg(report.taxes.payrollDataAvailable ? QStringLiteral("HR_PAYROLL") : QStringLiteral("estimation"));
    ctx << QStringLiteral("Autres charges estimees: %1 TND").arg(report.taxes.otherTaxesMonth, 0, 'f', 2);
    ctx << QStringLiteral("Total charges: %1 TND (%2% du budget)")
               .arg(report.taxes.totalChargesMonth, 0, 'f', 2)
               .arg(report.taxes.chargesPctOfBudget, 0, 'f', 1);
    ctx << QStringLiteral("=== SOLDE ===");
    ctx << QStringLiteral("Balance nette estimee: %1 TND").arg(report.netBalance, 0, 'f', 2);
    ctx << report.memoryContext;
    report.statsContext = ctx.join(QLatin1Char('\n'));

    int score = 72;
    if (report.revenueEvolutionPct >= 3.0) {
        score += 8;
    } else if (report.revenueEvolutionPct <= -10.0) {
        score -= 12;
    }
    if (report.expenseEvolutionPct > report.revenueEvolutionPct + 10.0) {
        score -= 15;
    }
    if (report.revenueMonth > report.expensesMonth + report.taxes.totalChargesMonth) {
        score += 10;
    } else if (report.expensesMonth + report.taxes.totalChargesMonth > report.revenueMonth * 1.05
               && report.revenueMonth > 0) {
        score -= 18;
    }
    if (report.taxes.chargesPctOfBudget > 25.0) {
        score -= 8;
    }
    report.healthScore = qBound(0, score, 100);
    report.situationLabel = healthLabel(report.healthScore);
    report.riskLevel = report.healthScore >= 60 ? QStringLiteral("Modere") : QStringLiteral("Eleve");

    if (report.expensesMonth + report.taxes.totalChargesMonth > report.revenueMonth
        && report.revenueMonth > 1e-6) {
        const double gap = ((report.expensesMonth + report.taxes.totalChargesMonth - report.revenueMonth)
                            / report.revenueMonth)
                           * 100.0;
        report.alerts << QStringLiteral(
            "Risque financier : les depenses et charges depassent les revenus de %1%.")
                           .arg(QString::number(gap, 'f', 0));
    }
    if (report.expenseEvolutionPct >= 18.0) {
        report.alerts << QStringLiteral(
            "Les depenses ont augmente de %1% ce mois-ci (CNSS, fournisseurs, charges).")
                           .arg(QString::number(report.expenseEvolutionPct, 'f', 0));
    }
    if (report.taxes.chargesPctOfBudget >= 22.0) {
        report.alerts << QStringLiteral(
            "Les charges fiscales et sociales representent %1% du budget — impact sur la rentabilite.")
                           .arg(QString::number(report.taxes.chargesPctOfBudget, 'f', 0));
    }
    if (report.taxes.tvaMonth > report.taxes.tvaPrevMonth * 1.25 && report.taxes.tvaPrevMonth > 0) {
        report.alerts << QStringLiteral("TVA anormalement elevee detectee ce mois-ci.");
    }
    if (report.taxes.cnssMonth > report.taxes.cnssPrevMonth * 1.15 && report.taxes.cnssPrevMonth > 0) {
        report.alerts << QStringLiteral(
            "Comparé au mois precedent : les charges CNSS ont augmente de %1%.")
                           .arg(QString::number(
                               pctChange(report.taxes.cnssMonth, report.taxes.cnssPrevMonth),
                               'f',
                               0));
    }
    if (report.revenueEvolutionPct <= -12.0) {
        report.alerts << QStringLiteral("Baisse de rentabilite : revenus en recul.");
    }

    if (report.expenseEvolutionPct > report.revenueEvolutionPct) {
        report.recommendations << QStringLiteral(
            "Reduire les depenses operationnelles pour ameliorer la marge beneficiaire.");
    }
    if (report.taxes.chargesPctOfBudget > 20.0) {
        report.recommendations << QStringLiteral(
            "Optimiser les charges fixes (TVA, CNSS) pour ameliorer la marge nette.");
    }
    if (report.revenueMonth > report.expensesMonth) {
        report.recommendations << QStringLiteral(
            "Maintenir la politique de tresorerie actuelle — excedent positif.");
    } else {
        report.recommendations << QStringLiteral(
            "Negocier les contrats fournisseurs et accelerer les encaissements clients.");
    }
    if (report.healthScore >= 75) {
        report.recommendations << QStringLiteral(
            "Situation saine — planifier un suivi comptable mensuel.");
    }

    const double nextRev = report.revenueMonth * (1.0 + report.revenueEvolutionPct / 200.0);
    const double revTrendPct = qBound(-15.0, report.revenueEvolutionPct / 2.0, 15.0);
    report.forecasts << QStringLiteral(
                          "Prevision mois prochain : revenus estimes %1 TND (tendance %2%3%)")
                          .arg(nextRev, 0, 'f', 2)
                          .arg(revTrendPct >= 0 ? QStringLiteral("+") : QString())
                          .arg(revTrendPct, 0, 'f', 0);
    report.forecasts << QStringLiteral("Depenses CNSS / fournisseurs : legere %1")
                          .arg(report.expenseEvolutionPct > 5 ? QStringLiteral("hausse")
                                                              : QStringLiteral("stabilite"));
    report.forecasts << QStringLiteral(
        "Situation globale : %1").arg(report.situationLabel);

    if (report.alerts.isEmpty()) {
        report.alerts << QStringLiteral("Aucune alerte critique — indicateurs dans les normes.");
    }

    return report;
}

QString FinanceAccountantEngine::buildAiPrompt(const AccountantReport &report) const
{
    QStringList alerts = report.alerts;
    QStringList recos = report.recommendations;
    return QStringLiteral(
               "Tu es un expert-comptable tunisien (TVA 19%%, CNSS, gestion PME). "
               "Analyse les donnees et produis en francais :\n"
               "1) Analyse comptable synthetique\n"
               "2) Risques et alertes\n"
               "3) Recommandations professionnelles (optimisation fiscale, couts)\n"
               "4) Previsions mois prochain\n\n"
               "DONNEES STRUCTUREES :\n%1\n\n"
               "ALERTES LOCALES :\n%2\n\n"
               "RECOMMANDATIONS LOCALES :\n%3\n\n"
               "Score sante : %4/100 — %5")
        .arg(report.statsContext,
             alerts.join(QLatin1Char('\n')),
             recos.join(QLatin1Char('\n')),
             QString::number(report.healthScore),
             report.situationLabel);
}
