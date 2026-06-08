#include "financefraudanalyzer.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QtMath>
#include <algorithm>

QString FinanceFraudAnalyzer::riskLevelFromScore(int score)
{
    if (score >= 71) {
        return QStringLiteral("HIGH RISK");
    }
    if (score >= 31) {
        return QStringLiteral("MEDIUM RISK");
    }
    return QStringLiteral("LOW RISK");
}

QString FinanceFraudAnalyzer::riskColor(int score)
{
    if (score >= 71) {
        return QStringLiteral("#b71c1c");
    }
    if (score >= 31) {
        return QStringLiteral("#f57f17");
    }
    return QStringLiteral("#2e7d32");
}

FinanceFraudAnalyzer::FinanceFraudAnalyzer(QObject *parent)
    : QObject(parent)
{
}

QList<FinanceTransaction> FinanceFraudAnalyzer::loadTransactions(const QString &connectionName) const
{
    QList<FinanceTransaction> list;
    QSqlDatabase db = connectionName.isEmpty()
                          ? QSqlDatabase::database()
                          : QSqlDatabase::database(connectionName);
    if (!db.isOpen()) {
        return list;
    }

    QSqlQuery q(db);
    const QString sql = QStringLiteral(
        "SELECT ID_FACTURE, "
        "NVL(PRIX_UNITAIRE,0) * NVL(QUANTITE,0) AS MONTANT, "
        "TRUNC(DATE_FACTURATION) AS D_FACT, "
        "NVL(TYPE_FACTURE,'-'), NVL(NOM_ENTREPRISE,'-'), NVL(DESCRIPTION,''), "
        "NVL(ID_CLIENT,0), NVL(ID_FOURNISSEUR,0) "
        "FROM FACTURE ORDER BY DATE_FACTURATION DESC");

    if (!q.exec(sql)) {
        return list;
    }

    while (q.next()) {
        FinanceTransaction t;
        t.idFacture = q.value(0).toInt();
        t.montant = q.value(1).toDouble();
        t.date = q.value(2).toDate();
        t.typeFacture = q.value(3).toString();
        t.entreprise = q.value(4).toString();
        t.description = q.value(5).toString();
        t.idClient = q.value(6).toInt();
        t.idFournisseur = q.value(7).toInt();
        list.append(t);
    }
    return list;
}

QList<FraudAnalysisRow> FinanceFraudAnalyzer::analyzeLocal(const QString &connectionName)
{
    emit analysisProgress(tr("Chargement des transactions..."));
    const QList<FinanceTransaction> txs = loadTransactions(connectionName);

    QList<FraudAnalysisRow> rows;
    rows.reserve(txs.size());
    for (const FinanceTransaction &t : txs) {
        FraudAnalysisRow r;
        r.transaction = t;
        rows.append(r);
    }

    if (rows.isEmpty()) {
        return rows;
    }

    double sum = 0.0;
    for (const FraudAnalysisRow &r : rows) {
        sum += r.transaction.montant;
    }
    const double mean = sum / rows.size();
    double var = 0.0;
    for (const FraudAnalysisRow &r : rows) {
        const double d = r.transaction.montant - mean;
        var += d * d;
    }
    const double stdDev = rows.size() > 1 ? std::sqrt(var / (rows.size() - 1)) : 0.0;

    emit analysisProgress(tr("Detection des anomalies..."));
    detectDuplicates(&rows);
    detectAmountAnomalies(&rows, mean, stdDev);
    detectBehaviorAnomalies(&rows, txs);
    computeRiskScores(&rows);

    std::sort(rows.begin(), rows.end(), [](const FraudAnalysisRow &a, const FraudAnalysisRow &b) {
        return a.riskScore > b.riskScore;
    });

    return rows;
}

void FinanceFraudAnalyzer::detectDuplicates(QList<FraudAnalysisRow> *rows) const
{
    if (!rows) {
        return;
    }
    for (int i = 0; i < rows->size(); ++i) {
        for (int j = i + 1; j < rows->size(); ++j) {
            const FraudAnalysisRow &a = rows->at(i);
            const FraudAnalysisRow &b = rows->at(j);
            if (std::abs(a.transaction.montant - b.transaction.montant) > 0.01) {
                continue;
            }
            if (a.transaction.entreprise.compare(b.transaction.entreprise, Qt::CaseInsensitive) != 0) {
                continue;
            }
            const int days = std::abs(a.transaction.date.daysTo(b.transaction.date));
            if (days <= 3) {
                (*rows)[i].isDuplicate = true;
                (*rows)[j].isDuplicate = true;
                const QString msg = QObject::tr(
                    "Possible doublon detecte entre les transactions #%1 et #%2.")
                                        .arg(a.transaction.idFacture)
                                        .arg(b.transaction.idFacture);
                (*rows)[i].localExplanation += msg + QLatin1Char(' ');
                (*rows)[j].localExplanation += msg + QLatin1Char(' ');
                if ((*rows)[i].anomalyType.isEmpty()) {
                    (*rows)[i].anomalyType = QStringLiteral("DOUBLON");
                }
                if ((*rows)[j].anomalyType.isEmpty()) {
                    (*rows)[j].anomalyType = QStringLiteral("DOUBLON");
                }
            }
        }
    }
}

void FinanceFraudAnalyzer::detectAmountAnomalies(QList<FraudAnalysisRow> *rows,
                                                 double mean,
                                                 double stdDev) const
{
    if (!rows) {
        return;
    }
    const double threshold = mean + qMax(stdDev * 2.0, mean * 0.5);

    for (FraudAnalysisRow &r : *rows) {
        if (r.transaction.montant <= 0.0) {
            continue;
        }
        if (r.transaction.montant > threshold && mean > 0.0) {
            r.isAmountAnomaly = true;
            const double pct = ((r.transaction.montant - mean) / mean) * 100.0;
            r.localExplanation += QObject::tr(
                "Cette transaction depasse de %1% la moyenne habituelle (%2 TND vs moy. %3 TND). ")
                                     .arg(QString::number(pct, 'f', 0))
                                     .arg(r.transaction.montant, 0, 'f', 2)
                                     .arg(mean, 0, 'f', 2);
            if (r.anomalyType.isEmpty()) {
                r.anomalyType = QStringLiteral("MONTANT_INHABITUEL");
            }
        }
    }
}

void FinanceFraudAnalyzer::detectBehaviorAnomalies(QList<FraudAnalysisRow> *rows,
                                                   const QList<FinanceTransaction> &all) const
{
    if (!rows) {
        return;
    }
    for (FraudAnalysisRow &r : *rows) {
        int count24h = 0;
        for (const FinanceTransaction &o : all) {
            if (o.idFacture == r.transaction.idFacture) {
                continue;
            }
            const int days = std::abs(r.transaction.date.daysTo(o.date));
            if (days > 1) {
                continue;
            }
            const bool sameParty =
                (r.transaction.idClient > 0 && r.transaction.idClient == o.idClient)
                || (r.transaction.idFournisseur > 0 && r.transaction.idFournisseur == o.idFournisseur);
            if (sameParty) {
                ++count24h;
            }
        }
        if (count24h >= 2) {
            r.isBehaviorAnomaly = true;
            r.localExplanation += QObject::tr(
                "Activite inhabituelle: %1 transactions rapprochees sur la meme entite. ")
                                     .arg(count24h + 1);
            if (r.anomalyType.isEmpty()) {
                r.anomalyType = QStringLiteral("COMPORTEMENT");
            }
        }
    }
}

void FinanceFraudAnalyzer::computeRiskScores(QList<FraudAnalysisRow> *rows) const
{
    if (!rows) {
        return;
    }
    for (FraudAnalysisRow &r : *rows) {
        int score = 5;
        if (r.isAmountAnomaly) {
            score += 35;
        }
        if (r.isDuplicate) {
            score += 30;
        }
        if (r.isBehaviorAnomaly) {
            score += 25;
        }
        if (r.transaction.montant > 5000.0) {
            score += 10;
        }
        r.riskScore = qBound(0, score, 100);
        r.riskLevel = riskLevelFromScore(r.riskScore);
        r.localExplanation = r.localExplanation.trimmed();
    }
}

QString FinanceFraudAnalyzer::buildAiPrompt(const QList<FraudAnalysisRow> &rows) const
{
    QStringList lines;
    lines << QStringLiteral("Analyze these financial transactions and detect suspicious anomalies, "
                            "duplicated payments, unusual behaviors, and fraud risks.");
    lines << QStringLiteral("Reponds en francais avec: score de risque global, explication, niveau de danger, recommandations.");

    int count = 0;
    for (const FraudAnalysisRow &r : rows) {
        if (r.riskScore < 31 && !r.isDuplicate && !r.isAmountAnomaly) {
            continue;
        }
        if (++count > 15) {
            break;
        }
        lines << QStringLiteral("- Facture #%1 | %2 TND | %3 | %4 | risque %5 | %6")
                     .arg(r.transaction.idFacture)
                     .arg(r.transaction.montant, 0, 'f', 2)
                     .arg(r.transaction.date.toString(QStringLiteral("dd/MM/yyyy")))
                     .arg(r.transaction.typeFacture)
                     .arg(r.riskScore)
                     .arg(r.localExplanation.isEmpty() ? QStringLiteral("-") : r.localExplanation);
    }
    if (count == 0) {
        lines << QStringLiteral("- Aucune anomalie majeure detectee localement. Confirmer la stabilite financiere.");
    }
    return lines.join(QLatin1Char('\n'));
}

int FinanceFraudAnalyzer::globalSecurityScore(const QList<FraudAnalysisRow> &rows) const
{
    if (rows.isEmpty()) {
        return 100;
    }
    double avgRisk = 0.0;
    int high = 0;
    for (const FraudAnalysisRow &r : rows) {
        avgRisk += r.riskScore;
        if (r.riskScore >= 71) {
            ++high;
        }
    }
    avgRisk /= rows.size();
    int score = qRound(100.0 - avgRisk);
    score -= high * 5;
    return qBound(0, score, 100);
}
