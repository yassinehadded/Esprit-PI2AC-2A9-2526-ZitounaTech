#include "hrloadmetrics.h"

#include <QDate>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>

#include <algorithm>
#include <cmath>

namespace HrLoadMetrics {

bool sumOvertimeHours(QSqlDatabase db, int employeeId, const QDate &from, const QDate &to, double *outHours)
{
    if (!outHours || employeeId <= 0 || !from.isValid() || !to.isValid() || !db.isOpen()) {
        if (outHours)
            *outHours = 0.0;
        return false;
    }
    *outHours = 0.0;

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT NVL(SUM(EXTRA_HOURS), 0) FROM HR_OVERTIME "
        "WHERE ID_EMPLOYEE = :id "
        "AND WORK_DATE >= TO_DATE(:fd, 'YYYY-MM-DD') "
        "AND WORK_DATE <= TO_DATE(:td, 'YYYY-MM-DD')"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    q.bindValue(QStringLiteral(":fd"), from.toString(QStringLiteral("yyyy-MM-dd")));
    q.bindValue(QStringLiteral(":td"), to.toString(QStringLiteral("yyyy-MM-dd")));
    if (!q.exec() || !q.next())
        return false;

    *outHours = q.value(0).toDouble();
    return true;
}

bool sumOvertimeHoursForCalendarMonth(QSqlDatabase db, int employeeId, int year, int month, double *outHours)
{
    if (!outHours || employeeId <= 0 || !db.isOpen()) {
        if (outHours)
            *outHours = 0.0;
        return false;
    }
    *outHours = 0.0;

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT NVL(SUM(EXTRA_HOURS), 0) FROM HR_OVERTIME "
        "WHERE ID_EMPLOYEE = :id "
        "AND EXTRACT(YEAR FROM WORK_DATE) = :y "
        "AND EXTRACT(MONTH FROM WORK_DATE) = :m"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    q.bindValue(QStringLiteral(":y"), year);
    q.bindValue(QStringLiteral(":m"), month);

    if (q.exec() && q.next()) {
        *outHours = q.value(0).toDouble();
        return true;
    }

    const QDate start(year, month, 1);
    if (!start.isValid()) {
        return false;
    }
    const QDate end = start.addDays(start.daysInMonth() - 1);
    return sumOvertimeHours(db, employeeId, start, end, outHours);
}

bool overtimeHoursInCalendarMonth(QSqlDatabase db, int employeeId, const QDate &monthAnyDay, double *outHours)
{
    if (!monthAnyDay.isValid()) {
        if (outHours)
            *outHours = 0.0;
        return false;
    }
    return sumOvertimeHoursForCalendarMonth(db, employeeId, monthAnyDay.year(), monthAnyDay.month(), outHours);
}

double fatigueIndex(QSqlDatabase db, int employeeId)
{
    if (!db.isOpen() || employeeId <= 0)
        return 35.0;

    double fatigue = 10.0;
    QSqlQuery q(db);

    q.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM HR_TASKS WHERE ID_EMPLOYEE = :id "
        "AND TRIM(UPPER(STATUS)) != 'COMPLETED' "
        "AND TRIM(UPPER(PRIORITY)) IN ('HIGH', 'CRITICAL')"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    if (q.exec() && q.next())
        fatigue += (q.value(0).toInt() * 15.0);

    q.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM HR_ATTENDANCE_LOG WHERE ID_EMPLOYEE = :id "
        "AND TRIM(UPPER(STATUS)) = 'PRESENT' AND RECORD_DATE >= SYSDATE - 7"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    if (q.exec() && q.next()) {
        const int days = q.value(0).toInt();
        if (days > 5)
            fatigue += (days - 5) * 20.0;
        else
            fatigue += days * 2.0;
    }

    q.prepare(QStringLiteral(
        "SELECT NVL(SUM(EXTRA_HOURS), 0) FROM HR_OVERTIME "
        "WHERE ID_EMPLOYEE = :id AND WORK_DATE >= SYSDATE - 30"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    if (q.exec() && q.next()) {
        const double ot30 = q.value(0).toDouble();
        fatigue += std::min(ot30 * 1.5, 35.0);
    }

    return std::clamp(fatigue, 0.0, 100.0);
}

double taskProductivityPercent(QSqlDatabase db, int employeeId)
{
    if (!db.isOpen() || employeeId <= 0)
        return 72.0;

    int expected = 0;
    double points = 0.0;
    double maxPoints = 0.0;

    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT STATUS, DIFFICULTY, DEADLINE FROM HR_TASKS WHERE ID_EMPLOYEE = :id"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    if (!q.exec())
        return 72.0;

    while (q.next()) {
        QString status = q.value(0).toString().trimmed().toUpper();
        int diff = q.value(1).toInt();
        if (diff < 1)
            diff = 1;
        const QDate deadline = q.value(2).toDate();

        if (status == QStringLiteral("COMPLETED")) {
            expected++;
            maxPoints += diff;
            points += diff;
        } else if (deadline < QDate::currentDate()) {
            expected++;
            maxPoints += diff;
        }
    }

    if (expected == 0 || maxPoints <= 0.0)
        return 85.0;

    double productivity = (points / maxPoints) * 100.0;
    productivity = std::clamp(productivity, 0.0, 100.0);
    return productivity;
}

QString teamOvertimeSummaryLine(QSqlDatabase db, const QVector<int> &employeeIds)
{
    if (!db.isOpen() || employeeIds.isEmpty())
        return {};

    const QDate today = QDate::currentDate();
    const QDate monthStart(today.year(), today.month(), 1);
    const QDate monthEnd = monthStart.addDays(monthStart.daysInMonth() - 1);

    QStringList highLoad;
    int tracked = 0;
    for (int id : employeeIds) {
        if (id <= 0)
            continue;
        double h = 0.0;
        if (!sumOvertimeHours(db, id, monthStart, monthEnd, &h))
            continue;
        tracked++;
        if (h >= 18.0)
            highLoad.append(QStringLiteral("#%1: %2 h").arg(id).arg(QString::number(h, 'f', 1)));
    }
    if (tracked <= 0)
        return {};

    QString line = QStringLiteral("📊 Heures sup. équipe (mois en cours) : données disponibles pour %1 collaborateur(s).")
                       .arg(tracked);
    if (!highLoad.isEmpty())
        line += QStringLiteral(" Surcharge HS : %1.").arg(highLoad.join(QStringLiteral(" · ")));
    return line;
}

} // namespace HrLoadMetrics
