#ifndef FINANCEFRAUDANALYZER_H
#define FINANCEFRAUDANALYZER_H

#include <QDate>
#include <QList>
#include <QString>
#include <QObject>

struct FinanceTransaction {
    int     idFacture = 0;
    double  montant = 0.0;
    QDate   date;
    QString typeFacture;
    QString entreprise;
    QString description;
    int     idClient = 0;
    int     idFournisseur = 0;
};

struct FraudAnalysisRow {
    FinanceTransaction transaction;
    int     riskScore = 0;
    QString riskLevel;
    QString anomalyType;
    QString localExplanation;
    QString aiAnalysis;
    bool    isDuplicate = false;
    bool    isAmountAnomaly = false;
    bool    isBehaviorAnomaly = false;
};

class FinanceFraudAnalyzer : public QObject
{
    Q_OBJECT

public:
    explicit FinanceFraudAnalyzer(QObject *parent = nullptr);

    QList<FraudAnalysisRow> analyzeLocal(const QString &connectionName = QString());
    QString buildAiPrompt(const QList<FraudAnalysisRow> &rows) const;
    int globalSecurityScore(const QList<FraudAnalysisRow> &rows) const;

    static QString riskLevelFromScore(int score);
    static QString riskColor(int score);

signals:
    void analysisProgress(const QString &message);

private:
    QList<FinanceTransaction> loadTransactions(const QString &connectionName) const;
    void detectDuplicates(QList<FraudAnalysisRow> *rows) const;
    void detectAmountAnomalies(QList<FraudAnalysisRow> *rows,
                               double mean,
                               double stdDev) const;
    void detectBehaviorAnomalies(QList<FraudAnalysisRow> *rows,
                                 const QList<FinanceTransaction> &all) const;
    void computeRiskScores(QList<FraudAnalysisRow> *rows) const;
};

#endif // FINANCEFRAUDANALYZER_H
