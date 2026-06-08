#include "FideliteWidget.h"
#include "FideliteCalculator.h"
#include "FideliteClientCard.h"

#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QTimer>
#include <QVBoxLayout>
#include <QProcessEnvironment>
#include <QSqlDatabase>
#include <algorithm>

namespace {

QLabel *makeStatValueLabel(QWidget *parent)
{
    auto *l = new QLabel(QStringLiteral("0"), parent);
    l->setAlignment(Qt::AlignCenter);
    l->setStyleSheet(QStringLiteral("color: #2E7D32; font-size: 20px; font-weight: bold;"));
    return l;
}

QLabel *makeStatCaptionLabel(const QString &text, QWidget *parent)
{
    auto *l = new QLabel(text, parent);
    l->setAlignment(Qt::AlignCenter);
    l->setStyleSheet(QStringLiteral("color: #6b7c6d; font-size: 11px;"));
    return l;
}

QFrame *makeStatBlock(QLabel **valueOut, const QString &caption, QWidget *parent)
{
    auto *frame = new QFrame(parent);
    auto *lay = new QVBoxLayout(frame);
    lay->setContentsMargins(8, 4, 8, 4);
    lay->setSpacing(2);
    *valueOut = makeStatValueLabel(frame);
    lay->addWidget(*valueOut);
    lay->addWidget(makeStatCaptionLabel(caption, frame));
    return frame;
}

QPushButton *makeFilterButton(const QString &text, int id, QButtonGroup *group, QWidget *parent)
{
    auto *btn = new QPushButton(text, parent);
    btn->setCheckable(true);
    btn->setCursor(Qt::PointingHandCursor);
    group->addButton(btn, id);
    return btn;
}

} // namespace

FideliteWidget::FideliteWidget(QWidget *parent)
    : QWidget(parent)
    , m_connectionName(QSqlDatabase::database().connectionName())
    , m_calculator(new FideliteCalculator(m_connectionName, this))
    , m_hfApiKey(resolveHuggingFaceKey())
{
    m_filterDebounce = new QTimer(this);
    m_filterDebounce->setSingleShot(true);
    m_filterDebounce->setInterval(150);
    connect(m_filterDebounce, &QTimer::timeout, this, &FideliteWidget::applyFilterDebounced);

    setupUI();
    applyStyles();
    rafraichir();
}

QString FideliteWidget::resolveHuggingFaceKey() const
{
    return qEnvironmentVariable("HUGGINGFACE_API_KEY").trimmed();
}

void FideliteWidget::setupUI()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(0);

    auto *header = new QFrame(this);
    header->setObjectName(QStringLiteral("fideliteHeader"));
    auto *headerLay = new QVBoxLayout(header);
    headerLay->setContentsMargins(18, 14, 18, 14);
    auto *title = new QLabel(tr("Analyse de Fidélité Clients"), header);
    title->setObjectName(QStringLiteral("fideliteTitle"));
    auto *subtitle = new QLabel(tr("Score IA basé sur commandes et historique"), header);
    subtitle->setObjectName(QStringLiteral("fideliteSubtitle"));
    headerLay->addWidget(title);
    headerLay->addWidget(subtitle);
    root->addWidget(header);

    auto *statsBar = new QFrame(this);
    statsBar->setObjectName(QStringLiteral("fideliteStatsBar"));
    auto *statsLay = new QHBoxLayout(statsBar);
    statsLay->setContentsMargins(16, 10, 16, 10);

    auto *blockTotal = makeStatBlock(&m_lblTotal, tr("Total clients"), statsBar);
    auto *blockVip = makeStatBlock(&m_lblVip, tr("Clients VIP"), statsBar);
    auto *blockInactifs = makeStatBlock(&m_lblInactifs, tr("Inactifs"), statsBar);
    auto *blockMoyen = makeStatBlock(&m_lblScoreMoyen, tr("Score moyen"), statsBar);

    auto addSep = [statsLay]() {
        auto *sep = new QFrame();
        sep->setFrameShape(QFrame::VLine);
        sep->setStyleSheet(QStringLiteral("color: #C8E6C9; max-width: 1px;"));
        statsLay->addWidget(sep);
    };

    statsLay->addWidget(blockTotal, 1);
    addSep();
    statsLay->addWidget(blockVip, 1);
    addSep();
    statsLay->addWidget(blockInactifs, 1);
    addSep();
    statsLay->addWidget(blockMoyen, 1);
    root->addWidget(statsBar);

    auto *filtersRow = new QHBoxLayout();
    filtersRow->setSpacing(8);
    m_filtreGroup = new QButtonGroup(this);
    m_filtreGroup->setExclusive(true);

    auto *btnTous = makeFilterButton(tr("Tous"), 0, m_filtreGroup, this);
    btnTous->setChecked(true);
    makeFilterButton(tr("VIP"), 1, m_filtreGroup, this);
    makeFilterButton(tr("Régulier"), 2, m_filtreGroup, this);
    makeFilterButton(tr("Occasionnel"), 3, m_filtreGroup, this);
    makeFilterButton(tr("Nouveau"), 4, m_filtreGroup, this);
    makeFilterButton(tr("Inactif"), 5, m_filtreGroup, this);
    makeFilterButton(tr("Alerte inactivité"), 6, m_filtreGroup, this);

    for (auto *b : m_filtreGroup->buttons()) {
        filtersRow->addWidget(b);
    }
    filtersRow->addStretch();

    m_searchBar = new QLineEdit(this);
    m_searchBar->setPlaceholderText(tr("Rechercher un client..."));
    m_searchBar->setClearButtonEnabled(true);
    m_searchBar->setMinimumWidth(220);
    filtersRow->addWidget(m_searchBar);

    root->addLayout(filtersRow);

    connect(m_filtreGroup, &QButtonGroup::idClicked, this, &FideliteWidget::onFiltreClicked);
    connect(m_searchBar, &QLineEdit::textChanged, this, &FideliteWidget::onRechercheChanged);

    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    m_cardsContainer = new QWidget(m_scrollArea);
    m_cardsLayout = new QVBoxLayout(m_cardsContainer);
    m_cardsLayout->setContentsMargins(4, 8, 4, 8);
    m_cardsLayout->setSpacing(6);

    m_lblEmpty = new QLabel(tr("Aucun client enregistré."), m_cardsContainer);
    m_lblEmpty->setAlignment(Qt::AlignCenter);
    m_lblEmpty->setStyleSheet(QStringLiteral("color: #6b7c6d; font-size: 14px; padding: 40px;"));
    m_lblEmpty->hide();

    m_scrollArea->setWidget(m_cardsContainer);
    root->addWidget(m_scrollArea, 1);
}

void FideliteWidget::applyStyles()
{
    setStyleSheet(QStringLiteral(
        "FideliteWidget { background: #FFFFFF; }"
        "QFrame#fideliteHeader { background: #2E7D32; border-radius: 10px 10px 0 0; }"
        "QLabel#fideliteTitle { color: white; font-size: 15px; font-weight: bold; }"
        "QLabel#fideliteSubtitle { color: #C8E6C9; font-size: 11px; }"
        "QFrame#fideliteStatsBar { background: #F1F8E9; border: 0.5px solid #C8E6C9; border-top: none; }"
        "QPushButton { background: white; border: 1px solid #A5D6A7; border-radius: 14px;"
        "  padding: 4px 12px; font-size: 12px; color: #2E5016; }"
        "QPushButton:checked { background: #2E7D32; color: white; border-color: #2E7D32; }"
        "QPushButton:hover:!checked { background: #E8F5E9; }"
        "QLineEdit { border: 1px solid #C8E6C9; border-radius: 20px;"
        "  padding: 6px 14px; font-size: 13px; background: white; }"
        "QLineEdit:focus { border-color: #2E7D32; }"
        "QScrollArea { background: #FFFFFF; border: none; }"));
}

void FideliteWidget::rafraichir()
{
    if (m_isRefreshing) {
        return;
    }
    m_isRefreshing = true;
    m_filterDebounce->stop();

    chargerScores();
    syncCardPool();
    filtrerEtAfficher();
    mettreAJourStats();

    m_isRefreshing = false;
}

void FideliteWidget::chargerScores()
{
    m_scores = m_calculator->calculerTous();
}

void FideliteWidget::syncCardPool()
{
    QSet<int> activeIds;
    for (const FideliteScore &s : m_scores) {
        activeIds.insert(s.clientId);
    }

    for (auto it = m_cardPool.begin(); it != m_cardPool.end();) {
        if (!activeIds.contains(it.key())) {
            it.value()->stopAnimations();
            it.value()->deleteLater();
            it = m_cardPool.erase(it);
        } else {
            ++it;
        }
    }

    for (const FideliteScore &s : m_scores) {
        FideliteClientCard *card = cardForClient(s);
        card->updateFromScore(s, false);
    }
}

FideliteClientCard *FideliteWidget::cardForClient(const FideliteScore &score)
{
    if (FideliteClientCard *existing = m_cardPool.value(score.clientId, nullptr)) {
        return existing;
    }

    auto *card = new FideliteClientCard(score, m_hfApiKey, m_cardsContainer);
    m_cardPool.insert(score.clientId, card);
    return card;
}

void FideliteWidget::detachAllFromLayout()
{
    if (!m_cardsLayout) {
        return;
    }

    while (QLayoutItem *item = m_cardsLayout->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            w->hide();
            w->setParent(m_cardsContainer);
        }
        delete item;
    }
}

void FideliteWidget::afficherCartes(const QList<FideliteScore> &scores)
{
    if (!m_cardsLayout || !m_cardsContainer) {
        return;
    }

    m_cardsContainer->setUpdatesEnabled(false);
    detachAllFromLayout();

    if (scores.isEmpty()) {
        m_lblEmpty->setText(m_scores.isEmpty()
                                ? tr("Aucun client enregistré.")
                                : tr("Aucun client ne correspond aux filtres."));
        m_cardsLayout->addWidget(m_lblEmpty);
        m_lblEmpty->show();
    } else {
        m_lblEmpty->hide();

        for (const FideliteScore &s : scores) {
            FideliteClientCard *card = cardForClient(s);
            card->updateFromScore(s, false);
            m_cardsLayout->addWidget(card);
            card->show();
        }
    }

    m_cardsLayout->addStretch();
    m_cardsContainer->setUpdatesEnabled(true);
}

void FideliteWidget::mettreAJourStats()
{
    const int total = m_scores.size();
    int vip = 0;
    int inactifs = 0;
    int sumScore = 0;

    for (const FideliteScore &s : m_scores) {
        sumScore += s.scoreTotal;
        if (s.badge == QStringLiteral("VIP")) {
            ++vip;
        }
        if (s.badge == QStringLiteral("Inactif")) {
            ++inactifs;
        }
    }

    if (m_lblTotal) {
        m_lblTotal->setText(QString::number(total));
    }
    if (m_lblVip) {
        m_lblVip->setText(QString::number(vip));
    }
    if (m_lblInactifs) {
        m_lblInactifs->setText(QString::number(inactifs));
    }
    if (m_lblScoreMoyen) {
        const int moy = total > 0 ? qRound(static_cast<double>(sumScore) / total) : 0;
        m_lblScoreMoyen->setText(QString::number(moy));
    }
}

void FideliteWidget::onFiltreClicked(int id)
{
    static const QStringList badges = {
        QString(),
        QStringLiteral("VIP"),
        QStringLiteral("Régulier"),
        QStringLiteral("Occasionnel"),
        QStringLiteral("Nouveau"),
        QStringLiteral("Inactif"),
        QString()
    };

    m_filtreAlerteOnly = (id == 6);
    m_filtreBadge = (id >= 0 && id < badges.size()) ? badges.at(id) : QString();
    m_filterDebounce->start();
}

void FideliteWidget::onRechercheChanged(const QString &texte)
{
    Q_UNUSED(texte);
    m_filterDebounce->start();
}

void FideliteWidget::applyFilterDebounced()
{
    filtrerEtAfficher();
}

void FideliteWidget::filtrerEtAfficher()
{
    const QString recherche = m_searchBar ? m_searchBar->text().trimmed().toLower() : QString();

    m_scoresFiltres.clear();
    for (const FideliteScore &s : m_scores) {
        if (m_filtreAlerteOnly && !s.alerteInactivite) {
            continue;
        }
        if (!m_filtreBadge.isEmpty() && s.badge != m_filtreBadge) {
            continue;
        }
        if (!recherche.isEmpty()) {
            const QString hay = (s.nom + QLatin1Char(' ') + s.prenom).toLower();
            if (!hay.contains(recherche)) {
                continue;
            }
        }
        m_scoresFiltres.append(s);
    }

    std::sort(m_scoresFiltres.begin(), m_scoresFiltres.end(),
              [](const FideliteScore &a, const FideliteScore &b) {
                  return a.scoreTotal > b.scoreTotal;
              });

    afficherCartes(m_scoresFiltres);
}
