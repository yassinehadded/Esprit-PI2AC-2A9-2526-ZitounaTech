#ifndef FIDELITEWIDGET_H
#define FIDELITEWIDGET_H

#include "FideliteScore.h"

#include <QHash>
#include <QWidget>
#include <QList>
#include <QString>

class FideliteCalculator;
class FideliteClientCard;
class QButtonGroup;
class QLineEdit;
class QLabel;
class QScrollArea;
class QTimer;
class QVBoxLayout;

class FideliteWidget : public QWidget
{
    Q_OBJECT

public:
    explicit FideliteWidget(QWidget *parent = nullptr);

public slots:
    void rafraichir();

private slots:
    void onFiltreClicked(int id);
    void onRechercheChanged(const QString &texte);
    void applyFilterDebounced();

private:
    QString              m_connectionName;
    FideliteCalculator  *m_calculator = nullptr;
    QList<FideliteScore> m_scores;
    QList<FideliteScore> m_scoresFiltres;
    QHash<int, FideliteClientCard *> m_cardPool;
    QScrollArea         *m_scrollArea = nullptr;
    QWidget             *m_cardsContainer = nullptr;
    QVBoxLayout         *m_cardsLayout = nullptr;
    QButtonGroup        *m_filtreGroup = nullptr;
    QLineEdit           *m_searchBar = nullptr;
    QLabel              *m_lblTotal = nullptr;
    QLabel              *m_lblVip = nullptr;
    QLabel              *m_lblInactifs = nullptr;
    QLabel              *m_lblScoreMoyen = nullptr;
    QLabel              *m_lblEmpty = nullptr;
    QTimer              *m_filterDebounce = nullptr;
    QString              m_filtreBadge;
    bool                 m_filtreAlerteOnly = false;
    bool                 m_isRefreshing = false;
    QString              m_hfApiKey;

    void setupUI();
    void applyStyles();
    void chargerScores();
    void syncCardPool();
    void afficherCartes(const QList<FideliteScore> &scores);
    void mettreAJourStats();
    void filtrerEtAfficher();
    void detachAllFromLayout();
    FideliteClientCard *cardForClient(const FideliteScore &score);
    QString resolveHuggingFaceKey() const;
};

#endif // FIDELITEWIDGET_H
