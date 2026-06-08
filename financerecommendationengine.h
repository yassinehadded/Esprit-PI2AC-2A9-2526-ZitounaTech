#ifndef FINANCERECOMMENDATIONENGINE_H
#define FINANCERECOMMENDATIONENGINE_H

#include <QString>
#include <QObject>

struct FinancialHealthReport {
    int     financialScore = 0;
    QString stabilityLabel;
    double  revenueMonth = 0.0;
    double  revenuePrevMonth = 0.0;
    double  clientFlow = 0.0;
    double  supplierFlow = 0.0;
    double  monthEvolutionPct = 0.0;
    QString statsContext;
    QString localSummary;
    QString aiRecommendations;
};

class FinanceRecommendationEngine : public QObject
{
    Q_OBJECT

public:
    explicit FinanceRecommendationEngine(QObject *parent = nullptr);

    FinancialHealthReport analyzeLocal(const QString &connectionName = QString());
    QString buildAiPrompt(const FinancialHealthReport &report) const;

    static QString scoreLabel(int score);
    static QString scoreColor(int score);

private:
    void appendStatsLine(QStringList *lines, const QString &line) const;
};

#endif // FINANCERECOMMENDATIONENGINE_H
