#ifndef STOCKAIENGINE_H
#define STOCKAIENGINE_H

#include <QObject>
#include <QVector>
#include <QDate>
#include <QString>
#include <QMap>

// =============================================================================
// Advanced Stock AI Prediction Engine
// Enterprise-grade forecasting with multiple algorithms
// =============================================================================

enum class PredictionAlgorithm {
    LINEAR_REGRESSION,
    MOVING_AVERAGE,
    EXPONENTIAL_SMOOTHING,
    WEIGHTED_MOVING_AVERAGE,
    SEASONAL_DECOMPOSITION,
    HYBRID_ENSEMBLE
};

enum class RiskLevel {
    RUPTURE,      // Stock exhausted
    CRITICAL,     // < 7 days
    HIGH,         // < 15 days
    MODERATE,     // < 30 days
    LOW           // >= 30 days
};

// =============================================================================
// Enhanced prediction result structure
// =============================================================================
struct AdvancedPredictionResult {
    bool valid = false;
    int idStock = 0;
    
    // Core predictions
    double joursAvantRupture = 0.0;
    double quantiteOptimale = 0.0;
    double consommationMoyenne = 0.0;
    double tendance = 0.0;
    
    // Advanced metrics
    double volatilite = 0.0;           // Demand volatility
    double seasonalityIndex = 0.0;     // Seasonal factor (0-2)
    double confidenceScore = 0.0;      // Prediction confidence (0-100)
    double mape = 0.0;                 // Mean Absolute Percentage Error
    
    // Risk assessment
    RiskLevel niveauRisque = RiskLevel::LOW;
    QString niveauRisqueStr;
    
    // Recommendations
    QString recommendation;
    QString actionImmediate;
    QString actionCourtTerme;
    QString actionLongTerme;
    
    // Algorithm info
    PredictionAlgorithm algorithmeUtilise = PredictionAlgorithm::HYBRID_ENSEMBLE;
    QString algorithmeStr;
    
    // Detailed breakdown
    QMap<QString, double> predictionsParAlgorithme;
    QVector<double> forecast30Days;
    QVector<double> forecast90Days;
    
    // Metadata
    QDate datePrediction;
    int horizonJours = 30;
    int donneesUtilisees = 0;
};

// =============================================================================
// Stock movement record for analytics
// =============================================================================
struct StockMovement {
    QDate date;
    double quantite = 0.0;
    QString typeMouvement;  // 'ENTREE', 'SORTIE', 'AJUSTEMENT'
    QString reference;
};

// =============================================================================
// Stock analytics data
// =============================================================================
struct StockAnalytics {
    int idStock = 0;
    QString typeProduit;
    QString region;
    double quantiteActuelle = 0.0;
    
    // Performance metrics
    double rotationStock = 0.0;      // Annual turnover
    double tauxUtilisation = 0.0;    // Utilization rate
    double valeurStock = 0.0;        // Total value
    double coutStockage = 0.0;       // Storage cost
    
    // Demand metrics
    double ventesMoyennes = 0.0;     // Daily average sales
    double demandePrevue = 0.0;      // Expected demand
    double picDemande = 0.0;         // Peak demand
    double creuxDemande = 0.0;       // Low demand
    
    // Time metrics
    int delaiReapprovisionnement = 0;  // Reorder lead time (days)
    int frequenceCommande = 0;         // Order frequency (days)
    
    // Score
    double scorePerformance = 0.0;   // Overall performance (0-100)
};

// =============================================================================
// Alert data structure
// =============================================================================
struct StockAlert {
    int idAlert = 0;
    int idStock = 0;
    QString typeAlerte;
    QString niveauAlerte;  // 'ROUGE', 'ORANGE', 'VERT'
    QDate dateAlerte;
    QString message;
    double quantiteActuelle = 0.0;
    double seuilAlerte = 0.0;
    QString actionRecommandee;
    QString statut;  // 'NON_LU', 'LU', 'RESOLU'
};

// =============================================================================
// Recommendation data structure
// =============================================================================
struct StockRecommendation {
    int idStock = 0;
    QString typeProduit;
    
    // Ordering recommendations
    double quantiteCommander = 0.0;
    QDate dateCommandeOptimale;
    QString frequenceCommande;  // 'HEBDOMADAIRE', 'MENSUEL', 'TRIMESTRIEL'
    
    // Strategic insights
    QString categorieProduit;  // 'ROTATION_RAPIDE', 'ROTATION_LENTE', 'SAISONNIER', 'STRATEGIQUE'
    QString priorite;         // 'URGENT', 'HAUT', 'MOYEN', 'BAS'
    QString strategieGestion; // 'JUSTE_A_TEMPS', 'SECURITE', 'SPECULATIF'
    
    // Economic indicators
    double economieEchelle = 0.0;      // Potential savings
    double reductionCouts = 0.0;      // Cost reduction potential
    double niveauService = 0.0;       // Service level target
    
    QString justification;
    QVector<QString> actions;
};

// =============================================================================
// StockAIEngine - Main AI prediction engine
// =============================================================================
class StockAIEngine : public QObject
{
    Q_OBJECT
public:
    explicit StockAIEngine(QObject *parent = nullptr);
    
    // Main prediction interface
    AdvancedPredictionResult predict(int idStock, double stockActuel);
    AdvancedPredictionResult predictWithHistory(
        int idStock, 
        double stockActuel,
        const QVector<StockMovement> &historique
    );
    
    // Algorithm-specific predictions
    AdvancedPredictionResult predictLinearRegression(
        const QVector<StockMovement> &historique,
        double stockActuel
    );
    
    AdvancedPredictionResult predictMovingAverage(
        const QVector<StockMovement> &historique,
        double stockActuel,
        int windowSize = 7
    );
    
    AdvancedPredictionResult predictExponentialSmoothing(
        const QVector<StockMovement> &historique,
        double stockActuel,
        double alpha = 0.3
    );
    
    AdvancedPredictionResult predictSeasonalDecomposition(
        const QVector<StockMovement> &historique,
        double stockActuel
    );
    
    // Ensemble prediction (combines multiple algorithms)
    AdvancedPredictionResult predictEnsemble(
        const QVector<StockMovement> &historique,
        double stockActuel
    );
    
    // Database operations
    QVector<StockMovement> chargerHistorique(int idStock, int jours = 90);
    bool sauvegarderPrediction(const AdvancedPredictionResult &result, int idStock);
    QVector<AdvancedPredictionResult> chargerPredictions(int idStock, int limit = 10);
    
    // Analytics
    StockAnalytics calculerAnalytics(int idStock);
    bool sauvegarderAnalytics(const StockAnalytics &analytics);
    
    // Alerts
    QVector<StockAlert> genererAlertes(int idStock);
    QVector<StockAlert> chargerAlertesActives();
    bool marquerAlerteLue(int idAlert);
    bool marquerAlerteResolue(int idAlert);
    
    // Recommendations
    StockRecommendation genererRecommandation(int idStock, const AdvancedPredictionResult &prediction);
    QVector<StockRecommendation> genererRecommandationsGlobales();
    
    // Performance tracking
    double calculerPrecision(int idStock, int jours = 30);
    QMap<QString, double> comparerAlgorithmes(int idStock);
    
private:
    // Helper methods
    QVector<double> extraireSeriesTemporelle(const QVector<StockMovement> &historique);
    double calculerMoyenne(const QVector<double> &data);
    double calculerEcartType(const QVector<double> &data);
    double calculerMédiane(QVector<double> data);
    
    // Regression algorithms
    void regressionLineaire(const QVector<double> &x, const QVector<double> &y,
                          double &pente, double &intercept);
    void regressionPolynomiale(const QVector<double> &x, const QVector<double> &y,
                              QVector<double> &coefficients, int degree = 2);
    
    // Smoothing algorithms
    QVector<double> movingAverage(const QVector<double> &data, int window);
    QVector<double> exponentialSmoothing(const QVector<double> &data, double alpha);
    QVector<double> weightedMovingAverage(const QVector<double> &data, 
                                         const QVector<double> &weights);
    
    // Seasonal analysis
    QMap<int, double> decomposerSaisonalite(const QVector<StockMovement> &historique);
    double calculerIndiceSaisonnier(const QDate &date, const QMap<int, double> &seasonalFactors);
    
    // Risk assessment
    RiskLevel evaluerRisque(double joursAvantRupture, double volatilite) const;
    QString niveauRisqueToString(RiskLevel niveau) const;
    
    // Confidence calculation
    double calculerConfidence(const QVector<double> &predictions, 
                              const QVector<double> &actuals);
    
    // Alert generation
    void genererAlerteRupture(int idStock, const AdvancedPredictionResult &prediction,
                              QVector<StockAlert> &alerts);
    void genererAlerteCritique(int idStock, const AdvancedPredictionResult &prediction,
                              QVector<StockAlert> &alerts);
    void genererAlerteAnormal(int idStock, const StockAnalytics &analytics,
                             QVector<StockAlert> &alerts);
    void genererAlerteRotation(int idStock, const StockAnalytics &analytics,
                              QVector<StockAlert> &alerts);
    
    // Recommendation logic
    QString determinerCategorieProduit(const StockAnalytics &analytics, 
                                      const AdvancedPredictionResult &prediction);
    QString determinerPriorite(const AdvancedPredictionResult &prediction);
    QString determinerStrategieGestion(const StockAnalytics &analytics);

    /** Prédiction de secours lorsque STOCK_MOVEMENTS / STOCK_HISTORY a moins de 3 points (ou est vide). */
    AdvancedPredictionResult predictHeuristicInsufficientHistory(int idStock,
                                                                 double stockActuel,
                                                                 int historiqueCount) const;
};

#endif // STOCKAIENGINE_H
