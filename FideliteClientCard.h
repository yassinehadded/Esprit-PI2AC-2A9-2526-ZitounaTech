#ifndef FIDELITECLIENTCARD_H
#define FIDELITECLIENTCARD_H

#include "FideliteScore.h"

#include <QWidget>

class FideliteAiAnalyzer;
class QLabel;
class QProgressBar;
class QPushButton;
class QGraphicsOpacityEffect;
class QPropertyAnimation;

class FideliteClientCard : public QWidget
{
    Q_OBJECT

public:
    explicit FideliteClientCard(const FideliteScore &score,
                                const QString &hfApiKey,
                                QWidget *parent = nullptr);
    ~FideliteClientCard() override;

    void updateFromScore(const FideliteScore &score, bool animateBar = false);
    void stopAnimations();

    int clientId() const { return m_score.clientId; }
    QString badge() const { return m_score.badge; }
    bool hasInactivityAlert() const { return m_score.alerteInactivite; }

    QString fullName() const;

private slots:
    void onAnalyserIAClicked();
    void onIaCommentaireReady(const QString &commentaire);
    void onIaError(const QString &erreur);

private:
    FideliteScore        m_score;
    FideliteAiAnalyzer  *m_analyzer = nullptr;
    QLabel              *m_lblAvatar = nullptr;
    QLabel              *m_lblName = nullptr;
    QLabel              *m_lblSince = nullptr;
    QLabel              *m_lblBadge = nullptr;
    QProgressBar        *m_progressBar = nullptr;
    QLabel              *m_lblScoreVal = nullptr;
    QLabel              *m_lblPillCmd = nullptr;
    QLabel              *m_lblPillKg = nullptr;
    QLabel              *m_lblPillLast = nullptr;
    QLabel              *m_lblPillMonth = nullptr;
    QLabel              *m_lblCircleF = nullptr;
    QLabel              *m_lblCircleQ = nullptr;
    QLabel              *m_lblCircleA = nullptr;
    QLabel              *m_lblCircleR = nullptr;
    QLabel              *m_lblCommentaire = nullptr;
    QPushButton         *m_btnAnalyser = nullptr;
    QLabel              *m_lblAlerte = nullptr;
    QGraphicsOpacityEffect *m_commentOpacity = nullptr;
    QPropertyAnimation     *m_barAnim = nullptr;
    QPropertyAnimation     *m_commentFade = nullptr;

    void setupUI();
    void applyCardStyle();
    void refreshContent(bool animateBar);
    void animerBarre();
    QString initiales() const;
    QString circleStyle(int points, int maxPts) const;
    void showCommentaire(const QString &text);
};

#endif // FIDELITECLIENTCARD_H
