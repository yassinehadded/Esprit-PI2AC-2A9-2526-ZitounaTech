#ifndef AI_PREDICTOR_H
#define AI_PREDICTOR_H

#include <QObject>
#include <QVector>
#include <QDate>
#include <QString>

// ─────────────────────────────────────────────────────────────────────────────
//  Résultat de la prédiction retourné à l'UI
// ─────────────────────────────────────────────────────────────────────────────
struct PredictionResult
{
    double  joursAvantRupture   = 0.0;   // nb de jours estimés avant rupture
    double  quantiteOptimale    = 0.0;   // qté à commander pour 30 jours
    double  tendance            = 0.0;   // pente de la régression (unités/jour)
    double  consommationMoyenne = 0.0;   // conso moyenne quotidienne
    QString niveauRisque;                // "RUPTURE" / "CRITIQUE" / "ÉLEVÉ" / "MODÉRÉ" / "FAIBLE"
    QString recommendation;             // texte lisible à afficher
    bool    valid = false;
};

// ─────────────────────────────────────────────────────────────────────────────
//  Entrée : un enregistrement d'achat
// ─────────────────────────────────────────────────────────────────────────────
struct AchatRecord
{
    QDate  date;
    double quantite = 0.0;
};

// ─────────────────────────────────────────────────────────────────────────────
//  AIPredictor – régression linéaire + estimation rupture
// ─────────────────────────────────────────────────────────────────────────────
class AIPredictor : public QObject
{
    Q_OBJECT
public:
    explicit AIPredictor(QObject *parent = nullptr);

    // Prédire à partir de l'historique des achats + stock actuel
    PredictionResult predict(const QVector<AchatRecord> &historique,
                             double                       stockActuel);

    // Charger l'historique depuis la base Oracle pour un stock donné
    QVector<AchatRecord> chargerHistoriqueDepuisDB(int idStock);

private:
    // Régression linéaire sur les totaux mensuels
    void   regressionLineaire(const QVector<double> &x,
                            const QVector<double> &y,
                            double &pente, double &intercept);
    double calculerMoyenne(const QVector<double> &vals);
};

#endif // AI_PREDICTOR_H
