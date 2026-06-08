#ifndef FIDELITEAIANALYZER_H
#define FIDELITEAIANALYZER_H

#include "FideliteScore.h"

#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

class FideliteAiAnalyzer : public QObject
{
    Q_OBJECT

public:
    explicit FideliteAiAnalyzer(const QString &hfApiKey = QString(),
                                QObject *parent = nullptr);

    void analyser(const FideliteScore &score);

signals:
    void commentaireReady(const QString &commentaire);
    void errorOccurred(const QString &erreur);

private slots:
    void onReplyFinished();

private:
    QNetworkAccessManager *m_nam = nullptr;
    QString                m_hfApiKey;

    static QString apiKeyFromEnv();
    static QString modelId();
    QString buildPrompt(const FideliteScore &score) const;
    QByteArray buildRequestPayload(const QString &prompt) const;
    void       handleResponse(QNetworkReply *reply);
};

#endif // FIDELITEAIANALYZER_H
