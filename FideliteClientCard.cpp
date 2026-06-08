#include "FideliteClientCard.h"
#include "FideliteAiAnalyzer.h"

#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QVBoxLayout>
#include <QEasingCurve>
#include <QAbstractAnimation>

FideliteClientCard::FideliteClientCard(const FideliteScore &score,
                                       const QString &hfApiKey,
                                       QWidget *parent)
    : QWidget(parent)
    , m_score(score)
    , m_analyzer(new FideliteAiAnalyzer(hfApiKey, this))
{
    setupUI();
    refreshContent(true);

    connect(m_analyzer, &FideliteAiAnalyzer::commentaireReady,
            this, &FideliteClientCard::onIaCommentaireReady);
    connect(m_analyzer, &FideliteAiAnalyzer::errorOccurred,
            this, &FideliteClientCard::onIaError);
}

FideliteClientCard::~FideliteClientCard()
{
    stopAnimations();
}

void FideliteClientCard::stopAnimations()
{
    if (m_barAnim) {
        m_barAnim->stop();
        m_barAnim->deleteLater();
        m_barAnim = nullptr;
    }
    if (m_commentFade) {
        m_commentFade->stop();
        m_commentFade->deleteLater();
        m_commentFade = nullptr;
    }
}

void FideliteClientCard::updateFromScore(const FideliteScore &score, bool animateBar)
{
    m_score = score;
    refreshContent(animateBar);
}

QString FideliteClientCard::fullName() const
{
    return (m_score.prenom + QLatin1Char(' ') + m_score.nom).trimmed();
}

QString FideliteClientCard::initiales() const
{
    QString letters;
    if (!m_score.nom.isEmpty()) {
        letters += m_score.nom.at(0).toUpper();
    }
    if (!m_score.prenom.isEmpty()) {
        letters += m_score.prenom.at(0).toUpper();
    }
    if (letters.isEmpty()) {
        letters = QStringLiteral("CL");
    }
    return letters.left(2);
}

QString FideliteClientCard::circleStyle(int points, int maxPts) const
{
    const double ratio = maxPts > 0 ? static_cast<double>(points) / maxPts : 0.0;
    QString bg = QStringLiteral("#C62828");
    if (ratio > 0.5) {
        bg = QStringLiteral("#2E7D32");
    } else if (ratio > 0.27) {
        bg = QStringLiteral("#F57F17");
    }
    return QStringLiteral(
               "QLabel { background: %1; color: white; border-radius: 14px; "
               "min-width: 28px; max-width: 28px; min-height: 28px; max-height: 28px; "
               "font-size: 9px; font-weight: bold; qproperty-alignment: AlignCenter; }")
        .arg(bg);
}

void FideliteClientCard::setupUI()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 14, 16, 14);
    root->setSpacing(10);

    auto *topRow = new QHBoxLayout();
    m_lblAvatar = new QLabel(this);
    m_lblAvatar->setObjectName(QStringLiteral("fideliteAvatar"));
    m_lblAvatar->setAlignment(Qt::AlignCenter);
    m_lblAvatar->setFixedSize(40, 40);

    auto *nameCol = new QVBoxLayout();
    m_lblName = new QLabel(this);
    m_lblName->setStyleSheet(QStringLiteral("color: #1B2E1C; font-size: 14px;"));
    m_lblSince = new QLabel(this);
    m_lblSince->setStyleSheet(QStringLiteral("color: #5f6f60; font-size: 11px;"));
    nameCol->addWidget(m_lblName);
    nameCol->addWidget(m_lblSince);

    m_lblBadge = new QLabel(this);
    m_lblBadge->setObjectName(QStringLiteral("fideliteBadge"));
    m_lblBadge->setAlignment(Qt::AlignCenter);

    topRow->addWidget(m_lblAvatar);
    topRow->addLayout(nameCol, 1);
    topRow->addWidget(m_lblBadge);
    root->addLayout(topRow);

    auto *scoreRow = new QHBoxLayout();
    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setTextVisible(false);
    m_progressBar->setFixedHeight(8);
    m_lblScoreVal = new QLabel(this);
    m_lblScoreVal->setStyleSheet(QStringLiteral("color: #2E7D32; font-weight: bold; font-size: 13px;"));
    scoreRow->addWidget(m_progressBar, 1);
    scoreRow->addWidget(m_lblScoreVal);
    root->addLayout(scoreRow);

    auto *pillsRow = new QHBoxLayout();
    m_lblPillCmd = new QLabel(this);
    m_lblPillKg = new QLabel(this);
    m_lblPillLast = new QLabel(this);
    m_lblPillMonth = new QLabel(this);
    for (QLabel *pill : {m_lblPillCmd, m_lblPillKg, m_lblPillLast, m_lblPillMonth}) {
        pill->setObjectName(QStringLiteral("fidelitePill"));
        pill->setAlignment(Qt::AlignCenter);
        pillsRow->addWidget(pill);
    }
    root->addLayout(pillsRow);

    auto *detailRow = new QHBoxLayout();
    m_lblCircleF = new QLabel(this);
    m_lblCircleQ = new QLabel(this);
    m_lblCircleA = new QLabel(this);
    m_lblCircleR = new QLabel(this);
    for (QLabel *c : {m_lblCircleF, m_lblCircleQ, m_lblCircleA, m_lblCircleR}) {
        c->setAlignment(Qt::AlignCenter);
        detailRow->addWidget(c);
    }
    detailRow->addStretch();
    root->addLayout(detailRow);

    m_lblAlerte = new QLabel(this);
    m_lblAlerte->setWordWrap(true);
    m_lblAlerte->setVisible(false);
    root->addWidget(m_lblAlerte);

    auto *iaRow = new QHBoxLayout();
    m_lblCommentaire = new QLabel(this);
    m_lblCommentaire->setWordWrap(true);
    m_lblCommentaire->setObjectName(QStringLiteral("fideliteComment"));
    m_commentOpacity = new QGraphicsOpacityEffect(m_lblCommentaire);
    m_lblCommentaire->setGraphicsEffect(m_commentOpacity);

    m_btnAnalyser = new QPushButton(tr("Analyser IA"), this);
    m_btnAnalyser->setObjectName(QStringLiteral("fideliteBtnIa"));
    m_btnAnalyser->setCursor(Qt::PointingHandCursor);
    connect(m_btnAnalyser, &QPushButton::clicked, this, &FideliteClientCard::onAnalyserIAClicked);

    iaRow->addWidget(m_lblCommentaire, 1);
    iaRow->addWidget(m_btnAnalyser);
    root->addLayout(iaRow);
}

void FideliteClientCard::applyCardStyle()
{
    const QString border = QStringLiteral("0.5px solid #C8E6C9");
    const QString leftBorder = m_score.alerteInactivite
                                   ? QStringLiteral("border-left: 3px solid #E65100;")
                                   : QString();

    setStyleSheet(QStringLiteral(
        "FideliteClientCard { background: #FFFFFF; border: %1; border-radius: 12px; %2 }"
        "FideliteClientCard:hover { border-color: #2E7D32; }"
        "QLabel#fideliteAvatar { background: #A5D6A7; color: #1B5E20; "
        "border-radius: 20px; font-size: 13px; font-weight: bold; }"
        "QLabel#fidelitePill { background: #F1F8E9; border: 0.5px solid #C8E6C9; "
        "border-radius: 8px; padding: 4px 8px; font-size: 11px; color: #1B2E1C; }"
        "QLabel#fideliteComment { background: #F9FBE7; border-radius: 6px; "
        "padding: 6px 10px; font-size: 12px; font-style: italic; color: #33691E; }"
        "QProgressBar { background: #E8F5E9; border-radius: 4px; height: 8px; border: none; }"
        "QProgressBar::chunk { background: #2E7D32; border-radius: 4px; }"
        "QPushButton#fideliteBtnIa { background: transparent; border: 1px solid #2E7D32; "
        "border-radius: 12px; color: #2E7D32; font-size: 11px; padding: 4px 10px; }"
        "QPushButton#fideliteBtnIa:hover { background: #E8F5E9; }")
                      .arg(border, leftBorder));
}

void FideliteClientCard::refreshContent(bool animateBar)
{
    stopAnimations();

    m_lblAvatar->setText(initiales());
    m_lblName->setText(QStringLiteral("<b>%1 %2</b>").arg(m_score.prenom, m_score.nom));
    m_lblSince->setText(tr("Inscrit depuis %1 jours").arg(m_score.joursDepuisInscription));
    m_lblBadge->setText(m_score.badge);
    m_lblBadge->setStyleSheet(QStringLiteral(
        "QLabel { color: white; font-size: 11px; font-weight: 500; "
        "padding: 3px 10px; border-radius: 10px; background: %1; }")
                                  .arg(m_score.couleurBadge));

    if (m_progressBar) {
        m_progressBar->setValue(animateBar ? 0 : m_score.scoreTotal);
    }
    m_lblScoreVal->setText(QStringLiteral("%1/100").arg(m_score.scoreTotal));

    const int joursDerniere = (m_score.joursDepuisDerniereCommande >= 99999)
                                  ? -1
                                  : m_score.joursDepuisDerniereCommande;
    const QString derniereTxt = (joursDerniere < 0)
                                    ? tr("Dernière: jamais")
                                    : tr("Dernière: il y a %1j").arg(joursDerniere);

    m_lblPillCmd->setText(tr("Commandes: %1").arg(m_score.totalCommandes));
    m_lblPillKg->setText(tr("Total: %1 kg").arg(QString::number(m_score.totalKg, 'f', 0)));
    m_lblPillLast->setText(derniereTxt);
    m_lblPillMonth->setText(tr("Ce mois: %1").arg(m_score.commandesCeMois));

    m_lblCircleF->setText(QStringLiteral("F%1").arg(m_score.scoreFrequence));
    m_lblCircleF->setStyleSheet(circleStyle(m_score.scoreFrequence, 30));
    m_lblCircleF->setToolTip(tr("Fréquence: %1/30").arg(m_score.scoreFrequence));
    m_lblCircleQ->setText(QStringLiteral("Q%1").arg(m_score.scoreQuantite));
    m_lblCircleQ->setStyleSheet(circleStyle(m_score.scoreQuantite, 30));
    m_lblCircleQ->setToolTip(tr("Quantité: %1/30").arg(m_score.scoreQuantite));
    m_lblCircleA->setText(QStringLiteral("A%1").arg(m_score.scoreAnciennete));
    m_lblCircleA->setStyleSheet(circleStyle(m_score.scoreAnciennete, 20));
    m_lblCircleA->setToolTip(tr("Ancienneté: %1/20").arg(m_score.scoreAnciennete));
    m_lblCircleR->setText(QStringLiteral("R%1").arg(m_score.scoreRecence));
    m_lblCircleR->setStyleSheet(circleStyle(m_score.scoreRecence, 20));
    m_lblCircleR->setToolTip(tr("Récence: %1/20").arg(m_score.scoreRecence));

    if (m_score.alerteInactivite && joursDerniere > 0) {
        m_lblAlerte->setText(
            tr("Inactif depuis %1 jours — Pensez à le contacter").arg(joursDerniere));
        m_lblAlerte->setStyleSheet(QStringLiteral(
            "QLabel { background: #FFF3E0; border-radius: 6px; padding: 4px 8px; "
            "color: #E65100; font-size: 11px; }"));
        m_lblAlerte->setVisible(true);
    } else {
        m_lblAlerte->setVisible(false);
    }

    if (m_score.iaLoaded && !m_score.commentaireIA.isEmpty()) {
        m_lblCommentaire->setText(m_score.commentaireIA);
        m_commentOpacity->setOpacity(1.0);
    } else {
        m_lblCommentaire->setText(tr("Analyse IA non chargée."));
        m_commentOpacity->setOpacity(0.85);
    }

    applyCardStyle();

    if (animateBar) {
        animerBarre();
    }
}

void FideliteClientCard::animerBarre()
{
    if (!m_progressBar) {
        return;
    }
    m_barAnim = new QPropertyAnimation(m_progressBar, "value", this);
    m_barAnim->setDuration(400);
    m_barAnim->setStartValue(0);
    m_barAnim->setEndValue(m_score.scoreTotal);
    m_barAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_barAnim, &QPropertyAnimation::finished, this, [this]() {
        m_barAnim = nullptr;
    });
    m_barAnim->start();
}

void FideliteClientCard::onAnalyserIAClicked()
{
    if (!m_btnAnalyser) {
        return;
    }
    m_btnAnalyser->setEnabled(false);
    m_btnAnalyser->setText(tr("Chargement..."));
    m_analyzer->analyser(m_score);
}

void FideliteClientCard::showCommentaire(const QString &text)
{
    m_score.commentaireIA = text;
    m_score.iaLoaded = true;
    m_lblCommentaire->setText(text);

    if (!m_commentFade) {
        m_commentFade = new QPropertyAnimation(m_commentOpacity, "opacity", this);
        m_commentFade->setDuration(300);
    }
    m_commentOpacity->setOpacity(0.0);
    m_commentFade->stop();
    m_commentFade->setStartValue(0.0);
    m_commentFade->setEndValue(1.0);
    m_commentFade->start();
}

void FideliteClientCard::onIaCommentaireReady(const QString &commentaire)
{
    showCommentaire(commentaire);
    if (m_btnAnalyser) {
        m_btnAnalyser->setEnabled(true);
        m_btnAnalyser->setText(tr("Analyser IA"));
    }
}

void FideliteClientCard::onIaError(const QString &erreur)
{
    m_lblCommentaire->setText(tr("Erreur IA: %1").arg(erreur));
    if (m_btnAnalyser) {
        m_btnAnalyser->setEnabled(true);
        m_btnAnalyser->setText(tr("Analyser IA"));
    }
}
