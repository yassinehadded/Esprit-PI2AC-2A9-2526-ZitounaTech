#include "FideliteAiAnalyzer.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QUrl>

FideliteAiAnalyzer::FideliteAiAnalyzer(const QString &hfApiKey, QObject *parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
    , m_hfApiKey(hfApiKey.trimmed())
{
    if (m_hfApiKey.isEmpty()) {
        m_hfApiKey = apiKeyFromEnv();
    }
}

QString FideliteAiAnalyzer::apiKeyFromEnv()
{
    return qEnvironmentVariable("HUGGINGFACE_API_KEY").trimmed();
}

QString FideliteAiAnalyzer::modelId()
{
    const QString fromEnv = qEnvironmentVariable("HUGGINGFACE_MODEL").trimmed();
    if (!fromEnv.isEmpty()) {
        return fromEnv;
    }
    return QStringLiteral("Qwen/Qwen2.5-7B-Instruct");
}

QString FideliteAiAnalyzer::buildPrompt(const FideliteScore &score) const
{
    const int joursDerniere = (score.joursDepuisDerniereCommande >= 99999)
                                  ? -1
                                  : score.joursDepuisDerniereCommande;
    const QString joursDerniereTxt = (joursDerniere < 0)
                                         ? QStringLiteral("jamais")
                                         : QString::number(joursDerniere);

    return QStringLiteral(
               "Tu es un expert en relation client pour une huilerie d'olives "
               "tunisienne. Génère UN commentaire professionnel court (2 phrases "
               "maximum) sur ce client en français :\n"
               "Nom : %1 %2\n"
               "Score fidélité : %3/100 — Badge : %4\n"
               "Total commandes : %5\n"
               "Total kg commandé : %6 kg\n"
               "Dernière commande : il y a %7 jours\n"
               "Inscrit depuis : %8 jours\n"
               "Le commentaire doit être positif, professionnel et spécifique "
               "à ces données. Maximum 2 phrases.")
        .arg(score.nom,
             score.prenom,
             QString::number(score.scoreTotal),
             score.badge,
             QString::number(score.totalCommandes),
             QString::number(score.totalKg, 'f', 1),
             joursDerniereTxt,
             QString::number(score.joursDepuisInscription));
}

QByteArray FideliteAiAnalyzer::buildRequestPayload(const QString &prompt) const
{
    QJsonArray messages;
    messages.append(QJsonObject{
        {QStringLiteral("role"), QStringLiteral("system")},
        {QStringLiteral("content"),
         QStringLiteral("Tu es un assistant commercial pour une huilerie. Réponds en français, "
                        "de façon concise (2 phrases maximum).")}});
    messages.append(QJsonObject{
        {QStringLiteral("role"), QStringLiteral("user")},
        {QStringLiteral("content"), prompt}});

    QJsonObject root;
    root.insert(QStringLiteral("model"), modelId());
    root.insert(QStringLiteral("messages"), messages);
    root.insert(QStringLiteral("temperature"), 0.3);
    root.insert(QStringLiteral("max_tokens"), 120);
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

void FideliteAiAnalyzer::analyser(const FideliteScore &score)
{
    if (m_hfApiKey.isEmpty()) {
        emit errorOccurred(
            tr("Clé API Hugging Face non configurée.\n"
               "Définissez HUGGINGFACE_API_KEY dans votre fichier .env ou les variables d'environnement Windows."));
        return;
    }

    const QUrl url(QStringLiteral("https://router.huggingface.co/v1/chat/completions"));
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("Authorization", QByteArray("Bearer ") + m_hfApiKey.toUtf8());

    const QByteArray body = buildRequestPayload(buildPrompt(score));
    QNetworkReply *reply = m_nam->post(req, body);
    connect(reply, &QNetworkReply::finished, this, &FideliteAiAnalyzer::onReplyFinished);
}

void FideliteAiAnalyzer::onReplyFinished()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) {
        return;
    }
    handleResponse(reply);
    reply->deleteLater();
}

void FideliteAiAnalyzer::handleResponse(QNetworkReply *reply)
{
    const QByteArray bytes = reply->readAll();

    if (reply->error() != QNetworkReply::NoError) {
        QString err = reply->errorString();
        const QJsonDocument doc = QJsonDocument::fromJson(bytes);
        if (doc.isObject()) {
            const QJsonObject obj = doc.object();
            if (obj.contains(QStringLiteral("error"))) {
                const QJsonValue errVal = obj.value(QStringLiteral("error"));
                if (errVal.isObject()) {
                    err = errVal.toObject().value(QStringLiteral("message")).toString();
                } else {
                    err = errVal.toString();
                }
            }
        }
        emit errorOccurred(err);
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(bytes);
    if (!doc.isObject()) {
        emit errorOccurred(tr("Réponse Hugging Face invalide."));
        return;
    }

    const QJsonObject obj = doc.object();
    QString generated;

    const QJsonArray choices = obj.value(QStringLiteral("choices")).toArray();
    if (!choices.isEmpty()) {
        const QJsonObject c0 = choices.first().toObject();
        const QJsonObject msg = c0.value(QStringLiteral("message")).toObject();
        generated = msg.value(QStringLiteral("content")).toString();
    }
    if (generated.trimmed().isEmpty()) {
        generated = obj.value(QStringLiteral("generated_text")).toString();
    }

    generated = generated.trimmed();
    if (generated.startsWith(QStringLiteral("```"))) {
        generated.remove(QRegularExpression(QStringLiteral("^```[a-zA-Z]*\\s*")));
        generated.remove(QRegularExpression(QStringLiteral("\\s*```$")));
        generated = generated.trimmed();
    }

    if (generated.isEmpty()) {
        emit errorOccurred(tr("Commentaire IA vide."));
        return;
    }

    emit commentaireReady(generated);
}
