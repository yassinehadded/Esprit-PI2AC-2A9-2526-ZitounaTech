#include "schedulingengine.h"

#include "hrloadmetrics.h"
#include "leavemanager.h"

#include <QDateTime>
#include <QRandomGenerator>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

#include <algorithm>
#include <cmath>

SchedulingEngine::SchedulingEngine() {}

QVector<SchedulingEngine::Employee> SchedulingEngine::inferEmployeesFromDb(bool *ok) const
{
    if (ok)
        *ok = false;
    QVector<Employee> out;

    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen())
        return out;

    QSqlQuery q(db);
    if (!q.exec(QStringLiteral("SELECT ID, NOM, NVL(DEPART,''), NVL(POSTE,'') FROM EMPLOYEE"))) {
        return out;
    }
    while (q.next()) {
        Employee e;
        e.id = q.value(0).toInt();
        e.name = q.value(1).toString();
        e.depart = q.value(2).toString();
        e.poste = q.value(3).toString();
        e.skills = simulateSkills(e.depart, e.poste, e.id);
        out.push_back(e);
    }
    if (ok)
        *ok = true;
    return out;
}

QStringList SchedulingEngine::simulateSkills(const QString &depart, const QString &poste, int employeeId) const
{
    // Tant qu'on n'a pas une table COMPETENCE, on infère des compétences "plausibles" via poste/département.
    // Seed stable par jour pour garder une certaine cohérence visuelle.
    const quint32 seed = QDate::currentDate().toJulianDay() ^ (quint32(employeeId) * 2654435761u);
    QRandomGenerator rng(seed);

    QStringList s;
    const QString d = depart.toLower();
    const QString p = poste.toLower();

    // Base agro / presse d'olive
    if (d.contains(QStringLiteral("production")) || p.contains(QStringLiteral("op")) || p.contains(QStringLiteral("techn")))
        s << QStringLiteral("Conduite presse") << QStringLiteral("Réglage paramètres") << QStringLiteral("Sécurité machine");
    if (d.contains(QStringLiteral("qual")) || p.contains(QStringLiteral("qual")))
        s << QStringLiteral("HACCP") << QStringLiteral("Traçabilité") << QStringLiteral("Contrôle qualité");
    if (p.contains(QStringLiteral("maint")) || d.contains(QStringLiteral("maint")))
        s << QStringLiteral("Maintenance 1er niveau") << QStringLiteral("Diagnostic") << QStringLiteral("Lubrification");

    // Quelques compétences transverses
    const QStringList pool{
        QStringLiteral("Nettoyage/CIP"),
        QStringLiteral("Filtration"),
        QStringLiteral("Conditionnement"),
        QStringLiteral("ERP/Excel"),
        QStringLiteral("Gestion stocks"),
        QStringLiteral("Reporting"),
        QStringLiteral("Teamwork")
    };
    for (const QString &x : pool) {
        if (rng.generateDouble() < 0.35)
            s << x;
    }

    s.removeDuplicates();
    if (s.isEmpty())
        s << QStringLiteral("Polyvalence");
    return s;
}

QVector<SchedulingEngine::Task> SchedulingEngine::defaultTasksForOlivePress() const
{
    // Tâches types sur une semaine pour une société de presse d'olive.
    return {
        {QStringLiteral("Réception olives & tri"), {QStringLiteral("Teamwork"), QStringLiteral("Sécurité machine")}, 3, 3},
        {QStringLiteral("Extraction / Presse"), {QStringLiteral("Conduite presse"), QStringLiteral("Réglage paramètres")}, 4, 5},
        {QStringLiteral("Centrifugation"), {QStringLiteral("Réglage paramètres")}, 3, 4},
        {QStringLiteral("Filtration"), {QStringLiteral("Filtration")}, 2, 3},
        {QStringLiteral("Contrôle qualité (acidité/lot)"), {QStringLiteral("Contrôle qualité"), QStringLiteral("Traçabilité")}, 2, 4},
        {QStringLiteral("Nettoyage & CIP"), {QStringLiteral("Nettoyage/CIP"), QStringLiteral("HACCP")}, 2, 4},
        {QStringLiteral("Maintenance 1er niveau"), {QStringLiteral("Maintenance 1er niveau")}, 2, 3},
        {QStringLiteral("Conditionnement & étiquetage"), {QStringLiteral("Conditionnement"), QStringLiteral("Traçabilité")}, 3, 3},
        {QStringLiteral("Reporting fin de journée"), {QStringLiteral("Reporting")}, 1, 2},
    };
}

double SchedulingEngine::matchScore(const Employee &e, const Task &t) const
{
    if (t.requiredSkills.isEmpty())
        return 0.7;
    int hit = 0;
    for (const QString &req : t.requiredSkills) {
        if (e.skills.contains(req, Qt::CaseInsensitive))
            hit++;
    }
    return double(hit) / double(t.requiredSkills.size());
}

SchedulingEngine::ScheduleResult SchedulingEngine::generateWeekSchedule(const QVector<Employee> &employees,
                                                                        const QVector<Task> &tasks,
                                                                        const QDate &weekStart,
                                                                        const LeaveManager *leaveManager) const
{
    ScheduleResult r;
    r.employees = employees;

    // 5 jours ouvrés (lun→ven)
    QDate start = weekStart;
    if (start.dayOfWeek() != 1)
        start = start.addDays(1 - start.dayOfWeek());
    for (int i = 0; i < 5; ++i)
        r.days.push_back(start.addDays(i));

    // Charge actuelle par employé
    for (const Employee &e : employees)
        r.weeklyLoadHours.insert(e.id, 0);

    if (employees.isEmpty()) {
        r.globalWarnings << QStringLiteral("Aucun employé disponible.");
        return r;
    }
    if (tasks.isEmpty()) {
        r.globalWarnings << QStringLiteral("Aucune tâche à planifier.");
        return r;
    }

    QSqlDatabase db = QSqlDatabase::database();
    const bool dbSmart = db.isOpen();

    // On planifie chaque jour une "liste" de tâches (priorité haute d'abord).
    QVector<Task> sortedTasks = tasks;
    std::sort(sortedTasks.begin(), sortedTasks.end(), [](const Task &a, const Task &b) {
        if (a.priority != b.priority)
            return a.priority > b.priority;
        return a.durationHours > b.durationHours;
    });

    for (const QDate &day : r.days) {
        // on affecte 4 tâches par jour max (simple visuel)
        const int dailyTasks = qMin(4, sortedTasks.size());
        for (int ti = 0; ti < dailyTasks; ++ti) {
            const Task &t = sortedTasks.at(ti);

            // Choisir le meilleur employé: skills + disponibilité + charge faible
            int bestId = -1;
            double bestScore = -1.0;
            QString bestWarn;
            for (const Employee &e : employees) {
                const bool onLeave = leaveManager ? leaveManager->isOnApprovedLeave(e.id, day) : false;
                if (onLeave)
                    continue;
                const double ms = matchScore(e, t);
                const int load = r.weeklyLoadHours.value(e.id, 0);
                const double loadPenalty = double(load) / double(qMax(1, e.weeklyCapacityHours));
                double fatigueNorm = 0.38;
                if (dbSmart)
                    fatigueNorm = HrLoadMetrics::fatigueIndex(db, e.id) / 100.0;
                const double total =
                    0.58 * ms + 0.28 * (1.0 - loadPenalty) + 0.14 * (1.0 - fatigueNorm);
                if (total > bestScore) {
                    bestScore = total;
                    bestId = e.id;
                    bestWarn = (ms < 0.5) ? QStringLiteral("Match compétences faible") : QString();
                }
            }

            Assignment a;
            a.day = day;
            a.task = t;
            a.matchScore = qMax(0.0, bestScore);

            if (bestId < 0) {
                a.employeeId = 0;
                a.employeeName = QStringLiteral("Non assigné");
                a.warning = QStringLiteral("Aucun employé disponible (congés / charge)");
                r.globalWarnings << QStringLiteral("Tâche '%1' non assignée le %2.")
                                        .arg(t.name, day.toString(QStringLiteral("dd/MM/yyyy")));
            } else {
                const Employee *ep = nullptr;
                for (const Employee &e : employees) {
                    if (e.id == bestId) {
                        ep = &e;
                        break;
                    }
                }
                a.employeeId = bestId;
                a.employeeName = ep ? ep->name : QStringLiteral("Employé");
                a.warning = bestWarn;
                const int newLoad = r.weeklyLoadHours.value(bestId, 0) + t.durationHours;
                r.weeklyLoadHours[bestId] = newLoad;
            }

            // Surcharge hebdo simple
            if (a.employeeId > 0) {
                const int load = r.weeklyLoadHours.value(a.employeeId, 0);
                const Employee *ep = nullptr;
                for (const Employee &e : employees) {
                    if (e.id == a.employeeId) {
                        ep = &e;
                        break;
                    }
                }
                if (ep && load > ep->weeklyCapacityHours) {
                    a.overload = true;
                    if (!a.warning.isEmpty())
                        a.warning += QStringLiteral(" | ");
                    a.warning += QStringLiteral("Surcharge");
                }
            }

            r.assignments.push_back(a);
        }
    }

    // Congés visibles: on ajoute des "blocs" gris pour chaque employé en congé approuvé
    if (leaveManager) {
        for (const Employee &e : employees) {
            for (const QDate &day : r.days) {
                if (!leaveManager->isOnApprovedLeave(e.id, day))
                    continue;
                Assignment a;
                a.employeeId = e.id;
                a.employeeName = e.name;
                a.day = day;
                a.task.name = QStringLiteral("CONGÉ");
                a.task.durationHours = 0;
                a.onLeave = true;
                a.matchScore = 1.0;
                r.assignments.push_back(a);
            }
        }
    }

    int assignedCells = 0;
    double matchAccum = 0.0;
    int badAssign = 0;
    for (const Assignment &a : r.assignments) {
        if (a.onLeave)
            continue;
        if (a.employeeId <= 0) {
            badAssign++;
            continue;
        }
        matchAccum += a.matchScore;
        assignedCells++;
    }
    const double avgMatch = assignedCells > 0 ? (matchAccum / double(assignedCells)) : 0.55;
    r.qualityScore = std::clamp(46.0 + avgMatch * 46.0 - badAssign * 11.0, 34.0, 97.0);

    double fatigueSum = 0.0;
    int fn = 0;
    for (const Employee &e : employees) {
        double baseFat = dbSmart ? HrLoadMetrics::fatigueIndex(db, e.id) : 38.0;
        const int load = r.weeklyLoadHours.value(e.id, 0);
        const double cap = double(qMax(8, e.weeklyCapacityHours));
        const double loadStress =
            std::clamp((double(load) - cap * 0.62) / cap * 30.0, 0.0, 28.0);
        fatigueSum += std::min(100.0, baseFat + loadStress);
        fn++;
    }
    r.fatigueIndex = fn > 0 ? (fatigueSum / double(fn)) : 40.0;

    r.confidenceScore =
        dbSmart ? std::clamp(66.0 + avgMatch * 28.0 + (employees.size() > 2 ? 6.0 : 0.0), 54.0, 96.0)
                : 61.0;
    r.efficiencyGain = 0.0;

    QVector<int> empIds;
    empIds.reserve(employees.size());
    for (const Employee &e : employees)
        empIds.push_back(e.id);
    const QString otLine = HrLoadMetrics::teamOvertimeSummaryLine(db, empIds);

    r.aiReasoningLogs.clear();
    r.aiReasoningLogs << QStringLiteral("📋 Planning généré — matching moyen %1%.")
                             .arg(QString::number(avgMatch * 100.0, 'f', 0));
    if (badAssign > 0) {
        r.aiReasoningLogs << QStringLiteral("⚠️ %1 affectation(s) impossible(s) (congés / disponibilité).")
                                 .arg(badAssign);
    }
    if (!otLine.isEmpty())
        r.aiReasoningLogs << otLine;
    r.aiReasoningLogs << QStringLiteral(
        "📌 Fatigue équipe = données RH (tâches critiques, présences 7j, heures sup. 30j) + charge semaine.");

    return r;
}

SchedulingEngine::ScheduleResult SchedulingEngine::optimizeSchedule(const ScheduleResult &current,
                                                                    const LeaveManager *leaveManager) const
{
    const QDate ws = current.days.isEmpty() ? QDate::currentDate() : current.days.first();
    ScheduleResult optimized =
        generateWeekSchedule(current.employees, defaultTasksForOlivePress(), ws, leaveManager);

    const double prevQ = current.qualityScore > 1.0 ? current.qualityScore : optimized.qualityScore;
    const double prevF = current.fatigueIndex > 1.0 ? current.fatigueIndex : optimized.fatigueIndex;
    optimized.efficiencyGain = optimized.qualityScore - prevQ;

    QStringList logs;
    logs << QStringLiteral("🔁 Réoptimisation — comparaison factuelle (données RH + HS).");
    logs << QStringLiteral("📊 Qualité %1% → %2% | Fatigue équipe ~ %3% → %4%.")
                .arg(QString::number(prevQ, 'f', 1),
                     QString::number(optimized.qualityScore, 'f', 1),
                     QString::number(prevF, 'f', 1),
                     QString::number(optimized.fatigueIndex, 'f', 1));

    int showcase = 0;
    for (const auto &a : optimized.assignments) {
        if (a.employeeId <= 0 || a.onLeave)
            continue;
        if (a.matchScore > 0.86 && showcase < 4) {
            logs << QStringLiteral("✓ %1 → « %2 » (match %3%).")
                        .arg(a.employeeName,
                             a.task.name,
                             QString::number(a.matchScore * 100.0, 'f', 0));
            showcase++;
        }
    }

    if (optimized.fatigueIndex + 2.5 < prevF)
        logs << QStringLiteral("✓ Fatigue équipe estimée en baisse après rééquilibrage.");
    if (optimized.qualityScore > prevQ + 1.2)
        logs << QStringLiteral("📈 Qualité d’affectation améliorée.");

    QVector<int> ids;
    ids.reserve(current.employees.size());
    for (const Employee &e : current.employees)
        ids.push_back(e.id);
    const QString ot = HrLoadMetrics::teamOvertimeSummaryLine(QSqlDatabase::database(), ids);
    if (!ot.isEmpty())
        logs << ot;

    if (leaveManager && !current.employees.isEmpty())
        logs << QStringLiteral("📅 Prise en compte des congés approuvés sur la période.");

    logs << QStringLiteral("🎯 Optimisation terminée.");
    optimized.aiReasoningLogs = logs;

    return optimized;
}

