#include "payrollaidatabase.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {

bool execIgnoreExists(QSqlQuery &q, const QString &sql)
{
    if (q.exec(sql))
        return true;
    const QString err = q.lastError().text();
    return err.contains(QStringLiteral("ORA-00955"), Qt::CaseInsensitive)
           || err.contains(QStringLiteral("already exists"), Qt::CaseInsensitive);
}

int nextId(QSqlDatabase db, const QString &table, const QString &idCol)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT NVL(MAX(%1), 0) + 1 FROM %2").arg(idCol, table));
    if (q.exec() && q.next())
        return q.value(0).toInt();
    return 1;
}

} // namespace

namespace PayrollAiDatabase {

bool ensureTables(QSqlDatabase db, QString *errorOut)
{
    if (!db.isOpen()) {
        if (errorOut)
            *errorOut = QStringLiteral("Base de donnees fermee.");
        return false;
    }

    const QStringList ddl = {
        QStringLiteral(
            "CREATE TABLE PAYROLL_AI_ANALYSIS ("
            "ID_ANALYSIS NUMBER PRIMARY KEY,"
            "ID_EMPLOYEE NUMBER NOT NULL,"
            "PERFORMANCE_SCORE NUMBER(3),"
            "AI_ANALYSIS CLOB,"
            "CREATED_AT TIMESTAMP DEFAULT SYSTIMESTAMP)"),
        QStringLiteral(
            "CREATE TABLE PAYROLL_REWARDS ("
            "ID_REWARD_AI NUMBER PRIMARY KEY,"
            "ID_EMPLOYEE NUMBER NOT NULL,"
            "REWARD_TYPE VARCHAR2(255),"
            "REWARD_REASON CLOB,"
            "REWARD_AMOUNT NUMBER(14,2),"
            "AI_RESPONSE CLOB,"
            "CREATED_AT TIMESTAMP DEFAULT SYSTIMESTAMP)"),
        QStringLiteral(
            "CREATE TABLE PAYROLL_SANCTIONS ("
            "ID_SANCTION_AI NUMBER PRIMARY KEY,"
            "ID_EMPLOYEE NUMBER NOT NULL,"
            "SANCTION_TYPE VARCHAR2(255),"
            "SANCTION_REASON CLOB,"
            "AI_RESPONSE CLOB,"
            "CREATED_AT TIMESTAMP DEFAULT SYSTIMESTAMP)"),
        QStringLiteral(
            "CREATE TABLE PAYROLL_BONUS_SUGGESTIONS ("
            "ID_BONUS NUMBER PRIMARY KEY,"
            "ID_EMPLOYEE NUMBER NOT NULL,"
            "SUGGESTED_BONUS NUMBER(14,2),"
            "REASON CLOB,"
            "AI_RESPONSE CLOB,"
            "CREATED_AT TIMESTAMP DEFAULT SYSTIMESTAMP)")
    };

    for (const QString &sql : ddl) {
        QSqlQuery q(db);
        if (!execIgnoreExists(q, sql)) {
            if (errorOut)
                *errorOut = q.lastError().text();
            return false;
        }
    }
    return true;
}

bool saveAnalysis(QSqlDatabase db,
                  int employeeId,
                  int performanceScore,
                  const QString &aiAnalysis,
                  QString *errorOut)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO PAYROLL_AI_ANALYSIS (ID_ANALYSIS, ID_EMPLOYEE, PERFORMANCE_SCORE, AI_ANALYSIS) "
        "VALUES (:id, :emp, :score, :txt)"));
    q.bindValue(QStringLiteral(":id"),
                nextId(db, QStringLiteral("PAYROLL_AI_ANALYSIS"), QStringLiteral("ID_ANALYSIS")));
    q.bindValue(QStringLiteral(":emp"), employeeId);
    q.bindValue(QStringLiteral(":score"), performanceScore);
    q.bindValue(QStringLiteral(":txt"), aiAnalysis);
    if (!q.exec()) {
        if (errorOut)
            *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

bool saveBonusSuggestion(QSqlDatabase db,
                         int employeeId,
                         double suggestedBonus,
                         const QString &reason,
                         const QString &aiResponse,
                         QString *errorOut)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO PAYROLL_BONUS_SUGGESTIONS "
        "(ID_BONUS, ID_EMPLOYEE, SUGGESTED_BONUS, REASON, AI_RESPONSE) "
        "VALUES (:id, :emp, :amt, :reason, :ai)"));
    q.bindValue(QStringLiteral(":id"),
                nextId(db, QStringLiteral("PAYROLL_BONUS_SUGGESTIONS"), QStringLiteral("ID_BONUS")));
    q.bindValue(QStringLiteral(":emp"), employeeId);
    q.bindValue(QStringLiteral(":amt"), suggestedBonus);
    q.bindValue(QStringLiteral(":reason"), reason);
    q.bindValue(QStringLiteral(":ai"), aiResponse);
    if (!q.exec()) {
        if (errorOut)
            *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

bool saveRewardSuggestion(QSqlDatabase db,
                          int employeeId,
                          const QString &rewardType,
                          const QString &reason,
                          double rewardAmount,
                          const QString &aiResponse,
                          QString *errorOut)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO PAYROLL_REWARDS "
        "(ID_REWARD_AI, ID_EMPLOYEE, REWARD_TYPE, REWARD_REASON, REWARD_AMOUNT, AI_RESPONSE) "
        "VALUES (:id, :emp, :typ, :reason, :amt, :ai)"));
    q.bindValue(QStringLiteral(":id"),
                nextId(db, QStringLiteral("PAYROLL_REWARDS"), QStringLiteral("ID_REWARD_AI")));
    q.bindValue(QStringLiteral(":emp"), employeeId);
    q.bindValue(QStringLiteral(":typ"), rewardType);
    q.bindValue(QStringLiteral(":reason"), reason);
    q.bindValue(QStringLiteral(":amt"), rewardAmount);
    q.bindValue(QStringLiteral(":ai"), aiResponse);
    if (!q.exec()) {
        if (errorOut)
            *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

bool saveSanctionSuggestion(QSqlDatabase db,
                            int employeeId,
                            const QString &sanctionType,
                            const QString &reason,
                            const QString &aiResponse,
                            QString *errorOut)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO PAYROLL_SANCTIONS "
        "(ID_SANCTION_AI, ID_EMPLOYEE, SANCTION_TYPE, SANCTION_REASON, AI_RESPONSE) "
        "VALUES (:id, :emp, :typ, :reason, :ai)"));
    q.bindValue(QStringLiteral(":id"),
                nextId(db, QStringLiteral("PAYROLL_SANCTIONS"), QStringLiteral("ID_SANCTION_AI")));
    q.bindValue(QStringLiteral(":emp"), employeeId);
    q.bindValue(QStringLiteral(":typ"), sanctionType);
    q.bindValue(QStringLiteral(":reason"), reason);
    q.bindValue(QStringLiteral(":ai"), aiResponse);
    if (!q.exec()) {
        if (errorOut)
            *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

QList<PayrollAiHistoryRow> loadAnalysisHistory(QSqlDatabase db, int employeeId, int limit)
{
    QList<PayrollAiHistoryRow> rows;
    if (!db.isOpen() || employeeId <= 0)
        return rows;

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT ID_ANALYSIS, ID_EMPLOYEE, PERFORMANCE_SCORE, AI_ANALYSIS, CREATED_AT "
        "FROM PAYROLL_AI_ANALYSIS WHERE ID_EMPLOYEE = :emp "
        "ORDER BY CREATED_AT DESC"));
    q.bindValue(QStringLiteral(":emp"), employeeId);
    if (!q.exec())
        return rows;

    int n = 0;
    while (q.next() && n < limit) {
        PayrollAiHistoryRow row;
        row.id = q.value(0).toInt();
        row.employeeId = q.value(1).toInt();
        row.performanceScore = q.value(2).toInt();
        row.aiAnalysis = q.value(3).toString();
        row.createdAt = q.value(4).toDateTime();
        rows.append(row);
        ++n;
    }
    return rows;
}

} // namespace PayrollAiDatabase
