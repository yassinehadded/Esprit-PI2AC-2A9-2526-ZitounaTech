#ifndef STOCKPREDICTIONDIALOG_H
#define STOCKPREDICTIONDIALOG_H

#include <QDialog>
#include <QVector>
#include "ai_predictor.h"

class QLabel;
class QTableWidget;
class QDoubleSpinBox;
class QDateEdit;         // ← AJOUT : forward declaration manquante
class QPushButton;
class QFrame;
class QProgressBar;

// ─────────────────────────────────────────────────────────────────────────────
//  StockPredictionDialog
//  S'ouvre quand l'utilisateur clique sur une ligne du tableau stock.
//  Permet de :
//    1. Voir / ajouter des achats pour ce stock
//    2. Lancer la prédiction IA
//    3. Visualiser le résultat avec barres de progression et texte coloré
// ─────────────────────────────────────────────────────────────────────────────
class StockPredictionDialog : public QDialog
{
    Q_OBJECT
public:
    explicit StockPredictionDialog(int    idStock,
                                   const QString &typeStock,
                                   const QString &regionStock,
                                   double stockActuel,
                                   QWidget *parent = nullptr);

private slots:
    void onAjouterAchat();
    void onLancerPrediction();

private:
    void buildUi();
    void loadAchats();
    void afficherResultat(const PredictionResult &res);
    void updateRiskBar(double jours);

    // Données
    int     m_idStock     = -1;
    double  m_stockActuel = 0.0;
    QString m_typeStock;
    QString m_regionStock;

    AIPredictor *m_predictor = nullptr;

    // Widgets – panneau gauche (achats)
    QTableWidget   *m_achatsTable = nullptr;
    QDoubleSpinBox *m_qteSpinBox  = nullptr;
    QDateEdit      *m_dateEdit    = nullptr;   // ← AJOUT : membre manquant
    QPushButton    *m_ajouterBtn  = nullptr;
    QPushButton    *m_predictBtn  = nullptr;

    // Widgets – panneau droit (résultat)
    QFrame       *m_resultFrame = nullptr;
    QLabel       *m_lblRisque   = nullptr;
    QLabel       *m_lblJours    = nullptr;
    QLabel       *m_lblConso    = nullptr;
    QLabel       *m_lblOptimale = nullptr;
    QLabel       *m_lblTendance = nullptr;
    QLabel       *m_lblReco     = nullptr;
    QProgressBar *m_riskBar     = nullptr;

    // Style helpers
    static QString cardStyle(const QString &borderColor);
    static QString btnStyle(const QString &bg, const QString &hover);
};

#endif // STOCKPREDICTIONDIALOG_H
