#ifndef DIALOGRAPPORTPANNE_H
#define DIALOGRAPPORTPANNE_H

#include <QDialog>
#include <QLineEdit>
#include <QTextEdit>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QDateEdit>
#include <QSpinBox>
#include <QFileDialog>
#include <QTextDocument>
#include <QDateTime>
#include <QPrinter>

/**
 * DialogRapportPanne
 * ──────────────────
 * Dialog qui s'ouvre quand on met une citerne "En panne".
 * Contient :
 *   - Formulaire de rapport de panne
 *   - Chatbot guide qui pose des questions pour enrichir le rapport
 *   - Génération automatique du rapport final
 */
class DialogRapportPanne : public QDialog
{
    Q_OBJECT

public:
    explicit DialogRapportPanne(int idCiterne,
                                const QString& nomCiterne,
                                QWidget* parent = nullptr);

    QString getRapportFinal() const;
    bool    doitSauvegarder() const { return m_sauvegarder; }

private slots:
    void onEnvoyerReponse();
    void onGenererRapport();
    void onSauvegarder();
    void onQuestionRapide(const QString& reponse);

private:
    void setupUI();
    void setupChatbot();
    void ajouterBulleChat(const QString& texte, bool estBot);
    void poserProchainQuestion();
    void construireRapport();
    void exporterPDF();

    // Données citerne
    int     m_idCiterne;
    QString m_nomCiterne;

    // Chatbot state
    int     m_etapeChat {0};
    QString m_typePanne;
    QString m_description;
    QString m_gravite;
    QString m_symptomes;
    QString m_actionsPrises;
    QString m_pieceNecessaire;
    bool    m_sauvegarder {false};

    // Questions du chatbot
    static const QStringList QUESTIONS;

    // Widgets formulaire gauche
    QComboBox*  m_comboPanne      {nullptr};
    QComboBox*  m_comboGravite    {nullptr};
    QTextEdit*  m_descEdit        {nullptr};
    QTextEdit*  m_rapportFinal    {nullptr};
    QDateEdit*  m_datePanne       {nullptr};
    QPushButton* m_btnGenerer     {nullptr};
    QPushButton* m_btnSauvegarder {nullptr};
    QPushButton* m_btnExportPDF   {nullptr};

    // Widgets chatbot droite
    QWidget*     m_chatArea   {nullptr};
    QVBoxLayout* m_chatLayout {nullptr};
    QScrollArea* m_chatScroll {nullptr};
    QLineEdit*   m_chatInput  {nullptr};
    QPushButton* m_btnEnvoyer {nullptr};
    QWidget*     m_quickBtns  {nullptr};
};

#endif // DIALOGRAPPORTPANNE_H
