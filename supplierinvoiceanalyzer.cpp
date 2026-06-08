#include "supplierinvoiceanalyzer.h"

#include <QHash>
#include <QMap>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QVector>
#include <QtMath>
#include <algorithm>

namespace {

double stdDevSample(const QVector<double> &values, double mean)
{
    if (values.size() < 2) {
        return 0.0;
    }
    double sumSq = 0.0;
    for (double v : values) {
        const double d = v - mean;
        sumSq += d * d;
    }
    return std::sqrt(sumSq / (values.size() - 1));
}

bool typeIsSupplier(const QString &type)
{
    const QString u = type.trimmed().toUpper();
    return u.contains(QStringLiteral("FOURN")) || u.contains(QStringLiteral("ACHAT"))
           || u.contains(QStringLiteral("APPRO"));
}

QString normalizePartenaireName(QString name)
{
    name = name.trimmed();
    const int suffixPos = name.lastIndexOf(QStringLiteral(" (#"));
    if (suffixPos > 0) {
        name = name.left(suffixPos).trimmed();
    }
    return name;
}

int lookupFournisseurIdByName(QSqlDatabase db, const QString &rawName, QHash<QString, int> &cache)
{
    const QString name = normalizePartenaireName(rawName);
    if (name.isEmpty()) {
        return 0;
    }
    const QString key = name.toUpper();
    if (cache.contains(key)) {
        return cache.value(key);
    }

    int foundId = 0;
    if (db.isOpen()) {
        QSqlQuery q(db);
        q.prepare(QStringLiteral(
            "SELECT ID_FOURNISSEUR FROM FOURNISSEUR "
            "WHERE UPPER(TRIM(NOM)) = UPPER(:nom) AND ROWNUM = 1"));
        q.bindValue(QStringLiteral(":nom"), name);
        if (q.exec() && q.next()) {
            foundId = q.value(0).toInt();
        }
        if (foundId <= 0) {
            QSqlQuery q2(db);
            q2.prepare(QStringLiteral(
                "SELECT ID_FOURNISSEUR FROM FOURNISSEUR "
                "WHERE UPPER(NOM) LIKE '%' || UPPER(:nom) || '%' AND ROWNUM = 1"));
            q2.bindValue(QStringLiteral(":nom"), name);
            if (q2.exec() && q2.next()) {
                foundId = q2.value(0).toInt();
            }
        }
    }

    cache.insert(key, foundId);
    return foundId;
}

} // namespace

QString SupplierInvoiceAnalyzer::derivePaymentStatus(bool hasSignature)
{
    return hasSignature ? QStringLiteral("Payee") : QStringLiteral("En attente");
}

QString SupplierInvoiceAnalyzer::scoreColor(int score)
{
    if (score >= 80) {
        return QStringLiteral("#16a34a");
    }
    if (score >= 50) {
        return QStringLiteral("#ca8a04");
    }
    return QStringLiteral("#dc2626");
}

QString SupplierInvoiceAnalyzer::statutFromScore(int score)
{
    if (score >= 80) {
        return QStringLiteral("Tres fiable");
    }
    if (score >= 50) {
        return QStringLiteral("Fiable");
    }
    return QStringLiteral("A surveiller");
}

int SupplierInvoiceAnalyzer::resolveFournisseurId(const QSqlDatabase &db,
                                                  int idFournisseurCol,
                                                  const QString &typeFacture,
                                                  const QString &nomRaisonSociale,
                                                  const QString &nomEntreprise,
                                                  QHash<QString, int> &nameToIdCache,
                                                  QHash<QString, int> &syntheticIds) const
{
    if (idFournisseurCol > 0) {
        return idFournisseurCol;
    }

    const bool supplierType = typeIsSupplier(typeFacture);
    if (!supplierType) {
        return 0;
    }

    bool ok = false;
    const int parsed = nomRaisonSociale.trimmed().toInt(&ok);
    if (ok && parsed > 0) {
        return parsed;
    }

    QString label = normalizePartenaireName(nomRaisonSociale);
    if (label.isEmpty()) {
        label = normalizePartenaireName(nomEntreprise);
    }
    if (label.isEmpty()) {
        return 0;
    }

    const int fromTable = lookupFournisseurIdByName(db, label, nameToIdCache);
    if (fromTable > 0) {
        return fromTable;
    }

    const QString synKey = label.toUpper();
    if (syntheticIds.contains(synKey)) {
        return syntheticIds.value(synKey);
    }
    const int syntheticId = -(syntheticIds.size() + 1);
    syntheticIds.insert(synKey, syntheticId);
    return syntheticId;
}

QList<SupplierInvoiceLine> SupplierInvoiceAnalyzer::loadInvoiceLines(const QString &connectionName) const
{
    QList<SupplierInvoiceLine> list;
    QSqlDatabase db = connectionName.isEmpty()
                          ? QSqlDatabase::database()
                          : QSqlDatabase::database(connectionName);
    if (!db.isOpen()) {
        return list;
    }

    QSqlQuery q(db);
    const QString sql = QStringLiteral(
        "SELECT F.ID_FACTURE, "
        "NVL(F.ID_FOURNISSEUR, 0), "
        "NVL(FR.NOM, TRIM(F.NOM_RAISON_SOCIALE)), "
        "NVL(F.PRIX_UNITAIRE, 0) * NVL(F.QUANTITE, 0), "
        "TRUNC(F.DATE_FACTURATION), "
        "NVL(F.TYPE_FACTURE, '-'), "
        "CASE WHEN F.SIGNATURE_ELEC IS NOT NULL AND LENGTH(TRIM(F.SIGNATURE_ELEC)) > 0 "
        "     THEN 1 ELSE 0 END, "
        "F.NOM_RAISON_SOCIALE, "
        "F.NOM_ENTREPRISE "
        "FROM FACTURE F "
        "LEFT JOIN FOURNISSEUR FR ON FR.ID_FOURNISSEUR = F.ID_FOURNISSEUR "
        "WHERE F.ID_FOURNISSEUR IS NOT NULL "
        "   OR UPPER(NVL(F.TYPE_FACTURE, '')) LIKE '%FOURN%' "
        "   OR UPPER(NVL(F.TYPE_FACTURE, '')) LIKE '%ACHAT%' "
        "   OR UPPER(NVL(F.TYPE_FACTURE, '')) LIKE '%APPRO%' "
        "ORDER BY F.DATE_FACTURATION DESC");

    if (!q.exec(sql)) {
        return list;
    }

    QHash<QString, int> nameToIdCache;
    QHash<QString, int> syntheticIds;

    while (q.next()) {
        const QString typeFacture = q.value(5).toString();
        const QString raison = q.value(7).toString();
        const QString nomEntreprise = q.value(8).toString();
        const int idFour = resolveFournisseurId(db,
                                                q.value(1).toInt(),
                                                typeFacture,
                                                raison,
                                                nomEntreprise,
                                                nameToIdCache,
                                                syntheticIds);
        if (idFour == 0) {
            continue;
        }

        SupplierInvoiceLine line;
        line.idFacture = q.value(0).toInt();
        line.idFournisseur = idFour;
        line.fournisseurNom = normalizePartenaireName(q.value(2).toString());
        if (line.fournisseurNom.isEmpty()) {
            line.fournisseurNom = normalizePartenaireName(raison);
        }
        if (line.fournisseurNom.isEmpty()) {
            line.fournisseurNom = normalizePartenaireName(nomEntreprise);
        }
        if (line.fournisseurNom.isEmpty()) {
            line.fournisseurNom = idFour > 0 ? QStringLiteral("Fournisseur #%1").arg(idFour)
                                             : QStringLiteral("Fournisseur (facture)");
        }
        line.montant = q.value(3).toDouble();
        line.date = q.value(4).toDate();
        line.categorie = typeFacture;
        line.statut = derivePaymentStatus(q.value(6).toInt() > 0);
        list.append(line);
    }
    return list;
}

QList<SupplierInvoiceLine> SupplierInvoiceAnalyzer::invoicesForSupplier(int idFournisseur,
                                                                      const QString &connectionName) const
{
    QList<SupplierInvoiceLine> all = loadInvoiceLines(connectionName);
    QList<SupplierInvoiceLine> filtered;
    for (const SupplierInvoiceLine &l : all) {
        if (l.idFournisseur == idFournisseur) {
            filtered.append(l);
        }
    }
    return filtered;
}

double SupplierInvoiceAnalyzer::forecastNextMonth(const QList<double> &monthlyTotals) const
{
    if (monthlyTotals.isEmpty()) {
        return 0.0;
    }
    if (monthlyTotals.size() == 1) {
        return monthlyTotals.last();
    }
    const int n = monthlyTotals.size();
    double sumX = 0.0;
    double sumY = 0.0;
    double sumXY = 0.0;
    double sumX2 = 0.0;
    for (int i = 0; i < n; ++i) {
        const double x = i;
        const double y = monthlyTotals.at(i);
        sumX += x;
        sumY += y;
        sumXY += x * y;
        sumX2 += x * x;
    }
    const double denom = n * sumX2 - sumX * sumX;
    if (std::fabs(denom) < 1e-9) {
        return monthlyTotals.last();
    }
    const double slope = (n * sumXY - sumX * sumY) / denom;
    const double intercept = (sumY - slope * sumX) / n;
    const double forecast = intercept + slope * n;
    return forecast > 0.0 ? forecast : monthlyTotals.last();
}

SupplierInvoiceKpi SupplierInvoiceAnalyzer::buildKpi(int idFournisseur,
                                                     const QString &nom,
                                                     const QString &region,
                                                     const QList<SupplierInvoiceLine> &lines) const
{
    SupplierInvoiceKpi kpi;
    kpi.idFournisseur = idFournisseur;
    kpi.nom = nom;
    kpi.region = region;
    kpi.nombreFactures = lines.size();

    if (lines.isEmpty()) {
        kpi.statutLabel = QStringLiteral("Sans facture");
        kpi.profilLabel = QStringLiteral("Inactif");
        kpi.risqueLabel = QStringLiteral("Risque eleve");
        kpi.resumeLocal = QStringLiteral("Aucune facture liee a ce fournisseur.");
        return kpi;
    }

    QVector<double> montants;
    QVector<int> dayIntervals;
    QMap<QString, double> byMonth;
    QDate minDate;
    QDate maxDate = lines.first().date;

    for (const SupplierInvoiceLine &l : lines) {
        kpi.totalFacture += l.montant;
        montants.append(l.montant);
        if (!minDate.isValid() || l.date < minDate) {
            minDate = l.date;
        }
        if (l.date > maxDate) {
            maxDate = l.date;
        }
        if (l.date > kpi.derniereFacture) {
            kpi.derniereFacture = l.date;
        }
        const QString monthKey = l.date.toString(QStringLiteral("yyyy-MM"));
        byMonth[monthKey] += l.montant;
    }

    std::sort(montants.begin(), montants.end());
    kpi.montantMoyen = kpi.totalFacture / kpi.nombreFactures;

    QList<SupplierInvoiceLine> sorted = lines;
    std::sort(sorted.begin(), sorted.end(), [](const SupplierInvoiceLine &a, const SupplierInvoiceLine &b) {
        return a.date < b.date;
    });
    for (int i = 1; i < sorted.size(); ++i) {
        dayIntervals.append(sorted.at(i - 1).date.daysTo(sorted.at(i).date));
    }

    const int spanDays = qMax(1, minDate.daysTo(maxDate) + 1);
    kpi.frequenceMois = (kpi.nombreFactures * 30.0) / spanDays;

    double meanAmt = kpi.montantMoyen;
    const double amtStd = stdDevSample(montants, meanAmt);
    const double cv = (meanAmt > 1e-6) ? (amtStd / meanAmt) : 0.0;

    double meanInterval = 0.0;
    double intervalStd = 0.0;
    if (!dayIntervals.isEmpty()) {
        for (int d : dayIntervals) {
            meanInterval += d;
        }
        meanInterval /= dayIntervals.size();
        intervalStd = stdDevSample(
            QVector<double>(dayIntervals.begin(), dayIntervals.end()), meanInterval);
    }

    kpi.regularitePct = 100.0;
    if (meanInterval > 1e-3) {
        const double irregularity = intervalStd / meanInterval;
        kpi.regularitePct = qBound(0.0, 100.0 - irregularity * 45.0, 100.0);
    }

    const QDate now = QDate::currentDate();
    const QString curKey = now.toString(QStringLiteral("yyyy-MM"));
    const QString prevKey = now.addMonths(-1).toString(QStringLiteral("yyyy-MM"));
    kpi.moisCourant = byMonth.value(curKey, 0.0);
    kpi.moisPrecedent = byMonth.value(prevKey, 0.0);
    if (kpi.moisPrecedent > 1e-6) {
        kpi.tendancePct = ((kpi.moisCourant - kpi.moisPrecedent) / kpi.moisPrecedent) * 100.0;
    } else if (kpi.moisCourant > 0.0) {
        kpi.tendancePct = 100.0;
    }

    QList<double> monthlySeries;
    QDate cursor = now.addMonths(-5);
    for (int i = 0; i < 6; ++i) {
        monthlySeries.append(byMonth.value(cursor.toString(QStringLiteral("yyyy-MM")), 0.0));
        cursor = cursor.addMonths(1);
    }
    kpi.previsionMoisProchain = forecastNextMonth(monthlySeries);
    if (kpi.moisPrecedent > 1e-6) {
        kpi.activitePct = ((kpi.previsionMoisProchain - kpi.moisPrecedent) / kpi.moisPrecedent) * 100.0;
    }

    int score = 35;
    score += qBound(0, kpi.nombreFactures * 3, 24);
    score += qBound(0, static_cast<int>(kpi.regularitePct * 0.25), 25);
    if (cv < 0.35) {
        score += 15;
    } else if (cv < 0.65) {
        score += 8;
    }
    if (kpi.tendancePct > 45.0) {
        score -= 12;
    } else if (kpi.tendancePct < -35.0) {
        score -= 8;
    } else {
        score += 6;
    }
    if (kpi.frequenceMois >= 1.0) {
        score += 8;
    }
    kpi.score = qBound(0, score, 100);

    kpi.statutLabel = statutFromScore(kpi.score);
    if (kpi.score >= 80 && cv < 0.4) {
        kpi.profilLabel = QStringLiteral("Fournisseur fiable");
    } else if (kpi.frequenceMois >= 2.0) {
        kpi.profilLabel = QStringLiteral("Activite elevee");
    } else if (kpi.tendancePct > 20.0) {
        kpi.profilLabel = QStringLiteral("Croissance des depenses");
    } else {
        kpi.profilLabel = QStringLiteral("Profil standard");
    }

    if (kpi.score >= 70 && cv < 0.5) {
        kpi.risqueLabel = QStringLiteral("Risque faible");
    } else if (kpi.score >= 45) {
        kpi.risqueLabel = QStringLiteral("Risque moyen");
    } else {
        kpi.risqueLabel = QStringLiteral("Risque eleve");
    }

    if (kpi.tendancePct >= 35.0) {
        kpi.alertes << QStringLiteral("Augmentation de %1% des depenses avec ce fournisseur.")
                           .arg(QString::number(kpi.tendancePct, 'f', 0));
    }
    if (kpi.tendancePct <= -40.0) {
        kpi.alertes << QStringLiteral("Baisse d'activite de %1% — fournisseur instable.")
                           .arg(QString::number(std::fabs(kpi.tendancePct), 'f', 0));
    }
    const double maxAmt = montants.isEmpty() ? 0.0 : montants.last();
    if (maxAmt > kpi.montantMoyen * 1.8 && kpi.montantMoyen > 0.0) {
        const double pct = ((maxAmt - kpi.montantMoyen) / kpi.montantMoyen) * 100.0;
        kpi.alertes << QStringLiteral("Montant inhabituel: depasse de %1% la moyenne habituelle.")
                           .arg(QString::number(pct, 'f', 0));
    }
    if (kpi.moisCourant > kpi.montantMoyen * 2.5 && kpi.montantMoyen > 0.0) {
        kpi.alertes << QStringLiteral("Surconsommation: depenses du mois superieures a la moyenne.");
    }

    if (kpi.tendancePct >= 35.0) {
        kpi.recommandations << QStringLiteral(
            "Renegocier les tarifs ou plafonner les commandes mensuelles.");
    } else if (kpi.tendancePct <= -40.0) {
        kpi.recommandations << QStringLiteral(
            "Verifier la continuite du partenariat (baisse d'activite importante).");
    }
    if (kpi.score >= 80) {
        kpi.recommandations << QStringLiteral(
            "Fournisseur fiable — envisager un contrat cadre ou des conditions preferentielles.");
    } else if (kpi.score < 50) {
        kpi.recommandations << QStringLiteral(
            "Diversifier les sources ou renforcer le controle des factures.");
    }
    if (kpi.montantMoyen > 0.0 && maxAmt > kpi.montantMoyen * 1.8) {
        kpi.recommandations << QStringLiteral(
            "Auditer les dernieres factures a montant eleve.");
    }
    if (kpi.recommandations.isEmpty() && kpi.alertes.isEmpty()) {
        kpi.recommandations << QStringLiteral(
            "Profil sain — maintenir un suivi mensuel des depenses.");
    }

    kpi.resumeLocal = QStringLiteral(
                          "%1 | Total: %2 TND | Factures: %3 | Moyenne: %4 TND | "
                          "Derniere facture: %5 | %6 | %7")
                          .arg(kpi.nom)
                          .arg(QString::number(kpi.totalFacture, 'f', 2))
                          .arg(kpi.nombreFactures)
                          .arg(QString::number(kpi.montantMoyen, 'f', 2))
                          .arg(kpi.derniereFacture.isValid() ? kpi.derniereFacture.toString(QStringLiteral("dd/MM/yyyy"))
                                                             : QStringLiteral("-"))
                          .arg(kpi.profilLabel)
                          .arg(kpi.risqueLabel);
    return kpi;
}

SupplierPortfolioReport SupplierInvoiceAnalyzer::analyze(const QString &connectionName) const
{
    SupplierPortfolioReport report;
    const QList<SupplierInvoiceLine> lines = loadInvoiceLines(connectionName);
    report.lignes = lines;
    report.totalFacturesLiees = lines.size();

    QMap<int, QList<SupplierInvoiceLine>> bySupplier;
    for (const SupplierInvoiceLine &l : lines) {
        report.depensesTotales += l.montant;
        bySupplier[l.idFournisseur].append(l);
    }

    QSqlDatabase db = connectionName.isEmpty()
                          ? QSqlDatabase::database()
                          : QSqlDatabase::database(connectionName);

    int scoreSum = 0;
    for (auto it = bySupplier.constBegin(); it != bySupplier.constEnd(); ++it) {
        const int idFour = it.key();
        QString nom;
        QString region;
        if (idFour > 0 && db.isOpen()) {
            QSqlQuery fq(db);
            fq.prepare(QStringLiteral(
                "SELECT NOM, NVL(REGION, '') FROM FOURNISSEUR WHERE ID_FOURNISSEUR = :id"));
            fq.bindValue(QStringLiteral(":id"), idFour);
            if (fq.exec() && fq.next()) {
                nom = fq.value(0).toString().trimmed();
                region = fq.value(1).toString().trimmed();
            }
        }
        if (nom.isEmpty() && !it.value().isEmpty()) {
            nom = it.value().first().fournisseurNom;
        }
        SupplierInvoiceKpi kpi = buildKpi(idFour, nom, region, it.value());
        report.alertesCount += kpi.alertes.size();
        scoreSum += kpi.score;
        report.fournisseurs.append(kpi);
    }

    std::sort(report.fournisseurs.begin(),
              report.fournisseurs.end(),
              [](const SupplierInvoiceKpi &a, const SupplierInvoiceKpi &b) {
                  return a.totalFacture > b.totalFacture;
              });

    if (!report.fournisseurs.isEmpty()) {
        report.scoreMoyen = scoreSum / report.fournisseurs.size();
    }

    const int topN = qMin(8, report.fournisseurs.size());
    for (int i = 0; i < topN; ++i) {
        const SupplierInvoiceKpi &k = report.fournisseurs.at(i);
        report.topDepenses.append({k.nom, k.totalFacture});
        report.heatmapScores.append({k.nom, k.score});
    }

    QMap<QString, double> globalMonth;
    for (const SupplierInvoiceLine &l : lines) {
        globalMonth[l.date.toString(QStringLiteral("yyyy-MM"))] += l.montant;
    }
    QDate cursor = QDate::currentDate().addMonths(-5);
    for (int i = 0; i < 6; ++i) {
        const QString key = cursor.toString(QStringLiteral("yyyy-MM"));
        report.depensesMensuelles.append({cursor.toString(QStringLiteral("MMM yyyy")), globalMonth.value(key, 0.0)});
        cursor = cursor.addMonths(1);
    }

    return report;
}

QString SupplierInvoiceAnalyzer::buildAiPrompt(const SupplierPortfolioReport &report,
                                               const SupplierInvoiceKpi *selected) const
{
    QStringList lines;
    lines << QStringLiteral("Statistiques factures-fournisseurs (TND):");
    lines << QStringLiteral("- Fournisseurs actifs: %1").arg(report.fournisseurs.size());
    lines << QStringLiteral("- Factures liees: %1").arg(report.totalFacturesLiees);
    lines << QStringLiteral("- Depenses totales: %1 TND").arg(QString::number(report.depensesTotales, 'f', 2));
    lines << QStringLiteral("- Score moyen portefeuille: %1/100").arg(report.scoreMoyen);

    const int n = qMin(6, report.fournisseurs.size());
    for (int i = 0; i < n; ++i) {
        const SupplierInvoiceKpi &k = report.fournisseurs.at(i);
        lines << QStringLiteral("- %1: total %2 TND, %3 factures, score %4, tendance %5%, prevision M+1: %6 TND")
                     .arg(k.nom)
                     .arg(QString::number(k.totalFacture, 'f', 2))
                     .arg(k.nombreFactures)
                     .arg(k.score)
                     .arg(QString::number(k.tendancePct, 'f', 1))
                     .arg(QString::number(k.previsionMoisProchain, 'f', 2));
    }

    if (selected) {
        lines << QStringLiteral("Fournisseur selectionne: %1").arg(selected->nom);
        lines << selected->resumeLocal;
        for (const QString &a : selected->alertes) {
            lines << QStringLiteral("Alerte: %1").arg(a);
        }
    }

    return lines.join(QLatin1Char('\n'));
}
