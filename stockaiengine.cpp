#include "stockaiengine.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QDate>
#include <QMap>
#include <QtMath>
#include <QDebug>
#include <QRandomGenerator>
#include <algorithm>

StockAIEngine::StockAIEngine(QObject *parent)
    : QObject(parent)
{
}

// =============================================================================
// Main prediction interface
// =============================================================================
AdvancedPredictionResult StockAIEngine::predict(int idStock, double stockActuel)
{
    QVector<StockMovement> historique = chargerHistorique(idStock, 90);
    return predictWithHistory(idStock, stockActuel, historique);
}

AdvancedPredictionResult StockAIEngine::predictWithHistory(
    int idStock, 
    double stockActuel,
    const QVector<StockMovement> &historique)
{
    AdvancedPredictionResult result;
    result.valid = false;
    result.datePrediction = QDate::currentDate();

    if (historique.isEmpty() || historique.size() < 3) {
        result = predictHeuristicInsufficientHistory(idStock, stockActuel, historique.size());
        sauvegarderPrediction(result, idStock);
        return result;
    }
    
    result.donneesUtilisees = historique.size();
    
    // Run ensemble prediction (combines multiple algorithms)
    result = predictEnsemble(historique, stockActuel);
    result.idStock = idStock;
    
    // Generate risk assessment
    result.niveauRisque = evaluerRisque(result.joursAvantRupture, result.volatilite);
    result.niveauRisqueStr = niveauRisqueToString(result.niveauRisque);
    
    // Generate detailed recommendations
    if (result.niveauRisque == RiskLevel::RUPTURE) {
        result.actionImmediate = QObject::tr("Commande urgente immédiate");
        result.actionCourtTerme = QObject::tr("Réapprovisionner dans les 24h");
        result.actionLongTerme = QObject::tr("Revoir le niveau de stock de sécurité");
    } else if (result.niveauRisque == RiskLevel::CRITICAL) {
        result.actionImmediate = QObject::tr("Commander dès aujourd'hui");
        result.actionCourtTerme = QObject::tr("Planifier livraison express");
        result.actionLongTerme = QObject::tr("Augmenter le stock de sécurité de 20%");
    } else if (result.niveauRisque == RiskLevel::HIGH) {
        result.actionImmediate = QObject::tr("Commander cette semaine");
        result.actionCourtTerme = QObject::tr("Planifier réapprovisionnement");
        result.actionLongTerme = QObject::tr("Optimiser la fréquence des commandes");
    } else if (result.niveauRisque == RiskLevel::MODERATE) {
        result.actionImmediate = QObject::tr("Surveiller le stock");
        result.actionCourtTerme = QObject::tr("Planifier commande prochaine");
        result.actionLongTerme = QObject::tr("Maintenir le niveau actuel");
    } else {
        result.actionImmediate = QObject::tr("Aucune action immédiate");
        result.actionCourtTerme = QObject::tr("Continuer la surveillance");
        result.actionLongTerme = QObject::tr("Optimiser les coûts de stockage");
    }
    
    // Build comprehensive recommendation
    result.recommendation = QObject::tr(
        "📊 ANALYSE IA COMPLÈTE\n\n"
        "⚠️ Niveau de risque: %1\n"
        "📅 Jours avant rupture: %2\n"
        "📦 Quantité optimale à commander: %3 unités\n"
        "📈 Consommation moyenne: %4 unités/jour\n"
        "🔮 Tendance: %5 unités/mois\n"
        "📊 Volatilité: %6%%\n"
        "✅ Score de confiance: %7%%\n\n"
        "🎯 RECOMMANDATIONS:\n"
        "• Immédiat: %8\n"
        "• Court terme: %9\n"
        "• Long terme: %10")
        .arg(result.niveauRisqueStr)
        .arg(result.joursAvantRupture, 0, 'f', 1)
        .arg(result.quantiteOptimale, 0, 'f', 0)
        .arg(result.consommationMoyenne, 0, 'f', 2)
        .arg(result.tendance, 0, 'f', 1)
        .arg(result.volatilite * 100, 0, 'f', 1)
        .arg(result.confidenceScore, 0, 'f', 1)
        .arg(result.actionImmediate)
        .arg(result.actionCourtTerme)
        .arg(result.actionLongTerme);
    
    result.algorithmeStr = QObject::tr("Ensemble Hybride (Multi-algorithme)");
    
    result.valid = true;
    
    // Save prediction to database
    sauvegarderPrediction(result, idStock);
    
    return result;
}

AdvancedPredictionResult StockAIEngine::predictHeuristicInsufficientHistory(int idStock,
                                                                            double stockActuel,
                                                                            int historiqueCount) const
{
    AdvancedPredictionResult result;
    result.algorithmeUtilise = PredictionAlgorithm::HYBRID_ENSEMBLE;
    result.idStock = idStock;
    result.datePrediction = QDate::currentDate();
    result.donneesUtilisees = historiqueCount;
    result.horizonJours = 30;
    result.algorithmeStr = QObject::tr("Heuristique (historique insuffisant)");

    const double q = qMax(0.0, stockActuel);
    const double proxyDaily = q < 1e-6 ? 0.05 : (q / 45.0);
    result.consommationMoyenne = proxyDaily;
    result.joursAvantRupture = proxyDaily > 1e-9 ? q / proxyDaily : 3650.0;
    result.quantiteOptimale = qMax(1.0, proxyDaily * 30.0 * 1.2);
    result.tendance = 0.0;
    result.volatilite = 0.35;
    result.confidenceScore = historiqueCount <= 0 ? 20.0 : 32.0;

    result.forecast30Days.clear();
    for (int i = 1; i <= 30; ++i)
        result.forecast30Days.append(qMax(0.0, q - proxyDaily * static_cast<double>(i)));
    result.forecast90Days.clear();
    for (int i = 1; i <= 90; ++i)
        result.forecast90Days.append(qMax(0.0, q - proxyDaily * static_cast<double>(i)));

    result.niveauRisque = evaluerRisque(result.joursAvantRupture, result.volatilite);
    result.niveauRisqueStr = niveauRisqueToString(result.niveauRisque);

    if (result.niveauRisque == RiskLevel::RUPTURE) {
        result.actionImmediate = QObject::tr("Commande urgente immédiate");
        result.actionCourtTerme = QObject::tr("Réapprovisionner dans les 24h");
        result.actionLongTerme = QObject::tr("Revoir le niveau de stock de sécurité");
    } else if (result.niveauRisque == RiskLevel::CRITICAL) {
        result.actionImmediate = QObject::tr("Commander dès aujourd'hui");
        result.actionCourtTerme = QObject::tr("Planifier livraison express");
        result.actionLongTerme = QObject::tr("Augmenter le stock de sécurité de 20%");
    } else if (result.niveauRisque == RiskLevel::HIGH) {
        result.actionImmediate = QObject::tr("Commander cette semaine");
        result.actionCourtTerme = QObject::tr("Planifier réapprovisionnement");
        result.actionLongTerme = QObject::tr("Optimiser la fréquence des commandes");
    } else if (result.niveauRisque == RiskLevel::MODERATE) {
        result.actionImmediate = QObject::tr("Surveiller le stock");
        result.actionCourtTerme = QObject::tr("Planifier commande prochaine");
        result.actionLongTerme = QObject::tr("Maintenir le niveau actuel");
    } else {
        result.actionImmediate = QObject::tr("Aucune action immédiate");
        result.actionCourtTerme = QObject::tr("Continuer la surveillance");
        result.actionLongTerme = QObject::tr("Optimiser les coûts de stockage");
    }

    result.recommendation = QObject::tr(
        "📊 ESTIMATION AVEC DONNÉES LIMITÉES\n\n"
        "Moins de trois mouvements en base (STOCK_MOVEMENTS / STOCK_HISTORY). "
        "Hypothèse : consommation journalière ≈ quantité actuelle / 45 (indicatif).\n\n"
        "⚠️ Niveau de risque: %1\n"
        "📅 Jours avant rupture (estimation): %2\n"
        "📦 Quantité indicative à commander: %3 unités\n"
        "📈 Consommation moyenne (proxy): %4 unités/jour\n"
        "🔮 Tendance: %5 unités/mois\n"
        "📊 Volatilité (proxy): %6%%\n"
        "✅ Score de confiance: %7%%\n\n"
        "🎯 RECOMMANDATIONS:\n"
        "• Immédiat: %8\n"
        "• Court terme: %9\n"
        "• Long terme: %10\n\n"
        "💡 Enrichissez l'historique des mouvements pour activer l'ensemble de prédictions.")
        .arg(result.niveauRisqueStr)
        .arg(result.joursAvantRupture, 0, 'f', 1)
        .arg(result.quantiteOptimale, 0, 'f', 0)
        .arg(result.consommationMoyenne, 0, 'f', 2)
        .arg(result.tendance, 0, 'f', 1)
        .arg(result.volatilite * 100, 0, 'f', 1)
        .arg(result.confidenceScore, 0, 'f', 1)
        .arg(result.actionImmediate)
        .arg(result.actionCourtTerme)
        .arg(result.actionLongTerme);

    result.valid = true;
    return result;
}

// =============================================================================
// Linear Regression Prediction
// =============================================================================
AdvancedPredictionResult StockAIEngine::predictLinearRegression(
    const QVector<StockMovement> &historique,
    double stockActuel)
{
    AdvancedPredictionResult result;
    result.algorithmeUtilise = PredictionAlgorithm::LINEAR_REGRESSION;
    result.valid = false;
    
    if (historique.size() < 2) {
        return result;
    }
    
    // Extract time series data
    QVector<double> x, y;
    for (int i = 0; i < historique.size(); ++i) {
        x.append(i);
        y.append(historique[i].quantite);
    }
    
    // Calculate linear regression
    double pente = 0.0, intercept = 0.0;
    regressionLineaire(x, y, pente, intercept);
    
    // Calculate consumption rate
    QVector<double> consoData;
    for (int i = 1; i < historique.size(); ++i) {
        double delta = historique[i-1].quantite - historique[i].quantite;
        if (delta > 0) {
            consoData.append(delta);
        }
    }
    
    double consoMoyenne = consoData.isEmpty() ? 1.0 : calculerMoyenne(consoData);
    result.consommationMoyenne = consoMoyenne;
    result.tendance = pente;
    
    // Calculate days until depletion
    result.joursAvantRupture = stockActuel / consoMoyenne;
    
    // Calculate optimal quantity (30 days + 20% safety margin)
    result.quantiteOptimale = consoMoyenne * 30.0 * 1.20;
    
    // Calculate volatility
    result.volatilite = consoData.isEmpty() ? 0.0 : 
                        (calculerEcartType(consoData) / consoMoyenne);
    
    // Confidence score based on data quality
    result.confidenceScore = qMin(95.0, 50.0 + historique.size() * 2.0);
    
    // Generate 30-day forecast
    result.forecast30Days.clear();
    for (int i = 1; i <= 30; ++i) {
        double predicted = stockActuel - (consoMoyenne * i);
        result.forecast30Days.append(qMax(0.0, predicted));
    }
    
    result.valid = true;
    return result;
}

// =============================================================================
// Moving Average Prediction
// =============================================================================
AdvancedPredictionResult StockAIEngine::predictMovingAverage(
    const QVector<StockMovement> &historique,
    double stockActuel,
    int windowSize)
{
    AdvancedPredictionResult result;
    result.algorithmeUtilise = PredictionAlgorithm::MOVING_AVERAGE;
    result.valid = false;
    
    if (historique.size() < windowSize) {
        return result;
    }
    
    // Extract time series
    QVector<double> data = extraireSeriesTemporelle(historique);
    
    // Calculate moving average
    QVector<double> ma = movingAverage(data, windowSize);
    
    // Calculate consumption from moving average
    double consoMoyenne = 0.0;
    for (int i = 1; i < ma.size(); ++i) {
        double delta = ma[i-1] - ma[i];
        if (delta > 0) {
            consoMoyenne += delta;
        }
    }
    consoMoyenne /= (ma.size() - 1);
    
    result.consommationMoyenne = consoMoyenne;
    result.joursAvantRupture = stockActuel / consoMoyenne;
    result.quantiteOptimale = consoMoyenne * 30.0 * 1.15;
    result.tendance = (ma.last() - ma.first()) / ma.size();
    
    // Volatility
    QVector<double> deltas;
    for (int i = 1; i < data.size(); ++i) {
        double delta = data[i-1] - data[i];
        if (delta > 0) deltas.append(delta);
    }
    result.volatilite = deltas.isEmpty() ? 0.0 : 
                        (calculerEcartType(deltas) / calculerMoyenne(deltas));
    
    result.confidenceScore = qMin(90.0, 40.0 + historique.size() * 1.5);
    
    result.valid = true;
    return result;
}

// =============================================================================
// Exponential Smoothing Prediction
// =============================================================================
AdvancedPredictionResult StockAIEngine::predictExponentialSmoothing(
    const QVector<StockMovement> &historique,
    double stockActuel,
    double alpha)
{
    AdvancedPredictionResult result;
    result.algorithmeUtilise = PredictionAlgorithm::EXPONENTIAL_SMOOTHING;
    result.valid = false;
    
    if (historique.size() < 3) {
        return result;
    }
    
    QVector<double> data = extraireSeriesTemporelle(historique);
    QVector<double> smoothed = exponentialSmoothing(data, alpha);
    
    // Calculate consumption from smoothed data
    double consoMoyenne = 0.0;
    for (int i = 1; i < smoothed.size(); ++i) {
        double delta = smoothed[i-1] - smoothed[i];
        if (delta > 0) {
            consoMoyenne += delta;
        }
    }
    consoMoyenne /= (smoothed.size() - 1);
    
    result.consommationMoyenne = consoMoyenne;
    result.joursAvantRupture = stockActuel / consoMoyenne;
    result.quantiteOptimale = consoMoyenne * 30.0 * 1.18;
    result.tendance = (smoothed.last() - smoothed.first()) / smoothed.size();
    
    // Recent trend (more weight on recent data)
    double recentTrend = 0.0;
    int recentCount = qMin(5, smoothed.size());
    for (int i = smoothed.size() - recentCount; i < smoothed.size() - 1; ++i) {
        recentTrend += (smoothed[i] - smoothed[i+1]);
    }
    recentTrend /= recentCount;
    result.tendance = recentTrend;
    
    result.volatilite = 0.1; // Exponential smoothing reduces volatility perception
    result.confidenceScore = qMin(92.0, 55.0 + historique.size() * 1.2);
    
    result.valid = true;
    return result;
}

// =============================================================================
// Seasonal Decomposition Prediction
// =============================================================================
AdvancedPredictionResult StockAIEngine::predictSeasonalDecomposition(
    const QVector<StockMovement> &historique,
    double stockActuel)
{
    AdvancedPredictionResult result;
    result.algorithmeUtilise = PredictionAlgorithm::SEASONAL_DECOMPOSITION;
    result.valid = false;
    
    if (historique.size() < 30) {
        return result;
    }
    
    // Decompose seasonal patterns
    QMap<int, double> seasonalFactors = decomposerSaisonalite(historique);
    
    // Calculate base consumption (deseasonalized)
    QVector<double> consoData;
    for (int i = 1; i < historique.size(); ++i) {
        double delta = historique[i-1].quantite - historique[i].quantite;
        if (delta > 0) {
            int dayOfWeek = historique[i].date.dayOfWeek();
            double factor = seasonalFactors.value(dayOfWeek, 1.0);
            consoData.append(delta / factor);
        }
    }
    
    double baseConso = consoData.isEmpty() ? 1.0 : calculerMoyenne(consoData);
    
    // Apply seasonal adjustment for current period
    int currentDay = QDate::currentDate().dayOfWeek();
    double seasonalIndex = seasonalFactors.value(currentDay, 1.0);
    result.seasonalityIndex = seasonalIndex;
    
    double adjustedConso = baseConso * seasonalIndex;
    result.consommationMoyenne = adjustedConso;
    
    result.joursAvantRupture = stockActuel / adjustedConso;
    result.quantiteOptimale = adjustedConso * 30.0 * 1.25; // Higher safety for seasonal
    
    // Calculate trend from deseasonalized data
    if (consoData.size() >= 7) {
        QVector<double> x, y;
        for (int i = 0; i < consoData.size(); ++i) {
            x.append(i);
            y.append(consoData[i]);
        }
        double pente = 0.0, intercept = 0.0;
        regressionLineaire(x, y, pente, intercept);
        result.tendance = pente * seasonalIndex;
    }
    
    result.volatilite = calculerEcartType(consoData) / baseConso;
    result.confidenceScore = qMin(88.0, 45.0 + historique.size() * 1.0);
    
    result.valid = true;
    return result;
}

// =============================================================================
// Ensemble Prediction (Combines multiple algorithms)
// =============================================================================
AdvancedPredictionResult StockAIEngine::predictEnsemble(
    const QVector<StockMovement> &historique,
    double stockActuel)
{
    AdvancedPredictionResult result;
    result.algorithmeUtilise = PredictionAlgorithm::HYBRID_ENSEMBLE;
    result.valid = false;
    
    if (historique.size() < 3) {
        return result;
    }
    
    // Run all available algorithms
    QMap<PredictionAlgorithm, AdvancedPredictionResult> predictions;
    
    predictions[PredictionAlgorithm::LINEAR_REGRESSION] = 
        predictLinearRegression(historique, stockActuel);
    
    if (historique.size() >= 7) {
        predictions[PredictionAlgorithm::MOVING_AVERAGE] = 
            predictMovingAverage(historique, stockActuel, 7);
    }
    
    if (historique.size() >= 5) {
        predictions[PredictionAlgorithm::EXPONENTIAL_SMOOTHING] = 
            predictExponentialSmoothing(historique, stockActuel, 0.3);
    }
    
    if (historique.size() >= 30) {
        predictions[PredictionAlgorithm::SEASONAL_DECOMPOSITION] = 
            predictSeasonalDecomposition(historique, stockActuel);
    }
    
    // Weight ensemble based on data size and algorithm confidence
    double totalWeight = 0.0;
    double weightedConso = 0.0;
    double weightedJours = 0.0;
    double weightedOptimale = 0.0;
    double weightedTendance = 0.0;
    double weightedVolatilite = 0.0;
    double weightedConfidence = 0.0;
    
    for (auto it = predictions.begin(); it != predictions.end(); ++it) {
        if (!it.value().valid) continue;
        
        double weight = it.value().confidenceScore / 100.0;
        
        // Adjust weights based on algorithm type
        if (it.key() == PredictionAlgorithm::LINEAR_REGRESSION) {
            weight *= 0.25; // Base algorithm
        } else if (it.key() == PredictionAlgorithm::MOVING_AVERAGE) {
            weight *= 0.20; // Good for stable patterns
        } else if (it.key() == PredictionAlgorithm::EXPONENTIAL_SMOOTHING) {
            weight *= 0.25; // Good for recent trends
        } else if (it.key() == PredictionAlgorithm::SEASONAL_DECOMPOSITION) {
            weight *= 0.30; // Best for seasonal patterns
        }
        
        totalWeight += weight;
        weightedConso += it.value().consommationMoyenne * weight;
        weightedJours += it.value().joursAvantRupture * weight;
        weightedOptimale += it.value().quantiteOptimale * weight;
        weightedTendance += it.value().tendance * weight;
        weightedVolatilite += it.value().volatilite * weight;
        weightedConfidence += it.value().confidenceScore * weight;
        
        // Store individual predictions
        QString algoName;
        switch (it.key()) {
            case PredictionAlgorithm::LINEAR_REGRESSION:
                algoName = "Linear Regression"; break;
            case PredictionAlgorithm::MOVING_AVERAGE:
                algoName = "Moving Average"; break;
            case PredictionAlgorithm::EXPONENTIAL_SMOOTHING:
                algoName = "Exponential Smoothing"; break;
            case PredictionAlgorithm::SEASONAL_DECOMPOSITION:
                algoName = "Seasonal Decomposition"; break;
            default:
                algoName = "Unknown"; break;
        }
        result.predictionsParAlgorithme[algoName] = it.value().joursAvantRupture;
    }
    
    if (totalWeight > 0) {
        result.consommationMoyenne = weightedConso / totalWeight;
        result.joursAvantRupture = weightedJours / totalWeight;
        result.quantiteOptimale = weightedOptimale / totalWeight;
        result.tendance = weightedTendance / totalWeight;
        result.volatilite = weightedVolatilite / totalWeight;
        result.confidenceScore = weightedConfidence / totalWeight;
    }
    
    // Generate 30-day forecast using ensemble
    result.forecast30Days.clear();
    for (int i = 1; i <= 30; ++i) {
        double predicted = stockActuel - (result.consommationMoyenne * i);
        result.forecast30Days.append(qMax(0.0, predicted));
    }
    
    // Generate 90-day forecast
    result.forecast90Days.clear();
    for (int i = 1; i <= 90; ++i) {
        double predicted = stockActuel - (result.consommationMoyenne * i);
        result.forecast90Days.append(qMax(0.0, predicted));
    }
    
    result.valid = true;
    return result;
}

// =============================================================================
// Database Operations
// =============================================================================
QVector<StockMovement> StockAIEngine::chargerHistorique(int idStock, int jours)
{
    QVector<StockMovement> result;
    
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "SELECT DATE_MOUVEMENT, QUANTITE, TYPE_MOUVEMENT, REFERENCE_DOC "
        "FROM STOCK_MOVEMENTS "
        "WHERE ID_STOCK = :id "
        "AND DATE_MOUVEMENT >= SYSDATE - :jours "
        "ORDER BY DATE_MOUVEMENT ASC"));
    q.bindValue(QStringLiteral(":id"), idStock);
    q.bindValue(QStringLiteral(":jours"), jours);
    
    if (q.exec()) {
        while (q.next()) {
            StockMovement movement;
            movement.date = q.value(0).toDate();
            movement.quantite = q.value(1).toDouble();
            movement.typeMouvement = q.value(2).toString();
            movement.reference = q.value(3).toString();
            
            if (movement.date.isValid() && movement.quantite > 0) {
                result.append(movement);
            }
        }
    }
    q.finish();
    
    // Fallback to STOCK_HISTORY if no movements
    if (result.isEmpty()) {
        QSqlQuery q2;
        q2.prepare(QStringLiteral(
            "SELECT DATE_ENREGISTREMENT, QUANTITE, TYPE_MOUVEMENT, REFERENCE "
            "FROM STOCK_HISTORY "
            "WHERE ID_STOCK = :id "
            "AND DATE_ENREGISTREMENT >= SYSDATE - :jours "
            "ORDER BY DATE_ENREGISTREMENT ASC"));
        q2.bindValue(QStringLiteral(":id"), idStock);
        q2.bindValue(QStringLiteral(":jours"), jours);
        
        if (q2.exec()) {
            while (q2.next()) {
                StockMovement movement;
                movement.date = q2.value(0).toDate();
                movement.quantite = q2.value(1).toDouble();
                movement.typeMouvement = q2.value(2).toString();
                movement.reference = q2.value(3).toString();
                
                if (movement.date.isValid() && movement.quantite > 0) {
                    result.append(movement);
                }
            }
        }
        q2.finish();
    }
    
    return result;
}

bool StockAIEngine::sauvegarderPrediction(const AdvancedPredictionResult &result, int idStock)
{
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "INSERT INTO STOCK_PREDICTIONS "
        "(ID_STOCK, DATE_PREDICTION, HORIZON_JOURS, QUANTITE_PREDITE, "
        "QUANTITE_OPTIMALE, JOURS_AVANT_RUPTURE, CONSOMMATION_MOYENNE, "
        "TENDANCE, NIVEAU_RISQUE, ALGORITHME_UTILISE, PRECISION, NOTES) "
        "VALUES (:id_stock, :date_pred, :horizon, :qte_pred, "
        ":qte_opt, :jours, :conso, :tendance, :risque, :algo, :precision, :notes)"));
    
    q.bindValue(QStringLiteral(":id_stock"), idStock);
    q.bindValue(QStringLiteral(":date_pred"), result.datePrediction);
    q.bindValue(QStringLiteral(":horizon"), result.horizonJours);
    q.bindValue(QStringLiteral(":qte_pred"), result.forecast30Days.isEmpty() ? 0 : result.forecast30Days.last());
    q.bindValue(QStringLiteral(":qte_opt"), result.quantiteOptimale);
    q.bindValue(QStringLiteral(":jours"), result.joursAvantRupture);
    q.bindValue(QStringLiteral(":conso"), result.consommationMoyenne);
    q.bindValue(QStringLiteral(":tendance"), result.tendance);
    q.bindValue(QStringLiteral(":risque"), result.niveauRisqueStr);
    q.bindValue(QStringLiteral(":algo"), result.algorithmeStr);
    q.bindValue(QStringLiteral(":precision"), result.confidenceScore);
    q.bindValue(QStringLiteral(":notes"), result.recommendation.left(1000));
    
    bool ok = q.exec();
    q.finish();
    return ok;
}

// =============================================================================
// Helper Methods
// =============================================================================
QVector<double> StockAIEngine::extraireSeriesTemporelle(const QVector<StockMovement> &historique)
{
    QVector<double> data;
    for (const StockMovement &m : historique) {
        data.append(m.quantite);
    }
    return data;
}

double StockAIEngine::calculerMoyenne(const QVector<double> &data)
{
    if (data.isEmpty()) return 0.0;
    double sum = 0.0;
    for (double v : data) sum += v;
    return sum / data.size();
}

double StockAIEngine::calculerEcartType(const QVector<double> &data)
{
    if (data.size() < 2) return 0.0;
    double mean = calculerMoyenne(data);
    double sumSq = 0.0;
    for (double v : data) {
        sumSq += (v - mean) * (v - mean);
    }
    return qSqrt(sumSq / (data.size() - 1));
}

void StockAIEngine::regressionLineaire(const QVector<double> &x, 
                                       const QVector<double> &y,
                                       double &pente, double &intercept)
{
    pente = 0.0;
    intercept = 0.0;
    int n = x.size();
    if (n < 2) return;
    
    double sumX = 0, sumY = 0, sumXY = 0, sumX2 = 0;
    for (int i = 0; i < n; ++i) {
        sumX += x[i];
        sumY += y[i];
        sumXY += x[i] * y[i];
        sumX2 += x[i] * x[i];
    }
    
    double denom = n * sumX2 - sumX * sumX;
    if (qFabs(denom) < 1e-12) return;
    
    pente = (n * sumXY - sumX * sumY) / denom;
    intercept = (sumY - pente * sumX) / n;
}

QVector<double> StockAIEngine::movingAverage(const QVector<double> &data, int window)
{
    QVector<double> result;
    if (data.size() < window) return result;
    
    for (int i = window - 1; i < data.size(); ++i) {
        double sum = 0.0;
        for (int j = 0; j < window; ++j) {
            sum += data[i - j];
        }
        result.append(sum / window);
    }
    return result;
}

QVector<double> StockAIEngine::exponentialSmoothing(const QVector<double> &data, double alpha)
{
    QVector<double> result;
    if (data.isEmpty()) return result;
    
    result.append(data[0]);
    for (int i = 1; i < data.size(); ++i) {
        double smoothed = alpha * data[i] + (1 - alpha) * result.last();
        result.append(smoothed);
    }
    return result;
}

QMap<int, double> StockAIEngine::decomposerSaisonalite(const QVector<StockMovement> &historique)
{
    QMap<int, double> seasonalFactors;
    QMap<int, QVector<double>> dayValues;
    
    // Group by day of week
    for (const StockMovement &m : historique) {
        int dayOfWeek = m.date.dayOfWeek();
        dayValues[dayOfWeek].append(m.quantite);
    }
    
    // Calculate average for each day
    double overallAvg = 0.0;
    QVector<double> allValues;
    for (auto it = dayValues.begin(); it != dayValues.end(); ++it) {
        double avg = calculerMoyenne(it.value());
        seasonalFactors[it.key()] = avg;
        overallAvg += avg;
        allValues.append(avg);
    }
    overallAvg /= dayValues.size();
    
    // Normalize to get seasonal indices
    for (auto it = seasonalFactors.begin(); it != seasonalFactors.end(); ++it) {
        if (overallAvg > 0) {
            it.value() /= overallAvg;
        }
    }
    
    return seasonalFactors;
}

RiskLevel StockAIEngine::evaluerRisque(double joursAvantRupture, double volatilite) const
{
    // Adjust risk thresholds based on volatility
    double volatilityAdjustment = volatilite * 10; // More volatile = more conservative
    
    if (joursAvantRupture <= 0) {
        return RiskLevel::RUPTURE;
    } else if (joursAvantRupture < (7 - volatilityAdjustment)) {
        return RiskLevel::CRITICAL;
    } else if (joursAvantRupture < (15 - volatilityAdjustment)) {
        return RiskLevel::HIGH;
    } else if (joursAvantRupture < (30 - volatilityAdjustment)) {
        return RiskLevel::MODERATE;
    } else {
        return RiskLevel::LOW;
    }
}

QString StockAIEngine::niveauRisqueToString(RiskLevel niveau) const
{
    switch (niveau) {
        case RiskLevel::RUPTURE: return QObject::tr("RUPTURE");
        case RiskLevel::CRITICAL: return QObject::tr("CRITIQUE");
        case RiskLevel::HIGH: return QObject::tr("ÉLEVÉ");
        case RiskLevel::MODERATE: return QObject::tr("MODÉRÉ");
        case RiskLevel::LOW: return QObject::tr("FAIBLE");
        default: return QObject::tr("INCONNU");
    }
}

// =============================================================================
// Alert Generation System
// =============================================================================
QVector<StockAlert> StockAIEngine::genererAlertes(int idStock)
{
    QVector<StockAlert> alerts;
    
    // Get current stock info
    QSqlQuery q;
    q.prepare(QStringLiteral("SELECT TYPE_PRODUIT, REGION, QUANTITE FROM STOCK WHERE ID_STOCK = :id"));
    q.bindValue(QStringLiteral(":id"), idStock);
    
    QString typeProduit, region;
    double quantiteActuelle = 0.0;
    
    if (q.exec() && q.next()) {
        typeProduit = q.value(0).toString();
        region = q.value(1).toString();
        quantiteActuelle = q.value(2).toDouble();
    }
    q.finish();
    
    // Run prediction
    AdvancedPredictionResult prediction = predict(idStock, quantiteActuelle);
    
    // Generate alerts based on prediction
    genererAlerteRupture(idStock, prediction, alerts);
    genererAlerteCritique(idStock, prediction, alerts);
    
    // Calculate analytics for other alert types
    StockAnalytics analytics = calculerAnalytics(idStock);
    genererAlerteAnormal(idStock, analytics, alerts);
    genererAlerteRotation(idStock, analytics, alerts);
    
    // Save new alerts to database
    for (StockAlert &alert : alerts) {
        QSqlQuery insertQ;
        insertQ.prepare(QStringLiteral(
            "INSERT INTO STOCK_ALERTS (ID_STOCK, TYPE_ALERTE, NIVEAUX_ALERTE, "
            "DATE_ALERTE, MESSAGE, QUANTITE_ACTUEL, SEUIL_ALERTE, ACTION_RECOMMANDE, STATUT) "
            "VALUES (:id_stock, :type, :niveau, SYSDATE, :msg, :qte, :seuil, :action, 'NON_LU')"));
        
        insertQ.bindValue(QStringLiteral(":id_stock"), alert.idStock);
        insertQ.bindValue(QStringLiteral(":type"), alert.typeAlerte);
        insertQ.bindValue(QStringLiteral(":niveau"), alert.niveauAlerte);
        insertQ.bindValue(QStringLiteral(":msg"), alert.message);
        insertQ.bindValue(QStringLiteral(":qte"), alert.quantiteActuelle);
        insertQ.bindValue(QStringLiteral(":seuil"), alert.seuilAlerte);
        insertQ.bindValue(QStringLiteral(":action"), alert.actionRecommandee);
        
        if (insertQ.exec()) {
            alert.idAlert = insertQ.lastInsertId().toInt();
        }
        insertQ.finish();
    }
    
    return alerts;
}

void StockAIEngine::genererAlerteRupture(int idStock, const AdvancedPredictionResult &prediction,
                                          QVector<StockAlert> &alerts)
{
    if (prediction.niveauRisque == RiskLevel::RUPTURE) {
        StockAlert alert;
        alert.idStock = idStock;
        alert.typeAlerte = QStringLiteral("RUPTURE");
        alert.niveauAlerte = QStringLiteral("ROUGE");
        alert.dateAlerte = QDate::currentDate();
        alert.message = QObject::tr(
            "⛔ ALERTE RUPTURE DE STOCK - Stock épuisé ou en rupture imminente. "
            "Action immédiate requise pour éviter des pertes d'activité.");
        alert.quantiteActuelle = 0.0;
        alert.seuilAlerte = 1.0;
        alert.actionRecommandee = QObject::tr(
            "Commander %1 unités en urgence absolue avec livraison express.")
            .arg(static_cast<int>(prediction.quantiteOptimale * 1.5));
        alert.statut = QStringLiteral("NON_LU");
        
        alerts.append(alert);
    }
}

void StockAIEngine::genererAlerteCritique(int idStock, const AdvancedPredictionResult &prediction,
                                           QVector<StockAlert> &alerts)
{
    if (prediction.niveauRisque == RiskLevel::CRITICAL) {
        StockAlert alert;
        alert.idStock = idStock;
        alert.typeAlerte = QStringLiteral("CRITIQUE");
        alert.niveauAlerte = QStringLiteral("ROUGE");
        alert.dateAlerte = QDate::currentDate();
        alert.message = QObject::tr(
            "🔴 ALERTE CRITIQUE - Rupture estimée dans %1 jours. "
            "Niveau de stock insuffisant pour couvrir la demande normale.")
            .arg(static_cast<int>(prediction.joursAvantRupture));
        alert.quantiteActuelle = prediction.consommationMoyenne * prediction.joursAvantRupture;
        alert.seuilAlerte = prediction.consommationMoyenne * 7.0; // 7 days threshold
        alert.actionRecommandee = QObject::tr(
            "Commander %1 unités aujourd'hui avec livraison prioritaire.")
            .arg(static_cast<int>(prediction.quantiteOptimale));
        alert.statut = QStringLiteral("NON_LU");
        
        alerts.append(alert);
    } else if (prediction.niveauRisque == RiskLevel::HIGH) {
        StockAlert alert;
        alert.idStock = idStock;
        alert.typeAlerte = QStringLiteral("ELEVE");
        alert.niveauAlerte = QStringLiteral("ORANGE");
        alert.dateAlerte = QDate::currentDate();
        alert.message = QObject::tr(
            "🟠 ALERTE ÉLEVÉE - Rupture estimée dans %1 jours. "
            "Planifiez une commande dans les prochains jours.")
            .arg(static_cast<int>(prediction.joursAvantRupture));
        alert.quantiteActuelle = prediction.consommationMoyenne * prediction.joursAvantRupture;
        alert.seuilAlerte = prediction.consommationMoyenne * 15.0; // 15 days threshold
        alert.actionRecommandee = QObject::tr(
            "Commander %1 unités cette semaine.")
            .arg(static_cast<int>(prediction.quantiteOptimale));
        alert.statut = QStringLiteral("NON_LU");
        
        alerts.append(alert);
    }
}

void StockAIEngine::genererAlerteAnormal(int idStock, const StockAnalytics &analytics,
                                          QVector<StockAlert> &alerts)
{
    // Check for abnormal consumption patterns
    if (analytics.ventesMoyennes > 0 && analytics.picDemande > 0) {
        double ratio = analytics.picDemande / analytics.ventesMoyennes;
        
        if (ratio > 3.0) { // Peak is 3x higher than average
            StockAlert alert;
            alert.idStock = idStock;
            alert.typeAlerte = QStringLiteral("ANORMAL");
            alert.niveauAlerte = QStringLiteral("ORANGE");
            alert.dateAlerte = QDate::currentDate();
            alert.message = QObject::tr(
                "📊 CONSOMMATION ANORMALE DÉTECTÉE - Pic de demande (%1x la moyenne). "
                "Vérifiez les causes possibles (promotion, saisonnalité, erreur).")
                .arg(ratio, 0, 'f', 1);
            alert.quantiteActuelle = analytics.quantiteActuelle;
            alert.seuilAlerte = analytics.ventesMoyennes * 2.0;
            alert.actionRecommandee = QObject::tr(
                "Analyser la cause du pic et ajuster le stock de sécurité en conséquence.");
            alert.statut = QStringLiteral("NON_LU");
            
            alerts.append(alert);
        }
    }
}

void StockAIEngine::genererAlerteRotation(int idStock, const StockAnalytics &analytics,
                                          QVector<StockAlert> &alerts)
{
    // Check for slow rotation (dead stock)
    if (analytics.rotationStock < 2.0 && analytics.quantiteActuelle > 1000) {
        StockAlert alert;
        alert.idStock = idStock;
        alert.typeAlerte = QStringLiteral("ROTATION");
        alert.niveauAlerte = QStringLiteral("VERT");
        alert.dateAlerte = QDate::currentDate();
        alert.message = QObject::tr(
            "📉 FAIBLE ROTATION DE STOCK - Rotation annuelle de %1. "
            "Stock important (%2 unités) avec faible mouvement. "
            "Risque de coût de stockage élevé et d'obsolescence.")
            .arg(analytics.rotationStock, 0, 'f', 2)
            .arg(static_cast<int>(analytics.quantiteActuelle));
        alert.quantiteActuelle = analytics.quantiteActuelle;
        alert.seuilAlerte = 1000.0;
        alert.actionRecommandee = QObject::tr(
            "Considérer une promotion pour accélérer la rotation ou réduire le niveau de stock.");
        alert.statut = QStringLiteral("NON_LU");
        
        alerts.append(alert);
    }
}

QVector<StockAlert> StockAIEngine::chargerAlertesActives()
{
    QVector<StockAlert> alerts;
    
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "SELECT ID_ALERT, ID_STOCK, TYPE_ALERTE, NIVEAUX_ALERTE, "
        "DATE_ALERTE, MESSAGE, QUANTITE_ACTUEL, SEUIL_ALERTE, "
        "ACTION_RECOMMANDE, STATUT "
        "FROM STOCK_ALERTS "
        "WHERE STATUT IN ('NON_LU', 'LU') "
        "ORDER BY "
        "CASE NIVEAUX_ALERTE WHEN 'ROUGE' THEN 1 WHEN 'ORANGE' THEN 2 WHEN 'VERT' THEN 3 END, "
        "DATE_ALERTE DESC"));
    
    if (q.exec()) {
        while (q.next()) {
            StockAlert alert;
            alert.idAlert = q.value(0).toInt();
            alert.idStock = q.value(1).toInt();
            alert.typeAlerte = q.value(2).toString();
            alert.niveauAlerte = q.value(3).toString();
            alert.dateAlerte = q.value(4).toDate();
            alert.message = q.value(5).toString();
            alert.quantiteActuelle = q.value(6).toDouble();
            alert.seuilAlerte = q.value(7).toDouble();
            alert.actionRecommandee = q.value(8).toString();
            alert.statut = q.value(9).toString();
            
            alerts.append(alert);
        }
    }
    q.finish();
    
    return alerts;
}

bool StockAIEngine::marquerAlerteLue(int idAlert)
{
    QSqlQuery q;
    q.prepare(QStringLiteral("UPDATE STOCK_ALERTS SET STATUT = 'LU' WHERE ID_ALERT = :id"));
    q.bindValue(QStringLiteral(":id"), idAlert);
    bool ok = q.exec();
    q.finish();
    return ok;
}

bool StockAIEngine::marquerAlerteResolue(int idAlert)
{
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "UPDATE STOCK_ALERTS SET STATUT = 'RESOLU', DATE_RESOLUTION = SYSDATE WHERE ID_ALERT = :id"));
    q.bindValue(QStringLiteral(":id"), idAlert);
    bool ok = q.exec();
    q.finish();
    return ok;
}

// =============================================================================
// Analytics Calculation
// =============================================================================
StockAnalytics StockAIEngine::calculerAnalytics(int idStock)
{
    StockAnalytics analytics;
    analytics.idStock = idStock;
    
    // Get stock info
    QSqlQuery q;
    q.prepare(QStringLiteral("SELECT TYPE_PRODUIT, REGION, QUANTITE FROM STOCK WHERE ID_STOCK = :id"));
    q.bindValue(QStringLiteral(":id"), idStock);
    
    if (q.exec() && q.next()) {
        analytics.typeProduit = q.value(0).toString();
        analytics.region = q.value(1).toString();
        analytics.quantiteActuelle = q.value(2).toDouble();
    }
    q.finish();
    
    // Load historical movements
    QVector<StockMovement> historique = chargerHistorique(idStock, 365);
    
    if (historique.isEmpty()) {
        return analytics;
    }
    
    // Calculate consumption statistics
    QVector<double> sorties;
    double totalSorties = 0.0;
    double totalEntrees = 0.0;
    
    for (const StockMovement &m : historique) {
        const QString t = m.typeMouvement.toUpper();
        if (t == QStringLiteral("SORTIE") || t == QStringLiteral("VENTE")
            || t == QStringLiteral("CONSOMMATION")) {
            sorties.append(m.quantite);
            totalSorties += m.quantite;
        } else if (t == QStringLiteral("ENTREE") || t == QStringLiteral("ACHAT")) {
            totalEntrees += m.quantite;
        }
    }
    
    // Daily average sales
    int joursPeriode = qMax(1, historique.first().date.daysTo(QDate::currentDate()));
    analytics.ventesMoyennes = totalSorties / joursPeriode;
    
    // Peak and low demand
    if (!sorties.isEmpty()) {
        analytics.picDemande = *std::max_element(sorties.begin(), sorties.end());
        analytics.creuxDemande = *std::min_element(sorties.begin(), sorties.end());
    }
    
    // Stock turnover (annual)
    if (analytics.quantiteActuelle > 0) {
        analytics.rotationStock = (totalSorties / analytics.quantiteActuelle) * (365.0 / joursPeriode);
    }
    
    // Utilization rate
    double maxStock = totalEntrees + analytics.quantiteActuelle;
    if (maxStock > 0) {
        analytics.tauxUtilisation = (totalSorties / maxStock) * 100.0;
    }
    
    // Expected demand (next 30 days based on trend)
    analytics.demandePrevue = analytics.ventesMoyennes * 30.0;
    
    // Performance score (0-100)
    double scoreRotation = qMin(100.0, analytics.rotationStock * 10);
    double scoreUtilisation = qMin(100.0, analytics.tauxUtilisation);
    analytics.scorePerformance = (scoreRotation + scoreUtilisation) / 2.0;
    
    return analytics;
}

bool StockAIEngine::sauvegarderAnalytics(const StockAnalytics &analytics)
{
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "INSERT INTO STOCK_ANALYTICS "
        "(ID_STOCK, DATE_ANALYTIC, ROTATION_STOCK, VALEUR_STOCK, "
        "TAUX_UTILISATION, VENTES_MOYENNES, DEMANDE_PREVUE, SCORE_PERFORMANCE) "
        "VALUES (:id_stock, SYSDATE, :rotation, :valeur, :utilisation, "
        ":ventes, :demande, :score)"));
    
    q.bindValue(QStringLiteral(":id_stock"), analytics.idStock);
    q.bindValue(QStringLiteral(":rotation"), analytics.rotationStock);
    q.bindValue(QStringLiteral(":valeur"), analytics.valeurStock);
    q.bindValue(QStringLiteral(":utilisation"), analytics.tauxUtilisation);
    q.bindValue(QStringLiteral(":ventes"), analytics.ventesMoyennes);
    q.bindValue(QStringLiteral(":demande"), analytics.demandePrevue);
    q.bindValue(QStringLiteral(":score"), analytics.scorePerformance);
    
    bool ok = q.exec();
    q.finish();
    return ok;
}

// =============================================================================
// Recommendation Engine
// =============================================================================
StockRecommendation StockAIEngine::genererRecommandation(
    int idStock, 
    const AdvancedPredictionResult &prediction)
{
    StockRecommendation reco;
    reco.idStock = idStock;
    
    // Get analytics
    StockAnalytics analytics = calculerAnalytics(idStock);
    reco.typeProduit = analytics.typeProduit;
    
    // Calculate optimal order quantity
    reco.quantiteCommander = prediction.quantiteOptimale;
    
    // Determine optimal order date
    if (prediction.niveauRisque == RiskLevel::CRITICAL || prediction.niveauRisque == RiskLevel::RUPTURE) {
        reco.dateCommandeOptimale = QDate::currentDate();
        reco.priorite = QStringLiteral("URGENT");
    } else if (prediction.niveauRisque == RiskLevel::HIGH) {
        reco.dateCommandeOptimale = QDate::currentDate().addDays(3);
        reco.priorite = QStringLiteral("HAUT");
    } else if (prediction.niveauRisque == RiskLevel::MODERATE) {
        reco.dateCommandeOptimale = QDate::currentDate().addDays(7);
        reco.priorite = QStringLiteral("MOYEN");
    } else {
        reco.dateCommandeOptimale = QDate::currentDate().addDays(14);
        reco.priorite = QStringLiteral("BAS");
    }
    
    // Determine order frequency
    if (analytics.rotationStock > 12) {
        reco.frequenceCommande = QStringLiteral("HEBDOMADAIRE");
    } else if (analytics.rotationStock > 4) {
        reco.frequenceCommande = QStringLiteral("MENSUEL");
    } else {
        reco.frequenceCommande = QStringLiteral("TRIMESTRIEL");
    }
    
    // Determine product category
    reco.categorieProduit = determinerCategorieProduit(analytics, prediction);
    
    // Determine strategy
    reco.strategieGestion = determinerStrategieGestion(analytics);
    
    // Calculate economic indicators
    reco.economieEchelle = reco.quantiteCommander * 0.05; // 5% savings on bulk orders
    reco.reductionCouts = (prediction.consommationMoyenne * 30 - reco.quantiteCommander) * 0.1;
    reco.niveauService = qMin(99.0, 95.0 + prediction.confidenceScore * 0.04);
    
    // Build justification
    reco.justification = QObject::tr(
        "Basé sur l'analyse IA:\n"
        "• Rotation: %1/an\n"
        "• Risque: %2\n"
        "• Confiance: %3%%\n"
        "• Tendance: %4 unités/mois")
        .arg(analytics.rotationStock, 0, 'f', 2)
        .arg(prediction.niveauRisqueStr)
        .arg(prediction.confidenceScore, 0, 'f', 1)
        .arg(prediction.tendance, 0, 'f', 1);
    
    // Build action list
    reco.actions.clear();
    reco.actions.append(QObject::tr("Commander %1 unités").arg(static_cast<int>(reco.quantiteCommander)));
    reco.actions.append(QObject::tr("Date optimale: %1").arg(reco.dateCommandeOptimale.toString("dd/MM/yyyy")));
    reco.actions.append(QObject::tr("Fréquence: %1").arg(reco.frequenceCommande));
    reco.actions.append(QObject::tr("Stratégie: %1").arg(reco.strategieGestion));
    
    return reco;
}

QVector<StockRecommendation> StockAIEngine::genererRecommandationsGlobales()
{
    QVector<StockRecommendation> recommandations;
    
    // Get all stocks
    QSqlQuery q;
    q.prepare(QStringLiteral("SELECT ID_STOCK FROM STOCK"));
    
    if (q.exec()) {
        while (q.next()) {
            int idStock = q.value(0).toInt();
            
            // Get current stock quantity
            QSqlQuery q2;
            q2.prepare(QStringLiteral("SELECT QUANTITE FROM STOCK WHERE ID_STOCK = :id"));
            q2.bindValue(QStringLiteral(":id"), idStock);
            
            double quantite = 0.0;
            if (q2.exec() && q2.next()) {
                quantite = q2.value(0).toDouble();
            }
            q2.finish();
            
            // Generate prediction and recommendation
            AdvancedPredictionResult prediction = predict(idStock, quantite);
            if (prediction.valid) {
                StockRecommendation reco = genererRecommandation(idStock, prediction);
                recommandations.append(reco);
            }
        }
    }
    q.finish();
    
    // Sort by priority
    std::sort(recommandations.begin(), recommandations.end(), 
        [](const StockRecommendation &a, const StockRecommendation &b) {
            static QMap<QString, int> priorityMap = {
                {QStringLiteral("URGENT"), 4},
                {QStringLiteral("HAUT"), 3},
                {QStringLiteral("MOYEN"), 2},
                {QStringLiteral("BAS"), 1}
            };
            return priorityMap.value(a.priorite, 0) > priorityMap.value(b.priorite, 0);
        });
    
    return recommandations;
}

QString StockAIEngine::determinerCategorieProduit(
    const StockAnalytics &analytics, 
    const AdvancedPredictionResult &prediction)
{
    if (analytics.rotationStock > 12) {
        return QStringLiteral("ROTATION_RAPIDE");
    } else if (analytics.rotationStock < 2) {
        return QStringLiteral("ROTATION_LENTE");
    } else if (prediction.seasonalityIndex > 1.3 || prediction.seasonalityIndex < 0.7) {
        return QStringLiteral("SAISONNIER");
    } else {
        return QStringLiteral("STRATEGIQUE");
    }
}

QString StockAIEngine::determinerPriorite(const AdvancedPredictionResult &prediction)
{
    if (prediction.niveauRisque == RiskLevel::RUPTURE || prediction.niveauRisque == RiskLevel::CRITICAL) {
        return QStringLiteral("URGENT");
    } else if (prediction.niveauRisque == RiskLevel::HIGH) {
        return QStringLiteral("HAUT");
    } else if (prediction.niveauRisque == RiskLevel::MODERATE) {
        return QStringLiteral("MOYEN");
    } else {
        return QStringLiteral("BAS");
    }
}

QString StockAIEngine::determinerStrategieGestion(const StockAnalytics &analytics)
{
    if (analytics.rotationStock > 12) {
        return QStringLiteral("JUSTE_A_TEMPS");
    } else if (analytics.rotationStock > 4) {
        return QStringLiteral("SECURITE");
    } else {
        return QStringLiteral("SPECULATIF");
    }
}

// =============================================================================
// Database Operations
// =============================================================================
QVector<AdvancedPredictionResult> StockAIEngine::chargerPredictions(int idStock, int limit)
{
    QVector<AdvancedPredictionResult> predictions;
    
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) {
        return predictions;
    }
    
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT ID_PREDICTION, ID_STOCK, TYPE_ALGORITHME, JOURS_AVANT_RUPTURE, "
        "QUANTITE_OPTIMALE, CONSOMMATION_MOYENNE, TENDANCE, DATE_PREDICTION, "
        "HORIZON_JOURS, DONNEES_UTILISEES, SCORE_CONFIDENCE, NIVEAU_RISQUE, "
        "FORECAST_90_DAYS, STOCK_PREVU, RISQUE_RUPTURE "
        "FROM STOCK_PREDICTIONS "
        "WHERE ID_STOCK = :id_stock "
        "ORDER BY DATE_PREDICTION DESC "
        "FETCH FIRST :limit ROWS ONLY"));
    
    q.bindValue(QStringLiteral(":id_stock"), idStock);
    q.bindValue(QStringLiteral(":limit"), limit);
    
    if (q.exec()) {
        while (q.next()) {
            AdvancedPredictionResult result;
            result.idStock = idStock;
            result.valid = true;
            
            result.joursAvantRupture = q.value(QStringLiteral("JOURS_AVANT_RUPTURE")).toDouble();
            result.quantiteOptimale = q.value(QStringLiteral("QUANTITE_OPTIMALE")).toDouble();
            result.consommationMoyenne = q.value(QStringLiteral("CONSOMMATION_MOYENNE")).toDouble();
            result.tendance = q.value(QStringLiteral("TENDANCE")).toDouble();
            
            result.datePrediction = q.value(QStringLiteral("DATE_PREDICTION")).toDate();
            result.horizonJours = q.value(QStringLiteral("HORIZON_JOURS")).toInt();
            result.donneesUtilisees = q.value(QStringLiteral("DONNEES_UTILISEES")).toInt();
            result.confidenceScore = q.value(QStringLiteral("SCORE_CONFIDENCE")).toDouble();
            
            QString niveauRisque = q.value(QStringLiteral("NIVEAU_RISQUE")).toString();
            if (niveauRisque == QStringLiteral("RUPTURE")) {
                result.niveauRisque = RiskLevel::RUPTURE;
            } else if (niveauRisque == QStringLiteral("CRITICAL")) {
                result.niveauRisque = RiskLevel::CRITICAL;
            } else if (niveauRisque == QStringLiteral("HIGH")) {
                result.niveauRisque = RiskLevel::HIGH;
            } else if (niveauRisque == QStringLiteral("MODERATE")) {
                result.niveauRisque = RiskLevel::MODERATE;
            } else {
                result.niveauRisque = RiskLevel::LOW;
            }
            
            // Parse forecast data from JSON if available
            QString forecastStr = q.value(QStringLiteral("FORECAST_90_DAYS")).toString();
            if (!forecastStr.isEmpty()) {
                QStringList forecastList = forecastStr.split(QStringLiteral(","));
                for (const QString &val : forecastList) {
                    result.forecast90Days.append(val.toDouble());
                }
            }
            
            predictions.append(result);
        }
    }
    
    return predictions;
}

// =============================================================================
// Performance Tracking
// =============================================================================
double StockAIEngine::calculerPrecision(int idStock, int jours)
{
    Q_UNUSED(jours);
    QVector<AdvancedPredictionResult> predictions = chargerPredictions(idStock, 10);
    
    if (predictions.size() < 2) {
        return 0.0;
    }
    
    double totalError = 0.0;
    int validPredictions = 0;
    
    for (const AdvancedPredictionResult &pred : predictions) {
        QDate predictionDate = pred.datePrediction;
        QDate targetDate = predictionDate.addDays(pred.horizonJours);
        
        if (targetDate <= QDate::currentDate()) {
            // Get actual stock at target date
            QSqlQuery q;
            q.prepare(QStringLiteral(
                "SELECT QUANTITE FROM STOCK_HISTORY "
                "WHERE ID_STOCK = :id AND DATE_ENREGISTREMENT = :date"));
            q.bindValue(QStringLiteral(":id"), idStock);
            q.bindValue(QStringLiteral(":date"), targetDate);
            
            double actualStock = 0.0;
            if (q.exec() && q.next()) {
                actualStock = q.value(0).toDouble();
                
                // Calculate error
                double predicted = pred.forecast30Days.isEmpty() ? 0 : pred.forecast30Days.last();
                double error = qAbs(predicted - actualStock) / (actualStock + 1e-9);
                totalError += error;
                validPredictions++;
            }
            q.finish();
        }
    }
    
    if (validPredictions == 0) {
        return 0.0;
    }
    
    double mape = (totalError / validPredictions) * 100.0;
    return qMax(0.0, 100.0 - mape); // Return accuracy percentage
}

QMap<QString, double> StockAIEngine::comparerAlgorithmes(int idStock)
{
    QMap<QString, double> comparison;
    
    QVector<StockMovement> historique = chargerHistorique(idStock, 90);
    if (historique.isEmpty()) {
        return comparison;
    }
    
    QSqlQuery q;
    q.prepare(QStringLiteral("SELECT QUANTITE FROM STOCK WHERE ID_STOCK = :id"));
    q.bindValue(QStringLiteral(":id"), idStock);
    
    double stockActuel = 0.0;
    if (q.exec() && q.next()) {
        stockActuel = q.value(0).toDouble();
    }
    q.finish();
    
    // Compare algorithms
    AdvancedPredictionResult linReg = predictLinearRegression(historique, stockActuel);
    if (linReg.valid) {
        comparison[QStringLiteral("Linear Regression")] = linReg.confidenceScore;
    }
    
    if (historique.size() >= 7) {
        AdvancedPredictionResult ma = predictMovingAverage(historique, stockActuel, 7);
        if (ma.valid) {
            comparison[QStringLiteral("Moving Average")] = ma.confidenceScore;
        }
    }
    
    if (historique.size() >= 5) {
        AdvancedPredictionResult es = predictExponentialSmoothing(historique, stockActuel, 0.3);
        if (es.valid) {
            comparison[QStringLiteral("Exponential Smoothing")] = es.confidenceScore;
        }
    }
    
    if (historique.size() >= 30) {
        AdvancedPredictionResult sd = predictSeasonalDecomposition(historique, stockActuel);
        if (sd.valid) {
            comparison[QStringLiteral("Seasonal Decomposition")] = sd.confidenceScore;
        }
    }
    
    return comparison;
}
