#ifndef HRLOADMETRICS_H
#define HRLOADMETRICS_H

#include <QDate>
#include <QString>
#include <QVector>

class QSqlDatabase;

namespace HrLoadMetrics {

/// Somme des EXTRA_HOURS sur [from, to] (Oracle HR_OVERTIME). Retourne false si requête impossible.
bool sumOvertimeHours(QSqlDatabase db, int employeeId, const QDate &from, const QDate &to, double *outHours);

/// Agrège les HS pour un mois calendaire (EXTRACT, plus fiable que BETWEEN avec certains pilotes ODBC).
bool sumOvertimeHoursForCalendarMonth(QSqlDatabase db, int employeeId, int year, int month, double *outHours);

/// Indice fatigue 0..100 (tâches critiques, assiduité 7j, HS sur 30j) — aligné avec HrFactorsWidget.
double fatigueIndex(QSqlDatabase db, int employeeId);

/// Productivité dérivée des tâches HR_TASKS (0..100), même logique que PlanningWidget.
double taskProductivityPercent(QSqlDatabase db, int employeeId);

/// Heures sup. mois calendaire de \a monthAnyDay.
bool overtimeHoursInCalendarMonth(QSqlDatabase db, int employeeId, const QDate &monthAnyDay, double *outHours);

/// Résumé pour logs (IDs employés), sans NOMS pour éviter requêtes supplémentaires.
QString teamOvertimeSummaryLine(QSqlDatabase db, const QVector<int> &employeeIds);

} // namespace HrLoadMetrics

#endif // HRLOADMETRICS_H
