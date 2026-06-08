#ifndef FINANCEAIDATABASE_H
#define FINANCEAIDATABASE_H

#include <QDateTime>
#include <QList>
#include <QString>

class QSqlDatabase;

struct HistoryEntry {
    QString   analysisType;
    int       globalScore = 0;
    QString   summary;
    QDateTime createdAt;
};

namespace FinanceAiDatabase {

bool ensureTables(QSqlDatabase db, QString *errorOut = nullptr);
bool saveFraudAnalysis(QSqlDatabase db,
                       int transactionId,
                       int riskScore,
                       const QString &anomalyType,
                       const QString &aiAnalysis,
                       const QString &riskLevel,
                       QString *errorOut = nullptr);
bool saveFraudAlert(QSqlDatabase db,
                    int transactionId,
                    const QString &message,
                    const QString &level,
                    QString *errorOut = nullptr);
bool saveRecommendation(QSqlDatabase db,
                        const QString &recommendation,
                        int financialScore,
                        const QString &type,
                        const QString &aiResponse,
                        QString *errorOut = nullptr);
bool saveHistory(QSqlDatabase db,
                 const QString &analysisType,
                 int globalScore,
                 const QString &summary,
                 QString *errorOut = nullptr);
QList<HistoryEntry> loadRecentHistory(QSqlDatabase db,
                                      const QString &typeFilter = QString(),
                                      int limit = 8);

} // namespace FinanceAiDatabase

#endif // FINANCEAIDATABASE_H
