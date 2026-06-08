#ifndef PAYROLLAIDATABASE_H
#define PAYROLLAIDATABASE_H

#include <QDateTime>
#include <QList>
#include <QString>

class QSqlDatabase;

struct PayrollAiHistoryRow {
    int       id = 0;
    int       employeeId = 0;
    int       performanceScore = 0;
    QString   aiAnalysis;
    QDateTime createdAt;
};

namespace PayrollAiDatabase {

bool ensureTables(QSqlDatabase db, QString *errorOut = nullptr);

bool saveAnalysis(QSqlDatabase db,
                  int employeeId,
                  int performanceScore,
                  const QString &aiAnalysis,
                  QString *errorOut = nullptr);

bool saveBonusSuggestion(QSqlDatabase db,
                         int employeeId,
                         double suggestedBonus,
                         const QString &reason,
                         const QString &aiResponse,
                         QString *errorOut = nullptr);

bool saveRewardSuggestion(QSqlDatabase db,
                          int employeeId,
                          const QString &rewardType,
                          const QString &reason,
                          double rewardAmount,
                          const QString &aiResponse,
                          QString *errorOut = nullptr);

bool saveSanctionSuggestion(QSqlDatabase db,
                            int employeeId,
                            const QString &sanctionType,
                            const QString &reason,
                            const QString &aiResponse,
                            QString *errorOut = nullptr);

QList<PayrollAiHistoryRow> loadAnalysisHistory(QSqlDatabase db, int employeeId, int limit = 12);

} // namespace PayrollAiDatabase

#endif // PAYROLLAIDATABASE_H
