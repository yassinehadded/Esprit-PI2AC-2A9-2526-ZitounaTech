#ifndef SUPPLIERINVOICEANALYZER_H
#define SUPPLIERINVOICEANALYZER_H

#include <QDate>
#include <QHash>
#include <QList>
#include <QString>

class QSqlDatabase;

struct SupplierInvoiceLine {
    int     idFacture = 0;
    int     idFournisseur = 0;
    QString fournisseurNom;
    double  montant = 0.0;
    QDate   date;
    QString categorie;
    QString statut;
};

struct SupplierInvoiceKpi {
    int     idFournisseur = 0;
    QString nom;
    QString region;
    double  totalFacture = 0.0;
    int     nombreFactures = 0;
    double  montantMoyen = 0.0;
    double  frequenceMois = 0.0;
    double  regularitePct = 0.0;
    int     score = 0;
    QString statutLabel;
    QString profilLabel;
    QString risqueLabel;
    QDate   derniereFacture;
    double  moisCourant = 0.0;
    double  moisPrecedent = 0.0;
    double  tendancePct = 0.0;
    double  previsionMoisProchain = 0.0;
    double  activitePct = 0.0;
    QString resumeLocal;
    QList<QString> alertes;
    QList<QString> recommandations;
};

struct SupplierPortfolioReport {
    QList<SupplierInvoiceKpi> fournisseurs;
    QList<SupplierInvoiceLine> lignes;
    int totalFacturesLiees = 0;
    double depensesTotales = 0.0;
    int scoreMoyen = 0;
    int alertesCount = 0;
    QList<QPair<QString, double>> topDepenses;
    QList<QPair<QString, double>> depensesMensuelles;
    QList<QPair<QString, int>> heatmapScores;
};

class SupplierInvoiceAnalyzer
{
public:
    SupplierPortfolioReport analyze(const QString &connectionName = QString()) const;
    QList<SupplierInvoiceLine> invoicesForSupplier(int idFournisseur,
                                                   const QString &connectionName = QString()) const;
    QString buildAiPrompt(const SupplierPortfolioReport &report,
                          const SupplierInvoiceKpi *selected = nullptr) const;

    static QString scoreColor(int score);
    static QString statutFromScore(int score);
    static QString derivePaymentStatus(bool hasSignature);

private:
    QList<SupplierInvoiceLine> loadInvoiceLines(const QString &connectionName) const;
    int resolveFournisseurId(const QSqlDatabase &db,
                             int idFournisseurCol,
                             const QString &typeFacture,
                             const QString &nomRaisonSociale,
                             const QString &nomEntreprise,
                             QHash<QString, int> &nameToIdCache,
                             QHash<QString, int> &syntheticIds) const;
    SupplierInvoiceKpi buildKpi(int idFournisseur,
                                const QString &nom,
                                const QString &region,
                                const QList<SupplierInvoiceLine> &lines) const;
    double forecastNextMonth(const QList<double> &monthlyTotals) const;
};

#endif // SUPPLIERINVOICEANALYZER_H
