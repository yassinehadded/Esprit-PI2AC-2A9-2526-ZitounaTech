#include "financeaidatabase.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {

bool execIgnoreExists(QSqlQuery &q, const QString &sql)
{
    if (q.exec(sql)) {
        return true;
    }
    const QString err = q.lastError().text();
    return err.contains(QStringLiteral("ORA-00955"), Qt::CaseInsensitive)
           || err.contains(QStringLiteral("already exists"), Qt::CaseInsensitive);
}

} // namespace

namespace FinanceAiDatabase {

bool ensureTables(QSqlDatabase db, QString *errorOut)
{
    if (!db.isOpen()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Base de donnees fermee.");
        }
        return false;
    }

    const QStringList ddl = {
        QStringLiteral(
            "CREATE TABLE FRAUD_ANALYSIS ("
            "ID_FRAUD_ANALYSIS NUMBER PRIMARY KEY,"
            "ID_FACTURE NUMBER,"
            "RISK_SCORE NUMBER(3),"
            "ANOMALY_TYPE VARCHAR2(255),"
            "AI_ANALYSIS CLOB,"
            "RISK_LEVEL VARCHAR2(50),"
            "DETECTED_AT TIMESTAMP DEFAULT SYSTIMESTAMP)"),
        QStringLiteral(
            "CREATE TABLE FRAUD_ALERT ("
            "ID_FRAUD_ALERT NUMBER PRIMARY KEY,"
            "ID_FACTURE NUMBER,"
            "ALERT_MESSAGE VARCHAR2(1000),"
            "ALERT_LEVEL VARCHAR2(50),"
            "CREATED_AT TIMESTAMP DEFAULT SYSTIMESTAMP)"),
        QStringLiteral(
            "CREATE TABLE FINANCIAL_RECOMMENDATION ("
            "ID_RECOMMENDATION NUMBER PRIMARY KEY,"
            "RECOMMENDATION_TEXT CLOB,"
            "FINANCIAL_SCORE NUMBER(3),"
            "RECOMMENDATION_TYPE VARCHAR2(100),"
            "AI_RESPONSE CLOB,"
            "GENERATED_AT TIMESTAMP DEFAULT SYSTIMESTAMP)"),
        QStringLiteral(
            "CREATE TABLE AI_ANALYSIS_HISTORY ("
            "ID_HISTORY NUMBER PRIMARY KEY,"
            "ANALYSIS_TYPE VARCHAR2(100),"
            "GLOBAL_SCORE NUMBER(3),"
            "SUMMARY_TEXT CLOB,"
            "CREATED_AT TIMESTAMP DEFAULT SYSTIMESTAMP)")
    };

    for (const QString &sql : ddl) {
        QSqlQuery q(db);
        if (!execIgnoreExists(q, sql)) {
            if (errorOut) {
                *errorOut = q.lastError().text();
            }
            return false;
        }
    }
    return true;
}

static int nextId(QSqlDatabase db, const QString &table, const QString &idCol)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT NVL(MAX(%1), 0) + 1 FROM %2").arg(idCol, table));
    if (q.exec() && q.next()) {
        return q.value(0).toInt();
    }
    return 1;
}

bool saveFraudAnalysis(QSqlDatabase db,
                       int transactionId,
                       int riskScore,
                       const QString &anomalyType,
                       const QString &aiAnalysis,
                       const QString &riskLevel,
                       QString *errorOut)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO FRAUD_ANALYSIS "
        "(ID_FRAUD_ANALYSIS, ID_FACTURE, RISK_SCORE, ANOMALY_TYPE, AI_ANALYSIS, RISK_LEVEL) "
        "VALUES (:id, :tx, :score, :type, :ai, :level)"));
    q.bindValue(QStringLiteral(":id"), nextId(db, QStringLiteral("FRAUD_ANALYSIS"), QStringLiteral("ID_FRAUD_ANALYSIS")));
    q.bindValue(QStringLiteral(":tx"), transactionId);
    q.bindValue(QStringLiteral(":score"), riskScore);
    q.bindValue(QStringLiteral(":type"), anomalyType);
    q.bindValue(QStringLiteral(":ai"), aiAnalysis);
    q.bindValue(QStringLiteral(":level"), riskLevel);
    if (!q.exec()) {
        if (errorOut) {
            *errorOut = q.lastError().text();
        }
        return false;
    }
    return true;
}

bool saveFraudAlert(QSqlDatabase db,
                    int transactionId,
                    const QString &message,
                    const QString &level,
                    QString *errorOut)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO FRAUD_ALERT (ID_FRAUD_ALERT, ID_FACTURE, ALERT_MESSAGE, ALERT_LEVEL) "
        "VALUES (:id, :tx, :msg, :level)"));
    q.bindValue(QStringLiteral(":id"), nextId(db, QStringLiteral("FRAUD_ALERT"), QStringLiteral("ID_FRAUD_ALERT")));
    q.bindValue(QStringLiteral(":tx"), transactionId);
    q.bindValue(QStringLiteral(":msg"), message.left(1000));
    q.bindValue(QStringLiteral(":level"), level);
    if (!q.exec()) {
        if (errorOut) {
            *errorOut = q.lastError().text();
        }
        return false;
    }
    return true;
}

bool saveRecommendation(QSqlDatabase db,
                        const QString &recommendation,
                        int financialScore,
                        const QString &type,
                        const QString &aiResponse,
                        QString *errorOut)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO FINANCIAL_RECOMMENDATION "
        "(ID_RECOMMENDATION, RECOMMENDATION_TEXT, FINANCIAL_SCORE, RECOMMENDATION_TYPE, AI_RESPONSE) "
        "VALUES (:id, :rec, :score, :type, :ai)"));
    q.bindValue(QStringLiteral(":id"), nextId(db, QStringLiteral("FINANCIAL_RECOMMENDATION"), QStringLiteral("ID_RECOMMENDATION")));
    q.bindValue(QStringLiteral(":rec"), recommendation);
    q.bindValue(QStringLiteral(":score"), financialScore);
    q.bindValue(QStringLiteral(":type"), type);
    q.bindValue(QStringLiteral(":ai"), aiResponse);
    if (!q.exec()) {
        if (errorOut) {
            *errorOut = q.lastError().text();
        }
        return false;
    }
    return true;
}

bool saveHistory(QSqlDatabase db,
                 const QString &analysisType,
                 int globalScore,
                 const QString &summary,
                 QString *errorOut)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO AI_ANALYSIS_HISTORY (ID_HISTORY, ANALYSIS_TYPE, GLOBAL_SCORE, SUMMARY_TEXT) "
        "VALUES (:id, :type, :score, :summary)"));
    q.bindValue(QStringLiteral(":id"), nextId(db, QStringLiteral("AI_ANALYSIS_HISTORY"), QStringLiteral("ID_HISTORY")));
    q.bindValue(QStringLiteral(":type"), analysisType.left(100));
    q.bindValue(QStringLiteral(":score"), globalScore);
    q.bindValue(QStringLiteral(":summary"), summary);
    if (!q.exec()) {
        if (errorOut) {
            *errorOut = q.lastError().text();
        }
        return false;
    }
    return true;
}

QList<HistoryEntry> loadRecentHistory(QSqlDatabase db, const QString &typeFilter, int limit)
{
    QList<HistoryEntry> list;
    if (!db.isOpen() || limit <= 0) {
        return list;
    }

    QString sql = QStringLiteral(
        "SELECT ANALYSIS_TYPE, GLOBAL_SCORE, SUMMARY_TEXT, CREATED_AT "
        "FROM AI_ANALYSIS_HISTORY ");
    if (!typeFilter.isEmpty()) {
        sql += QStringLiteral("WHERE ANALYSIS_TYPE = :type ");
    }
    sql += QStringLiteral("ORDER BY CREATED_AT DESC FETCH FIRST ") + QString::number(limit)
           + QStringLiteral(" ROWS ONLY");

    QSqlQuery q(db);
    q.prepare(sql);
    if (!typeFilter.isEmpty()) {
        q.bindValue(QStringLiteral(":type"), typeFilter);
    }
    if (!q.exec()) {
        return list;
    }

    while (q.next()) {
        HistoryEntry e;
        e.analysisType = q.value(0).toString();
        e.globalScore = q.value(1).toInt();
        e.summary = q.value(2).toString();
        e.createdAt = q.value(3).toDateTime();
        if (!e.createdAt.isValid()) {
            e.createdAt = QDateTime::fromString(q.value(3).toString(), Qt::ISODate);
        }
        list.append(e);
    }
    return list;
}

} // namespace FinanceAiDatabase
