#ifndef FINANCEACCOUNTANTENGINE_H
#define FINANCEACCOUNTANTENGINE_H

#include <QList>
#include <QPair>
#include <QString>

struct FinanceTaxCharges {
    double tvaMonth = 0.0;
    double tvaPrevMonth = 0.0;
    double cnssMonth = 0.0;
    double cnssPrevMonth = 0.0;
    double otherTaxesMonth = 0.0;
    double totalChargesMonth = 0.0;
    double chargesPctOfBudget = 0.0;
    bool   payrollDataAvailable = false;
};

struct AccountantReport {
    double totalRevenue = 0.0;
    double totalExpenses = 0.0;
    double netBalance = 0.0;
    double revenueMonth = 0.0;
    double revenuePrevMonth = 0.0;
    double expensesMonth = 0.0;
    double expensesPrevMonth = 0.0;
    double revenueEvolutionPct = 0.0;
    double expenseEvolutionPct = 0.0;
    FinanceTaxCharges taxes;
    int    healthScore = 0;
    QString situationLabel;
    QString riskLevel;
    QList<QString> alerts;
    QList<QString> recommendations;
    QList<QString> forecasts;
    QString statsContext;
    QString memoryContext;
    QList<QPair<QString, double>> monthlyRevenue;
    QList<QPair<QString, double>> monthlyExpenses;
};

class FinanceAccountantEngine
{
public:
    AccountantReport analyze(const QString &connectionName = QString()) const;
    QString buildAiPrompt(const AccountantReport &report) const;

    static QString healthLabel(int score);
    static QString healthColor(int score);
    static constexpr double kTvaRate = 0.19;
    static constexpr double kCnssEmployerRate = 0.165;

private:
    bool tableExists(class QSqlDatabase db, const QString &table) const;
    FinanceTaxCharges computeTaxCharges(class QSqlDatabase db,
                                        double revenueMonth,
                                        double expensesMonth) const;
    QString loadMemoryContext(class QSqlDatabase db) const;
    void computeMonthlySeries(class QSqlDatabase db, AccountantReport *report) const;
};

#endif // FINANCEACCOUNTANTENGINE_H
