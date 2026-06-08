#ifndef PAYROLLAIANALYZER_H
#define PAYROLLAIANALYZER_H

#include <QString>

class QSqlDatabase;

struct PayrollHrSnapshot {
    int     employeeId = 0;
    QString employeeName;
    QString department;
    QString poste;
    int     year = 0;
    int     month = 0;

    int presentDays = 0;
    int absentDays = 0;
    int lateEvents = 0;
    int totalLateMinutes = 0;

    double overtimeHours = 0.0;
    double overtimePay = 0.0;

    int tasksCompleted = 0;
    int tasksOverdue = 0;
    int tasksPending = 0;

    int sanctionsInPeriod = 0;
    int sanctionsTotal = 0;
    int rewardsInPeriod = 0;

    double punctualityScore = 0.0;
    double productivityScore = 0.0;
    double disciplineScore = 0.0;
    double performanceScore = 0.0;
    int    rhScore = 0;

    QString riskLevel;
    QString factorsSummary;
};

namespace PayrollAiAnalyzer {

PayrollHrSnapshot buildSnapshot(QSqlDatabase db,
                                int employeeId,
                                int year,
                                int month);

QString buildContextJson(const PayrollHrSnapshot &s);
QString meritLabel(int rhScore);
QString scoreBadgeHtml(int rhScore);

} // namespace PayrollAiAnalyzer

#endif // PAYROLLAIANALYZER_H
