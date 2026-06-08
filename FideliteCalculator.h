#ifndef FIDELITECALCULATOR_H
#define FIDELITECALCULATOR_H

#include "FideliteScore.h"

#include <QObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QList>
#include <QString>

class FideliteCalculator : public QObject
{
    Q_OBJECT

public:
    explicit FideliteCalculator(const QString &connectionName = QString(),
                                QObject *parent = nullptr);

    QList<FideliteScore> calculerTous();
    FideliteScore        calculerPourClient(int clientId);

private:
    QString m_connectionName;

    QSqlDatabase database() const;

    FideliteScore buildFromQueryRow(QSqlQuery &query);
    void          applyScoring(FideliteScore *score) const;

    int     scoreFrequence(int nbCommandes) const;
    int     scoreQuantite(double totalKg) const;
    int     scoreAnciennete(int jours) const;
    int     scoreRecence(int jours, bool jamaisCommande) const;
    QString determineBadge(int scoreTotal) const;
    QString couleurBadgeFor(const QString &badge) const;

    QString sqlLoadAll() const;
    QString sqlLoadOne() const;
    bool    isSqliteDriver() const;
};

#endif // FIDELITECALCULATOR_H
