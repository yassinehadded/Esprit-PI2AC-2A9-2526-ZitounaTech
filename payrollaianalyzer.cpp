#include "payrollaianalyzer.h"

#include "hrloadmetrics.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlQuery>

#include <algorithm>
#include <cmath>

namespace {

int countForPeriod(QSqlDatabase db,
                   int employeeId,
                   int year,
                   int month,
                   const QString &sql)
{
    QSqlQuery q(db);
    q.prepare(sql);
    q.bindValue(QStringLiteral(":id"), employeeId);
    q.bindValue(QStringLiteral(":y"), year);
    q.bindValue(QStringLiteral(":m"), month);
    if (q.exec() && q.next())
        return q.value(0).toInt();
    return 0;
}

double reliabilityForPeriod(QSqlDatabase db, int employeeId, int year, int month)
{
    int total = 0;
    int present = 0;
    int lateMin = 0;

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT STATUS, LATE_MINUTES FROM HR_ATTENDANCE_LOG "
        "WHERE ID_EMPLOYEE = :id "
        "AND EXTRACT(YEAR FROM RECORD_DATE) = :y "
        "AND EXTRACT(MONTH FROM RECORD_DATE) = :m"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    q.bindValue(QStringLiteral(":y"), year);
    q.bindValue(QStringLiteral(":m"), month);
    if (q.exec()) {
        while (q.next()) {
            ++total;
            const QString st = q.value(0).toString().trimmed().toUpper();
            if (st == QStringLiteral("PRESENT") || st == QStringLiteral("LATE"))
                ++present;
            lateMin += q.value(1).toInt();
        }
    }

    double score = 82.0;
    if (total > 0)
        score = (static_cast<double>(present) / total) * 100.0;
    score -= std::min(lateMin / 12.0, 28.0);
    return std::clamp(score, 0.0, 100.0);
}

double productivityForPeriod(QSqlDatabase db, int employeeId, int year, int month)
{
    const QDate start(year, month, 1);
    if (!start.isValid())
        return HrLoadMetrics::taskProductivityPercent(db, employeeId);

    const QDate end = start.addDays(start.daysInMonth() - 1);
    double points = 0.0;
    double maxPoints = 0.0;
    int completed = 0;
    int expected = 0;

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT STATUS, DIFFICULTY, DEADLINE FROM HR_TASKS WHERE ID_EMPLOYEE = :id "
        "AND DEADLINE >= TO_DATE(:sd, 'YYYY-MM-DD') AND DEADLINE <= TO_DATE(:ed, 'YYYY-MM-DD')"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    q.bindValue(QStringLiteral(":sd"), start.toString(QStringLiteral("yyyy-MM-dd")));
    q.bindValue(QStringLiteral(":ed"), end.toString(QStringLiteral("yyyy-MM-dd")));
    if (!q.exec())
        return HrLoadMetrics::taskProductivityPercent(db, employeeId);

    while (q.next()) {
        QString status = q.value(0).toString().trimmed().toUpper();
        int diff = q.value(1).toInt();
        if (diff < 1)
            diff = 1;
        const QDate deadline = q.value(2).toDate();
        if (status == QStringLiteral("COMPLETED")) {
            ++expected;
            ++completed;
            maxPoints += diff;
            points += diff;
        } else if (deadline < QDate::currentDate()) {
            ++expected;
            maxPoints += diff;
        }
    }
    if (expected == 0)
        return HrLoadMetrics::taskProductivityPercent(db, employeeId);
    double prod = (points / maxPoints) * 100.0;
    if (completed == expected && expected > 0)
        prod += 8.0;
    return std::clamp(prod, 0.0, 100.0);
}

} // namespace

namespace PayrollAiAnalyzer {

PayrollHrSnapshot buildSnapshot(QSqlDatabase db, int employeeId, int year, int month)
{
    PayrollHrSnapshot s;
    s.employeeId = employeeId;
    s.year = year;
    s.month = month;

    if (!db.isOpen() || employeeId <= 0)
        return s;

    QSqlQuery emp(db);
    emp.prepare(QStringLiteral(
        "SELECT NOM, NVL(DEPART,''), NVL(POSTE,'') FROM EMPLOYEE WHERE ID = :id"));
    emp.bindValue(QStringLiteral(":id"), employeeId);
    if (emp.exec() && emp.next()) {
        s.employeeName = emp.value(0).toString();
        s.department = emp.value(1).toString();
        s.poste = emp.value(2).toString();
    }

    s.presentDays = countForPeriod(db, employeeId, year, month, QStringLiteral(
        "SELECT COUNT(*) FROM HR_ATTENDANCE_LOG WHERE ID_EMPLOYEE = :id "
        "AND EXTRACT(YEAR FROM RECORD_DATE) = :y AND EXTRACT(MONTH FROM RECORD_DATE) = :m "
        "AND TRIM(UPPER(STATUS)) IN ('PRESENT','LATE')"));
    s.absentDays = countForPeriod(db, employeeId, year, month, QStringLiteral(
        "SELECT COUNT(*) FROM HR_ATTENDANCE_LOG WHERE ID_EMPLOYEE = :id "
        "AND EXTRACT(YEAR FROM RECORD_DATE) = :y AND EXTRACT(MONTH FROM RECORD_DATE) = :m "
        "AND TRIM(UPPER(STATUS)) = 'ABSENT'"));
    s.lateEvents = countForPeriod(db, employeeId, year, month, QStringLiteral(
        "SELECT COUNT(*) FROM HR_ATTENDANCE_LOG WHERE ID_EMPLOYEE = :id "
        "AND EXTRACT(YEAR FROM RECORD_DATE) = :y AND EXTRACT(MONTH FROM RECORD_DATE) = :m "
        "AND TRIM(UPPER(STATUS)) = 'LATE'"));

    QSqlQuery lateQ(db);
    lateQ.prepare(QStringLiteral(
        "SELECT NVL(SUM(LATE_MINUTES),0) FROM HR_ATTENDANCE_LOG WHERE ID_EMPLOYEE = :id "
        "AND EXTRACT(YEAR FROM RECORD_DATE) = :y AND EXTRACT(MONTH FROM RECORD_DATE) = :m"));
    lateQ.bindValue(QStringLiteral(":id"), employeeId);
    lateQ.bindValue(QStringLiteral(":y"), year);
    lateQ.bindValue(QStringLiteral(":m"), month);
    if (lateQ.exec() && lateQ.next())
        s.totalLateMinutes = lateQ.value(0).toInt();

    HrLoadMetrics::sumOvertimeHoursForCalendarMonth(db, employeeId, year, month, &s.overtimeHours);

    QSqlQuery otPay(db);
    otPay.prepare(QStringLiteral(
        "SELECT NVL(SUM(TOTAL_PAYMENT),0) FROM HR_OVERTIME WHERE ID_EMPLOYEE = :id "
        "AND EXTRACT(YEAR FROM WORK_DATE) = :y AND EXTRACT(MONTH FROM WORK_DATE) = :m"));
    otPay.bindValue(QStringLiteral(":id"), employeeId);
    otPay.bindValue(QStringLiteral(":y"), year);
    otPay.bindValue(QStringLiteral(":m"), month);
    if (otPay.exec() && otPay.next())
        s.overtimePay = otPay.value(0).toDouble();

    s.tasksCompleted = countForPeriod(db, employeeId, year, month, QStringLiteral(
        "SELECT COUNT(*) FROM HR_TASKS WHERE ID_EMPLOYEE = :id "
        "AND TRIM(UPPER(STATUS)) = 'COMPLETED' "
        "AND EXTRACT(YEAR FROM DEADLINE) = :y AND EXTRACT(MONTH FROM DEADLINE) = :m"));

    QSqlQuery over(db);
    over.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM HR_TASKS WHERE ID_EMPLOYEE = :id "
        "AND TRIM(UPPER(STATUS)) != 'COMPLETED' AND DEADLINE < SYSDATE"));
    over.bindValue(QStringLiteral(":id"), employeeId);
    if (over.exec() && over.next())
        s.tasksOverdue = over.value(0).toInt();

    QSqlQuery pend(db);
    pend.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM HR_TASKS WHERE ID_EMPLOYEE = :id "
        "AND TRIM(UPPER(STATUS)) != 'COMPLETED'"));
    pend.bindValue(QStringLiteral(":id"), employeeId);
    if (pend.exec() && pend.next())
        s.tasksPending = pend.value(0).toInt();

    s.sanctionsInPeriod = countForPeriod(db, employeeId, year, month, QStringLiteral(
        "SELECT COUNT(*) FROM HR_SANCTION WHERE ID_EMPLOYEE = :id "
        "AND EXTRACT(YEAR FROM SANCTION_DATE) = :y AND EXTRACT(MONTH FROM SANCTION_DATE) = :m"));

    QSqlQuery sancTot(db);
    sancTot.prepare(QStringLiteral("SELECT COUNT(*) FROM HR_SANCTION WHERE ID_EMPLOYEE = :id"));
    sancTot.bindValue(QStringLiteral(":id"), employeeId);
    if (sancTot.exec() && sancTot.next())
        s.sanctionsTotal = sancTot.value(0).toInt();

    s.rewardsInPeriod = countForPeriod(db, employeeId, year, month, QStringLiteral(
        "SELECT COUNT(*) FROM HR_REWARD WHERE ID_EMPLOYEE = :id "
        "AND EXTRACT(YEAR FROM REWARD_DATE) = :y AND EXTRACT(MONTH FROM REWARD_DATE) = :m"));

    s.punctualityScore = reliabilityForPeriod(db, employeeId, year, month);
    s.productivityScore = productivityForPeriod(db, employeeId, year, month);

    double discipline = 88.0;
    discipline -= s.absentDays * 9.0;
    discipline -= s.lateEvents * 5.0;
    discipline -= s.sanctionsInPeriod * 14.0;
    discipline -= std::min(s.tasksOverdue * 4.0, 24.0);
    s.disciplineScore = std::clamp(discipline, 0.0, 100.0);

    s.performanceScore = std::clamp(
        (s.productivityScore * 0.55) + (s.punctualityScore * 0.25)
            + (std::max(0.0, 100.0 - HrLoadMetrics::fatigueIndex(db, employeeId)) * 0.20),
        0.0,
        100.0);

    s.rhScore = static_cast<int>(std::round(
        s.punctualityScore * 0.25 + s.productivityScore * 0.30 + s.disciplineScore * 0.25
        + s.performanceScore * 0.20));

    if (s.rhScore <= 40)
        s.riskLevel = QStringLiteral("RISQUE");
    else if (s.rhScore <= 70)
        s.riskLevel = QStringLiteral("MOYEN");
    else
        s.riskLevel = QStringLiteral("EXCELLENT");

    s.factorsSummary = QStringLiteral(
        "Periode %1/%2 — Presence %3j, Absences %4, Retards %5 (%6 min), HS %7h (%8 TND), "
        "Taches terminees %9, en retard %10, sanctions periode %11, recompenses periode %12.")
                           .arg(month)
                           .arg(year)
                           .arg(s.presentDays)
                           .arg(s.absentDays)
                           .arg(s.lateEvents)
                           .arg(s.totalLateMinutes)
                           .arg(s.overtimeHours, 0, 'f', 1)
                           .arg(s.overtimePay, 0, 'f', 2)
                           .arg(s.tasksCompleted)
                           .arg(s.tasksOverdue)
                           .arg(s.sanctionsInPeriod)
                           .arg(s.rewardsInPeriod);
    return s;
}

QString buildContextJson(const PayrollHrSnapshot &s)
{
    QJsonObject o;
    o.insert(QStringLiteral("employee_id"), s.employeeId);
    o.insert(QStringLiteral("name"), s.employeeName);
    o.insert(QStringLiteral("department"), s.department);
    o.insert(QStringLiteral("poste"), s.poste);
    o.insert(QStringLiteral("period"), QStringLiteral("%1-%2").arg(s.year).arg(s.month, 2, 10, QChar('0')));
    o.insert(QStringLiteral("present_days"), s.presentDays);
    o.insert(QStringLiteral("absent_days"), s.absentDays);
    o.insert(QStringLiteral("late_events"), s.lateEvents);
    o.insert(QStringLiteral("late_minutes"), s.totalLateMinutes);
    o.insert(QStringLiteral("overtime_hours"), s.overtimeHours);
    o.insert(QStringLiteral("overtime_pay_tnd"), s.overtimePay);
    o.insert(QStringLiteral("tasks_completed"), s.tasksCompleted);
    o.insert(QStringLiteral("tasks_overdue"), s.tasksOverdue);
    o.insert(QStringLiteral("sanctions_period"), s.sanctionsInPeriod);
    o.insert(QStringLiteral("sanctions_total"), s.sanctionsTotal);
    o.insert(QStringLiteral("rewards_period"), s.rewardsInPeriod);
    o.insert(QStringLiteral("rh_score"), s.rhScore);
    o.insert(QStringLiteral("punctuality"), s.punctualityScore);
    o.insert(QStringLiteral("productivity"), s.productivityScore);
    o.insert(QStringLiteral("discipline"), s.disciplineScore);
    o.insert(QStringLiteral("performance"), s.performanceScore);
    o.insert(QStringLiteral("summary"), s.factorsSummary);
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

QString meritLabel(int rhScore)
{
    if (rhScore <= 40)
        return QStringLiteral("Employe a risque");
    if (rhScore <= 70)
        return QStringLiteral("Performance moyenne");
    return QStringLiteral("Excellent employe");
}

QString scoreBadgeHtml(int rhScore)
{
    const QString label = meritLabel(rhScore);
    QString color = QStringLiteral("#16a34a");
    QString bg = QStringLiteral("#dcfce7");
    if (rhScore <= 40) {
        color = QStringLiteral("#dc2626");
        bg = QStringLiteral("#fee2e2");
    } else if (rhScore <= 70) {
        color = QStringLiteral("#ca8a04");
        bg = QStringLiteral("#fef9c3");
    }
    return QStringLiteral(
               "<span style='background:%1;color:%2;padding:6px 12px;border-radius:20px;"
               "font-weight:700;font-size:12px;'>%3 — %4/100</span>")
        .arg(bg, color, label, QString::number(rhScore));
}

} // namespace PayrollAiAnalyzer
