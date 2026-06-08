#ifndef EQUIPEMENTAICHAT_H
#define EQUIPEMENTAICHAT_H

#include <QWidget>
#include <QTextEdit>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QListWidget>
#include "aimanager.h"

/**
 * EquipementAiChat
 * ─────────────────
 * Widget "Assistant IA" pour la gestion des equipements.
 * Pose des questions en langage naturel sur :
 *   - Les citernes (etat, reservations, nettoyage)
 *   - Les equipements (pannes, couts, marques)
 *   - Le stock
 *   - Les statistiques generales
 */
class EquipementAiChat : public QWidget
{
    Q_OBJECT
public:
    explicit EquipementAiChat(QWidget* parent = nullptr);

    // Appeler apres connexion DB etablie
    void initialiser(const QString& apiKey);

private slots:
    void onEnvoyer();
    void onQuestionRapide(const QString& question);
    void onReponseRecue(const QString& reponse);
    void onErreurRecue(const QString& erreur);
    void onChargementDebut();
    void onChargementFin();

private:
    void setupUI();
    void ajouterMessage(const QString& texte, bool estUtilisateur);
    void ajouterBulleMessage(const QString& texte, bool estUtilisateur);
    QString construireContexte() const;
    QString lireEquipements() const;
    QString lireCiternes() const;
    QString lireStock() const;

    AIManager*   m_ai          {nullptr};
    QWidget*     m_chatArea    {nullptr};
    QVBoxLayout* m_chatLayout  {nullptr};
    QScrollArea* m_scroll      {nullptr};
    QLineEdit*   m_input       {nullptr};
    QPushButton* m_btnEnvoyer  {nullptr};
    QLabel*      m_statusLabel {nullptr};

    // Questions rapides
    static const QStringList QUESTIONS_RAPIDES;
};

#endif // EQUIPEMENTAICHAT_H
