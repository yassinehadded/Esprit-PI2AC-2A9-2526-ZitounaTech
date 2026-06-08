#ifndef AIMANAGER_H
#define AIMANAGER_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QString>

class AIManager : public QObject {
    Q_OBJECT

public:
    explicit AIManager(QObject* parent = nullptr);
    void setApiKey(const QString& key);
    QString getApiKey() const { return m_apiKey; }
    bool    hasApiKey()  const { return true; } // Toujours true en mode local

    void analyserCiternes(const QString& question, const QString& contexteCiternes);

signals:
    void reponseRecue(const QString& reponse);
    void erreurRecue(const QString& erreur);
    void chargementDebut();
    void chargementFin();

private slots:
    void onReplyFinished(QNetworkReply* reply);

private:
    QString genererReponseLocale(const QString& question) const;
    QNetworkAccessManager* m_networkManager;
    QString m_apiKey;
};

#endif // AIMANAGER_H
